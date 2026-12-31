use super::{Account, Client, Message, tl};
use serde_json::{Value, json};

fn invoice_value(invoice: &tl::enums::Invoice) -> Value {
    let tl::enums::Invoice::Invoice(invoice) = invoice;
    let prices: Vec<_> = invoice
        .prices
        .iter()
        .map(|price| {
            let tl::enums::LabeledPrice::Price(price) = price;
            json!({"label":price.label,"amount":price.amount})
        })
        .collect();
    json!({
        "currency": invoice.currency,
        "prices": prices,
        "total": invoice.prices.iter().map(|price| {
            let tl::enums::LabeledPrice::Price(price) = price;
            price.amount
        }).sum::<i64>(),
        "test": invoice.test,
        "terms": invoice.terms_url,
    })
}

pub async fn form_for_message(
    client: &Client,
    peer: grammers_session::types::PeerRef,
    message: Message,
) -> Result<Value, String> {
    let invoice: tl::enums::InputInvoice = tl::types::InputInvoiceMessage {
        peer: peer.into(),
        msg_id: message.id(),
    }
    .into();
    let form = client
        .invoke(&tl::functions::payments::GetPaymentForm {
            invoice,
            theme_params: None,
        })
        .await
        .map_err(|e| e.to_string())?;
    let value = match form {
        tl::enums::payments::PaymentForm::Form(form) => json!({
            "kind":"card",
            "form_id":form.form_id.to_string(),
            "title":form.title,
            "description":form.description,
            "url":form.url,
            "invoice":invoice_value(&form.invoice),
            "currency": invoice_value(&form.invoice)["currency"],
        }),
        tl::enums::payments::PaymentForm::Stars(form) => json!({
            "kind":"stars",
            "form_id":form.form_id.to_string(),
            "title":form.title,
            "description":form.description,
            "invoice":invoice_value(&form.invoice),
            "currency": invoice_value(&form.invoice)["currency"],
        }),
        tl::enums::payments::PaymentForm::StarGift(form) => json!({
            "kind":"gift",
            "form_id":form.form_id.to_string(),
            "title":"Telegram gift",
            "description":"Star gift",
            "invoice":invoice_value(&form.invoice),
            "currency": invoice_value(&form.invoice)["currency"],
        }),
    };
    Ok(value)
}

#[tauri::command]
pub async fn payment_form(
    chat_id: String,
    message_id: i32,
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
        .ok_or("Invoice message is no longer available.")?;
    form_for_message(&client, peer, message).await
}

#[tauri::command]
pub async fn pay_stars(
    chat_id: String,
    message_id: i32,
    form_id: String,
    service: Account,
) -> Result<(), String> {
    let client = service.client().await?;
    let invoice = tl::types::InputInvoiceMessage {
        peer: service.peer(&chat_id)?.into(),
        msg_id: message_id,
    }
    .into();
    let result = client
        .invoke(&tl::functions::payments::SendStarsForm {
            form_id: form_id.parse().map_err(|_| "Invalid form ID.")?,
            invoice,
        })
        .await
        .map_err(|e| e.to_string())?;
    match result {
        tl::enums::payments::PaymentResult::Result(_) => Ok(()),
        tl::enums::payments::PaymentResult::PaymentVerificationNeeded(_) => {
            Err("Further verification is required. Check payment status in Telegram.".into())
        }
    }
}
