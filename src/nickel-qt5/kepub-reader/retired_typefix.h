#pragma once
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>

namespace nfx {
// The Qt5 update archive replaces NickelTypeFix's library and known failsafe
// names with empty regular files before Nickel starts. This prevents the old
// hooks from loading, regardless of Qt's plugin scan order. Remove only those
// empty markers at startup. A nonempty file or symlink is an unexpected install:
// leave it intact and refuse activation instead of layering renderer patches.
// Never touch the old user settings. Installing only libnickelfix.so bypasses
// this package migration and is not a supported replacement procedure.
inline bool removeRetiredTypefixMarker(const char *path)
{
    struct stat info;
    if (lstat(path, &info) != 0)
        return errno == ENOENT;
    if (!S_ISREG(info.st_mode) || info.st_size != 0)
        return false;
    return unlink(path) == 0;
}
} // namespace nfx
