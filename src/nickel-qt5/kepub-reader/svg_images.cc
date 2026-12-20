#include "svg_images.h"
#include "detour.h"
#include <dlfcn.h>

extern "C" void *nh_dlhook(void *, const char *, void *);

namespace nfx {
namespace {
bool (*startsWith)(const QByteArray *, const char *);
uintptr_t imageCaller;

bool classifyImage(const QByteArray *type, const char *prefix)
{
    const uintptr_t caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) & ~uintptr_t(1);
    // Keep Nickel's ordinary resource delivery, including the original SVG
    // bytes and media type. Changing the header after wrapping is too late.
    if (useWebKitSvg(caller, imageCaller, *type, prefix)) return false;
    return startsWith(type, prefix);
}

bool install(void *handle)
{
    const char name[] = "_ZNK10QByteArray10startsWithEPKc";
    void *original = dlsym(handle, name);
    void *mediaType = dlsym(handle, "_ZNK10EPubParser20getManifestMediaTypeERK7QString");
    const auto memory = ModuleMemory::containing(mediaType);
    imageCaller = svgImageCaller(memory, reinterpret_cast<uintptr_t>(mediaType),
                                 reinterpret_cast<uintptr_t>(original));
    if (!imageCaller) return false;

    startsWith = reinterpret_cast<decltype(startsWith)>(original);
    void *replacement = reinterpret_cast<void *>(classifyImage);
    void *previous = nh_dlhook(handle, name, replacement);
    if (previous == original && callsSymbol(memory, imageCaller - 4,
                                             reinterpret_cast<uintptr_t>(replacement))) return true;
    if (previous && nh_dlhook(handle, name, previous) != replacement)
        ntf_patch_unsafe("SVG image hook rollback failed");
    return false;
}
}

bool installSvgImages()
{
    if (sizeof(void *) != 4) return false;
    void *handle = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    if (!handle) return false;
    const bool active = install(handle);
    dlclose(handle);
    return active;
}
}
