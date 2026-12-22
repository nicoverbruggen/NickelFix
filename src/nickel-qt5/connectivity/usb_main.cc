// Executed by the USB helper, never on Nickel's UI thread.
#include "usb_handoff.h"
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
int operation(const char *name) {
    const pid_t child = fork();
    if (child < 0) return -1;
    if (!child) {
        execl("/bin/sh", "sh", "/usr/local/Kobo/nickelfix-device", name, nullptr);
        _exit(127);
    }
    int status;
    while (waitpid(child, &status, 0) < 0)
        if (errno != EINTR) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

bool mark(const char *name);

struct Device {
    bool ticket = false;
    nfx::UsbStorage storage() const {
        switch (operation("state")) {
        case 0: return nfx::UsbStorage::Local;
        case 10: return nfx::UsbStorage::Detached;
        case 11: return nfx::UsbStorage::Exported;
        case 12: return nfx::UsbStorage::Partial;
        default: return nfx::UsbStorage::Unknown;
        }
    }
    bool cablePresent() const { return operation("cable") == 0; }
    bool flush() const { return operation("flush") == 0; }
    bool waitForRetry() const { return usleep(200000) == 0; }
    int unmount() {
        // Record ownership only after the mount, controller and cable checks.
        if (!ticket && !mark("pending")) return EIO;
        ticket = true;
        return umount("/mnt/onboard") == 0 ? 0 : errno;
    }
    bool enableExport() const { return operation("bind") == 0; }
    bool disableExport() const { return operation("unbind") == 0; }
    bool mount() const { return operation("mount") == 0; }
};

bool mark(const char *name) {
    int fd = open(name, O_CREAT | O_EXCL | O_CLOEXEC | O_WRONLY, 0600);
    return fd >= 0 && close(fd) == 0;
}
}

int main() {
    const char *action = getenv("ACTION");
    if (!action || (strcmp(action, "add") && strcmp(action, "remove"))) return 1;
    const bool add = !strcmp(action, "add");
    // The adapter and its foreground commands must keep the lock if this
    // process dies mid-bind. Otherwise remove could remount under a live LUN.
    int lock = open("/tmp/nickelfix-usb", O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    struct stat dir;
    if (lock < 0 || fstat(lock, &dir) || dir.st_uid != 0 || (dir.st_mode & 0077) ||
        flock(lock, LOCK_EX) || fchdir(lock)) return 1;

    // Keep ownership across helper processes and interrupted transitions.
    struct stat st;
    const bool pending = lstat("pending", &st) == 0;
    if (!pending && errno != ENOENT) return 1;
    nfx::UsbHandoff usb(pending);
    Device device;
    bool ok = add ? usb.connect(device) : usb.disconnect(device);
    // Nickel may only send remove once. Retry a transient teardown failure
    // after observing the controller and mount again.
    if (!add && !ok && usb.pending() && device.waitForRetry())
        ok = usb.disconnect(device);
    if (!usb.pending() && (pending || device.ticket) && unlink("pending")) ok = false;
    if (!ok) mark("failed");
    else unlink("failed");
    return ok ? 0 : 1;
}
