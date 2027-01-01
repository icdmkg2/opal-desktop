/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_recurring.h"
#include "opal/opal_lang.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "base/random.h"
#include "base/timer.h"
#include "base/unixtime.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_thread.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"recurring_messages"_q;
constexpr auto kDay = TimeId(24 * 60 * 60);
constexpr auto kMaxAhead = TimeId(300) * kDay;
constexpr auto kMaxCopiesAtOnce = 40;
constexpr auto kRetryEach = crl::time(60 * 1000);
constexpr auto kCheckEach = crl::time(60 * 60 * 1000);

struct Rule {
	QString id;
	uint64 user = 0;
	uint64 peer = 0;
	int64 topic = 0;
	QString text;
	QByteArray tags;
	TimeId period = 0;
	TimeId next = 0;
	bool silent = false;
};

[[nodiscard]] std::vector<Rule> ReadRules() {
	auto result = std::vector<Rule>();
	for (const auto &value : StoredValue(kKey).toArray()) {
		const auto object = value.toObject();
		auto rule = Rule{
			.id = object.value(u"id"_q).toString(),
			.user = object.value(u"user"_q).toString().toULongLong(),
			.peer = object.value(u"peer"_q).toString().toULongLong(),
			.topic = object.value(u"topic"_q).toString().toLongLong(),
			.text = object.value(u"text"_q).toString(),
			.tags = QByteArray::fromBase64(
				object.value(u"tags"_q).toString().toLatin1()),
			.period = TimeId(object.value(u"period"_q).toInt()),
			.next = TimeId(object.value(u"next"_q).toDouble()),
			.silent = object.value(u"silent"_q).toBool(),
		};
		if (!rule.id.isEmpty() && rule.peer && rule.period > 0) {
			result.push_back(std::move(rule));
		}
	}
	return result;
}

void WriteRules(const std::vector<Rule> &rules) {
	auto array = QJsonArray();
	for (const auto &rule : rules) {
		array.push_back(QJsonObject{
			{ u"id"_q, rule.id },
			{ u"user"_q, QString::number(rule.user) },
			{ u"peer"_q, QString::number(rule.peer) },
			{ u"topic"_q, QString::number(rule.topic) },
			{ u"text"_q, rule.text },
			{ u"tags"_q, QString::fromLatin1(rule.tags.toBase64()) },
			{ u"period"_q, int(rule.period) },
			{ u"next"_q, double(rule.next) },
			{ u"silent"_q, rule.silent },
		});
	}
	SetStoredValue(kKey, array);
}

// How far ahead copies are kept scheduled: a few repeats, at least two
// weeks, and within the server's scheduling limit.
[[nodiscard]] TimeId Horizon(TimeId period) {
	return std::clamp(period * 4, 14 * kDay, kMaxAhead);
}

[[nodiscard]] QString PeriodText(TimeId period) {
	switch (period) {
	case kDay: return Opal::Tr(u"Every day"_q);
	case 7 * kDay: return Opal::Tr(u"Every week"_q);
	case 14 * kDay: return Opal::Tr(u"Every 2 weeks"_q);
	case 30 * kDay: return Opal::Tr(u"Every month"_q);
	case 91 * kDay: return Opal::Tr(u"Every 3 months"_q);
	case 182 * kDay: return Opal::Tr(u"Every 6 months"_q);
	case 365 * kDay: return Opal::Tr(u"Every year"_q);
	}
	if (period % kDay == 0) {
		return Opal::Tr(u"Every %1 days"_q).arg(period / kDay);
	} else if (period % 60 == 0) {
		return Opal::Tr(u"Every %1 minutes"_q).arg(period / 60);
	}
	return Opal::Tr(u"Every %1 seconds"_q).arg(period);
}

void SendCopy(
		not_null<PeerData*> peer,
		const Rule &rule,
		TimeId when) {
	const auto session = &peer->session();
	const auto history = session->data().history(peer);
	auto options = Api::SendOptions();
	options.scheduled = when;
	if (rule.silent) {
		options.silent = true;
	}
	auto action = Api::SendAction(history, options);
	action.clearDraft = false;
	if (rule.topic) {
		action.replyTo.topicRootId = MsgId(rule.topic);
		action.replyTo.messageId = FullMsgId(peer->id, MsgId(rule.topic));
	}
	auto message = Api::MessageToSend(action);
	message.textWithTags = TextWithTags{
		rule.text,
		TextUtilities::DeserializeTags(rule.tags, rule.text.size()),
	};
	session->api().sendMessage(std::move(message));
}

// Schedules the copies that came into the horizon since the last check.
crl::time TopUp(not_null<Main::Session*> session) {
	if (!Enabled(Option::FreeRepeat)) {
		return kCheckEach;
	}
	auto rules = ReadRules();
	const auto user = session->uniqueId();
	const auto now = base::unixtime::now();
	auto changed = false;
	auto delay = kCheckEach;
	for (auto &rule : rules) {
		if (rule.user != user) {
			continue;
		}
		// Copies missed while Opal and the server queue ran dry are
		// skipped, not sent late in a burst.
		while (rule.next <= now + 60) {
			rule.next += rule.period;
			changed = true;
		}
		const auto till = now + Horizon(rule.period);
		if (rule.next > till) {
			continue;
		}
		const auto peer = session->data().peerLoaded(
			DeserializePeerId(rule.peer));
		if (!peer) {
			delay = kRetryEach;
			continue;
		}
		auto copies = 0;
		while (rule.next <= till && copies < kMaxCopiesAtOnce) {
			SendCopy(peer, rule, rule.next);
			rule.next += rule.period;
			++copies;
			changed = true;
		}
	}
	if (changed) {
		WriteRules(rules);
	}
	return delay;
}

void FillRules(
		not_null<Ui::GenericBox*> box,
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller) {
	while (list->count()) {
		delete list->widgetAt(0);
	}
	const auto session = &controller->session();
	const auto user = session->uniqueId();
	auto mine = std::vector<Rule>();
	for (const auto &rule : ReadRules()) {
		if (rule.user == user) {
			mine.push_back(rule);
		}
	}
	list->add(
		object_ptr<Ui::FlatLabel>(
			list,
			rpl::single(mine.empty()
				? Opal::Tr(u"No recurring messages yet. Schedule a message, pick "
					"Repeat in the schedule box, and Opal keeps it "
					"going."_q)
				: Opal::Tr(u"Opal keeps the next copies of these scheduled, so "
					"they are sent even while Opal is closed. Click one "
					"to stop it."_q)),
			st::boxDividerLabel),
		st::boxRowPadding + QMargins(0, 12, 0, 8));
	for (const auto &rule : mine) {
		const auto peer = session->data().peerLoaded(
			DeserializePeerId(rule.peer));
		auto preview = rule.text.simplified();
		if (preview.size() > 40) {
			preview = preview.mid(0, 40) + QChar(0x2026);
		}
		const auto title = (!peer
			? Opal::Tr(u"Chat"_q)
			: peer->isSelf()
			? Opal::Tr(u"Saved Messages"_q)
			: peer->name())
			+ u" \u00B7 "_q
			+ PeriodText(rule.period)
			+ u": "_q
			+ preview;
		const auto button = list->add(object_ptr<Ui::SettingsButton>(
			list,
			rpl::single(title),
			st::settingsButtonNoIcon));
		const auto id = rule.id;
		button->setClickedCallback([=] {
			controller->show(Ui::MakeConfirmBox({
				.text = Opal::Tr(u"Stop this recurring message? Copies that are "
					"already scheduled stay in the chat's scheduled "
					"messages, where you can delete them."_q),
				.confirmed = [=](Fn<void()> close) {
					auto rules = ReadRules();
					rules.erase(
						ranges::remove(rules, id, &Rule::id),
						end(rules));
					WriteRules(rules);
					close();
				},
				.confirmText = Opal::Tr(u"Stop"_q),
				.confirmStyle = &st::attentionBoxButton,
			}));
		});
	}
	list->resizeToWidth(st::boxWideWidth);
}

} // namespace

bool TakeRecurring(Api::MessageToSend &message) {
	auto &options = message.action.options;
	const auto history = message.action.history;
	const auto session = &history->session();
	if (!options.scheduled
		|| !options.scheduleRepeatPeriod
		|| options.shortcutId
		|| session->premium()
		|| !Enabled(Option::FreeRepeat)
		|| message.textWithTags.text.isEmpty()) {
		return false;
	}
	const auto period = base::take(options.scheduleRepeatPeriod);
	auto rules = ReadRules();
	rules.push_back(Rule{
		.id = QString::number(base::RandomValue<uint64>(), 16),
		.user = session->uniqueId(),
		.peer = SerializePeerId(history->peer->id),
		.topic = message.action.replyTo.topicRootId.bare,
		.text = message.textWithTags.text,
		.tags = TextUtilities::SerializeTags(message.textWithTags.tags),
		.period = period,
		.next = options.scheduled + period,
		.silent = options.silent.value_or(false),
	});
	WriteRules(rules);

	// The first copy goes out with this send; the rest after it.
	crl::on_main(session, [=] {
		TopUp(session);
	});
	return true;
}

void StartRecurring(not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	static auto started = base::flat_set<Main::Session*>();
	if (!started.emplace(session).second) {
		return;
	}
	session->lifetime().add([=] { started.remove(session); });
	const auto timer = session->lifetime().make_state<base::Timer>();
	timer->setCallback([=] {
		timer->callOnce(TopUp(session));
	});
	timer->callOnce(10 * crl::time(1000));
}

int RecurringCount(not_null<Window::SessionController*> controller) {
	const auto user = controller->session().uniqueId();
	return int(ranges::count(ReadRules(), user, &Rule::user));
}

void ShowRecurringBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Recurring messages"_q)));
		box->setWidth(st::boxWideWidth);
		box->setNoContentMargin(true);
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		FillRules(box, list, controller);
		StoredChanges(kKey) | rpl::on_next([=] {
			FillRules(box, list, controller);
		}, box->lifetime());
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
