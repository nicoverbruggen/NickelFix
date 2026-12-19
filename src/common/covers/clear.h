#pragma once
#include <QHash>
#include <QString>

class QObject;

namespace nfx {
struct ClearResult {
    int removed = 0;
    int skipped = 0;
    int failed = 0;
};
using BookIds = QHash<QByteArray, QString>;
using CoverCheck = bool (*)(const QString &bookId);
ClearResult clearEpubThumbnails(const QString &root, const BookIds &books, CoverCheck canExtract);
bool purgeMemoryImages();
bool refreshHomeCover(QObject *tile);
using PlugManagerGetter = QObject *(*)();
void installBooksMenu(bool covers, PlugManagerGetter scanner);
}
