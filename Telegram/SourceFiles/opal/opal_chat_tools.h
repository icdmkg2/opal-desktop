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

// One-click folders built from Telegram's own folder rules.
void ShowFolderPresetsBox(not_null<Window::SessionController*> controller);

// Message counts for a chat: all, yours, and by kind.
void ShowChatStatsBox(
	not_null<Window::SessionController*> controller,
	not_null<PeerData*> peer);

} // namespace Opal
