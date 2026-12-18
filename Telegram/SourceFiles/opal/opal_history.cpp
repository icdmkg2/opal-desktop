/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_history.h"
#include "opal/opal_lang.h"
#include "base/timer.h"
#include "core/click_handler_types.h"
#include "base/zlib_help.h"

#include <QtCore/QBuffer>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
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
#include "opal/opal_vault.h"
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

constexpr auto kMaxKept = 5000;
constexpr auto kSaveDelay = crl::time(2000);

struct Key {
	uint64 session = 0;
	uint64 peer = 0;
	int64 msg = 0;

	friend inline auto operator<=>(const Key&, const Key&) = default;
	friend inline bool operator==(const Key&, const Key&) = default;
};

[[nodiscard]] Key KeyFor(not_null<const HistoryItem*> item) {
	const auto history = item->history();
	return {
		.session = history->session().userId().bare,
		.peer = history->peer->id.value,
		.msg = item->id.bare,
	};
}

[[nodiscard]] QString KeptFilePath() {
	return cWorkingDir() + u"tdata/opal_kept.json"_q;
}

[[nodiscard]] QJsonObject WriteText(const TextWithEntities &text) {
	auto entities = QJsonArray();
	for (const auto &entity : text.entities) {
		entities.push_back(QJsonArray{
			int(entity.type()),
			entity.offset(),
			entity.length(),
			entity.data(),
		});
	}
	auto result = QJsonObject();
	result.insert(u"t"_q, text.text);
	if (!entities.isEmpty()) {
		result.insert(u"e"_q, entities);
	}
	return result;
}

[[nodiscard]] TextWithEntities ReadText(const QJsonObject &object) {
	auto result = TextWithEntities{ object.value(u"t"_q).toString() };
	const auto size = int(result.text.size());
	for (const auto &value : object.value(u"e"_q).toArray()) {
		const auto entity = value.toArray();
		const auto offset = entity.at(1).toInt();
		const auto length = entity.at(2).toInt();
		if (offset < 0 || length <= 0 || offset + length > size) {
			continue;
		}
		result.entities.push_back(EntityInText(
			EntityType(entity.at(0).toInt()),
			offset,
			length,
			entity.at(3).toString()));
	}
	return result;
}

class Store final {
public:
	Store();

	[[nodiscard]] KeptRecord *find(const Key &key);
	[[nodiscard]] KeptRecord &touch(
		not_null<const HistoryItem*> item,
		const Key &key);
	[[nodiscard]] const base::flat_map<Key, KeptRecord> &records() const {
		return _records;
	}
	void clear();
	void changed();
	void setOnDisk(bool onDisk);

private:
	void load();
	void save();
	void trim();

	base::flat_map<Key, KeptRecord> _records;
	base::Timer _saveTimer;
	bool _onDisk = false;

};

Store::Store() : _saveTimer([=] { save(); }) {
}

KeptRecord *Store::find(const Key &key) {
	const auto i = _records.find(key);
	return (i != end(_records)) ? &i->second : nullptr;
}

KeptRecord &Store::touch(
		not_null<const HistoryItem*> item,
		const Key &key) {
	auto &record = _records[key];
	const auto peer = item->history()->peer;
	record.peer = key.peer;
	record.msg = key.msg;
	record.chat = peer->isSelf() ? Opal::Tr(u"Saved Messages"_q) : peer->name();
	record.sender = item->from()->name();
	record.date = item->date();
	if (const auto media = item->media()) {
		record.media = media->notificationText().text;
	}
	return record;
}

void Store::clear() {
	_records.clear();
	changed();
}

void Store::changed() {
	trim();
	if (_onDisk) {
		_saveTimer.callOnce(kSaveDelay);
	}
}

void Store::trim() {
	if (_records.size() <= kMaxKept) {
		return;
	}
	auto dates = std::vector<TimeId>();
	dates.reserve(_records.size());
	for (const auto &[key, record] : _records) {
		dates.push_back(std::max(record.deletedAt, record.date));
	}
	const auto cut = dates.begin() + (dates.size() - kMaxKept);
	std::nth_element(dates.begin(), cut, dates.end());
	const auto oldest = *cut;
	for (auto i = begin(_records); i != end(_records);) {
		const auto when = std::max(i->second.deletedAt, i->second.date);
		if (when < oldest && _records.size() > kMaxKept) {
			i = _records.erase(i);
		} else {
			++i;
		}
	}
}

void Store::setOnDisk(bool onDisk) {
	if (_onDisk == onDisk) {
		return;
	}
	_onDisk = onDisk;
	if (onDisk) {
		load();
		save();
	} else {
		_saveTimer.cancel();
		QFile::remove(KeptFilePath());
	}
}

void Store::load() {
	auto file = QFile(KeptFilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto list = QJsonDocument::fromJson(file.readAll()).array();
	for (const auto &value : list) {
		const auto object = value.toObject();
		const auto key = Key{
			.session = uint64(object.value(u"s"_q).toString().toULongLong()),
			.peer = uint64(object.value(u"p"_q).toString().toULongLong()),
			.msg = object.value(u"m"_q).toString().toLongLong(),
		};
		if (!key.session || !key.peer || _records.contains(key)) {
			continue;
		}
		auto record = KeptRecord{
			.peer = key.peer,
			.msg = key.msg,
			.chat = object.value(u"chat"_q).toString(),
			.sender = object.value(u"from"_q).toString(),
			.media = object.value(u"media"_q).toString(),
			.date = TimeId(object.value(u"date"_q).toInteger()),
			.deletedAt = TimeId(object.value(u"deleted"_q).toInteger()),
			.text = ReadText(object.value(u"text"_q).toObject()),
			.deleted = object.value(u"deleted"_q).toInteger() > 0,
		};
		for (const auto &edit : object.value(u"edits"_q).toArray()) {
			const auto entry = edit.toObject();
			record.edits.push_back({
				.date = TimeId(entry.value(u"date"_q).toInteger()),
				.text = ReadText(entry),
			});
		}
		_records.emplace(key, std::move(record));
	}
	trim();
}

void Store::save() {
	if (!_onDisk) {
		return;
	}
	auto list = QJsonArray();
	for (const auto &[key, record] : _records) {
		auto object = QJsonObject();
		object.insert(u"s"_q, QString::number(key.session));
		object.insert(u"p"_q, QString::number(key.peer));
		object.insert(u"m"_q, QString::number(key.msg));
		object.insert(u"chat"_q, record.chat);
		object.insert(u"from"_q, record.sender);
		if (!record.media.isEmpty()) {
			object.insert(u"media"_q, record.media);
		}
		object.insert(u"date"_q, qint64(record.date));
		if (record.deleted) {
			object.insert(u"deleted"_q, qint64(record.deletedAt));
			object.insert(u"text"_q, WriteText(record.text));
		}
		if (!record.edits.empty()) {
			auto edits = QJsonArray();
			for (const auto &entry : record.edits) {
				auto edit = WriteText(entry.text);
				edit.insert(u"date"_q, qint64(entry.date));
				edits.push_back(edit);
			}
			object.insert(u"edits"_q, edits);
		}
		list.push_back(object);
	}
	auto file = QSaveFile(KeptFilePath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
		file.commit();
	}
}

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
		box->setTitle(rpl::single(Opal::Tr(u"Edit history"_q)));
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
						? TextWithEntities{ Opal::Tr(u"(no text)"_q) }
						: std::move(text)),
					st::boxLabel));
			label->setSelectable(true);
		};
		auto index = 0;
		for (const auto &entry : entries) {
			add(
				(index++ ? Opal::Tr(u"Edit %1 · "_q).arg(index - 1) : u"Original · "_q)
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
		{ Opal::Tr(u"Reply"_q), [] {
			return QStringList{ tr::lng_context_reply_msg(tr::now) };
		} },
		{ Opal::Tr(u"Copy text"_q), [] {
			return QStringList{ tr::lng_context_copy_text(tr::now) };
		} },
		{ Opal::Tr(u"Forward"_q), [] {
			return QStringList{ tr::lng_context_forward_msg(tr::now) };
		} },
		{ Opal::Tr(u"Pin and unpin"_q), [] {
			return QStringList{
				tr::lng_context_pin_msg(tr::now),
				tr::lng_context_unpin_msg(tr::now),
			};
		} },
		{ Opal::Tr(u"Select"_q), [] {
			return QStringList{ tr::lng_context_select_msg(tr::now) };
		} },
		{ Opal::Tr(u"Report"_q), [] {
			return QStringList{ tr::lng_context_report_msg(tr::now) };
		} },
		{ Opal::Tr(u"Translate"_q), [] {
			return QStringList{ tr::lng_context_translate(tr::now) };
		} },
		{ Opal::Tr(u"Copy link"_q), [] {
			return QStringList{
				tr::lng_context_copy_post_link(tr::now),
				tr::lng_context_copy_message_link(tr::now),
			};
		} },
		{ Opal::Tr(u"Delete"_q), [] {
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
	rows.push_back({ Opal::Tr(u"Message ID"_q), QString::number(item->id.bare) });
	rows.push_back({ Opal::Tr(u"Chat"_q), peer->name() });
	rows.push_back({ Opal::Tr(u"Chat ID"_q), PeerApiId(peer) });
	if (const auto from = item->from(); from != peer) {
		rows.push_back({ Opal::Tr(u"Sender"_q), from->name() });
		rows.push_back({ Opal::Tr(u"Sender ID"_q), PeerApiId(from) });
	}
	const auto sender = item->from();
	if (const auto dc = PeerDcId(sender)) {
		rows.push_back({ Opal::Tr(u"Sender DC"_q), QString::number(dc) });
	}
	rows.push_back({ Opal::Tr(u"Date"_q), FormatDate(item->date()) });
	if (const auto edited = item->Get<HistoryMessageEdited>()) {
		if (edited->date) {
			rows.push_back({ Opal::Tr(u"Edited"_q), FormatDate(edited->date) });
		}
	}
	if (const auto forwarded = item->Get<HistoryMessageForwarded>()) {
		if (const auto original = forwarded->originalSender) {
			rows.push_back({ Opal::Tr(u"Forwarded from"_q), original->name() });
			rows.push_back({ Opal::Tr(u"Original sender ID"_q), PeerApiId(original) });
		}
		if (forwarded->originalDate) {
			rows.push_back({
				Opal::Tr(u"Original date"_q),
				FormatDate(forwarded->originalDate),
			});
		}
	}
	if (const auto views = item->viewsCount(); views > 0) {
		rows.push_back({ Opal::Tr(u"Views"_q), QLocale().toString(views) });
	}
	if (const auto group = item->groupId()) {
		rows.push_back({ Opal::Tr(u"Album ID"_q), QString::number(group.value) });
	}
	if (const auto media = item->media()) {
		if (const auto document = media->document()) {
			rows.push_back({ Opal::Tr(u"File ID"_q), QString::number(document->id) });
			if (!document->filename().isEmpty()) {
				rows.push_back({ Opal::Tr(u"File name"_q), document->filename() });
			}
			rows.push_back({ Opal::Tr(u"File type"_q), document->mimeString() });
			rows.push_back({
				Opal::Tr(u"File size"_q),
				Ui::FormatSizeText(document->size),
			});
		} else if (const auto photo = media->photo()) {
			rows.push_back({ Opal::Tr(u"Photo ID"_q), QString::number(photo->id) });
		}
	}
	if (IsDeleted(item)) {
		rows.push_back({ Opal::Tr(u"Status"_q), Opal::Tr(u"Deleted"_q) });
	}

	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Message details"_q)));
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
		box->addButton(rpl::single(Opal::Tr(u"Copy"_q)), [=] {
			TextUtilities::SetClipboardText({ all });
			controller->showToast(Opal::Tr(u"Details copied to clipboard."_q));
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
	auto &store = Instance();
	auto &record = store.touch(item, KeyFor(item));
	record.deleted = true;
	record.deletedAt = base::unixtime::now();
	record.text = item->originalText();
	store.changed();
}

bool IsDeleted(not_null<const HistoryItem*> item) {
	if (!item->isRegular()) {
		return false;
	}
	const auto record = Instance().find(KeyFor(item));
	return record && record->deleted;
}

void RecordEdit(
		not_null<const HistoryItem*> item,
		TimeId date,
		TextWithEntities text) {
	auto &store = Instance();
	auto &list = store.touch(item, KeyFor(item)).edits;
	if (!list.empty() && list.back().text == text) {
		return;
	}
	list.push_back({ date, std::move(text) });
	store.changed();
}

const std::vector<EditEntry> *EditHistory(
		not_null<const HistoryItem*> item) {
	if (!item->isRegular()) {
		return nullptr;
	}
	const auto record = Instance().find(KeyFor(item));
	return (record && !record->edits.empty()) ? &record->edits : nullptr;
}

ClickHandlerPtr EditHistoryLink(not_null<const HistoryItem*> item) {
	// The same handler for a message, so a press and its release match.
	static auto links = base::flat_map<FullMsgId, ClickHandlerPtr>();
	const auto id = item->fullId();
	if (const auto i = links.find(id); i != end(links)) {
		return i->second;
	}
	const auto session = &item->history()->session();
	auto result = std::make_shared<LambdaClickHandler>([=](
			ClickContext context) {
		const auto my = context.other.value<ClickHandlerContext>();
		const auto controller = my.sessionWindow.get();
		const auto item = session->data().message(id);
		if (!controller || !item) {
			return;
		}
		if (const auto history = EditHistory(item)) {
			const auto edited = item->Get<HistoryMessageEdited>();
			ShowEditHistoryBox(
				controller,
				*history,
				edited ? edited->date : item->date(),
				item->originalText());
		}
	});
	links.emplace(id, result);
	return result;
}

std::vector<KeptRecord> KeptRecords(not_null<Main::Session*> session) {
	const auto id = session->userId().bare;
	auto result = std::vector<KeptRecord>();
	for (const auto &[key, record] : Instance().records()) {
		if (key.session == id && (record.deleted || !record.edits.empty())) {
			result.push_back(record);
		}
	}
	return result;
}

int KeptCount() {
	return int(Instance().records().size());
}

void ClearKept() {
	Instance().clear();
}

void StartKept() {
	static auto lifetime = rpl::lifetime();
	lifetime.destroy();
	EnabledValue(Option::KeepOnDisk) | rpl::on_next([](bool onDisk) {
		Instance().setOnDisk(onDisk);
	}, lifetime);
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
		controller->showToast(Opal::Tr(u"The sticker is still loading."_q));
		return;
	}
	const auto image = StickerImage(document, view);
	if (image.isNull()) {
		controller->showToast(Opal::Tr(u"Could not read this sticker."_q));
		return;
	}
	const auto name = u"sticker_%1.png"_q.arg(document->id);
	FileDialog::GetWritePath(
		controller->widget().get(),
		Opal::Tr(u"Save sticker as PNG"_q),
		Opal::Tr(u"PNG image (*.png)"_q),
		name,
		[=](QString &&result) {
			if (image.save(result, "PNG")) {
				controller->showToast(Opal::Tr(u"Sticker saved."_q));
			} else {
				controller->showToast(Opal::Tr(u"Could not write the file."_q));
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
		Opal::Tr(u"Save sticker pack"_q),
		Opal::Tr(u"Zip archive (*.zip)"_q),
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
						? Opal::Tr(u"Could not write the archive."_q)
						: (count < total)
						? Opal::Tr(u"Saved %1 of %2 stickers; the rest didn't load."_q)
							.arg(count).arg(total)
						: Opal::Tr(u"Saved %1 stickers."_q).arg(count));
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
				Opal::Tr(u"Saving %1 stickers..."_q).arg(documents.size()));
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
		menu->addAction(Opal::Tr(u"Edit history"_q), [=] {
			ShowEditHistoryBox(controller, entries, currentDate, current);
		}, &st::menuIconInfo);
	}
	if (const auto text = item->originalText(); !text.text.isEmpty()) {
		const auto markdown = ToMarkdown(text);
		menu->addAction(Opal::Tr(u"Copy as Markdown"_q), [=] {
			TextUtilities::SetClipboardText({ markdown });
			controller->showToast(Opal::Tr(u"Copied as Markdown."_q));
		}, &st::menuIconCopy);
	}
	if (item->isRegular()) {
		const auto bookmarked = IsBookmarked(item);
		menu->addAction(
			bookmarked ? Opal::Tr(u"Remove bookmark"_q) : Opal::Tr(u"Bookmark"_q),
			[=] {
				ToggleBookmark(item);
				controller->showToast(bookmarked
					? Opal::Tr(u"Bookmark removed."_q)
					: Opal::Tr(u"Bookmarked. Find it in the main menu."_q));
			},
			bookmarked ? &st::menuIconUnfave : &st::menuIconFave);
		const auto vaulted = IsInVault(item);
		menu->addAction(
			vaulted ? Opal::Tr(u"Remove from vault"_q) : Opal::Tr(u"Save to vault"_q),
			[=] {
				ToggleVault(item);
				controller->showToast(vaulted
					? Opal::Tr(u"Removed from the vault."_q)
					: Opal::Tr(u"Saved to the vault. A copy stays there, encrypted, "
						"even if the message is deleted."_q));
			},
			&st::menuIconLock);
		menu->addAction(Opal::Tr(u"Remind me"_q), [=] {
			ShowReminderBox(controller, item);
		}, &st::menuIconSchedule);
	}
	if (item->isRegular() && Enabled(Option::ShowIds)) {
		const auto session = &item->history()->session();
		const auto fullId = item->fullId();
		menu->addAction(Opal::Tr(u"Message details"_q), [=] {
			if (const auto strong = session->data().message(fullId)) {
				ShowMessageDetailsBox(controller, strong);
			}
		}, &st::menuIconInfo);
		const auto id = QString::number(item->id.bare);
		menu->addAction(Opal::Tr(u"Copy Message ID"_q), [=] {
			TextUtilities::SetClipboardText({ id });
			controller->showToast(Opal::Tr(u"Message ID copied to clipboard."_q));
		}, &st::menuIconCopy);
	}
	if (const auto media = item->media(); media && !item->forbidsSaving()) {
		const auto document = media->document();
		if (document && document->sticker()) {
			menu->addAction(Opal::Tr(u"Save sticker as PNG"_q), [=] {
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
		menu->addAction(Opal::Tr(u"Save to Saved Messages"_q), [=] {
			const auto strong = session->data().message(fullId);
			if (!strong) {
				return;
			}
			const auto saved = session->data().history(session->user()->id);
			session->api().forwardMessages(
				{ .items = { strong } },
				Api::SendAction(saved));
			controller->showToast(Opal::Tr(u"Saved to Saved Messages."_q));
		}, &st::menuIconSavedMessages);
	}
	const auto thread = item->topic()
		? static_cast<Data::Thread*>(item->topic())
		: static_cast<Data::Thread*>(item->history().get());
	if (Enabled(Option::ShowRepeatMessage)
		&& Data::CanSendAnything(thread)) {
		menu->addAction(Opal::Tr(u"Repeat"_q), [=] {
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
