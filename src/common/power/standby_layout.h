#pragma once
#include "../compat/code_signature.h"
#include "standby_timing.h"
#include <initializer_list>

namespace nfx {
struct StandbyLayout {
    unsigned interval, update, timer, deep;
    bool staticStorage;
    bool valid() const {
        // Only accept the ordered, non-overlapping ARM32 members established
        // by the constructor and their independent readers.
        return interval >= 16 && !(interval % 8) && update >= interval + 8
            && !(update % 8) && timer >= update + 16 && !(timer % 4)
            && deep >= timer + 4 && deep < 128;
    }
};

namespace standby_code {
// Offsets below are byte positions within short Thumb instruction sequences,
// never object offsets. Reject other compiler forms instead of guessing.
struct Target { const char *name; uintptr_t address; };
struct Method {
    const ModuleMemory &memory;
    uintptr_t begin;
    unsigned size;
    void (*report)(const char *, bool);
    bool valid() const {
        return (begin & 1) && memory.contains(begin - 1, size, Read | Execute);
    }
    unsigned half(unsigned pos) const {
        uint16_t word;
        return !(pos & 1) && pos < size && memory.read(begin - 1 + pos, word)
            ? word : 0x10000;
    }
    // Thumb-2 encodes 32-bit instructions with a 11101, 11110 or 11111
    // prefix. Never accept a branch in the second half of an instruction.
    bool boundary(unsigned pos) const {
        unsigned cursor = 0;
        while (cursor < pos) cursor += half(cursor) >= 0xe800 ? 4 : 2;
        return cursor == pos;
    }
    bool has(unsigned pos, std::initializer_list<unsigned> words) const {
        for (auto w : words) {
            if (half(pos) != w) return false;
            pos += 2;
        }
        return true;
    }
    // MOVW Rd, #imm16. Only the interval bits (imm4:i:imm3:imm8) may vary.
    bool loadsInterval(unsigned pos, unsigned reg) const {
        const unsigned a = half(pos), b = half(pos + 2);
        if (!boundary(pos) || (a & ~0x40fu) != 0xf240 || (b & ~0x70ffu) != (reg << 8)) return false;
        const unsigned ms = ((a & 15) << 12) | ((a & 0x400) << 1)
                          | ((b & 0x7000) >> 4) | (b & 255);
        return StandbyTiming::validInterval(ms);
    }
    bool call(unsigned pos, Target target, Branch type = Branch::Call) const {
        if (pos + 4 > size || !boundary(pos)) return false;
        uintptr_t slot = 0;
        if (callsSymbol(memory, begin - 1 + pos, target.address, type, &slot)) return true;
        const bool verified = slot && redirected(slot, target);
        if (report) report(target.name, verified);
        return verified;
    }
    bool redirected(uintptr_t slot, Target target) const {
        if (!memory.armJumpSlot(slot, target.name, target.address)) return false;
        uint32_t live;
        if (!memory.read(slot, live) || !live) return false;
        const uintptr_t address = live & ~uintptr_t(1);
        // Only accept a redirect to executable code in another loaded module.
        return !memory.contains(address, 1) &&
            ModuleMemory::containing(reinterpret_cast<const void *>(address)).contains(address, 2, Execute);
    }
};

template<class Lookup>
bool discover(const ModuleMemory &memory, Lookup symbol, bool qt6, StandbyLayout &out,
              void (*report)(const char *, bool) = nullptr)
{
    auto target = [&](const char *name) { return Target{name, symbol(name)}; };
    const auto constructor = target("_ZN12PowerManagerC1Ev");
    const auto eligibility = target("_ZN12PowerManager10canSuspendEv");
    const Method shared{memory, symbol("_ZN12PowerManager14sharedInstanceEv"), qt6 ? 0x2eu : 0x2cu, report};
    const Method stop{memory, symbol("_ZN12PowerManager4stopEv"), qt6 ? 6u : 16u, report};
    const Method set{memory, symbol("_ZN12PowerManager14setDeepSuspendEb"), qt6 ? 6u : 16u, report};
    const Method ctor{memory, constructor.address, qt6 ? 0xceu : 0x18eu, report};
    const Method can{memory, eligibility.address, qt6 ? 0x46u : 0x5eu, report};
    const Method suspend{memory, symbol("_ZN12PowerManager7suspendEv"), qt6 ? 0x28u : 0x14u, report};
    const Method filter{memory, symbol("_ZN12PowerManager6filterEP7QObjectP6QEvent"), qt6 ? 0x3au : 0x36u, report};
    if (!shared.valid() || !stop.valid() || !set.valid() || !ctor.valid() || !can.valid()
        || !suspend.valid() || !filter.valid()) return false;

    const unsigned entry = qt6 ? 0 : 4;
    if (!qt6 && (!stop.has(0, {0xb480,0xaf00}) || !set.has(0, {0xb480,0xaf00})
        || !stop.has(6, {0x46bd,0xf85d,0x7b04}) || !set.has(8, {0x46bd,0xf85d,0x7b04}))) return false;
    // LDR r0,[r0,#timer]; tail QTimer::stop. STRB r1,[r0,#deep].
    if ((stop.half(entry) & ~0x7c0u) != 0x6800
        || !stop.call(stop.size-4, target("_ZN6QTimer4stopEv"), Branch::Tail)
        || set.half(entry) != 0xf880 || (set.half(entry+2) >> 12) != 1
        || set.half(set.size-2) != 0x4770) return false;
    const unsigned timer = ((stop.half(entry) >> 6) & 31) * 4;
    const unsigned deep = set.half(entry+2) & 4095;

    // Follow the UpdateRequest (77) arm, not timeLastUsed or a clock event.
    const auto now = target("_ZN9QDateTime22currentMSecsSinceEpochEv");
    unsigned clock;
    if (qt6) {
        if (!filter.has(0, {0xe92d,0x41f0,0x4616,0x8894,0xb08c,0x4605})
            || !filter.has(0x2e, {0x2c4d,0xd103})) return false;
        clock = 0x32;
    } else {
        if (!filter.has(0, {0xb5f8,0xaf00,0x8914,0x4615,0x4606})
            || filter.half(0x12) != 0x2c4d
            || (filter.half(0x14) != 0xd00b && filter.half(0x14) != 0xd009)) return false;
        clock = 0x18 + 2 * (filter.half(0x14) & 255);
    }
    if (!filter.call(clock, now) || filter.half(clock+4) != (qt6 ? 0xe9c5u : 0xe9c6u)
        || filter.half(clock+6) >> 8 != 1) return false;
    const unsigned update = (filter.half(clock+6) & 255) * 4;
    const unsigned interval = (can.half(qt6 ? 0x3e : 0x36) & 255) * 4;
    StandbyLayout layout{interval, update, timer, deep, true};
    if (!layout.valid()) return false;
    // Follow the singleton constructor. Older Qt 5 and Qt 6 use static
    // storage. Other Qt 5 builds pass an allocation size to operator new.
    if (qt6) {
        if (!shared.has(0x18,{0x3008,0xbd38}) || !shared.has(0x26,{0xf104,0x0008})
            || !shared.call(0x2a,constructor)) return false;
    } else if (shared.half(0) == 0xb5b0) {
        if (!shared.has(0x16,{0x3008,0xbdb0}) || !shared.has(0x24,{0xf104,0x0008})
            || !shared.call(0x28,constructor)) return false;
    } else {
        layout.staticStorage = false;
        const auto allocation = shared.half(0x1c);
        if (shared.half(0) != 0xb598 || !shared.has(0xe,{0x68a0,0xbd98}) || allocation >> 8 != 0x20
            || deep >= (allocation & 255) || !shared.call(0x1e,target("_Znwj"))
            || shared.half(0x22) != 0x4604 || !shared.call(0x24,constructor)) return false;
    }

    // Constructor initialises both timestamps, clears deep sleep and
    // stores the returned timer. The second factory call is unrelated.
    const unsigned make = qt6 ? 0x70 : 0x126;
    const unsigned self = qt6 ? 4 : 5;
    if (!ctor.boundary(qt6 ? 16 : 10) || ctor.half(qt6 ? 16 : 10) != 0x4600 + self
        || !ctor.call(make-18, now)
        || !ctor.has(make-14, {0x2300,0xe9c0+self,0x100+update/4,
            0xe9c0+self,0x102+update/4,0xf880+self,0x3000+deep})
        || !ctor.call(make, target("_ZN12TimerFactory11getNewTimerEv"))
        || ctor.half(make+4) != 0x6000 + timer*16 + self*8) return false;
    const auto start = target("_ZN6QTimer5startEi");
    const unsigned load = 0x6800 + timer*16 + self*8;
    if (qt6) {
        if (ctor.half(0xb8) != 0xbf02 || !ctor.loadsInterval(0xba, 3)
            || !ctor.has(0xbe, {0x2200,0x4619,0xd16b,
                load,0xe9c4,0x3200+interval/4}) || !ctor.call(0xca, start)) return false;
        // The Qt 6 compiler loads the timestamp in two 32-bit halves.
        if (!can.has(0xc, {0xf890,0x5000+deep,0x4604})
            || can.half(0x1c) != 0xb99d || !can.call(0x1e, now)
            || !can.has(0x22, {0x6823+update*16,0x1ac0,0x6863+update*16,0xeb61,0x0103})
            || !can.has(0x3c, {0xe9d4,0x2300+interval/4,0x4290,0x4199,0xdb16})
            || !suspend.call(0x18,eligibility) || suspend.half(0x1c) != 0x4604
            || !suspend.call(0x1e,target("_Z12powermanagerv"))
            || !suspend.has(0x22,{0x7a03,0xbb7b,0xb96c})) return false;
    } else {
        const unsigned store = 0xb00+interval/4;
        if (!ctor.loadsInterval(0x166, 1)
            || !((ctor.has(0x17a,{0xedc5,store,load}) && ctor.call(0x180,start))
               || (ctor.has(0x17a,{load+3,0xedc5,store,0x7d1a,0x4618,0xf36f,0x0200,0x751a})
                    && ctor.call(0x18a,start)))) return false;
        if (!can.has(6,{0xf890,0x4000+deep,0xaf02,0x4605,0xb16c})
            || !can.call(0x2c,now)
            || !can.has(0x30,{0xe9d5,0x2300+update/4,0xe9d5,0xab00+interval/4,0x1a80,0xeb61,0x0103})
            || !can.has(0x56,{0x4552,0xeb73,0x030b,0xdad8})
            || !suspend.has(0,{0xb5b0,0xb082,0xaf00,0x4604}) || !suspend.call(8,eligibility) || !suspend.has(12,{0xb910,0x3708,0x46bd,0xbdb0})) return false;
    }
    out = layout;
    return true;
}
}
}
