#include "frontlight.h"
#include "frontlight_call.h"
#include "compat/code_signature.h"
#include "config.h"
#include "util.h"
#include <QFile>
#include <dlfcn.h>
#include <link.h>
#include <sys/utsname.h>

extern "C" void *nh_dlhook(void *, const char *, void *);

namespace {
// From the entry of WhiteFrontLightChannel::setValue through the store
// of the logical level. Verify the file handle, request, argument, error
// branch and cache update together. Only the six resolved calls can move.
constexpr nfx::CodeReference calls[] = {
    {0x4a, "_ZNK9QIODevice6isOpenEv"},
    {0x58, "_ZN5QFile4openE6QFlagsIN13QIODeviceBase12OpenModeFlagEE"},
    {0x62, "_ZNK11QFileDevice6handleEv"},
    {0x6a, "fcntl"},
    {0x70, "_ZNK11QFileDevice6handleEv"},
    {0x78, "ioctl"},
};
constexpr nfx::CodeSignature channel {
    0xb0, 0, 0, "058ead04c7965f44476fad525a6a2f264d6e4a8156567ac2d8ff321f8e81014e",
    calls, sizeof calls / sizeof calls[0], nullptr, 0
};

uintptr_t resolve(const char *symbol)
{
    return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, symbol));
}

uintptr_t commandReturn(void *handle)
{
    link_map *map = nullptr;
    if (dlinfo(handle, RTLD_DI_LINKMAP, &map) != 0 || !map) return 0;
    const auto memory = nfx::ModuleMemory::containing(map->l_ld);
    const auto entry = resolve("_ZN22WhiteFrontLightChannel8setValueEiPb");
    if (!(entry & 1) || !nfx::matchesCode(memory, entry - 1, channel, resolve)) return 0;
    return entry + 0x7c; // BLX sets bit zero of LR for the return to Thumb.
}
}

bool nfx_initialize_frontlight()
{
    if (!ntf_global_config_bool("nf_enabled", true) || !ntf_global_config_bool("nf_p365_frontlight", true)) {
        NTF_LOG("P365 frontlight disabled by configuration.");
        return true;
    }
    QFile version(QStringLiteral("/mnt/onboard/.kobo/version"));
    if (!version.open(QIODevice::ReadOnly) || !nfx6::isP365(qgetenv("PRODUCT"), version.readLine(512))) {
        NTF_LOG("P365 frontlight inactive. No matching Kobo hardware ID.");
        return true;
    }
    utsname kernel{};
    if (uname(&kernel) != 0 || !nfx6::affectedKernel(kernel.version)) {
        NTF_LOG("P365 frontlight inactive. Unrecognized kernel: %s", kernel.version);
        return true;
    }
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    const auto caller = handle ? commandReturn(handle) : 0;
    bool safe = true;
    bool active = false;
    void *target = caller ? dlsym(RTLD_DEFAULT, "ioctl") : nullptr;
    if (target) {
        // Publish the checked target before NickelHook switches the import.
        // Leave an existing interposer alone if the target has changed.
        nfx_light_call = {caller, target};
        void *hook = reinterpret_cast<void *>(nfx_light_ioctl);
        void *old = nh_dlhook(handle, "ioctl", hook);
        active = old == target;
        if (old && !active) safe = nh_dlhook(handle, "ioctl", old) == hook;
    }
    if (handle) dlclose(handle);
    NTF_LOG("P365 frontlight %s. Kernel: %s", active ? "active" :
        safe ? "inactive (unverified command)" : "rollback failed", kernel.version);
    return safe;
}
