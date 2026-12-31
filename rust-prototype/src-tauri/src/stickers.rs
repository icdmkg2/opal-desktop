use super::{Account, tl};
use serde_json::{Value, json};

fn document_input(document: &tl::enums::Document) -> Option<tl::enums::InputDocument> {
    let tl::enums::Document::Document(document) = document else {
        return None;
    };
    Some(
        tl::types::InputDocument {
            id: document.id,
            access_hash: document.access_hash,
            file_reference: document.file_reference.clone(),
        }
        .into(),
    )
}

fn set_value(set: &tl::enums::StickerSet) -> Value {
    let tl::enums::StickerSet::Set(set) = set;
    json!({
        "id": set.id.to_string(),
        "access_hash": set.access_hash.to_string(),
        "title": set.title,
        "short_name": set.short_name,
        "count": set.count,
        "official": set.official,
        "archived": set.archived,
    })
}

#[tauri::command]
pub async fn sticker_sets(service: Account) -> Result<Vec<Value>, String> {
    let client = service.client().await?;
    let response = client
        .invoke(&tl::functions::messages::GetAllStickers { hash: 0 })
        .await
        .map_err(|e| e.to_string())?;
    let tl::enums::messages::AllStickers::Stickers(page) = response else {
        return Ok(vec![]);
    };
    Ok(page.sets.iter().map(set_value).take(40).collect())
}

#[tauri::command]
pub async fn sticker_set(
    set_id: String,
    access_hash: String,
    service: Account,
) -> Result<Vec<Value>, String> {
    let client = service.client().await?;
    let response = client
        .invoke(&tl::functions::messages::GetStickerSet {
            stickerset: tl::types::InputStickerSetId {
                id: set_id.parse().map_err(|_| "Invalid sticker set.")?,
                access_hash: access_hash.parse().map_err(|_| "Invalid sticker set.")?,
            }
            .into(),
            hash: 0,
        })
        .await
        .map_err(|e| e.to_string())?;
    let tl::enums::messages::StickerSet::Set(set) = response else {
        return Err("Sticker set is unavailable.".into());
    };
    let mut values = Vec::new();
    for document in &set.documents {
        let Some(input) = document_input(document) else {
            continue;
        };
        let tl::enums::Document::Document(document) = document else {
            continue;
        };
        let key = document.id.to_string();
        service.stickers.lock().unwrap().insert(key.clone(), input);
        let emoji = document.attributes.iter().find_map(|attribute| {
            let tl::enums::DocumentAttribute::Sticker(attribute) = attribute else {
                return None;
            };
            Some(attribute.alt.clone())
        });
        values
            .push(json!({"key":key,"emoji":emoji,"mime":document.mime_type,"size":document.size}));
    }
    Ok(values)
}

#[tauri::command]
pub async fn send_sticker(
    chat_id: String,
    sticker_id: String,
    service: Account,
) -> Result<(), String> {
    let document = service
        .stickers
        .lock()
        .unwrap()
        .get(&sticker_id)
        .cloned()
        .ok_or("Load the sticker pack again.")?;
    let client = service.client().await?;
    client
        .invoke(&tl::functions::messages::SendMedia {
            silent: false,
            background: false,
            clear_draft: false,
            noforwards: false,
            update_stickersets_order: true,
            invert_media: false,
            allow_paid_floodskip: false,
            peer: service.peer(&chat_id)?.into(),
            reply_to: None,
            media: tl::types::InputMediaDocument {
                spoiler: false,
                id: document,
                video_cover: None,
                video_timestamp: None,
                ttl_seconds: None,
                query: None,
            }
            .into(),
            message: String::new(),
            random_id: getrandom::u64().map_err(|e| e.to_string())? as i64,
            reply_markup: None,
            entities: None,
            schedule_date: None,
            schedule_repeat_period: None,
            send_as: None,
            quick_reply_shortcut: None,
            effect: None,
            allow_paid_stars: None,
            suggested_post: None,
        })
        .await
        .map_err(|e| e.to_string())?;
    Ok(())
}
