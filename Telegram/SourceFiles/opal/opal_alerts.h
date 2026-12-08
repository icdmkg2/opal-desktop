/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

class HistoryItem;

namespace Opal {

// Words that notify even from muted chats, while Option::KeywordAlerts
// is on. Kept as "alert_words" in opal_data.json.
[[nodiscard]] QStringList AlertWords();
[[nodiscard]] rpl::producer<QStringList> AlertWordsValue();
void SetAlertWords(QStringList words);

// Whole words, case-insensitive, in messages from others.
[[nodiscard]] bool MatchesAlertWords(not_null<const HistoryItem*> item);

} // namespace Opal
