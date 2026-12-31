use std::sync::{
    atomic::{AtomicU64, Ordering},
    Mutex,
};

use serde::Serialize;
use tauri::State;

#[derive(Clone, Serialize)]
struct Message {
    id: u64,
    text: String,
    incoming: bool,
}

struct MessageService {
    messages: Mutex<Vec<Message>>,
    next_id: AtomicU64,
}

impl MessageService {
    fn new() -> Self {
        Self {
            messages: Mutex::new(vec![Message {
                id: 1,
                text: "The first milestone is a small, cross-platform shell.".to_owned(),
                incoming: true,
            }]),
            next_id: AtomicU64::new(2),
        }
    }

    fn list(&self) -> Vec<Message> {
        self.messages
            .lock()
            .expect("message service lock poisoned")
            .clone()
    }

    fn send(&self, text: String) -> Result<Message, String> {
        let text = text.trim();
        if text.is_empty() {
            return Err("Message cannot be empty".to_owned());
        }
        let message = Message {
            id: self.next_id.fetch_add(1, Ordering::Relaxed),
            text: text.to_owned(),
            incoming: false,
        };
        self.messages
            .lock()
            .expect("message service lock poisoned")
            .push(message.clone());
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
        transport: "Tauri commands",
    }
}

#[tauri::command]
fn list_messages(service: State<'_, MessageService>) -> Vec<Message> {
    service.list()
}

#[tauri::command]
fn send_message(
    text: String,
    service: State<'_, MessageService>,
) -> Result<Message, String> {
    service.send(text)
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .manage(MessageService::new())
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![
            prototype_status,
            list_messages,
            send_message
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
