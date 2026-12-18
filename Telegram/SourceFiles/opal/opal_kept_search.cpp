/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_history.h"
#include "opal/opal_lang.h"
#include "opal/opal_settings.h"

#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

namespace Opal {
namespace {

constexpr auto kMaxResults = 100;

struct Found {
	KeptRecord record;
	QString label;
	QString snippet;
	TimeId date = 0;
};

// Some text around the first match, on one line.
[[nodiscard]] QString Snippet(const QString &text, int position, int size) {
	const auto simple = QString(text).replace('\n', ' ');
	const auto from = std::max(position - 24, 0);
	auto result = simple.mid(from, 90);
	if (from > 0) {
		result = QChar(0x2026) + result;
	}
	if (from + 90 < simple.size()) {
		result += QChar(0x2026);
	}
	return result;
}

[[nodiscard]] std::vector<Found> Search(
		not_null<Main::Session*> session,
		const QString &query) {
	auto result = std::vector<Found>();
	const auto words = query.trimmed();
	for (auto &record : KeptRecords(session)) {
		auto texts = std::vector<std::pair<QString, QString>>();
		if (record.deleted) {
			texts.emplace_back(
				record.text.text.isEmpty() ? record.media : record.text.text,
				Opal::Tr(u"Deleted"_q));
		} else {
			const auto item = session->data().message(
				PeerId(record.peer),
				MsgId(record.msg));
			if (item) {
				texts.emplace_back(item->originalText().text, Opal::Tr(u"Edited, now"_q));
			}
		}
		for (const auto &entry : record.edits) {
			texts.emplace_back(entry.text.text, Opal::Tr(u"Edited, before"_q));
		}
		for (const auto &[text, kind] : texts) {
			const auto position = words.isEmpty()
				? 0
				: int(text.indexOf(words, 0, Qt::CaseInsensitive));
			if (position < 0 || text.isEmpty()) {
				continue;
			}
			const auto date = std::max(record.date, record.deletedAt);
			result.push_back({
				.record = record,
				.label = record.chat + u" \u00B7 "_q + kind,
				.snippet = Snippet(text, position, words.size()),
				.date = date,
			});
			break;
		}
	}
	ranges::sort(result, ranges::greater(), &Found::date);
	if (result.size() > kMaxResults) {
		result.erase(result.begin() + kMaxResults, result.end());
	}
	return result;
}

void ShowKeptRecordBox(
		not_null<Window::SessionController*> controller,
		KeptRecord record) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Deleted message"_q)));
		box->setWidth(st::boxWideWidth);
		const auto date = [](TimeId value) {
			return langDateTimeFull(base::unixtime::parse(value));
		};
		auto details = record.chat;
		if (!record.sender.isEmpty() && record.sender != record.chat) {
			details += u" \u00B7 "_q + record.sender;
		}
		details += u"\nSent "_q + date(record.date);
		if (record.deletedAt) {
			details += u"\nDeleted "_q + date(record.deletedAt);
		}
		if (!record.media.isEmpty()) {
			details += u"\n"_q + record.media;
		}
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(details),
			st::boxDividerLabel));
		const auto label = box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(record.text.empty()
				? TextWithEntities{ Opal::Tr(u"(no text)"_q) }
				: record.text),
			st::boxLabel));
		label->setSelectable(true);
		const auto session = &controller->session();
		box->addButton(rpl::single(Opal::Tr(u"Open chat"_q)), [=] {
			const auto history = session->data().historyLoaded(
				PeerId(record.peer));
			box->closeBox();
			if (history) {
				controller->showPeerHistory(history);
			}
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

class FoundRow final : public Ui::RippleButton {
public:
	FoundRow(QWidget *parent, Found found)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _found(std::move(found)) {
		resize(width(), st::normalFont->height * 2 + st::boxRowPadding.left());
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), (isOver() || isDown())
			? st::windowBgOver
			: st::windowBg);
		paintRipple(p, 0, 0);
		const auto left = st::boxRowPadding.left();
		const auto available = width() - left - st::boxRowPadding.right();
		const auto date = langDateTime(base::unixtime::parse(_found.date));
		const auto dateWidth = st::normalFont->width(date);
		const auto top = (height() - st::normalFont->height * 2) / 2;
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			left,
			top + st::semiboldFont->ascent,
			st::semiboldFont->elided(
				_found.label,
				available - dateWidth - left));
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			width() - st::boxRowPadding.right() - dateWidth,
			top + st::normalFont->ascent,
			date);
		p.drawText(
			left,
			top + st::normalFont->height + st::normalFont->ascent,
			st::normalFont->elided(_found.snippet, available));
	}

private:
	const Found _found;

};

} // namespace

void ShowKeptSearchBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Search kept messages"_q)));
		box->setWidth(st::boxWideWidth);
		const auto field = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(Opal::Tr(u"Text in deleted or edited messages"_q))));
		const auto status = box->addRow(
			object_ptr<Ui::FlatLabel>(box, QString(), st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 8, 0, 4));
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		const auto session = &controller->session();
		const auto refresh = [=] {
			while (list->count()) {
				delete list->widgetAt(0);
			}
			const auto query = field->getLastText();
			const auto found = Search(session, query);
			status->setText(found.empty()
				? (query.trimmed().isEmpty()
					? Opal::Tr(u"Nothing kept yet. Deleted messages and old texts of "
						"edited ones are kept from chats Opal has loaded."_q)
					: Opal::Tr(u"No kept message has this text."_q))
				: Enabled(Option::KeepOnDisk)
				? Opal::Tr(u"Saved on this computer, so they survive a restart."_q)
				: Opal::Tr(u"Kept while Opal runs; they are gone after a "
					"restart."_q));
			for (const auto &entry : found) {
				const auto row = list->add(object_ptr<FoundRow>(list, entry));
				const auto record = entry.record;
				row->setClickedCallback([=] {
					const auto peer = PeerId(record.peer);
					const auto now = session->data().message(
						peer,
						MsgId(record.msg));
					const auto history = session->data().historyLoaded(peer);
					box->closeBox();
					if (now) {
						controller->showMessage(now);
					} else if (record.deleted) {
						ShowKeptRecordBox(controller, record);
					} else if (history) {
						controller->showPeerHistory(history);
					}
				});
			}
			list->resizeToWidth(st::boxWideWidth);
		};
		field->changes() | rpl::on_next(refresh, field->lifetime());
		refresh();
		box->setFocusCallback([=] { field->setFocusFast(); });
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
