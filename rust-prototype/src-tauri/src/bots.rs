use super::{Account, tl};
use serde_json::{Value, json};

#[tauri::command]
pub async fn bot_button(
    chat_id: String,
    message_id: i32,
    kind: String,
    callback: Option<Vec<u8>>,
    service: Account,
) -> Result<Value, String> {
    let client = service.client().await?;
    let peer = service.peer(&chat_id)?;
    let message = client
        .get_messages_by_id(peer, &[message_id])
        .await
        .map_err(|e| e.to_string())?
        .pop()
        .flatten()
        .ok_or("Bot message is no longer available.")?;
    let result = match kind.as_str() {
        "callback" => {
            let answer = client
                .invoke(&tl::functions::messages::GetBotCallbackAnswer {
                    game: false,
                    peer: service.peer(&chat_id)?.into(),
                    msg_id: message.id(),
                    data: callback,
                    password: None,
                })
                .await
                .map_err(|e| e.to_string())?;
            let tl::enums::messages::BotCallbackAnswer::Answer(answer) = answer;
            json!({
                "message": answer.message,
                "alert": answer.alert,
                "url": answer.url,
            })
        }
        "buy" => {
            super::payments::form_for_message(&client, service.peer(&chat_id)?, message).await?
        }
        _ => return Err("Unsupported bot button.".into()),
    };
    Ok(result)
}
