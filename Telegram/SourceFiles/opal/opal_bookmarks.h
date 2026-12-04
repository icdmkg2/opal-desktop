/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class HistoryItem;

namespace Main {
class Session;
} // namespace Main

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Bookmarks are kept on this computer, per account.
[[nodiscard]] bool IsBookmarked(not_null<HistoryItem*> item);
void ToggleBookmark(not_null<HistoryItem*> item);
[[nodiscard]] int BookmarksCount(not_null<Main::Session*> session);
void ShowBookmarksBox(not_null<Window::SessionController*> controller);

// Picks a time, then forwards the message to Saved Messages scheduled
// for it, so Telegram itself delivers the reminder.
void ShowReminderBox(
	not_null<Window::SessionController*> controller,
	not_null<HistoryItem*> item);

} // namespace Opal
