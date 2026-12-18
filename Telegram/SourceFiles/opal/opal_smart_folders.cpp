/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_smart_folders.h"
#include "opal/opal_lang.h"

#include "base/unixtime.h"
#include "data/data_folder.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_unread_things.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "settings/settings_common.h"
#include "ui/layers/generic_box.h"
#include "ui/painter.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

namespace Opal {
namespace {

constexpr auto kDay = TimeId(24 * 60 * 60);

enum class Kind {
	Mentions,
	Unanswered,
	Bots,
	Unread,
};

struct Match {
	not_null<History*> history;
	QString detail;
};

[[nodiscard]] QString Title(Kind kind) {
	switch (kind) {
	case Kind::Mentions: return Opal::Tr(u"Unread mentions"_q);
	case Kind::Unanswered: return Opal::Tr(u"Waiting for your reply"_q);
	case Kind::Bots: return Opal::Tr(u"Bots"_q);
	case Kind::Unread: return Opal::Tr(u"Unread"_q);
	}
	Unexpected("Kind in Opal::Title.");
}

[[nodiscard]] QString Ago(TimeId date) {
	const auto seconds = std::max(base::unixtime::now() - date, 0);
	if (seconds < 3600) {
		return Opal::Tr(u"%1 min ago"_q).arg(std::max(seconds / 60, 1));
	}
	return Opal::Tr(u"%1 h ago"_q).arg(seconds / 3600);
}

[[nodiscard]] std::optional<QString> Check(
		Kind kind,
		not_null<History*> history) {
	const auto peer = history->peer;
	switch (kind) {
	case Kind::Mentions: {
		const auto count = history->unreadMentions().count(0);
		if (count > 0) {
			return (count == 1)
				? Opal::Tr(u"1 mention"_q)
				: Opal::Tr(u"%1 mentions"_q).arg(count);
		}
		return std::nullopt;
	}
	case Kind::Unanswered: {
		const auto user = peer->asUser();
		if (!user || user->isBot() || user->isSelf() || user->isServiceUser()) {
			return std::nullopt;
		}
		const auto last = history->lastMessage();
		if (!last || last->out() || last->isService()) {
			return std::nullopt;
		}
		const auto date = last->date();
		if (base::unixtime::now() - date > kDay) {
			return std::nullopt;
		}
		return Ago(date);
	}
	case Kind::Bots: {
		const auto user = peer->asUser();
		if (!user || !user->isBot()) {
			return std::nullopt;
		}
		const auto unread = history->unreadCount();
		return (unread > 0) ? Opal::Tr(u"%1 unread"_q).arg(unread) : QString();
	}
	case Kind::Unread: {
		const auto unread = history->unreadCount();
		if (unread > 0) {
			return Opal::Tr(u"%1 unread"_q).arg(unread);
		} else if (history->unreadMark()) {
			return Opal::Tr(u"Marked as unread"_q);
		}
		return std::nullopt;
	}
	}
	return std::nullopt;
}

[[nodiscard]] std::vector<Match> Collect(
		not_null<Main::Session*> session,
		Kind kind) {
	auto result = std::vector<Match>();
	const auto add = [&](not_null<Dialogs::MainList*> list) {
		for (const auto &row : list->indexed()->all()) {
			if (const auto history = row->key().history()) {
				if (auto detail = Check(kind, history)) {
					result.push_back({ history, std::move(*detail) });
				}
			}
		}
	};
	auto &data = session->data();
	add(data.chatsList());
	if (const auto archive = data.folderLoaded(Data::Folder::kId)) {
		add(archive->chatsList());
	}
	return result;
}

class Row final : public Ui::RippleButton {
public:
	Row(QWidget *parent, not_null<PeerData*> peer, QString detail)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _peer(peer)
	, _detail(std::move(detail)) {
		resize(width(), st::defaultPeerListItem.height);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.fillRect(rect(), (isOver() || isDown())
			? st::windowBgOver
			: st::windowBg);
		paintRipple(p, 0, 0);
		const auto left = st::boxRowPadding.left();
		const auto size = st::defaultPeerListItem.photoSize;
		_peer->paintUserpic(p, _userpic, left, (height() - size) / 2, size);
		const auto detailWidth = _detail.isEmpty()
			? 0
			: st::normalFont->width(_detail);
		const auto textLeft = left + size + st::boxRowPadding.left();
		const auto available = width()
			- textLeft
			- st::boxRowPadding.right()
			- (detailWidth ? (detailWidth + st::boxRowPadding.left()) : 0);
		const auto baseline = (height() - st::semiboldFont->height) / 2
			+ st::semiboldFont->ascent;
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			textLeft,
			baseline,
			st::semiboldFont->elided(_peer->name(), available));
		if (detailWidth) {
			p.setFont(st::normalFont);
			p.setPen(st::windowSubTextFg);
			p.drawText(
				width() - st::boxRowPadding.right() - detailWidth,
				baseline,
				_detail);
		}
	}

private:
	const not_null<PeerData*> _peer;
	const QString _detail;
	Ui::PeerUserpicView _userpic;

};

void ShowKindBox(
		not_null<Window::SessionController*> controller,
		Kind kind) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Title(kind)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		const auto matches = Collect(&controller->session(), kind);
		if (matches.empty()) {
			list->add(
				object_ptr<Ui::FlatLabel>(
					list,
					rpl::single(Opal::Tr(u"Nothing here right now."_q)),
					st::boxDividerLabel),
				st::boxRowPadding + QMargins(0, 12, 0, 12));
		}
		for (const auto &match : matches) {
			const auto history = match.history;
			const auto row = list->add(object_ptr<Row>(
				list,
				history->peer,
				match.detail));
			row->setClickedCallback([=] {
				box->closeBox();
				controller->showPeerHistory(history);
			});
		}
		list->resizeToWidth(st::boxWideWidth);
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace

void ShowSmartFoldersBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Smart folders"_q)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto session = &controller->session();
		const auto add = [&](Kind kind, const style::icon *icon) {
			const auto count = int(Collect(session, kind).size());
			const auto button = Settings::AddButtonWithLabel(
				box->verticalLayout(),
				rpl::single(Title(kind)),
				rpl::single(QString::number(count)),
				st::settingsButton,
				{ icon });
			button->setClickedCallback([=] {
				ShowKindBox(controller, kind);
			});
		};
		Ui::AddSkip(box->verticalLayout());
		add(Kind::Mentions, &st::menuIconUsername);
		add(Kind::Unanswered, &st::menuIconReply);
		add(Kind::Bots, &st::menuIconBot);
		add(Kind::Unread, &st::menuIconMarkUnread);
		box->verticalLayout()->add(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(Opal::Tr(u"Worked out on this computer from your chat "
					"list. Waiting for your reply lists private chats "
					"whose last message, from the last 24 hours, is "
					"theirs."_q)),
				st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 12, 0, 12));
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
