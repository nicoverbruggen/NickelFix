#include "../src/common/covers/epub.h"
#include "../src/common/covers/clear.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>
#include <cstdlib>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::abort(); } } while (0)

static void checkIndex()
{
    // Only the directory dimensions are read here. libzip validates the entries.
    const auto accepts = [](QByteArray data) {
        QBuffer file(&data);
        CHECK(file.open(QIODevice::ReadOnly));
        return nfx::boundedZipIndex(file);
    };
    const auto end = QByteArray::fromHex("504b0506 0000 0000 0100 0100 40000000 20000000 0000");
    const QByteArray valid = QByteArray(96, 'x') + end;
    CHECK(accepts(valid));
    CHECK(accepts(valid.left(116) + QByteArray::fromHex("0300") + "abc"));
    CHECK(!accepts(valid + "abc"));
    CHECK(!accepts(valid.left(115)));
    CHECK(!accepts(QByteArray(valid).replace(104, 4, QByteArray::fromHex("01400140"))));
    CHECK(!accepts(QByteArray(valid).replace(108, 4, QByteArray::fromHex("41000000"))));
    CHECK(!accepts(QByteArray(valid).replace(76, 4, QByteArray::fromHex("504b0607"))));
    CHECK(!accepts(QByteArray(4194337, 'x') + QByteArray(end).replace(12, 4, QByteArray::fromHex("01004000"))));
}

static void checkJpegEnvelope()
{
    const QByteArray jpeg = QByteArray::fromHex("ffd8 1234 ffd9");
    for (int n = 0; n <= 3; ++n)
        CHECK(nfx::validCoverJpegEnvelope(jpeg + QByteArray(n, '\0')));
    CHECK(!nfx::validCoverJpegEnvelope(jpeg + QByteArray(4, '\0')));
    CHECK(!nfx::validCoverJpegEnvelope(jpeg + QByteArray::fromHex("000100")));
    CHECK(!nfx::validCoverJpegEnvelope(jpeg.left(4) + QByteArray(2, '\0')));
    CHECK(!nfx::validCoverJpegEnvelope(jpeg.mid(2)));
    QByteArray large = jpeg;
    large.insert(2, QByteArray(4 * 1024 * 1024 - jpeg.size(), 'x'));
    CHECK(nfx::validCoverJpegEnvelope(large));
    CHECK(!nfx::validCoverJpegEnvelope(large + '\0'));
}

static void regenerateCache()
{
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    QDir root(tmp.path());
    CHECK(root.mkpath("images/0/255"));
    CHECK(root.mkpath("outside"));
    const QString cache = root.filePath("images");
    const QString leaf = cache + "/0/255/";
    const QString image = "file____mnt_onboard_Sample_epub - N3_FULL.parsed";
    const QString outside = root.filePath("outside/") + image;
    const auto create = [](const QString &path) {
        QFile file(path);
        CHECK(file.open(QIODevice::WriteOnly));
        CHECK(file.write("test") == 4);
    };
    const QStringList keep = {
        leaf + "file____mnt_onboard_Unknown_epub - N3_FULL.parsed",
        leaf + "file____mnt_onboard_Broken_epub - N3_FULL.parsed",
        leaf + "file____mnt_onboard_Broken_epub - N3_LIBRARY_GRID.parsed",
        leaf + "file____mnt_onboard_Shared_epub - N3_LIBRARY_GRID.parsed",
        leaf + "file____mnt_onboard_Wrong_epub - N3_FULL.parsed",
        outside, cache + "/" + image, leaf + "file____mnt_sd_Sample_epub - N3_FULL.parsed",
        leaf + "file____mnt_onboard_Sample_KEPUB_epub - N3_FULL.parsed",
        leaf + "file____mnt_onboard_Sample_pdf - N3_FULL.parsed",
        leaf + "store - N3_LIBRARY_FULL.parsed", leaf + image + ".bak"
    };
    const QStringList targets = {
        leaf + image, leaf + "file____mnt_onboard_Sample_epub - N3_LIBRARY_FULL.parsed",
        leaf + "file____mnt_onboard_Sample_epub - N3_LIBRARY_GRID.parsed"
    };
    for (const auto &path : keep + targets) create(path);
    const auto contents = [](const QString &path) {
        QFile file(path);
        CHECK(file.open(QIODevice::ReadOnly));
        return file.readAll();
    };
    const nfx::ThumbnailSet target{"file____mnt_onboard_Sample_epub", targets.first()};
    const QString book = "file:///mnt/onboard/Sample.epub";
    CHECK(nfx::eligibleEpub(target.id, book));
    CHECK(!nfx::eligibleEpub(target.id, QString()));
    CHECK(!nfx::eligibleEpub(target.id, "file:///mnt/onboard/Wrong.kepub.epub"));
    CHECK(!nfx::eligibleEpub("file____mnt_onboard_Book_KEPUB_epub", book));
    CHECK(!nfx::eligibleEpub("file____mnt_onboard_/../Sample_epub", book));
    CHECK(!nfx::eligibleEpub("file____mnt_sd_Sample_epub", book));

    const QString temp = cache + "/1/2/";
    const nfx::ThumbnailSet staging{"temp", temp + "temp - N3_FULL.parsed"};
    const QByteArray complete("\xff\xd8" "data" "\xff\xd9");
    const auto generate = [&] {
        for (auto path : targets) {
            QFile file(path.replace(leaf + target.id, temp + "temp"));
            CHECK(file.open(QIODevice::WriteOnly));
            CHECK(file.write(complete) == complete.size());
        }
        return true;
    };
    // A partial write or cancellation must leave all old sizes in place.
    CHECK(!nfx::replaceThumbnails(cache, target, staging, [&] {
        generate();
        create(staging.fullPath);
        return true;
    }));
    CHECK(!nfx::replaceThumbnails(cache, target, staging, [&] { generate(); return false; }));
    CHECK(!QDir(temp).exists());
    for (const auto &path : targets) CHECK(contents(path) == "test");
    CHECK(QFile::remove(targets.last()));
    CHECK(nfx::replaceThumbnails(cache, target, staging, generate));
    for (const auto &path : targets) CHECK(contents(path) == complete);
    CHECK(!QDir(temp).exists());

    const auto unexpected = [] { CHECK(false); return false; };
    CHECK(QFile::link(root.filePath("outside"), cache + "/0/1"));
    CHECK(!nfx::replaceThumbnails(cache, {target.id, cache + "/0/1/" + image}, staging, unexpected));
    CHECK(!nfx::replaceThumbnails(cache, {target.id, cache + "/0/../" + image}, staging, unexpected));
    CHECK(!nfx::replaceThumbnails(cache, {target.id, outside}, staging, unexpected));
    CHECK(QFile::remove(targets.first()));
    CHECK(QFile::link(outside, targets.first()));
    CHECK(!nfx::replaceThumbnails(cache, target, staging, unexpected));
    CHECK(QFileInfo(targets.first()).isSymLink());
    for (const auto &path : keep) CHECK(contents(path) == "test");
}

int main()
{
    checkIndex();
    checkJpegEnvelope();
    regenerateCache();
    CHECK(nfx::isSideloadedEpub("file:///mnt/onboard/Books/Sample.EPUB"));
    CHECK(!nfx::isSideloadedEpub("file:///mnt/onboard/Sample.KEPUB.epub"));
    CHECK(!nfx::isSideloadedEpub("file:///mnt/sd/Sample.epub"));
    CHECK(!nfx::isSideloadedEpub("file:///mnt/onboard/Sample.pdf"));
    CHECK(!nfx::isSideloadedEpub("store.epub"));
    const QByteArray container = R"(<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
        <rootfiles><rootfile full-path="books/book.opf"/></rootfiles></container>)";
    CHECK(nfx::epubPackageName(container) == "books/book.opf");
    CHECK(nfx::epubPackageName(QByteArray(container).replace("books/", "../")).isEmpty());
    CHECK(nfx::epubPackageName(QByteArray(container).replace("</rootfiles>", "<rootfile full-path='other'/></rootfiles>")).isEmpty());

    const QByteArray package = R"(<package xmlns="http://www.idpf.org/2007/opf">
        <metadata><meta name="cover" content="art"/></metadata>
        <manifest>
            <item id="title" href="title.xhtml" media-type="application/xhtml+xml"/>
            <item id="art" href="images/front.jpg" media-type="image/jpeg" properties="other  cover-image"/>
        </manifest>
        <spine><itemref idref="title"/></spine>
    </package>)";
    CHECK(nfx::epubCoverName(package) == "images/front.jpg");
    CHECK(nfx::epubCoverName(QByteArray(package).replace("name=\"cover\"", "name=\"other\"")) == "images/front.jpg");
    const auto conflict = QByteArray(package).replace("content=\"art\"", "content=\"other\"");
    const QByteArray other = "<item id='other' href='other.jpg' media-type='image/jpeg'/>";
    for (const int pos : {conflict.indexOf("<item "), conflict.indexOf("</manifest>")})
        CHECK(nfx::epubCoverName(QByteArray(conflict).insert(pos, other)).isEmpty());
    const auto legacy = QByteArray(package).replace(" properties=\"other  cover-image\"", "");
    CHECK(nfx::epubCoverName(legacy) == "images/front.jpg");
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("name=\"cover\"", "name=\"other\"")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("content=\"art\"", "content=\"missing\"")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("</metadata>", "<meta name='cover' content='art'/></metadata>")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("</manifest>", "<item id='art' href='other.jpg' media-type='image/jpeg'/></manifest>")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("image/jpeg", "image/png")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(legacy).replace("images/", "../")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(package).replace("content=\"art\"", "content=\"unknown\"")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(package).replace("image/jpeg", "image/svg+xml")).isEmpty());
    CHECK(nfx::epubCoverName(QByteArray(package).replace("</manifest>",
        "<item id='two' href='other.jpg' media-type='image/jpeg' properties='cover-image'/></manifest>")).isEmpty());
    for (const char *prefix : {"../", "/", "https://", "file://", "%2e%2e/", "dir/../"})
        CHECK(nfx::epubCoverName(QByteArray(package).replace("images/", prefix)).isEmpty());
    CHECK(nfx::epubCoverName(package.left(package.size() - 2)).isEmpty());
    CHECK(nfx::epubCoverName("<!DOCTYPE package>" + package).isEmpty());
}
