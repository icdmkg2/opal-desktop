<p align="center">
  <img src="docs/assets/banner.png" alt="Opal: a prettier, more private Telegram Desktop" width="100%">
</p>

<p align="center">
  <a href="https://github.com/icdmkg2/opal-desktop/releases/latest"><img alt="Download" src="https://img.shields.io/github/v/release/icdmkg2/opal-desktop?label=download&color=7b61e8&style=for-the-badge"></a>
  <img alt="Platform" src="https://img.shields.io/badge/platform-Windows%20x64-5b4bb7?style=for-the-badge">
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/license-GPLv3-3f3a5c?style=for-the-badge"></a>
  <img alt="Based on" src="https://img.shields.io/badge/based%20on-Telegram%20Desktop%207.5-2b2840?style=for-the-badge">
</p>

<p align="center">
  <b>Opal</b> is an unofficial fork of <a href="https://github.com/telegramdesktop/tdesktop">Telegram Desktop</a>.<br>
  It adds a fresh look, privacy tools and a set of power features. It is still the same fast native client underneath.
</p>

<p align="center">
  <a href="#download">Download</a> ·
  <a href="#features">Features</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#building-from-source">Build</a> ·
  <a href="#license">License</a>
</p>

---

<p align="center">
  <img src="docs/assets/main.png" alt="Opal main window with the Aurora Night wallpaper" width="88%">
  <br><sub>The chat list is blurred in these screenshots to keep real conversations private.</sub>
</p>

## Download

Get the latest installer from **[Releases](https://github.com/icdmkg2/opal-desktop/releases/latest)** (`OpalSetup-x64-<version>.exe`).

- **Your Telegram install is safe.** Opal installs per user into `%AppData%\Opal` and keeps its data there. It never touches an installed Telegram Desktop or its `tdata`. You can run both side by side.
- **No admin rights needed.** The installer is not code-signed, so Windows SmartScreen may warn you the first time. Choose *More info → Run anyway*.
- **No auto-updates.** Opal does not update itself, and official Telegram updates cannot replace it. Check Releases for new versions.

## Features

All Opal options live in **Settings → Opal Preferences**. Most of them can also be reached from the command palette (<kbd>Ctrl</kbd>+<kbd>K</kbd>). New users get a short welcome tour after signing in.

### 🔒 Privacy
- **Ghost mode.** Hide read receipts, typing, online status and story views, one switch each.
- **Kept deleted messages.** Messages deleted while Opal is open stay visible with a *deleted* mark. Edits keep their history, which you can open from the message menu.
- **Hidden and locked chats.** Remove chats from the list, or lock them behind a code.
- **Link cleaning.** Strips tracking parameters (`utm_*`, `fbclid`, `gclid` and others) from links you send. You can also turn off link previews.
- **Hide my phone number** on your own profile, for screen sharing.
- **Word filter.** Covers incoming messages that contain chosen words with a spoiler.
- **Ask before sending** stickers, GIFs or voice messages, so nothing goes out by accident.
- **Sponsored messages hidden.**

### ⚡ Speed
- **Command palette** (<kbd>Ctrl</kbd>+<kbd>K</kbd>). Jump to chats, run actions and flip settings from one search box.
- **Chat tabs.** Keep several chats open as tabs above the messages.
- **Text snippets.** Type `;key` and a space to expand saved text.
- **Bookmarks and reminders.** Save a message, or get it back later as a scheduled message in Saved Messages.
- **Folder presets.** One-click folders for unread, personal, groups, channels and bots.
- **Admin shortcuts.** Permissions, admins, members and recent actions, right in the chat menu.
- **Jump to first message**, *Repeat*, *Save to Saved Messages* and *Copy as Markdown* in the menus.

### 🎨 Look and feel
- **Liquid glass.** Floating frosted top bar and compose pill, with messages scrolling underneath. Optionally frosts the chat list, folder rail, menus and dialogs too.
- **Your colors.** Accent, outgoing and incoming bubbles, chat list and glass tint, with separate values for day and night. Share themes as `.opaltheme` files.
- **Opal Light, Opal Night and AMOLED black** palettes, plus new *Pearl* and *Aurora Night* wallpapers.
- **Animated aurora** behind your chats.
- **Seven app icons**, picked in Settings. They change the taskbar, tray and notifications.
- **Icon packs** (Default, Remix, Solar) for every menu, or add your own.
- **Bubble shapes.** Sharp, classic or round corners, with or without tails, and rounded avatars.
- **Redesigned sign-in** with boxed fields and a shy monkey on the cloud password step.
- **Falling snow**, because why not.

### 🧰 Power tools
- **Download all media** from a chat: photos, videos, files, music, voice messages and GIFs.
- **Chat stats.** Message, photo, video, file and link counts for any chat, and how many of them are yours.
- **Inline answers** while you type: a calculator, unit conversion (`5 km`, `70 f to c`) and currency rates.
- **Playback speeds** for voice, round and video messages.
- **Message details.** IDs, data centers, dates and file info, with a copy button.
- **Sticker tools.** Save a sticker as PNG, save a whole pack as a zip, hide sticker times, unlimited recent stickers.
- **Fine-tuning.** Seconds in timestamps, full view counts, forward counts, a pencil in place of *edited*, wide channel posts, a centered chat title, and more.

## Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/assets/welcome0.png" alt="Welcome tour"><p align="center"><sub>A welcome tour after sign-in</sub></p></td>
    <td width="50%"><img src="docs/assets/look.png" alt="Pick your look"><p align="center"><sub>Customize live from the tour</sub></p></td>
  </tr>
  <tr>
    <td><img src="docs/assets/palette.png" alt="Command palette"><p align="center"><sub>Command palette, <kbd>Ctrl</kbd>+<kbd>K</kbd></sub></p></td>
    <td><img src="docs/assets/appearance.png" alt="Appearance settings"><p align="center"><sub>App icons and colors</sub></p></td>
  </tr>
  <tr>
    <td><img src="docs/assets/privacy.png" alt="Privacy features"><p align="center"><sub>Privacy, your way</sub></p></td>
    <td><img src="docs/assets/power.png" alt="Power tools"><p align="center"><sub>Power tools built in</sub></p></td>
  </tr>
  <tr>
    <td colspan="2" align="center"><img src="docs/assets/signin.png" alt="Sign-in screen" width="60%"><p align="center"><sub>The redesigned sign-in</sub></p></td>
  </tr>
</table>

## Building from source

Opal builds exactly like Telegram Desktop. Follow the upstream guide for your platform:
[Windows](docs/building-win.md) · [macOS](docs/building-mac.md) · [Linux](docs/building-linux.md).

1. **Get your own API credentials** at [my.telegram.org](https://my.telegram.org) (see [docs/api_credentials.md](docs/api_credentials.md)). This repository contains none.
2. **Fetch the submodules.** `Telegram/lib_ui` is vendored into this repository because Opal changes it. The other submodules are the same commits as upstream:
   ```sh
   git clone https://github.com/icdmkg2/opal-desktop.git
   cd opal-desktop
   git submodule update --init --recursive
   ```
3. **Configure and build:**
   ```bat
   cd Telegram
   configure.bat x64 -D TDESKTOP_API_ID=YOUR_ID -D TDESKTOP_API_HASH=YOUR_HASH -D DESKTOP_APP_DISABLE_AUTOUPDATE=ON
   cmake --build ..\out --config Release --target Telegram
   ```
4. **Optional: build the installer.** Install [Inno Setup 6](https://jrsoftware.org/isinfo.php), then run:
   ```bat
   ISCC.exe Telegram\build\opal_setup.iss
   ```
   It writes `out\Release\OpalSetup-x64-<version>.exe`.

Most Opal code lives in `Telegram/SourceFiles/opal/`. The settings page is in `settings/sections/settings_opal.cpp`, and the new style values are in `ui/opal.style`.

## FAQ

**Is this an official Telegram app?**
No. Opal is an independent, unofficial fork. It is not affiliated with or endorsed by Telegram. It uses the public Telegram API, so the [Telegram API Terms of Service](https://core.telegram.org/api/terms) apply.

**Will my account be safe?**
Opal talks to Telegram's servers through the same MTProto code as Telegram Desktop. Your messages never go anywhere else. One exception: the currency converter fetches public exchange rates from `open.er-api.com`.

**Are deleted messages saved forever?**
No. They are kept in memory only while Opal is running. Nothing extra is written to disk.

## License

Opal is licensed under the **GNU GPL v3** with the OpenSSL exception, like Telegram Desktop. See [LICENSE](LICENSE) and [LEGAL](LEGAL).

## Credits

- [Telegram Desktop](https://github.com/telegramdesktop/tdesktop) and the [desktop-app](https://github.com/desktop-app) libraries, the base of everything here.
- Icon packs from [Remix Icon](https://remixicon.com) (Apache-2.0) and [Solar](https://www.figma.com/community/file/1166831539721848736) (CC BY 4.0), via [Iconify](https://iconify.design).
- Some feature ideas are inspired by [exteraGram](https://github.com/exteraSquad/exteraGram).
