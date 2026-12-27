#pragma once

#include <QtCore/QObject>
#include <QtDBus/QDBusMessage>
#include <functional>

namespace Opal {

class ShortcutPortal final : public QObject {
	Q_OBJECT

public:
	using Bindings = QList<std::pair<QString, QVariantMap>>;

	[[nodiscard]] static uint Version();
	ShortcutPortal(
		QObject *parent,
		Bindings shortcuts,
		std::function<void(QString)> trigger,
		std::function<void(QMap<QString, QString>)> changed);
	void configure();

private Q_SLOTS:
	void response(const QDBusMessage &message);
	void activated(const QDBusMessage &message);
	void shortcutsChanged(const QDBusMessage &message);
	void closed(const QDBusMessage &message);

private:
	void request(const QString &method, QVariantList arguments);
	void update(const QVariant &bindings);
	void reset();

	Bindings _shortcuts;
	std::function<void(QString)> _trigger;
	std::function<void(QMap<QString, QString>)> _changed;
	QString _session;
	QString _pending;
};

} // namespace Opal
