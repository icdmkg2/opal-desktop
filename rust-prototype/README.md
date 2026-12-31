# Rust Rewrite Tauri Prototype

This directory is an isolated Tauri 2 desktop prototype for the Rust rewrite branch. It demonstrates a chat-oriented shell with a vanilla JavaScript frontend and Rust commands behind the UI.

## Run locally

```powershell
npm install
npm run tauri dev
```

The `send_message` command is intentionally in-memory. It is the first seam for replacing prototype behavior with real Rust application services.
