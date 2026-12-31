use super::{Account, RemoteMessage, tl};
use grammers_client::update::Update;
use grammers_mtsender::UpdatesConfiguration;
use grammers_session::types::{PeerId, PeerKind};
use serde_json::json;
use tauri::{Emitter, Manager};

#[tauri::command]
pub async fn subscribe(window: tauri::Window, service: Account) -> Result<(), String> {
    let client = service.client().await?;
    let Some(rx) = service.updates.lock().unwrap().take() else {
        return Ok(());
    };
    let mut stream = client
        .stream_updates(rx, UpdatesConfiguration { catch_up: false })
        .await
        .map_err(|e| e.to_string())?;
    let app = window.app_handle().clone();
    let label = window.label().to_owned();
    tauri::async_runtime::spawn(async move {
        loop {
            let update = match stream.next().await {
                Ok(u) => u,
                Err(grammers_mtsender::InvocationError::Dropped(_)) => break,
                Err(_) => {
                    let _ = app.emit_to(label.as_str(), "telegram", json!({"type":"retry"}));
                    tokio::time::sleep(std::time::Duration::from_secs(4)).await;
                    continue;
                }
            };
            use tl::enums::Update as U;
            let event = match update {
                Update::NewMessage(m) => {
                    json!({"type":"message","chat":m.peer_id().to_string(),"message":RemoteMessage::from(m.into_inner())})
                }
                Update::MessageEdited(m) => {
                    json!({"type":"edit","chat":m.peer_id().to_string(),"message":RemoteMessage::from(m.into_inner())})
                }
                Update::MessageDeleted(d) => {
                    json!({"type":"delete","chat":d.channel_id().and_then(PeerId::channel).map(|p|p.to_string()),"ids":d.messages()})
                }
                Update::Raw(raw) => match raw.raw {
                    U::ReadHistoryOutbox(r) => {
                        json!({"type":"read","chat":PeerId::from(r.peer).to_string(),"max":r.max_id})
                    }
                    U::ReadChannelOutbox(r) => {
                        json!({"type":"read","chat":PeerId::channel_unchecked(r.channel_id).to_string(),"max":r.max_id})
                    }
                    U::ReadHistoryInbox(r) => {
                        json!({"type":"inbox","chat":PeerId::from(r.peer).to_string(),"max":r.max_id,"unread":r.still_unread_count})
                    }
                    U::ReadChannelInbox(r) => {
                        json!({"type":"inbox","chat":PeerId::channel_unchecked(r.channel_id).to_string(),"max":r.max_id,"unread":r.still_unread_count})
                    }
                    U::MessageReactions(r) => {
                        json!({"type":"reaction","chat":PeerId::from(r.peer).to_string(),"id":r.msg_id,"reactions":super::actions::counts(&r.reactions)})
                    }
                    U::UserTyping(t) => {
                        json!({"type":"typing","chat":PeerId::user_unchecked(t.user_id).to_string(),"active":!matches!(t.action,tl::enums::SendMessageAction::SendMessageCancelAction)})
                    }
                    U::ChatUserTyping(t) => {
                        json!({"type":"typing","chat":PeerId::chat_unchecked(t.chat_id).to_string(),"active":!matches!(t.action,tl::enums::SendMessageAction::SendMessageCancelAction)})
                    }
                    U::ChannelUserTyping(t) => {
                        json!({"type":"typing","chat":PeerId::channel_unchecked(t.channel_id).to_string(),"active":!matches!(t.action,tl::enums::SendMessageAction::SendMessageCancelAction)})
                    }
                    U::PhoneCall(r) => {
                        let _ = super::calls::dispatch(
                            &service,
                            &client,
                            &app,
                            &label,
                            super::calls::Event::Update(Box::new(r.phone_call)),
                        );
                        continue;
                    }
                    U::PhoneCallSignalingData(r) => {
                        let _ = super::calls::dispatch(
                            &service,
                            &client,
                            &app,
                            &label,
                            super::calls::Event::Signal(r.phone_call_id, r.data),
                        );
                        continue;
                    }
                    U::Encryption(r) => {
                        super::secrets::handle_update(&service, r.chat);
                        let _ = app.emit_to(label.as_str(), "secret-chat", ());
                        continue;
                    }
                    U::Story(_) | U::ReadStories(_) => {
                        let _ = app.emit_to(label.as_str(), "stories-changed", ());
                        continue;
                    }
                    U::DialogPinned(_)
                    | U::PinnedDialogs(_)
                    | U::NotifySettings(_)
                    | U::FolderPeers(_) => json!({"type":"dialogs"}),
                    _ => continue,
                },
                _ => continue,
            };
            let _ = app.emit_to(label.as_str(), "telegram", event);
        }
    });
    Ok(())
}

#[tauri::command]
pub async fn mark_read(chat_id: String, max_id: i32, service: Account) -> Result<(), String> {
    if max_id <= 0 {
        return Err("Invalid message".into());
    }
    let client = service.client().await?;
    let peer = service.peer(&chat_id)?;
    if peer.id.kind() == PeerKind::Channel {
        client
            .invoke(&tl::functions::channels::ReadHistory {
                channel: peer.into(),
                max_id,
            })
            .await
            .map_err(|e| e.to_string())?;
    } else {
        client
            .invoke(&tl::functions::messages::ReadHistory {
                peer: peer.into(),
                max_id,
            })
            .await
            .map_err(|e| e.to_string())?;
    }
    Ok(())
}
