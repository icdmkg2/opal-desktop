/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

namespace Opal {

// Free-form Opal data kept in tdata/opal_data.json: snippets, bookmarks,
// hidden chats and the like. Values are JSON so each feature picks its
// own shape.
[[nodiscard]] QJsonValue StoredValue(const QString &key);
void SetStoredValue(const QString &key, const QJsonValue &value);
[[nodiscard]] rpl::producer<> StoredChanges(const QString &key);

// Everything, for backups.
[[nodiscard]] QJsonObject StoredAll();
void SetStoredAll(const QJsonObject &object);

} // namespace Opal
