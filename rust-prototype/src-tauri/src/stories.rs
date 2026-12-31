use super::{Account, Media, Peer, tl};
use grammers_client::peer::User;
use grammers_session::types::PeerId;
use serde_json::{Value, json};
use tauri::ipc::Response;

#[tauri::command]
pub async fn story_preview(key: String, service: Account) -> Result<Response, String> {
    let path = service
        .pending
        .lock()
        .unwrap()
        .get(&key)
        .cloned()
        .ok_or("Select a story file again.")?;
    let bytes = tokio::fs::read(path).await.map_err(|e| e.to_string())?;
    if bytes.len() > 64 * 1024 * 1024 {
        return Err("Story exceeds the 64 MiB limit.".into());
    }
    Ok(Response::new(bytes))
}

#[tauri::command]
pub async fn stories(state: Option<String>, service: Account) -> Result<Value, String> {
    let client = service.client().await?;
    let tl::enums::stories::AllStories::Stories(page) = client
        .invoke(&tl::functions::stories::GetAllStories {
            next: state.is_some(),
            hidden: false,
            state,
        })
        .await
        .map_err(|e| e.to_string())?
    else {
        return Err("Stories unavailable.".into());
    };
    let mut owners = std::collections::HashMap::new();
    for peer in page
        .users
        .into_iter()
        .map(|u| Peer::User(User::from_raw(&client, u)))
        .chain(page.chats.into_iter().map(|c| Peer::from_raw(&client, c)))
    {
        owners.insert(peer.id(), peer);
    }
    let mut rows = vec![];
    for tl::enums::PeerStories::Stories(group) in page.peer_stories {
        let Some(peer) = owners.get(&PeerId::from(group.peer)) else {
            continue;
        };
        let Some(reference) = peer.to_ref().await.map_err(|e| e.to_string())? else {
            continue;
        };
        let id = peer.id().to_string();
        service.peers.lock().unwrap().insert(id.clone(), reference);
        let ids: Vec<_> = group
            .stories
            .into_iter()
            .filter(|s| !matches!(s, tl::enums::StoryItem::Deleted(_)))
            .map(|s| s.id())
            .collect();
        if !ids.is_empty() {
            rows.push(json!({"id":id,"title":peer.name().unwrap_or("Telegram"),"ids":ids,"read":group.max_read_id.unwrap_or(0)}));
        }
    }
    Ok(json!({"rows":rows,"next":page.has_more.then_some(page.state)}))
}

#[tauri::command]
pub async fn story_media(chat_id: String, id: i32, service: Account) -> Result<Response, String> {
    let client = service.client().await?;
    let peer = service.peer(&chat_id)?;
    let tl::enums::stories::Stories::Stories(page) = client
        .invoke(&tl::functions::stories::GetStoriesById {
            peer: peer.into(),
            id: vec![id],
        })
        .await
        .map_err(|e| e.to_string())?;
    let Some(tl::enums::StoryItem::Item(item)) = page.stories.into_iter().next() else {
        return Err("This story is no longer available.".into());
    };
    let media = Media::from_raw(item.media).ok_or("Unsupported story format.")?;
    let mime = match &media {
        Media::Photo(_) => "image/jpeg",
        Media::Document(d) if d.mime_type() == Some("video/mp4") => "video/mp4",
        _ => return Err("Unsupported story format.".into()),
    };
    let mut payload=serde_json::to_vec(&json!({"mime":mime,"caption":item.caption,"date":item.date,"mine":item.out,"liked":item.sent_reaction.is_some()})).map_err(|e|e.to_string())?;
    payload.push(b'\n');
    let mut download = client.iter_download(&media);
    while let Some(chunk) = download.next().await.map_err(|e| e.to_string())? {
        if payload.len() + chunk.len() > 64 * 1024 * 1024 {
            return Err("Story exceeds the 64 MiB preview limit.".into());
        }
        payload.extend(chunk);
    }
    Ok(Response::new(payload))
}

#[tauri::command]
pub async fn story_action(
    chat_id: String,
    id: i32,
    action: String,
    service: Account,
) -> Result<(), String> {
    let client = service.client().await?;
    let peer: tl::enums::InputPeer = service.peer(&chat_id)?.into();
    match action.as_str() {
        "seen" => {
            client
                .invoke(&tl::functions::stories::ReadStories {
                    peer: peer.clone(),
                    max_id: id,
                })
                .await
                .map_err(|e| e.to_string())?;
            client
                .invoke(&tl::functions::stories::IncrementStoryViews { peer, id: vec![id] })
                .await
                .map_err(|e| e.to_string())?;
        }
        "like" | "unlike" => {
            let reaction = if action == "like" {
                tl::types::ReactionEmoji {
                    emoticon: "❤".into(),
                }
                .into()
            } else {
                tl::enums::Reaction::Empty
            };
            client
                .invoke(&tl::functions::stories::SendReaction {
                    peer,
                    story_id: id,
                    reaction,
                    add_to_recent: false,
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        "delete" => {
            client
                .invoke(&tl::functions::stories::DeleteStories {
                    peer: tl::enums::InputPeer::PeerSelf,
                    id: vec![id],
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        _ => return Err("Unknown story action.".into()),
    }
    Ok(())
}

#[tauri::command]
pub async fn post_story(
    key: String,
    caption: String,
    audience: String,
    video: Option<[i32; 3]>,
    service: Account,
) -> Result<(), String> {
    use tl::enums::InputPrivacyRule as Rule;
    let rule = match audience.as_str() {
        "Contacts" => Rule::InputPrivacyValueAllowContacts,
        "Close friends" => Rule::InputPrivacyValueAllowCloseFriends,
        "Everybody" => Rule::InputPrivacyValueAllowAll,
        _ => return Err("Choose an audience.".into()),
    };
    let path = service
        .pending
        .lock()
        .unwrap()
        .get(&key)
        .cloned()
        .ok_or("Select a photo.")?;
    let file_name = path
        .file_name()
        .and_then(|name| name.to_str())
        .unwrap_or("story.mp4")
        .to_owned();
    let client = service.client().await?;
    let file = client.upload_file(&path).await.map_err(|e| e.to_string())?;
    let media: tl::enums::InputMedia = if let Some([width, height, duration_ms]) = video {
        tl::types::InputMediaUploadedDocument {
            nosound_video: false,
            force_file: false,
            spoiler: false,
            file: file.raw,
            thumb: None,
            mime_type: "video/mp4".into(),
            attributes: vec![
                tl::types::DocumentAttributeFilename {
                    file_name: file_name.clone(),
                }
                .into(),
                tl::types::DocumentAttributeVideo {
                    round_message: false,
                    supports_streaming: true,
                    nosound: false,
                    duration: duration_ms as f64 / 1000.0,
                    w: width,
                    h: height,
                    preload_prefix_size: None,
                    video_start_ts: None,
                    video_codec: None,
                }
                .into(),
            ],
            stickers: None,
            video_cover: None,
            video_timestamp: None,
            ttl_seconds: None,
        }
        .into()
    } else {
        tl::types::InputMediaUploadedPhoto {
            spoiler: false,
            live_photo: false,
            file: file.raw,
            stickers: None,
            ttl_seconds: None,
            video: None,
        }
        .into()
    };
    client
        .invoke(&tl::functions::stories::SendStory {
            pinned: false,
            noforwards: false,
            fwd_modified: false,
            peer: tl::enums::InputPeer::PeerSelf,
            media: media.into(),
            media_areas: None,
            caption: Some(caption),
            entities: None,
            privacy_rules: vec![rule],
            random_id: getrandom::u64().map_err(|e| e.to_string())? as i64,
            period: Some(86400),
            fwd_from_id: None,
            fwd_from_story: None,
            albums: None,
            music: None,
        })
        .await
        .map_err(|e| e.to_string())?;
    service.pending.lock().unwrap().remove(&key);
    Ok(())
}
