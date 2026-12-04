/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

// Drops "zalgo" stacks: combining marks beyond two in a row.
// Entity offsets are moved to match.
[[nodiscard]] TextWithEntities FilterZalgo(TextWithEntities text);

// Message text as Markdown: **bold**, _italic_, ~~strike~~, `code`,
// ```pre```, ||spoiler||, [text](url) and > quotes.
[[nodiscard]] QString ToMarkdown(const TextWithEntities &text);

// Drops tracking parameters (utm_*, fbclid, gclid, ...) from the links
// in `text`, moving the tags to match. Returns true if anything changed.
bool StripTrackingParams(TextWithTags &text);
[[nodiscard]] QString StripTrackingParams(const QString &url);

} // namespace Opal
