#include "bluetooth.h"
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusPendingCallWatcher>

namespace nfx {
QDBusMessage bluetoothPowerRequest()
{
    const auto service = qgetenv("PLATFORM") == "mt8113t-ntx"
        ? QStringLiteral("com.kobo.mtk.bluedroid") : QStringLiteral("org.bluez");
    auto request = QDBusMessage::createMethodCall(
            service, QStringLiteral("/org/bluez/hci0"),
            QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    // Let Nickel start Bluedroid once it is listening for the adapter announcement.
    request.setAutoStartService(false);
    request << QStringLiteral("org.bluez.Adapter1") << QStringLiteral("Powered");
    return request;
}

BluetoothPower adapterPower(const QDBusPendingReply<QDBusVariant> &reply)
{
    if (!reply.isError()) {
        const auto powered = reply.value().variant();
        if (powered.userType() != QMetaType::Bool)
            return BluetoothPower::Unknown;
        return powered.toBool() ? BluetoothPower::On : BluetoothPower::Off;
    }
    // Qt 5.2 reports NameHasNoOwner as Other. Keep all other failures,
    // including timeouts, distinct from a stopped service or missing adapter.
    const auto error = reply.error();
    if (error.type() == QDBusError::ServiceUnknown || error.type() == QDBusError::UnknownObject
        || error.name() == QStringLiteral("org.freedesktop.DBus.Error.NameHasNoOwner"))
        return BluetoothPower::Off;
    return BluetoothPower::Unknown;
}

void queryNativeBluetoothPower(QObject *context, std::function<void(BluetoothPower)> answer)
{
    if (!QDBusConnection::systemBus().isConnected()) {
        answer(BluetoothPower::Unknown);
        return;
    }
    auto *pending = new QDBusPendingCallWatcher(
            QDBusConnection::systemBus().asyncCall(bluetoothPowerRequest(), 500), context);
    QObject::connect(pending, &QDBusPendingCallWatcher::finished, context,
                     [answer](QDBusPendingCallWatcher *call) {
                         const QDBusPendingReply<QDBusVariant> reply = *call;
                         call->deleteLater();
                         answer(adapterPower(reply));
                     });
}

}
