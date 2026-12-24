/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_reminders.h"

#include "apiwrap.h"
#include "base/random.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "opal/opal_bookmarks.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_data.h"
#include "opal/opal_lang.h"
#include "ui/boxes/choose_date_time.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/vertical_layout.h"
#include "window/notifications_manager.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"
#include "styles/style_widgets.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"message_reminders"_q;
constexpr auto kCheckEach = 5 * crl::time(1000);
constexpr auto kSnooze = TimeId(10 * 60);
constexpr auto kHour = TimeId(60 * 60);
constexpr auto kExcerpt = 120;

struct Reminder {
	QString id;
	uint64 user = 0;
	PeerId peer = 0;
	MsgId msg = 0;
	QString chat;
	QString text;
	TimeId when = 0;
};

struct State {
	base::Timer timer;
	base::flat_set<QString> notified; // The system notification was shown.
	base::flat_set<QString> showing; // The box is open.
};

[[nodiscard]] State &Instance() {
	// Not destroyed at exit: the timer must not outlive the application.
	static const auto result = new State();
	return *result;
}

[[nodiscard]] std::vector<Reminder> Load() {
	auto result = std::vector<Reminder>();
	for (const auto &value : StoredValue(kKey).toArray()) {
		const auto o = value.toObject();
		result.push_back({
			.id = o.value(u"i"_q).toString(),
			.user = o.value(u"u"_q).toString().toULongLong(),
			.peer = DeserializePeerId(
				o.value(u"p"_q).toString().toULongLong()),
			.msg = MsgId(o.value(u"m"_q).toString().toLongLong()),
			.chat = o.value(u"n"_q).toString(),
			.text = o.value(u"t"_q).toString(),
			.when = TimeId(o.value(u"w"_q).toInteger()),
		});
	}
	return result;
}

void Save(const std::vector<Reminder> &list) {
	auto array = QJsonArray();
	for (const auto &r : list) {
		array.push_back(QJsonObject{
			{ u"i"_q, r.id },
			{ u"u"_q, QString::number(r.user) },
			{ u"p"_q, QString::number(SerializePeerId(r.peer)) },
			{ u"m"_q, QString::number(r.msg.bare) },
			{ u"n"_q, r.chat },
			{ u"t"_q, r.text },
			{ u"w"_q, qint64(r.when) },
		});
	}
	SetStoredValue(kKey, array);
}

void Remove(const QString &id) {
	auto list = Load();
	list.erase(ranges::remove(list, id, &Reminder::id), end(list));
	Save(list);
}

void Snooze(const QString &id) {
	auto list = Load();
	const auto i = ranges::find(list, id, &Reminder::id);
	if (i != end(list)) {
		i->when = base::unixtime::now() + kSnooze;
		Instance().notified.remove(id);
		Save(list);
	}
}

[[nodiscard]] Main::Session *FindSession(uint64 user) {
	for (const auto &[index, account] : Core::App().domain().accounts()) {
		const auto session = account->maybeSession();
		if (session && session->userId().bare == user) {
			return session;
		}
	}
	return nullptr;
}

[[nodiscard]] bool IsPrivate(not_null<const PeerData*> peer) {
	return IsChatHidden(peer) || IsChatLocked(peer);
}

[[nodiscard]] QString WhenText(TimeId when) {
	return Ui::FormatDateTime(base::unixtime::parse(when));
}

void ShowToast(not_null<Main::Session*> session, const Reminder &reminder) {
	const auto peer = session->data().peerLoaded(reminder.peer);
	if (peer && IsPrivate(peer)) {
		return;
	}
	const auto id = FullMsgId(reminder.peer, reminder.msg);
	const auto weak = base::make_weak(session);
	const auto show = [=] {
		const auto strong = weak.get();
		const auto item = strong ? strong->data().message(id) : nullptr;
		if (!item) {
			return;
		}
		auto &notifications = Core::App().notifications();
		const auto &settings = Core::App().settings();
		if (settings.desktopNotify() && !notifications.manager().skipToast()) {
			notifications.manager().showNotification({ .item = item });
		}
		if (settings.soundNotify()) {
			notifications.manager().maybePlaySound([=] {
				Core::App().notifications().playSound(strong, 0);
			});
		}
	};
	if (session->data().message(id)) {
		show();
	} else if (peer) {
		session->api().requestMessageData(peer, reminder.msg, show);
	}
}

void OpenMessage(const Reminder &reminder) {
	const auto session = FindSession(reminder.user);
	if (!session) {
		return;
	}
	const auto peer = session->data().peerLoaded(reminder.peer);
	if (const auto window = session->tryResolveWindow(peer)) {
		window->showPeerHistory(
			reminder.peer,
			Window::SectionShow::Way::ClearStack,
			reminder.msg);
	}
}

void ShowDueBox(
		not_null<Window::SessionController*> controller,
		not_null<Main::Session*> session,
		const Reminder &reminder) {
	const auto id = reminder.id;
	const auto peer = session->data().peerLoaded(reminder.peer);
	const auto hidden = peer && IsPrivate(peer);
	const auto text = hidden
		? Opal::Tr(u"A message in a locked or hidden chat."_q)
		: reminder.text.isEmpty()
		? reminder.chat
		: (reminder.chat + u"\n\n"_q + reminder.text);
	Instance().showing.emplace(id);
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		const auto snoozed = box->lifetime().make_state<bool>(false);
		box->setTitle(rpl::single(Opal::Tr(u"Reminder"_q)));
		box->setWidth(st::boxWideWidth);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(text),
			st::boxLabel));
		box->boxClosing() | rpl::on_next([=] {
			Instance().showing.remove(id);
			if (!*snoozed) {
				Remove(id);
			}
		}, box->lifetime());
		box->addButton(rpl::single(Opal::Tr(u"Open message"_q)), [=] {
			const auto copy = reminder;
			box->closeBox();
			OpenMessage(copy);
		});
		box->addButton(rpl::single(Opal::Tr(u"In 10 minutes"_q)), [=] {
			*snoozed = true;
			Snooze(id);
			box->closeBox();
		});
		box->addLeftButton(tr::lng_close(), [=] { box->closeBox(); });
	}), Ui::LayerOption::KeepOther);
}

void Check() {
	if (Core::Quitting() || !Core::IsAppLaunched()) {
		return;
	}
	const auto list = Load();
	if (list.empty()) {
		return;
	}
	auto &state = Instance();
	const auto now = base::unixtime::now();
	for (const auto &reminder : list) {
		if (reminder.when > now || state.showing.contains(reminder.id)) {
			continue;
		}
		const auto session = FindSession(reminder.user);
		if (!session) {
			continue;
		}
		if (state.notified.emplace(reminder.id).second) {
			ShowToast(session, reminder);
		}
		if (Core::App().passcodeLocked()) {
			continue;
		}
		const auto window = Core::App().activePrimaryWindow();
		const auto controller = window
			? window->sessionController()
			: nullptr;
		if (controller) {
			ShowDueBox(controller, session, reminder);
		}
	}
}

void Add(
		not_null<Window::SessionController*> controller,
		FullMsgId itemId,
		TimeId when) {
	const auto item = controller->session().data().message(itemId);
	if (!item) {
		return;
	}
	const auto peer = item->history()->peer;
	auto text = QString();
	if (!IsPrivate(peer)) {
		text = item->notificationText().text.simplified();
		if (text.size() > kExcerpt) {
			text = text.left(kExcerpt - 1) + QChar(0x2026);
		}
	}
	auto list = Load();
	list.push_back({
		.id = QString::number(base::RandomValue<uint64>(), 16),
		.user = controller->session().userId().bare,
		.peer = peer->id,
		.msg = item->id,
		.chat = IsPrivate(peer)
			? QString()
			: peer->isSelf()
			? tr::lng_saved_messages(tr::now)
			: peer->name(),
		.text = text,
		.when = when,
	});
	Save(list);
	controller->showToast(
		Opal::Tr(u"Reminder set for %1."_q).arg(WhenText(when)));
}

[[nodiscard]] TimeId TomorrowMorning() {
	return base::unixtime::serialize(
		QDateTime(QDate::currentDate().addDays(1), QTime(9, 0)));
}

void ShowPickTimeBox(
		not_null<Window::SessionController*> controller,
		FullMsgId itemId) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		Ui::ChooseDateTimeBox(box, {
			.title = rpl::single(Opal::Tr(u"Remind me"_q)),
			.submit = rpl::single(Opal::Tr(u"Set reminder"_q)),
			.done = [=](TimeId time) {
				box->closeBox();
				Add(controller, itemId, time);
			},
			.min = [] { return base::unixtime::now() + 60; },
			.time = base::unixtime::now() + kHour,
			.max = [] {
				return base::unixtime::now() + 365 * 24 * kHour;
			},
		});
	}));
}

void FillReminders(
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller) {
	while (list->count()) {
		delete list->widgetAt(0);
	}
	const auto session = &controller->session();
	auto mine = Load();
	mine.erase(ranges::remove_if(mine, [&](const Reminder &r) {
		return (r.user != session->userId().bare);
	}), end(mine));
	ranges::sort(mine, ranges::less(), &Reminder::when);
	list->add(
		object_ptr<Ui::FlatLabel>(
			list,
			rpl::single(mine.empty()
				? Opal::Tr(u"No reminders yet. Right-click a message and "
					"choose Remind me."_q)
				: Opal::Tr(u"Reminders come while Opal is running, the missed "
					"ones when it starts. Click one to remove it."_q)),
			st::boxDividerLabel),
		st::boxRowPadding + QMargins(0, 12, 0, 8));
	for (const auto &reminder : mine) {
		const auto peer = session->data().peerLoaded(reminder.peer);
		const auto hidden = reminder.chat.isEmpty()
			|| (peer && IsPrivate(peer));
		auto title = WhenText(reminder.when) + u" \u00B7 "_q;
		if (hidden) {
			title += Opal::Tr(u"A message in a locked or hidden chat."_q);
		} else {
			title += reminder.chat + u": "_q + reminder.text;
		}
		const auto button = list->add(object_ptr<Ui::SettingsButton>(
			list,
			rpl::single(title),
			st::settingsButtonNoIcon));
		button->setClickedCallback([id = reminder.id] {
			// The list is filled again, so not from the button itself.
			crl::on_main([=] { Remove(id); });
		});
	}
	list->resizeToWidth(st::boxWideWidth);
}

} // namespace

void StartReminders() {
	auto &timer = Instance().timer;
	timer.setCallback(Check);
	timer.callEach(kCheckEach);
}

void AddReminderMenu(
		not_null<Ui::PopupMenu*> menu,
		not_null<HistoryItem*> item,
		not_null<Window::SessionController*> controller) {
	const auto itemId = item->fullId();
	auto submenu = std::make_unique<Ui::PopupMenu>(
		menu,
		st::popupMenuWithIcons);
	const auto add = [&](const QString &text, Fn<TimeId()> when) {
		submenu->addAction(text, [=] {
			Add(controller, itemId, when());
		}, &st::menuIconSchedule);
	};
	add(Opal::Tr(u"In 20 minutes"_q), [] {
		return base::unixtime::now() + 20 * 60;
	});
	add(Opal::Tr(u"In 1 hour"_q), [] {
		return base::unixtime::now() + kHour;
	});
	add(Opal::Tr(u"In 3 hours"_q), [] {
		return base::unixtime::now() + 3 * kHour;
	});
	add(Opal::Tr(u"Tomorrow at 9:00"_q), TomorrowMorning);
	submenu->addAction(Opal::Tr(u"Pick a time\u2026"_q), [=] {
		ShowPickTimeBox(controller, itemId);
	}, &st::menuIconSchedule);
	submenu->addSeparator();
	submenu->addAction(Opal::Tr(u"Through Saved Messages\u2026"_q), [=] {
		if (const auto strong = controller->session().data().message(itemId)) {
			ShowReminderBox(controller, strong);
		}
	}, &st::menuIconSavedMessages);
	menu->addAction(
		Opal::Tr(u"Remind me"_q),
		std::move(submenu),
		&st::menuIconSchedule);
}

void ShowRemindersBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Reminders"_q)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		FillReminders(list, controller);
		StoredChanges(kKey) | rpl::on_next([=] {
			FillReminders(list, controller);
		}, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
