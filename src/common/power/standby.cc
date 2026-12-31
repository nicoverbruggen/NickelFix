#include "standby.h"
#include "compat/memory.h"
#include "util.h"
#include "standby_layout.h"
#include <QFile>
#include <QDateTime>
#include <QThread>
#include <QtEndian>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <atomic>
#include <cstring>
#include <dlfcn.h>
#include <mutex>

extern "C" void *nh_dlhook(void *, const char *, void *);

namespace nfx {
namespace {
using Ioctl = int (*)(int, unsigned long, void *);
std::atomic<Ioctl> previous{nullptr};
std::mutex installing;
std::atomic<qint64> last{0};
std::atomic<bool> tracking{false};

qint64 bootMs()
{
    timespec t{};
    return clock_gettime(CLOCK_BOOTTIME, &t) == 0 ? qint64(t.tv_sec)*1000 + t.tv_nsec/1000000 : 0;
}

// Read only records generated while Nickel handles our deferred event.
// /dev/kmsg has a private cursor. Never consume the system log.
struct KernelCursor {
    int fd = -1;
    void reset() { if (fd >= 0) close(fd); fd = -1; }
    ~KernelCursor() { reset(); }
} kernel;

qint64 sleepMs()
{
    timespec t{};
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
    const auto boot = bootMs();
    if (!boot) return -1;
    return boot - qint64(t.tv_sec)*1000 - t.tv_nsec/1000000;
}

PanelStats panelStats()
{
    PanelStats stats;
    QFile file("/sys/kernel/debug/suspend_stats");
    if (!file.open(QIODevice::ReadOnly)) return stats;
    for (const auto &row : file.read(4096).split('\n')) {
        const auto line = row.trimmed();
        if (line.startsWith("fail:")) {
            bool ok = false;
            const int count = line.mid(5).trimmed().toInt(&ok);
            if (ok) stats.failures = count;
        }
        if (line.startsWith("last_failed_dev:"))
            stats.panel = line.mid(16).trimmed() == "1-0062";
    }
    return stats;
}

// Samples bracket synchronous delivery on Nickel's main thread.
PanelStats priorPanel;
qint64 beginPanel()
{
    priorPanel = panelStats();
    return priorPanel.failures >= 0 ? sleepMs() : StandbyFilter::missingPanelStats;
}

Outcome sleepOutcome(qint64 before)
{
    const auto after = sleepMs();
    if (after < 0) return Outcome::ClockUnavailable;
    return after - before >= 1000 ? Outcome::Slept : Outcome::Unknown;
}

Outcome endPanel(qint64 before)
{
    const auto result = sleepOutcome(before);
    if (result != Outcome::Unknown) return result;
    const auto current = panelStats();
    if (current.failures < 0) return Outcome::PanelStatsUnavailable;
    return priorPanel.compare(current);
}

qint64 beginSample()
{
    if (kernel.fd < 0 || lseek(kernel.fd, 0, SEEK_END) < 0) return StandbyFilter::missingCursor;
    return sleepMs();
}

template<StandbyMode mode>
Outcome endSample(qint64 before)
{
    const auto after = sleepMs();
    if (after < 0) return Outcome::ClockUnavailable;
    if (after - before >= 1000) return Outcome::Slept;
    SuspendEvidence evidence;
    char record[4096];
    for (int i = 0; i < 128; ++i) {
        const auto n = read(kernel.fd, record, sizeof(record) - 1);
        if (n < 0 && errno == EAGAIN) break;
        if (n <= 0) return Outcome::KernelLogUnavailable;
        record[n] = 0;
        const auto result = mode == StandbyMode::Epdc
            ? SuspendEvidence::epdc(record) : evidence.consume(record);
        if (result != Outcome::Unknown) return result;
    }
    return Outcome::Unknown;
}

bool openCursor()
{
    kernel.fd = open("/dev/kmsg", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (beginSample() >= 0) return true;
    kernel.reset();
    return false;
}

int delayUs(const char *path)
{
    QFile prop(QString::fromLatin1(path));
    if (!prop.open(QIODevice::ReadOnly)) return -1;
    const auto raw = prop.read(5);
    if (raw.size() != 4) return -1;
    const auto value = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(raw.constData()));
    return value <= 5000000 ? int(value) : -1;
}

StandbyTiming displayTiming(int interval)
{
    const int us = delayUs("/proc/device-tree/hwtcon@14000000/off_xon_0_day_delay_us");
    if (us <= 0) return {};
    const int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    int powerMs = -1;
    const int rc = ioctl(fd, _IOR('F', 0x31, int32_t), &powerMs); // HWTCON_GET_PWRDOWN_DELAY
    close(fd);
    if (rc != 0) return {};
    auto timing = StandbyTiming::hwtcon(powerMs, us, interval);
    if (timing.adaptive && !openCursor()) return {};
    NTF_LOG("Standby HWTCON: power=%d ms, XON=%u us, target=%d ms, feedback=%d",
            powerMs, unsigned(us), timing.target, int(timing.adaptive));
    return timing;
}

int observe(int fd, unsigned long request, void *arg)
{
    auto next = previous.load();
    if (!next) {
        std::lock_guard<std::mutex> guard(installing);
        next = previous.load();
        if (!next) { errno = ENOSYS; return -1; }
    }
    const int result = next(fd, request, arg);
    if (request == 0x4024462eUL && result >= 0 && tracking.load()) { // HWTCON_SEND_UPDATE
        const int saved = errno;
        last.store(bootMs());
        errno = saved;
    }
    return result;
}

QByteArray line(const char *path)
{
    QFile file(QString::fromLatin1(path));
    return file.open(QIODevice::ReadOnly) ? file.readLine(256).trimmed() : QByteArray();
}

StandbyLayout layout{};

qint64 lastUpdate(const QObject *manager)
{
    qint64 stamp;
    std::memcpy(&stamp, reinterpret_cast<const char *>(manager) + layout.update, sizeof stamp);
    return stamp;
}

bool deepSleep(const QObject *manager)
{
    return reinterpret_cast<const unsigned char *>(manager)[layout.deep] != 0;
}

void reportTiming(StandbyMode mode, int previousTarget, const StandbyTiming &timing)
{
    const bool hwtcon = mode == StandbyMode::Hwtcon;
    const char *driver = hwtcon ? "HWTCON" : mode == StandbyMode::Epdc ? "EPDC" : "SY7636";
    if (timing.fallback) {
        if (hwtcon) tracking.store(false);
        kernel.reset();
        NTF_LOG("Standby %s: returning to native timing, reason=%s, target=%d ms, ceiling=%d ms",
                driver, timing.fallback, timing.target, timing.ceiling);
    } else if (previousTarget == timing.target) {
        NTF_LOG("Standby %s: stable at %d ms after %d sleeps", driver, timing.target, timing.sleepsPerStep);
    } else {
        const char *refusal = hwtcon ? "XON refusal" : "panel refusal";
        NTF_LOG("Standby %s: %s, target %d -> %d ms, sleeps per step=%d", driver,
                timing.target > previousTarget ? refusal : "confirmed sleeps",
                previousTarget, timing.target, timing.sleepsPerStep);
    }
}

bool attach()
{
    auto symbol = [](const char *name) { return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, name)); };
    const auto memory = ModuleMemory::containing(dlsym(RTLD_DEFAULT, "_ZN12PowerManagerC1Ev"));
    if (!standby_code::discover(memory, symbol, QT_VERSION >= QT_VERSION_CHECK(6,0,0), layout,
        [](const char *name, bool verified) {
            NTF_LOG("Standby: %s %s", verified ? "verified redirected call to" : "unverified call to", name);
        })) {
        NTF_LOG("Standby: unrecognised PowerManager code");
        return false;
    }
    auto power = reinterpret_cast<QObject *(*)()>(dlsym(RTLD_DEFAULT, "_ZN12PowerManager14sharedInstanceEv"));
    QObject *manager = power ? power() : nullptr;
    if (!manager || manager->thread() != QThread::currentThread()
        || !manager->inherits("PowerManager")
        || (layout.staticStorage
            && !memory.contains(reinterpret_cast<uintptr_t>(manager), layout.deep+1, Read | Write))) {
        NTF_LOG("Standby: invalid PowerManager instance");
        return false;
    }
    // Check the interval independently of the QTimer. Never write manager fields.
    qint64 interval;
    std::memcpy(&interval, reinterpret_cast<const char *>(manager)+layout.interval, sizeof interval);
    if (!StandbyTiming::validInterval(interval)) {
        NTF_LOG("Standby: unexpected inactivity interval");
        return false;
    }
    QTimer *timer = nullptr;
    std::memcpy(&timer, reinterpret_cast<const char *>(manager)+layout.timer, sizeof timer);
    // TimerFactory, rather than the application, owns the timer.
    auto factory = reinterpret_cast<QObject **>(dlsym(RTLD_DEFAULT, "_ZN12TimerFactory8instanceE"));
    if (!timer || !memory.contains(reinterpret_cast<uintptr_t>(factory),sizeof *factory) || !*factory || (*factory)->thread() != manager->thread()
        || !(*factory)->findChildren<QTimer *>().contains(timer)) {
        NTF_LOG("Standby: timer owner unavailable");
        return false;
    }
    if (timer->thread() != manager->thread() || timer->interval() != interval
        || timer->isSingleShot() || timer->timerType() != Qt::VeryCoarseTimer) {
        NTF_LOG("Standby: unexpected timer properties");
        return false;
    }
    NTF_LOG("Standby: verified PowerManager interval=%u update=%u timer=%u deep=%u, period=%d ms",
            layout.interval, layout.update, layout.timer, layout.deep, int(interval));
    const auto mode = standbyMode(line("/sys/class/graphics/fb0/name"),
                                  line("/sys/bus/i2c/devices/1-0062/name"));
    if (mode == StandbyMode::Unsupported || sleepMs() < 0) return false;
    if (mode != StandbyMode::Hwtcon) {
        const bool panel = mode == StandbyMode::Sy7636;
        auto policy = StandbyTiming::epdc(int(interval));
        if (panel) {
            const int us = delayUs("/sys/firmware/devicetree/base/soc@03000000/sy7636/xon_off_day_delay_us");
            policy = StandbyTiming::sy7636(us, int(interval));
            if (!policy.adaptive || panelStats().failures < 0) return false;
        }
        // EPDC still supports sleep-only feedback without a readable kernel log.
        const bool epdcLog = !panel && openCursor();
        NTF_LOG("Standby %s: target=%d ms, feedback=%d, epdc_log=%d",
                panel ? "SY7636" : "EPDC", policy.target, int(policy.adaptive), int(epdcLog));
        // The filter records UpdateRequest in wall-clock ms.
        new StandbyFilter(manager, timer, mode, QDateTime::currentMSecsSinceEpoch,
        lastUpdate, deepSleep, policy, panel ? beginPanel : epdcLog ? beginSample : sleepMs,
        panel ? endPanel : epdcLog ? endSample<StandbyMode::Epdc> : sleepOutcome,
        reportTiming);
        return true;
    }
    void *lib = dlopen("/usr/local/Kobo/platforms/libkobo.so", RTLD_LAZY | RTLD_NOLOAD);
    if (!lib) return false;
    const auto policy = displayTiming(int(interval));
    if (!policy.adaptive) { dlclose(lib); return false; }
    {
        std::lock_guard<std::mutex> guard(installing);
        previous = reinterpret_cast<Ioctl>(nh_dlhook(lib, "ioctl", reinterpret_cast<void *>(observe)));
    }
    dlclose(lib);
    if (!previous.load()) { kernel.reset(); return false; }
    tracking.store(true);
    new StandbyFilter(manager, timer, mode, bootMs, [](const QObject *) { return last.load(); }, deepSleep,
                     policy, beginSample, endSample<StandbyMode::Hwtcon>, reportTiming,
                     lastUpdate, QDateTime::currentMSecsSinceEpoch);
    return true;
}
}

void setupStandbyTiming()
{
    auto *app = QCoreApplication::instance();
    if (!app) return;
    QTimer::singleShot(5000, app, [] {
        NTF_LOG("NickelFix%d: standby timing %s.", QT_VERSION < QT_VERSION_CHECK(6, 0, 0) ? 4 : 6, attach() ? "active" : "inactive");
    });
}
}
