// Stock Nickel Wi-Fi idle correction, firmware 4 / Qt 5 only.
//
// Verified on libnickel from 4.45.23697, 4.46.23836 and 4.46.23852: WirelessWatchdog's
// shouldAttemptToKillWireless() rejects shutdown while either its 120-second
// Wi-Fi timestamp or its 900-second Bluetooth timestamp is recent, before
// checking whether either radio is up. BluetoothHeartbeat's constructor posts
// a heartbeat even when Bluetooth is off. Wi-Fi can therefore wait 15 minutes.
// Libra 2 firmware 4.38.23852 checks the same timestamps directly in
// onBatteryLevel(). Its entry and shutdown call are verified in inline_idle.cc.
// Qt 6 firmware 6.0.279225 has separate WifiWatchdog and BluetoothWatchdog.
//
// After an asynchronous, confirmed Bluetooth-off answer, retry Nickel's own
// battery callback. For that predicate call only, expire the Bluetooth time
// and restore it before Nickel requests shutdown permission. Keep its Wi-Fi
// timestamp, forceWifiOn setting, permission vetoes and shutdown path intact.
// Never call radio-off here. Nickel's network activity still resets its timer.
//
// Applicability: Qt5 build, GUI thread, verified predicate or battery slot,
// required symbols, connected Wi-Fi, no connection setup or active sync.
// Unknown Bluetooth state and changed radio/power state keep stock behavior.
// A new radio or resume gets at least 120 seconds before this correction.
// The fingerprint gates the two ARM32 timestamp offsets below. Other builds
// pass through until inspected. This does not measure radio power or battery
// savings, change Wi-Fi policy, or correct any sleep-drain issue.
#include "wifi_idle.h"
#include "../patches.h"
#include "config.h"
#include "heartbeat_scope.h"
#include "../../common/compat/code_signature.h"
#include <dlfcn.h>
#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QPointer>
#include <QThread>
#include <cstring>
#include <utility>

namespace nfx {
template<typename T> T symbol(const char *name) { return reinterpret_cast<T>(dlsym(RTLD_DEFAULT, name)); }
thread_local HeartbeatScope *HeartbeatScope::current_ = nullptr;
void (*nativeAttempt)(QObject *);
bool (*nativeWirelessIdlePredicate)(QObject *);

WifiIdleCorrection::WifiIdleCorrection(QObject *watchdog, WifiIdleBindings api)
    : QObject(watchdog), bindings(std::move(api)), radioChangedAt(bindings.clock())
{
}

void WifiIdleCorrection::invalidate()
{
    ++generation;
}

void WifiIdleCorrection::radioChanged()
{
    invalidate();
    radioChangedAt = bindings.clock();
}

bool WifiIdleCorrection::mayCorrect() const
{
    // Nickel seeds the Wi-Fi time as already expired. Do not turn a newly
    // enabled or reconnected radio off before it has had a full idle window.
    return bindings.clock() - radioChangedAt >= 120000 && bindings.blockedByBluetooth();
}

bool WifiIdleCorrection::evaluate()
{
    if (retrying)
        return bindings.predicate(mayCorrect());
    const bool result = bindings.predicate(false);
    if (result || pending || !mayCorrect())
        return result;
    pending = true;
    const auto request = generation;
    QPointer<WifiIdleCorrection> guard(this);
    bindings.query(this, [guard, request](BluetoothPower power) {
        if (!guard)
            return;
        guard->pending = false;
        if (power != BluetoothPower::Off || request != guard->generation || !guard->mayCorrect())
            return;
        guard->retrying = true;
        const auto retry = guard->bindings.retry;
        retry();
        if (guard)
            guard->retrying = false;
    });
    return result;
}

namespace {
constexpr int wifiTimestampOffset = 8;
constexpr int bluetoothTimestampOffset = 16;
constexpr qint64 wifiIdleMs = 120000;
constexpr qint64 bluetoothIdleMs = 900000;

qint64 timestamp(QObject *watchdog, int offset)
{
    qint64 value;
    std::memcpy(&value, reinterpret_cast<const char *>(watchdog) + offset, sizeof(value));
    return value;
}

bool verifiedPredicate()
{
    const auto entry = reinterpret_cast<uintptr_t>(nativeWirelessIdlePredicate);
    if (!(entry & 1)) return false;
    const auto memory = ModuleMemory::containing(reinterpret_cast<void *>(entry));
    const auto address = entry - 1;
    // Keep both idle intervals, timestamp offsets, radio checks and the
    // forceWifiOn veto in the signature. Only verified references can move.
    static constexpr CodeReference calls[] = {
        {14, "_ZN9QDateTime22currentMSecsSinceEpochEv"},
        {100, "_ZN15WirelessManager14sharedInstanceEv"},
        {104, "_ZNK15WirelessManager2upEv"},
        {114, "_ZN6Device16getCurrentDeviceEv"},
        {124, "_ZN8SettingsC2ERK6Deviceb"},
        {140, "_ZN11DevSettings11forceWifiOnEv"},
        {152, "_ZN8SettingsD2Ev"},
        {170, "_ZN16BluetoothManager14sharedInstanceEv"},
        {174, "_ZNK16BluetoothManager2upEv"},
        {190, "_ZN8SettingsD2Ev"},
        {194, "__cxa_end_cleanup"}
    };
    static constexpr CodeReference data[] = {{204, "_ZTV11DevSettings"}};
    static constexpr CodeSignature signature{
        208, 200, 80, "35fb3d45dd847781867d121286879698bb33f1aa0cdd1283de2df066a5b057ae",
        calls, sizeof(calls) / sizeof(*calls), data, 1
    };
    return matchesCode(memory, address, signature, [](const char *name) {
        return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, name));
    });
}

bool predicate(QObject *watchdog, bool ignoreBluetooth)
{
    if (!ignoreBluetooth)
        return nativeWirelessIdlePredicate(watchdog);
    auto *field = reinterpret_cast<char *>(watchdog) + bluetoothTimestampOffset;
    const qint64 saved = timestamp(watchdog, bluetoothTimestampOffset);
    const qint64 expired = QDateTime::currentMSecsSinceEpoch() - bluetoothIdleMs;

    struct Restore
    {
        char *field;
        qint64 value;

        ~Restore() { std::memcpy(field, &value, sizeof(value)); }
    } restore{ field, saved };

    std::memcpy(field, &expired, sizeof(expired));
    // Only the eligibility call sees the expired time. In particular, all
    // shutdown callbacks run after Restore has put the real timestamp back.
    return nativeWirelessIdlePredicate(watchdog);
}

WifiIdleCorrection *correction(QObject *watchdog, void (*inlineSlot)(QObject *, int) = nullptr)
{
    if (auto *existing =
                watchdog->findChild<WifiIdleCorrection *>(QString(), Qt::FindDirectChildrenOnly))
        return existing;
    const auto wireless = symbol<QObject *(*)()>("_ZN15WirelessManager14sharedInstanceEv");
    const auto up = symbol<bool (*)(QObject *)>("_ZNK15WirelessManager2upEv");
    const auto workflow = symbol<QObject *(*)()>("_ZN23WirelessWorkflowManager14sharedInstanceEv");
    const auto connecting =
            symbol<bool (*)(QObject *)>("_ZNK23WirelessWorkflowManager12isConnectingEv");
    const auto sync = symbol<QObject *(*)()>("_ZN13N3SyncManager14sharedInstanceEv");
    const auto syncing = symbol<bool (*)(QObject *)>("_ZNK15SyncManagerBase9isSyncingEv");
    const auto battery =
            symbol<void (*)(QObject *, int)>("_ZN16WirelessWatchdog14onBatteryLevelEi");
    if (!wireless || !up || !workflow || !connecting || !sync || !syncing || !battery)
        return nullptr;
    QPointer<QObject> radio = wireless(), manager = workflow(), syncManager = sync();
    if (!radio || !manager || !syncManager)
        return nullptr;
    WifiIdleBindings api;
    api.clock = [] {
        QElapsedTimer clock;
        clock.start();
        return clock.msecsSinceReference();
    };
    // The inline slot has already run the ordinary tick. Unlike the split
    // predicate, it has no Boolean result and must not be called a second time.
    api.predicate = [watchdog, inlineSlot](bool ignore) {
        return !inlineSlot && predicate(watchdog, ignore);
    };
    api.blockedByBluetooth = [watchdog, radio, manager, syncManager, up, connecting, syncing] {
        if (!radio || !manager || !syncManager || !up(radio) || connecting(manager)
            || syncing(syncManager))
            return false;
        const auto now = QDateTime::currentMSecsSinceEpoch();
        const auto wifi = timestamp(watchdog, wifiTimestampOffset);
        const auto bluetooth = timestamp(watchdog, bluetoothTimestampOffset);
        // A backward wall-clock change keeps the stock behavior.
        return wifi <= now - wifiIdleMs && bluetooth <= now && bluetooth > now - bluetoothIdleMs;
    };
    api.query = queryNativeBluetoothPower;
    api.retry = [watchdog, battery, inlineSlot] {
        if (inlineSlot) {
            // Replay the complete native slot, including forceWifiOn. Restore
            // the heartbeat at attemptToKill entry, before any permission
            // receiver can run, or on return if Nickel declines the attempt.
            HeartbeatScope heartbeat(watchdog, reinterpret_cast<char *>(watchdog) + bluetoothTimestampOffset,
                                     QDateTime::currentMSecsSinceEpoch() - bluetoothIdleMs);
            inlineSlot(watchdog, 0);
            return;
        }
        // Retry Nickel's normal shutdown path after the asynchronous answer.
        battery(watchdog, 0);
    };
    auto *fix = new WifiIdleCorrection(watchdog, std::move(api));
    QObject::connect(radio, SIGNAL(wifiEnabled(bool)), fix, SLOT(radioChanged()));
    QObject::connect(radio, SIGNAL(networkConnected()), fix, SLOT(radioChanged()));
    QObject::connect(radio, SIGNAL(networkDisconnected()), fix, SLOT(radioChanged()));
    const auto bluetooth = symbol<QObject *(*)()>("_ZN16BluetoothManager14sharedInstanceEv");
    if (bluetooth && bluetooth())
        QObject::connect(bluetooth(), SIGNAL(adapterPowered(bool)), fix, SLOT(invalidate()));
    const auto power = symbol<QObject *(*)()>("_ZN12PowerManager14sharedInstanceEv");
    if (power && power()) {
        QObject::connect(power(), SIGNAL(aboutToSuspend(PermissionRequest *)), fix,
                         SLOT(invalidate()));
        QObject::connect(power(), SIGNAL(resumed()), fix, SLOT(radioChanged()));
    }
    return fix;
}
} // namespace
void evaluateInlineIdle(QObject *watchdog, int level, void (*slot)(QObject *, int))
{
    auto *app = QCoreApplication::instance();
    if (!watchdog || !app || QThread::currentThread() != app->thread()
        || watchdog->thread() != app->thread() || !nfx_enabled()
        || !ntf_global_config_bool("nf_wifi_idle", true)) {
        slot(watchdog, level);
        return;
    }
    // Run stock once per native tick, even if setting up the correction fails.
    auto *fix = correction(watchdog, slot);
    QPointer<WifiIdleCorrection> guard(fix);
    slot(watchdog, level);
    if (guard) guard->evaluate();
}
} // namespace nfx

extern "C" void nfx_wifi_attempt(QObject *watchdog)
{
    nfx::HeartbeatScope::beforeAttempt(watchdog);
    nfx::nativeAttempt(watchdog);
}

extern "C" bool nfx_wifi_idle(QObject *watchdog)
{
    using namespace nfx;
    if (!nativeWirelessIdlePredicate)
        return false;
    static const bool verified = verifiedPredicate();
    auto *app = QCoreApplication::instance();
    if (!watchdog || !app || QThread::currentThread() != app->thread()
        || watchdog->thread() != app->thread())
        return nativeWirelessIdlePredicate(watchdog);
    if (!verified || !nfx_enabled() || !ntf_global_config_bool("nf_wifi_idle", true))
        return nativeWirelessIdlePredicate(watchdog);
    auto *fix = correction(watchdog);
    return fix ? fix->evaluate() : nativeWirelessIdlePredicate(watchdog);
}
