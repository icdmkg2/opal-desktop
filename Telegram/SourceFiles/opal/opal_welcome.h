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

// A short tour of what Opal adds, with a few switches at the end.
void ShowWelcome(not_null<Window::SessionController*> controller);

// The short tour of what changed in this Opal version.
void ShowWhatsNew(not_null<Window::SessionController*> controller);

// Shows the tour once, a moment after the account's main window opens
// (and after the passcode, if any, is entered).
void ScheduleWelcome(not_null<Window::SessionController*> controller);

} // namespace Opal
