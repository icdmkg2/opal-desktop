use super::{State, TelegramService, tl};
use grammers_client::{Client, peer::User};
use serde_json::{Value, json};
use tl::enums::{InputPrivacyKey as Key, InputPrivacyRule as Input, PrivacyRule as Rule};

fn key(name: &str) -> Result<Key, String> {
    match name {
        "phone" => Ok(Key::PhoneNumber),
        "seen" => Ok(Key::StatusTimestamp),
        "photo" => Ok(Key::ProfilePhoto),
        "bio" => Ok(Key::About),
        "calls" => Ok(Key::PhoneCall),
        "invites" => Ok(Key::ChatInvite),
        "forwards" => Ok(Key::Forwards),
        "birthday" => Ok(Key::Birthday),
        _ => Err("Unknown privacy setting".into()),
    }
}

fn audience(rules: &[Rule]) -> &'static str {
    match rules {
        [Rule::PrivacyValueAllowAll] => "Everybody",
        [Rule::PrivacyValueDisallowAll] => "Nobody",
        [Rule::PrivacyValueAllowContacts]
        | [
            Rule::PrivacyValueAllowContacts,
            Rule::PrivacyValueDisallowAll,
        ] => "My contacts",
        _ => "Custom",
    }
}

async fn read(client: &Client, name: &str) -> Result<&'static str, String> {
    let tl::enums::account::PrivacyRules::Rules(data) = client
        .invoke(&tl::functions::account::GetPrivacy { key: key(name)? })
        .await
        .map_err(|e| e.to_string())?;
    Ok(audience(&data.rules))
}

#[tauri::command]
pub async fn privacy(
    name: String,
    service: State<'_, TelegramService>,
) -> Result<&'static str, String> {
    read(&service.client().await?, &name).await
}

#[tauri::command]
pub async fn set_privacy(
    name: String,
    previous: String,
    value: String,
    service: State<'_, TelegramService>,
) -> Result<&'static str, String> {
    let client = service.client().await?;
    if previous == "Custom" || read(&client, &name).await? != previous {
        return Err("Privacy settings have changed. Reopen settings to refresh.".into());
    }
    let rule = match value.as_str() {
        "Everybody" => Input::InputPrivacyValueAllowAll,
        "My contacts" => Input::InputPrivacyValueAllowContacts,
        "Nobody" => Input::InputPrivacyValueDisallowAll,
        _ => return Err("Invalid audience".into()),
    };
    let tl::enums::account::PrivacyRules::Rules(data) = client
        .invoke(&tl::functions::account::SetPrivacy {
            key: key(&name)?,
            rules: vec![rule],
        })
        .await
        .map_err(|e| e.to_string())?;
    Ok(audience(&data.rules))
}

#[tauri::command]
pub async fn contacts(
    saved: bool,
    service: State<'_, TelegramService>,
) -> Result<Vec<Value>, String> {
    let client = service.client().await?;
    let users = if saved {
        vec![client.get_me().await.map_err(|e| e.to_string())?]
    } else {
        let tl::enums::contacts::Contacts::Contacts(data) = client
            .invoke(&tl::functions::contacts::GetContacts { hash: 0 })
            .await
            .map_err(|e| e.to_string())?
        else {
            return Ok(vec![]);
        };
        data.users
            .into_iter()
            .map(|raw| User::from_raw(&client, raw))
            .collect()
    };
    let mut list = vec![];
    for user in users {
        let title = if saved {
            "Saved Messages".to_owned()
        } else {
            user.full_name()
        };
        if title.is_empty() || (!saved && user.is_self()) {
            continue;
        }
        let Some(peer) = user.to_ref().await.map_err(|e| e.to_string())? else {
            continue;
        };
        let id = user.id().to_string();
        service.peers.lock().unwrap().insert(id.clone(), peer);
        let kind = if saved {
            "Personal notes"
        } else {
            "Private chat"
        };
        list.push(json!({"id":id,"title":title,"kind":kind,"subtitle":user.username().map(|u|format!("@{u}")).unwrap_or_else(||kind.into()),"read_inbox":0,"read_outbox":0,"top":0,"unread":0}));
    }
    Ok(list)
}

#[tauri::command]
pub async fn typing(chat_id: String, service: State<'_, TelegramService>) -> Result<(), String> {
    service
        .client()
        .await?
        .invoke(&tl::functions::messages::SetTyping {
            peer: service.peer(&chat_id)?.into(),
            top_msg_id: None,
            action: tl::enums::SendMessageAction::SendMessageTypingAction,
        })
        .await
        .map_err(|e| e.to_string())?;
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn custom_rules_cannot_be_overwritten() {
        assert_eq!(
            audience(&[
                Rule::PrivacyValueAllowPremium,
                Rule::PrivacyValueDisallowAll
            ]),
            "Custom"
        );
        assert_eq!(audience(&[Rule::PrivacyValueAllowContacts]), "My contacts");
        assert_eq!(audience(&[]), "Custom");
    }
}
