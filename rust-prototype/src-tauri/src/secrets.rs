use super::{Account, tl};
use serde::Serialize;

#[derive(Clone, Serialize)]
pub struct SecretChat {
    id: i32,
    user_id: i64,
}

#[tauri::command]
pub fn secret_chats(service: Account) -> Vec<SecretChat> {
    service.secrets.lock().unwrap().values().cloned().collect()
}

pub fn handle_update(service: &Account, chat: tl::enums::EncryptedChat) {
    let mut requests = service.secrets.lock().unwrap();
    match chat {
        tl::enums::EncryptedChat::Requested(request) => {
            requests.insert(
                request.id,
                SecretChat {
                    id: request.id,
                    user_id: request.admin_id,
                },
            );
        }
        other => {
            requests.remove(&other.id());
        }
    }
}
