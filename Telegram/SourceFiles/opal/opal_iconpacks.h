/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/style/style_core_icon.h"

namespace Opal {

struct IconPackInfo {
	QString title;
	QString author;
	QString url; // Empty when the author has no link.
	bool custom = false;
};

// Number::IconPack: 0 default, 1 Remix, 2 Solar, then custom packs in
// name order. The default pack is the fallback for icons a pack lacks.
[[nodiscard]] std::vector<IconPackInfo> IconPacks();
[[nodiscard]] int IconPacksCount();
[[nodiscard]] QString IconPackTitle(int index);
[[nodiscard]] int BaseIconPacksCount();

// The icon drawn as it looks in the given pack, whatever pack is active.
[[nodiscard]] QImage IconPackPreview(
	int index,
	const style::icon &icon,
	QColor color);

// Copies menu_*.svg files from a folder into tdata/opal_iconpacks/.
// Returns an error text, or an empty string when the pack was added.
[[nodiscard]] QString AddCustomIconPack(const QString &folder);
void RemoveCustomIconPack(int index);
[[nodiscard]] rpl::producer<> IconPacksChanged();

// Installs the icon override and follows Number::IconPack.
void StartIconPacks();

} // namespace Opal
