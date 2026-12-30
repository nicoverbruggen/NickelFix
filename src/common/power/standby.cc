#include "standby.h"
#include "compat/memory.h"
#include "util.h"
#include <QCryptographicHash>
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

qint64 bootMs()
{
    timespec t{};
    return clock_gettime(CLOCK_BOOTTIME, &t) == 0 ? qint64(t.tv_sec)*1000 + t.tv_nsec/1000000 : 0;
}

// Read only records generated while Nickel handles our deferred event.
// /dev/kmsg has a private cursor. Never consume the system log.
struct KernelCursor {
    int fd = -1;
    ~KernelCursor() { if (fd >= 0) close(fd); }
} kernel;

qint64 sleepMs()
{
    timespec t{};
    const auto boot = bootMs();
    if (!boot || clock_gettime(CLOCK_MONOTONIC, &t)) return -1;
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
    return priorPanel.failures >= 0 ? sleepMs() : -1;
}

Outcome sleepOutcome(qint64 before)
{
    return sleepMs() - before >= 1000 ? Outcome::Slept : Outcome::Unknown;
}

Outcome endPanel(qint64 before)
{
    if (sleepOutcome(before) == Outcome::Slept) return Outcome::Slept;
    return priorPanel.compare(panelStats());
}

qint64 beginSample()
{
    if (kernel.fd < 0 || lseek(kernel.fd, 0, SEEK_END) < 0) return -1;
    return sleepMs();
}

Outcome endSample(qint64 before)
{
    const auto after = sleepMs();
    if (after < 0) return Outcome::Unknown;
    if (after - before >= 1000) return Outcome::Slept;
    SuspendEvidence evidence;
    char record[4096];
    for (int i = 0; i < 128; ++i) {
        const auto n = read(kernel.fd, record, sizeof(record) - 1);
        if (n <= 0) break;
        record[n] = 0;
        if (evidence.consume(record) == Outcome::XonBlocked) return Outcome::XonBlocked;
    }
    return Outcome::Unknown;
}

StandbyTiming displayTiming()
{
    QFile prop("/proc/device-tree/hwtcon@14000000/off_xon_0_day_delay_us");
    if (!prop.open(QIODevice::ReadOnly)) return {};
    const auto raw = prop.read(5);
    if (raw.size() != 4) return {};
    const auto us = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(raw.constData()));
    const int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    int powerMs = -1;
    const int rc = ioctl(fd, _IOR('F', 0x31, int32_t), &powerMs); // HWTCON_GET_PWRDOWN_DELAY
    close(fd);
    if (rc != 0 || us > 5000000) return {};
    auto timing = StandbyTiming::hwtcon(powerMs, int(us));
    if (timing.adaptive) {
        kernel.fd = open("/dev/kmsg", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (kernel.fd < 0) timing.adaptive = false;
    }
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
    if (request == 0x4024462eUL && result >= 0) { // HWTCON_SEND_UPDATE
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

bool matches(const char *name, int size, const char *sha)
{
    auto *symbol = dlsym(RTLD_DEFAULT, name);
    const auto address = reinterpret_cast<uintptr_t>(symbol);
    if (!(address & 1) || !ModuleMemory::containing(symbol).contains(address-1, size, Read | Execute)) return false;
    const bool ok = QCryptographicHash::hash(QByteArray::fromRawData(reinterpret_cast<const char *>(address-1), size),
                                    QCryptographicHash::Sha256).toHex() == sha;
    if (!ok) NTF_LOG("Standby trial: unmatched %s", name);
    return ok;
}

bool deepSleep(const QObject *manager)
{
    // Verified by setDeepSuspend and canSuspend in the gated build.
    return reinterpret_cast<const unsigned char *>(manager)[0x2c] != 0;
}

bool attach()
{
    const auto version = line("/mnt/onboard/.kobo/version").split(',');
    StandbyMode mode = StandbyMode::Hwtcon;
    StandbyTiming policy;
    const auto model = version.value(5);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    if (version.value(2) == "4.38.23852") {
        if (model == "00000000-0000-0000-0000-000000000388" && version.value(3) == "4.1.15"
            && line("/sys/class/graphics/fb0/name") == "mxc_epdc_fb") {
            mode = StandbyMode::Libra2;
            policy = StandbyTiming::libra2();
        } else if (model == "00000000-0000-0000-0000-000000000387" && version.value(3) == "4.9.56"
                   && line("/sys/bus/i2c/devices/1-0062/name") == "sy7636"
                   && line("/sys/firmware/devicetree/base/soc@03000000/sy7636/xon_off_day_delay_us")
                       == QByteArray::fromHex("0029f630")) {
            mode = StandbyMode::Elipsa;
            if (panelStats().failures >= 0)
                policy = StandbyTiming::elipsa(2750000); // exact DT value checked above
        } else return false;
        if (!matches("_ZN12PowerManagerC1Ev", 0x39c, "51c082c66018dd005389dcb6ba0f1628333479a5c3bd295b8e98fd26bc515e0a")
            || !matches("_ZN12PowerManager14setDeepSuspendEb", 16, "6b041efa63cb4231ae4a0a3962a2cc0f54ac40b0c51cd508b86e1730e2e420f4")
            || !matches("_ZN12PowerManager10canSuspendEv", 0x1f8, "60637a1a86c457b39376e6e48cc42b3f40b6aa29ef5ca5faed021a70a3b8a457")
            || !matches("_ZN12PowerManager7suspendEv", 0x68, "ef5e4cb07cc0b002dadfef7e88d6fbd3d0b93243f5accec86c1e0fc4037b5e89")
            || !matches("_ZN12PowerManager6filterEP7QObjectP6QEvent", 0x44, "ba2540c9144d965a9ddd46b6d0b7f74d129a20d6c0cb1d67fa0ce7bab3c1d2b8")) return false;
    } else
#endif
    {
        if (!standbyModel(model) || line("/sys/class/graphics/fb0/name") != "hwtcon" || !bootMs()) return false;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        if (version.value(2) != "4.46.23852"
            || !matches("_ZN12PowerManagerC1Ev", 0x39c, "76078a0d18132146dc3421cff9ddd28d20c8c6b8c4ac0fe07e5b2b26586ac451")
            || !matches("_ZN12PowerManager14setDeepSuspendEb", 16, "6b041efa63cb4231ae4a0a3962a2cc0f54ac40b0c51cd508b86e1730e2e420f4")
            || !matches("_ZN12PowerManager10canSuspendEv", 0x1f8, "1288e4d3eef96455e7134dac5658e4e14e24ff608d3c03d0c716f67f8a3d6113")
            || !matches("_ZN12PowerManager7suspendEv", 0x68, "704e0d30002c599ec7d828e3be910b09f418e035063860e00256349c32630bbb")) return false;
#else
        if (version.value(2) != "6.1.286258"
            || !matches("_ZN12PowerManagerC1Ev", 0x254, "eac2ad13e123537c08340ee61dcf3ca749fb6054ba992d5425815e97f012c270")
            || !matches("_ZN12PowerManager14setDeepSuspendEb", 0x6, "e4199d44c50d8ab100e15822c968020583271cf435395d547460a09e3646583a")
            || !matches("_ZN12PowerManager10canSuspendEv", 0x13c, "8bf4760ab86e4a4778a9864de05ad54f267cfbb14ea4f975502d02f18747f8ac")
            || !matches("_ZN12PowerManager7suspendEv", 0x1c4, "16b4eb21e0801c696b85eda0f3149d6a1229e74fde8af29ed6623c73ea2d1b12")) return false;
#endif
    }
    auto power = reinterpret_cast<QObject *(*)()>(dlsym(RTLD_DEFAULT, "_ZN12PowerManager14sharedInstanceEv"));
    QObject *manager = power ? power() : nullptr;
    if (!manager || manager->thread() != QThread::currentThread()) return false;
    // The constructor stores TimerFactory's timer at +40. Compare with
    // live Qt objects before using the pointer. Never write manager fields.
    QTimer *timer = nullptr;
    std::memcpy(&timer, reinterpret_cast<const char *>(manager)+40, sizeof timer);
    // TimerFactory, rather than the application, owns the timer.
    auto factory = reinterpret_cast<QObject **>(dlsym(RTLD_DEFAULT, "_ZN12TimerFactory8instanceE"));
    if (!timer || !factory || !*factory || (*factory)->thread() != manager->thread()
        || !(*factory)->findChildren<QTimer *>().contains(timer)) {
        NTF_LOG("Standby trial: timer owner unavailable");
        return false;
    }
    if (timer->thread() != manager->thread() || timer->interval() != 3000
        || timer->isSingleShot() || timer->timerType() != Qt::VeryCoarseTimer) {
        NTF_LOG("Standby trial: unexpected timer properties");
        return false;
    }
    if (mode != StandbyMode::Hwtcon) {
        const bool panel = mode == StandbyMode::Elipsa;
        NTF_LOG("Standby %s: target=%d ms, feedback=%d",
                panel ? "Elipsa" : "Libra 2", policy.target, int(policy.adaptive));
        // The 4.38 filter records UpdateRequest at +24 in wall-clock ms.
        new StandbyTrial(manager, timer, mode, QDateTime::currentMSecsSinceEpoch, [](const QObject *object) {
            qint64 stamp;
            std::memcpy(&stamp, reinterpret_cast<const char *>(object) + 24, sizeof stamp);
            return stamp;
        }, deepSleep, policy, panel ? beginPanel : sleepMs, panel ? endPanel : sleepOutcome,
        [](int from, int to) {
            NTF_LOG("Standby: %s, target %d -> %d ms",
                    to > from ? "SY7636 refusal" : "six sleeps", from, to);
        });
        return true;
    }
    void *lib = dlopen("/usr/local/Kobo/platforms/libkobo.so", RTLD_LAZY | RTLD_NOLOAD);
    if (!lib) return false;
    {
        std::lock_guard<std::mutex> guard(installing);
        previous = reinterpret_cast<Ioctl>(nh_dlhook(lib, "ioctl", reinterpret_cast<void *>(observe)));
    }
    dlclose(lib);
    if (!previous.load()) return false;
    new StandbyTrial(manager, timer, mode, bootMs, [](const QObject *) { return last.load(); }, deepSleep,
                     displayTiming(), beginSample, endSample, [](int from, int to) {
        NTF_LOG("Standby HWTCON: %s, target %d -> %d ms",
                to > from ? "XON refusal" : "six sleeps", from, to);
    });
    return true;
}
}

void setupStandbyTrial()
{
    auto *app = QCoreApplication::instance();
    if (!app || !QFile::exists(NTF_CONFIG_DIR "/standby-trial")) return;
    QTimer::singleShot(5000, app, [] {
        NTF_LOG("NickelFix%d: standby trial %s.", QT_VERSION < QT_VERSION_CHECK(6, 0, 0) ? 4 : 6, attach() ? "active" : "inactive");
    });
}
}
