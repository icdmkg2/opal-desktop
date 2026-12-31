# Telegram Rust Rewrite Prototype

This directory contains the Tauri desktop prototype and its Rust Telegram client.

## Configure Telegram login

Create an API application at [my.telegram.org](https://my.telegram.org) and keep the API ID and API hash private. The app reads them from environment variables.

PowerShell:

```powershell
$env:TG_ID = "your-api-id"
$env:TG_HASH = "your-api-hash"
npm run tauri dev
```

The first launch asks for the account phone number, the Telegram login code, and the two-step verification password when enabled. Opal reuses the SQLite session in the platform app-data directory. Treat this file as a credential. The prototype does not encrypt it at rest.

## Chat controls

On desktop the first chat opens automatically. In a narrow window select a chat to open it. Search and unread filters apply to loaded chats. Use Load more chats at the end of the list and Older messages at the top of a conversation.

Press Enter to send text or Shift+Enter for a new line. Drafts last until the app reloads. Broadcast channels are read-only. Attachments without captions appear as placeholders. Opening a chat does not mark it read.

While the window is visible the app checks the open conversation every five seconds and refreshes the chat list every thirty seconds.

## Run locally

```powershell
npm install
npm run tauri dev
```
