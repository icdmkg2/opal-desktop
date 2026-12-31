use super::TelegramService;
use std::{
    collections::HashMap,
    ops::Deref,
    sync::{Arc, Mutex},
};
use tauri::{
    AppHandle, Manager, WebviewUrl, WebviewWindowBuilder, Window,
    ipc::{CommandArg, CommandItem, InvokeError},
};

pub const SLOTS: [&str; 5] = ["main", "account-2", "account-3", "account-4", "account-5"];

#[derive(Default)]
pub struct Accounts(Mutex<HashMap<String, Arc<TelegramService>>>);

#[derive(Clone)]
pub(crate) struct Account(pub Arc<TelegramService>);

impl Deref for Account {
    type Target = TelegramService;
    fn deref(&self) -> &TelegramService {
        &self.0
    }
}

impl<'a> CommandArg<'a, tauri::Wry> for Account {
    fn from_command(command: CommandItem<'a, tauri::Wry>) -> Result<Self, InvokeError> {
        let webview = command.message.webview();
        let slot = webview.label();
        if !SLOTS.contains(&slot) {
            return Err("Unknown account window".into());
        }
        let accounts = webview.state::<Accounts>();
        let dir = webview.path().app_data_dir().map_err(|e| e.to_string())?;
        let file = if slot == "main" {
            "telegram.session".to_owned()
        } else {
            format!("{slot}.session")
        };
        let mut registry = accounts.0.lock().unwrap();
        let entry = registry
            .entry(slot.to_owned())
            .or_insert_with(|| Arc::new(TelegramService::new(dir.join(file))));
        Ok(Self(entry.clone()))
    }
}

#[tauri::command]
pub async fn open_account(slot: String, app: AppHandle) -> Result<(), String> {
    if !SLOTS.contains(&slot.as_str()) {
        return Err("Unknown account.".into());
    }
    let window = if let Some(w) = app.get_webview_window(&slot) {
        w
    } else {
        WebviewWindowBuilder::new(&app, &slot, WebviewUrl::default())
            .title(format!(
                "Opal · Account {}",
                SLOTS.iter().position(|s| *s == slot).unwrap() + 1
            ))
            .inner_size(1120., 740.)
            .min_inner_size(400., 460.)
            .build()
            .map_err(|e| e.to_string())?
    };
    window.unminimize().map_err(|e| e.to_string())?;
    window.set_focus().map_err(|e| e.to_string())
}

pub fn release(window: &Window) {
    let registry = window.state::<Accounts>();
    if let Some(service) = registry.0.lock().unwrap().remove(window.label()) {
        if let Some(tx) = service.calls.lock().unwrap().take() {
            let _ = tx.send(super::calls::Event::Shutdown);
        }
        if let Some(group) = service.group_call.lock().unwrap().take() {
            let _ = group.send(super::group_calls::Event::Leave);
        }
        if let Some(client) = service.client.lock().unwrap().as_ref() {
            client.disconnect()
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn only_known_window_labels_are_accounts() {
        assert!(SLOTS.contains(&"main"));
        assert!(!SLOTS.contains(&"../main"));
    }
}
