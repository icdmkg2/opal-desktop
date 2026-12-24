/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class HistoryItem;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Reminders about messages, kept and shown on this computer. The ones
// that came while Opal was closed are shown when it starts.
void StartReminders();
void AddReminderMenu(
	not_null<Ui::PopupMenu*> menu,
	not_null<HistoryItem*> item,
	not_null<Window::SessionController*> controller);
void ShowRemindersBox(not_null<Window::SessionController*> controller);

} // namespace Opal
