mod accounts;
mod actions;
mod bots;
mod calls;
mod files;
mod group_calls;
mod live;
mod payments;
mod preferences;
mod secrets;
mod stickers;
mod stories;

use std::{collections::HashMap, path::PathBuf, sync::Mutex};

use accounts::Account;
use grammers_client::{
    Client, SignInError,
    client::{LoginToken, PasswordToken},
    media::{ChatPhoto, Media},
    message::{InputMessage, Message},
    peer::Peer,
    tl,
};
use grammers_mtsender::SenderPool;
use grammers_session::{storages::SqliteSession, types::PeerRef};
use serde::Serialize;
use tauri::Manager;

struct TelegramService {
    calls: Mutex<Option<tokio::sync::mpsc::UnboundedSender<calls::Event>>>,
    group_call: Mutex<Option<tokio::sync::mpsc::UnboundedSender<group_calls::Event>>>,
    api_id: Option<i32>,
    api_hash: Option<String>,
    session_path: PathBuf,
    client: Mutex<Option<Client>>,
    login_token: Mutex<Option<LoginToken>>,
    password_token: Mutex<Option<PasswordToken>>,
    updates: Mutex<Option<tokio::sync::mpsc::Receiver<grammers_session::updates::UpdatesLike>>>,
    photos: Mutex<HashMap<String, ChatPhoto>>,
    pending: Mutex<HashMap<String, PathBuf>>,
    peers: Mutex<HashMap<String, PeerRef>>,
    stickers: Mutex<HashMap<String, tl::enums::InputDocument>>,
    secrets: Mutex<HashMap<i32, secrets::SecretChat>>,
}

impl TelegramService {
    fn new(session_path: PathBuf) -> Self {
        Self {
            calls: Mutex::new(None),
            group_call: Mutex::new(None),
            api_id: std::env::var("TG_ID")
                .ok()
                .and_then(|value| value.parse().ok()),
            api_hash: std::env::var("TG_HASH").ok(),
            session_path,
            client: Mutex::new(None),
            login_token: Mutex::new(None),
            password_token: Mutex::new(None),
            updates: Mutex::new(None),
            photos: Mutex::new(HashMap::new()),
            pending: Mutex::new(HashMap::new()),
            peers: Mutex::new(HashMap::new()),
            stickers: Mutex::new(HashMap::new()),
            secrets: Mutex::new(HashMap::new()),
        }
    }

    fn configured(&self) -> bool {
        self.api_id.is_some() && self.api_hash.as_ref().is_some_and(|hash| !hash.is_empty())
    }

    async fn client(&self) -> Result<Client, String> {
        if !self.configured() {
            return Err("Set TG_ID and TG_HASH before starting the app".to_owned());
        }
        if let Some(client) = self.client.lock().expect("client lock poisoned").clone() {
            return Ok(client);
        }
        let session = SqliteSession::open(&self.session_path)
            .await
            .map_err(|error| error.to_string())?;
        let pool = SenderPool::new(std::sync::Arc::new(session), self.api_id.unwrap());
        let client = Client::new(pool.handle);
        *self.updates.lock().unwrap() = Some(pool.updates);
        tauri::async_runtime::spawn(pool.runner.run());
        *self.client.lock().expect("client lock poisoned") = Some(client.clone());
        Ok(client)
    }
}

#[derive(Serialize)]
struct AuthState {
    configured: bool,
    authorized: bool,
    stage: &'static str,
    user_name: Option<String>,
}

#[derive(Serialize)]
struct RemoteChat {
    id: String,
    title: String,
    subtitle: String,
    preview: String,
    updated_at: Option<i64>,
    unread: i32,
    broadcast: bool,
    kind: &'static str,
    pinned: bool,
    muted: bool,
    archived: bool,
    photo: Option<String>,
    top: i32,
    read_outbox: i32,
    read_inbox: i32,
    channel: bool,
}

#[derive(Serialize)]
struct RemoteMessage {
    id: i32,
    text: String,
    outgoing: bool,
    sender: Option<String>,
    timestamp: i64,
    attachment: Option<files::Attachment>,
    reply: Option<i32>,
    edited: bool,
    protected: bool,
    reactions: Vec<actions::Reaction>,
    buttons: Vec<actions::BotButton>,
    entities: Vec<serde_json::Value>,
}

fn body(message: &Message) -> String {
    if let Some(label) = calls::description(message) {
        return label;
    }
    if message.fmt_entities().is_some_and(|entities| {
        entities
            .iter()
            .any(|e| matches!(e, tl::enums::MessageEntity::Spoiler(_)))
    }) {
        return "Spoiler".into();
    }
    if message.text().is_empty() {
        if message.media().is_some() {
            match message.media() {
                Some(Media::Photo(_)) => "Photo",
                Some(Media::Sticker(_)) => "Sticker",
                Some(Media::Document(d)) if d.raw.voice => "Voice message",
                Some(Media::Document(d)) if d.raw.video => "Video",
                Some(Media::Document(_)) => "File",
                Some(Media::Poll(_)) => "Poll",
                Some(Media::Contact(_)) => "Contact",
                Some(Media::Geo(_) | Media::Venue(_)) => "Location",
                _ => "Media attachment",
            }
        } else {
            "Service or unsupported message"
        }
        .into()
    } else {
        message.text().to_owned()
    }
}

impl From<Message> for RemoteMessage {
    fn from(message: Message) -> Self {
        let attachment = files::attachment(&message);
        Self {
            id: message.id(),
            protected: files::protected(&message),
            reply: message.reply_to_message_id(),
            edited: matches!(&message.raw, tl::enums::Message::Message(m) if m.edit_date.is_some() && !m.edit_hide),
            reactions: actions::reactions(&message),
            buttons: actions::buttons(&message),
            entities: actions::entities(&message),
            text: if attachment.is_some() || !message.text().is_empty() {
                message.text().to_owned()
            } else {
                body(&message)
            },
            attachment,
            outgoing: message.outgoing(),
            sender: message.sender().and_then(Peer::name).map(str::to_owned),
            timestamp: message.date().as_second(),
        }
    }
}

impl TelegramService {
    fn peer(&self, id: &str) -> Result<PeerRef, String> {
        self.peers
            .lock()
            .unwrap()
            .get(id)
            .copied()
            .ok_or_else(|| "Refresh your chat list.".into())
    }
}

#[tauri::command]
async fn list_chats(limit: usize, service: Account) -> Result<Vec<RemoteChat>, String> {
    let client = service.client().await?;
    let mut dialogs = client.iter_dialogs();
    let mut chats = Vec::new();
    let mut peers = HashMap::new();
    let mut photos = HashMap::new();
    while chats.len() < limit.min(1000) {
        let Some(dialog) = dialogs.next().await.map_err(|error| error.to_string())? else {
            break;
        };
        let tl::enums::Dialog::Dialog(raw) = &dialog.raw else {
            continue;
        };
        let peer = dialog.peer();
        let id = peer.id().to_string();
        let Some(reference) = peer.to_ref().await.map_err(|error| error.to_string())? else {
            continue;
        };
        peers.insert(id.clone(), reference);
        let (title, kind) = match peer {
            Peer::User(user) if user.is_self() => ("Saved Messages".to_owned(), "Personal notes"),
            Peer::User(user) => (user.full_name(), "Private chat"),
            Peer::Group(_) => (peer.name().unwrap_or("Group").to_owned(), "Group"),
            _ => (peer.name().unwrap_or("Channel").to_owned(), "Channel"),
        };
        let last = dialog.last_message.as_ref();
        let photo = peer.photo(false).await.ok().flatten().and_then(|p| {
            let tl::enums::InputFileLocation::InputPeerPhotoFileLocation(ref loc) = p.raw else {
                return None;
            };
            let key = format!("{id}/{}", loc.photo_id);
            photos.insert(key.clone(), p);
            Some(key)
        });
        let tl::enums::PeerNotifySettings::Settings(settings) = &raw.notify_settings;
        chats.push(RemoteChat {
            id,
            kind,
            photo,
            pinned: raw.pinned,
            archived: raw.folder_id == Some(1),
            muted: settings.mute_until.is_some_and(|t| {
                t as i64
                    > std::time::SystemTime::now()
                        .duration_since(std::time::UNIX_EPOCH)
                        .unwrap_or_default()
                        .as_secs() as i64
            }),
            top: raw.top_message,
            read_outbox: raw.read_outbox_max_id,
            read_inbox: raw.read_inbox_max_id,
            channel: reference.id.kind() == grammers_session::types::PeerKind::Channel,
            title: if title.is_empty() {
                "Deleted account".into()
            } else {
                title
            },
            subtitle: peer
                .username()
                .map(|u| format!("@{u}"))
                .unwrap_or_else(|| kind.into()),
            preview: last.map(body).unwrap_or_default(),
            updated_at: last.map(|m| m.date().as_second()),
            unread: raw.unread_count,
            broadcast: matches!(peer, Peer::Channel(_)),
        });
    }
    *service.photos.lock().unwrap() = photos;
    service.peers.lock().unwrap().extend(peers);
    Ok(chats)
}

#[tauri::command]
async fn list_messages(
    chat_id: String,
    before: Option<i32>,
    service: Account,
) -> Result<Vec<RemoteMessage>, String> {
    let client = service.client().await?;
    let mut messages = client
        .iter_messages(service.peer(&chat_id)?)
        .offset_id(before.unwrap_or(0))
        .limit(50);
    let mut result = Vec::new();
    while let Some(message) = messages.next().await.map_err(|error| error.to_string())? {
        result.push(RemoteMessage::from(message));
    }
    result.reverse();
    Ok(result)
}

#[tauri::command]
async fn send_message(
    chat_id: String,
    text: String,
    reply: Option<i32>,
    attachment: Option<String>,
    as_photo: bool,
    silent: bool,
    service: Account,
) -> Result<RemoteMessage, String> {
    if text.trim().is_empty() && attachment.is_none() {
        return Err("Enter a message.".into());
    }
    let client = service.client().await?;
    let mut input = InputMessage::new()
        .text(text.trim())
        .reply_to(reply)
        .silent(silent);
    if let Some(key) = &attachment {
        let path = service
            .pending
            .lock()
            .unwrap()
            .get(key)
            .cloned()
            .ok_or("Choose the file again.")?;
        let file = client.upload_file(path).await.map_err(|e| e.to_string())?;
        input = if as_photo {
            input.photo(file)
        } else {
            input.document(file)
        };
    }
    let sent = client
        .send_message(service.peer(&chat_id)?, input)
        .await
        .map_err(|e| e.to_string())?;
    if let Some(key) = attachment {
        service.pending.lock().unwrap().remove(&key);
    }
    Ok(sent.into())
}

#[tauri::command]
async fn auth_state(service: Account) -> Result<AuthState, String> {
    if !service.configured() {
        return Ok(AuthState {
            configured: false,
            authorized: false,
            stage: "configuration",
            user_name: None,
        });
    }
    let client = service.client().await?;
    let authorized = client
        .is_authorized()
        .await
        .map_err(|error| error.to_string())?;
    let user_name = if authorized {
        client
            .get_me()
            .await
            .ok()
            .map(|user| user.first_name().unwrap_or("Telegram").to_owned())
    } else {
        None
    };
    Ok(AuthState {
        configured: true,
        authorized,
        stage: if authorized { "ready" } else { "phone" },
        user_name,
    })
}

#[tauri::command]
async fn request_login_code(phone: String, service: Account) -> Result<String, String> {
    let client = service.client().await?;
    let api_hash = service.api_hash.as_deref().unwrap();
    let token = client
        .request_login_code(phone.trim(), api_hash)
        .await
        .map_err(|error| error.to_string())?;
    *service
        .login_token
        .lock()
        .expect("login token lock poisoned") = Some(token);
    Ok("code_requested".to_owned())
}

#[tauri::command]
async fn submit_login_code(code: String, service: Account) -> Result<AuthState, String> {
    let client = service.client().await?;
    let token = service
        .login_token
        .lock()
        .expect("login token lock poisoned")
        .take()
        .ok_or_else(|| "Request a login code first".to_owned())?;
    match client.sign_in(&token, code.trim()).await {
        Ok(user) => Ok(AuthState {
            configured: true,
            authorized: true,
            stage: "ready",
            user_name: Some(user.first_name().unwrap_or("Telegram").to_owned()),
        }),
        Err(SignInError::PasswordRequired(token)) => {
            *service
                .password_token
                .lock()
                .expect("password token lock poisoned") = Some(token);
            Ok(AuthState {
                configured: true,
                authorized: false,
                stage: "password",
                user_name: None,
            })
        }
        Err(error) => {
            *service.login_token.lock().unwrap() = Some(token);
            Err(error.to_string())
        }
    }
}

#[tauri::command]
async fn submit_password(password: String, service: Account) -> Result<AuthState, String> {
    let client = service.client().await?;
    let token = service
        .password_token
        .lock()
        .expect("password token lock poisoned")
        .take()
        .ok_or_else(|| "Request a login code first".to_owned())?;
    let user = match client.check_password(token, password).await {
        Ok(user) => user,
        Err(SignInError::InvalidPassword(retry)) => {
            *service.password_token.lock().unwrap() = Some(retry);
            return Err("Incorrect password. Try again.".into());
        }
        Err(error) => return Err(error.to_string()),
    };
    Ok(AuthState {
        configured: true,
        authorized: true,
        stage: "ready",
        user_name: Some(user.first_name().unwrap_or("Telegram").to_owned()),
    })
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .setup(|app| {
            let data_dir = app.path().app_data_dir()?;
            std::fs::create_dir_all(&data_dir)?;
            app.manage(accounts::Accounts::default());
            Ok(())
        })
        .on_window_event(|window, event| {
            if matches!(event, tauri::WindowEvent::Destroyed) {
                accounts::release(window);
            }
        })
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![
            bots::bot_button,
            calls::call_control,
            calls::call_history,
            group_calls::group_call,
            group_calls::group_call_info,
            accounts::open_account,
            files::send_voice,
            payments::payment_form,
            payments::pay_stars,
            secrets::secret_chats,
            stickers::sticker_sets,
            stickers::sticker_set,
            stickers::send_sticker,
            stories::stories,
            stories::story_preview,
            stories::story_media,
            stories::story_action,
            stories::post_story,
            auth_state,
            request_login_code,
            submit_login_code,
            submit_password,
            list_chats,
            list_messages,
            send_message,
            live::subscribe,
            live::mark_read,
            files::get_avatar,
            files::get_media,
            files::choose_file,
            files::forget_file,
            actions::search,
            actions::update_message,
            actions::change_chat,
            actions::profile,
            actions::edit_profile,
            actions::devices,
            actions::sign_out,
            preferences::privacy,
            preferences::set_privacy,
            preferences::contacts,
            preferences::typing,
            actions::find_user
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
