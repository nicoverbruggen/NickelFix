#pragma once
// Firmware 4 can keep Wi-Fi alive for the Bluetooth timeout (15 minutes) even
// when Bluetooth is off. Use the native two-minute Wi-Fi predicate only after
// an asynchronous query confirms Bluetooth is off. Preserve sync, connection,
// recent-radio and permission vetoes; unknown Bluetooth state keeps stock behavior.
// Generation checks discard replies made stale by sleep or radio changes.
// The integration requires a known function fingerprint.

#include <QObject>
#include <functional>

namespace nfx {
enum class BluetoothPower { Off, On, Unknown };
void queryNativeBluetoothPower(QObject *, std::function<void(BluetoothPower)>);
// The callbacks keep firmware layout access separate from retry ownership.
struct WifiIdleBindings
{
    std::function<qint64()> clock;
    std::function<bool(bool ignoreBluetooth)> predicate;
    std::function<bool()> blockedByBluetooth;
    std::function<void(QObject *, std::function<void(BluetoothPower)>)> query;
    std::function<void()> retry;
};

class WifiIdleCorrection final : public QObject
{
    Q_OBJECT
public:
    WifiIdleCorrection(QObject *watchdog, WifiIdleBindings bindings);
    bool evaluate();

public slots:
    void invalidate();
    void radioChanged();

private:
    bool mayCorrect() const;
    WifiIdleBindings bindings;
    qint64 radioChangedAt;
    quint64 generation = 0;
    bool pending = false;
    bool retrying = false;
};

// Older watchdogs perform both timeout checks inside the battery slot. Only
// install after verifying the complete slot and the call that enters shutdown.
// Restore the heartbeat before native permission callbacks or radio operations.
bool installInlineIdle();
extern void (*nativeAttempt)(QObject *);
void evaluateInlineIdle(QObject *, int, void (*)(QObject *, int));
extern bool (*nativeWirelessIdlePredicate)(QObject *);
} // namespace nfx

extern "C" __attribute__((visibility("default"))) bool
nfx_wifi_idle(QObject *watchdog);

extern "C" __attribute__((visibility("default"))) void nfx_wifi_attempt(QObject *);
