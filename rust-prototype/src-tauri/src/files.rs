use super::{ChatPhoto, Media, Message, Serialize, State, TelegramService, tl};
use rfd::AsyncFileDialog;
use std::sync::atomic::{AtomicUsize, Ordering};
use tauri::ipc::Response;

const MAX_INLINE: usize = 32 * 1024 * 1024;

#[derive(Serialize)]
pub struct Attachment {
    name: String,
    mime: String,
    size: Option<usize>,
    spoiler: bool,
}

pub fn protected(message: &Message) -> bool {
    matches!(&message.raw, tl::enums::Message::Message(m) if m.noforwards)
}

pub fn attachment(message: &Message) -> Option<Attachment> {
    let file = match message.media()? {
        Media::Photo(p) if p.raw.ttl_seconds.is_none() => {
            return Some(Attachment {
                name: format!("Photo-{}.jpg", message.id()),
                mime: "image/jpeg".into(),
                size: p.size(),
                spoiler: p.is_spoiler(),
            });
        }
        Media::Document(d) => d,
        Media::Sticker(s) => s.document,
        _ => return None,
    };
    if file.raw.ttl_seconds.is_some() {
        return None;
    }
    Some(Attachment {
        name: file
            .name()
            .unwrap_or(if file.raw.voice {
                "Voice message.ogg"
            } else {
                "Attachment"
            })
            .to_owned(),
        mime: file
            .mime_type()
            .unwrap_or("application/octet-stream")
            .to_owned(),
        size: file.size(),
        spoiler: file.is_spoiler(),
    })
}

async fn bytes(
    mut download: grammers_client::client::DownloadIter,
    limit: usize,
) -> Result<Response, String> {
    let mut data = Vec::new();
    while let Some(chunk) = download.next().await.map_err(|e| e.to_string())? {
        if data.len() + chunk.len() > limit {
            return Err("Too large for an inline preview. Save the file instead.".into());
        }
        data.extend(chunk);
    }
    Ok(Response::new(data))
}

#[tauri::command]
pub async fn get_avatar(
    key: String,
    service: State<'_, TelegramService>,
) -> Result<Response, String> {
    let photo: ChatPhoto = service
        .photos
        .lock()
        .unwrap()
        .get(&key)
        .cloned()
        .ok_or("No photo")?;
    bytes(service.client().await?.iter_download(&photo), 1024 * 1024).await
}

#[tauri::command]
pub async fn get_media(
    chat_id: String,
    id: i32,
    save: bool,
    service: State<'_, TelegramService>,
) -> Result<Response, String> {
    let client = service.client().await?;
    let message = client
        .get_messages_by_id(service.peer(&chat_id)?, &[id])
        .await
        .map_err(|e| e.to_string())?
        .pop()
        .flatten()
        .ok_or("Message no longer available.")?;
    let info = attachment(&message).ok_or("No downloadable media.")?;
    let media = message.media().ok_or("No attachment.")?;
    if save {
        if protected(&message) {
            return Err("Saving is restricted for this message.".into());
        }
        let name = info.name.replace(
            ['/', '\\', ':', '*', '?', '"', '<', '>', '|', '\u{202e}'],
            "_",
        );
        if let Some(file) = AsyncFileDialog::new().set_file_name(name).save_file().await {
            client
                .download_media(&media, file.path())
                .await
                .map_err(|e| e.to_string())?;
        }
        Ok(Response::new(Vec::<u8>::new()))
    } else {
        if info.size.is_some_and(|n| n > MAX_INLINE) {
            return Err("Save the file to view it.".into());
        }
        bytes(client.iter_download(&media), MAX_INLINE).await
    }
}

#[derive(Serialize)]
pub struct Selection {
    key: String,
    name: String,
    size: u64,
}

#[tauri::command]
pub async fn choose_file(service: State<'_, TelegramService>) -> Result<Option<Selection>, String> {
    static NEXT: AtomicUsize = AtomicUsize::new(1);
    let Some(file) = AsyncFileDialog::new().pick_file().await else {
        return Ok(None);
    };
    let size = file.path().metadata().map_err(|e| e.to_string())?.len();
    if size == 0 {
        return Err("This file is empty.".into());
    }
    let key = NEXT.fetch_add(1, Ordering::Relaxed).to_string();
    service
        .pending
        .lock()
        .unwrap()
        .insert(key.clone(), file.path().to_owned());
    Ok(Some(Selection {
        key,
        name: file.file_name(),
        size,
    }))
}

#[tauri::command]
pub fn forget_file(key: String, service: State<'_, TelegramService>) {
    service.pending.lock().unwrap().remove(&key);
}
