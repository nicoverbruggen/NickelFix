#include "epub.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QPainter>
#include <QSet>
#include <QVector>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QtEndian>
#include <dlfcn.h>
#include <memory>

namespace {
constexpr int maxSvgBytes = 512 * 1024;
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

QString nfx::epubCoverName(const QByteArray &data, CoverFormat *format)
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
        if (!href.isEmpty()) return {};
        const auto type = attrs.value(QLatin1String("media-type"));
        if (type != QLatin1String("image/jpeg") && type != QLatin1String("image/svg+xml")) return {};
        if (format) *format = type == QLatin1String("image/jpeg") ? CoverFormat::Jpeg : CoverFormat::Svg;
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
    CoverFormat format = CoverFormat::Jpeg;
    const QString href = epubCoverName(readFile(zip.get(), opf, 512 * 1024), &format);
    if (href.isEmpty()) return {};
    const int limit = format == CoverFormat::Svg ? maxSvgBytes : maxCoverBytes;
    return decodeEpubCover(readFile(zip.get(), opf.left(opf.lastIndexOf('/') + 1) + href, limit), format);
}

namespace {
// Only pass self-contained vector shapes to the firmware plugin. Older Qt
// expects xlink:href even when the book uses the SVG 2 spelling, href.
QByteArray standaloneSvg(const QByteArray &data)
{
    if (data.isEmpty() || data.size() > maxSvgBytes) return {};
    const QLatin1String svg("http://www.w3.org/2000/svg");
    const QLatin1String xlink("http://www.w3.org/1999/xlink");
    static const QSet<QString> elements{
        "defs", "g", "path", "rect", "circle", "ellipse", "line", "polygon", "polyline", "use", "title", "desc"
    };
    constexpr int maxCost = 8192;
    constexpr int maxDepth = 32;
    struct Group {
        QString id;
        int cost = 1; // One unit per element plus one per 64 attribute characters.
        int depth = 1;
    };
    QVector<Group> stack;
    QHash<QString, Group> closed;
    QXmlStreamReader xml(data);
    QByteArray result;
    QXmlStreamWriter out(&result);
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isDTD() || xml.isProcessingInstruction()) return {};
        if (xml.isEndElement()) {
            const auto group = stack.takeLast();
            if (!group.id.isEmpty()) {
                if (closed.contains(group.id)) return {};
                closed.insert(group.id, group);
            }
            if (!stack.isEmpty()) {
                auto &parent = stack.last();
                parent.cost += group.cost;
                parent.depth = qMax(parent.depth, group.depth + 1);
                if (parent.cost > maxCost || parent.depth > maxDepth) return {};
            }
            out.writeEndElement();
        }
        if (!xml.isStartElement()) continue;
        const QString name = xml.name().toString();
        if (xml.namespaceUri() != svg || stack.size() >= maxDepth) return {};
        if (stack.isEmpty() ? name != "svg" : !elements.contains(name)) return {};
        out.writeStartElement(name);
        if (stack.isEmpty()) {
            out.writeDefaultNamespace(svg);
            out.writeNamespace(xlink, "xlink");
        }
        Group group;
        bool linked = false;
        for (const auto &attr : xml.attributes()) {
            const QString key = attr.name().toString();
            const QString value = attr.value().toString();
            group.cost += value.size() / 64;
            if (key == "href") {
                if (name != "use" || linked || !value.startsWith('#')
                    || (!attr.namespaceUri().isEmpty() && attr.namespaceUri() != xlink)) return {};
                // Only completed targets can be reused. Charge each copy to
                // its parent so nested groups cannot expand without a bound.
                const auto target = closed.constFind(value.mid(1));
                if (target == closed.constEnd()) return {};
                group.cost += target->cost;
                group.depth += target->depth;
                linked = true;
                out.writeAttribute("xlink:href", value);
            } else {
                if (!attr.namespaceUri().isEmpty() || value.contains("url(", Qt::CaseInsensitive)) return {};
                if (key == "id") group.id = value;
                out.writeAttribute(key, value);
            }
        }
        if ((name == "use" && !linked) || group.cost > maxCost) return {};
        stack.append(group);
    }
    return xml.hasError() ? QByteArray() : result;
}

// Qt can accept an empty drawing. Never replace a cached cover with it.
bool visibleArtwork(const QImage &image)
{
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (qAlpha(image.pixel(x, y))) return true;
    return false;
}
}

QImage nfx::decodeEpubCover(QByteArray data, CoverFormat format)
{
    const bool svg = format == CoverFormat::Svg;
    if (svg) {
        data = standaloneSvg(data);
        if (data.isEmpty()) return {};
    } else if (!validCoverJpegEnvelope(data)) return {};
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, svg ? "svg" : "jpeg");
    reader.setAutoDetectImageFormat(false);
    const QSize size = reader.size();
    if (size.isEmpty() || size.width() > 4096 || size.height() > 4096
        || qint64(size.width()) * size.height() > 8 * 1024 * 1024) return {};
    auto image = reader.read();
    if (!svg || image.isNull() || !image.hasAlphaChannel()) return image;

    if (!visibleArtwork(image)) return {};
    // Nickel writes JPEGs. Put white behind the artwork in the same buffer.
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_DestinationOver);
    painter.fillRect(image.rect(), Qt::white);
    painter.end();
    return image;
}
