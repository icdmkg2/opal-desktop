/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class DocumentData;

namespace Ui {
class Show;
} // namespace Ui

namespace Opal {

enum class SendKind {
	Other,
	Sticker,
	Gif,
	Voice,
};

[[nodiscard]] SendKind SendKindOf(not_null<DocumentData*> document);

// True when the message can be sent right away. Otherwise asks first and
// calls `send` if the user agrees; `send` may call ConfirmSend again, that
// call returns true.
[[nodiscard]] bool ConfirmSend(
	std::shared_ptr<Ui::Show> show,
	SendKind kind,
	Fn<void()> send);

} // namespace Opal
