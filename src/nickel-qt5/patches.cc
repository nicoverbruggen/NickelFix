#include "patches.h"
#include "input/tap_idle.h"
#include "sync/price_compat.h"
#include "kepub-reader/detour.h"
#include <dlfcn.h>
#include "kepub-reader/retired_typefix.h"
#include "sync/price_scope.h"
#include "config.h"
#include "util.h"
#include <cstring>
#include <link.h>
#include <unistd.h>

static bool enabled;
bool nfx_enabled() { return enabled; }

static bool libraryPresent(const char *library)
{
    struct Search { const char *name; bool present; } search{library, false};
    dl_iterate_phdr([](dl_phdr_info *info, size_t, void *opaque) -> int {
        const char *name = strrchr(info->dlpi_name, '/');
        name = name ? name + 1 : info->dlpi_name;
        auto *search = static_cast<Search *>(opaque);
        if (strcmp(name, search->name) != 0) return 0;
        search->present = true;
        return 1;
    }, &search);
    return search.present;
}

bool nfx_initialize()
{
    const char *retired[] = {
        "/usr/local/Kobo/imageformats/libnickeltypefix.so",
        "/usr/local/Kobo/imageformats/libnickeltypefix.so.failsafe",
        "/usr/local/Kobo/libnickeltypefix.so.failsafe"
    };
    for (const char *path : retired) {
        if (!nfx::removeRetiredTypefixMarker(path)) {
            NTF_LOG("Cannot retire %s safely. Install the full NickelFix4 KoboRoot.tgz package.", path);
            return false;
        }
    }
    if (libraryPresent("libnickeltypefix.so") || libraryPresent("libnickeltypefix.so.failsafe")) {
        NTF_LOG("NickelTypeFix is already loaded. Restart before activating NickelFix4.");
        return false;
    }
    ntf_global_config_get("");
    enabled = ntf_global_config_bool("nf_enabled", true);
    if (!enabled) return true;
    // Refuse coexistence rather than deleting another mod or layering patches.
    const char *conflicts[] = { "libnickelhintfix.so", "libnickeljustifyfix.so" };
    for (const char *name : conflicts) {
        char path[256];
        snprintf(path, sizeof path, "/usr/local/Kobo/imageformats/%s", name);
        bool installed = access(path, F_OK) == 0;
        strncat(path, ".failsafe", sizeof(path) - strlen(path) - 1);
        installed = installed || access(path, F_OK) == 0;
        snprintf(path, sizeof path, "/usr/local/Kobo/%s.failsafe", name);
        if (installed || access(path, F_OK) == 0) {
            NTF_LOG("Conflicting renderer mod %s: uninstall it before enabling NickelFix.", name);
            enabled = false;
            return false;
        }
    }
    if (ntf_global_config_bool("nf_usb_handoff", false)) {
        const bool active = nfx::installUsbHandoff(false);
        NTF_LOG("NickelFix4: USB handoff %s.", active ? "enabled" : "inactive");
    }
    nfx_skip_cleanup_prices = ntf_global_config_bool("nf_sync_prices", true)
        && nfx::priceCleanupCompatible();
    if (nfx_skip_cleanup_prices) {
        void *original = nullptr;
        const int result = ntf_detour_at(reinterpret_cast<void *>(nfx_native_get_price),
            reinterpret_cast<void *>(&nfx_get_price), &original, nullptr);
        nfx_skip_cleanup_prices = result == 0 && original;
        if (nfx_skip_cleanup_prices)
            nfx_native_get_price = reinterpret_cast<bool (*)(void *, void *)>(original);
    }
    if (ntf_global_config_bool("nf_tap_idle", true)) {
        const bool active = nfx::installTapIdle();
        NTF_LOG("NickelFix4: on-demand tap timer %s.", active ? "enabled" : "inactive");
    }
    const bool inlineIdle = !nfx::nativeWirelessIdlePredicate
        && ntf_global_config_bool("nf_wifi_idle", true) && nfx::installInlineIdle();
    NTF_LOG("NickelFix4: wishlist cleanup price suppression %s; Wi-Fi hook %s.",
            nfx_skip_cleanup_prices ? "enabled" : "inactive",
            nfx::nativeWirelessIdlePredicate ? "resolved" : inlineIdle ? "inline battery slot" : "unavailable");
    return true;
}
