#include "clear.h"
#include "epub.h"
#include <QFile>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static_assert(sizeof(ino_t) >= 8 && sizeof(off_t) >= 8,
              "EPUB thumbnails require 64-bit inode numbers and file offsets");

bool nfx::eligibleEpub(const QByteArray &id, const QString &book)
{
    const auto lower = id.toLower();
    return id.startsWith("file____mnt_onboard_") && lower.endsWith("_epub")
        && !lower.endsWith("_kepub_epub") && !id.contains('/') && !id.contains('\0')
        && isSideloadedEpub(book);
}

namespace {
const char *const suffixes[] = {
    " - N3_FULL.parsed", " - N3_LIBRARY_FULL.parsed", " - N3_LIBRARY_GRID.parsed"
};

// Nickel chooses the two bucket numbers. Never follow a link out of the cache.
struct Bucket {
    int dirs[3] = {-1, -1, -1};
    QByteArray created[2];
    int fd() const { return dirs[2]; }

    ~Bucket()
    {
        // A fresh temporary ID can hash to a different directory for every
        // book. Remove only directories we created, and only if still empty.
        for (int i = 2; i >= 0; --i) {
            if (dirs[i] < 0) continue;
            if (i < 2 && !created[i].isEmpty())
                unlinkat(dirs[i], created[i].constData(), AT_REMOVEDIR);
            close(dirs[i]);
        }
    }

    bool openFor(const QString &root, const nfx::ThumbnailSet &files, bool temporary)
    {
        if (!files.fullPath.startsWith(root + '/')) return false;
        const auto parts = files.fullPath.mid(root.size() + 1).toUtf8().split('/');
        if (parts.size() != 3 || parts.last() != files.id + suffixes[0] || files.id.contains('\0')) return false;
        const int flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
        const auto cache = QFile::encodeName(root);
        dirs[0] = open(cache.constData(), flags);
        if (dirs[0] < 0 && errno == ENOENT && !mkdir(cache.constData(), 0777))
            dirs[0] = open(cache.constData(), flags);
        if (dirs[0] < 0) return false;
        for (int i = 0; i < 2; ++i) {
            bool ok;
            const auto number = parts[i].toUInt(&ok);
            if (!ok || number > 255 || parts[i] != QByteArray::number(number)) return false;
            const char *name = parts[i].constData();
            if (!mkdirat(dirs[i], name, 0777)) created[i] = parts[i];
            else if (errno != EEXIST) return false;
            dirs[i + 1] = openat(dirs[i], name, flags);
            if (dirs[i + 1] < 0) return false;
        }
        for (auto suffix : suffixes) {
            struct stat info;
            if (fstatat(fd(), (files.id + suffix).constData(), &info, AT_SYMLINK_NOFOLLOW) == 0) {
                if (temporary || !S_ISREG(info.st_mode)) return false;
            } else if (errno != ENOENT) return false;
        }
        return true;
    }

    bool complete(const QByteArray &name) const
    {
        const int image = openat(fd(), name.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
        if (image < 0) return false;
        struct stat info;
        unsigned char bytes[2];
        const bool ok = !fstat(image, &info) && S_ISREG(info.st_mode) && info.st_size > 4
            && pread(image, bytes, 2, 0) == 2 && bytes[0] == 0xff && bytes[1] == 0xd8
            && pread(image, bytes, 2, info.st_size - 2) == 2 && bytes[0] == 0xff && bytes[1] == 0xd9;
        close(image);
        return ok;
    }
};

struct Cleanup {
    int fd;
    const QByteArray &id;
    ~Cleanup()
    {
        for (auto suffix : suffixes) unlinkat(fd, (id + suffix).constData(), 0);
    }
};
}

bool nfx::replaceThumbnails(const QString &root, const ThumbnailSet &target, const ThumbnailSet &staging,
                            const std::function<bool()> &generate)
{
    Bucket destination, temp;
    if (target.id == staging.id || !destination.openFor(root, target, false)
        || !temp.openFor(root, staging, true)) return false;
    Cleanup cleanup{temp.fd(), staging.id};
    if (!generate()) return false;
    // The writer can leave partial files on a full disk. Check all three before
    // publishing any. Each rename leaves either a complete old or new image.
    for (auto suffix : suffixes)
        if (!temp.complete(staging.id + suffix)) return false;
    for (auto suffix : suffixes)
        if (renameat(temp.fd(), (staging.id + suffix).constData(),
                     destination.fd(), (target.id + suffix).constData())) return false;
    return true;
}
