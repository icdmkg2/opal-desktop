/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_iconpacks.h"
#include "opal/opal_lang.h"

#include "opal/opal_settings.h"
#include "ui/style/style_icon_override.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMutex>
#include <QtWidgets/QApplication>

#include <atomic>

namespace Opal {
namespace {

// Pack artwork and the hash map come from branding/make_iconpacks.py.
struct BasePack {
	QString folder;
	IconPackInfo info;
};

const auto kBasePacks = std::array<BasePack, 3>{ {
	{ QString(), { u"Default"_q, u"Telegram"_q, QString() } },
	{
		u"remix"_q,
		{
			u"Remix Icon"_q,
			u"Remix Design"_q,
			u"https://remixicon.com"_q,
		},
	},
	{
		u"solar"_q,
		{
			u"Solar Icon Set"_q,
			u"480 Design"_q,
			u"https://icon-sets.iconify.design/solar/"_q,
		},
	},
} };

std::atomic<int> CurrentPack = 0;
thread_local int PreviewPack = -1;
base::flat_map<uint64, QString> IconNames; // Read-only after start.

QMutex CustomMutex;
std::vector<QString> CustomFolders; // Guarded by CustomMutex.

rpl::event_stream<> PacksChanges;

[[nodiscard]] QString CustomRoot() {
	return cWorkingDir() + u"tdata/opal_iconpacks/"_q;
}

[[nodiscard]] uint64 Fnv1a64(const uchar *data, int size) {
	auto result = uint64(0xcbf29ce484222325ULL);
	for (auto i = 0; i != size; ++i) {
		result ^= data[i];
		result *= uint64(0x100000001b3ULL);
	}
	return result;
}

// Folder prefix for a pack: a resource path for built-in packs, a disk
// path for custom ones. Empty for the default pack.
[[nodiscard]] QString PackPrefix(int pack) {
	if (pack <= 0) {
		return QString();
	} else if (pack < int(kBasePacks.size())) {
		return u":/gui/art/opal_iconpacks/"_q + kBasePacks[pack].folder + '/';
	}
	QMutexLocker lock(&CustomMutex);
	const auto index = pack - int(kBasePacks.size());
	return (index < int(CustomFolders.size()))
		? (CustomRoot() + CustomFolders[index] + '/')
		: QString();
}

QByteArray Override(const uchar *data, int size) {
	const auto pack = (PreviewPack >= 0) ? PreviewPack : CurrentPack.load();
	if (pack <= 0) {
		return QByteArray();
	}
	const auto i = IconNames.find(Fnv1a64(data, size));
	if (i == end(IconNames)) {
		return QByteArray();
	}
	const auto prefix = PackPrefix(pack);
	if (prefix.isEmpty()) {
		return QByteArray();
	}
	auto file = QFile(prefix + i->second + u".svg"_q);
	return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void LoadNames() {
	auto file = QFile(u":/gui/art/opal_iconpacks/map.json"_q);
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto object = QJsonDocument::fromJson(file.readAll()).object();
	for (auto i = object.begin(); i != object.end(); ++i) {
		auto ok = false;
		const auto hash = i.key().toULongLong(&ok, 16);
		if (ok) {
			IconNames.emplace(hash, i.value().toString());
		}
	}
}

void LoadCustom() {
	auto folders = QDir(CustomRoot()).entryList(
		QDir::Dirs | QDir::NoDotAndDotDot,
		QDir::Name | QDir::IgnoreCase);
	QMutexLocker lock(&CustomMutex);
	CustomFolders = std::vector<QString>(folders.begin(), folders.end());
}

void Apply(int pack) {
	CurrentPack = pack;
	style::RefreshIconMasks();
	style::NotifyPaletteChanged();
	for (const auto widget : QApplication::topLevelWidgets()) {
		widget->update();
	}
}

} // namespace

std::vector<IconPackInfo> IconPacks() {
	auto result = std::vector<IconPackInfo>();
	for (const auto &pack : kBasePacks) {
		result.push_back(pack.info);
	}
	QMutexLocker lock(&CustomMutex);
	for (const auto &folder : CustomFolders) {
		result.push_back({
			.title = folder,
			.author = Opal::Tr(u"Custom pack"_q),
			.custom = true,
		});
	}
	return result;
}

int IconPacksCount() {
	QMutexLocker lock(&CustomMutex);
	return int(kBasePacks.size() + CustomFolders.size());
}

int BaseIconPacksCount() {
	return int(kBasePacks.size());
}

QString IconPackTitle(int index) {
	const auto packs = IconPacks();
	return (index >= 0 && index < int(packs.size()))
		? packs[index].title
		: packs[0].title;
}

QImage IconPackPreview(int index, const style::icon &icon, QColor color) {
	const auto was = PreviewPack;
	PreviewPack = std::max(index, 0);
	auto result = icon.instance(color, style::Scale());
	PreviewPack = was;
	return result;
}

QString AddCustomIconPack(const QString &folder) {
	const auto source = QDir(folder);
	const auto files = source.entryList(
		{ u"menu_*.svg"_q },
		QDir::Files);
	if (files.isEmpty()) {
		return Opal::Tr(u"No icons found. A pack is a folder of SVG files named "
			"like the desktop icons, for example menu_copy.svg."_q);
	}
	auto name = source.dirName();
	if (name.isEmpty()) {
		name = u"Custom"_q;
	}
	auto target = CustomRoot() + name;
	for (auto i = 2; QDir(target).exists(); ++i) {
		target = CustomRoot() + name + u" %1"_q.arg(i);
	}
	if (!QDir().mkpath(target)) {
		return Opal::Tr(u"Could not create the pack folder."_q);
	}
	auto copied = 0;
	for (const auto &file : files) {
		if (QFile::copy(source.filePath(file), target + '/' + file)) {
			++copied;
		}
	}
	if (!copied) {
		QDir(target).removeRecursively();
		return Opal::Tr(u"Could not copy the icons."_q);
	}
	LoadCustom();
	PacksChanges.fire({});
	return QString();
}

void RemoveCustomIconPack(int index) {
	const auto custom = index - int(kBasePacks.size());
	auto folder = QString();
	{
		QMutexLocker lock(&CustomMutex);
		if (custom < 0 || custom >= int(CustomFolders.size())) {
			return;
		}
		folder = CustomFolders[custom];
	}
	const auto current = Get(Number::IconPack);
	if (current == index) {
		Set(Number::IconPack, 0);
	} else if (current > index) {
		Set(Number::IconPack, current - 1);
	}
	QDir(CustomRoot() + folder).removeRecursively();
	LoadCustom();
	Apply(Get(Number::IconPack));
	PacksChanges.fire({});
}

rpl::producer<> IconPacksChanged() {
	return PacksChanges.events();
}

void StartIconPacks() {
	static auto started = false;
	if (started) {
		return;
	}
	started = true;
	LoadNames();
	LoadCustom();
	style::SetIconMaskOverride(Override);
	static auto lifetime = rpl::lifetime();
	GetValue(Number::IconPack) | rpl::on_next([](int pack) {
		if (pack >= IconPacksCount()) {
			Set(Number::IconPack, 0);
		} else if (pack != CurrentPack.load()) {
			Apply(pack);
		}
	}, lifetime);
}

} // namespace Opal
