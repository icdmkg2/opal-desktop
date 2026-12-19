/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_lang.h"

#include "lang/lang_instance.h"

namespace Opal {
namespace {

[[nodiscard]] bool IsRussian(const QString &id) {
	return id.startsWith(u"ru"_q, Qt::CaseInsensitive);
}

[[nodiscard]] const QHash<QString, QString> &Russian() {
	static const auto result = [] {
		auto map = QHash<QString, QString>();
		details::FillRussian(map);
		return map;
	}();
	return result;
}

} // namespace

QString Tr(const QString &english) {
	const auto &lang = Lang::GetInstance();
	if (!IsRussian(lang.id()) && !IsRussian(lang.baseId())) {
		return english;
	}
	const auto translated = RussianTranslation(english);
	return translated.isEmpty() ? english : translated;
}

QString RussianTranslation(const QString &english) {
	const auto &map = Russian();
	const auto i = map.constFind(english);
	return (i != map.cend()) ? i.value() : QString();
}

} // namespace Opal
