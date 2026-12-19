#include "clear.h"
#include "epub.h"
#include <QFile>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

// Under QEMU, host inode numbers and directory offsets can overflow 32-bit readdir and fstatat.
static_assert(sizeof(ino_t) >= 8 && sizeof(off_t) >= 8,
              "EPUB thumbnail cleanup requires 64-bit inode numbers and file offsets");

namespace {
bool bucket(const char *name)
{
    const size_t n = std::strlen(name);
    return n && n <= 3 && std::strspn(name, "0123456789") == n && std::atoi(name) <= 255;
}

QByteArray thumbnailId(const QByteArray &name)
{
    if (!name.startsWith("file____mnt_onboard_")) return {};
    const int split = name.lastIndexOf(" - N3_");
    if (split < 0) return {};
    const QByteArray role = name.mid(split);
    if (role != " - N3_LIBRARY_GRID.parsed" && role != " - N3_LIBRARY_FULL.parsed"
        && role != " - N3_FULL.parsed") return {};
    const QByteArray id = name.left(split);
    const QByteArray lower = id.toLower();
    if (!lower.endsWith("_epub") || lower.endsWith("_kepub_epub")) return {};
    return id;
}

struct Job {
    const nfx::BookIds &books;
    nfx::CoverCheck canExtract;
    QHash<QByteArray, bool> checked;
    nfx::ClearResult result;

    bool eligible(const QByteArray &id)
    {
        const auto previous = checked.constFind(id);
        if (previous != checked.constEnd()) return previous.value();
        const auto book = books.constFind(id);
        if (book == books.constEnd()) return false;
        // Decode once per cached book. Keep only the decision for the other sizes.
        const bool ok = nfx::isSideloadedEpub(book.value()) && canExtract(book.value());
        checked.insert(id, ok);
        if (!ok) ++result.skipped;
        return ok;
    }

    void clearDirectory(int fd, int depth);
};

// Nickel stores each image in two numeric directories. Keep operations
// relative to the open directory and never follow a link out of the cache.
void Job::clearDirectory(int fd, int depth)
{
    DIR *dir = fdopendir(fd);
    if (!dir) {
        close(fd);
        ++result.failed;
        return;
    }
    for (;;) {
        errno = 0;
        const auto *entry = readdir(dir);
        if (!entry) {
            if (errno) ++result.failed;
            break;
        }
        const char *name = entry->d_name;
        if (depth < 2) {
            if (!bucket(name)) continue;
            const int child = openat(fd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
            if (child >= 0) clearDirectory(child, depth + 1);
            else if (errno != ENOENT && errno != ENOTDIR && errno != ELOOP) ++result.failed;
        } else {
            const auto id = thumbnailId(name);
            if (id.isEmpty()) continue;
            struct stat info;
            if (fstatat(fd, name, &info, AT_SYMLINK_NOFOLLOW) != 0) {
                if (errno != ENOENT) ++result.failed;
            } else if (S_ISREG(info.st_mode) && eligible(id)) {
                if (unlinkat(fd, name, 0) == 0) ++result.removed;
                else if (errno != ENOENT) ++result.failed;
            }
        }
    }
    closedir(dir);
}
}

nfx::ClearResult nfx::clearEpubThumbnails(const QString &root, const BookIds &books, CoverCheck canExtract)
{
    Job job{books, canExtract, {}, {}};
    const int fd = open(QFile::encodeName(root).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd >= 0) job.clearDirectory(fd, 0);
    else if (errno != ENOENT) ++job.result.failed;
    return job.result;
}
