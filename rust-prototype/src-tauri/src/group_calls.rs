use super::{Account, Client, PeerRef, tl};
use grammers_session::types::PeerKind;
use ntgcalls::{
    AudioDescription, ConnectionState, MediaDescription, MediaSource, NTgCalls, StreamMode,
    VideoDescription,
};
use serde_json::{Value, json};
use tauri::{Emitter, Window};
use tl::functions::phone;
use tokio::sync::mpsc::{UnboundedSender, unbounded_channel};

pub enum Event {
    Leave,
    Mute(bool),
    Network(ConnectionState),
}

fn updates(result: tl::enums::Updates) -> Vec<tl::enums::Update> {
    match result {
        tl::enums::Updates::Updates(value) => value.updates,
        tl::enums::Updates::Combined(value) => value.updates,
        _ => vec![],
    }
}

fn err(e: impl std::fmt::Display) -> String {
    e.to_string()
}

async fn active_call(
    client: &Client,
    peer: PeerRef,
) -> Result<Option<tl::enums::InputGroupCall>, String> {
    let tl::enums::messages::ChatFull::Full(full) = match peer.id.kind() {
        PeerKind::Chat => {
            client
                .invoke(&tl::functions::messages::GetFullChat {
                    chat_id: peer.id.bare_id().ok_or("Invalid group.")?,
                })
                .await
        }
        PeerKind::Channel => {
            client
                .invoke(&tl::functions::channels::GetFullChannel {
                    channel: peer.into(),
                })
                .await
        }
        _ => return Err("Select a group or channel.".into()),
    }
    .map_err(err)?;
    match full.full_chat {
        tl::enums::ChatFull::Full(value) => Ok(value.call),
        tl::enums::ChatFull::ChannelFull(value) => Ok(value.call),
        _ => Err("Group calls are unavailable here.".into()),
    }
}

#[tauri::command]
pub async fn group_call_info(chat_id: String, service: Account) -> Result<Value, String> {
    let client = service.client().await?;
    let Some(call) = active_call(&client, service.peer(&chat_id)?).await? else {
        return Ok(json!({"call":false}));
    };
    let tl::enums::phone::GroupCall::Call(group) = client
        .invoke(&phone::GetGroupCall { call, limit: 1 })
        .await
        .map_err(err)?;
    match group.call {
        tl::enums::GroupCall::Call(call) => {
            Ok(json!({"call":true,"participants":call.participants_count}))
        }
        _ => Ok(json!({"call":false})),
    }
}

fn media(video: bool) -> Result<(MediaDescription, MediaDescription), String> {
    let devices = NTgCalls::get_media_devices().map_err(|e| e.to_string())?;
    let microphone = devices
        .microphone
        .first()
        .ok_or("No microphone found.")?
        .metadata
        .clone();
    let speaker = devices
        .speaker
        .first()
        .ok_or("No speaker found.")?
        .metadata
        .clone();
    let mic = AudioDescription {
        media_source: MediaSource::Device,
        input: microphone,
        sample_rate: 48000,
        channel_count: 2,
        keep_open: true,
        bitrate: None,
        format: None,
        max_delay_ms: None,
    };
    let playback = AudioDescription {
        media_source: MediaSource::Device,
        input: speaker,
        sample_rate: 48000,
        channel_count: 2,
        keep_open: true,
        bitrate: None,
        format: None,
        max_delay_ms: None,
    };
    let camera = if video {
        Some(VideoDescription {
            media_source: MediaSource::Device,
            width: 640,
            height: 480,
            fps: 30,
            input: devices
                .camera
                .first()
                .ok_or("No camera found.")?
                .metadata
                .clone(),
            keep_open: true,
            format: None,
            decoder: None,
            encoder: None,
            hdr: None,
            adaptive_fps: Some(true),
        })
    } else {
        None
    };
    Ok((
        MediaDescription {
            microphone: Some(mic),
            speaker: None,
            camera,
            screen: None,
        },
        MediaDescription {
            microphone: Some(playback),
            speaker: None,
            camera: None,
            screen: None,
        },
    ))
}

async fn run(
    client: Client,
    peer: PeerRef,
    create: bool,
    video: bool,
    window: &Window,
    tx: UnboundedSender<Event>,
    mut rx: tokio::sync::mpsc::UnboundedReceiver<Event>,
) -> Result<(), String> {
    let id = peer.id.bot_api_dialog_id().ok_or("Invalid group.")?;
    let (capture, playback) = media(video)?;
    let mut engine = NTgCalls::new();
    engine.on_connection_change(move |_, info| {
        let _ = tx.send(Event::Network(info.state));
    });
    let data = engine.create_call(id).await.map_err(err)?;
    let payload: Value = serde_json::from_str(&data).map_err(err)?;
    let source = payload["ssrc"].as_i64().ok_or("No call audio source.")? as i32;
    engine
        .set_stream_sources(id, StreamMode::Capture, &capture)
        .await
        .map_err(err)?;
    engine
        .set_stream_sources(id, StreamMode::Playback, &playback)
        .await
        .map_err(err)?;
    let call = if create {
        let result = client
            .invoke(&phone::CreateGroupCall {
                rtmp_stream: false,
                peer: peer.into(),
                random_id: getrandom::u32().map_err(err)? as i32,
                title: None,
                schedule_date: None,
            })
            .await
            .map_err(err)?;
        updates(result)
            .into_iter()
            .find_map(|u| {
                let tl::enums::Update::GroupCall(u) = u else {
                    return None;
                };
                let tl::enums::GroupCall::Call(c) = u.call else {
                    return None;
                };
                Some(
                    tl::types::InputGroupCall {
                        id: c.id,
                        access_hash: c.access_hash,
                    }
                    .into(),
                )
            })
            .ok_or("Telegram did not return a group call.")?
    } else {
        active_call(&client, peer)
            .await?
            .ok_or("No active group call.")?
    };
    let result = client
        .invoke(&phone::JoinGroupCall {
            muted: false,
            video_stopped: !video,
            call: call.clone(),
            join_as: tl::enums::InputPeer::PeerSelf,
            invite_hash: None,
            public_key: None,
            block: None,
            params: tl::types::DataJson { data }.into(),
        })
        .await
        .map_err(err)?;
    let session = async {
        let params = updates(result)
            .into_iter()
            .find_map(|u| {
                let tl::enums::Update::GroupCallConnection(u) = u else {
                    return None;
                };
                let tl::enums::DataJson::Json(params) = u.params;
                (!u.presentation).then_some(params.data)
            })
            .ok_or("Telegram did not return connection details.")?;
        engine.connect(id, &params, false).await.map_err(err)?;
        let mut connected = false;
        loop {
            let event = if connected {
                rx.recv().await
            } else {
                tokio::time::timeout(std::time::Duration::from_secs(40), rx.recv())
                    .await
                    .map_err(|_| "Call timed out.")?
            };
            match event {
                None | Some(Event::Leave) => return Ok::<(), String>(()),
                Some(Event::Network(ConnectionState::Connected)) => {
                    connected = true;
                    let _ =
                        window.emit_to(window.label(), "group-call", json!({"stage":"connected"}));
                }
                Some(Event::Network(ConnectionState::Connecting)) => {}
                Some(Event::Network(_)) => return Err("Group call disconnected.".into()),
                Some(Event::Mute(muted)) => {
                    if muted {
                        engine.mute(id).await
                    } else {
                        engine.unmute(id).await
                    }
                    .map_err(err)?;
                    let _ = window.emit_to(window.label(), "group-call", json!({"muted":muted}));
                }
            }
        }
    }
    .await;
    let _ = engine.stop(id).await;
    client
        .invoke(&phone::LeaveGroupCall { call, source })
        .await
        .map_err(err)?;
    session
}

#[tauri::command]
pub async fn group_call(
    action: String,
    chat_id: String,
    video: bool,
    service: Account,
    window: Window,
) -> Result<(), String> {
    let peer = service.peer(&chat_id)?;
    if !matches!(peer.id.kind(), PeerKind::Chat | PeerKind::Channel) {
        return Err("Select a group or channel.".into());
    }
    let client = service.client().await?;
    let mut slot = service.group_call.lock().unwrap();
    if !matches!(action.as_str(), "start" | "join") {
        let event = match action.as_str() {
            "leave" => Event::Leave,
            "mute" | "unmute" => Event::Mute(action == "mute"),
            _ => return Err("Invalid group call action.".into()),
        };
        return slot
            .as_ref()
            .ok_or("No active group call.")?
            .send(event)
            .map_err(|_| "Call ended.".into());
    }
    if slot.as_ref().is_some_and(|tx| !tx.is_closed()) {
        return Err("A group call is already active.".into());
    }
    let (tx, rx) = unbounded_channel();
    let sender = tx.clone();
    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .map_err(err)?;
    std::thread::Builder::new()
        .name("opal-group-call".into())
        .spawn(move || {
            let result = runtime.block_on(run(
                client,
                peer,
                action == "start",
                video,
                &window,
                sender,
                rx,
            ));
            let _ = window.emit_to(
                window.label(),
                "group-call",
                json!({"stage":"ended","error":result.err()}),
            );
        })
        .map_err(err)?;
    *slot = Some(tx);
    Ok(())
}
