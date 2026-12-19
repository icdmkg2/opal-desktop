/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

// Opal's own UI strings are written inline in English. Tr() returns the
// translation for the current interface language when Opal has one
// (Russian for now, see opal_lang_ru.cpp), otherwise the English text.
// Call it at use time, not in static initializers: the language pack is
// not loaded yet then.
[[nodiscard]] QString Tr(const QString &english);
[[nodiscard]] QString RussianTranslation(const QString &english);

namespace details {
void FillRussian(QHash<QString, QString> &map);
} // namespace details

} // namespace Opal
