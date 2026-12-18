/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_icons.h"
#include "opal/opal_lang.h"

#include "opal/opal_settings.h"

namespace Opal {

const std::vector<AppIcon> &AppIcons() {
	static const auto result = std::vector<AppIcon>{
		{ u"opal"_q, u"Opal"_q },
		{ u"aurora"_q, Opal::Tr(u"Aurora"_q) },
		{ u"sunset"_q, Opal::Tr(u"Sunset"_q) },
		{ u"ocean"_q, Opal::Tr(u"Ocean"_q) },
		{ u"mono"_q, Opal::Tr(u"Mono"_q) },
		{ u"light"_q, Opal::Tr(u"Light"_q) },
		{ u"violet"_q, Opal::Tr(u"Violet"_q) },
	};
	return result;
}

int AppIconVersion() {
	return Get(Number::AppIcon);
}

QImage AppIconImage(int index, bool withMargin) {
	const auto &list = AppIcons();
	if (index <= 0 || index >= int(list.size())) {
		return QImage(withMargin
			? u":/gui/art/logo_256.png"_q
			: u":/gui/art/logo_256_no_margin.png"_q);
	}
	return QImage(u":/gui/art/opal_icons/%1%2.png"_q
		.arg(list[index].id)
		.arg(withMargin ? u"_margin"_q : QString()));
}

QImage AppIconImage(bool withMargin) {
	return AppIconImage(Get(Number::AppIcon), withMargin);
}

} // namespace Opal
