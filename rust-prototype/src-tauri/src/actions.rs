use super::{Message, Peer, RemoteMessage, Serialize, State, TelegramService, tl};
use serde_json::{Value, json};

pub fn entities(message: &Message) -> Vec<Value> {
    use tl::enums::MessageEntity as E;
    message.fmt_entities().into_iter().flatten().filter_map(|entity|{
        let mut url=None;
        let kind=match entity{
            E::Bold(_)=>"bold",
            E::Italic(_)=>"italic",
            E::Code(_) | E::Pre(_)=>"code",
            E::Strike(_)=>"strike",
            E::Underline(_)=>"underline",
            E::Blockquote(_)=>"quote",
            E::Spoiler(_)=>"spoiler",
            E::Url(_)=>"link",
            E::TextUrl(t)=>{url=Some(&t.url);"link"},
            _=>return None,
        };
        Some(json!({"kind":kind,"start":entity.offset(),"end":entity.offset()+entity.length(),"url":url}))
    }).collect()
}

#[derive(Serialize)]
pub struct Reaction {
    emoji: String,
    count: i32,
    mine: bool,
}

pub fn counts(reactions: &tl::enums::MessageReactions) -> Vec<Reaction> {
    let tl::enums::MessageReactions::Reactions(r) = reactions;
    r.results
        .iter()
        .filter_map(|tl::enums::ReactionCount::Count(c)| {
            let tl::enums::Reaction::Emoji(e) = &c.reaction else {
                return None;
            };
            Some(Reaction {
                emoji: e.emoticon.clone(),
                count: c.count,
                mine: c.chosen_order.is_some(),
            })
        })
        .collect()
}

pub fn reactions(message: &Message) -> Vec<Reaction> {
    if let tl::enums::Message::Message(m) = &message.raw
        && let Some(r) = &m.reactions
    {
        return counts(r);
    }
    vec![]
}

#[tauri::command]
pub async fn search(
    chat_id: String,
    query: String,
    service: State<'_, TelegramService>,
) -> Result<Vec<RemoteMessage>, String> {
    let client = service.client().await?;
    let mut iter = client
        .search_messages(service.peer(&chat_id)?)
        .query(query.trim())
        .limit(50);
    let mut found = vec![];
    while let Some(m) = iter.next().await.map_err(|e| e.to_string())? {
        found.push(m.into())
    }
    found.reverse();
    Ok(found)
}

#[tauri::command]
pub async fn update_message(
    chat_id: String,
    id: i32,
    action: String,
    value: String,
    service: State<'_, TelegramService>,
) -> Result<(), String> {
    let client = service.client().await?;
    let peer = service.peer(&chat_id)?;
    match action.as_str() {
        "edit" if !value.trim().is_empty() => client
            .edit_message(peer, id, value)
            .await
            .map_err(|e| e.to_string())?,
        "delete" => {
            client
                .delete_messages(peer, &[id])
                .await
                .map_err(|e| e.to_string())?;
        }
        "forward" => {
            if client
                .forward_messages(service.peer(&value)?, &[id], peer)
                .await
                .map_err(|e| e.to_string())?
                .into_iter()
                .flatten()
                .next()
                .is_none()
            {
                return Err("Could not forward this message.".into());
            }
        }
        "react" => {
            client
                .invoke(&tl::functions::messages::SendReaction {
                    peer: peer.into(),
                    msg_id: id,
                    big: false,
                    add_to_recent: true,
                    reaction: (!value.is_empty())
                        .then(|| vec![tl::types::ReactionEmoji { emoticon: value }.into()]),
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        _ => return Err("Invalid action".into()),
    }
    Ok(())
}

#[tauri::command]
pub async fn change_chat(
    chat_id: String,
    action: String,
    enabled: bool,
    service: State<'_, TelegramService>,
) -> Result<(), String> {
    let client = service.client().await?;
    let peer = service.peer(&chat_id)?;
    match action.as_str() {
        "pin" => {
            client
                .invoke(&tl::functions::messages::ToggleDialogPin {
                    pinned: enabled,
                    peer: tl::types::InputDialogPeer { peer: peer.into() }.into(),
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        "archive" => {
            client
                .invoke(&tl::functions::folders::EditPeerFolders {
                    folder_peers: vec![
                        tl::types::InputFolderPeer {
                            peer: peer.into(),
                            folder_id: i32::from(enabled),
                        }
                        .into(),
                    ],
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        "mute" => {
            client
                .invoke(&tl::functions::account::UpdateNotifySettings {
                    peer: tl::types::InputNotifyPeer { peer: peer.into() }.into(),
                    settings: tl::types::InputPeerNotifySettings {
                        mute_until: Some(if enabled { i32::MAX } else { 0 }),
                        show_previews: None,
                        silent: None,
                        sound: None,
                        stories_muted: None,
                        stories_hide_sender: None,
                        stories_sound: None,
                    }
                    .into(),
                })
                .await
                .map_err(|e| e.to_string())?;
        }
        _ => return Err("Invalid chat action".into()),
    }
    Ok(())
}

#[tauri::command]
pub async fn profile(service: State<'_, TelegramService>) -> Result<Value, String> {
    let client = service.client().await?;
    let me = client.get_me().await.map_err(|e| e.to_string())?;
    let tl::enums::users::UserFull::Full(full) = client
        .invoke(&tl::functions::users::GetFullUser {
            id: tl::enums::InputUser::UserSelf,
        })
        .await
        .map_err(|e| e.to_string())?;
    let tl::enums::UserFull::Full(user) = full.full_user;
    Ok(
        json!({"first":me.first_name(),"last":me.last_name(),"username":me.username(),"about":user.about}),
    )
}

#[tauri::command]
pub async fn edit_profile(
    first: String,
    last: String,
    about: String,
    service: State<'_, TelegramService>,
) -> Result<(), String> {
    if first.trim().is_empty() {
        return Err("First name is required.".into());
    }
    service
        .client()
        .await?
        .invoke(&tl::functions::account::UpdateProfile {
            first_name: Some(first),
            last_name: Some(last),
            about: Some(about),
        })
        .await
        .map_err(|e| e.to_string())?;
    Ok(())
}

#[tauri::command]
pub async fn devices(service: State<'_, TelegramService>) -> Result<Vec<Value>, String> {
    let tl::enums::account::Authorizations::Authorizations(list) = service
        .client()
        .await?
        .invoke(&tl::functions::account::GetAuthorizations {})
        .await
        .map_err(|e| e.to_string())?;
    Ok(list.authorizations.into_iter().map(|tl::enums::Authorization::Authorization(d)|json!({
        "current":d.current,"app":d.app_name,"model":d.device_model,"platform":d.platform,"date":d.date_active
    })).collect())
}

#[tauri::command]
pub async fn sign_out(
    app: tauri::AppHandle,
    service: State<'_, TelegramService>,
) -> Result<(), String> {
    let client = service.client().await?;
    client.sign_out().await.map_err(|e| e.to_string())?;
    client.disconnect();
    app.restart()
}

#[tauri::command]
pub async fn find_user(
    username: String,
    service: State<'_, TelegramService>,
) -> Result<Value, String> {
    let client = service.client().await?;
    let name = username.trim().trim_start_matches('@');
    let peer = client
        .resolve_username(name)
        .await
        .map_err(|e| e.to_string())?
        .ok_or("Username not found.")?;
    let key = peer.id().to_string();
    let reference = peer
        .to_ref()
        .await
        .map_err(|e| e.to_string())?
        .ok_or("Chat unavailable.")?;
    service.peers.lock().unwrap().insert(key.clone(), reference);
    Ok(
        json!({"id":key,"title":peer.name().unwrap_or(name),"subtitle":format!("@{name}"),"broadcast":matches!(peer,Peer::Channel(_)),
        "channel":reference.id.kind()==grammers_session::types::PeerKind::Channel,
        "kind":if matches!(peer,Peer::User(_)){"Private chat"}else{"Group"},"read_outbox":0,"read_inbox":0}),
    )
}
