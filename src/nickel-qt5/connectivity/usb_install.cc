#include "usb_handoff.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileSystemWatcher>
#include <QMessageBox>
#include <QPointer>
#include <QTimer>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nfx {
namespace {
const char helper[] = "/usr/local/Kobo/udev/usb";
const char adapter[] = "/usr/local/Kobo/nickelfix-device";
const char runtime[] = "/tmp/nickelfix-usb";

bool hasCableSignal() {
    QDir connectors("/sys/class/extcon");
    for (const auto &entry : connectors.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile state(entry.filePath() + "/state");
        if (!state.open(QIODevice::ReadOnly)) continue;
        const auto signalsList = state.read(4096).split('\n');
        if (signalsList.contains("USB=0") || signalsList.contains("USB=1")) return true;
    }
    QDir supplies("/sys/class/power_supply");
    for (const auto &entry : supplies.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile type(entry.filePath() + "/type");
        QFile online(entry.filePath() + "/online");
        if (type.open(QIODevice::ReadOnly) && type.read(64).trimmed() == "USB" &&
            online.open(QIODevice::ReadOnly)) return true;
    }
    return false;
}

bool available() {
    if (!qgetenv("PLATFORM").startsWith("mt811") ||
        !hasCableSignal() || access("/sys/class/udc/11211000.usb", F_OK) ||
        access("/sys/kernel/config/usb_gadget", W_OK) || access("/dev/mmcblk0p12", F_OK) ||
        access("/usr/local/Kobo/nickelfix-usb", X_OK) || access(adapter, X_OK))
        return false;
    for (auto path : {"/usr/local/Kobo/imageformats/libnickeladb.so",
                      "/usr/local/Kobo/imageformats/libnickeladb.so.failsafe",
                      "/usr/local/Kobo/libnickeladb.so.failsafe",
                      "/usr/local/Kobo/wired-adb", "/tmp/kobo-wired-adb"}) {
        struct stat st;
        if (!lstat(path, &st) || errno != ENOENT) return false;
    }
    QFile stock(helper);
    if (!stock.open(QIODevice::ReadOnly) || stock.size() > 16384) return false;
    // Both events must match. Covering a third-party helper would also
    // intercept its teardown, even if it had already started a transfer.
    return QCryptographicHash::hash(stock.readAll(), QCryptographicHash::Sha256).toHex()
        == "ae1d700ee4fe886bfdbca7814b95b473e3b0b6c391c2146e49c337c43174e8a7";
}
}

// A Nickel-only restart can leave the bind mount from the previous process.
// Never unmount a helper that has since been covered by another mod.
bool releaseUsbHandoff() {
    struct stat source, target;
    if (stat(adapter, &source)) return errno == ENOENT;
    if (stat(helper, &target)) return errno == ENOENT;
    if (source.st_dev != target.st_dev || source.st_ino != target.st_ino) return true;

    int fd = open(runtime, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat dir, ticket;
    bool released = !fstat(fd, &dir) && dir.st_uid == 0 && !(dir.st_mode & 0077) &&
        !flock(fd, LOCK_EX | LOCK_NB) &&
        fstatat(fd, "pending", &ticket, AT_SYMLINK_NOFOLLOW) && errno == ENOENT &&
        // Nickel can still send remove after a rejected add.
        fstatat(fd, "failed", &ticket, AT_SYMLINK_NOFOLLOW) && errno == ENOENT &&
        !stat(helper, &target) && source.st_dev == target.st_dev &&
        source.st_ino == target.st_ino && !umount(helper);
    if (released) rmdir(runtime);
    close(fd);
    return released;
}

bool ownsUsbHandoff() {
    struct stat source, target, dir;
    return !stat(adapter, &source) && !stat(helper, &target) &&
        source.st_dev == target.st_dev && source.st_ino == target.st_ino &&
        !lstat(runtime, &dir) && S_ISDIR(dir.st_mode) && !dir.st_uid && !(dir.st_mode & 0077);
}

bool installUsbHandoff(bool resume) {
    if (resume ? !ownsUsbHandoff() : (!available() || mkdir(runtime, 0700))) return false;
    auto watcher = new QFileSystemWatcher(qApp);
    const auto refresh = [](const QString &path, bool startup) {
        static QPointer<QMessageBox> warning;
        const auto message = usbWarning(startup, QFile::exists(path + "/pending"),
                                        QFile::exists(path + "/failed"));
        if (!message) {
            if (warning) warning->close();
            return;
        }
        if (warning) {
            warning->setText(message);
            return;
        }
        warning = new QMessageBox(QMessageBox::Warning, "USB", message,
            QMessageBox::Ok, QApplication::activeWindow());
        warning->setAttribute(Qt::WA_DeleteOnClose);
        warning->show();
    };
    QObject::connect(watcher, &QFileSystemWatcher::directoryChanged, watcher,
                     [refresh](const QString &path) { refresh(path, false); });
    if (!watcher->addPath(runtime) ||
        (!resume && (!available() || mount(adapter, helper, nullptr, MS_BIND, nullptr)))) {
        delete watcher;
        if (!resume) rmdir(runtime);
        return false;
    }
    if (resume) {
        // Nickel replaces its startup window after loading plugins. A dialog
        // parented to that window disappears before the library is visible.
        auto timer = new QTimer(watcher);
        timer->setSingleShot(true);
        QObject::connect(timer, &QTimer::timeout, watcher, [refresh]() { refresh(runtime, true); });
        timer->start(2000);
    }
    return true;
}
}
