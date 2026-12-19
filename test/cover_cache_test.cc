#include "../src/common/covers/cache.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <cstdio>
#include <cstdlib>
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::abort(); } } while (0)
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    const QString root = tmp.path() + "/fallback";
    const QString source = tmp.path() + "/old.png";
    const QString role = "N3_LIBRARY_FULL";
    QImage old(40, 60, QImage::Format_RGB32);
    old.fill(Qt::red);
    CHECK(old.save(source, "PNG"));
    nfx::CoverCache cache(root);
    CHECK(cache.fallback("account", "book", role).isNull());
    CHECK(cache.preserve("account", "book", role, source));
    CHECK(cache.fallback("account", "book", role).pixel(0, 0) == old.pixel(0, 0));
    // Missing B and then C must not replace the last usable A.
    CHECK(!cache.preserve("account", "book", role, tmp.path() + "/missing-B"));
    QFile corrupt(tmp.path() + "/corrupt-C");
    CHECK(corrupt.open(QIODevice::WriteOnly));
    corrupt.write("invalid image");
    corrupt.close();
    CHECK(!cache.preserve("account", "book", role, corrupt.fileName()));
    CHECK(QFile::remove(source));
    nfx::CoverCache restarted(root);
    CHECK(restarted.fallback("account", "book", role).pixel(0, 0) == old.pixel(0, 0));
    CHECK(restarted.fallback("other-account", "book", role).isNull());
    CHECK(restarted.fallback("account", "other-book", role).isNull());
    CHECK(restarted.fallback("account", "book", "../../escape").isNull());
    QImage replacement(40, 60, QImage::Format_RGB32);
    replacement.fill(Qt::blue);
    CHECK(replacement.save(source, "PNG"));
    CHECK(restarted.preserve("account", "book", role, source));
    CHECK(restarted.fallback("account", "book", role).pixel(0, 0) == replacement.pixel(0, 0));
    // Eviction is bounded and never changes the stock source file.
    const qint64 fileSize = QFileInfo(source).size();
    nfx::CoverCache bounded(tmp.path() + "/bounded", fileSize);
    CHECK(bounded.preserve("account", "one", role, source));
    CHECK(bounded.preserve("account", "two", role, source));
    CHECK(bounded.fallback("account", "one", role).isNull());
    CHECK(!bounded.fallback("account", "two", role).isNull());
    CHECK(QFile::remove(bounded.filename("account", "two", role)));
    CHECK(bounded.preserve("account", "three", role, source));
    CHECK(!bounded.fallback("account", "three", role).isNull());
    CHECK(QFileInfo(source).exists());
    CHECK(!bounded.preserve("", "two", role, source));
    CHECK(!bounded.preserve("account", "", role, source));
    // Invalid dimensions and symlinks cannot replace an existing fallback.
    QImage oversized(4097, 1, QImage::Format_RGB32);
    oversized.fill(Qt::green);
    const QString oversizedPath = tmp.path() + "/oversized.png";
    CHECK(oversized.save(oversizedPath, "PNG"));
    CHECK(!restarted.preserve("account", "book", role, oversizedPath));
    CHECK(restarted.fallback("account", "book", role).pixel(0, 0) == replacement.pixel(0, 0));
    const QString sourceLink = tmp.path() + "/source-link";
    CHECK(QFile::link(source, sourceLink));
    CHECK(!restarted.preserve("account", "book", role, sourceLink));
    const QString targetLink = restarted.filename("account", "linked-book", role);
    CHECK(QDir().mkpath(QFileInfo(targetLink).absolutePath()));
    CHECK(QFile::link(source, targetLink));
    CHECK(!restarted.preserve("account", "linked-book", role, source));
    CHECK(QFileInfo(targetLink).isSymLink());
    nfx::CoverCache noSpace(root, 1);
    CHECK(!noSpace.preserve("account", "book", role, source));
    CHECK(restarted.fallback("account", "book", role).pixel(0, 0) == replacement.pixel(0, 0));
    std::puts("cover cache checks passed");
}
