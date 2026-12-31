# Opal for Telegram

Opal uses Tauri, a Rust MTProto client, and a React interface built with shadcn/ui and Lucide. The UI source lives in `ui/`. Vite writes the static client to `src/` for Tauri. The generated files are ignored.

## Run locally

Create an application at [my.telegram.org](https://my.telegram.org). Keep the API ID and hash private. The Rust process reads only `TG_ID` and `TG_HASH` from its environment. If you saved them as Windows user variables, run these commands in PowerShell from this directory.

```powershell
$env:TG_ID = [Environment]::GetEnvironmentVariable("TG_ID", "User")
$env:TG_HASH = [Environment]::GetEnvironmentVariable("TG_HASH", "User")
npm ci
python ../.agents/skills/process-inbox/scripts/workspace.py build-wait
npm run tauri dev
```

The first launch asks for your phone number, Telegram code and, if enabled, two-step verification password. The app reuses `telegram.session` in its platform app-data directory. Treat this SQLite file as a credential. Opal does not encrypt it at rest.

## Chats

- The first conversation opens as a preview on desktop. Select a chat to mark it read when the window is focused at the bottom of the conversation. Private chats use one check for sent messages and two for messages read through that point.
- Chat list filters apply to loaded dialogs. Load more in batches of 100 up to 1,000. The search button in a conversation queries Telegram for up to 50 matches. The compose button opens a public username.
- Enter sends and Shift+Enter adds a line. Use the bell for silent delivery. Right-click a bubble or use its menu for replies, reactions, forwarding and other actions. Delete requests removal for everyone after confirmation. Broadcast channels are read-only.
- Choose a file with the paperclip. JPEG and PNG files can be sent as photos or as documents. Click images to enlarge them. Inline playback depends on WebView codecs. Use Save as for larger files. The inline limit is 32 MiB. Self-destructing media is excluded.
- Telegram events update the active conversation and chat list. Opal also reconciles recent history when the window becomes visible and every 90 seconds while visible. Drafts and attachment selections last until the app reloads.
- Settings include appearance, alerts, media, profile, devices and privacy. Profile and audience changes affect your Telegram account. Custom privacy exceptions are read-only. Read and typing controls govern activity from this client only.
- Voice calls use the native NTgCalls WebRTC engine. The call controls include ringing, answering, mute, hang-up, signaling and recent call history. Calls require a private user chat and a working microphone and speaker.
- Voice messages use the browser microphone and Ogg Opus encoding. You can preview, pause, discard and send a recording. The Rust service validates the Opus container before uploading it as a Telegram voice message.
- Stories can be browsed with timed photo and video playback, viewed-state updates, reactions, deletion for your own stories, and new 24-hour photo or MP4 stories for contacts, close friends or everyone.
- Accounts opens up to five separate Tauri windows. Each window has its own Telegram SQLite session, update stream, drafts and local preferences. Account 2 and later ask for a separate sign-in.

## Work in progress

- Group and channel headers offer call creation, joining, mute and leave. Camera sharing is opt-in. Incoming video rendering is still missing. Test with a second device before relying on calls.
- The secret chat panel lists incoming requests seen in this window. It cannot accept requests or exchange encrypted messages.
- Bot keyboards support callbacks, copy, and links. A Stars invoice requires an explicit payment click. Card checkout is limited to a provider link. No live purchases have been tested.
- The sticker picker lists installed packs and sends Telegram sticker documents. It shows emoji labels in place of artwork.

## Development

Rebuild after frontend changes. The browser tests use a simulated Telegram service and an installed Chrome browser. Set `OPAL_TEST_BROWSER` to `msedge` for Edge.

```powershell
python ../.agents/skills/process-inbox/scripts/workspace.py build-wait
npm run build
npm test
python ../.agents/skills/process-inbox/scripts/workspace.py build-wait
cargo test --manifest-path src-tauri/Cargo.toml --lib --locked
```

This client remains under development. Group video calls, group moderation tools, secret chats, inline bots, payments, polls, games, stickers, contacts import, custom privacy exceptions and several advanced Telegram Desktop features remain incomplete. WebView codec support controls which uploaded video and audio formats can play inline.
