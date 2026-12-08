/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/click_handler.h"

class HistoryItem;
class DocumentData;

namespace Ui {
class PopupMenu;
} // namespace Ui

namespace Main {
class Session;
class SessionShow;
} // namespace Main

namespace Window {
class SessionController;
} // namespace Window

namespace Opal {

// Deleted messages and old texts, keyed by account, chat and message id.
// With Option::KeepOnDisk they are also saved to tdata/opal_kept.json, so
// they survive a restart even though the server no longer has them.

struct EditEntry {
	TimeId date = 0;
	TextWithEntities text;
};

struct KeptRecord {
	uint64 peer = 0;
	int64 msg = 0;
	QString chat;
	QString sender;
	QString media;
	TimeId date = 0;
	TimeId deletedAt = 0;
	TextWithEntities text;
	std::vector<EditEntry> edits;
	bool deleted = false;
};

void MarkDeleted(not_null<const HistoryItem*> item);
[[nodiscard]] bool IsDeleted(not_null<const HistoryItem*> item);

void RecordEdit(
	not_null<const HistoryItem*> item,
	TimeId date,
	TextWithEntities text);
[[nodiscard]] const std::vector<EditEntry> *EditHistory(
	not_null<const HistoryItem*> item);
// Opens the edit history of the message, for its "edited" label.
[[nodiscard]] ClickHandlerPtr EditHistoryLink(
	not_null<const HistoryItem*> item);

// Every kept deletion or edit of this account, for search.
[[nodiscard]] std::vector<KeptRecord> KeptRecords(
	not_null<Main::Session*> session);
[[nodiscard]] int KeptCount();
void ClearKept();

// Loads the saved file and follows Option::KeepOnDisk.
void StartKept();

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
