#include <QDir>
#include "covers/bridge.h"
#include "mod_manifest.h"
#include <NickelHook.h>
#include "config.h"
#include "reader/reader.h"
#include "frontlight.h"
#include "util.h"
#include "power/standby.h"
#include <unistd.h>

extern "C" const char *const ntf_default_config = "# NickelFix6 settings.\nnf_enabled:1\nnf_p365_frontlight:1\nnf_epub_cover:1\nnf_cover_persist:1\nnf_cover_fallback:1\nnf_reader_weight:1\nnf_no_hinting:1\nntf_dropcap_fix:1\nnf_advanced_font_preview:1\nnf_font_menu_preview:1\nntf_log:0\n";
extern "C" const ntf_config_key_t ntf_config_keys[] = {
    { "ntf_dropcap_fix", "1", "correct inflated first-line spacing from inline drop caps" },
    { "nf_no_hinting", "1", "disable font hinting in WebEngine" },
    { "nf_reader_weight", "1", "reader CSS stroke weight" },
    { "nf_advanced_font_preview", "1", "preview the corrected weight when the reader weight fix is active" },
    { "nf_font_menu_preview", "1", "register reader fonts while drawing font menu previews" },
    { "nf_epub_cover", "1", "use the declared JPEG cover for sideloaded EPUBs" },
    { "nf_cover_persist", "1", "save downloaded library grid thumbnails" },
    { "nf_cover_fallback", "1", "retain the previous cover when its replacement is unavailable" },
    { "nf_p365_frontlight", "1", "keep the P365 frontlight steady at maximum brightness" },
    { "nf_enabled", "1", "enable NickelFix" },
    { "ntf_log", "0", "verbose logging" },
    { nullptr, nullptr, nullptr }
};
static int initialize() {
    ntf_global_config_get("");
    if (!nfx::writeManifest(NTF_CONFIG_DIR, "/usr/local/Kobo/libnickelfix.so.failsafe", NH_VERSION))
        NTF_LOG("Cannot update mod.manifest for NickelModManager.");
    if (!nfx_initialize_covers()) return -1;
    if (!nfx_initialize_frontlight()) return -1;
    nfx_initialize_reader();
    if (ntf_global_config_bool("nf_enabled", true)) nfx::setupStandbyTiming();
    NTF_LOG("NickelFix6 %s loaded.", NH_VERSION);
    return 0;
}
static bool uninstall() {
    const char *files[] = { "doc", "config", "uninstall", "uninstall-now", "nickel-fix.log", "nickel-fix.log.old", "reader-weight-restart-pending", "standby-trial" };
    bool ok = nfx_remove_cover_cache();
    ok = nfx::removeManifest(NTF_CONFIG_DIR) && ok;
    ntf_log_flush();
    for (const char *file : files) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s", NTF_CONFIG_DIR, file);
        if (access(path, F_OK) == 0) ok = nh_delete_file(path) && ok;
    }
    return nh_delete_dir(NTF_CONFIG_DIR) && ok;
}
static nh_info info = { .name = "NickelFix6", .desc = "Compatibility-checked fixes for Nickel 6.x.",
    .uninstall_flag = NTF_CONFIG_DIR "/uninstall-now", .uninstall_xflag = NTF_CONFIG_DIR "/uninstall", .failsafe_delay = 3 };
static nh_dlsym symbols[] = {
    { .name = "_ZN11FontManager14sharedInstanceEv", .out = nh_symoutptr(nfx_font_manager), .optional = true },
    { .name = "_ZN11FontManager22filenamesForFontFamilyERK7QStringS2_", .out = nh_symoutptr(nfx_font_files), .optional = true },
    {}
};
static nh_hook hooks[] = {
    { .sym = "FcPatternGetBool", .sym_new = "nfx_fc_bool", .lib = "libQt6WebEngineCore.so.6",
      .out = nh_symoutptr(nfx_native_fc_bool), .desc = "disable WebEngine font hinting", .optional = true },
    { .sym = "FcPatternGetInteger", .sym_new = "nfx_fc_integer", .lib = "libQt6WebEngineCore.so.6",
      .out = nh_symoutptr(nfx_native_fc_integer), .desc = "select unhinted WebEngine text", .optional = true },
    { .sym = "_ZN15ReadingSettings14hashedSettingsER15ContentSettings", .sym_new = "nfx_settings_hash", .lib = "libnickel.so.1.0.0",
      .out = nh_symoutptr(nfx_native_settings_hash), .desc = "separate corrected reader pages from stock caches", .optional = true },
    { .sym = "_ZN9QIODevice7readAllEv", .sym_new = "nfx_reader_read_all", .lib = "libnickel.so.1.0.0",
      .out = nh_symoutptr(nfx_native_read_all), .desc = "validated reader weight resources", .optional = true },
    { .sym = "_ZN12MenuFontItem13getFontPixmapERK7QStringS2_", .sym_new = "nfx_font_preview", .lib = "libnickel.so.1.0.0",
      .out = nh_symoutptr(nfx_native_font_preview), .desc = "register fonts for menu previews", .optional = true },
    { .sym = "_ZN12MenuFontItem13getFontPixmapERK7QStringS2_i", .sym_new = "nfx_font_preview_sized", .lib = "libnickel.so.1.0.0",
      .out = nh_symoutptr(nfx_native_font_preview_sized), .desc = "register fonts for sized menu previews", .optional = true },
    {}
};
NickelHook(.init = initialize, .info = &info, .hook = hooks, .dlsym = symbols, .uninstall = uninstall)
