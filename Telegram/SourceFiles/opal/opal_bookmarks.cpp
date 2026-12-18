/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_bookmarks.h"
#include "opal/opal_lang.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_data.h"
#include "ui/boxes/choose_date_time.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"bookmarks"_q;
constexpr auto kExcerpt = 120;

struct Bookmark {
	uint64 user = 0;
	PeerId peer = 0;
	MsgId msg = 0;
	QString chat;
	QString text;
	TimeId added = 0;
};

[[nodiscard]] std::vector<Bookmark> Load() {
	auto result = std::vector<Bookmark>();
	for (const auto &value : StoredValue(kKey).toArray()) {
		const auto o = value.toObject();
		result.push_back({
			.user = o.value(u"u"_q).toString().toULongLong(),
			.peer = DeserializePeerId(
				o.value(u"p"_q).toString().toULongLong()),
			.msg = MsgId(o.value(u"m"_q).toString().toLongLong()),
			.chat = o.value(u"n"_q).toString(),
			.text = o.value(u"t"_q).toString(),
			.added = TimeId(o.value(u"d"_q).toInteger()),
		});
	}
	return result;
}

void Save(const std::vector<Bookmark> &list) {
	auto array = QJsonArray();
	for (const auto &b : list) {
		array.push_back(QJsonObject{
			{ u"u"_q, QString::number(b.user) },
			{ u"p"_q, QString::number(SerializePeerId(b.peer)) },
			{ u"m"_q, QString::number(b.msg.bare) },
			{ u"n"_q, b.chat },
			{ u"t"_q, b.text },
			{ u"d"_q, qint64(b.added) },
		});
	}
	SetStoredValue(kKey, array);
}

[[nodiscard]] bool Same(const Bookmark &b, not_null<HistoryItem*> item) {
	return (b.user == item->history()->session().userId().bare)
		&& (b.peer == item->history()->peer->id)
		&& (b.msg == item->id);
}

[[nodiscard]] QString Excerpt(not_null<HistoryItem*> item) {
	auto text = item->notificationText().text.simplified();
	if (text.isEmpty()) {
		text = Opal::Tr(u"Media"_q);
	}
	return (text.size() > kExcerpt)
		? (text.left(kExcerpt - 1) + QChar(0x2026))
		: text;
}

class Row final : public Ui::RippleButton {
public:
	Row(QWidget *parent, Bookmark bookmark)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _bookmark(std::move(bookmark)) {
		resize(width(), st::defaultPeerListItem.height);
		setMouseTracking(true);
	}

	[[nodiscard]] const Bookmark &bookmark() const {
		return _bookmark;
	}
	[[nodiscard]] bool overRemove() const {
		return _overRemove;
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		const auto over = isOver() || isDown();
		p.fillRect(rect(), over ? st::windowBgOver : st::windowBg);
		paintRipple(p, 0, 0);
		const auto left = st::boxRowPadding.left();
		const auto right = st::boxRowPadding.right() + removeSize();
		const auto available = width() - left - right;
		const auto lineHeight = st::normalFont->height;
		const auto top = (height() - 2 * lineHeight - 4) / 2;
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		const auto when = Ui::FormatDateTime(
			base::unixtime::parse(_bookmark.added));
		const auto whenWidth = st::normalFont->width(when);
		p.drawText(
			left,
			top + st::semiboldFont->ascent,
			st::semiboldFont->elided(
				_bookmark.chat,
				std::max(available - whenWidth - 12, 0)));
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			left + available - whenWidth,
			top + st::normalFont->ascent,
			when);
		p.drawText(
			left,
			top + lineHeight + 4 + st::normalFont->ascent,
			st::normalFont->elided(_bookmark.text, available));
		const auto &icon = _overRemove
			? st::menuIconDeleteAttention
			: st::menuIconDelete;
		icon.paint(
			p,
			removeRect().x() + (removeRect().width() - icon.width()) / 2,
			removeRect().y() + (removeRect().height() - icon.height()) / 2,
			width());
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		RippleButton::mouseMoveEvent(e);
		const auto over = removeRect().contains(e->pos());
		if (_overRemove != over) {
			_overRemove = over;
			update();
		}
	}
	void leaveEventHook(QEvent *e) override {
		RippleButton::leaveEventHook(e);
		_overRemove = false;
		update();
	}

private:
	[[nodiscard]] int removeSize() const {
		return st::menuIconDelete.width() + 2 * st::boxRowPadding.right();
	}
	[[nodiscard]] QRect removeRect() const {
		return QRect(width() - removeSize(), 0, removeSize(), height());
	}

	Bookmark _bookmark;
	bool _overRemove = false;

};

void FillBookmarks(
		not_null<Ui::GenericBox*> box,
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller) {
	while (list->count()) {
		delete list->widgetAt(0);
	}
	const auto user = controller->session().userId().bare;
	auto all = Load();
	auto mine = std::vector<Bookmark>();
	for (const auto &b : all) {
		if (b.user == user) {
			mine.push_back(b);
		}
	}
	ranges::sort(mine, ranges::greater(), &Bookmark::added);
	if (mine.empty()) {
		list->add(
			object_ptr<Ui::FlatLabel>(
				list,
				rpl::single(Opal::Tr(u"No bookmarks yet. Right-click a message "
					"and choose Bookmark to keep it here."_q)),
				st::boxLabel),
			st::boxRowPadding + QMargins(0, 12, 0, 12));
	}
	for (const auto &bookmark : mine) {
		const auto row = list->add(object_ptr<Row>(list, bookmark));
		row->setClickedCallback([=] {
			const auto &b = row->bookmark();
			if (row->overRemove()) {
				auto list = Load();
				list.erase(ranges::remove_if(list, [&](const Bookmark &o) {
					return (o.user == b.user)
						&& (o.peer == b.peer)
						&& (o.msg == b.msg);
				}), end(list));
				Save(list);
				return;
			}
			const auto peer = b.peer;
			const auto msg = b.msg;
			box->closeBox();
			controller->showPeerHistory(
				peer,
				Window::SectionShow::Way::Forward,
				msg);
		});
	}
	list->resizeToWidth(st::boxWideWidth);
}

} // namespace

bool IsBookmarked(not_null<HistoryItem*> item) {
	return ranges::any_of(Load(), [&](const Bookmark &b) {
		return Same(b, item);
	});
}

void ToggleBookmark(not_null<HistoryItem*> item) {
	auto list = Load();
	const auto i = ranges::find_if(list, [&](const Bookmark &b) {
		return Same(b, item);
	});
	if (i != end(list)) {
		list.erase(i);
	} else {
		list.push_back({
			.user = item->history()->session().userId().bare,
			.peer = item->history()->peer->id,
			.msg = item->id,
			.chat = item->history()->peer->name(),
			.text = Excerpt(item),
			.added = base::unixtime::now(),
		});
	}
	Save(list);
}

int BookmarksCount(not_null<Main::Session*> session) {
	const auto user = session->userId().bare;
	return int(ranges::count(Load(), user, &Bookmark::user));
}

void ShowBookmarksBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Bookmarks"_q)));
		box->setWidth(st::boxWideWidth);
		box->setMaxHeight(st::boxMaxListHeight);
		box->setNoContentMargin(true);
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		FillBookmarks(box, list, controller);
		StoredChanges(kKey) | rpl::on_next([=] {
			FillBookmarks(box, list, controller);
		}, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void ShowReminderBox(
		not_null<Window::SessionController*> controller,
		not_null<HistoryItem*> item) {
	const auto session = &controller->session();
	const auto fullId = item->fullId();
	const auto weak = base::make_weak(controller);
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto done = [=](TimeId time) {
			const auto strong = session->data().message(fullId);
			if (!strong) {
				box->closeBox();
				return;
			}
			auto action = Api::SendAction(
				session->data().history(session->user()));
			action.options.scheduled = time;
			if (strong->allowsForward()) {
				session->api().forwardMessages(
					{ .items = { strong } },
					action);
			} else {
				auto message = Api::MessageToSend(action);
				message.textWithTags = {
					u"Reminder: "_q
						+ strong->history()->peer->name()
						+ u"\n"_q
						+ Excerpt(strong),
				};
				session->api().sendMessage(std::move(message));
			}
			box->closeBox();
			if (const auto strong = weak.get()) {
				strong->showToast(Opal::Tr(u"Reminder set. It arrives in Saved "
					"Messages at "_q) + Ui::FormatDateTime(
						base::unixtime::parse(time)) + '.');
			}
		};
		Ui::ChooseDateTimeBox(box, {
			.title = rpl::single(Opal::Tr(u"Remind me"_q)),
			.submit = rpl::single(Opal::Tr(u"Set reminder"_q)),
			.done = done,
			.min = [] { return base::unixtime::now() + 60; },
			.time = base::unixtime::now() + 3600,
			.max = [] {
				return base::unixtime::now() + 365 * 24 * 3600;
			},
		});
	}));
}

} // namespace Opal
