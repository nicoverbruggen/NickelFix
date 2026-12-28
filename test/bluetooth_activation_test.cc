#include "wifi_idle.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDebug>
#include <QEventLoop>
#include <QTimer>

class Adapter : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Adapter1")
    Q_PROPERTY(bool Powered READ powered CONSTANT)
public:
    bool powered() const { return true; }
};

static int serve(QCoreApplication &app, const QString &service)
{
    Adapter adapter;
    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/org/bluez/hci0", &adapter, QDBusConnection::ExportAllProperties)
        || !bus.registerService(service))
        return 1;
    bus.connect({}, "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local",
                "Disconnected", &app, SLOT(quit()));
    QTimer::singleShot(10000, &app, &QCoreApplication::quit);
    return app.exec();
}

static nfx::BluetoothPower query()
{
    QEventLoop loop;
    auto power = nfx::BluetoothPower::Unknown;
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    nfx::queryNativeBluetoothPower(&loop, [&](nfx::BluetoothPower value) {
        power = value;
        loop.quit();
    });
    loop.exec();
    return power;
}

static bool check(const char *platform, const QString &service)
{
    qputenv("PLATFORM", platform);
    auto *bus = QDBusConnection::systemBus().interface();
    if (!bus || !bus->activatableServiceNames().value().contains(service)
        || bus->isServiceRegistered(service).value()) {
        qWarning() << "Expected a stopped, activatable service" << service
                   << QDBusConnection::systemBus().lastError();
        return false;
    }

    const auto stopped = query();
    const auto owned = bus->isServiceRegistered(service);
    if (!owned.isValid()) {
        qWarning() << "Cannot check owner of" << service << owned.error();
        return false;
    }
    if (owned.value()) {
        qWarning() << "Bluetooth query started" << service;
        return false;
    }
    if (stopped != nfx::BluetoothPower::Off) {
        qWarning() << "Expected Off for stopped service" << service;
        return false;
    }

    // Prove activation actually works and the same query sees a live adapter.
    if (!bus->startService(service).isValid() || query() != nfx::BluetoothPower::On) {
        qWarning() << "Expected a powered adapter after starting" << service;
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    // The launcher gives both Qt bus connections the same private socket.
    // dbus-run-session appends the bus GUID to the session address.
    const auto address = qgetenv("DBUS_SYSTEM_BUS_ADDRESS");
    if (address.isEmpty() || !qgetenv("DBUS_SESSION_BUS_ADDRESS").startsWith(address))
        return 1;
    const auto args = app.arguments();
    if (args.size() == 3 && args[1] == "--serve")
        return serve(app, args[2]);
    if (args.size() != 2 || args[1] != "--check")
        return 1;
    const bool mtk = check("mt8113t-ntx", "com.kobo.mtk.bluedroid");
    const bool bluez = check("other", "org.bluez");
    return mtk && bluez ? 0 : 1;
}

#include "bluetooth_activation_test.moc"
