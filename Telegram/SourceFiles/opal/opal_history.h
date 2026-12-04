/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class HistoryItem;
class DocumentData;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Main {
class SessionShow;
} // namespace Main

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Kept in memory only: deleted messages and old texts are gone after
// a restart, because the server no longer has them.

struct EditEntry {
	TimeId date = 0;
	TextWithEntities text;
};

void MarkDeleted(not_null<const HistoryItem*> item);
[[nodiscard]] bool IsDeleted(not_null<const HistoryItem*> item);

void RecordEdit(
	not_null<const HistoryItem*> item,
	TimeId date,
	TextWithEntities text);
[[nodiscard]] const std::vector<EditEntry> *EditHistory(
	not_null<const HistoryItem*> item);

void ForgetItem(not_null<const HistoryItem*> item);

// Every message with a kept deletion or edit, for search.
[[nodiscard]] std::vector<not_null<const HistoryItem*>> KeptItems();

// Search over the kept deleted messages and old texts, in all chats.
void ShowKeptSearchBox(not_null<Window::SessionController*> controller);

// Message menu items that can be hidden, in the order of the bits in
// Opal::Number::HiddenMenuItems.
[[nodiscard]] std::vector<QString> HideableMenuItemTitles();
void FilterMessageMenu(not_null<Ui::PopupMenu*> menu);

void AddMessageMenuActions(
	not_null<Ui::PopupMenu*> menu,
	not_null<HistoryItem*> item,
	not_null<Window::SessionController*> controller);

// Every sticker of a pack as numbered PNGs in one zip file.
void SaveStickerPackAsZip(
	std::shared_ptr<Main::SessionShow> show,
	QString title,
	std::vector<not_null<DocumentData*>> documents);

} // namespace Opal
