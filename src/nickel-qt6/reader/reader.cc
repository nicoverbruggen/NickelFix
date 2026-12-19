#include "reader.h"
#include "assets.h"
#include "csm.h"
#include "cache_version.h"
#include "config.h"
#include "util.h"
#include <QFile>
#include <QFontDatabase>
#include <atomic>
#include <cstring>

QString (*nfx_native_settings_hash)(void *, void *);
QByteArray (*nfx_native_read_all)(QIODevice *);
QPixmap (*nfx_native_font_preview)(const QString &, const QString &);
QPixmap (*nfx_native_font_preview_sized)(void *, const QString &, const QString &, int);
void *(*nfx_font_manager)();
QFileInfoList (*nfx_font_files)(void *, const QString &, const QString &);
NfxFontconfigGet nfx_native_fc_bool;
NfxFontconfigGet nfx_native_fc_integer;
namespace {
std::atomic<bool> noHinting{false};
std::atomic<bool> weightReady{false};
std::atomic<bool> dropCapsReady{false};
bool menuReady;
QStringList fontPaths(const QString &family) {
    QStringList result;
    if (!nfx_font_manager || !nfx_font_files) return result;
    auto *manager = nfx_font_manager();
    if (!manager) return result;
    for (const auto &file : nfx_font_files(manager, family, QStringLiteral("*"))) result.append(file.filePath());
    return result;
}
}
void nfx_initialize_reader() {
    if (!ntf_global_config_bool("nf_enabled", true)) return;
    noHinting.store(nfx_native_fc_bool && nfx_native_fc_integer && nfx_native_settings_hash
        && ntf_global_config_bool("nf_no_hinting", true), std::memory_order_release);
    menuReady = ntf_global_config_bool("nf_font_menu_preview", true)
        && (nfx_native_font_preview || nfx_native_font_preview_sized) && nfx_font_manager && nfx_font_files;
    if (!nfx_native_read_all || !nfx_native_settings_hash) return;
    auto active = nfx6::supportedCorrections();
    if (!ntf_global_config_bool("nf_reader_weight", true)) active.removeAll(QStringLiteral("stroke-strength"));
    if (!ntf_global_config_bool("ntf_dropcap_fix", true)) active.removeAll(QStringLiteral("drop-caps"));
    if (active.isEmpty()) return;
    const bool weight = active.contains(QStringLiteral("stroke-strength"));
    const bool caps = active.contains(QStringLiteral("drop-caps"));
    active.append(QStringLiteral("version"));
    nfx6::activateCorrections(active);
    weightReady.store(weight, std::memory_order_release);
    dropCapsReady.store(caps, std::memory_order_release);
    if (caps) NTF_LOG("Reader drop-cap correction active.");
    if (weight) NTF_LOG("Reader weight: CSS stroke active.");
    if (weight && ntf_global_config_bool("nf_advanced_font_preview", true) && nfx_font_manager && nfx_font_files)
        nfx6::installCSMPreview(fontPaths);
}
extern "C" __attribute__((visibility("default"))) QByteArray nfx_reader_read_all(QIODevice *device) {
    auto result = nfx_native_read_all(device);
    if (weightReady.load(std::memory_order_acquire) || dropCapsReady.load(std::memory_order_acquire))
        if (auto *file = qobject_cast<QFile *>(device)) nfx6::rewrite(file->fileName(), result);
    return result;
}
extern "C" __attribute__((visibility("default"))) QPixmap nfx_font_preview(const QString &family, const QString &text) {
    if (!menuReady) return nfx_native_font_preview(family, text);
    nfx6::PreviewFonts registration(family, fontPaths);
    return nfx_native_font_preview(family, text);
}
extern "C" __attribute__((visibility("default"))) QPixmap nfx_font_preview_sized(void *item, const QString &family, const QString &text, int size) {
    if (!menuReady) return nfx_native_font_preview_sized(item, family, text, size);
    nfx6::PreviewFonts registration(family, fontPaths);
    return nfx_native_font_preview_sized(item, family, text, size);
}

extern "C" __attribute__((visibility("default"))) QString nfx_settings_hash(void *settings, void *content) {
    return nfx6::cacheSettingsHash(nfx_native_settings_hash(settings, content),
                                  weightReady.load(std::memory_order_acquire), noHinting.load(std::memory_order_acquire),
                                  dropCapsReady.load(std::memory_order_acquire));
}

// WebEngine reads Fontconfig preferences in Nickel and passes them to its
// renderers. Leave failed lookups and every other property to Fontconfig.
static int fontPreference(NfxFontconfigGet get, const _FcPattern *pattern, const char *name,
                          int index, int *value, const char *property, std::atomic_flag &reported) {
    const int result = get(pattern, name, index, value);
    if (result == 0 && value && name && std::strcmp(name, property) == 0
        && noHinting.load(std::memory_order_acquire)) {
        const int previous = *value;
        *value = 0; // FcFalse for hinting and FC_HINT_NONE for hintstyle.
        if (!reported.test_and_set(std::memory_order_relaxed))
            NTF_LOG("WebEngine %s: %d -> 0.", name, previous);
    }
    return result;
}
extern "C" __attribute__((visibility("default"))) int nfx_fc_bool(const _FcPattern *pattern,
        const char *name, int index, int *value) {
    static std::atomic_flag reported = ATOMIC_FLAG_INIT;
    return fontPreference(nfx_native_fc_bool, pattern, name, index, value, "hinting", reported);
}
extern "C" __attribute__((visibility("default"))) int nfx_fc_integer(const _FcPattern *pattern,
        const char *name, int index, int *value) {
    static std::atomic_flag reported = ATOMIC_FLAG_INIT;
    return fontPreference(nfx_native_fc_integer, pattern, name, index, value, "hintstyle", reported);
}
