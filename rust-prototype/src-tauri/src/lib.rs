use std::{
    fs,
    path::PathBuf,
    sync::Mutex,
    time::{SystemTime, UNIX_EPOCH},
};

use serde::{Deserialize, Serialize};
use tauri::{Manager, State};

#[derive(Clone, Serialize, Deserialize)]
struct Chat {
    id: String,
    title: String,
    subtitle: String,
    avatar: String,
    accent: String,
    preview: String,
    updated_at: String,
    unread: u32,
}

#[derive(Clone, Serialize, Deserialize)]
struct Message {
    id: u64,
    chat_id: String,
    text: String,
    outgoing: bool,
    timestamp: String,
}

#[derive(Serialize, Deserialize)]
struct Store {
    chats: Vec<Chat>,
    messages: Vec<Message>,
    next_message_id: u64,
}

struct MessageService {
    store: Mutex<Store>,
    path: PathBuf,
}

impl MessageService {
    fn new(data_dir: PathBuf) -> Self {
        let path = data_dir.join("messages.json");
        let store = fs::read_to_string(&path)
            .ok()
            .and_then(|contents| serde_json::from_str(&contents).ok())
            .unwrap_or_else(Self::default_store);
        Self {
            store: Mutex::new(store),
            path,
        }
    }

    fn default_store() -> Store {
        Store {
            chats: vec![
                Chat {
                    id: "saved".to_owned(),
                    title: "Saved Messages".to_owned(),
                    subtitle: "your personal cloud".to_owned(),
                    avatar: "S".to_owned(),
                    accent: "#6c8cff".to_owned(),
                    preview: "A safe place to start".to_owned(),
                    updated_at: "now".to_owned(),
                    unread: 0,
                },
                Chat {
                    id: "rust".to_owned(),
                    title: "Rust Rewrite".to_owned(),
                    subtitle: "online".to_owned(),
                    avatar: "R".to_owned(),
                    accent: "#eb6b9a".to_owned(),
                    preview: "Let’s build something fast.".to_owned(),
                    updated_at: "10:42".to_owned(),
                    unread: 2,
                },
                Chat {
                    id: "telegram".to_owned(),
                    title: "Telegram Desktop".to_owned(),
                    subtitle: "last seen recently".to_owned(),
                    avatar: "T".to_owned(),
                    accent: "#45a6e8".to_owned(),
                    preview: "Cross-platform notes".to_owned(),
                    updated_at: "09:18".to_owned(),
                    unread: 0,
                },
            ],
            messages: vec![
                Message {
                    id: 1,
                    chat_id: "rust".to_owned(),
                    text: "Let’s build something fast.".to_owned(),
                    outgoing: false,
                    timestamp: "10:42".to_owned(),
                },
                Message {
                    id: 2,
                    chat_id: "rust".to_owned(),
                    text: "A Rust core with a focused desktop UI sounds good.".to_owned(),
                    outgoing: true,
                    timestamp: "10:43".to_owned(),
                },
            ],
            next_message_id: 3,
        }
    }

    fn persist(&self, store: &Store) {
        if let Some(parent) = self.path.parent() {
            let _ = fs::create_dir_all(parent);
        }
        if let Ok(contents) = serde_json::to_string_pretty(store) {
            let _ = fs::write(&self.path, contents);
        }
    }

    fn chats(&self) -> Vec<Chat> {
        self.store
            .lock()
            .expect("message service lock poisoned")
            .chats
            .clone()
    }

    fn messages(&self, chat_id: &str) -> Vec<Message> {
        self.store
            .lock()
            .expect("message service lock poisoned")
            .messages
            .iter()
            .filter(|message| message.chat_id == chat_id)
            .cloned()
            .collect()
    }

    fn send(&self, chat_id: String, text: String) -> Result<Message, String> {
        let text = text.trim();
        if text.is_empty() {
            return Err("Message cannot be empty".to_owned());
        }
        let mut store = self.store.lock().expect("message service lock poisoned");
        if !store.chats.iter().any(|chat| chat.id == chat_id) {
            return Err("Chat not found".to_owned());
        }
        let timestamp = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|time| time.as_secs().to_string())
            .unwrap_or_else(|_| "0".to_owned());
        let message = Message {
            id: store.next_message_id,
            chat_id: chat_id.clone(),
            text: text.to_owned(),
            outgoing: true,
            timestamp,
        };
        store.next_message_id += 1;
        if let Some(chat) = store.chats.iter_mut().find(|chat| chat.id == chat_id) {
            chat.preview = text.to_owned();
            chat.updated_at = "now".to_owned();
        }
        store.messages.push(message.clone());
        self.persist(&store);
        Ok(message)
    }
}

#[derive(Serialize)]
struct PrototypeStatus {
    name: &'static str,
    backend: &'static str,
    transport: &'static str,
}

#[tauri::command]
fn prototype_status() -> PrototypeStatus {
    PrototypeStatus {
        name: "Rust rewrite prototype",
        backend: "Rust + Tauri 2",
        transport: "Local Rust service",
    }
}

#[tauri::command]
fn list_chats(service: State<'_, MessageService>) -> Vec<Chat> {
    service.chats()
}

#[tauri::command]
fn list_messages(chat_id: String, service: State<'_, MessageService>) -> Vec<Message> {
    service.messages(&chat_id)
}

#[tauri::command]
fn send_message(
    chat_id: String,
    text: String,
    service: State<'_, MessageService>,
) -> Result<Message, String> {
    service.send(chat_id, text)
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .setup(|app| {
            let data_dir = app
                .path()
                .app_data_dir()
                .unwrap_or_else(|_| PathBuf::from(".rust-prototype"));
            app.manage(MessageService::new(data_dir));
            Ok(())
        })
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![
            prototype_status,
            list_chats,
            list_messages,
            send_message
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
