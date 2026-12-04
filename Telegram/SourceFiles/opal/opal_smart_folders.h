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

// Chat views worked out on this computer from the loaded chat list:
// unread mentions, chats waiting for your reply, bots and unread chats.
void ShowSmartFoldersBox(not_null<Window::SessionController*> controller);

} // namespace Opal
