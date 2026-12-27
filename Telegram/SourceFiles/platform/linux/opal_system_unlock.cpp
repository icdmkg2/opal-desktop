#include "base/system_unlock.h"

#include <QtCore/QFileInfo>
#include <QtDBus/QDBusArgument>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtWidgets/QWidget>

namespace base {
namespace {

void CheckUnlock(QWidget *parent, bool interactive, Fn<void(SystemUnlockResult)> done) {
	const auto bus = QDBusConnection::systemBus();
	auto request = QDBusMessage::createMethodCall(
		u"org.freedesktop.PolicyKit1"_q,
		u"/org/freedesktop/PolicyKit1/Authority"_q,
		u"org.freedesktop.PolicyKit1.Authority"_q,
		u"CheckAuthorization"_q);
	auto subject = QDBusArgument();
	subject.beginStructure();
	subject << u"system-bus-name"_q << QVariantMap{
		{ u"name"_q, bus.baseService() },
	};
	subject.endStructure();
	auto details = QDBusArgument();
	details.beginMap(QMetaType::fromType<QString>(), QMetaType::fromType<QString>());
	details.endMap();
	request << QVariant::fromValue(subject) << u"me.orreinis.opal.unlock"_q
		<< QVariant::fromValue(details) << uint(interactive) << QString();
	const auto watcher = new QDBusPendingCallWatcher(
		bus.asyncCall(request, 120000),
		parent);
	QObject::connect(watcher, &QDBusPendingCallWatcher::finished, parent, [=] {
		watcher->deleteLater();
		const auto reply = watcher->reply();
		auto authorized = false;
		auto challenge = false;
		if (reply.type() == QDBusMessage::ReplyMessage
			&& reply.signature() == u"(bba{ss})"_q) {
			const auto result = reply.arguments().front().value<QDBusArgument>();
			result.beginStructure();
			result >> authorized >> challenge;
			result.endStructure();
		}
		if (!interactive && !authorized && challenge) {
			CheckUnlock(parent, true, done);
		} else {
			done((interactive && authorized)
				? SystemUnlockResult::Success
				: SystemUnlockResult::Cancelled);
		}
	});
}

} // namespace

rpl::producer<SystemUnlockAvailability> SystemUnlockStatus(bool lookupDetails) {
	return rpl::single(SystemUnlockAvailability{
		.known = true,
		.available = QFileInfo::exists(
			u"/usr/share/polkit-1/actions/me.orreinis.opal.policy"_q)
			&& QDBusConnection::systemBus().isConnected(),
	});
}

void SuggestSystemUnlock(
		not_null<QWidget*> parent,
		const QString &text,
		Fn<void(SystemUnlockResult)> done) {
	CheckUnlock(parent.get(), false, std::move(done));
}

} // namespace base
