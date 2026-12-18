/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_chat_tools.h"
#include "opal/opal_lang.h"

#include "apiwrap.h"
#include "opal/opal_deep_stats.h"
#include "data/data_chat_filters.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/vertical_list.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_settings.h"

namespace Opal {
namespace {

using Flag = Data::ChatFilter::Flag;

struct Preset {
	QString title;
	QString emoji;
	QString about;
	Data::ChatFilter::Flags flags;
};

[[nodiscard]] std::vector<Preset> Presets() {
	const auto everyone = Flag::Contacts
		| Flag::NonContacts
		| Flag::Groups
		| Flag::Channels
		| Flag::Bots;
	return {
		{
			Opal::Tr(u"Unread"_q),
			QString::fromUtf8("\xe2\x9c\x85"),
			Opal::Tr(u"Every chat with unread messages"_q),
			everyone | Flag::NoRead,
		},
		{
			Opal::Tr(u"Personal"_q),
			QString::fromUtf8("\xf0\x9f\x91\xa4"),
			Opal::Tr(u"One-on-one chats with people"_q),
			Flag::Contacts | Flag::NonContacts,
		},
		{
			Opal::Tr(u"Groups"_q),
			QString::fromUtf8("\xf0\x9f\x91\xa5"),
			Opal::Tr(u"All groups"_q),
			Flag::Groups,
		},
		{
			Opal::Tr(u"Channels"_q),
			QString::fromUtf8("\xf0\x9f\x93\xa2"),
			Opal::Tr(u"All channels"_q),
			Flag::Channels,
		},
		{
			Opal::Tr(u"Bots"_q),
			QString::fromUtf8("\xf0\x9f\xa4\x96"),
			Opal::Tr(u"Chats with bots"_q),
			Flag::Bots,
		},
		{
			Opal::Tr(u"Unmuted"_q),
			QString::fromUtf8("\xf0\x9f\x94\x94"),
			Opal::Tr(u"Chats you get notifications from"_q),
			everyone | Flag::NoMuted,
		},
	};
}

[[nodiscard]] bool HasFolder(
		not_null<Main::Session*> session,
		const QString &title) {
	for (const auto &filter : session->data().chatsFilters().list()) {
		if (filter.id() && filter.title().text.text == title) {
			return true;
		}
	}
	return false;
}

void AddPreset(
		not_null<Window::SessionController*> controller,
		const Preset &preset) {
	const auto session = &controller->session();
	auto id = FilterId(1);
	for (const auto &filter : session->data().chatsFilters().list()) {
		id = std::max(id, filter.id());
	}
	++id;
	const auto filter = Data::ChatFilter(
		id,
		Data::ChatFilterTitle{ .text = { preset.title } },
		preset.emoji,
		std::nullopt,
		preset.flags,
		{},
		{},
		{});
	const auto tl = filter.tl(id);
	const auto title = preset.title;
	const auto weak = base::make_weak(controller);
	session->api().request(MTPmessages_UpdateDialogFilter(
		MTP_flags(MTPmessages_UpdateDialogFilter::Flag::f_filter),
		MTP_int(id),
		tl
	)).done([=] {
		session->data().chatsFilters().apply(MTP_updateDialogFilter(
			MTP_flags(MTPDupdateDialogFilter::Flag::f_filter),
			MTP_int(id),
			tl));
		if (const auto strong = weak.get()) {
			strong->showToast(Opal::Tr(u"Folder \""_q) + title + Opal::Tr(u"\" added."_q));
		}
	}).fail([=](const MTP::Error &error) {
		if (const auto strong = weak.get()) {
			strong->showToast(error.type().startsWith(u"FILTERS_TOO_MUCH"_q)
				? Opal::Tr(u"You have reached the folder limit."_q)
				: (Opal::Tr(u"Couldn't add the folder: "_q) + error.type()));
		}
	}).send();
}

[[nodiscard]] int CountOf(const MTPmessages_Messages &result) {
	return result.match([](const MTPDmessages_messages &data) {
		return int(data.vmessages().v.size());
	}, [](const MTPDmessages_messagesSlice &data) {
		return data.vcount().v;
	}, [](const MTPDmessages_channelMessages &data) {
		return data.vcount().v;
	}, [](const MTPDmessages_messagesNotModified &data) {
		return data.vcount().v;
	});
}

struct StatRow {
	QString title;
	rpl::variable<QString> value = u"..."_q;
};

} // namespace

void ShowFolderPresetsBox(not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Folder presets"_q)));
		box->setWidth(st::boxWideWidth);
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(Opal::Tr(u"Each preset adds a folder that fills itself "
					"by Telegram's own rules, on every device."_q)),
				st::boxDividerLabel),
			st::boxRowPadding + QMargins(0, 0, 0, 8));
		for (const auto &preset : Presets()) {
			const auto title = preset.title;
			auto label = rpl::single(
				rpl::empty
			) | rpl::then(
				session->data().chatsFilters().changed()
			) | rpl::map([=] {
				return HasFolder(session, title) ? Opal::Tr(u"Added"_q) : Opal::Tr(u"Add"_q);
			});
			const auto button = box->addRow(
				object_ptr<Ui::SettingsButton>(
					box,
					rpl::single(preset.emoji + u"  "_q + preset.title),
					st::settingsButtonNoIcon),
				QMargins());
			const auto right = Ui::CreateChild<Ui::FlatLabel>(
				button,
				std::move(label),
				st::defaultFlatLabel);
			right->setAttribute(Qt::WA_TransparentForMouseEvents);
			rpl::combine(
				button->sizeValue(),
				right->sizeValue()
			) | rpl::on_next([=](QSize outer, QSize size) {
				right->moveToRight(
					st::settingsButtonNoIcon.padding.right(),
					(outer.height() - size.height()) / 2,
					outer.width());
			}, right->lifetime());
			button->setClickedCallback([=] {
				if (!HasFolder(session, preset.title)) {
					AddPreset(controller, preset);
				}
			});
		}
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

void ShowChatStatsBox(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Chat stats"_q)));
		box->setWidth(st::boxWideWidth);
		const auto rows = box->lifetime().make_state<std::vector<StatRow>>();
		const auto titles = std::vector<QString>{
			Opal::Tr(u"Messages"_q),
			Opal::Tr(u"Sent by you"_q),
			Opal::Tr(u"Photos"_q),
			Opal::Tr(u"Videos"_q),
			Opal::Tr(u"Files"_q),
			Opal::Tr(u"Music"_q),
			Opal::Tr(u"Voice messages"_q),
			Opal::Tr(u"Video messages"_q),
			u"GIFs"_q,
			Opal::Tr(u"Links"_q),
		};
		rows->reserve(titles.size());
		for (const auto &title : titles) {
			rows->push_back({ .title = title });
		}
		box->addRow(
			object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(peer->name()),
				st::boxTitle),
			st::boxRowPadding + QMargins(0, 0, 0, 6));
		for (auto &row : *rows) {
			const auto line = box->addRow(
				object_ptr<Ui::RpWidget>(box),
				st::boxRowPadding + QMargins(0, 4, 0, 4));
			const auto left = Ui::CreateChild<Ui::FlatLabel>(
				line,
				rpl::single(row.title),
				st::defaultFlatLabel);
			const auto right = Ui::CreateChild<Ui::FlatLabel>(
				line,
				row.value.value(),
				st::defaultFlatLabel);
			line->resize(line->width(), left->height());
			rpl::combine(
				line->widthValue(),
				right->widthValue()
			) | rpl::on_next([=](int width, int) {
				left->moveToLeft(0, 0, width);
				right->moveToRight(0, 0, width);
			}, line->lifetime());
		}
		box->addLeftButton(rpl::single(Opal::Tr(u"Deep stats"_q)), [=] {
			box->closeBox();
			ShowDeepStatsBox(controller, peer);
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });

		const auto session = &peer->session();
		const auto format = [](int count) {
			return Lang::FormatCountDecimal(count);
		};
		const auto setValue = [=](int index, QString value) {
			if (index < int(rows->size())) {
				(*rows)[index].value = std::move(value);
			}
		};
		const auto weak = base::make_weak(box);

		// Total: the history count from a one-message slice.
		session->api().request(MTPmessages_GetHistory(
			peer->input(),
			MTP_int(0),
			MTP_int(0),
			MTP_int(0),
			MTP_int(1),
			MTP_int(0),
			MTP_int(0),
			MTP_long(0)
		)).done(crl::guard(weak, [=](const MTPmessages_Messages &result) {
			setValue(0, format(CountOf(result)));
		})).send();

		// Yours: a search from yourself.
		using SearchFlag = MTPmessages_Search::Flag;
		session->api().request(MTPmessages_Search(
			MTP_flags(SearchFlag::f_from_id),
			peer->input(),
			MTP_string(),
			MTP_inputPeerSelf(),
			MTPInputPeer(),
			MTPVector<MTPReaction>(),
			MTP_int(0),
			MTP_inputMessagesFilterEmpty(),
			MTP_int(0),
			MTP_int(0),
			MTP_int(0),
			MTP_int(0),
			MTP_int(1),
			MTP_int(0),
			MTP_int(0),
			MTP_long(0)
		)).done(crl::guard(weak, [=](const MTPmessages_Messages &result) {
			setValue(1, format(CountOf(result)));
		})).send();

		// The kinds, all in one request.
		const auto filters = QVector<MTPMessagesFilter>{
			MTP_inputMessagesFilterPhotos(),
			MTP_inputMessagesFilterVideo(),
			MTP_inputMessagesFilterDocument(),
			MTP_inputMessagesFilterMusic(),
			MTP_inputMessagesFilterVoice(),
			MTP_inputMessagesFilterRoundVideo(),
			MTP_inputMessagesFilterGif(),
			MTP_inputMessagesFilterUrl(),
		};
		session->api().request(MTPmessages_GetSearchCounters(
			MTP_flags(0),
			peer->input(),
			MTPInputPeer(),
			MTP_int(0),
			MTP_vector<MTPMessagesFilter>(filters)
		)).done(crl::guard(weak, [=](
				const MTPVector<MTPmessages_SearchCounter> &result) {
			auto index = 2;
			for (const auto &counter : result.v) {
				setValue(index++, format(counter.data().vcount().v));
			}
		})).fail(crl::guard(weak, [=] {
			for (auto i = 2; i != int(rows->size()); ++i) {
				setValue(i, u"-"_q);
			}
		})).send();
	}));
}

} // namespace Opal
