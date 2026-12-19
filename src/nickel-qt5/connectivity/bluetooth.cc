#include "wifi_idle.h"
#include <QDBusError>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
namespace nfx {
static QString bluetoothServiceName() {
    return qgetenv("PLATFORM") == "mt8113t-ntx"
        ? QStringLiteral("com.kobo.mtk.bluedroid") : QStringLiteral("org.bluez");
}
void queryNativeBluetoothPower(QObject *context, std::function<void(BluetoothPower)> answer)
{
    if (!QDBusConnection::systemBus().isConnected()) {
        answer(BluetoothPower::Unknown);
        return;
    }
    auto request = QDBusMessage::createMethodCall(
            bluetoothServiceName(), QStringLiteral("/org/bluez/hci0"),
            QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    request << QStringLiteral("org.bluez.Adapter1") << QStringLiteral("Powered");
    // An opened book and the power saver at sleep wait for this answer, so
    // keep the timeout short.
    auto *pending = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(request, 500), context);
    QObject::connect(pending, &QDBusPendingCallWatcher::finished, context,
                     [answer](QDBusPendingCallWatcher *call) {
                         const QDBusPendingReply<QDBusVariant> reply = *call;
                         call->deleteLater();
                         if (!reply.isError()) {
                             const auto powered = reply.value().variant();
                             if (powered.userType() != QMetaType::Bool) answer(BluetoothPower::Unknown);
                             else answer(powered.toBool() ? BluetoothPower::On : BluetoothPower::Off);
                             return;
                         }
                         // A stopped stack or a missing adapter cannot be powered.
                         // A timeout or another error leaves the state unknown.
                         const auto type = reply.error().type();
                         answer(type == QDBusError::ServiceUnknown
                                                || type == QDBusError::UnknownObject
                                        ? BluetoothPower::Off
                                        : BluetoothPower::Unknown);
                     });
}

}
