#include "platform/linux/opal_shortcuts.h"

#include <QtCore/QUuid>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMetaType>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusReply>

namespace Opal {
namespace {

const auto kDesktop = u"org.freedesktop.portal.Desktop"_q;
const auto kPath = u"/org/freedesktop/portal/desktop"_q;
const auto kInterface = u"org.freedesktop.portal.GlobalShortcuts"_q;
const auto kSession = u"org.freedesktop.portal.Session"_q;

[[nodiscard]] QString Token() {
	return u"opal"_q + QUuid::createUuid().toString(QUuid::Id128);
}

[[nodiscard]] QDBusMessage Call(const QString &method) {
	return QDBusMessage::createMethodCall(kDesktop, kPath, kInterface, method);
}

} // namespace

uint ShortcutPortal::Version() {
	static const auto version = [] {
		auto request = QDBusMessage::createMethodCall(
			kDesktop, kPath, u"org.freedesktop.DBus.Properties"_q, u"Get"_q);
		request << kInterface << u"version"_q;
		const auto reply = QDBusReply<QDBusVariant>(
			QDBusConnection::sessionBus().call(request, QDBus::Block, 1000));
		return reply.value().variant().toUInt();
	}();
	return version;
}

ShortcutPortal::ShortcutPortal(
	QObject *parent,
	Bindings shortcuts,
	std::function<void(QString)> trigger,
	std::function<void(QMap<QString, QString>)> changed)
: QObject(parent)
, _shortcuts(std::move(shortcuts))
, _trigger(std::move(trigger))
, _changed(std::move(changed)) {
	qDBusRegisterMetaType<Bindings::value_type>();
	qDBusRegisterMetaType<Bindings>();
	auto bus = QDBusConnection::sessionBus();
	bus.connect(kDesktop, kPath, kInterface, u"Activated"_q,
		this, SLOT(activated(QDBusMessage)));
	bus.connect(kDesktop, kPath, kInterface, u"ShortcutsChanged"_q,
		this, SLOT(shortcutsChanged(QDBusMessage)));
	bus.connect(kDesktop, {}, kSession, u"Closed"_q,
		this, SLOT(closed(QDBusMessage)));
	bus.connect(kDesktop, {}, u"org.freedesktop.portal.Request"_q,
		u"Response"_q, this, SLOT(response(QDBusMessage)));
}

void ShortcutPortal::configure() {
	if (!_pending.isEmpty()) {
		return;
	} else if (!_session.isEmpty() && Version() >= 2) {
		auto call = Call(u"ConfigureShortcuts"_q);
		call << QVariant::fromValue(QDBusObjectPath(_session))
			<< QString() << QVariantMap();
		QDBusConnection::sessionBus().send(call);
	} else {
		reset();
		request(u"CreateSession"_q, {});
	}
}

void ShortcutPortal::request(const QString &method, QVariantList arguments) {
	auto bus = QDBusConnection::sessionBus();
	const auto token = Token();
	const auto sender = bus.baseService().mid(1).replace('.', '_');
	_pending = kPath + u"/request/"_q + sender + '/' + token;
	auto options = QVariantMap{ { u"handle_token"_q, token } };
	if (_session.isEmpty()) {
		options.insert(u"session_handle_token"_q, Token());
	}
	arguments.push_back(options);
	auto call = Call(method);
	call.setArguments(arguments);
	const auto path = _pending;
	const auto watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
	connect(watcher, &QDBusPendingCallWatcher::finished, this, [=, this] {
		watcher->deleteLater();
		if (_pending == path && watcher->isError()) {
			reset();
		}
	});
}

void ShortcutPortal::response(const QDBusMessage &message) {
	if (message.path() != _pending) {
		return;
	}
	_pending.clear();
	const auto args = message.arguments();
	if (args.size() != 2 || args[0].toUInt() != 0) {
		reset();
		return;
	}
	const auto result = qdbus_cast<QVariantMap>(args[1]);
	if (!_session.isEmpty()) {
		update(result.value(u"shortcuts"_q));
	} else if (const auto session = result.value(u"session_handle"_q).toString();
			!session.isEmpty()) {
		_session = session;
		request(u"BindShortcuts"_q, {
			QVariant::fromValue(QDBusObjectPath(_session)),
			QVariant::fromValue(_shortcuts),
			QString(),
		});
	}
}

void ShortcutPortal::update(const QVariant &bindings) {
	auto labels = QMap<QString, QString>();
	for (const auto &[id, properties] : qdbus_cast<Bindings>(bindings)) {
		labels.insert(id, properties.value(u"trigger_description"_q).toString());
	}
	_changed(std::move(labels));
}

void ShortcutPortal::activated(const QDBusMessage &message) {
	const auto args = message.arguments();
	if (!_session.isEmpty() && args.size() >= 2
		&& args[0].value<QDBusObjectPath>().path() == _session) {
		_trigger(args[1].toString());
	}
}

void ShortcutPortal::shortcutsChanged(const QDBusMessage &message) {
	const auto args = message.arguments();
	if (!_session.isEmpty() && args.size() == 2
		&& args[0].value<QDBusObjectPath>().path() == _session) {
		update(args[1]);
	}
}

void ShortcutPortal::closed(const QDBusMessage &message) {
	if (message.path() == _session) {
		_session.clear();
		reset();
	}
}

void ShortcutPortal::reset() {
	_pending.clear();
	if (!_session.isEmpty()) {
		QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(
			kDesktop, _session, kSession, u"Close"_q));
		_session.clear();
	}
	_changed({});
}

} // namespace Opal
