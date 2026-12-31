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

The first launch asks for the account phone number, the Telegram login code, and the two-step verification password when enabled. The MTProto session is stored in the platform app-data directory and reused on later launches.

## Run locally

```powershell
npm install
npm run tauri dev
```
