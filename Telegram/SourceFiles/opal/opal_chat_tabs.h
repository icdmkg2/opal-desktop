/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// A row of tabs for the chats opened in this window, floating over the
// top of the message list (`messages`, a child of `parent`), `topSkip`
// below its top edge (for lists that run under a glass top bar).
void SetupChatTabs(
	not_null<Ui::RpWidget*> parent,
	not_null<Ui::RpWidget*> messages,
	not_null<Window::SessionController*> controller,
	rpl::producer<int> topSkip = rpl::single(0));

// The tabs closed in this window, the last one first.
[[nodiscard]] bool HasClosedTabs(
	not_null<Window::SessionController*> controller);
bool ReopenClosedTab(not_null<Window::SessionController*> controller);

} // namespace Opal
