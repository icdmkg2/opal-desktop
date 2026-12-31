use super::{Account, Client, Message, tl};
use grammers_session::types::{PeerId, PeerKind, PeerRef};
use ntgcalls::{
    AudioDescription, ConnectionState, MediaDescription, MediaSource, NTgCalls, RTCServer,
    StreamMode,
};
use serde_json::{Value, json};
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter, Manager};
use tl::{
    enums::{InputPhoneCall, PhoneCall as Call, PhoneCallDiscardReason as Reason},
    functions::phone,
};
use tokio::sync::mpsc::{UnboundedSender as Sender, unbounded_channel};

pub fn description(message: &Message) -> Option<String> {
    let Some(tl::enums::MessageAction::PhoneCall(c)) = message.action() else {
        return None;
    };
    Some(call_text(c, message.outgoing()))
}
fn call_text(c: &tl::types::MessageActionPhoneCall, outgoing: bool) -> String {
    let kind = if c.video { "video call" } else { "voice call" };
    let direction = match c.reason {
        Some(Reason::Missed) if !outgoing => "Missed",
        Some(Reason::Missed) => "Cancelled",
        Some(Reason::Busy) => "Declined",
        _ if outgoing => "Outgoing",
        _ => "Incoming",
    };
    let time = c
        .duration
        .map(|s| format!(" · {}:{:02}", s / 60, s % 60))
        .unwrap_or_default();
    format!("{direction} {kind}{time}")
}

#[tauri::command]
pub async fn call_history(service: Account) -> Result<Vec<Value>, String> {
    let client = service.client().await?;
    use tl::enums::messages::Messages;
    let response = client
        .invoke(&tl::functions::messages::Search {
            peer: tl::enums::InputPeer::Empty,
            q: String::new(),
            from_id: None,
            saved_peer_id: None,
            saved_reaction: None,
            top_msg_id: None,
            filter: tl::types::InputMessagesFilterPhoneCalls { missed: false }.into(),
            min_date: 0,
            max_date: 0,
            offset_id: 0,
            add_offset: 0,
            limit: 60,
            max_id: 0,
            min_id: 0,
            hash: 0,
        })
        .await
        .map_err(err)?;
    let (messages, users) = match response {
        Messages::Messages(page) => (page.messages, page.users),
        Messages::Slice(page) => (page.messages, page.users),
        _ => return Ok(vec![]),
    };
    let mut peers = std::collections::HashMap::new();
    for raw in users {
        let user = grammers_client::peer::User::from_raw(&client, raw);
        if let Some(reference) = user.to_ref().await.map_err(err)? {
            peers.insert(user.id(), (user.full_name(), reference));
        }
    }
    let mut rows = vec![];
    for message in messages {
        let tl::enums::Message::Service(m) = message else {
            continue;
        };
        let tl::enums::MessageAction::PhoneCall(c) = m.action else {
            continue;
        };
        let id = PeerId::from(m.peer_id);
        let Some((title, reference)) = peers.get(&id) else {
            continue;
        };
        service
            .peers
            .lock()
            .unwrap()
            .insert(id.to_string(), *reference);
        rows.push(
            json!({"id":id.to_string(),"title":title,"text":call_text(&c,m.out),"date":m.date}),
        );
    }
    Ok(rows)
}

pub enum Event {
    Start(PeerRef),
    Answer,
    End,
    Mute(bool),
    Update(Box<Call>),
    Signal(i64, Vec<u8>),
    Out(i64, Vec<u8>),
    Network(i64, ConnectionState),
    Shutdown,
}

#[tauri::command]
pub async fn call_control(
    action: String,
    chat_id: Option<String>,
    service: Account,
    window: tauri::Window,
) -> Result<(), String> {
    let event = match action.as_str() {
        "start" => {
            let peer = service.peer(chat_id.as_deref().unwrap_or(""))?;
            if peer.id.kind() != PeerKind::User || peer.id.bare_id().is_none() {
                return Err("Select a private chat.".into());
            }
            Event::Start(peer)
        }
        "answer" => Event::Answer,
        "hangup" => Event::End,
        "mute" => Event::Mute(true),
        "unmute" => Event::Mute(false),
        _ => return Err("Invalid call action.".into()),
    };
    let client = service.client().await?;
    dispatch(
        &service,
        &client,
        window.app_handle(),
        window.label(),
        event,
    )
}

pub fn dispatch(
    service: &Account,
    client: &Client,
    app: &AppHandle,
    label: &str,
    event: Event,
) -> Result<(), String> {
    let mut slot = service.calls.lock().unwrap();
    if slot.as_ref().is_none_or(|tx| tx.is_closed()) {
        if !matches!(event, Event::Start(_) | Event::Update(_)) {
            return Err("No active call.".into());
        }
        let (tx, mut rx) = unbounded_channel();
        let mut worker = Worker {
            client: client.clone(),
            app: app.clone(),
            label: label.to_owned(),
            tx: tx.clone(),
            active: None,
        };
        std::thread::Builder::new()
            .name("opal-voice".into())
            .spawn(move || {
                let runtime = tokio::runtime::Builder::new_current_thread()
                    .enable_all()
                    .build()
                    .expect("call runtime");
                runtime.block_on(async move {
                    loop {
                        let event =
                            match tokio::time::timeout(Duration::from_secs(1), rx.recv()).await {
                                Ok(Some(Event::Shutdown)) | Ok(None) => {
                                    worker.end(true).await;
                                    break;
                                }
                                Ok(Some(e)) => e,
                                Err(_) => {
                                    if let Some(c) = &worker.active
                                        && c.connected.is_none()
                                        && c.since.elapsed() > Duration::from_secs(60)
                                    {
                                        worker.end(c.engine.is_some()).await;
                                    }
                                    continue;
                                }
                            };
                        if let Err(error) = worker.handle(event).await {
                            worker.end(true).await;
                            worker.emit(json!({"stage":"error","error":error}));
                        }
                    }
                })
            })
            .map_err(|e| e.to_string())?;
        *slot = Some(tx);
    }
    slot.as_ref()
        .unwrap()
        .send(event)
        .map_err(|_| "Call service stopped.".into())
}

struct Session {
    id: i64,
    hash: i64,
    user: i64,
    incoming: Option<Vec<u8>>,
    engine: Option<NTgCalls>,
    since: Instant,
    connected: Option<Instant>,
    connecting: bool,
}
impl Session {
    fn peer(&self) -> InputPhoneCall {
        tl::types::InputPhoneCall {
            id: self.id,
            access_hash: self.hash,
        }
        .into()
    }
}

struct Worker {
    client: Client,
    app: AppHandle,
    label: String,
    tx: Sender<Event>,
    active: Option<Session>,
}

fn protocol() -> Result<tl::enums::PhoneCallProtocol, String> {
    let p = NTgCalls::get_protocol().map_err(err)?;
    Ok(tl::types::PhoneCallProtocol {
        min_layer: p.min_layer,
        max_layer: p.max_layer,
        udp_p2p: p.udp_p2p,
        udp_reflector: p.udp_reflector,
        library_versions: p.library_versions,
    }
    .into())
}
fn err(e: impl std::fmt::Display) -> String {
    e.to_string()
}

fn server(raw: tl::enums::PhoneConnection) -> RTCServer {
    match raw {
        tl::enums::PhoneConnection::Connection(c) => RTCServer {
            id: c.id as u64,
            ipv4: c.ip,
            ipv6: c.ipv6,
            port: c.port as u16,
            username: None,
            password: None,
            turn: false,
            stun: false,
            tcp: c.tcp,
            peer_tag: Some(c.peer_tag),
        },
        tl::enums::PhoneConnection::Webrtc(c) => RTCServer {
            id: c.id as u64,
            ipv4: c.ip,
            ipv6: c.ipv6,
            port: c.port as u16,
            username: Some(c.username),
            password: Some(c.password),
            turn: c.turn,
            stun: c.stun,
            tcp: false,
            peer_tag: None,
        },
    }
}

fn devices() -> Result<(MediaDescription, MediaDescription), String> {
    let devices = NTgCalls::get_media_devices().map_err(err)?;
    let audio = |input| MediaDescription {
        microphone: Some(AudioDescription {
            media_source: MediaSource::Device,
            input,
            sample_rate: 48000,
            channel_count: 2,
            keep_open: true,
            bitrate: None,
            format: None,
            max_delay_ms: None,
        }),
        speaker: None,
        camera: None,
        screen: None,
    };
    Ok((
        audio(
            devices
                .microphone
                .first()
                .ok_or("No microphone found.")?
                .metadata
                .clone(),
        ),
        audio(
            devices
                .speaker
                .first()
                .ok_or("No speaker found.")?
                .metadata
                .clone(),
        ),
    ))
}

impl Worker {
    fn emit(&self, event: Value) {
        let _ = self.app.emit_to(self.label.as_str(), "call", event);
    }
    async fn prepare(
        &self,
        user: i64,
        incoming: Option<&[u8]>,
    ) -> Result<(NTgCalls, Vec<u8>), String> {
        let tl::enums::messages::DhConfig::Config(cfg) = self
            .client
            .invoke(&tl::functions::messages::GetDhConfig {
                version: 0,
                random_length: 256,
            })
            .await
            .map_err(err)?
        else {
            return Err("No Telegram call configuration.".into());
        };
        let mut engine = NTgCalls::new();
        engine.create_p2p_call(user).await.map_err(err)?;
        let init = engine
            .init_exchange(
                user,
                &ntgcalls::DhConfig {
                    g: cfg.g,
                    p: cfg.p,
                    random: cfg.random,
                },
                incoming,
            )
            .await
            .map_err(err)?;
        let tx = self.tx.clone();
        engine.on_signaling_data(move |id, data| {
            let _ = tx.send(Event::Out(id, data));
        });
        let tx = self.tx.clone();
        engine.on_connection_change(move |id, info| {
            let _ = tx.send(Event::Network(id, info.state));
        });
        Ok((engine, init))
    }
    async fn end(&mut self, discard: bool) {
        if let Some(c) = self.active.take() {
            if let Some(engine) = &c.engine {
                let _ = engine.stop(c.user).await;
            }
            if let Some(window) = self.app.get_webview_window(&self.label) {
                let _ = window.request_user_attention(None);
            }
            self.emit(json!({"stage":"ended"}));
            if discard {
                let _ = self
                    .client
                    .invoke(&phone::DiscardCall {
                        video: false,
                        peer: c.peer(),
                        duration: c
                            .connected
                            .map(|t| t.elapsed().as_secs() as i32)
                            .unwrap_or(0),
                        reason: if c.engine.is_none() {
                            Reason::Busy
                        } else {
                            Reason::Hangup
                        },
                        connection_id: 0,
                    })
                    .await;
            }
        }
    }
    async fn connect(&mut self, call: tl::types::PhoneCall) -> Result<(), String> {
        let Some(c) = self.active.as_mut() else {
            return Ok(());
        };
        if c.id != call.id || c.connecting {
            return Ok(());
        }
        let Some(engine) = &c.engine else {
            return Ok(());
        };
        c.connecting = true;
        if c.incoming.is_some() {
            let auth = engine
                .exchange_keys(c.user, &call.g_a_or_b, call.key_fingerprint)
                .await
                .map_err(err)?;
            if auth.key_fingerprint != call.key_fingerprint {
                return Err("Could not verify this call.".into());
            }
        }
        let (mic, speaker) = devices()?;
        engine
            .set_stream_sources(c.user, StreamMode::Capture, &mic)
            .await
            .map_err(err)?;
        engine
            .set_stream_sources(c.user, StreamMode::Playback, &speaker)
            .await
            .map_err(err)?;
        let servers: Vec<_> = call.connections.into_iter().map(server).collect();
        let tl::enums::PhoneCallProtocol::Protocol(p) = call.protocol;
        let params = call
            .custom_parameters
            .map(|tl::enums::DataJson::Json(v)| v.data);
        engine
            .connect_p2p(
                c.user,
                &servers,
                &p.library_versions,
                call.p2p_allowed,
                params.as_deref(),
            )
            .await
            .map_err(err)?;
        self.emit(json!({"stage":"connecting"}));
        Ok(())
    }
    async fn handle(&mut self, event: Event) -> Result<(), String> {
        match event {
            Event::Start(peer) if self.active.is_none() => {
                let user = peer.id.bare_id().ok_or("Invalid user.")?;
                self.emit(json!({"stage":"dialing","user":user.to_string()}));
                let (engine, g_a_hash) = self.prepare(user, None).await?;
                let tl::enums::phone::PhoneCall::Call(result) = self
                    .client
                    .invoke(&phone::RequestCall {
                        video: false,
                        user_id: (&peer).into(),
                        random_id: getrandom::u32().map_err(err)? as i32,
                        g_a_hash,
                        protocol: protocol()?,
                    })
                    .await
                    .map_err(err)?;
                let Call::Waiting(wait) = result.phone_call else {
                    return Err("Telegram declined the request.".into());
                };
                self.active = Some(Session {
                    id: wait.id,
                    hash: wait.access_hash,
                    user,
                    incoming: None,
                    engine: Some(engine),
                    since: Instant::now(),
                    connected: None,
                    connecting: false,
                });
                self.emit(json!({"stage":"waiting"}));
            }
            Event::Answer => {
                let Some(c) = self.active.as_ref() else {
                    return Ok(());
                };
                if c.engine.is_some() {
                    return Ok(());
                }
                self.emit(json!({"stage":"connecting"}));
                let (engine, g_b) = self.prepare(c.user, c.incoming.as_deref()).await?;
                let peer = c.peer();
                self.active.as_mut().unwrap().engine = Some(engine);
                let tl::enums::phone::PhoneCall::Call(result) = self
                    .client
                    .invoke(&phone::AcceptCall {
                        peer,
                        g_b,
                        protocol: protocol()?,
                    })
                    .await
                    .map_err(err)?;
                if let Call::Call(call) = result.phone_call {
                    self.connect(call).await?
                }
            }
            Event::Update(update) => match *update {
                Call::Requested(r) if self.active.is_none() && !r.video => {
                    self.active = Some(Session {
                        id: r.id,
                        hash: r.access_hash,
                        user: r.admin_id,
                        incoming: Some(r.g_a_hash),
                        engine: None,
                        since: Instant::now(),
                        connected: None,
                        connecting: false,
                    });
                    if let Some(window) = self.app.get_webview_window(&self.label) {
                        let _ = window
                            .request_user_attention(Some(tauri::UserAttentionType::Informational));
                    }
                    self.emit(json!({"stage":"incoming","user":PeerId::user_unchecked(r.admin_id).to_string()}));
                }
                Call::Waiting(r)
                    if self.active.as_ref().is_some_and(|c| c.id == r.id)
                        && r.receive_date.is_some() =>
                {
                    self.emit(json!({"stage":"ringing"}))
                }
                Call::Discarded(d) if self.active.as_ref().is_some_and(|c| c.id == d.id) => {
                    self.end(false).await
                }
                Call::Accepted(a) => {
                    let Some(c) = &self.active else { return Ok(()) };
                    if c.id != a.id || c.incoming.is_some() || c.connecting {
                        return Ok(());
                    }
                    let engine = c.engine.as_ref().ok_or("No audio engine.")?;
                    let auth = engine.exchange_keys(c.user, &a.g_b, 0).await.map_err(err)?;
                    let tl::enums::phone::PhoneCall::Call(result) = self
                        .client
                        .invoke(&phone::ConfirmCall {
                            peer: c.peer(),
                            g_a: auth.g_a_or_b,
                            key_fingerprint: auth.key_fingerprint,
                            protocol: protocol()?,
                        })
                        .await
                        .map_err(err)?;
                    if let Call::Call(call) = result.phone_call {
                        self.connect(call).await?
                    }
                }
                Call::Call(r) => self.connect(r).await?,
                _ => {}
            },
            Event::End => self.end(true).await,
            Event::Network(user, state) if self.active.as_ref().is_some_and(|c| c.user == user) => {
                match state {
                    ConnectionState::Connected => {
                        let c = self.active.as_mut().unwrap();
                        c.connected.get_or_insert_with(Instant::now);
                        self.emit(json!({"stage":"connected"}))
                    }
                    ConnectionState::Connecting => {}
                    _ => self.end(false).await,
                }
            }
            Event::Out(user, data) => {
                if let Some(c) = &self.active
                    && user == c.user
                {
                    self.client
                        .invoke(&phone::SendSignalingData {
                            peer: c.peer(),
                            data,
                        })
                        .await
                        .map_err(err)?;
                }
            }
            Event::Signal(id, data) => {
                if let Some(c) = &self.active
                    && c.id == id
                    && let Some(engine) = &c.engine
                {
                    engine
                        .send_signaling_data(c.user, &data)
                        .await
                        .map_err(err)?;
                }
            }
            Event::Mute(muted) => {
                if let Some(c) = &self.active
                    && let Some(engine) = &c.engine
                {
                    if muted {
                        engine.mute(c.user).await
                    } else {
                        engine.unmute(c.user).await
                    }
                    .map_err(err)?;
                    self.emit(json!({"muted":muted}))
                }
            }
            _ => {}
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn linked_call_engine_advertises_versions() {
        let _engine = ntgcalls::NTgCalls::new();
        assert!(
            !ntgcalls::NTgCalls::get_protocol()
                .unwrap()
                .library_versions
                .is_empty()
        );
    }
}
