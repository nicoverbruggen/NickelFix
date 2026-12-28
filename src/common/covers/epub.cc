#include "epub.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QSet>
#include <QXmlStreamReader>
#include <QtEndian>
#include <dlfcn.h>
#include <memory>

namespace {
constexpr int maxCoverBytes = 4 * 1024 * 1024;

// Nickel already uses libzip. Open a separate read-only handle on the
// cover worker and bound each decompressed entry, even on a bad size field.
struct Archive;
struct Entry;
Archive *(*openZip)(const char *, int, int *);
void (*discard)(Archive *);
Entry *(*openEntry)(Archive *, const char *, unsigned);
qint64 (*readEntry)(Entry *, void *, quint64);
int (*closeEntry)(Entry *);

QByteArray readFile(Archive *zip, const QString &name, int limit)
{
    std::unique_ptr<Entry, decltype(closeEntry)> file(openEntry(zip, name.toUtf8().constData(), 0), closeEntry);
    if (!file) return {};
    QByteArray data;
    char chunk[8192];
    while (data.size() <= limit) {
        const qint64 n = readEntry(file.get(), chunk, sizeof chunk);
        if (n < 0) return {};
        if (!n) return data;
        data.append(chunk, int(n));
    }
    return {};
}

// Accept simple archive-relative names only. Never resolve a URL or
// extract an archive member to the filesystem.
bool localName(const QString &name)
{
    return !name.isEmpty() && !name.startsWith('/') && !name.startsWith("../")
        && name != ".." && !name.contains(':') && !name.contains('\\')
        && !name.contains('%') && !name.contains('#') && !name.contains('?')
        && QDir::cleanPath(name) == name;
}

}

// libzip reads the central directory when it opens an archive. Bound the
// directory before that allocation, without counting the book's contents.
// Only accept a single-disk, classic ZIP with the directory just before
// its end record. The record can be followed by a 16-bit length comment.
bool nfx::boundedZipIndex(QIODevice &file)
{
    constexpr int recordSize = 22;
    const qint64 size = file.size();
    constexpr int locatorSize = 20;
    if (size < recordSize + locatorSize || !file.seek(size - recordSize - locatorSize)) return false;
    QByteArray tail = file.read(recordSize + locatorSize);
    if (tail.size() != recordSize + locatorSize) return false;
    if (tail.mid(locatorSize, 4) != "PK\005\006") {
        const qint64 length = qMin<qint64>(size, recordSize + locatorSize + 65535);
        if (!file.seek(size - length)) return false;
        tail = file.read(length);
        if (tail.size() != length) return false;
    }
    const int offset = tail.lastIndexOf("PK\005\006");
    if (offset < locatorSize || offset > tail.size() - recordSize
        || tail.mid(offset - locatorSize, 4) == "PK\006\007") return false;
    const auto *end = reinterpret_cast<const uchar *>(tail.constData() + offset);
    const quint16 entries = qFromLittleEndian<quint16>(end + 10);
    const quint32 bytes = qFromLittleEndian<quint32>(end + 12);
    const quint32 start = qFromLittleEndian<quint32>(end + 16);
    return qFromLittleEndian<quint16>(end + 20) == tail.size() - offset - recordSize
        && qFromLittleEndian<quint32>(end + 4) == 0
        && qFromLittleEndian<quint16>(end + 8) == entries
        && entries > 0 && entries <= 16384 && bytes <= 4 * 1024 * 1024
        && qint64(start) + bytes == size - tail.size() + offset;
}

QString nfx::epubPackageName(const QByteArray &data)
{
    QXmlStreamReader xml(data);
    QString path;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isDTD()) return {};
        if (!xml.isStartElement() || xml.name() != QLatin1String("rootfile")) continue;
        if (!path.isEmpty() || xml.namespaceUri() != QLatin1String("urn:oasis:names:tc:opendocument:xmlns:container"))
            return {};
        path = xml.attributes().value(QLatin1String("full-path")).toString();
        if (!localName(path)) return {};
    }
    return xml.hasError() ? QString() : path;
}

QString nfx::epubCoverName(const QByteArray &data)
{
    QXmlStreamReader xml(data);
    QString href, legacy;
    QSet<QString> ids;
    int depth = 0;
    bool metadata = false, manifest = false, seenManifest = false;
    const QLatin1String opf("http://www.idpf.org/2007/opf");
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isDTD()) return {};
        if (xml.isEndElement()) {
            if (depth == 2) metadata = manifest = false;
            --depth;
        }
        if (!xml.isStartElement()) continue;
        ++depth;
        if (depth == 1 && (xml.namespaceUri() != opf || xml.name() != QLatin1String("package"))) return {};
        if (xml.namespaceUri() != opf) continue;
        if (depth == 2) {
            metadata = xml.name() == QLatin1String("metadata");
            manifest = xml.name() == QLatin1String("manifest");
            if ((metadata || manifest) && seenManifest) return {};
            if (manifest) seenManifest = true;
        }
        if (depth != 3) continue;
        const auto attrs = xml.attributes();
        if (metadata && xml.name() == QLatin1String("meta") && attrs.value(QLatin1String("name")) == QLatin1String("cover")) {
            if (!legacy.isEmpty()) return {};
            legacy = attrs.value(QLatin1String("content")).toString();
            if (legacy.trimmed().isEmpty()) return {};
        }
        if (!manifest || xml.name() != QLatin1String("item")) continue;
        const QString id = attrs.value(QLatin1String("id")).toString();
        if (id.trimmed().isEmpty() || ids.contains(id)) return {};
        ids.insert(id);
        // EPUB 2 names the item by ID. If both declarations exist they
        // must select the same manifest entry, regardless of item order.
        const bool marked = attrs.value(QLatin1String("properties")).toString().simplified().split(' ').contains("cover-image");
        if (!marked && id != legacy) continue;
        if (!legacy.isEmpty() && id != legacy) return {};
        if (!href.isEmpty() || attrs.value(QLatin1String("media-type")) != QLatin1String("image/jpeg")) return {};
        href = attrs.value(QLatin1String("href")).toString();
        if (!localName(href)) return {};
    }
    return xml.hasError() ? QString() : href;
}

bool nfx::resolveEpubZip()
{
    void *lib = dlopen("libzip.so.5", RTLD_NOW | RTLD_NOLOAD);
    if (!lib) return false;
    openZip = reinterpret_cast<decltype(openZip)>(dlsym(lib, "zip_open"));
    discard = reinterpret_cast<decltype(discard)>(dlsym(lib, "zip_discard"));
    openEntry = reinterpret_cast<decltype(openEntry)>(dlsym(lib, "zip_fopen"));
    readEntry = reinterpret_cast<decltype(readEntry)>(dlsym(lib, "zip_fread"));
    closeEntry = reinterpret_cast<decltype(closeEntry)>(dlsym(lib, "zip_fclose"));
    dlclose(lib);
    return openZip && discard && openEntry && readEntry && closeEntry;
}

bool nfx::isSideloadedEpub(const QString &bookId)
{
    return bookId.startsWith("file:///mnt/onboard/") && bookId.endsWith(".epub", Qt::CaseInsensitive)
        && !bookId.endsWith(".kepub.epub", Qt::CaseInsensitive) && !bookId.contains(QChar(0));
}

bool nfx::validCoverJpegEnvelope(const QByteArray &data)
{
    if (data.size() > maxCoverBytes || !data.startsWith("\xff\xd8")) return false;
    // Some EPUBs pad the JPEG to a four-byte boundary.
    int end = data.size();
    while (end > 2 && data.size() - end < 3 && data.at(end - 1) == '\0') --end;
    return end >= 4 && data.at(end - 2) == char(0xff) && data.at(end - 1) == char(0xd9);
}

QImage nfx::epubCover(const QString &bookId)
{
    if (!isSideloadedEpub(bookId)) return {};
    const QFileInfo file(bookId.mid(7));
    if (!file.isFile() || file.isSymLink()
        || !file.canonicalFilePath().startsWith("/mnt/onboard/")) return {};
    QFile archive(file.filePath());
    if (!archive.open(QIODevice::ReadOnly) || !boundedZipIndex(archive)) return {};
    constexpr int readOnly = 16; // ZIP_RDONLY in libzip.so.5
    std::unique_ptr<Archive, decltype(discard)> zip(openZip(QFile::encodeName(file.filePath()).constData(), readOnly, nullptr), discard);
    if (!zip) return {};
    const QString opf = epubPackageName(readFile(zip.get(), "META-INF/container.xml", 16384));
    if (opf.isEmpty()) return {};
    const QString href = epubCoverName(readFile(zip.get(), opf, 512 * 1024));
    if (href.isEmpty()) return {};
    QByteArray data = readFile(zip.get(), opf.left(opf.lastIndexOf('/') + 1) + href, maxCoverBytes);
    if (!validCoverJpegEnvelope(data)) return {};
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "jpeg");
    reader.setAutoDetectImageFormat(false);
    const QSize size = reader.size();
    if (size.isEmpty() || size.width() > 4096 || size.height() > 4096
        || qint64(size.width()) * size.height() > 8 * 1024 * 1024) return {};
    return reader.read();
}
