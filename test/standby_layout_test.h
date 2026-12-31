#pragma once
#include "../src/common/power/standby_layout.h"
#ifdef __linux__
#include <elf.h>
#endif
#include <map>
#include <string>

// Small synthetic Thumb methods with direct branches. Nothing here executes.
// Exercise a layout absent from the reference builds, including moved fields.
static void checkDiscovery(void (*check)(bool))
{
    alignas(4) uint16_t code[1024] = {};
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
    put(128+0xba,{0xf640,0x73a0}); // MOVW r3, #4000
    check(discover());
    put(128+0xba,{0xf640,0x71a0}); // Correct period, wrong register for Qt 6.
    check(!discover());
    put(128+0xba,{0xf6c0,0x73a0}); // MOVT instead of MOVW.
    check(!discover());
    put(128+0xba,{0xf240,0x0300});
    check(!discover());
    put(128+0xba,{0xf640,0x33b8});
    for (unsigned pos : {64,68,82,128+0x72,128+0xbc,384+14,384+0x3e,512+0x1a,576+0x30,576+0x38}) {
        code[pos/2] ^= 1;
        check(!discover());
        code[pos/2] ^= 1;
    }
    check(discover());
#ifdef __linux__
    // Route the suspend eligibility call through an ARM PLT entry. The
    // relocation names Nickel's function even after another plugin loads.
    const char name[] = "_ZN12PowerManager10canSuspendEv";
    auto bytes = reinterpret_cast<unsigned char *>(code);
    Elf32_Dyn table[8]{};
    auto tag = [&](unsigned i, int key, unsigned value) {
        table[i].d_tag = key;
        table[i].d_un.d_val = value;
        std::memcpy(bytes+1024,table,sizeof table);
    };
    tag(0,DT_JMPREL,1200);
    tag(1,DT_PLTREL,DT_REL);
    tag(2,DT_PLTRELSZ,sizeof(Elf32_Rel));
    tag(3,DT_SYMTAB,1280);
    tag(4,DT_SYMENT,sizeof(Elf32_Sym));
    tag(5,DT_STRTAB,1408);
    tag(6,DT_STRSZ,sizeof(name)+1);
    memory.dynamicTable = base+1024;
    memory.dynamicBytes = sizeof table;
    memory.loadBase = base;
    Elf32_Rel rel{944,ELF32_R_INFO(1,R_ARM_JUMP_SLOT)};
    std::memcpy(bytes+1200,&rel,sizeof rel);
    Elf32_Sym fn{};
    fn.st_value = 385;
    fn.st_name = 1;
    fn.st_shndx = 1;
    fn.st_info = ELF32_ST_INFO(STB_GLOBAL,STT_FUNC);
    std::memcpy(bytes+1280+sizeof fn,&fn,sizeof fn);
    std::memcpy(bytes+1409,name,sizeof name);
    check(memory.armJumpSlot(base+944,name,base+385));
    check(!memory.armJumpSlot(base+948,name,base+385));
    check(!memory.armJumpSlot(base+944,name,base+387));
    check(!memory.armJumpSlot(base+944,"other",base+385));
    tag(6,DT_STRSZ,sizeof name);
    check(!memory.armJumpSlot(base+944,name,base+385));
    tag(6,DT_STRSZ,sizeof(name)+1);
    std::memcpy(bytes+1200+sizeof rel,&rel,sizeof rel);
    tag(2,DT_PLTRELSZ,2*sizeof rel);
    check(!memory.armJumpSlot(base+944,name,base+385));
    tag(2,DT_PLTRELSZ,sizeof rel);
    memory.dynamicBytes -= sizeof(Elf32_Dyn);
    check(!memory.armJumpSlot(base+944,name,base+385));
    memory.dynamicBytes = sizeof table;
    if (sizeof(uintptr_t) == 4) {
        put(536,{0xf000,0xe8c2});
        put(928,{0xc000,0xe28f,0xc000,0xe28c,0xf008,0xe5bc});
        for (uintptr_t handler : {reinterpret_cast<uintptr_t>(&checkDiscovery),
                                   reinterpret_cast<uintptr_t>(check)}) {
            std::memcpy(bytes+944,&handler,sizeof handler);
            check(!nfx::callsSymbol(memory,base+536,base+385));
            check(discover());
        }
        bytes[1409] ^= 1;
        check(!discover());
        bytes[1409] ^= 1;
        put(944,{0,0});
        check(!discover());
        branch(536,384);
    }
#endif
    memory.ranges[0].access = nfx::Read;
    check(!discover());
}
