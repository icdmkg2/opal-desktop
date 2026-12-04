/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_text.h"

#include <QtCore/QRegularExpression>

namespace Opal {
namespace {

constexpr auto kKeepMarks = 2;

[[nodiscard]] bool IsCombining(char16_t ch) {
	return (ch >= 0x0300 && ch <= 0x036F)
		|| (ch >= 0x0483 && ch <= 0x0489)
		|| (ch >= 0x1AB0 && ch <= 0x1AFF)
		|| (ch >= 0x1DC0 && ch <= 0x1DFF)
		|| (ch >= 0x20D0 && ch <= 0x20FF)
		|| (ch >= 0xFE20 && ch <= 0xFE2F);
}

} // namespace

TextWithEntities FilterZalgo(TextWithEntities text) {
	const auto &source = text.text;
	const auto size = int(source.size());
	auto marks = 0;
	auto removed = false;
	for (auto i = 0; i != size; ++i) {
		if (IsCombining(source[i].unicode())) {
			if (++marks > kKeepMarks) {
				removed = true;
				break;
			}
		} else {
			marks = 0;
		}
	}
	if (!removed) {
		return text;
	}
	// newIndex[i] = position of source[i] in the result.
	auto newIndex = std::vector<int>(size + 1);
	auto result = QString();
	result.reserve(size);
	marks = 0;
	for (auto i = 0; i != size; ++i) {
		newIndex[i] = int(result.size());
		const auto ch = source[i];
		if (IsCombining(ch.unicode())) {
			if (++marks > kKeepMarks) {
				continue;
			}
		} else {
			marks = 0;
		}
		result.append(ch);
	}
	newIndex[size] = int(result.size());
	auto entities = EntitiesInText();
	entities.reserve(text.entities.size());
	for (const auto &entity : text.entities) {
		const auto from = std::clamp(entity.offset(), 0, size);
		const auto till = std::clamp(
			entity.offset() + entity.length(),
			from,
			size);
		const auto newFrom = newIndex[from];
		const auto newTill = newIndex[till];
		if (newTill > newFrom || entity.length() == 0) {
			entities.push_back(EntityInText(
				entity.type(),
				newFrom,
				newTill - newFrom,
				entity.data()));
		}
	}
	return { std::move(result), std::move(entities) };
}

namespace {

struct Insert {
	int position = 0;
	int order = 0; // Closings first, inner closings before outer ones.
	QString text;
};

[[nodiscard]] std::pair<QString, QString> Markers(const EntityInText &e) {
	switch (e.type()) {
	case EntityType::Bold:
	case EntityType::Semibold: return { u"**"_q, u"**"_q };
	case EntityType::Italic: return { u"_"_q, u"_"_q };
	case EntityType::Underline: return { u"__"_q, u"__"_q };
	case EntityType::StrikeOut: return { u"~~"_q, u"~~"_q };
	case EntityType::Spoiler: return { u"||"_q, u"||"_q };
	case EntityType::Code: return { u"`"_q, u"`"_q };
	case EntityType::Pre: return {
		u"```"_q + e.data() + '\n',
		u"\n```"_q,
	};
	case EntityType::CustomUrl: return {
		u"["_q,
		u"]("_q + e.data() + ')',
	};
	case EntityType::MentionName: return {};
	default: return {};
	}
}

const auto kTrackingKeys = std::array<QStringView, 18>{ {
	u"fbclid", u"gclid", u"dclid", u"gbraid", u"wbraid", u"msclkid",
	u"yclid", u"mc_eid", u"mc_cid", u"igshid", u"igsh", u"_hsenc",
	u"_hsmi", u"mkt_tok", u"ref_src", u"ref_url", u"twclid", u"ttclid",
} };

[[nodiscard]] bool IsTrackingKey(QStringView key, QStringView host) {
	if (key.startsWith(u"utm_", Qt::CaseInsensitive)) {
		return true;
	}
	for (const auto &tracking : kTrackingKeys) {
		if (key.compare(tracking, Qt::CaseInsensitive) == 0) {
			return true;
		}
	}
	// Share ids that only say who shared the link.
	const auto shareHost = host.endsWith(u"youtube.com")
		|| host.endsWith(u"youtu.be")
		|| host.endsWith(u"spotify.com")
		|| host.endsWith(u"instagram.com");
	return shareHost && (key == u"si");
}

} // namespace

QString ToMarkdown(const TextWithEntities &text) {
	auto inserts = std::vector<Insert>();
	auto quotes = std::vector<std::pair<int, int>>();
	auto index = 0;
	for (const auto &entity : text.entities) {
		++index;
		if (entity.type() == EntityType::Blockquote) {
			quotes.emplace_back(entity.offset(), entity.length());
			continue;
		}
		const auto [open, close] = Markers(entity);
		if (open.isEmpty() && close.isEmpty()) {
			continue;
		}
		inserts.push_back({ entity.offset(), 1'000'000 + index, open });
		inserts.push_back({
			entity.offset() + entity.length(),
			-index,
			close,
		});
	}
	auto result = text.text;
	// Quote prefixes go in after the markers so they stay at line starts.
	auto lineStarts = base::flat_set<int>();
	for (const auto &[offset, length] : quotes) {
		lineStarts.emplace(offset);
		for (auto i = offset; i < offset + length; ++i) {
			if (result[i] == '\n' && i + 1 < offset + length) {
				lineStarts.emplace(i + 1);
			}
		}
	}
	for (const auto position : lineStarts) {
		inserts.push_back({ position, -2'000'000, u"> "_q });
	}
	ranges::sort(inserts, [](const Insert &a, const Insert &b) {
		return (a.position != b.position)
			? (a.position > b.position)
			: (a.order > b.order);
	});
	// Inserting from the end keeps the earlier positions valid; at one
	// position the last inserted ends up first.
	for (const auto &insert : inserts) {
		result.insert(std::clamp(insert.position, 0, int(result.size())), insert.text);
	}
	return result;
}

QString StripTrackingParams(const QString &url) {
	const auto query = url.indexOf('?');
	if (query < 0) {
		return url;
	}
	const auto hash = url.indexOf('#', query);
	const auto end = (hash < 0) ? url.size() : hash;
	const auto scheme = url.indexOf(u"://"_q);
	const auto hostStart = (scheme < 0) ? 0 : (scheme + 3);
	auto hostEnd = hostStart;
	while (hostEnd < query
		&& url[hostEnd] != '/'
		&& url[hostEnd] != ':') {
		++hostEnd;
	}
	const auto host = url.mid(hostStart, hostEnd - hostStart).toLower();
	const auto params = QStringView(url).mid(query + 1, end - query - 1);
	auto kept = QStringList();
	auto removed = false;
	for (const auto &param : params.split('&')) {
		const auto equals = param.indexOf('=');
		const auto key = (equals < 0) ? param : param.left(equals);
		if (IsTrackingKey(key, host)) {
			removed = true;
		} else if (!param.isEmpty()) {
			kept.push_back(param.toString());
		}
	}
	if (!removed) {
		return url;
	}
	return url.left(query)
		+ (kept.isEmpty() ? QString() : ('?' + kept.join('&')))
		+ url.mid(end);
}

bool StripTrackingParams(TextWithTags &text) {
	static const auto regexp = QRegularExpression(
		u"(?:https?://|www\\.)[^\\s<>\"]+\\?[^\\s<>\"]+"_q,
		QRegularExpression::CaseInsensitiveOption);
	struct Replace {
		int from = 0;
		int length = 0;
		QString with;
	};
	auto replaces = std::vector<Replace>();
	auto iterator = regexp.globalMatch(text.text);
	while (iterator.hasNext()) {
		const auto match = iterator.next();
		const auto url = match.captured();
		const auto cleaned = StripTrackingParams(url);
		if (cleaned != url) {
			replaces.push_back({
				int(match.capturedStart()),
				int(url.size()),
				cleaned,
			});
		}
	}
	for (auto &tag : text.tags) {
		// Links behind text keep their address in the tag.
		if (tag.id.startsWith(u"http"_q, Qt::CaseInsensitive)) {
			tag.id = StripTrackingParams(tag.id);
		}
	}
	if (replaces.empty()) {
		return false;
	}
	for (auto i = int(replaces.size()); i != 0;) {
		const auto &replace = replaces[--i];
		const auto end = replace.from + replace.length;
		const auto delta = int(replace.with.size()) - replace.length;
		text.text.replace(replace.from, replace.length, replace.with);
		for (auto &tag : text.tags) {
			const auto tagEnd = tag.offset + tag.length;
			if (tag.offset >= end) {
				tag.offset += delta;
			} else if (tagEnd > replace.from) {
				// The tag covers the link: resize it with the link.
				tag.length = std::max(tag.length + delta, 0);
			}
		}
	}
	return true;
}

} // namespace Opal
