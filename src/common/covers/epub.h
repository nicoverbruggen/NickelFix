#pragma once
#include <QImage>
#include <QString>

class QIODevice;

namespace nfx {
bool boundedZipIndex(QIODevice &file);
QString epubPackageName(const QByteArray &container);
QString epubCoverName(const QByteArray &package);
bool validCoverJpegEnvelope(const QByteArray &data);
bool resolveEpubZip();
bool isSideloadedEpub(const QString &bookId);
QImage epubCover(const QString &bookId);
}
