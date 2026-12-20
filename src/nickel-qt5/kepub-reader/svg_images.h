#pragma once
#include "../../common/compat/code_signature.h"

namespace nfx {
bool installSvgImages();

// EpubNetworkReply has no exported entry point. Match its manifest lookup,
// the image/ test and the saved result that selects Kobo's image handler.
// Return the instruction after startsWith, so other callers keep Qt's result.
inline uintptr_t svgImageCaller(const ModuleMemory &memory, uintptr_t mediaType, uintptr_t startsWith)
{
    if (!mediaType || !startsWith || !memory.contains(mediaType & ~uintptr_t(1), 2, Read | Execute))
        return 0;

    // Thumb: pass the path and parser, save the QByteArray address at r7+24.
    const uint16_t setup[] = {0x465a, 0x4618, 0xf8d9, 0x101c, 0x461c, 0x61bb};
    const uint16_t prefix[] = {0xf8df, 0x1b6c, 0x4620, 0x4479};
    // Save the result at r7+36 and branch to the common path on false.
    const uint16_t decision[] = {0x6278, 0x2800, 0xf000, 0x80a4};
    const uint16_t common[] = {0xf8df, 0x1a18, 0x2300, 0xf107, 0x0440, 0x9301, 0x9300,
                               0x4620, 0x4479, 0x465a, 0x3114};
    // Reload r7+36 and skip the kimg availability check on zero.
    const uint16_t use[] = {0x6a7b, 0xb133, 0xf8df, 0x35d4, 0x447b, 0x7b1b, 0x2b00, 0xf040, 0x8428};
    uintptr_t result = 0;
    for (const auto &range : memory.ranges) {
        if (!range.begin || range.access != (Read | Execute)) continue;
        uintptr_t pos = range.begin;
        while (pos < range.end) {
            const auto match = reinterpret_cast<uintptr_t>(memmem(
                reinterpret_cast<const void *>(pos), range.end - pos, setup, sizeof setup));
            if (!match) break;
            pos = match + 1;
            if ((match & 3) != 2 || range.end - match < 28 + 0xb62 + sizeof(int32_t)) continue;
            const uintptr_t caller = match + 28;
            if (std::memcmp(reinterpret_cast<const void *>(match + 16), prefix, sizeof prefix)
                || std::memcmp(reinterpret_cast<const void *>(caller), decision, sizeof decision)
                || std::memcmp(reinterpret_cast<const void *>(caller + 0x150), common, sizeof common)
                || std::memcmp(reinterpret_cast<const void *>(caller + 0x5cc), use, sizeof use)
                || !callsSymbol(memory, match + 12, mediaType)
                || !callsSymbol(memory, caller - 4, startsWith)) continue;

            // ldr.w r1,[pc,#0xb6c] followed by add r1,pc at caller - 6.
            int32_t offset;
            uintptr_t string;
            if (!memory.read(caller + 0xb62, offset) || !addOffset(caller - 2, offset, string)
                || !memory.contains(string, sizeof "image/")
                || std::memcmp(reinterpret_cast<const void *>(string), "image/", sizeof "image/")) continue;
            if (result) return 0;
            result = caller;
        }
    }
    return result;
}

inline bool useWebKitSvg(uintptr_t caller, uintptr_t verified, const QByteArray &type, const char *prefix)
{
    return verified && caller == verified && type.size() == int(sizeof "image/svg+xml" - 1)
        && !std::memcmp(type.constData(), "image/svg+xml", sizeof "image/svg+xml" - 1)
        && prefix && !std::strcmp(prefix, "image/");
}
}
