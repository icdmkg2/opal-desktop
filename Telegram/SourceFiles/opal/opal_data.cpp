/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "opal/opal_data.h"

#include "settings.h"

#include <QtCore/QFile>
#include <QtCore/QSaveFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>

namespace Opal {
namespace {

[[nodiscard]] QString FilePath() {
	return cWorkingDir() + u"tdata/opal_data.json"_q;
}

struct State {
	QJsonObject object;
	rpl::event_stream<QString> changes;
};

[[nodiscard]] State &Instance() {
	static auto result = [] {
		auto state = State();
		auto file = QFile(FilePath());
		if (file.open(QIODevice::ReadOnly)) {
			state.object = QJsonDocument::fromJson(file.readAll()).object();
		}
		return state;
	}();
	return result;
}

void Save() {
	auto file = QSaveFile(FilePath());
	if (file.open(QIODevice::WriteOnly)) {
		file.write(QJsonDocument(Instance().object).toJson());
		file.commit();
	}
}

} // namespace

QJsonValue StoredValue(const QString &key) {
	return Instance().object.value(key);
}

void SetStoredValue(const QString &key, const QJsonValue &value) {
	auto &state = Instance();
	if (state.object.value(key) == value) {
		return;
	}
	if (value.isNull() || value.isUndefined()) {
		state.object.remove(key);
	} else {
		state.object.insert(key, value);
	}
	Save();
	state.changes.fire_copy(key);
}

rpl::producer<> StoredChanges(const QString &key) {
	return Instance().changes.events(
	) | rpl::filter(rpl::mappers::_1 == key) | rpl::to_empty;
}

QJsonObject StoredAll() {
	return Instance().object;
}

void SetStoredAll(const QJsonObject &object) {
	auto &state = Instance();
	const auto keys = state.object.keys() + object.keys();
	state.object = object;
	Save();
	for (const auto &key : keys) {
		state.changes.fire_copy(key);
	}
}

} // namespace Opal
