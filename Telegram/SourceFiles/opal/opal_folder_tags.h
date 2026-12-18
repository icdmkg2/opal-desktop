/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Data {
class ChatFilter;
} // namespace Data

namespace Opal {

// Folder tags without Premium: tags are shown in the chat list and their
// colors are kept on this PC (per account and folder), never on the server.
[[nodiscard]] bool LocalFolderTags();
[[nodiscard]] rpl::producer<bool> LocalFolderTagsValue();

[[nodiscard]] std::optional<uint8> LocalFolderColor(
	uint64 userId,
	int filterId);
void SetLocalFolderColor(
	uint64 userId,
	int filterId,
	std::optional<uint8> colorIndex);

// Gives `filter` its local color when local tags are on and the server
// has no color for it.
[[nodiscard]] Data::ChatFilter WithLocalFolderColor(
	Data::ChatFilter filter,
	uint64 userId);

} // namespace Opal
