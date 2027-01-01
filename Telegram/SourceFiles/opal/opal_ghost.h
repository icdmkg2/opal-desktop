/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

namespace GhostFlag {
inline constexpr auto Reads = 0x01;
inline constexpr auto Typing = 0x02;
inline constexpr auto Stories = 0x04;
inline constexpr auto All = Reads | Typing | Stories;
} // namespace GhostFlag

// Ghost mode for chosen chats only: the chosen kinds (read receipts,
// typing, story views) don't go out for them even with the global ghost
// options off.
[[nodiscard]] int GhostChatFlags(not_null<const PeerData*> peer);
void SetGhostChatFlags(not_null<const PeerData*> peer, int flags);
[[nodiscard]] bool IsGhostChat(not_null<const PeerData*> peer);
void SetGhostChat(not_null<const PeerData*> peer, bool ghost); // All kinds, or none.

// "Ghost everywhere except": the global ghost options skip these chats.
[[nodiscard]] bool IsGhostException(not_null<const PeerData*> peer);
void SetGhostException(not_null<const PeerData*> peer, bool except);

// (The global option, unless the chat is an exception) or the chat's own
// ghost mode.
[[nodiscard]] bool GhostReadsFor(not_null<const PeerData*> peer);
[[nodiscard]] bool GhostTypingFor(not_null<const PeerData*> peer);
[[nodiscard]] bool GhostStoriesFor(not_null<const PeerData*> peer);

// Only the specific session's peer may use this one-shot allowance.
void AllowNextRead(not_null<const PeerData*> peer);
[[nodiscard]] bool ConsumeAllowedRead(not_null<const PeerData*> peer);
[[nodiscard]] bool ReadAllowed(not_null<const PeerData*> peer);

// Chats translated as soon as they open, into the chat translation
// language, with Option::FreeTranslation or Premium.
[[nodiscard]] bool IsAutoTranslateChat(not_null<PeerData*> peer);
void SetAutoTranslateChat(not_null<PeerData*> peer, bool enabled);

// Chat menu action and the list in Opal settings.
void ToggleGhostChat(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void ShowGhostChatsBox(not_null<Window::SessionController*> controller);
void ShowGhostChatBox(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void ToggleGhostException(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

} // namespace Opal
