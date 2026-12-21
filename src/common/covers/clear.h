#pragma once
#include <QHash>
#include <QString>
#include <atomic>
#include <functional>

class QObject;
class QImage;

namespace nfx {
using BookIds = QHash<QByteArray, QString>;
struct ThumbnailSet {
    QByteArray id;
    QString fullPath;
};
bool eligibleEpub(const QByteArray &id, const QString &book);
bool replaceThumbnails(const QString &root, const ThumbnailSet &target, const ThumbnailSet &staging,
                       const std::function<bool()> &generate);
bool generateCover(const QString &book, const QByteArray &id, const QImage &cover,
                   const std::atomic<bool> &cancelled);
bool purgeMemoryImages();
bool refreshCover(QObject *tile);
using PlugManagerGetter = QObject *(*)();
void installBooksMenu(bool covers, PlugManagerGetter scanner);
}
