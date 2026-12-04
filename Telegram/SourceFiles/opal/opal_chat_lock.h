/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class PeerData;

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Hidden chats leave the chat list; locked chats stay but ask for the
// Opal chat code before opening. Both are kept on this computer only.
[[nodiscard]] bool IsChatHidden(not_null<const PeerData*> peer);
[[nodiscard]] bool IsChatLocked(not_null<const PeerData*> peer);
void ToggleChatHidden(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);
void ToggleChatLocked(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

// False when the chat needs the code first: then asks for it and calls
// `open` once it is right.
[[nodiscard]] bool CheckChatUnlocked(
	not_null<Window::SessionController*> controller,
	PeerId peerId,
	Fn<void()> open);

[[nodiscard]] bool HasChatCode();
[[nodiscard]] rpl::producer<> ChatLockChanges();
void ShowSetChatCodeBox(
	not_null<Window::SessionController*> controller,
	Fn<void()> done = nullptr);
void ShowHiddenChatsBox(not_null<Window::SessionController*> controller);

} // namespace Opal
