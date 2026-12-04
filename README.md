<div align="center">

<img src="docs/assets/hero.png" alt="Opal: a prettier, more private Telegram Desktop" width="100%">

<br>

<a href="https://github.com/icdmkg2/opal-desktop/releases/latest"><img alt="Download for Windows" src="https://img.shields.io/badge/Download_for_Windows-7B61E8?style=for-the-badge&logo=windows11&logoColor=white"></a>
&nbsp;
<img alt="Version 1.0" src="https://img.shields.io/badge/version-1.0-2B2840?style=for-the-badge">
<img alt="Based on Telegram Desktop 7.5" src="https://img.shields.io/badge/Telegram_Desktop-7.5-2B2840?style=for-the-badge&logo=telegram&logoColor=white">
<a href="LICENSE"><img alt="GPLv3" src="https://img.shields.io/badge/license-GPLv3-2B2840?style=for-the-badge"></a>

<br><br>

**Opal** is the Telegram Desktop you already know, redesigned.<br>
Glass surfaces, your own colors, real privacy controls and a set of power tools,<br>
all native and fast, with no web views.

<br>

[**Features**](#-privacy-your-way) &nbsp;·&nbsp; [**Install**](#-install) &nbsp;·&nbsp; [**Everything inside**](#-everything-inside) &nbsp;·&nbsp; [**Build**](#-build-from-source) &nbsp;·&nbsp; [**FAQ**](#-faq)

</div>

<br>

<table>
<tr>
<td width="52%"><img src="docs/assets/spot_privacy.png" alt="Privacy features"></td>
<td width="48%">

### 🔒 Privacy, your way

You decide what others can see.

- **Ghost mode.** No read receipts, typing status, online status or story views. Each one is a separate switch.
- **Nothing disappears.** Deleted messages stay with a *deleted* mark, and edits keep their history.
- **Hidden and locked chats.** Hide chats from the list, or lock them behind a code.
- **Clean links.** Tracking parameters are removed from links before they are sent.

</td>
</tr>
<tr>
<td width="48%">

### ⚡ Faster everywhere

Do more without reaching for the mouse.

- **Command palette.** Press <kbd>Ctrl</kbd>+<kbd>K</kbd> to jump to any chat, run actions or flip a setting.
- **Chat tabs.** Keep the chats you are working in one click away.
- **Snippets.** Type `;key` and a space to expand saved text.
- **Bookmarks and reminders.** Save any message, or have it come back later.

</td>
<td width="52%"><img src="docs/assets/spot_speed.png" alt="Command palette"></td>
</tr>
<tr>
<td width="52%"><img src="docs/assets/spot_style.png" alt="Pick your look"></td>
<td width="48%">

### 🎨 Looks the way you want

Opal is built to be looked at.

- **Liquid glass.** A floating top bar and compose pill, with messages scrolling underneath.
- **Your colors.** Accent, bubbles, chat list and glass tint, each with its own day and night value.
- **Opal Light, Night and AMOLED**, plus the *Pearl* and *Aurora Night* wallpapers and an optional animated aurora.
- **Shape it.** Sharp, classic or round bubbles, rounded avatars, three icon packs and seven app icons.

</td>
</tr>
<tr>
<td width="48%">

### 🧰 Power tools built in

Small extras that save time every day.

- **Download all media** from a chat in one go.
- **Chat stats.** Message, media and link counts, and how many are yours.
- **Inline answers.** A calculator, unit conversion and currency rates right in the message field.
- **Playback speed** defaults for voice, round and video messages.

</td>
<td width="52%"><img src="docs/assets/spot_power.png" alt="Power tools"></td>
</tr>
<tr>
<td width="52%"><img src="docs/assets/spot_settings.png" alt="Opal Preferences"></td>
<td width="48%">

### ⚙️ One place for everything

Every Opal option lives in **Settings → Opal Preferences**, grouped into General, Appearance, Chats and Other.

Back up your preferences to a file, share a theme as an `.opaltheme`, or reset everything in one click.

New users get a short **welcome tour** after signing in. It lets them try colors, themes and bubble shapes live.

</td>
</tr>
<tr>
<td width="48%">

### ✨ A softer sign-in

Even the first screen got attention: boxed fields, the app icon on a soft glow, and a shy monkey that covers its eyes whenever your cloud password is shown in plain text.

</td>
<td width="52%"><img src="docs/assets/spot_signin.png" alt="Sign-in screen"></td>
</tr>
</table>

<br>

## 📦 Install

1. Download **`OpalSetup-x64-<version>.exe`** from [Releases](https://github.com/icdmkg2/opal-desktop/releases/latest).
2. Run it. It needs no admin rights. The installer is not code-signed yet, so if SmartScreen warns you, choose **More info → Run anyway**.
3. Sign in as usual, or scan the QR code from your phone.

> [!NOTE]
> **Your existing Telegram is not touched.** Opal installs into `%AppData%\Opal` and keeps its data there. You can run it next to the official app.

> [!TIP]
> **Updates come from this repository.** Opal checks GitHub Releases every few hours and asks before installing. Each download is checked against its SHA-256 digest. You can also check by hand in *Opal Preferences → Other*, or with <kbd>Ctrl</kbd>+<kbd>K</kbd> → *Check for updates*.

<br>

## 🗂 Everything inside

<details>
<summary><b>Privacy</b></summary>
<br>

| Feature | What it does |
|---|---|
| Ghost mode | Hide read receipts, typing, online status and story views. *Read when replying* marks a chat as read only when you answer. |
| Kept deleted messages | Messages deleted while Opal runs stay visible with a *deleted* mark. They are kept in memory only. |
| Edit history | See every earlier version of an edited message. |
| Hidden and locked chats | Remove chats from the list, or protect them with a code. |
| Link cleaning | Strips `utm_*`, `fbclid`, `gclid` and similar from links you send. Link previews can be turned off. |
| Word filter | Covers incoming messages that contain chosen words with a spoiler. |
| Hide my phone number | Masks your number on your own profile, for screen sharing. |
| Ask before sending | Confirm stickers, GIFs and voice messages before they go out. |
| No sponsored messages | Sponsored messages in channels are hidden. |

</details>

<details>
<summary><b>Productivity</b></summary>
<br>

| Feature | What it does |
|---|---|
| Command palette | <kbd>Ctrl</kbd>+<kbd>K</kbd>: chats, actions and quick toggles in one search box. |
| Chat tabs | Open chats as tabs above the message list. |
| Text snippets | `;key` and a space expands to saved text. |
| Bookmarks and reminders | Bookmark messages, or get them back as a scheduled message. |
| Folder presets | One-click folders: Unread, Personal, Groups, Channels, Bots, Unmuted. |
| Admin shortcuts | Permissions, admins, members and recent actions in the chat menu. |
| Message menu extras | Copy as Markdown, Repeat, Save to Saved Messages, Jump to first message, Message details. |
| Hide menu items | Remove the message menu actions and field buttons you never use. |

</details>

<details>
<summary><b>Appearance</b></summary>
<br>

| Feature | What it does |
|---|---|
| Liquid glass | Frosted top bar, compose pill and pinned bar. Optionally frosts the chat list, folder rail, menus, dialogs and emoji panel too. |
| Custom colors | Accent, outgoing and incoming bubbles, chat list and glass tint, each with separate day and night values. |
| Themes | Opal Light, Opal Night and AMOLED black, plus the Pearl and Aurora Night wallpapers. Share themes as `.opaltheme` files. |
| Animated aurora | A slow moving light behind your chats. |
| App icons | Seven variants for the taskbar, tray and notifications. |
| Icon packs | Default, Remix and Solar menu icons, or add your own SVG pack. |
| Bubbles and avatars | Bubble corner radius, tail on or off, and avatar roundness. |
| Chat header | Center the title, hide the status line. |
| Tidy up | Hide stories, the All chats tab, tab counters, reactions, the *edited* label and Premium buttons. |
| Falling snow | A seasonal touch. |

</details>

<details>
<summary><b>Chats and media</b></summary>
<br>

| Feature | What it does |
|---|---|
| Download all media | Photos, videos, files, music, voice messages and GIFs from a chat into one folder. |
| Chat stats | Message, photo, video, file and link counts, and how many of them are yours. |
| Inline answers | Calculator, unit conversion (`5 km`, `70 f to c`) and currency rates while you type. |
| Playback speeds | Default speeds for voice and round messages and for videos. |
| Sticker tools | Save a sticker as PNG or a pack as a zip, hide sticker times, unlimited recent stickers, sticker size. |
| Message details | IDs, data center, dates, forward origin and file info, with a copy button. |
| Fine-tuning | Seconds in timestamps, full view counts, forward counts, a pencil in place of *edited*, wide channel posts, reply colors, zalgo filter, spoilers shown. |

</details>

<br>

## 🛠 Build from source

<details>
<summary><b>Windows build steps</b></summary>
<br>

Opal builds exactly like Telegram Desktop. See the upstream guides for [Windows](docs/building-win.md), [macOS](docs/building-mac.md) and [Linux](docs/building-linux.md) for toolchain setup.

1. **Get your own API credentials** at [my.telegram.org](https://my.telegram.org) (see [docs/api_credentials.md](docs/api_credentials.md)). This repository contains none.
2. **Clone and fetch submodules.** `Telegram/lib_ui` is vendored, because Opal changes it. The other submodules use the same commits as upstream.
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
4. **Build the installer** (optional). Install [Inno Setup 6](https://jrsoftware.org/isinfo.php), then run:
   ```bat
   ISCC.exe Telegram\build\opal_setup.iss
   ```
   It writes `out\Release\OpalSetup-x64-<version>.exe`.

**Where things are:** Opal's code lives in `Telegram/SourceFiles/opal/`. The settings page is `settings/sections/settings_opal.cpp`, and the style values are in `ui/opal.style`.

**Publishing an update:** raise `OpalVersionStr` in `opal/opal_version.h` and `MyAppVersion` in the Inno script. Then create a release tagged `vX.Y` with `OpalSetup-x64-X.Y.exe` attached. Installed copies will offer it.

</details>

<br>

## 💬 FAQ

<details>
<summary><b>Is this an official Telegram app?</b></summary>
<br>
No. Opal is an independent, unofficial fork, not affiliated with or endorsed by Telegram. It uses the public Telegram API, so the <a href="https://core.telegram.org/api/terms">Telegram API Terms of Service</a> apply.
</details>

<details>
<summary><b>Is my account safe?</b></summary>
<br>
Opal talks to Telegram through the same MTProto code as Telegram Desktop, and your messages go nowhere else. Opal makes only two other requests: GitHub, for the update check, and <code>open.er-api.com</code>, for public exchange rates in the currency converter.
</details>

<details>
<summary><b>Are deleted messages stored forever?</b></summary>
<br>
No. They are kept in memory while Opal runs, and nothing extra is written to disk.
</details>

<details>
<summary><b>Can I use it next to the official app?</b></summary>
<br>
Yes. Opal has its own install folder, its own data and its own updates.
</details>

<br>

<div align="center">

<img src="docs/assets/logo.png" width="56" alt="">

**Opal** &nbsp;·&nbsp; GPLv3 with the OpenSSL exception, like Telegram Desktop &nbsp;·&nbsp; [LICENSE](LICENSE) &nbsp;·&nbsp; [LEGAL](LEGAL)

<sub>Built on <a href="https://github.com/telegramdesktop/tdesktop">Telegram Desktop</a> and the <a href="https://github.com/desktop-app">desktop-app</a> libraries.
Icons from <a href="https://remixicon.com">Remix Icon</a> (Apache-2.0) and <a href="https://www.figma.com/community/file/1166831539721848736">Solar</a> (CC BY 4.0) via <a href="https://iconify.design">Iconify</a>.
Some ideas inspired by <a href="https://github.com/exteraSquad/exteraGram">exteraGram</a>.</sub>

</div>
