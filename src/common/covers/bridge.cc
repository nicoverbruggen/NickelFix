#include "bridge.h"
#include "cache.h"
#include "epub.h"
#include "clear.h"
#include "config.h"
#include "util.h"
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QThread>
#include <QVector>
#include <QUuid>
#include <QVariant>
#include <sys/statvfs.h>
#include <dlfcn.h>
#include <link.h>
#include <cstdint>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include "../../nickel-qt5/covers/signatures.h"
#include "../../nickel-qt5/kepub-reader/detour.h"
#else
#include "../../nickel-qt6/covers/signatures.h"
#endif

extern "C" void *nh_dlhook(void *, const char *, void *);
NfxParseMetadata nfx_native_parse_metadata;
NfxRetrieveCover nfx_native_retrieve_cover;
namespace {
bool enabled;
QString (*imageId)(const void *);
QString (*accountId)(const void *);
QString (*bookId5)(const void *);
QString (*bookId6)(const void *, const QString &);
const void *(*currentDevice)();
QString (*imagePath)(const void *, const void *, const QString &);
nfx::CoverCache &cache()
{
    // Process lifetime avoids destructing shared state while Nickel's sync
    // workers finish during shutdown. There is no mod-owned thread.
    static auto *value = new nfx::CoverCache(QStringLiteral(NTF_CONFIG_DIR "/covers"));
    return *value;
}
QString bookId(const void *volume)
{
    return bookId5 ? bookId5(volume) : bookId6(volume, QString());
}
struct CoverMatcher {
    nfx::ModuleMemory memory;
    CoverMatcher()
    {
        // A missing filename helper must not disable EPUBs or rescans.
        void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
        if (!handle) return;
        link_map *map = nullptr;
        if (dlinfo(handle, RTLD_DI_LINKMAP, &map) == 0 && map)
            memory = nfx::ModuleMemory::containing(map->l_ld);
        dlclose(handle);
    }

    bool operator()(const CoverSignature &signature, size_t offset = 0) const
    {
        const auto resolve = [](const char *name) {
            return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, name));
        };
        const uintptr_t entry = resolve(signature.symbol);
        if (!(entry & 1) || offset > UINTPTR_MAX - entry) return false;
        for (auto *variant = &signature; variant; variant = variant->alternate) {
            if (nfx::matchesCode(memory, entry - 1 + offset, variant->code, resolve, variant->block))
                return true;
        }
        return false;
    }
};

template<size_t N>
const char *unmatched(const CoverMatcher &matches, const CoverSignature (&signatures)[N])
{
    for (const auto &signature : signatures)
        if (!matches(signature)) return signature.symbol;
    return nullptr;
}

// ImageWorker calls imageReady from the image-provider thread with the decoded
// response, current image ID and requested role. The sync thumbnail worker also
// emits this signal. Only accept the call from the verified on-demand method.
using ImageReady = void (*)(void *, const QImage &, const QString &, const QString &);
ImageReady nativeImageReady;
uintptr_t provideImageAddress;
unsigned gridWorkerLength;
using GenerateGrid = void (*)(const QImage &, const void *, const void *, const QVector<QString> &);
GenerateGrid generateGrid;
QString (*gridPath)(const void *, const void *, const QString &);
using Setter = void (*)(void *, const QVariant &);
Setter setId, setImageId;

bool initializeRegeneration(const CoverMatcher &matches)
{
    if (matches(coverCode::imageId))
        imageId = reinterpret_cast<decltype(imageId)>(dlsym(RTLD_DEFAULT, coverCode::imageId.symbol));
    if (!matches(coverCode::device) || !matches(coverCode::setId) || !matches(coverCode::setImageId)
        || !matches(gridPathSignature) || !matches(gridGeneratorSignature)) return false;
    setId = reinterpret_cast<Setter>(dlsym(RTLD_DEFAULT, coverCode::setId.symbol));
    setImageId = reinterpret_cast<Setter>(dlsym(RTLD_DEFAULT, coverCode::setImageId.symbol));
    currentDevice = reinterpret_cast<decltype(currentDevice)>(dlsym(RTLD_DEFAULT, coverCode::device.symbol));
    gridPath = reinterpret_cast<decltype(gridPath)>(dlsym(RTLD_DEFAULT, gridPathSignature.symbol));
    generateGrid = reinterpret_cast<GenerateGrid>(dlsym(RTLD_DEFAULT, gridGeneratorSignature.symbol));
    return setId && setImageId && currentDevice && gridPath && generateGrid;
}

void onImageReady(void *worker, const QImage &image, const QString &id, const QString &role)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    nativeImageReady(worker, image, id, role);
    if (caller - provideImageAddress >= gridWorkerLength || (role != QStringLiteral("N3_LIBRARY_GRID") && role != QStringLiteral("N3_LIBRARY_FULL"))
        || image.isNull() || QUuid(id).isNull() || !QCoreApplication::instance()
        || QThread::currentThread() == QCoreApplication::instance()->thread()) return;

    // These are the same embedded references passed to the native image
    // cache by the checked ImageWorker::provideImage body, before done().
    const char *device = static_cast<const char *>(worker) + 8;
    const char *volume = static_cast<const char *>(worker) + gridVolumeOffset;
    const QString path = gridPath(device, volume, role);
    if (!path.startsWith(QStringLiteral("/mnt/onboard/.kobo-images/")) || QFileInfo::exists(path)) return;
    struct statvfs space;
    if (statvfs("/mnt/onboard", &space) != 0 || quint64(space.f_bavail) * space.f_frsize < 32 * 1024 * 1024) return;
    generateGrid(image, device, volume, QVector<QString>{role});
}

using GenerateThumbnails = uint32_t (*)(const QImage &, const void *, const void *);
GenerateThumbnails nativeThumbnails;
QObject *(*sharedImageCache)();
void (*purgeImages)(QObject *);
uintptr_t coverWorkerReturn;
const void *(*viewVolume)(const void *);

uint32_t generateThumbnails(const QImage &page, const void *device, const void *volume)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    QImage cover;
    if (caller == coverWorkerReturn && QCoreApplication::instance()
        && QThread::currentThread() != QCoreApplication::instance()->thread()) {
        cover = nfx::epubCover(bookId(volume));
    }
    return nativeThumbnails(cover.isNull() ? page : cover, device, volume);
}

bool initializeEpubCovers(const CoverMatcher &matches, bool &active)
{
    const bool compatible = matches(coverCode::bookId) && matches(coverCode::workerSite, coverCode::workerSiteOffset);
    if (!compatible || !matches(coverCode::thumbnails) || !nfx::resolveEpubZip()) {
        NTF_LOG("EPUB cover selection inactive. Missing or incompatible cover functions.");
        return true;
    }
    const char *symbol = coverCode::thumbnails.symbol;
    void *writer = dlsym(RTLD_DEFAULT, symbol);
    const auto worker = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, coverCode::workerSite.symbol));
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    if (!handle) return true;
    nativeThumbnails = reinterpret_cast<GenerateThumbnails>(writer);
    coverWorkerReturn = (worker & ~uintptr_t(1)) + coverCode::workerReturnOffset;
    void *hook = reinterpret_cast<void *>(generateThumbnails);
    void *previous = nh_dlhook(handle, symbol, hook);
    bool safe = true;
    if (previous == writer) {
        NTF_LOG("EPUB cover selection active.");
        if (matches(coverCode::imageCache) && matches(coverCode::purgeImages)) {
            sharedImageCache = reinterpret_cast<decltype(sharedImageCache)>(dlsym(RTLD_DEFAULT, coverCode::imageCache.symbol));
            purgeImages = reinterpret_cast<decltype(purgeImages)>(dlsym(RTLD_DEFAULT, coverCode::purgeImages.symbol));
        }
        if (matches(coverCode::viewVolume))
            viewVolume = reinterpret_cast<decltype(viewVolume)>(dlsym(RTLD_DEFAULT, coverCode::viewVolume.symbol));
        active = true;
    }
    else if (previous) safe = nh_dlhook(handle, symbol, previous) == hook;
    dlclose(handle);
    return safe;
}

void initializeGridPersistence(const CoverMatcher &matches)
{
    if (!matches(gridWorkerSignature) || !matches(gridPathSignature) || !matches(gridGeneratorSignature)) return;
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    if (!handle) return;
    const char *signal = "_ZN11ImageWorker10imageReadyERK6QImageRK7QStringS5_";
    nativeImageReady = reinterpret_cast<ImageReady>(dlsym(handle, signal));
    provideImageAddress = reinterpret_cast<uintptr_t>(dlsym(handle, gridWorkerSignature.symbol)) & ~uintptr_t(1);
    gridPath = reinterpret_cast<decltype(gridPath)>(dlsym(handle, gridPathSignature.symbol));
    generateGrid = reinterpret_cast<GenerateGrid>(dlsym(handle, gridGeneratorSignature.symbol));
    if (nativeImageReady && provideImageAddress && gridPath && generateGrid) {
        void *previous = nh_dlhook(handle, signal, reinterpret_cast<void *>(onImageReady));
        if (previous == reinterpret_cast<void *>(nativeImageReady)) {
            gridWorkerLength = gridWorkerSignature.code.size;
            NTF_LOG("Grid cover persistence active.");
        } else if (previous) {
            // Even if restoration fails, forward to the previous mod and
            // leave the accepted caller range empty.
            nativeImageReady = reinterpret_cast<ImageReady>(previous);
            nh_dlhook(handle, signal, previous);
        }
    }
    dlclose(handle);
}
}
bool nfx::generateCover(const QString &book, const QByteArray &id, const QImage &cover,
                        const std::atomic<bool> &cancelled)
{
    // Let Qt construct and destroy Nickel's registered Volume. The writer
    // needs only its two IDs. Never change a live library object.
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QVariant volume(QMetaType::fromName("Volume"));
#else
    QVariant volume(QMetaType::type("Volume"), nullptr);
#endif
    const auto *device = currentDevice();
    if (!volume.isValid() || !device) return false;
    const QVector<QString> roles{QStringLiteral("N3_FULL"), QStringLiteral("N3_LIBRARY_FULL"),
                                 QStringLiteral("N3_LIBRARY_GRID")};
    setId(volume.data(), QVariant(book));
    setImageId(volume.data(), QVariant(QString::fromUtf8(id)));
    const ThumbnailSet target{id, gridPath(device, volume.constData(), roles.first())};
    // Nickel can reuse the previous decoded cover when two writes share an ID.
    const auto temporaryId = QStringLiteral("nickelfix_") + QUuid::createUuid().toString();
    setImageId(volume.data(), QVariant(temporaryId));
    const ThumbnailSet staging{temporaryId.toUtf8(), gridPath(device, volume.constData(), roles.first())};
    return replaceThumbnails(QStringLiteral("/mnt/onboard/.kobo-images"), target, staging, [&] {
        generateGrid(cover, device, volume.constData(), roles);
        return !cancelled.load();
    });
}

// Nickel uses a shared, locked in-memory cache. Removing files alone
// leaves the old images available when the library requests them again.
bool nfx::purgeMemoryImages()
{
    if (!sharedImageCache || !purgeImages) return false;
    auto *images = sharedImageCache();
    if (!images || !images->inherits("ImageCache")) return false;
    purgeImages(images);
    return true;
}

bool nfx::refreshCover(QObject *tile)
{
    if (!viewVolume || !tile->inherits("VolumePixmapView")) return false;
    const auto *volume = viewVolume(tile);
    if (!volume) return false;
    const QString id = bookId(volume);
    if (!isSideloadedEpub(id)) return true;
    // Nickel checks the ID again at delivery, in case the tile changed books.
    if (tile->inherits("ThreeBookVolumeView")) {
        // The preview checks the image ID and role. A null image invalidates
        // both pixmaps so the next paint requests the regenerated thumbnail.
        if (!imageId || tile->metaObject()->indexOfSlot("onImageReady(QImage,QString,QString)") < 0) return false;
        const QString key = imageId(volume);
        return !key.isEmpty() && QMetaObject::invokeMethod(tile, "onImageReady", Qt::QueuedConnection,
            Q_ARG(QImage, QImage()), Q_ARG(QString, key), Q_ARG(QString, QStringLiteral("N3_LIBRARY_FULL")));
    }
    return tile->metaObject()->indexOfSlot("onImageLoaded(QString)") >= 0
        && QMetaObject::invokeMethod(tile, "onImageLoaded", Qt::QueuedConnection, Q_ARG(QString, id));
}

bool nfx_initialize_covers()
{
    if (sizeof(void *) != 4 || !ntf_global_config_bool("nf_enabled", true)) return true;
    const CoverMatcher matches{};
    auto scanner = matches(coverCode::plugManager)
        ? reinterpret_cast<nfx::PlugManagerGetter>(dlsym(RTLD_DEFAULT, coverCode::plugManager.symbol)) : nullptr;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    bookId5 = reinterpret_cast<decltype(bookId5)>(dlsym(RTLD_DEFAULT, coverCode::bookId.symbol));
#else
    // Tolino shares the writer ABI but stores single files without the
    // Kobo thumbnail roles or bucket directories. Rescan is independent.
    const auto product = qgetenv("PRODUCT");
    if (product.isEmpty() || product.contains("Tolino")) {
        if (scanner) nfx::installBooksMenu(false, scanner);
        NTF_LOG("Kobo cover cache inactive for this product.");
        return true;
    }
    bookId6 = reinterpret_cast<decltype(bookId6)>(dlsym(RTLD_DEFAULT, coverCode::bookId.symbol));
#endif
    // The provider calls the same writer that the EPUB fix intercepts.
    // Check its original call targets before installing any cover hooks.
    const bool fallback = ntf_global_config_bool("nf_cover_fallback", true);
    const char *missing = fallback ? unmatched(matches, coverSignatures) : nullptr;
    bool covers = false;
    if (ntf_global_config_bool("nf_epub_cover", true) && !initializeEpubCovers(matches, covers)) {
        NTF_LOG("EPUB cover hook rollback failed.");
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        ntf_patch_unsafe("EPUB cover hook rollback failed");
#endif
        return false;
    }
    const bool regenerate = covers && initializeRegeneration(matches);
    if (covers && !regenerate) NTF_LOG("EPUB cover regeneration inactive. Incompatible writer functions.");
    if (regenerate || scanner) nfx::installBooksMenu(regenerate, scanner);
    if (ntf_global_config_bool("nf_cover_persist", true)) initializeGridPersistence(matches);
    if (!fallback) return true;
    if (missing) {
        NTF_LOG("Cover fallback inactive: unmatched function %s.", missing);
        return true;
    }
    imageId = reinterpret_cast<decltype(imageId)>(dlsym(RTLD_DEFAULT, "_ZNK7Content10getImageIdEv"));
    accountId = reinterpret_cast<decltype(accountId)>(dlsym(RTLD_DEFAULT, "_ZNK7Content9getUserIDEv"));
    currentDevice = reinterpret_cast<decltype(currentDevice)>(dlsym(RTLD_DEFAULT, "_ZN6Device16getCurrentDeviceEv"));
    imagePath = reinterpret_cast<decltype(imagePath)>(dlsym(RTLD_DEFAULT, "_ZN5Image11getFileNameERK6DeviceRK6VolumeRK7QString"));
    if (!imageId || !accountId || !(bookId5 || bookId6) || !currentDevice || !imagePath) return true;
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    if (!handle) return true;
    void *parse = dlsym(RTLD_DEFAULT, coverSignatures[0].symbol);
    void *retrieve = dlsym(RTLD_DEFAULT, coverSignatures[1].symbol);
    nfx_native_parse_metadata = reinterpret_cast<NfxParseMetadata>(parse);
    nfx_native_retrieve_cover = reinterpret_cast<NfxRetrieveCover>(retrieve);
    // Install only after all checks pass, so an unknown return ABI never enters
    // our forwarding wrapper. A previous mod's hook causes a full rollback.
    void *previousRetrieve = nh_dlhook(handle, coverSignatures[1].symbol, reinterpret_cast<void *>(nfx_retrieve_cover));
    if (previousRetrieve) nfx_native_retrieve_cover = reinterpret_cast<NfxRetrieveCover>(previousRetrieve);
    if (previousRetrieve != retrieve) {
        if (previousRetrieve) nh_dlhook(handle, coverSignatures[1].symbol, previousRetrieve);
        dlclose(handle);
        return true;
    }
    void *previousParse = nh_dlhook(handle, coverSignatures[0].symbol, reinterpret_cast<void *>(nfx_parse_metadata));
    if (previousParse) nfx_native_parse_metadata = reinterpret_cast<NfxParseMetadata>(previousParse);
    if (previousParse != parse) {
        if (previousParse) nh_dlhook(handle, coverSignatures[0].symbol, previousParse);
        nh_dlhook(handle, coverSignatures[1].symbol, previousRetrieve);
        dlclose(handle);
        return true;
    }
    enabled = true;
    dlclose(handle);
    NTF_LOG("Cover fallback active.");
    return true;
}
extern "C" void nfx_parse_metadata(void *result, bool ia, const void *oldVolume, const void *metadata, QString *a, QString *b)
{
    nfx_native_parse_metadata(result, ia, oldVolume, metadata, a, b);
    if (!enabled || !QCoreApplication::instance() || QThread::currentThread() == QCoreApplication::instance()->thread()) return;
    const QString oldId = imageId(oldVolume), newId = imageId(result);
    if (oldId.isEmpty() || newId.isEmpty() || oldId == newId) return;
    const QString book = bookId(oldVolume), account = accountId(oldVolume);
    if (book.isEmpty() || book.startsWith("file://") || book != bookId(result) || account != accountId(result)) return;
    // parseBookMetadata has returned the replacement but the caller has not
    // saved it yet. Preserve only valid old files. A -> missing B -> missing C
    // therefore retains A. Never put A at B's native filename: that would
    // satisfy Nickel's cache lookup and suppress the download of B.
    const void *device = currentDevice();
    if (!device) return;
    int preserved = 0;
    for (const QString &role : {QStringLiteral("N3_LIBRARY_FULL"), QStringLiteral("N3_LIBRARY_GRID"), QStringLiteral("N3_FULL")}) {
        const QString path = imagePath(device, oldVolume, role);
        const QFileInfo info(path);
        if (!path.startsWith("/mnt/onboard/.kobo-images/") || info.isSymLink()
            || !info.canonicalFilePath().startsWith("/mnt/onboard/.kobo-images/")) continue;
        if (cache().preserve(account, book, role, path)) ++preserved;
    }
    if (ntf_global_config_bool("ntf_log", false)) NTF_LOG("cover-transition old=%s new=%s preserved=%d", qPrintable(oldId), qPrintable(newId), preserved);
}
extern "C" QImage nfx_retrieve_cover(void *self, const void *device, const void *volume, const QString &role, void *internet, void *receiver)
{
    // The original must run first: it checks the current cover and schedules
    // its normal asynchronous download on a miss. Do not insert our fallback
    // into Nickel's image cache or change the book's current cover ID.
    QImage result = nfx_native_retrieve_cover(self, device, volume, role, internet, receiver);
    if (enabled && result.isNull()) result = cache().fallback(accountId(volume), bookId(volume), role);
    return result;
}

bool nfx_remove_cover_cache()
{
    const QString path = QStringLiteral(NTF_CONFIG_DIR "/covers");
    return QFileInfo(path).isSymLink() ? QFile::remove(path) : QDir(path).removeRecursively();
}
