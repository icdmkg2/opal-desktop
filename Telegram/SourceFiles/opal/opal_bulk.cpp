/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_bulk.h"
#include "opal/opal_lang.h"

#include "apiwrap.h"
#include "data/data_chat_filters.h"
#include "data/data_folder.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/notify/data_notify_settings.h"
#include "data/notify/data_peer_notify_settings.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "menu/menu_mark_as_read.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_peer_menu.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"

namespace Opal {
namespace {

constexpr auto kMaxRows = 400;

using Histories = std::vector<not_null<History*>>;

[[nodiscard]] Histories AllChats(not_null<Main::Session*> session) {
	auto result = Histories();
	const auto add = [&](not_null<Dialogs::MainList*> list) {
		for (const auto &row : list->indexed()->all()) {
			if (const auto history = row->key().history()) {
				if (int(result.size()) < kMaxRows) {
					result.push_back(history);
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

[[nodiscard]] QString Chats(int count) {
	return (count == 1) ? Opal::Tr(u"1 chat"_q) : Opal::Tr(u"%1 chats"_q).arg(count);
}

// All the chats go into the folder with one request, instead of one
// request (and one toast) per chat.
void AddToFolder(
		not_null<Window::SessionController*> controller,
		const Data::ChatFilter &was,
		const Histories &histories) {
	auto always = base::duplicate(was.always());
	auto never = base::duplicate(was.never());
	for (const auto &history : histories) {
		never.remove(history);
		if (!was.contains(history)) {
			always.insert(history);
		}
	}
	const auto filter = Data::ChatFilter(
		was.id(),
		was.title(),
		was.iconEmoji(),
		was.colorIndex(),
		was.flags(),
		std::move(always),
		was.pinned(),
		std::move(never));
	const auto session = &controller->session();
	const auto weak = base::make_weak(controller);
	const auto count = int(histories.size());
	const auto name = was.titleText().text;
	session->data().chatsFilters().set(filter);
	session->api().request(MTPmessages_UpdateDialogFilter(
		MTP_flags(MTPmessages_UpdateDialogFilter::Flag::f_filter),
		MTP_int(filter.id()),
		filter.tl()
	)).done([=] {
		if (const auto strong = weak.get()) {
			strong->showToast(Opal::Tr(u"Added %1 to %2."_q).arg(Chats(count), name));
		}
	}).fail([=](const MTP::Error &error) {
		session->data().chatsFilters().set(was);
		if (const auto strong = weak.get()) {
			strong->showToast(
				error.type().startsWith(u"CHATLIST"_q)
					|| error.type().contains(u"TOO_MUCH"_q)
				? Opal::Tr(u"The folder can't hold that many chats."_q)
				: Opal::Tr(u"Could not change the folder: "_q) + error.type());
		}
	}).send();
}

void ShowFolderChoice(
		not_null<Window::SessionController*> controller,
		Histories histories) {
	const auto &list = controller->session().data().chatsFilters().list();
	auto filters = std::vector<Data::ChatFilter>();
	for (const auto &filter : list) {
		if (filter.id() && !filter.chatlist()) {
			filters.push_back(filter);
		}
	}
	if (filters.empty()) {
		controller->showToast(Opal::Tr(u"Make a folder first in Settings, Folders "
			"(shared folders can't take chats from here)."_q));
		return;
	}
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Add to folder"_q)));
		for (const auto &filter : filters) {
			const auto button = box->addRow(
				object_ptr<Ui::RoundButton>(
					box,
					rpl::single(filter.titleText().text),
					st::defaultLightButton),
				st::boxRowPadding + QMargins(0, 4, 0, 4));
			button->setTextTransform(Ui::RoundButtonTextTransform::NoTransform);
			button->setFullWidth(st::boxWideWidth
				- st::boxRowPadding.left()
				- st::boxRowPadding.right());
			button->setClickedCallback([=] {
				box->closeBox();
				AddToFolder(controller, filter, histories);
			});
		}
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void ShowActions(
		not_null<Window::SessionController*> controller,
		Histories histories) {
	const auto weak = base::make_weak(controller);
	const auto count = int(histories.size());
	const auto done = [=](const QString &what) {
		if (const auto strong = weak.get()) {
			strong->showToast(what + u" "_q + Chats(count) + '.');
		}
	};
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"%1 selected"_q).arg(Chats(count))));
		box->setWidth(st::boxWideWidth);
		const auto action = [&](const QString &text, Fn<void()> callback) {
			const auto button = box->addRow(
				object_ptr<Ui::RoundButton>(
					box,
					rpl::single(text),
					st::defaultLightButton),
				st::boxRowPadding + QMargins(0, 4, 0, 4));
			button->setTextTransform(Ui::RoundButtonTextTransform::NoTransform);
			button->setFullWidth(st::boxWideWidth
				- st::boxRowPadding.left()
				- st::boxRowPadding.right());
			button->setClickedCallback([=] {
				box->closeBox();
				callback();
			});
		};
		action(Opal::Tr(u"Mute"_q), [=] {
			for (const auto &history : histories) {
				history->owner().notifySettings().update(
					history,
					Data::MuteValue{ .forever = true });
			}
			done(Opal::Tr(u"Muted"_q));
		});
		action(Opal::Tr(u"Unmute"_q), [=] {
			for (const auto &history : histories) {
				history->owner().notifySettings().update(
					history,
					Data::MuteValue{ .unmute = true });
			}
			done(Opal::Tr(u"Unmuted"_q));
		});
		action(Opal::Tr(u"Mark as read"_q), [=] {
			for (const auto &history : histories) {
				MarkAsReadMenu::MarkAsReadThread(history);
			}
			done(Opal::Tr(u"Marked as read:"_q));
		});
		action(Opal::Tr(u"Archive"_q), [=] {
			if (const auto strong = weak.get()) {
				for (const auto &history : histories) {
					if (!history->folder()) {
						Window::ToggleHistoryArchived(
							strong->uiShow(),
							history,
							true);
					}
				}
			}
		});
		action(Opal::Tr(u"Unarchive"_q), [=] {
			if (const auto strong = weak.get()) {
				for (const auto &history : histories) {
					if (history->folder()) {
						Window::ToggleHistoryArchived(
							strong->uiShow(),
							history,
							false);
					}
				}
			}
		});
		action(Opal::Tr(u"Add to folder..."_q), [=] {
			if (const auto strong = weak.get()) {
				ShowFolderChoice(strong, histories);
			}
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace

void ShowBulkChatsBox(not_null<Window::SessionController*> controller) {
	const auto all = AllChats(&controller->session());
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		struct State {
			base::flat_set<not_null<History*>> chosen;
			std::vector<std::pair<
				not_null<History*>,
				not_null<Ui::SlideWrap<Ui::Checkbox>*>>> rows;
			rpl::variable<int> count = 0;
		};
		const auto state = box->lifetime().make_state<State>();
		box->setTitle(rpl::single(Opal::Tr(u"Select chats"_q)));
		box->setWidth(st::boxWideWidth);
		box->setMaxHeight(st::boxMaxListHeight);
		const auto search = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				rpl::single(Opal::Tr(u"Search chats"_q))),
			st::boxRowPadding + QMargins(0, 4, 0, 8));
		for (const auto &history : all) {
			const auto row = box->addRow(
				object_ptr<Ui::SlideWrap<Ui::Checkbox>>(
					box,
					object_ptr<Ui::Checkbox>(
						box,
						history->peer->name(),
						false,
						st::defaultBoxCheckbox),
					QMargins(0, 4, 0, 4)),
				st::boxRowPadding);
			row->entity()->checkedChanges(
			) | rpl::on_next([=](bool checked) {
				if (checked) {
					state->chosen.emplace(history);
				} else {
					state->chosen.remove(history);
				}
				state->count = int(state->chosen.size());
			}, row->lifetime());
			state->rows.emplace_back(history, row);
		}
		search->changes() | rpl::on_next([=] {
			const auto words = search->getLastText().trimmed().split(
				' ',
				Qt::SkipEmptyParts);
			for (const auto &[history, row] : state->rows) {
				const auto name = history->peer->name()
					+ ' '
					+ history->peer->username();
				auto shown = true;
				for (const auto &word : words) {
					if (!name.contains(word, Qt::CaseInsensitive)) {
						shown = false;
						break;
					}
				}
				row->toggle(shown || row->entity()->checked(), anim::type::instant);
			}
		}, search->lifetime());
		box->setFocusCallback([=] { search->setFocusFast(); });
		box->addButton(
			state->count.value() | rpl::map([](int count) {
				return count ? Opal::Tr(u"Next (%1)"_q).arg(count) : Opal::Tr(u"Next"_q);
			}),
			[=] {
				if (state->chosen.empty()) {
					return;
				}
				const auto chosen = Histories(
					state->chosen.begin(),
					state->chosen.end());
				box->closeBox();
				ShowActions(controller, chosen);
			});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

} // namespace Opal
