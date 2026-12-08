/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_alerts.h"

#include "data/data_media_types.h"
#include "data/data_peer.h"
#include "history/history.h"
#include "history/history_item.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"

#include <QtCore/QJsonArray>
#include <QtCore/QRegularExpression>

namespace Opal {
namespace {

const auto kWordsKey = u"alert_words"_q;

struct Matcher {
	QStringList words;
	QRegularExpression regex;
	QJsonArray source;
	bool loaded = false;
};

[[nodiscard]] Matcher &Cache() {
	static auto result = Matcher();
	return result;
}

[[nodiscard]] QStringList Clean(const QStringList &list) {
	auto result = QStringList();
	for (const auto &word : list) {
		const auto trimmed = word.trimmed();
		if (!trimmed.isEmpty()
			&& !result.contains(trimmed, Qt::CaseInsensitive)) {
			result.push_back(trimmed);
		}
	}
	return result;
}

void Rebuild(QStringList words) {
	auto &cache = Cache();
	cache.loaded = true;
	cache.words = std::move(words);
	if (cache.words.isEmpty()) {
		cache.regex = QRegularExpression();
		return;
	}
	auto parts = QStringList();
	for (const auto &word : cache.words) {
		parts.push_back(QRegularExpression::escape(word));
	}
	// Letters or digits must not touch the word on either side.
	cache.regex = QRegularExpression(
		u"(?<![\\p{L}\\p{N}_])(?:"_q
			+ parts.join('|')
			+ u")(?![\\p{L}\\p{N}_])"_q,
		QRegularExpression::CaseInsensitiveOption
			| QRegularExpression::UseUnicodePropertiesOption);
}

[[nodiscard]] const Matcher &Loaded() {
	auto &cache = Cache();
	const auto source = StoredValue(kWordsKey).toArray();
	if (!cache.loaded || cache.source != source) {
		auto words = QStringList();
		for (const auto &word : source) {
			words.push_back(word.toString());
		}
		Rebuild(Clean(words));
		cache.source = source;
	}
	return cache;
}

} // namespace

QStringList AlertWords() {
	return Loaded().words;
}

rpl::producer<QStringList> AlertWordsValue() {
	return rpl::single(
		rpl::empty
	) | rpl::then(
		StoredChanges(kWordsKey)
	) | rpl::map([] {
		return AlertWords();
	});
}

void SetAlertWords(QStringList words) {
	words = Clean(words);
	auto array = QJsonArray();
	for (const auto &word : words) {
		array.push_back(word);
	}
	SetStoredValue(kWordsKey, array);
}

bool MatchesAlertWords(not_null<const HistoryItem*> item) {
	if (!Enabled(Option::KeywordAlerts)
		|| item->out()
		|| item->history()->peer->isSelf()) {
		return false;
	}
	const auto &matcher = Loaded();
	if (matcher.words.isEmpty()) {
		return false;
	}
	const auto &text = item->originalText().text;
	if (!text.isEmpty() && matcher.regex.match(text).hasMatch()) {
		return true;
	}
	if (const auto media = item->media()) {
		const auto caption = media->notificationText().text;
		return !caption.isEmpty() && matcher.regex.match(caption).hasMatch();
	}
	return false;
}

} // namespace Opal
