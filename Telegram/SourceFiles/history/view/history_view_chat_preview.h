/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/unique_qptr.h"

namespace Dialogs {
class Entry;
} // namespace Dialogs

namespace Data {
class Thread;
} // namespace Data

namespace Ui {
class PopupMenu;
class RpWidget;
} // namespace Ui

namespace HistoryView {

struct ChatPreviewAction {
	FullMsgId openItemId;
	bool cancel = false;
	bool openInfo = false;
	bool markRead = false;
	bool markUnread = false;
};

struct ChatPreview {
	base::unique_qptr<Ui::PopupMenu> menu;
	rpl::producer<ChatPreviewAction> actions;
};

[[nodiscard]] ChatPreview MakeChatPreview(
	QWidget *parent,
	not_null<Dialogs::Entry*> entry);

// Opal: the same preview as a plain widget that takes no mouse or focus.
[[nodiscard]] base::unique_qptr<Ui::RpWidget> MakePassiveChatPreview(
	QWidget *parent,
	not_null<Data::Thread*> thread,
	int height);

} // namespace HistoryView
