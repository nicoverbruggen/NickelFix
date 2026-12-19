#pragma once
#include "../../common/compat/memory.h"

namespace nfx {
// Match the selector's local Thumb loads. Every instruction, literal and GOT
// slot must be readable in this module; the selected boolean must be writable
// data in this module. Reject missing, ambiguous or changed matches without
// dereferencing a guessed address. No firmware version or library hash is used.
inline unsigned char *findShaperSelector(const ModuleMemory &memory, uintptr_t fn)
{
    if (!memory.contains(fn, 0x610, Read | Execute)) return nullptr;
    auto halfword = [&](uintptr_t at) { uint16_t value = 0; memory.read(at, value); return value; };
    auto literal = [&](uintptr_t at, uint32_t &value) {
        uintptr_t address;
        return addOffset((at + 4) & ~uintptr_t(3), (halfword(at) & 255) * 4, address)
            && memory.read(address, value);
    };
    // The inspected prologue establishes r7 and saves the GOT at r7+44.
    // Check the entire sequence, including the interleaved load that leaves r3
    // intact. A nearby ADD-PC alone does not prove which base the selector uses.
    const uint16_t prefix[] = {0xe92d, 0x4ff0, 0x4680, 0xed2d, 0x8b02,
        0xb0a7, 0xaf04, 0x6f05, 0x460c};
    for (unsigned i = 0; i < sizeof(prefix) / sizeof(*prefix); ++i)
        if (halfword(fn + i * 2) != prefix[i]) return nullptr;
    if ((halfword(fn + 18) & 0xff00) != 0x4b00
        || halfword(fn + 20) != 0x6828 || halfword(fn + 22) != 0x447b
        || halfword(fn + 24) != 0x62fb) return nullptr;
    uint32_t gotOffset;
    uintptr_t got;
    if (!literal(fn + 18, gotOffset) || !addOffset(fn + 26, int32_t(gotOffset), got)
        || !got || got != memory.got) return nullptr;
    unsigned char *result = nullptr;
    unsigned matches = 0;
    for (unsigned i = 26; i < 0x600;) {
        const uint16_t instruction = halfword(fn + i);
        // Decode Thumb instruction widths so the second half of a wide
        // instruction cannot masquerade as a literal load.
        const bool wide = (instruction & 0xf800) >= 0xe800;
        if ((instruction & 0xff00) == 0x4b00
            && halfword(fn + i + 2) == 0x6afa
            && halfword(fn + i + 4) == 0x58d3
            && halfword(fn + i + 6) == 0x781b
            && halfword(fn + i + 8) == 0x9502
            && halfword(fn + i + 10) == 0x2b00
            && (halfword(fn + i + 12) & 0xfbc0) == 0xf000
            && (halfword(fn + i + 14) & 0xd000) == 0x8000) {
            uint32_t offset, pointer;
            uintptr_t slot;
            if (!literal(fn + i, offset) || !addOffset(got, int32_t(offset), slot)
                || !memory.read(slot, pointer) || !memory.contains(pointer, 1, Read | Write)
                || memory.contains(pointer, 1, Execute)) return nullptr;
            unsigned char value;
            if (!memory.read(pointer, value) || value > 1) return nullptr;
            result = reinterpret_cast<unsigned char *>(uintptr_t(pointer));
            ++matches;
        }
        i += wide ? 4 : 2;
    }
    return matches == 1 ? result : nullptr;
}
}
