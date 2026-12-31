# Rust Rewrite Tauri Prototype

This directory is an isolated Tauri 2 desktop prototype for the Rust rewrite branch. It demonstrates a chat-oriented shell with a vanilla JavaScript frontend and Rust commands behind the UI.

## Run locally

```powershell
npm install
npm run tauri dev
```

The Rust `MessageService` owns message state behind Tauri commands. It is intentionally local for this milestone and is the seam for adding transport and persistence later.
