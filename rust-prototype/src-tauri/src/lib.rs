use std::{
    collections::HashMap,
    path::PathBuf,
    sync::Mutex,
};

use grammers_client::{client::{LoginToken, PasswordToken}, Client, SignInError};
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
            api_id: std::env::var("TG_ID").ok().and_then(|value| value.parse().ok()),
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
    avatar: String,
    accent: String,
    preview: String,
    updated_at: String,
    unread: u32,
}

#[derive(Serialize)]
struct RemoteMessage {
    id: i32,
    text: String,
    outgoing: bool,
    timestamp: String,
}

#[tauri::command]
async fn list_chats(service: State<'_, TelegramService>) -> Result<Vec<RemoteChat>, String> {
    let client = service.client().await?;
    if !client.is_authorized().await.map_err(|error| error.to_string())? {
        return Err("Sign in before loading chats".to_owned());
    }
    let mut dialogs = client.iter_dialogs();
    let mut chats = Vec::new();
    let mut peers = HashMap::new();
    while let Some(dialog) = dialogs.next().await.map_err(|error| error.to_string())? {
        let peer = dialog.peer();
        let id = peer
            .id()
            .bot_api_dialog_id()
            .map(|id| id.to_string())
            .unwrap_or_else(|| peer.id().to_string());
        if let Some(peer_ref) = peer.to_ref().await.map_err(|error| error.to_string())? {
            peers.insert(id.clone(), peer_ref);
        }
        let title = peer.name().unwrap_or("Telegram chat").to_owned();
        let preview = dialog
            .last_message
            .as_ref()
            .map(|message| message.text().to_owned())
            .unwrap_or_default();
        chats.push(RemoteChat {
            id,
            avatar: title.chars().next().unwrap_or('T').to_string(),
            title,
            subtitle: "Telegram".to_owned(),
            accent: "#3390ec".to_owned(),
            preview,
            updated_at: String::new(),
            unread: 0,
        });
        if chats.len() == 100 {
            break;
        }
    }
    *service.peers.lock().expect("peer lock poisoned") = peers;
    Ok(chats)
}

#[tauri::command]
async fn list_messages(
    chat_id: String,
    service: State<'_, TelegramService>,
) -> Result<Vec<RemoteMessage>, String> {
    let client = service.client().await?;
    let peer = service
        .peers
        .lock()
        .expect("peer lock poisoned")
        .get(&chat_id)
        .cloned()
        .ok_or_else(|| "Load the chat list first".to_owned())?;
    let mut messages = client.iter_messages(peer).limit(100);
    let mut result = Vec::new();
    while let Some(message) = messages.next().await.map_err(|error| error.to_string())? {
        result.push(RemoteMessage {
            id: message.id(),
            text: message.text().to_owned(),
            outgoing: message.outgoing(),
            timestamp: message.date().to_string(),
        });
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
    let client = service.client().await?;
    let peer = service
        .peers
        .lock()
        .expect("peer lock poisoned")
        .get(&chat_id)
        .cloned()
        .ok_or_else(|| "Load the chat list first".to_owned())?;
    let message = client
        .send_message(peer, text.trim())
        .await
        .map_err(|error| error.to_string())?;
    Ok(RemoteMessage {
        id: message.id(),
        text: message.text().to_owned(),
        outgoing: true,
        timestamp: message.date().to_string(),
    })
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
    let authorized = client.is_authorized().await.map_err(|error| error.to_string())?;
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
    *service.login_token.lock().expect("login token lock poisoned") = Some(token);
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
            *service.password_token.lock().expect("password token lock poisoned") = Some(token);
            Ok(AuthState {
                configured: true,
                authorized: false,
                stage: "password",
                user_name: None,
            })
        }
        Err(error) => Err(error.to_string()),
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
    let user = client
        .check_password(token, password)
        .await
        .map_err(|error| error.to_string())?;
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
            let data_dir = app
                .path()
                .app_data_dir()
                .unwrap_or_else(|_| PathBuf::from(".rust-prototype"));
            let _ = std::fs::create_dir_all(&data_dir);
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
