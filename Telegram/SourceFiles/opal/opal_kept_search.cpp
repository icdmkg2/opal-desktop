/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_history.h"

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
	not_null<const HistoryItem*> item;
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
	for (const auto &item : KeptItems()) {
		if (&item->history()->session() != session) {
			continue;
		}
		const auto deleted = IsDeleted(item);
		auto texts = std::vector<std::pair<QString, QString>>();
		texts.emplace_back(
			item->originalText().text,
			deleted ? u"Deleted"_q : u"Edited, now"_q);
		if (const auto edits = EditHistory(item)) {
			for (const auto &entry : *edits) {
				texts.emplace_back(entry.text.text, u"Edited, before"_q);
			}
		}
		for (const auto &[text, kind] : texts) {
			const auto position = words.isEmpty()
				? 0
				: int(text.indexOf(words, 0, Qt::CaseInsensitive));
			if (position < 0 || text.isEmpty()) {
				continue;
			}
			result.push_back({
				.item = item,
				.label = (item->history()->peer->isSelf()
					? u"Saved Messages"_q
					: item->history()->peer->name()) + u" \u00B7 "_q + kind,
				.snippet = Snippet(text, position, words.size()),
				.date = item->date(),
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
		box->setTitle(rpl::single(u"Search kept messages"_q));
		box->setWidth(st::boxWideWidth);
		const auto field = box->addRow(object_ptr<Ui::InputField>(
			box,
			st::defaultInputField,
			rpl::single(u"Text in deleted or edited messages"_q)));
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
					? u"Nothing kept yet. Deleted messages and old texts of "
						"edited ones are kept while Opal runs, in chats you "
						"had open or loaded."_q
					: u"No kept message has this text."_q)
				: u"Kept while Opal runs; they are gone after a "
					"restart."_q);
			for (const auto &entry : found) {
				const auto row = list->add(object_ptr<FoundRow>(list, entry));
				const auto item = entry.item;
				const auto weak = base::make_weak(item->history());
				const auto id = item->fullId();
				row->setClickedCallback([=] {
					const auto history = weak.get();
					const auto now = history
						? history->owner().message(id)
						: nullptr;
					box->closeBox();
					if (now) {
						controller->showMessage(now);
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
