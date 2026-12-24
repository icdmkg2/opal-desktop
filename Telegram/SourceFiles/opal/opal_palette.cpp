/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_palette.h"
#include "opal/opal_lang.h"
#include "opal/opal_chat_tabs.h"
#include "opal/opal_reminders.h"

#include <QtGui/QShortcut>

#include "base/event_filter.h"
#include "boxes/contacts_box.h"
#include "boxes/peer_list_controllers.h"
#include "calls/calls_box_controller.h"
#include "core/application.h"
#include "data/data_folder.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "dialogs/dialogs_indexed_list.h"
#include "dialogs/dialogs_main_list.h"
#include "dialogs/dialogs_row.h"
#include "history/history.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "boxes/translate_box.h"
#include "core/ui_integration.h"
#include "export/export_manager.h"
#include "history/history_item.h"
#include "history/view/history_view_context_menu.h"
#include "history/view/history_view_element.h"
#include "mainwidget.h"
#include "opal/opal_bookmarks.h"
#include "opal/opal_bulk.h"
#include "opal/opal_cloud.h"
#include "opal/opal_deep_stats.h"
#include "opal/opal_text.h"
#include "opal/opal_vault.h"
#include "ui/text/text_utilities.h"
#include "window/window_peer_menu.h"
#include "opal/opal_chat_lock.h"
#include "opal/opal_chat_tools.h"
#include "opal/opal_history.h"
#include "opal/opal_privacy.h"
#include "opal/opal_recurring.h"
#include "opal/opal_settings.h"
#include "opal/opal_smart_folders.h"
#include "opal/opal_split.h"
#include "opal/opal_theme_store.h"
#include "opal/opal_updater.h"
#include "opal/opal_welcome.h"
#include "settings/sections/settings_opal.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/effects/animations.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QTextCursor>
#include <QtWidgets/QApplication>
#include <QtWidgets/QTextEdit>

namespace Opal {
namespace {

constexpr auto kMaxChats = 7;

enum class Kind {
	Message,
	Chat,
	Action,
	Toggle,
};

struct Item {
	QString title;
	QString subtitle;
	QString keywords;
	const style::icon *icon = nullptr;
	PeerData *peer = nullptr;
	Fn<void()> action;
	Kind kind = Kind::Action;
	bool on = false;
};

[[nodiscard]] bool Matches(const QString &text, const QStringList &words) {
	for (const auto &word : words) {
		if (!text.contains(word, Qt::CaseInsensitive)) {
			return false;
		}
	}
	return true;
}

[[nodiscard]] QString OnOff(Option option) {
	return Enabled(option) ? Opal::Tr(u"On"_q) : Opal::Tr(u"Off"_q);
}

[[nodiscard]] std::vector<Item> Actions(
		not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	auto result = std::vector<Item>();
	const auto toggle = [&](QString title, Option option, QString keys) {
		result.push_back({
			.title = title,
			.keywords = keys + Opal::Tr(u" toggle opal on off"_q),
			.icon = &st::menuIconSettings,
			.action = [=] {
				SetEnabled(option, !Enabled(option));
				controller->showToast(title + u": "_q + OnOff(option));
			},
			.kind = Kind::Toggle,
			.on = Enabled(option),
		});
	};
	result.push_back({
		.title = Opal::Tr(u"Saved Messages"_q),
		.keywords = Opal::Tr(u"saved favorites notes cloud"_q),
		.icon = &st::menuIconSavedMessages,
		.action = [=] { controller->showPeerHistory(session->user()); },
	});
	result.push_back({
		.title = Opal::Tr(u"Bookmarks"_q),
		.keywords = Opal::Tr(u"bookmark starred favorite"_q),
		.icon = &st::menuIconFave,
		.action = [=] { ShowBookmarksBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Reminders"_q),
		.keywords = Opal::Tr(u"remind reminder alarm later message"_q),
		.icon = &st::menuIconSchedule,
		.action = [=] { ShowRemindersBox(controller); },
	});
	if (HasClosedTabs(controller)) {
		result.push_back({
			.title = Opal::Tr(u"Reopen closed tab"_q),
			.keywords = Opal::Tr(u"tabs restore undo closed"_q),
			.icon = &st::menuIconRestore,
			.action = [=] { ReopenClosedTab(controller); },
		});
	}
	result.push_back({
		.title = Opal::Tr(u"Hidden chats"_q),
		.keywords = Opal::Tr(u"hidden locked private secret"_q),
		.icon = &st::menuIconLock,
		.action = [=] { ShowHiddenChatsBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Folder presets"_q),
		.keywords = Opal::Tr(u"folders filters unread bots groups channels"_q),
		.icon = &st::menuIconShowInFolder,
		.action = [=] { ShowFolderPresetsBox(controller); },
	});
	if (const auto key = controller->activeChatCurrent(); key.peer()) {
		const auto peer = key.peer();
		result.push_back({
			.title = Opal::Tr(u"Chat stats"_q),
			.subtitle = peer->name(),
			.keywords = Opal::Tr(u"statistics count messages"_q),
			.icon = &st::menuIconStats,
			.action = [=] { ShowChatStatsBox(controller, peer); },
		});
		result.push_back({
			.title = Opal::Tr(u"Deep stats"_q),
			.subtitle = peer->name(),
			.keywords = Opal::Tr(u"statistics heatmap words senders reply time "
				"analyze"_q),
			.icon = &st::menuIconStats,
			.action = [=] { ShowDeepStatsBox(controller, peer); },
		});
		if (peer->canExportChatHistory()) {
			result.push_back({
				.title = Opal::Tr(u"Export this chat"_q),
				.subtitle = peer->name() + Opal::Tr(u" · HTML or JSON"_q),
				.keywords = Opal::Tr(u"export save backup html json archive download"_q),
				.icon = &st::menuIconExport,
				.action = [=] { Core::App().exportManager().start(peer); },
			});
		}
	}
	result.push_back({
		.title = Opal::Tr(u"Select chats..."_q),
		.keywords = Opal::Tr(u"bulk many several multiple mute archive read folder "
			"select chats"_q),
		.icon = &st::menuIconSelect,
		.action = [=] { ShowBulkChatsBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Vault"_q),
		.keywords = Opal::Tr(u"vault saved encrypted kept messages"_q),
		.icon = &st::menuIconLock,
		.action = [=] { ShowVaultBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Archived chats"_q),
		.keywords = Opal::Tr(u"archive folder"_q),
		.icon = &st::menuIconArchive,
		.action = [=] {
			if (const auto folder = session->data().folderLoaded(
					Data::Folder::kId)) {
				controller->openFolder(folder);
			}
		},
	});
	result.push_back({
		.title = Opal::Tr(u"Contacts"_q),
		.keywords = Opal::Tr(u"people friends"_q),
		.icon = &st::menuIconUserShow,
		.action = [=] { controller->show(PrepareContactsBox(controller)); },
	});
	result.push_back({
		.title = Opal::Tr(u"Calls"_q),
		.keywords = Opal::Tr(u"phone recent"_q),
		.icon = &st::menuIconPhone,
		.action = [=] { ::Calls::ShowCallsBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Settings"_q),
		.keywords = Opal::Tr(u"preferences options"_q),
		.icon = &st::menuIconSettings,
		.action = [=] { controller->showSettings(); },
	});
	result.push_back({
		.title = Opal::Tr(u"Welcome tour"_q),
		.keywords = Opal::Tr(u"welcome tour intro features what's new help opal"_q),
		.icon = &st::menuIconFaq,
		.action = [=] { ShowWelcome(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Opal news"_q),
		.keywords = Opal::Tr(u"news announcements changelog posts updates opal"_q),
		.icon = &st::menuIconInfo,
		.action = [=] { ShowAnnouncements(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"What's new in Opal"_q),
		.keywords = Opal::Tr(u"what's new whats new changes release notes update "
			"changelog"_q),
		.icon = &st::menuIconInfo,
		.action = [=] { ShowWhatsNew(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Search kept messages"_q),
		.keywords = Opal::Tr(u"deleted edited history search find removed old"_q),
		.icon = &st::menuIconSearch,
		.action = [=] { ShowKeptSearchBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Privacy screen"_q),
		.keywords = Opal::Tr(u"hide blur streamer boss screen share cover"_q),
		.icon = &st::menuIconSpoiler,
		.action = [] { crl::on_main([] { ShowPrivacyScreen(); }); },
	});
	result.push_back({
		.title = Opal::Tr(u"Panic: hide and lock"_q),
		.keywords = Opal::Tr(u"panic boss hide lock tray passcode"_q),
		.icon = &st::menuIconLock,
		.action = [] { crl::on_main([] { PanicHide(); }); },
	});
	result.push_back({
		.title = Opal::Tr(u"Theme store"_q),
		.keywords = Opal::Tr(u"themes gallery colors look style opaltheme download"_q),
		.icon = &st::menuIconPalette,
		.action = [=] { ShowThemeStoreBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Split view"_q),
		.keywords = Opal::Tr(u"split side by side two chats window tile"_q),
		.icon = &st::menuIconNewWindow,
		.action = [=] { SplitActiveChat(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Smart folders"_q),
		.keywords = Opal::Tr(u"mentions unanswered reply bots unread filter folder"_q),
		.icon = &st::menuIconMarkUnread,
		.action = [=] { ShowSmartFoldersBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Recurring messages"_q),
		.keywords = Opal::Tr(u"repeat schedule scheduled every weekly daily"_q),
		.icon = &st::menuIconSchedule,
		.action = [=] { ShowRecurringBox(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Check for updates"_q),
		.keywords = Opal::Tr(u"update upgrade new version release download opal"_q),
		.icon = &st::menuIconRestore,
		.action = [=] { CheckForUpdates(controller); },
	});
	result.push_back({
		.title = Opal::Tr(u"Opal Preferences"_q),
		.keywords = Opal::Tr(u"opal settings ghost glass"_q),
		.icon = &st::menuIconSettings,
		.action = [=] { controller->showSettings(Settings::OpalId()); },
	});
	result.push_back({
		.title = Opal::Tr(u"Night mode"_q),
		.keywords = Opal::Tr(u"dark theme light toggle"_q),
		.icon = &st::menuIconNightMode,
		.action = [=] {
			Window::Theme::ToggleNightModeWithConfirmation(
				&controller->window(),
				[] {
					Window::Theme::ToggleNightMode();
					Window::Theme::KeepApplied();
				});
		},
		.kind = Kind::Toggle,
		.on = Window::Theme::IsNightMode(),
	});
	toggle(Opal::Tr(u"Ghost: hide read receipts"_q), Option::GhostReadReceipts,
		Opal::Tr(u"ghost read receipts privacy"_q));
	toggle(Opal::Tr(u"Ghost: hide typing"_q), Option::GhostTyping,
		Opal::Tr(u"ghost typing privacy"_q));
	toggle(Opal::Tr(u"Ghost: stay offline"_q), Option::GhostOnline,
		Opal::Tr(u"ghost online offline privacy"_q));
	toggle(Opal::Tr(u"Glass effects"_q), Option::GlassEnabled,
		Opal::Tr(u"glass blur frosted"_q));
	toggle(Opal::Tr(u"Pure black (AMOLED)"_q), Option::AmoledBlack,
		Opal::Tr(u"amoled black oled"_q));
	toggle(Opal::Tr(u"Snow effect"_q), Option::SnowEffect, Opal::Tr(u"snow winter"_q));
	toggle(Opal::Tr(u"Block Telegram ads"_q), Option::AdBlock,
		Opal::Tr(u"adblock ad blocker sponsored messages search feed video"_q));
	toggle(Opal::Tr(u"Strip tracking from links"_q), Option::StripTracking,
		Opal::Tr(u"links utm tracking privacy"_q));
	toggle(Opal::Tr(u"Link previews off"_q), Option::NoLinkPreviews,
		Opal::Tr(u"links preview web page"_q));
	toggle(Opal::Tr(u"Show quick chat tabs"_q), Option::ChatTabs,
		Opal::Tr(u"quick chats tabs navigation hide"_q));
	toggle(Opal::Tr(u"Hide stories above chats"_q), Option::HideStories,
		Opal::Tr(u"stories story chat list top"_q));
	toggle(Opal::Tr(u"Smooth scrolling"_q), Option::SmoothScrolling,
		Opal::Tr(u"smooth scroll wheel mouse animation"_q));
	toggle(Opal::Tr(u"Animated aurora"_q), Option::AnimatedAurora,
		Opal::Tr(u"aurora wallpaper background animation"_q));
	toggle(Opal::Tr(u"Text snippets"_q), Option::Snippets, Opal::Tr(u"snippets expand"_q));
	toggle(Opal::Tr(u"Blur when unfocused"_q), Option::PrivacyBlur,
		Opal::Tr(u"privacy streamer blur hide screen"_q));
	toggle(Opal::Tr(u"Keyword alerts"_q), Option::KeywordAlerts,
		Opal::Tr(u"keywords notify mentions muted alert"_q));
	return result;
}

// Actions on the messages selected in the open chat. Shown first, and only
// while something is selected.
[[nodiscard]] std::vector<Item> MessageActions(
		not_null<Window::SessionController*> controller,
		const MessageIdsList &ids) {
	auto result = std::vector<Item>();
	if (ids.empty()) {
		return result;
	}
	const auto owner = &controller->session().data();
	const auto items = [=] {
		auto list = std::vector<not_null<HistoryItem*>>();
		for (const auto &id : ids) {
			if (const auto item = owner->message(id)) {
				list.push_back(item);
			}
		}
		return list;
	};
	const auto count = int(ids.size());
	const auto selected = (count == 1)
		? Opal::Tr(u"1 selected message"_q)
		: Opal::Tr(u"%1 selected messages"_q).arg(count);
	const auto all = items();
	if (all.empty()) {
		return result;
	}
	const auto add = [&](
			QString title,
			QString keywords,
			const style::icon &icon,
			Fn<void()> action) {
		result.push_back({
			.title = std::move(title),
			.subtitle = selected,
			.keywords = keywords + Opal::Tr(u" message selected"_q),
			.icon = &icon,
			.action = std::move(action),
			.kind = Kind::Message,
		});
	};
	if (ranges::all_of(all, &HistoryItem::allowsForward)) {
		add(Opal::Tr(u"Forward to..."_q), Opal::Tr(u"forward send share"_q), st::menuIconForward,
			[=] {
				Window::ShowForwardMessagesBox(
					controller,
					MessageIdsList(ids));
			});
	}
	auto markdown = QStringList();
	for (const auto &item : all) {
		if (const auto text = item->originalText(); !text.text.isEmpty()) {
			markdown.push_back(ToMarkdown(text));
		}
	}
	if (!markdown.isEmpty()) {
		const auto joined = markdown.join(u"\n\n"_q);
		add(Opal::Tr(u"Copy as Markdown"_q), Opal::Tr(u"copy markdown text clipboard"_q),
			st::menuIconCopy,
			[=] {
				TextUtilities::SetClipboardText({ joined });
				controller->showToast(Opal::Tr(u"Copied as Markdown."_q));
			});
	}
	if (count == 1) {
		const auto item = all.front();
		const auto text = item->originalText();
		if (!text.text.isEmpty() && !Ui::SkipTranslate(text)) {
			const auto peer = item->history()->peer;
			const auto msgId = item->fullId().msg;
			const auto restricted = item->forbidsForward();
			add(Opal::Tr(u"Translate"_q), Opal::Tr(u"translate language"_q),
				st::menuIconTranslate,
				[=] {
					controller->show(Box(
						Ui::TranslateBox,
						peer,
						msgId,
						text,
						restricted));
				});
		}
		if (item->hasDirectLink()) {
			const auto id = item->fullId();
			add(Opal::Tr(u"Copy message link"_q), Opal::Tr(u"link url copy share"_q),
				st::menuIconLink,
				[=] {
					HistoryView::CopyPostLink(
						controller,
						id,
						HistoryView::Context::History);
				});
		}
	}
	const auto regular = ranges::all_of(all, &HistoryItem::isRegular);
	if (regular) {
		add(Opal::Tr(u"Bookmark"_q), Opal::Tr(u"bookmark star favorite"_q), st::menuIconFave,
			[=] {
				auto added = 0;
				for (const auto &item : items()) {
					if (!IsBookmarked(item)) {
						ToggleBookmark(item);
						++added;
					}
				}
				controller->showToast(added
					? Opal::Tr(u"Bookmarked %1."_q).arg(added)
					: Opal::Tr(u"Already bookmarked."_q));
			});
		add(Opal::Tr(u"Save to vault"_q), Opal::Tr(u"vault keep encrypted save"_q),
			st::menuIconLock,
			[=] {
				auto added = 0;
				for (const auto &item : items()) {
					if (!IsInVault(item)) {
						ToggleVault(item);
						++added;
					}
				}
				controller->showToast(added
					? Opal::Tr(u"Saved %1 to the vault."_q).arg(added)
					: Opal::Tr(u"Already in the vault."_q));
			});
	}
	return result;
}

[[nodiscard]] std::vector<Item> Chats(
		not_null<Window::SessionController*> controller,
		const QStringList &words) {
	auto result = std::vector<Item>();
	const auto add = [&](not_null<Dialogs::MainList*> list) {
		for (const auto &row : list->indexed()->all()) {
			const auto history = row->key().history();
			if (!history) {
				continue;
			}
			const auto peer = history->peer;
			const auto name = peer->name();
			const auto username = peer->username();
			if (!words.isEmpty()
				&& !Matches(name + ' ' + username, words)) {
				continue;
			}
			const auto kind = peer->isSelf()
				? Opal::Tr(u"Your cloud storage"_q)
				: peer->isBroadcast()
				? Opal::Tr(u"Channel"_q)
				: (peer->isChat() || peer->isMegagroup())
				? Opal::Tr(u"Group"_q)
				: (peer->isUser() && peer->asUser()->isBot())
				? Opal::Tr(u"Bot"_q)
				: Opal::Tr(u"Private chat"_q);
			result.push_back({
				.title = name,
				.subtitle = username.isEmpty()
					? kind
					: (kind + u" \u00B7 @"_q + username),
				.peer = peer,
				.action = [=] {
					controller->showPeerHistory(
						peer,
						Window::SectionShow::Way::ClearStack);
				},
				.kind = Kind::Chat,
			});
			if (int(result.size()) >= kMaxChats) {
				return;
			}
		}
	};
	auto &data = controller->session().data();
	add(data.chatsList());
	if (int(result.size()) < kMaxChats && !words.isEmpty()) {
		if (const auto archive = data.folderLoaded(Data::Folder::kId)) {
			add(archive->chatsList());
		}
	}
	return result;
}

[[nodiscard]] int S(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] style::font ScaledFont(int size, bool semibold) {
	const auto &base = semibold ? st::semiboldFont : st::normalFont;
	return style::font(S(size), base->flags(), base->family());
}

[[nodiscard]] QColor Mix(QColor a, QColor b, float64 ratio) {
	return anim::color(a, b, ratio);
}

[[nodiscard]] QString SectionTitle(Kind kind, bool query) {
	switch (kind) {
	case Kind::Message: return Opal::Tr(u"SELECTED MESSAGES"_q);
	case Kind::Chat: return query ? u"CHATS"_q : Opal::Tr(u"RECENT CHATS"_q);
	case Kind::Action: return u"ACTIONS"_q;
	case Kind::Toggle: return Opal::Tr(u"QUICK TOGGLES"_q);
	}
	return QString();
}

// A small rounded key, like on a keyboard.
int PaintKeycap(QPainter &p, int right, int centerY, const QString &text) {
	const auto font = ScaledFont(11, true);
	const auto height = S(20);
	const auto width = std::max(font->width(text) + S(12), height);
	const auto rect = QRect(right - width, centerY - height / 2, width, height);
	p.setPen(QPen(Mix(st::windowBgOver->c, st::windowSubTextFg->c, 0.35), 1.));
	p.setBrush(st::windowBgOver);
	p.drawRoundedRect(QRectF(rect).marginsRemoved({ .5, .5, .5, .5 }),
		S(6), S(6));
	p.setFont(font);
	p.setPen(st::windowSubTextFg);
	p.drawText(rect, text, style::al_center);
	return width;
}

void PaintHighlighted(
		QPainter &p,
		int x,
		int baseline,
		const QString &text,
		int available,
		const style::font &font,
		const QColor &fg,
		const QColor &highlight,
		const QStringList &words) {
	const auto elided = font->elided(text, std::max(available, 0));
	auto mask = std::vector<bool>(elided.size(), false);
	for (const auto &word : words) {
		auto from = 0;
		while (true) {
			const auto index = text.indexOf(word, from, Qt::CaseInsensitive);
			if (index < 0) {
				break;
			}
			for (auto i = index; i != index + word.size(); ++i) {
				if (i < int(mask.size())) {
					mask[i] = true;
				}
			}
			from = index + word.size();
		}
	}
	p.setFont(font);
	auto start = 0;
	while (start < int(elided.size())) {
		auto end = start + 1;
		while (end < int(elided.size()) && mask[end] == mask[start]) {
			++end;
		}
		const auto run = elided.mid(start, end - start);
		p.setPen(mask[start] ? highlight : fg);
		p.drawText(x, baseline, run);
		x += font->width(run);
		start = end;
	}
}

class List final : public Ui::RpWidget {
public:
	List(QWidget *parent, not_null<Main::Session*> session);

	void setItems(std::vector<Item> items, QStringList words);
	void moveSelection(int delta);
	[[nodiscard]] Fn<void()> chosenAction() const;
	[[nodiscard]] rpl::producer<> chosen() const;
	[[nodiscard]] rpl::producer<QRect> selectedRectRequests() const;

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Row {
		int top = 0;
		int height = 0;
		int item = -1; // -1 for a section title.
		QString title;
	};

	void relayout();
	void select(int index, bool animated, bool scroll);
	[[nodiscard]] QRect itemRect(int index) const;
	[[nodiscard]] int itemAt(QPoint point) const;
	void paintItem(QPainter &p, const Item &item, QRect rect, bool selected);
	void paintEmpty(QPainter &p);

	std::vector<Item> _items;
	std::vector<Row> _rows;
	QStringList _words;
	base::flat_map<not_null<PeerData*>, Ui::PeerUserpicView> _userpics;
	int _selected = 0;
	Ui::Animations::Simple _selectAnimation;
	int _selectFrom = 0;
	rpl::event_stream<> _chosen;
	rpl::event_stream<QRect> _selectedRectRequests;

};

List::List(QWidget *parent, not_null<Main::Session*> session)
: RpWidget(parent) {
	setMouseTracking(true);
	session->downloaderTaskFinished() | rpl::on_next([=] {
		update();
	}, lifetime());
	widthValue() | rpl::on_next([=] {
		relayout();
	}, lifetime());
}

void List::setItems(std::vector<Item> items, QStringList words) {
	_items = std::move(items);
	_words = std::move(words);
	_selectAnimation.stop();
	_selected = 0;
	relayout();
	_selectedRectRequests.fire(itemRect(0));
}

void List::relayout() {
	_rows.clear();
	auto top = S(4);
	auto kind = std::optional<Kind>();
	for (auto i = 0; i != int(_items.size()); ++i) {
		if (kind != _items[i].kind) {
			kind = _items[i].kind;
			const auto height = (i ? S(34) : S(28));
			_rows.push_back({
				.top = top,
				.height = height,
				.title = SectionTitle(*kind, !_words.isEmpty()),
			});
			top += height;
		}
		_rows.push_back({ .top = top, .height = S(50), .item = i });
		top += S(50);
	}
	const auto height = _items.empty() ? S(150) : (top + S(6));
	resize(width(), height);
	update();
}

QRect List::itemRect(int index) const {
	for (const auto &row : _rows) {
		if (row.item == index) {
			return QRect(0, row.top, width(), row.height);
		}
	}
	return QRect();
}

int List::itemAt(QPoint point) const {
	for (const auto &row : _rows) {
		if (row.item >= 0
			&& point.y() >= row.top
			&& point.y() < row.top + row.height) {
			return row.item;
		}
	}
	return -1;
}

void List::select(int index, bool animated, bool scroll) {
	if (index == _selected || index < 0 || index >= int(_items.size())) {
		return;
	}
	const auto from = itemRect(_selected).y();
	const auto now = _selectAnimation.animating()
		? int(base::SafeRound(_selectAnimation.value(from)))
		: from;
	_selected = index;
	const auto to = itemRect(_selected).y();
	if (animated) {
		_selectFrom = now;
		_selectAnimation.start(
			[=] { update(); },
			now,
			to,
			crl::time(140),
			anim::easeOutCubic);
	} else {
		_selectAnimation.stop();
	}
	if (scroll) {
		// Keep the section title in view above the first row.
		auto rect = itemRect(_selected);
		if (_selected == 0) {
			rect.setTop(0);
		}
		_selectedRectRequests.fire_copy(rect);
	}
	update();
}

void List::moveSelection(int delta) {
	if (_items.empty()) {
		return;
	}
	const auto count = int(_items.size());
	select((_selected + delta + count) % count, true, true);
}

Fn<void()> List::chosenAction() const {
	return (_selected >= 0 && _selected < int(_items.size()))
		? _items[_selected].action
		: nullptr;
}

rpl::producer<> List::chosen() const {
	return _chosen.events();
}

rpl::producer<QRect> List::selectedRectRequests() const {
	return _selectedRectRequests.events();
}

void List::paintEmpty(QPainter &p) {
	auto hq = PainterHighQualityEnabler(p);
	const auto tile = S(52);
	const auto tileRect = QRect((width() - tile) / 2, S(22), tile, tile);
	p.setPen(Qt::NoPen);
	p.setBrush(Mix(st::windowBgOver->c, st::windowActiveTextFg->c, 0.12));
	p.drawEllipse(tileRect);
	st::menuIconSearch.paintInCenter(p, tileRect);

	const auto title = ScaledFont(15, true);
	p.setFont(title);
	p.setPen(st::windowFg);
	const auto query = _words.join(' ');
	p.drawText(
		QRect(S(16), tileRect.bottom() + S(14), width() - S(32), title->height),
		title->elided(
			Opal::Tr(u"No results for \u201C"_q) + query + u"\u201D"_q,
			width() - S(32)),
		style::al_center);
	const auto sub = ScaledFont(13, false);
	p.setFont(sub);
	p.setPen(st::windowSubTextFg);
	p.drawText(
		QRect(
			S(16),
			tileRect.bottom() + S(18) + title->height,
			width() - S(32),
			sub->height),
		Opal::Tr(u"Try a chat name, @username or an action"_q),
		style::al_center);
}

void List::paintItem(
		QPainter &p,
		const Item &item,
		QRect rect,
		bool selected) {
	const auto accent = st::windowActiveTextFg->c;
	const auto tile = S(34);
	const auto tileLeft = S(20);
	const auto tileTop = rect.y() + (rect.height() - tile) / 2;
	if (item.peer) {
		item.peer->paintUserpic(
			p,
			_userpics[item.peer],
			tileLeft,
			tileTop,
			tile);
	} else {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(selected
			? Mix(st::windowBgOver->c, accent, 0.22)
			: st::windowBgOver->c);
		p.drawRoundedRect(QRect(tileLeft, tileTop, tile, tile), S(10), S(10));
		if (item.icon) {
			item.icon->paintInCenter(p, QRect(tileLeft, tileTop, tile, tile));
		}
	}

	// Right side: a switch for toggles, an Enter key on the selection.
	auto right = rect.right() - S(18);
	if (item.kind == Kind::Toggle) {
		auto hq = PainterHighQualityEnabler(p);
		const auto w = S(32);
		const auto h = S(18);
		const auto track = QRectF(
			right - w,
			rect.y() + (rect.height() - h) / 2.,
			w,
			h);
		p.setPen(Qt::NoPen);
		p.setBrush(item.on
			? accent
			: Mix(st::windowBgOver->c, st::windowSubTextFg->c, 0.45));
		p.drawRoundedRect(track, h / 2., h / 2.);
		const auto knob = h - S(4);
		const auto knobLeft = item.on
			? (track.right() - S(2) - knob)
			: (track.left() + S(2));
		p.setBrush(QColor(255, 255, 255));
		p.drawEllipse(QRectF(knobLeft, track.top() + S(2), knob, knob));
		right -= w + S(12);
	} else if (selected) {
		right -= PaintKeycap(
			p,
			right,
			rect.y() + rect.height() / 2,
			QString(QChar(0x21B5))) + S(12);
	}

	const auto textLeft = tileLeft + tile + S(14);
	const auto available = right - textLeft;
	const auto title = ScaledFont(14, true);
	const auto sub = ScaledFont(12, false);
	const auto hasSubtitle = !item.subtitle.isEmpty();
	const auto block = title->height + (hasSubtitle ? (S(2) + sub->height) : 0);
	const auto blockTop = rect.y() + (rect.height() - block) / 2;
	PaintHighlighted(
		p,
		textLeft,
		blockTop + title->ascent,
		item.title,
		available,
		title,
		st::windowFg->c,
		accent,
		_words);
	if (hasSubtitle) {
		PaintHighlighted(
			p,
			textLeft,
			blockTop + title->height + S(2) + sub->ascent,
			item.subtitle,
			available,
			sub,
			st::windowSubTextFg->c,
			accent,
			_words);
	}
}

void List::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (_items.empty()) {
		paintEmpty(p);
		return;
	}
	const auto accent = st::windowActiveTextFg->c;

	// The selection pill slides between rows.
	const auto selectedRect = itemRect(_selected);
	if (!selectedRect.isEmpty()) {
		const auto y = _selectAnimation.animating()
			? int(base::SafeRound(_selectAnimation.value(selectedRect.y())))
			: selectedRect.y();
		const auto pill = QRect(
			S(8),
			y + S(2),
			width() - S(16),
			selectedRect.height() - S(4));
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(QPen(Mix(st::windowBgOver->c, accent, 0.35), 1.));
		p.setBrush(Mix(st::windowBg->c, accent, 0.13));
		p.drawRoundedRect(
			QRectF(pill).marginsRemoved({ .5, .5, .5, .5 }),
			S(12),
			S(12));
		p.setPen(Qt::NoPen);
		p.setBrush(accent);
		p.drawRoundedRect(
			QRectF(S(8) + S(1), pill.y() + S(14), S(3), pill.height() - S(28)),
			S(3) / 2.,
			S(3) / 2.);
	}

	const auto header = ScaledFont(11, true);
	auto headerFont = header->f;
	headerFont.setLetterSpacing(QFont::AbsoluteSpacing, S(1) * 0.8);
	for (const auto &row : _rows) {
		const auto rect = QRect(0, row.top, width(), row.height);
		if (!rect.intersects(e->rect())) {
			continue;
		}
		if (row.item < 0) {
			p.setFont(headerFont);
			p.setPen(st::windowSubTextFg);
			p.drawText(
				QRect(S(22), row.top, width() - S(44), row.height - S(6)),
				row.title,
				style::al_bottomleft);
			continue;
		}
		paintItem(p, _items[row.item], rect, row.item == _selected);
	}
}

void List::mouseMoveEvent(QMouseEvent *e) {
	const auto index = itemAt(e->pos());
	if (index >= 0) {
		select(index, true, false);
	}
	setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
}

void List::leaveEventHook(QEvent *e) {
	setCursor(style::cur_default);
}

void List::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton && itemAt(e->pos()) >= 0) {
		_chosen.fire({});
	}
}

[[nodiscard]] const style::InputField &SearchFieldStyle() {
	static auto result = std::optional<style::InputField>();
	if (!result) {
		result.emplace(st::defaultInputField);
		const auto height = S(44);
		const auto font = ScaledFont(15, false);
		result->style.font = font;
		result->placeholderFont = font;
		result->textBg = st::transparent;
		result->textBgActive = st::transparent;
		result->textMargins = QMargins(
			0,
			(height - font->height) / 2,
			0,
			0);
		result->placeholderMargins = QMargins();
		result->placeholderScale = 0.;
		result->placeholderShift = 0;
		result->placeholderFgActive = st::windowSubTextFg;
		result->border = 0;
		result->borderActive = 0;
		result->borderFg = st::transparent;
		result->borderFgActive = st::transparent;
		result->heightMin = height;
		result->heightMax = height;
	}
	return *result;
}

// The rounded search bar above the results.
not_null<Ui::InputField*> AddSearchBar(not_null<Ui::GenericBox*> box) {
	const auto bar = box->setPinnedToTopContent(
		object_ptr<Ui::RpWidget>(box));
	const auto field = Ui::CreateChild<Ui::InputField>(
		bar,
		SearchFieldStyle(),
		rpl::single(Opal::Tr(u"Search chats and actions\u2026"_q)));
	const auto focused = bar->lifetime().make_state<bool>(true);
	field->focusedChanges() | rpl::on_next([=](bool value) {
		*focused = value;
		bar->update();
	}, bar->lifetime());

	const auto pillRect = [=] {
		return QRect(S(14), S(14), bar->width() - S(28), S(44));
	};
	bar->resize(box->width(), S(66));
	bar->widthValue() | rpl::on_next([=](int width) {
		const auto pill = pillRect();
		field->setGeometry(
			pill.x() + S(44),
			pill.y(),
			pill.width() - S(44) - S(56),
			pill.height());
	}, bar->lifetime());
	bar->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(bar);
		auto hq = PainterHighQualityEnabler(p);
		const auto accent = st::windowActiveTextFg->c;
		const auto pill = pillRect();
		if (*focused) {
			// A soft glow around the focused bar.
			auto glow = accent;
			glow.setAlphaF(0.12);
			p.setPen(Qt::NoPen);
			p.setBrush(glow);
			p.drawRoundedRect(
				QRectF(pill).marginsAdded({ 3., 3., 3., 3. }),
				S(15),
				S(15));
		}
		p.setPen(QPen(
			*focused
				? Mix(st::windowBgOver->c, accent, 0.7)
				: Mix(st::windowBgOver->c, st::windowSubTextFg->c, 0.3),
			1.));
		p.setBrush(st::windowBgOver);
		p.drawRoundedRect(
			QRectF(pill).marginsRemoved({ .5, .5, .5, .5 }),
			S(12),
			S(12));
		st::menuIconSearch.paintInCenter(
			p,
			QRect(pill.x() + S(8), pill.y(), S(32), pill.height()));
		PaintKeycap(
			p,
			pill.right() - S(10),
			pill.center().y(),
			u"esc"_q);
	}, bar->lifetime());
	return field;
}

// Keyboard hints along the bottom of the box.
void AddHintsBar(not_null<Ui::GenericBox*> box) {
	const auto bar = box->setPinnedToBottomContent(
		object_ptr<Ui::RpWidget>(box));
	bar->resize(box->width(), S(40));
	bar->paintRequest() | rpl::on_next([=] {
		auto p = QPainter(bar);
		p.fillRect(0, 0, bar->width(), st::lineWidth, st::shadowFg);
		auto hq = PainterHighQualityEnabler(p);
		const auto font = ScaledFont(12, false);
		const auto center = bar->height() / 2;
		auto x = S(18);
		const auto item = [&](const QString &key, const QString &label) {
			const auto keyFont = ScaledFont(11, true);
			const auto width = std::max(
				keyFont->width(key) + S(12),
				S(20));
			PaintKeycap(p, x + width, center, key);
			x += width + S(6);
			p.setFont(font);
			p.setPen(st::windowSubTextFg);
			p.drawText(x, center - font->height / 2 + font->ascent, label);
			x += font->width(label) + S(16);
		};
		item(QString(QChar(0x2191)) + QChar(0x2193), u"navigate"_q);
		item(QString(QChar(0x21B5)), u"open"_q);
		item(u"esc"_q, u"close"_q);

		const auto brand = ScaledFont(12, true);
		p.setFont(brand);
		p.setPen(st::windowActiveTextFg);
		const auto label = u"Opal"_q;
		p.drawText(
			bar->width() - S(18) - brand->width(label),
			center - brand->height / 2 + brand->ascent,
			label);
	}, bar->lifetime());
}

void PaletteBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		MessageIdsList selected) {
	static auto boxStyle = std::optional<style::Box>();
	if (!boxStyle) {
		// No button row: the hints bar is the bottom edge.
		boxStyle.emplace(st::defaultBox);
		boxStyle->buttonPadding = QMargins();
		boxStyle->buttonHeight = 0;
	}
	box->setStyle(*boxStyle);
	box->setWidth(S(440));
	box->setNoContentMargin(true);
	box->setMaxHeight(S(500));
	const auto field = AddSearchBar(box);
	AddHintsBar(box);
	const auto list = box->addRow(
		object_ptr<List>(box, &controller->session()),
		QMargins(0, 0, 0, 0));
	auto actions = MessageActions(controller, selected);
	for (auto &action : Actions(controller)) {
		actions.push_back(std::move(action));
	}

	list->selectedRectRequests() | rpl::on_next([=](QRect rect) {
		box->scrollToY(list->y() + rect.y(), list->y() + rect.bottom());
	}, list->lifetime());

	const auto refresh = [=] {
		const auto query = field->getLastText().trimmed();
		const auto words = query.split(' ', Qt::SkipEmptyParts);
		auto items = Chats(controller, words);
		auto fitting = std::vector<Item>();
		for (const auto &action : actions) {
			if (words.isEmpty()
				|| Matches(action.title + ' ' + action.keywords, words)) {
				fitting.push_back(action);
			}
		}
		// With no query show a few chats first and the actions after.
		if (words.isEmpty()) {
			items.resize(std::min(int(items.size()), 4));
		}
		for (auto &action : fitting) {
			items.push_back(std::move(action));
		}
		// Sections stay together: chats, actions, then toggles.
		ranges::stable_sort(items, ranges::less(), &Item::kind);
		list->setItems(std::move(items), words);
	};
	const auto activate = [=] {
		if (const auto action = list->chosenAction()) {
			box->closeBox();
			action();
		}
	};
	field->changes() | rpl::on_next(refresh, field->lifetime());
	field->submits() | rpl::on_next(activate, field->lifetime());
	list->chosen() | rpl::on_next(activate, list->lifetime());
	base::install_event_filter(field->rawTextEdit(), [=](not_null<QEvent*> e) {
		if (e->type() != QEvent::KeyPress) {
			return base::EventFilterResult::Continue;
		}
		const auto key = static_cast<QKeyEvent*>(e.get())->key();
		if (key == Qt::Key_Down || key == Qt::Key_Tab) {
			list->moveSelection(1);
			return base::EventFilterResult::Cancel;
		} else if (key == Qt::Key_Up || key == Qt::Key_Backtab) {
			list->moveSelection(-1);
			return base::EventFilterResult::Cancel;
		}
		return base::EventFilterResult::Continue;
	});
	box->setFocusCallback([=] { field->setFocusFast(); });
	refresh();
}

[[nodiscard]] bool LinkEditWanted() {
	const auto focused = QApplication::focusWidget();
	const auto edit = focused
		? qobject_cast<QTextEdit*>(focused)
		: nullptr;
	return edit && edit->textCursor().hasSelection();
}

[[nodiscard]] bool IsPaletteKey(QEvent *e) {
	const auto key = static_cast<QKeyEvent*>(e);
	const auto modifiers = key->modifiers()
		& (Qt::ControlModifier
			| Qt::ShiftModifier
			| Qt::AltModifier
			| Qt::MetaModifier);
	return (key->key() == Qt::Key_K)
		&& (modifiers == Qt::ControlModifier)
		&& !key->isAutoRepeat();
}

// True when the event was Ctrl+K and the palette took it.
bool HandleKey(QObject *object, QEvent *e) {
		const auto type = e->type();
		if ((type != QEvent::ShortcutOverride && type != QEvent::KeyPress)
			|| !IsPaletteKey(e)
			|| LinkEditWanted()) {
			return false;
		}
		const auto widget = qobject_cast<QWidget*>(object);
		const auto window = widget
			? Core::App().findWindow(widget)
			: nullptr;
		const auto controller = window ? window->sessionController() : nullptr;
		if (!controller || !widget->window()->isActiveWindow()) {
			return false;
		}
		if (type == QEvent::ShortcutOverride) {
			// Keeps the field's own Ctrl+K action from firing.
			e->accept();
			return true;
		}
		ShowCommandPalette(controller);
		return true;
}

class Filter final : public QObject {
public:
	using QObject::QObject;

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		return HandleKey(object, e);
	}

};

} // namespace

void ShowCommandPalette(not_null<Window::SessionController*> controller) {
	// The selection is read now: showing the box can clear it.
	controller->show(Box(
		PaletteBox,
		controller,
		controller->content()->opalSelectedItems()));
}

void InstallCommandPaletteKey(not_null<QWidget*> widget) {
	// The field's own Ctrl+K QShortcut would take the key before any
	// event filter. Without it the field still edits links on Ctrl+K
	// from its key handler, which HandleKey lets through on a selection.
	const auto sequence = QKeySequence(u"ctrl+k"_q);
	for (const auto shortcut : widget->findChildren<QShortcut*>(
			Qt::FindDirectChildrenOnly)) {
		if (shortcut->key() == sequence) {
			shortcut->setEnabled(false);
		}
	}
	base::install_event_filter(widget, [=](not_null<QEvent*> e) {
		return HandleKey(widget.get(), e.get())
			? base::EventFilterResult::Cancel
			: base::EventFilterResult::Continue;
	});
}

void StartCommandPalette() {
	static auto filter = (Filter*)nullptr;
	if (!filter) {
		filter = new Filter(qApp);
		qApp->installEventFilter(filter);
	}
}

} // namespace Opal
