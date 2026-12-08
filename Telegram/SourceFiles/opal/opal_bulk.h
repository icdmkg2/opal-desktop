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

// Pick several chats, then mute, unmute, archive, unarchive, mark read or
// add them to a folder in one go.
void ShowBulkChatsBox(not_null<Window::SessionController*> controller);

} // namespace Opal
