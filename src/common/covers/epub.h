#pragma once
#include <QImage>
#include <QString>

class QIODevice;

namespace nfx {
bool boundedZipIndex(QIODevice &file);
QString epubPackageName(const QByteArray &container);
enum class CoverFormat { Jpeg, Svg };
QString epubCoverName(const QByteArray &package, CoverFormat *format = nullptr);
QImage decodeEpubCover(QByteArray data, CoverFormat format);
bool validCoverJpegEnvelope(const QByteArray &data);
bool resolveEpubZip();
bool isSideloadedEpub(const QString &bookId);
QImage epubCover(const QString &bookId);
}
