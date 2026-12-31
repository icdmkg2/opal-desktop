use serde::Serialize;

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
fn send_message(text: String) -> Result<String, String> {
    let message = text.trim();
    if message.is_empty() {
        return Err("Message cannot be empty".to_owned());
    }
    Ok(message.to_owned())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_opener::init())
        .invoke_handler(tauri::generate_handler![prototype_status, send_message])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}
