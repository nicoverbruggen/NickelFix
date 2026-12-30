#include "standby.h"
#include "compat/memory.h"
#include "util.h"
#include <QCryptographicHash>
#include <QFile>
#include <QThread>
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
    if (!standbyModel(version.value(5)) || line("/sys/class/graphics/fb0/name") != "hwtcon" || !bootMs()) return false;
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
    void *lib = dlopen("/usr/local/Kobo/platforms/libkobo.so", RTLD_LAZY | RTLD_NOLOAD);
    if (!lib) return false;
    {
        std::lock_guard<std::mutex> guard(installing);
        previous = reinterpret_cast<Ioctl>(nh_dlhook(lib, "ioctl", reinterpret_cast<void *>(observe)));
    }
    dlclose(lib);
    if (!previous.load()) return false;
    new StandbyTrial(manager, timer, bootMs, [] { return last.load(); }, deepSleep);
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
