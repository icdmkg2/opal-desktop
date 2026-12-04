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

// Ghost mode for chosen chats only: no read receipts, typing or story
// views go out for them even while the global ghost options are off.
[[nodiscard]] bool IsGhostChat(PeerId peer);
void SetGhostChat(PeerId peer, bool ghost);
[[nodiscard]] int GhostChatsCount();
[[nodiscard]] rpl::producer<> GhostChatsChanges();

// The global option or the chat's own ghost mode.
[[nodiscard]] bool GhostReadsFor(PeerId peer);
[[nodiscard]] bool GhostTypingFor(PeerId peer);
[[nodiscard]] bool GhostStoriesFor(PeerId peer);

// Chats translated as soon as they open, into the chat translation
// language, with Option::FreeTranslation or Premium.
[[nodiscard]] bool IsAutoTranslateChat(PeerId peer);
void SetAutoTranslateChat(PeerId peer, bool enabled);

// Chat menu action and the list in Opal settings.
void ToggleGhostChat(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void ShowGhostChatsBox(not_null<Window::SessionController*> controller);

} // namespace Opal
