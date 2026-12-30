#pragma once
#include "../src/common/power/standby_layout.h"
#include <map>
#include <string>

// Small synthetic Thumb methods with direct branches. Nothing here executes.
// Exercise a layout absent from the reference builds, including moved fields.
static void checkDiscovery(void (*check)(bool))
{
    uint16_t code[1024] = {};
    const uintptr_t base = reinterpret_cast<uintptr_t>(code);
    nfx::ModuleMemory memory;
    memory.ranges.push_back({base,base+sizeof code,nfx::Read | nfx::Execute});
    const std::map<std::string,unsigned> functions{
        {"_ZN12PowerManager14sharedInstanceEv",0},
        {"_ZN12PowerManager4stopEv",64},
        {"_ZN12PowerManager14setDeepSuspendEb",80},
        {"_ZN12PowerManagerC1Ev",128},
        {"_ZN12PowerManager10canSuspendEv",384},
        {"_ZN12PowerManager7suspendEv",512},
        {"_ZN12PowerManager6filterEP7QObjectP6QEvent",576},
        {"_ZN6QTimer4stopEv",800},
        {"_ZN9QDateTime22currentMSecsSinceEpochEv",816},
        {"_ZN12TimerFactory11getNewTimerEv",832},
        {"_ZN6QTimer5startEi",848},
        {"_Z12powermanagerv",864}
    };
    auto lookup = [&](const char *name) -> uintptr_t {
        const auto it = functions.find(name);
        return it == functions.end() ? 0 : base + it->second + 1;
    };
    auto put = [&](unsigned pos, std::initializer_list<unsigned> words) {
        for (auto w : words) { code[pos/2] = w; pos += 2; }
    };
    auto branch = [&](int pos, int dest, bool tail = false) {
        const unsigned delta = dest-pos-4;
        put(pos,{0xf000u | ((delta >> 12) & 2047),
                 (tail ? 0xb800u : 0xf800u) | ((delta >> 1) & 2047)});
    };
    put(0x18,{0x3008,0xbd38});
    put(0x26,{0xf104,8});
    branch(0x2a,128);
    put(64,{0x6b00});
    branch(66,800,true);
    put(80,{0xf880,0x1034,0x4770});
    put(128+16,{0x4604});
    branch(128+0x5e,816);
    put(128+0x62,{0x2300,0xe9c4,0x0108,0xe9c4,0x010a,0xf884,0x3034});
    branch(128+0x70,832);
    put(128+0x74,{0x6320});
    put(128+0xb8,{0xbf02,0xf640,0x33b8,0x2200,0x4619,0xd16b,0x6b20,0xe9c4,0x3206});
    branch(128+0xca,848);
    put(384+12,{0xf890,0x5034,0x4604});
    put(384+0x1c,{0xb99d});
    branch(384+0x1e,816);
    put(384+0x22,{0x6a23,0x1ac0,0x6a63,0xeb61,0x0103});
    put(384+0x3c,{0xe9d4,0x2306,0x4290,0x4199,0xdb16});
    branch(512+0x18,384);
    put(512+0x1c,{0x4604});
    branch(512+0x1e,864);
    put(512+0x22,{0x7a03,0xbb7b,0xb96c});
    put(576,{0xe92d,0x41f0,0x4616,0x8894,0xb08c,0x4605});
    put(576+0x2e,{0x2c4d,0xd103});
    branch(576+0x32,816);
    put(576+0x36,{0xe9c5,0x0108});

    nfx::StandbyLayout layout{};
    auto discover = [&] { return nfx::standby_code::discover(memory,lookup,true,layout); };
    check(discover());
    check(layout.interval == 24 && layout.update == 32 && layout.timer == 48 && layout.deep == 52);
    for (unsigned pos : {64,68,82,128+0x72,128+0xbc,384+14,384+0x3e,512+0x1a,576+0x30,576+0x38}) {
        code[pos/2] ^= 1;
        check(!discover());
        code[pos/2] ^= 1;
    }
    check(discover());
    memory.ranges[0].access = nfx::Read;
    check(!discover());
}
