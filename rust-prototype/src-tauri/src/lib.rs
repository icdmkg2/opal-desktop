use std::{collections::HashMap, path::PathBuf, sync::Mutex};

use grammers_client::{
    Client, SignInError,
    client::{LoginToken, PasswordToken},
    message::Message,
    peer::Peer,
    tl,
};
use grammers_mtsender::SenderPool;
use grammers_session::{storages::SqliteSession, types::PeerRef};
use serde::Serialize;
use tauri::{Manager, State};

struct TelegramService {
    api_id: Option<i32>,
    api_hash: Option<String>,
    session_path: PathBuf,
    client: Mutex<Option<Client>>,
    login_token: Mutex<Option<LoginToken>>,
    password_token: Mutex<Option<PasswordToken>>,
    peers: Mutex<HashMap<String, PeerRef>>,
}

impl TelegramService {
    fn new(session_path: PathBuf) -> Self {
        Self {
            api_id: std::env::var("TG_ID")
                .ok()
                .and_then(|value| value.parse().ok()),
            api_hash: std::env::var("TG_HASH").ok(),
            session_path,
            client: Mutex::new(None),
            login_token: Mutex::new(None),
            password_token: Mutex::new(None),
            peers: Mutex::new(HashMap::new()),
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
}

#[derive(Serialize)]
struct RemoteMessage {
    id: i32,
    text: String,
    outgoing: bool,
    sender: Option<String>,
    timestamp: i64,
}

fn body(message: &Message) -> String {
    if message.text().is_empty() {
        if message.media().is_some() {
            "Media attachment"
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
        Self {
            id: message.id(),
            text: body(&message),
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
async fn list_chats(
    limit: usize,
    service: State<'_, TelegramService>,
) -> Result<Vec<RemoteChat>, String> {
    let client = service.client().await?;
    let mut dialogs = client.iter_dialogs();
    let mut chats = Vec::new();
    let mut peers = HashMap::new();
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
        chats.push(RemoteChat {
            id,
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
    service.peers.lock().unwrap().extend(peers);
    Ok(chats)
}

#[tauri::command]
async fn list_messages(
    chat_id: String,
    before: Option<i32>,
    service: State<'_, TelegramService>,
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
    service: State<'_, TelegramService>,
) -> Result<RemoteMessage, String> {
    if text.trim().is_empty() {
        return Err("Enter a message.".into());
    }
    let client = service.client().await?;
    client
        .send_message(service.peer(&chat_id)?, text.trim())
        .await
        .map(RemoteMessage::from)
        .map_err(|e| e.to_string())
}

#[tauri::command]
async fn auth_state(service: State<'_, TelegramService>) -> Result<AuthState, String> {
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
async fn request_login_code(
    phone: String,
    service: State<'_, TelegramService>,
) -> Result<String, String> {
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
async fn submit_login_code(
    code: String,
    service: State<'_, TelegramService>,
) -> Result<AuthState, String> {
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
async fn submit_password(
    password: String,
    service: State<'_, TelegramService>,
) -> Result<AuthState, String> {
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
            app.manage(TelegramService::new(data_dir.join("telegram.session")));
            Ok(())
        })
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![
            auth_state,
            request_login_code,
            submit_login_code,
            submit_password,
            list_chats,
            list_messages,
            send_message
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
