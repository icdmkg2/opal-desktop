/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

struct AppIcon {
	QString id;
	QString title;
};

// Alternative app icons, drawn by branding/make_variants.py.
[[nodiscard]] const std::vector<AppIcon> &AppIcons();

// Changes whenever the chosen icon changes, so caches can refresh.
[[nodiscard]] int AppIconVersion();

// The chosen icon, 256x256. With margin it matches logo_256.png.
[[nodiscard]] QImage AppIconImage(bool withMargin);
[[nodiscard]] QImage AppIconImage(int index, bool withMargin);

} // namespace Opal
