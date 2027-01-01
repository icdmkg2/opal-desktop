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
[[nodiscard]] int GhostChatFlags(PeerId peer);
void SetGhostChatFlags(PeerId peer, int flags);
[[nodiscard]] bool IsGhostChat(PeerId peer);
void SetGhostChat(PeerId peer, bool ghost); // All kinds, or none.
[[nodiscard]] int GhostChatsCount();
[[nodiscard]] rpl::producer<> GhostChatsChanges(); // Chats and exceptions.

// "Ghost everywhere except": the global ghost options skip these chats.
[[nodiscard]] bool IsGhostException(PeerId peer);
void SetGhostException(PeerId peer, bool except);

// (The global option, unless the chat is an exception) or the chat's own
// ghost mode.
[[nodiscard]] bool GhostReadsFor(PeerId peer);
[[nodiscard]] bool GhostTypingFor(PeerId peer);
[[nodiscard]] bool GhostStoriesFor(PeerId peer);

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
