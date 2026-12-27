#pragma once
#include "wifi_idle.h"
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QDBusVariant>

namespace nfx {
QDBusMessage bluetoothPowerRequest();
BluetoothPower adapterPower(const QDBusPendingReply<QDBusVariant> &reply);
}
