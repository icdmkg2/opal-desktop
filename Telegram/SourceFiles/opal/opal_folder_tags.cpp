/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_folder_tags.h"

#include "data/data_chat_filters.h"
#include "opal/opal_data.h"
#include "opal/opal_settings.h"

#include <QtCore/QJsonObject>

namespace Opal {
namespace {

const auto kKey = u"folder_tag_colors"_q;

[[nodiscard]] QString EntryKey(uint64 userId, int filterId) {
	return QString::number(userId) + ':' + QString::number(filterId);
}

} // namespace

bool LocalFolderTags() {
	return Enabled(Option::LocalFolderTags);
}

rpl::producer<bool> LocalFolderTagsValue() {
	return EnabledValue(Option::LocalFolderTags);
}

std::optional<uint8> LocalFolderColor(uint64 userId, int filterId) {
	if (!userId || !filterId) {
		return std::nullopt;
	}
	const auto value = StoredValue(kKey).toObject().value(
		EntryKey(userId, filterId));
	if (!value.isDouble()) {
		return std::nullopt;
	}
	const auto color = value.toInt();
	return (color >= 0 && color < 256)
		? std::make_optional(uint8(color))
		: std::nullopt;
}

void SetLocalFolderColor(
		uint64 userId,
		int filterId,
		std::optional<uint8> colorIndex) {
	if (!userId || !filterId) {
		return;
	}
	auto object = StoredValue(kKey).toObject();
	const auto key = EntryKey(userId, filterId);
	const auto was = object.value(key);
	if (colorIndex) {
		if (was.isDouble() && was.toInt() == *colorIndex) {
			return;
		}
		object.insert(key, int(*colorIndex));
	} else {
		if (was.isUndefined()) {
			return;
		}
		object.remove(key);
	}
	SetStoredValue(kKey, object);
}

Data::ChatFilter WithLocalFolderColor(
		Data::ChatFilter filter,
		uint64 userId) {
	if (!LocalFolderTags() || filter.colorIndex()) {
		return filter;
	}
	const auto color = LocalFolderColor(userId, filter.id());
	return color ? filter.withLocalColorIndex(color, userId) : filter;
}

} // namespace Opal
