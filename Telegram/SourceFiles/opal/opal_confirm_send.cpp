/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_confirm_send.h"
#include "opal/opal_lang.h"

#include "data/data_document.h"
#include "lang/lang_keys.h"
#include "opal/opal_settings.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/show.h"

namespace Opal {
namespace {

bool Confirmed = false;

[[nodiscard]] bool Asks(SendKind kind) {
	switch (kind) {
	case SendKind::Sticker: return Enabled(Option::ConfirmStickers);
	case SendKind::Gif: return Enabled(Option::ConfirmGifs);
	case SendKind::Voice: return Enabled(Option::ConfirmVoice);
	case SendKind::Other: return false;
	}
	return false;
}

[[nodiscard]] QString Question(SendKind kind) {
	switch (kind) {
	case SendKind::Sticker: return Opal::Tr(u"Send this sticker?"_q);
	case SendKind::Gif: return Opal::Tr(u"Send this GIF?"_q);
	case SendKind::Voice: return Opal::Tr(u"Send this voice message?"_q);
	case SendKind::Other: break;
	}
	return QString();
}

} // namespace

SendKind SendKindOf(not_null<DocumentData*> document) {
	if (document->sticker()) {
		return SendKind::Sticker;
	} else if (document->isGifv() || document->isAnimation()) {
		return SendKind::Gif;
	} else if (document->isVoiceMessage()) {
		return SendKind::Voice;
	}
	return SendKind::Other;
}

bool ConfirmSend(
		std::shared_ptr<Ui::Show> show,
		SendKind kind,
		Fn<void()> send) {
	if (base::take(Confirmed) || !Asks(kind) || !show) {
		return true;
	}
	show->showBox(Ui::MakeConfirmBox({
		.text = Question(kind),
		.confirmed = [=](Fn<void()> close) {
			close();
			Confirmed = true;
			send();
			Confirmed = false;
		},
		.confirmText = tr::lng_send_button(),
	}));
	return false;
}

} // namespace Opal
