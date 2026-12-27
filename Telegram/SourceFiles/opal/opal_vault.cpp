/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_vault.h"
#include "opal/opal_lang.h"

#include "base/unixtime.h"
#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "data/data_session.h"
#include "history/history.h"
#include "history/history_item.h"
#include "lang/lang_keys.h"
#include "main/main_session.h"
#include "opal/opal_crypto.h"
#include "ui/layers/generic_box.h"
#include "ui/text/format_values.h"
#include "ui/text/text_utilities.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/painter.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#elif defined OPAL_LIBSECRET
#include <libsecret/secret.h>
#endif // Q_OS_WIN

namespace Opal {
namespace {

constexpr auto kExcerpt = 140;
constexpr auto kMaxEntries = 20000;

struct Entry {
	uint64 user = 0;
	uint64 peer = 0;
	int64 msg = 0;
	QString chat;
	QString from;
	TimeId date = 0;
	TimeId saved = 0;
	TextWithEntities text;
	QString media;
};

[[nodiscard]] QString VaultPath() {
	return cWorkingDir() + u"tdata/opal_vault.bin"_q;
}

[[nodiscard]] QString KeyPath() {
	return cWorkingDir() + u"tdata/opal_vault.key"_q;
}

#ifdef Q_OS_WIN
[[nodiscard]] QByteArray Protect(const QByteArray &data) {
	auto in = DATA_BLOB{
		DWORD(data.size()),
		reinterpret_cast<BYTE*>(const_cast<char*>(data.data())),
	};
	auto out = DATA_BLOB();
	if (!CryptProtectData(
			&in,
			L"Opal vault key",
			nullptr,
			nullptr,
			nullptr,
			CRYPTPROTECT_UI_FORBIDDEN,
			&out)) {
		return {};
	}
	auto result = QByteArray(
		reinterpret_cast<const char*>(out.pbData),
		int(out.cbData));
	LocalFree(out.pbData);
	return result;
}

[[nodiscard]] QByteArray Unprotect(const QByteArray &data) {
	auto in = DATA_BLOB{
		DWORD(data.size()),
		reinterpret_cast<BYTE*>(const_cast<char*>(data.data())),
	};
	auto out = DATA_BLOB();
	if (!CryptUnprotectData(
			&in,
			nullptr,
			nullptr,
			nullptr,
			nullptr,
			CRYPTPROTECT_UI_FORBIDDEN,
			&out)) {
		return {};
	}
	auto result = QByteArray(
		reinterpret_cast<const char*>(out.pbData),
		int(out.cbData));
	SecureZeroMemory(out.pbData, out.cbData);
	LocalFree(out.pbData);
	return result;
}
#elif defined Q_OS_MAC
[[nodiscard]] QByteArray Protect(const QByteArray &data) {
	return data;
}

[[nodiscard]] QByteArray Unprotect(const QByteArray &data) {
	return data;
}
#else
[[nodiscard]] QByteArray WrappingKey(bool create) {
#ifdef OPAL_LIBSECRET
	static const auto schema = SecretSchema{
		"me.orreinis.opal.Key",
		SECRET_SCHEMA_NONE,
		{ { "application", SECRET_SCHEMA_ATTRIBUTE_STRING } },
	};
	auto error = static_cast<GError*>(nullptr);
	const auto password = secret_password_lookup_sync(
		&schema, nullptr, &error, "application", "Opal", nullptr);
	if (error) {
		g_error_free(error);
		return {};
	} else if (password) {
		const auto key = QByteArray::fromBase64(password);
		secret_password_free(password);
		return (key.size() == Crypto::kKeySize) ? key : QByteArray();
	} else if (create) {
		const auto key = Crypto::RandomBytes(Crypto::kKeySize);
		if (secret_password_store_sync(
				&schema,
				SECRET_COLLECTION_DEFAULT,
				"Opal",
				key.toBase64().constData(),
				nullptr,
				nullptr,
				"application", "Opal", nullptr)) {
			return key;
		}
	}
#endif
	return {};
}

[[nodiscard]] QByteArray Protect(const QByteArray &data) {
	const auto key = WrappingKey(true);
	return key.isEmpty() ? QByteArray() : Crypto::SealWithKey(key, data);
}

[[nodiscard]] QByteArray Unprotect(const QByteArray &data) {
	const auto key = WrappingKey(false);
	return key.isEmpty()
		? QByteArray()
		: Crypto::OpenWithKey(key, data).value_or(QByteArray());
}
#endif // Q_OS_WIN

// Reads the vault key, creating it the first time.
[[nodiscard]] QByteArray VaultKey(bool create) {
	auto file = QFile(KeyPath());
	if (file.open(QIODevice::ReadOnly)) {
		const auto key = Unprotect(file.readAll());
		if (key.size() == Crypto::kKeySize) {
			return key;
		}
		LOG(("Opal Error: vault key could not be opened."));
		return {};
	} else if (!create || file.exists()) {
		return {};
	}
	const auto key = Crypto::RandomBytes(Crypto::kKeySize);
	const auto wrapped = Protect(key);
	auto out = QSaveFile(KeyPath());
	if (wrapped.isEmpty()
		|| !out.open(QIODevice::WriteOnly)
#if !defined Q_OS_WIN && !defined Q_OS_MAC
		|| !out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
#endif
		|| out.write(wrapped) != wrapped.size()
		|| !out.commit()) {
		LOG(("Opal Error: vault key could not be saved."));
		return {};
	}
	return key;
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

[[nodiscard]] QJsonObject Serialize(const Entry &entry) {
	auto result = QJsonObject();
	result.insert(u"u"_q, QString::number(entry.user));
	result.insert(u"p"_q, QString::number(entry.peer));
	result.insert(u"m"_q, QString::number(entry.msg));
	result.insert(u"chat"_q, entry.chat);
	result.insert(u"from"_q, entry.from);
	result.insert(u"date"_q, qint64(entry.date));
	result.insert(u"saved"_q, qint64(entry.saved));
	result.insert(u"text"_q, WriteText(entry.text));
	if (!entry.media.isEmpty()) {
		result.insert(u"media"_q, entry.media);
	}
	return result;
}

[[nodiscard]] std::optional<Entry> Deserialize(const QJsonObject &object) {
	auto result = Entry{
		.user = object.value(u"u"_q).toString().toULongLong(),
		.peer = object.value(u"p"_q).toString().toULongLong(),
		.msg = object.value(u"m"_q).toString().toLongLong(),
		.chat = object.value(u"chat"_q).toString(),
		.from = object.value(u"from"_q).toString(),
		.date = TimeId(object.value(u"date"_q).toInteger()),
		.saved = TimeId(object.value(u"saved"_q).toInteger()),
		.text = ReadText(object.value(u"text"_q).toObject()),
		.media = object.value(u"media"_q).toString(),
	};
	if (!result.user || !result.peer || !result.msg) {
		return std::nullopt;
	}
	return result;
}

class Store final {
public:
	[[nodiscard]] const std::vector<Entry> &entries() {
		load();
		return _entries;
	}
	[[nodiscard]] const Entry *find(uint64 user, uint64 peer, int64 msg) {
		load();
		const auto i = ranges::find_if(_entries, [&](const Entry &e) {
			return (e.user == user) && (e.peer == peer) && (e.msg == msg);
		});
		return (i != end(_entries)) ? &*i : nullptr;
	}
	void add(Entry entry) {
		load();
		if (_broken || find(entry.user, entry.peer, entry.msg)) {
			return;
		}
		_entries.push_back(std::move(entry));
		if (int(_entries.size()) > kMaxEntries) {
			_entries.erase(_entries.begin());
		}
		save();
	}
	void remove(uint64 user, uint64 peer, int64 msg) {
		load();
		const auto was = _entries.size();
		_entries.erase(ranges::remove_if(_entries, [&](const Entry &e) {
			return (e.user == user) && (e.peer == peer) && (e.msg == msg);
		}), end(_entries));
		if (_entries.size() != was) {
			save();
		}
	}
	[[nodiscard]] rpl::producer<> changes() const {
		return _changes.events();
	}

private:
	void load() {
		if (_loaded) {
			return;
		}
		_loaded = true;
		auto file = QFile(VaultPath());
		if (!file.open(QIODevice::ReadOnly)) {
			_broken = file.exists();
			return;
		}
		const auto key = VaultKey(false);
		const auto plain = key.isEmpty()
			? std::nullopt
			: Crypto::OpenWithKey(key, file.readAll());
		if (!plain) {
			// A locked keyring can make a valid vault temporarily unreadable.
			_broken = true;
			LOG(("Opal Error: vault could not be opened."));
			return;
		}
		const auto array = QJsonDocument::fromJson(*plain).array();
		for (const auto &value : array) {
			if (auto entry = Deserialize(value.toObject())) {
				_entries.push_back(std::move(*entry));
			}
		}
	}
	void save() {
		if (_broken) {
			return;
		}
		auto array = QJsonArray();
		for (const auto &entry : _entries) {
			array.push_back(Serialize(entry));
		}
		const auto key = VaultKey(true);
		const auto sealed = key.isEmpty()
			? QByteArray()
			: Crypto::SealWithKey(
				key,
				QJsonDocument(array).toJson(QJsonDocument::Compact));
		auto file = QSaveFile(VaultPath());
		if (sealed.isEmpty()
			|| !file.open(QIODevice::WriteOnly)
			|| file.write(sealed) != sealed.size()
			|| !file.commit()) {
			_entries.clear();
			_loaded = false;
			LOG(("Opal Error: vault could not be saved."));
		}
		_changes.fire({});
	}

	std::vector<Entry> _entries;
	rpl::event_stream<> _changes;
	bool _loaded = false;
	bool _broken = false;

};

[[nodiscard]] Store &Instance() {
	static auto result = Store();
	return result;
}

[[nodiscard]] Entry EntryFor(not_null<HistoryItem*> item) {
	const auto history = item->history();
	auto media = QString();
	if (const auto m = item->media()) {
		media = m->notificationText().text;
	}
	auto from = QString();
	if (const auto sender = item->from()) {
		from = sender->name();
	}
	return {
		.user = history->session().userId().bare,
		.peer = SerializePeerId(history->peer->id),
		.msg = item->id.bare,
		.chat = history->peer->name(),
		.from = from,
		.date = item->date(),
		.saved = base::unixtime::now(),
		.text = item->originalText(),
		.media = media,
	};
}

[[nodiscard]] QString Excerpt(const Entry &entry) {
	auto text = entry.text.text.simplified();
	if (!entry.media.isEmpty()) {
		text = text.isEmpty()
			? entry.media
			: (entry.media + u": "_q + text);
	}
	if (text.isEmpty()) {
		text = Opal::Tr(u"Message"_q);
	}
	return (text.size() > kExcerpt)
		? (text.left(kExcerpt - 1) + QChar(0x2026))
		: text;
}

class Row final : public Ui::RippleButton {
public:
	Row(QWidget *parent, const Entry &entry)
	: RippleButton(parent, st::defaultRippleAnimation)
	, _title(entry.from.isEmpty()
		? entry.chat
		: (entry.chat == entry.from)
		? entry.chat
		: (entry.chat + u" Â· "_q + entry.from))
	, _when(Ui::FormatDateTime(base::unixtime::parse(entry.date)))
	, _text(Excerpt(entry)) {
		resize(width(), st::defaultPeerListItem.height);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		const auto over = isOver() || isDown();
		p.fillRect(rect(), over ? st::windowBgOver : st::windowBg);
		paintRipple(p, 0, 0);
		const auto left = st::boxRowPadding.left();
		const auto available = width() - left - st::boxRowPadding.right();
		const auto line = st::normalFont->height;
		const auto top = (height() - 2 * line - 4) / 2;
		const auto whenWidth = st::normalFont->width(_when);
		p.setFont(st::semiboldFont);
		p.setPen(st::windowFg);
		p.drawText(
			left,
			top + st::semiboldFont->ascent,
			st::semiboldFont->elided(
				_title,
				std::max(available - whenWidth - 12, 0)));
		p.setFont(st::normalFont);
		p.setPen(st::windowSubTextFg);
		p.drawText(
			left + available - whenWidth,
			top + st::normalFont->ascent,
			_when);
		p.drawText(
			left,
			top + line + 4 + st::normalFont->ascent,
			st::normalFont->elided(_text, available));
	}

private:
	QString _title;
	QString _when;
	QString _text;

};

void ShowEntryBox(
		not_null<Window::SessionController*> controller,
		const Entry &entry) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(entry.chat));
		box->setWidth(st::boxWideWidth);
		const auto meta = (entry.from.isEmpty() ? QString() : entry.from
			+ u", "_q) + Ui::FormatDateTime(
				base::unixtime::parse(entry.date));
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			rpl::single(meta),
			st::boxDividerLabel));
		if (!entry.media.isEmpty()) {
			box->addRow(object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(u"Media: "_q + entry.media),
				st::boxDividerLabel));
		}
		if (!entry.text.text.isEmpty()) {
			const auto text = box->addRow(object_ptr<Ui::FlatLabel>(
				box,
				rpl::single(entry.text),
				st::boxLabel));
			text->setSelectable(true);
		}
		const auto user = entry.user;
		const auto peer = entry.peer;
		const auto msg = entry.msg;
		const auto plain = entry.text;
		box->addButton(rpl::single(Opal::Tr(u"Open in chat"_q)), [=] {
			box->closeBox();
			controller->showPeerHistory(
				DeserializePeerId(peer),
				Window::SectionShow::Way::Forward,
				MsgId(msg));
		});
		box->addLeftButton(rpl::single(Opal::Tr(u"Remove"_q)), [=] {
			Instance().remove(user, peer, msg);
			box->closeBox();
		});
		if (!plain.text.isEmpty()) {
			box->addButton(rpl::single(Opal::Tr(u"Copy"_q)), [=] {
				TextUtilities::SetClipboardText(
					TextForMimeData::Rich(TextWithEntities(plain)));
				controller->showToast(Opal::Tr(u"Copied."_q));
			});
		}
	}));
}

void FillVault(
		not_null<Ui::VerticalLayout*> list,
		not_null<Window::SessionController*> controller,
		const QString &query) {
	while (list->count()) {
		delete list->widgetAt(0);
	}
	const auto user = controller->session().userId().bare;
	auto mine = std::vector<Entry>();
	const auto words = query.simplified().toLower().split(
		' ',
		Qt::SkipEmptyParts);
	for (const auto &entry : Instance().entries()) {
		if (entry.user != user) {
			continue;
		}
		const auto haystack = (entry.chat
			+ ' '
			+ entry.from
			+ ' '
			+ entry.media
			+ ' '
			+ entry.text.text).toLower();
		if (ranges::all_of(words, [&](const QString &word) {
			return haystack.contains(word);
		})) {
			mine.push_back(entry);
		}
	}
	ranges::sort(mine, ranges::greater(), &Entry::saved);
	if (mine.empty()) {
		list->add(
			object_ptr<Ui::FlatLabel>(
				list,
				rpl::single(query.isEmpty()
					? Opal::Tr(u"The vault is empty. Right-click a message and "
						"choose Save to vault. A copy is kept here, "
						"encrypted, even if the message is deleted."_q)
					: Opal::Tr(u"Nothing in the vault matches."_q)),
				st::boxLabel),
			st::boxRowPadding + QMargins(0, 12, 0, 12));
	}
	for (const auto &entry : mine) {
		const auto row = list->add(object_ptr<Row>(list, entry));
		row->setClickedCallback([=] {
			ShowEntryBox(controller, entry);
		});
	}
	list->resizeToWidth(st::boxWideWidth);
}

} // namespace

QByteArray ProtectForThisPc(const QByteArray &data) {
	return Protect(data);
}

QByteArray UnprotectForThisPc(const QByteArray &data) {
	return Unprotect(data);
}

bool IsInVault(not_null<HistoryItem*> item) {
	const auto history = item->history();
	return Instance().find(
		history->session().userId().bare,
		SerializePeerId(history->peer->id),
		item->id.bare) != nullptr;
}

void ToggleVault(not_null<HistoryItem*> item) {
	const auto history = item->history();
	const auto user = history->session().userId().bare;
	const auto peer = SerializePeerId(history->peer->id);
	const auto msg = item->id.bare;
	if (Instance().find(user, peer, msg)) {
		Instance().remove(user, peer, msg);
	} else {
		Instance().add(EntryFor(item));
	}
}

int VaultCount() {
	return int(Instance().entries().size());
}

rpl::producer<> VaultChanges() {
	return Instance().changes();
}

void ShowVaultBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(Opal::Tr(u"Vault"_q)));
		box->setWidth(st::boxWideWidth);
		box->setMaxHeight(st::boxMaxListHeight);
		box->setNoContentMargin(true);
		const auto search = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				rpl::single(Opal::Tr(u"Search the vault"_q))),
			st::boxRowPadding + QMargins(0, 8, 0, 8));
		const auto list = box->addRow(
			object_ptr<Ui::VerticalLayout>(box),
			style::margins());
		const auto refill = [=] {
			FillVault(list, controller, search->getLastText());
		};
		refill();
		search->changes() | rpl::on_next(refill, search->lifetime());
		VaultChanges() | rpl::on_next(refill, box->lifetime());
		box->setFocusCallback([=] { search->setFocusFast(); });
		box->addButton(tr::lng_close(), [=] { box->closeBox(); });
	}));
}

QJsonArray VaultExport() {
	auto result = QJsonArray();
	for (const auto &entry : Instance().entries()) {
		result.push_back(Serialize(entry));
	}
	return result;
}

void VaultImport(const QJsonArray &records) {
	for (const auto &value : records) {
		if (auto entry = Deserialize(value.toObject())) {
			Instance().add(std::move(*entry));
		}
	}
}

} // namespace Opal
