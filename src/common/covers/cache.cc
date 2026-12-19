#include "cache.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QImageReader>
#include <QMutexLocker>
#include <QSaveFile>
#include <sys/statvfs.h>
#include <cerrno>
#include <unistd.h>

namespace {
const qint64 maxFile = 2 * 1024 * 1024;
bool validRole(const QString &role)
{
    return role == "N3_LIBRARY_FULL" || role == "N3_LIBRARY_GRID" || role == "N3_FULL";
}
QByteArray readCover(const QString &path, QImage *decoded = nullptr)
{
    QFileInfo info(path);
    if (!info.isFile() || info.isSymLink() || info.size() <= 0 || info.size() > maxFile) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QByteArray data = file.read(maxFile + 1);
    if (data.size() > maxFile) return {};
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QSize size = reader.size();
    if (size.width() <= 0 || size.height() <= 0 || size.width() > 4096 || size.height() > 4096
        || qint64(size.width()) * size.height() > 8 * 1024 * 1024) return {};
    const QImage image = reader.read();
    if (image.isNull()) return {};
    if (decoded) *decoded = image;
    return data;
}
}
namespace nfx {
CoverCache::CoverCache(QString root, qint64 budget) : root_(root), budget_(budget) {}
QString CoverCache::filename(const QString &account, const QString &book, const QString &role) const
{
    if (account.isEmpty() || book.isEmpty() || account.contains(QChar(0)) || book.contains(QChar(0))
        || account.size() > 4096 || book.size() > 4096 || !validRole(role)) return {};
    QByteArray identity = account.toUtf8();
    identity.append(char(0));
    identity.append(book.toUtf8());
    const QString key = QString::fromLatin1(QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex());
    return root_ + '/' + key.left(2) + '/' + key + '-' + role + ".cover";
}
void CoverCache::index()
{
    if (indexed_) return;
    QDirIterator files(root_, QStringList() << "*.cover", QDir::Files | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (files.hasNext()) {
        const QString path = files.next();
        const QFileInfo info = files.fileInfo();
        entries_.insert(path, Entry{info.size(), info.lastModified().toMSecsSinceEpoch()});
        bytes_ += info.size();
    }
    indexed_ = true;
}
bool CoverCache::preserve(const QString &account, const QString &book, const QString &role, const QString &source)
{
    const QString target = filename(account, book, role);
    if (target.isEmpty() || QFileInfo(target).isSymLink() || QFileInfo(root_).isSymLink()) return false;
    const QByteArray data = readCover(source);
    if (data.isEmpty() || data.size() > budget_) return false;
    QMutexLocker lock(&mutex_);
    index();
    if (readCover(target) == data) return true;
    if (!QDir().mkpath(QFileInfo(target).absolutePath())) return false;
    if (!QFileInfo(target).absoluteDir().canonicalPath().startsWith(QFileInfo(root_).canonicalFilePath() + '/')) return false;
    struct statvfs space;
    if (statvfs(QFile::encodeName(root_).constData(), &space) != 0
        || quint64(space.f_bavail) * space.f_frsize < quint64(data.size()) + 32 * 1024 * 1024) return false;
    // Prune on the sync worker, never during a cover lookup. Inventory is built
    // once per process; subsequent transitions do not rescan the library/cache.
    const qint64 previous = entries_.contains(target) ? entries_[target].bytes : 0;
    while (bytes_ - previous + data.size() > budget_ || entries_.size() + (entries_.contains(target) ? 0 : 1) > 2048) {
        auto oldest = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it)
            if (it.key() != target && (oldest == entries_.end() || it.value().modified < oldest.value().modified)) oldest = it;
        if (oldest == entries_.end()) return false;
        // Cleanup can remove an indexed file while Nickel is running.
        if (::unlink(QFile::encodeName(oldest.key()).constData()) != 0 && errno != ENOENT) return false;
        bytes_ -= oldest.value().bytes;
        entries_.erase(oldest);
    }
    QSaveFile file(target);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) return false;
    bytes_ += data.size() - previous;
    entries_.insert(target, Entry{data.size(), QDateTime::currentMSecsSinceEpoch()});
    return true;
}
QImage CoverCache::fallback(const QString &account, const QString &book, const QString &role) const
{
    const QString path = filename(account, book, role);
    QImage result;
    if (!path.isEmpty()) readCover(path, &result);
    return result;
}
}
