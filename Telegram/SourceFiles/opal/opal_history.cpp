/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_history.h"
#include "base/timer.h"
#include "base/zlib_help.h"

#include <QtCore/QBuffer>
#include "main/session/session_show.h"
#include "apiwrap.h"
#include "core/file_utilities.h"
#include "data/data_document_media.h"
#include "lottie/lottie_animation.h"
#include "lottie/lottie_common.h"
#include "media/clip/media_clip_reader.h"
#include "ui/chat/attach/attach_prepare.h"
#include "ui/image/image_prepare.h"
#include "api/api_common.h"
#include "data/data_chat_participant_status.h"
#include "data/data_forum_topic.h"
#include "data/data_thread.h"

#include "base/unixtime.h"
#include "history/history.h"
#include "history/history_item.h"
#include "history/history_item_components.h"
#include "lang/lang_keys.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "data/data_photo.h"
#include "data/data_session.h"
#include "main/main_session.h"
#include "opal/opal_ids.h"
#include "opal/opal_settings.h"
#include "opal/opal_text.h"
#include "opal/opal_bookmarks.h"
#include "ui/text/format_values.h"
#include "ui/widgets/menu/menu_item_base.h"
#include "ui/layers/generic_box.h"
#include "ui/text/text_utilities.h"
#include "ui/vertical_list.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "mainwindow.h"
#include "window/window_session_controller.h"

#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

namespace Opal {
namespace {

struct Store {
	base::flat_set<not_null<const HistoryItem*>> deleted;
	base::flat_map<
		not_null<const HistoryItem*>,
		std::vector<EditEntry>> edits;
};

[[nodiscard]] Store &Instance() {
	static auto result = Store();
	return result;
}

[[nodiscard]] QString FormatDate(TimeId date) {
	return langDateTimeFull(base::unixtime::parse(date));
}

void ShowEditHistoryBox(
		not_null<Window::SessionController*> controller,
		std::vector<EditEntry> entries,
		TimeId currentDate,
		TextWithEntities current) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Edit history"_q));
		box->setWidth(st::boxWideWidth);
		const auto add = [&](const QString &title, TextWithEntities text) {
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					rpl::single(title),
					st::boxDividerLabel),
				style::margins(
					st::boxRowPadding.left(),
					st::boxLittleSkip,
					st::boxRowPadding.right(),
					0));
			const auto label = box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					rpl::single(text.empty()
						? TextWithEntities{ u"(no text)"_q }
						: std::move(text)),
					st::boxLabel));
			label->setSelectable(true);
		};
		auto index = 0;
		for (const auto &entry : entries) {
			add(
				(index++ ? u"Edit %1 · "_q.arg(index - 1) : u"Original · "_q)
					+ FormatDate(entry.date),
				entry.text);
		}
		add(u"Current · "_q + FormatDate(currentDate), current);
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

struct HideableItem {
	QString title;
	Fn<QStringList()> texts;
};

[[nodiscard]] const std::vector<HideableItem> &HideableItems() {
	static const auto result = std::vector<HideableItem>{
		{ u"Reply"_q, [] {
			return QStringList{ tr::lng_context_reply_msg(tr::now) };
		} },
		{ u"Copy text"_q, [] {
			return QStringList{ tr::lng_context_copy_text(tr::now) };
		} },
		{ u"Forward"_q, [] {
			return QStringList{ tr::lng_context_forward_msg(tr::now) };
		} },
		{ u"Pin and unpin"_q, [] {
			return QStringList{
				tr::lng_context_pin_msg(tr::now),
				tr::lng_context_unpin_msg(tr::now),
			};
		} },
		{ u"Select"_q, [] {
			return QStringList{ tr::lng_context_select_msg(tr::now) };
		} },
		{ u"Report"_q, [] {
			return QStringList{ tr::lng_context_report_msg(tr::now) };
		} },
		{ u"Translate"_q, [] {
			return QStringList{ tr::lng_context_translate(tr::now) };
		} },
		{ u"Copy link"_q, [] {
			return QStringList{
				tr::lng_context_copy_post_link(tr::now),
				tr::lng_context_copy_message_link(tr::now),
			};
		} },
		{ u"Delete"_q, [] {
			return QStringList{ tr::lng_context_delete_msg(tr::now) };
		} },
	};
	return result;
}

void ShowMessageDetailsBox(
		not_null<Window::SessionController*> controller,
		not_null<HistoryItem*> item) {
	auto rows = std::vector<std::pair<QString, QString>>();
	const auto peer = item->history()->peer;
	rows.push_back({ u"Message ID"_q, QString::number(item->id.bare) });
	rows.push_back({ u"Chat"_q, peer->name() });
	rows.push_back({ u"Chat ID"_q, PeerApiId(peer) });
	if (const auto from = item->from(); from != peer) {
		rows.push_back({ u"Sender"_q, from->name() });
		rows.push_back({ u"Sender ID"_q, PeerApiId(from) });
	}
	const auto sender = item->from();
	if (const auto dc = PeerDcId(sender)) {
		rows.push_back({ u"Sender DC"_q, QString::number(dc) });
	}
	rows.push_back({ u"Date"_q, FormatDate(item->date()) });
	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		if (edited->date) {
			rows.push_back({ u"Edited"_q, FormatDate(edited->date) });
		}
	}
	if (const auto forwarded = item->Get<HistoryMessageForwarded>()) {
		if (const auto original = forwarded->originalSender) {
			rows.push_back({ u"Forwarded from"_q, original->name() });
			rows.push_back({ u"Original sender ID"_q, PeerApiId(original) });
		}
		if (forwarded->originalDate) {
			rows.push_back({
				u"Original date"_q,
				FormatDate(forwarded->originalDate),
			});
		}
	}
	if (const auto views = item->viewsCount(); views > 0) {
		rows.push_back({ u"Views"_q, QLocale().toString(views) });
	}
	if (const auto group = item->groupId()) {
		rows.push_back({ u"Album ID"_q, QString::number(group.value) });
	}
	if (const auto media = item->media()) {
		if (const auto document = media->document()) {
			rows.push_back({ u"File ID"_q, QString::number(document->id) });
			if (!document->filename().isEmpty()) {
				rows.push_back({ u"File name"_q, document->filename() });
			}
			rows.push_back({ u"File type"_q, document->mimeString() });
			rows.push_back({
				u"File size"_q,
				Ui::FormatSizeText(document->size),
			});
		} else if (const auto photo = media->photo()) {
			rows.push_back({ u"Photo ID"_q, QString::number(photo->id) });
		}
	}
	if (IsDeleted(item)) {
		rows.push_back({ u"Status"_q, u"Deleted"_q });
	}

	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Message details"_q));
		box->setWidth(st::boxWideWidth);
		auto copy = QStringList();
		for (const auto &[title, value] : rows) {
			copy.push_back(title + u": "_q + value);
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					rpl::single(title),
					st::boxDividerLabel),
				style::margins(
					st::boxRowPadding.left(),
					st::boxLittleSkip,
					st::boxRowPadding.right(),
					0));
			box->addRow(
				object_ptr<Ui::FlatLabel>(
					box,
					rpl::single(value),
					st::boxLabel)
			)->setSelectable(true);
		}
		const auto all = copy.join(QChar('\n'));
		box->addButton(rpl::single(u"Copy"_q), [=] {
			TextUtilities::SetClipboardText({ all });
			controller->showToast(u"Details copied to clipboard."_q);
		});
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

} // namespace

std::vector<QString> HideableMenuItemTitles() {
	return ranges::views::all(
		HideableItems()
	) | ranges::views::transform(&HideableItem::title) | ranges::to_vector;
}

void FilterMessageMenu(not_null<Ui::PopupMenu*> menu) {
	const auto mask = Get(Number::HiddenMenuItems);
	if (!mask) {
		return;
	}
	auto hidden = QStringList();
	const auto &items = HideableItems();
	for (auto i = 0; i != int(items.size()); ++i) {
		if (mask & (1 << i)) {
			hidden += items[i].texts();
		}
	}
	for (auto i = int(menu->items().size()); i != 0;) {
		--i;
		const auto &action = menu->items()[i];
		if (!action->isSeparator() && hidden.contains(action->text())) {
			menu->removeAction(i);
		}
	}
	// Drop separators left at the edges or next to each other.
	auto previousSeparator = true;
	for (auto i = 0; i < int(menu->items().size());) {
		const auto separator = menu->items()[i]->isSeparator();
		const auto last = (i + 1 == int(menu->items().size()));
		if (separator && (previousSeparator || last)) {
			menu->removeAction(i);
			continue;
		}
		previousSeparator = separator;
		++i;
	}
}

void MarkDeleted(not_null<const HistoryItem*> item) {
	Instance().deleted.emplace(item);
}

bool IsDeleted(not_null<const HistoryItem*> item) {
	return Instance().deleted.contains(item);
}

void RecordEdit(
		not_null<const HistoryItem*> item,
		TimeId date,
		TextWithEntities text) {
	auto &list = Instance().edits[item];
	if (!list.empty() && list.back().text == text) {
		return;
	}
	list.push_back({ date, std::move(text) });
}

const std::vector<EditEntry> *EditHistory(
		not_null<const HistoryItem*> item) {
	const auto &edits = Instance().edits;
	const auto i = edits.find(item);
	return (i != end(edits) && !i->second.empty()) ? &i->second : nullptr;
}

void ForgetItem(not_null<const HistoryItem*> item) {
	auto &store = Instance();
	store.deleted.remove(item);
	store.edits.remove(item);
}

std::vector<not_null<const HistoryItem*>> KeptItems() {
	const auto &store = Instance();
	auto result = std::vector<not_null<const HistoryItem*>>();
	result.reserve(store.deleted.size() + store.edits.size());
	for (const auto &item : store.deleted) {
		result.push_back(item);
	}
	for (const auto &[item, list] : store.edits) {
		if (!list.empty() && !store.deleted.contains(item)) {
			result.push_back(item);
		}
	}
	return result;
}

namespace {

// The sticker as one still image: lottie and video stickers give their
// first frame. Null while it is still loading.
[[nodiscard]] QImage StickerImage(
		not_null<DocumentData*> document,
		const std::shared_ptr<Data::DocumentMedia> &view) {
	const auto sticker = document->sticker();
	if (!sticker) {
		return QImage();
	}
	const auto bytes = view->bytes();
	const auto path = document->filepath(true);
	if (bytes.isEmpty() && path.isEmpty()) {
		return QImage();
	}
	auto image = QImage();
	if (sticker->isLottie()) {
		image = Lottie::ReadThumbnail(Lottie::ReadContent(bytes, path));
	} else if (sticker->isWebm()) {
		auto info = ::Media::Clip::PrepareForSending(path, bytes);
		using Video = Ui::PreparedFileInformation::Video;
		if (const auto video = std::get_if<Video>(&info.media)) {
			image = std::move(video->thumbnail);
		}
	} else {
		image = Images::Read({ .path = path, .content = bytes }).image;
	}
	return image;
}

[[nodiscard]] bool StickerReady(
		not_null<DocumentData*> document,
		const std::shared_ptr<Data::DocumentMedia> &view) {
	return view->loaded() || !document->filepath(true).isEmpty();
}

[[nodiscard]] QString SafeFileName(QString name) {
	static const auto bad = QString(u"<>:\"/\\|?*"_q);
	for (auto &ch : name) {
		if (bad.contains(ch) || ch.unicode() < 32) {
			ch = '_';
		}
	}
	name = name.trimmed();
	return name.isEmpty() ? u"stickers"_q : name;
}

void WritePackZip(
		const QString &path,
		const std::vector<QImage> &images,
		Fn<void(bool)> done) {
	auto zip = zlib::FileToWrite();
	auto info = zip_fileinfo{ { 0, 0, 0, 0, 0, 0 }, 0, 0, 0 };
	auto index = 0;
	for (const auto &image : images) {
		auto bytes = QByteArray();
		auto buffer = QBuffer(&bytes);
		buffer.open(QIODevice::WriteOnly);
		image.save(&buffer, "PNG");
		const auto name = u"%1.png"_q.arg(++index, 3, 10, QChar('0'));
		zip.openNewFile(
			name.toUtf8().constData(),
			&info,
			nullptr,
			0,
			nullptr,
			0,
			nullptr,
			Z_DEFLATED,
			Z_DEFAULT_COMPRESSION);
		zip.writeInFile(bytes.constData(), bytes.size());
		zip.closeFile();
	}
	zip.close();
	auto file = QFile(path);
	const auto ok = (zip.error() == ZIP_OK)
		&& file.open(QIODevice::WriteOnly)
		&& (file.write(zip.result()) == zip.result().size());
	done(ok);
}

} // namespace

void SaveStickerAsPng(
		not_null<Window::SessionController*> controller,
		not_null<DocumentData*> document) {
	if (!document->sticker()) {
		return;
	}
	const auto view = document->createMediaView();
	if (!StickerReady(document, view)) {
		controller->showToast(u"The sticker is still loading."_q);
		return;
	}
	const auto image = StickerImage(document, view);
	if (image.isNull()) {
		controller->showToast(u"Could not read this sticker."_q);
		return;
	}
	const auto name = u"sticker_%1.png"_q.arg(document->id);
	FileDialog::GetWritePath(
		controller->widget().get(),
		u"Save sticker as PNG"_q,
		u"PNG image (*.png)"_q,
		name,
		[=](QString &&result) {
			if (image.save(result, "PNG")) {
				controller->showToast(u"Sticker saved."_q);
			} else {
				controller->showToast(u"Could not write the file."_q);
			}
		});
}

void SaveStickerPackAsZip(
		std::shared_ptr<Main::SessionShow> show,
		QString title,
		std::vector<not_null<DocumentData*>> documents) {
	if (documents.empty()) {
		return;
	}
	FileDialog::GetWritePath(
		nullptr,
		u"Save sticker pack"_q,
		u"Zip archive (*.zip)"_q,
		SafeFileName(title) + u".zip"_q,
		[=](QString &&path) {
			struct State {
				std::vector<std::shared_ptr<Data::DocumentMedia>> views;
				base::Timer timeout;
				rpl::lifetime lifetime;
				bool finished = false;
			};
			const auto state = std::make_shared<State>();
			for (const auto &document : documents) {
				auto view = document->createMediaView();
				if (!StickerReady(document, view)) {
					document->save(document->stickerSetOrigin(), QString());
				}
				state->views.push_back(std::move(view));
			}
			const auto weak = std::weak_ptr<State>(state);
			const auto finish = [=] {
				const auto state = weak.lock();
				if (!state || state->finished) {
					return;
				}
				state->finished = true;
				auto images = std::vector<QImage>();
				for (auto i = 0; i != int(documents.size()); ++i) {
					auto image = StickerImage(documents[i], state->views[i]);
					if (!image.isNull()) {
						images.push_back(std::move(image));
					}
				}
				const auto count = int(images.size());
				const auto total = int(documents.size());
				WritePackZip(path, images, [=](bool ok) {
					show->showToast(!ok
						? u"Could not write the archive."_q
						: (count < total)
						? u"Saved %1 of %2 stickers; the rest didn't load."_q
							.arg(count).arg(total)
						: u"Saved %1 stickers."_q.arg(count));
				});
				state->timeout.cancel();
				// Let go of the state once out of its own callbacks.
				crl::on_main([state] {
					state->lifetime.destroy();
				});
			};
			const auto check = [=] {
				const auto state = weak.lock();
				if (!state) {
					return;
				}
				for (auto i = 0; i != int(documents.size()); ++i) {
					if (!StickerReady(documents[i], state->views[i])) {
						return;
					}
				}
				finish();
			};
			show->showToast(
				u"Saving %1 stickers..."_q.arg(documents.size()));
			state->timeout.setCallback(finish);
			state->timeout.callOnce(90 * crl::time(1000));
			show->session().downloaderTaskFinished(
			) | rpl::on_next(check, state->lifetime);
			// Holds the state until the export is done.
			state->lifetime.add([state] {});
			check();
		});
}

void AddMessageMenuActions(
		not_null<Ui::PopupMenu*> menu,
		not_null<HistoryItem*> item,
		not_null<Window::SessionController*> controller) {
	if (const auto history = EditHistory(item)) {
		const auto entries = *history;
		const auto edited = item->Get<HistoryMessageEdited>();
		const auto currentDate = edited ? edited->date : item->date();
		const auto current = item->originalText();
		menu->addAction(u"Edit history"_q, [=] {
			ShowEditHistoryBox(controller, entries, currentDate, current);
		}, &st::menuIconInfo);
	}
	if (const auto text = item->originalText(); !text.text.isEmpty()) {
		const auto markdown = ToMarkdown(text);
		menu->addAction(u"Copy as Markdown"_q, [=] {
			TextUtilities::SetClipboardText({ markdown });
			controller->showToast(u"Copied as Markdown."_q);
		}, &st::menuIconCopy);
	}
	if (item->isRegular()) {
		const auto bookmarked = IsBookmarked(item);
		menu->addAction(
			bookmarked ? u"Remove bookmark"_q : u"Bookmark"_q,
			[=] {
				ToggleBookmark(item);
				controller->showToast(bookmarked
					? u"Bookmark removed."_q
					: u"Bookmarked. Find it in the main menu."_q);
			},
			bookmarked ? &st::menuIconUnfave : &st::menuIconFave);
		menu->addAction(u"Remind me"_q, [=] {
			ShowReminderBox(controller, item);
		}, &st::menuIconSchedule);
	}
	if (item->isRegular() && Enabled(Option::ShowIds)) {
		const auto session = &item->history()->session();
		const auto fullId = item->fullId();
		menu->addAction(u"Message details"_q, [=] {
			if (const auto strong = session->data().message(fullId)) {
				ShowMessageDetailsBox(controller, strong);
			}
		}, &st::menuIconInfo);
		const auto id = QString::number(item->id.bare);
		menu->addAction(u"Copy Message ID"_q, [=] {
			TextUtilities::SetClipboardText({ id });
			controller->showToast(u"Message ID copied to clipboard."_q);
		}, &st::menuIconCopy);
	}
	if (const auto media = item->media(); media && !item->forbidsSaving()) {
		const auto document = media->document();
		if (document && document->sticker()) {
			menu->addAction(u"Save sticker as PNG"_q, [=] {
				SaveStickerAsPng(controller, document);
			}, &st::menuIconDownload);
		}
	}
	if (!item->isRegular() || !item->allowsForward()) {
		return;
	}
	const auto session = &item->history()->session();
	const auto fullId = item->fullId();
	if (Enabled(Option::ShowSaveMessage) && !item->history()->peer->isSelf()) {
		menu->addAction(u"Save to Saved Messages"_q, [=] {
			const auto strong = session->data().message(fullId);
			if (!strong) {
				return;
			}
			const auto saved = session->data().history(session->user()->id);
			session->api().forwardMessages(
				{ .items = { strong } },
				Api::SendAction(saved));
			controller->showToast(u"Saved to Saved Messages."_q);
		}, &st::menuIconSavedMessages);
	}
	const auto thread = item->topic()
		? static_cast<Data::Thread*>(item->topic())
		: static_cast<Data::Thread*>(item->history().get());
	if (Enabled(Option::ShowRepeatMessage)
		&& Data::CanSendAnything(thread)) {
		menu->addAction(u"Repeat"_q, [=] {
			const auto strong = session->data().message(fullId);
			if (!strong) {
				return;
			}
			const auto target = strong->topic()
				? static_cast<Data::Thread*>(strong->topic())
				: static_cast<Data::Thread*>(strong->history().get());
			session->api().forwardMessages(
				{
					.items = { strong },
					.options = Data::ForwardOptions::NoSenderNames,
				},
				Api::SendAction(target));
		}, &st::menuIconRestore);
	}
}

} // namespace Opal
