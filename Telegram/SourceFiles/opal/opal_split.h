/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Data {
class Thread;
} // namespace Data

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Two chats side by side: the chat opens in a window of its own and the
// main window and it share the screen, half each.
void OpenInSplitView(
	not_null<Window::SessionController*> controller,
	not_null<Data::Thread*> thread);

// Splits off the chat open now in `controller`.
void SplitActiveChat(not_null<Window::SessionController*> controller);

} // namespace Opal
