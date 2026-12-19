#pragma once
#include <QImage>
#include <QMap>
#include <QMutex>
#include <QString>

namespace nfx {
// A sparse cache: callers preserve a cover only when its book changes cover ID.
// Filenames encode account, book and role, not the replaceable image ID. Failed
// replacements leave the previous entry intact. Reads never mutate this cache.
// preserve() performs storage work and must run off the application thread.
class CoverCache {
public:
    explicit CoverCache(QString root, qint64 budget = 64 * 1024 * 1024);
    bool preserve(const QString &account, const QString &book, const QString &role, const QString &source);
    QImage fallback(const QString &account, const QString &book, const QString &role) const;
    QString filename(const QString &account, const QString &book, const QString &role) const;
private:
    struct Entry { qint64 bytes; qint64 modified; };
    QString root_;
    qint64 budget_, bytes_ = 0;
    bool indexed_ = false;
    QMap<QString, Entry> entries_;
    QMutex mutex_;
    void index();
};
}
