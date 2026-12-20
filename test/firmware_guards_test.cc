#ifdef __linux__
#include <link.h>
#endif
#include "input/tap_idle.h"
#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include "kepub-reader/detour_prologue.h"
#include "kepub-reader/chapter_hooks.h"
#include "kepub-reader/shaper_selector.h"
#include "kepub-reader/svg_images.h"
#include "../src/common/compat/code_signature.h"
#include <QByteArray>
#include <cstdio>
#include <cstdlib>
#include <cstring>
static void require(bool ok) { if (!ok) { std::fputs("guard regression failed\n", stderr); std::abort(); } }
template<typename T> static void put(unsigned char *p, T value) { std::memcpy(p, &value, sizeof value); }
static void tapTimers()
{
    nfx::TapTimers timers;
    QObject gesture, other, widget;
    auto dispatcher = QAbstractEventDispatcher::instance();
    const int doubleTap = widget.startTimer(250, Qt::PreciseTimer);
    const int stock = gesture.startTimer(100, Qt::PreciseTimer);
    require(stock && doubleTap);
    timers.stop(gesture, stock);
    timers.stop(gesture, 0);
    require(dispatcher->registeredTimers(&gesture).isEmpty());

    const auto check = [&](QObject &owner, int id, int ms) {
        const auto active = dispatcher->registeredTimers(&owner);
        require(active.size() == 1 && active.first().timerId == id);
        require(active.first().interval == ms && active.first().timerType == Qt::PreciseTimer);
    };
    timers.press(other, 525);
    for (int i = 0; i < 32; ++i) {
        timers.press(gesture, 350 + i);
        require(dispatcher->registeredTimers(&gesture).isEmpty());
        int id = timers.start(gesture, 0);
        check(gesture, id, 350 + i);
        id = timers.start(gesture, id);
        check(gesture, id, 350 + i);
        timers.stop(gesture, id);
        require(dispatcher->registeredTimers(&gesture).isEmpty());
    }
    const int id = timers.start(other, 0);
    check(other, id, 525);
    timers.stop(other, id);
    for (int interval : {0, -1, 525}) {
        timers.press(gesture, interval);
        if (interval > 0) timers.stop(gesture, 0);
        const int fallback = timers.start(gesture, 0);
        check(gesture, fallback, 100);
        timers.stop(gesture, fallback);
    }
    check(widget, doubleTap, 250);
    widget.killTimer(doubleTap);
}

#ifdef __linux__
static void splitDynamicTable()
{
    using namespace nfx;
    ElfW(Dyn) entries[3]{};
    const auto base = reinterpret_cast<uintptr_t>(entries);
    const auto split = base + sizeof(entries[0]);
    const auto got = split + sizeof(entries[1]);
    ModuleMemory memory;
    memory.ranges = {{base, split, Read}, {split, base + sizeof(entries), Read | Write}};
    entries[0].d_tag = DT_NEEDED;
    entries[1].d_tag = DT_PLTGOT;
    entries[1].d_un.d_ptr = got - base;
    require(!memory.contains(base, sizeof(entries)));
    require(memory.globalOffsetTable(base, sizeof(entries), base) == got);
    entries[1].d_un.d_ptr = got;
    require(memory.globalOffsetTable(base, sizeof(entries), base) == got);
    require(!memory.globalOffsetTable(base, 2 * sizeof(entries[0]) - 1, base));
    entries[0].d_tag = DT_NULL;
    require(!memory.globalOffsetTable(base, sizeof(entries), base));
    entries[0].d_tag = DT_NEEDED;
    memory.ranges[1].begin++;
    require(!memory.globalOffsetTable(base, sizeof(entries), base));
    memory.ranges[1].begin = split;
    memory.ranges[1].access = Write;
    require(!memory.globalOffsetTable(base, sizeof(entries), base));
    require(!memory.globalOffsetTable(UINTPTR_MAX - 1, sizeof(entries), base));
}
#endif

static void relocatedCoverReferences()
{
    using namespace nfx;
    alignas(4) unsigned char storage[512] = {};
    const auto base = reinterpret_cast<uintptr_t>(storage);
    ModuleMemory memory;
    memory.ranges = {{base, base + 128, Read | Execute}, {base + 128, base + 512, Read | Write}};

    // The device helper ends in B.W through a Thumb-to-ARM PLT veneer.
    put<uint16_t>(storage, 0xf000);
    put<uint16_t>(storage + 2, 0xb81e);
    put<uint32_t>(storage + 64, 0x46c04778);
    put<uint32_t>(storage + 68, 0xe28fc000);
    put<uint32_t>(storage + 72, 0xe28cc000);
    put<uint32_t>(storage + 76, 0xe5bcf038);
    put<uint32_t>(storage + 132, 0x12345001);
    require(callsSymbol(memory, base, 0x12345001, Branch::Tail));
    put<uint32_t>(storage + 64, 0xe7fd4778);
    require(callsSymbol(memory, base, 0x12345001, Branch::Tail));
    put<uint32_t>(storage + 64, 0xe7fc4778);
    require(!callsSymbol(memory, base, 0x12345001, Branch::Tail));
    put<uint32_t>(storage + 64, 0xe7fd4778);
    require(!callsSymbol(memory, base, 0x12345003, Branch::Tail));
    require(!callsSymbol(memory, base, 0x12345001));
    storage[64] ^= 1;
    require(!callsSymbol(memory, base, 0x12345001, Branch::Tail));
    storage[64] ^= 1;
    put<uint16_t>(storage + 2, 0xf81e);
    require(!callsSymbol(memory, base, 0x12345001, Branch::Tail));
    put<uint16_t>(storage + 2, 0xb81e);

    const CodeReference tail[] = {{0, "callee", Branch::Tail}};
    const RelativeLiteral refs[] = {{8, 4}, {12, 6}};
    const LocalBlock block{"before", "after", 16, 40, 32, refs, 2};
    const auto hash = QCryptographicHash::hash(QByteArray(16, 0), QCryptographicHash::Sha256).toHex();
    const CodeSignature signature{16, 0, 0, hash.constData(), tail, 1, nullptr, 0};
    uintptr_t before = base + 192, after = before + 56;
    const auto resolve = [&](const char *name) -> uintptr_t {
        if (!std::strcmp(name, "callee")) return 0x12345001;
        if (!std::strcmp(name, "before")) return before;
        return after;
    };
    const auto match = [&] { return matchesCode(memory, base, signature, resolve, &block); };
    put<uint32_t>(storage + 8, 204);
    put<uint32_t>(storage + 12, 202);
    require(match());
    // Move the entire block, then only one reference, then both. Only
    // consistent references with the expected neighbours may match.
    before += 64;
    after = before + 48;
    require(!match());
    put<uint32_t>(storage + 8, 268);
    require(!match());
    put<uint32_t>(storage + 12, 266);
    require(match());
    after += 4;
    require(!match());
    after -= 4;
    storage[4] ^= 1;
    require(!match());
    storage[4] ^= 1;
    memory.ranges[1].access = Read;
    require(!match());
}

static void relocatedSingleton()
{
    using namespace nfx;
    alignas(uintptr_t) unsigned char storage[256] = {};
    const auto base = reinterpret_cast<uintptr_t>(storage);
    ModuleMemory memory;
    memory.ranges = {{base, base + 64, Read | Execute}, {base + 64, base + 256, Read | Write}};
    memory.got = base + 96;
    memory.relroEnd = base + 128;
    using Kind = LiteralTarget::Kind;
    const LiteralTarget targets[] = {{8, 6, Kind::Got}, {12, 8, Kind::DsoHandle}};
    const auto digest = QCryptographicHash::hash(QByteArray(16, 0), QCryptographicHash::Sha256).toHex();
    const CodeSignature signature{16, 4, 4, digest.constData(), nullptr, 0, nullptr, 0, targets, 2};
    const auto match = [&] { return matchesCode(memory, base, signature, {}); };
    put<uint32_t>(storage + 4, 92);
    put<uint32_t>(storage + 8, 90);
    put<uint32_t>(storage + 12, 120);
    put<uintptr_t>(storage + 128, base + 128);
    require(match());
    storage[8] ^= 4;
    require(!match());
    storage[8] ^= 4;
    put<uintptr_t>(storage + 128, base + 160);
    require(!match());
    // Another valid self-pointer must not substitute for the module handle.
    put<uintptr_t>(storage + 160, base + 160);
    put<uint32_t>(storage + 12, 152);
    require(!match());
    memory.relroEnd = base + 160;
    require(match());
    memory.ranges[1].access = Read;
    require(!match());
}

static void relocatedGestureLiterals()
{
    using namespace nfx;
    alignas(4) unsigned char storage[128] = {};
    const auto base = reinterpret_cast<uintptr_t>(storage);
    ModuleMemory memory;
    memory.ranges = {{base, base + 64, Read | Execute}, {base + 64, base + 128, Read}};
    const LiteralTarget targets[] = {{8, 4, "reset", 0}, {12, 6, "label", sizeof("label")}};
    const auto digest = QCryptographicHash::hash(QByteArray(16, 0), QCryptographicHash::Sha256).toHex();
    const CodeSignature signature{16, 0, 0, digest.constData(), nullptr, 0, nullptr, 0, targets, 2};
    const auto resolve = [&](const char *) { return base + 1; };
    const auto match = [&] { return matchesCode(memory, base + 16, signature, resolve); };
    put<int32_t>(storage + 24, -19);
    put<int32_t>(storage + 28, 42);
    std::memcpy(storage + 64, "label", 6);
    require(match());
    put<int32_t>(storage + 28, 58);
    require(!match());
    std::memcpy(storage + 80, "label", 6);
    require(match());
    storage[85] = 1;
    require(!match());
    storage[85] = 0;
    put<int32_t>(storage + 24, -20);
    require(!match());
    put<int32_t>(storage + 24, -19);
    put<int32_t>(storage + 28, 105);
    require(!match());
}

static void svgImages()
{
    using namespace nfx;
    alignas(4) unsigned char storage[8192] = {};
    auto *code = storage + 2;
    const auto base = reinterpret_cast<uintptr_t>(code);
    const auto caller = base + 28;
    ModuleMemory memory;
    memory.ranges = {{base - 2, base - 2 + sizeof storage, Read | Execute}};

    // Stand in for the two PLT calls with direct Thumb calls to nearby stubs.
    const uint16_t lookup[] = {
        0x465a, 0x4618, 0xf8d9, 0x101c, 0x461c, 0x61bb, 0xf000, 0xf820,
        0xf8df, 0x1b6c, 0x4620, 0x4479, 0xf000, 0xf820, 0x6278, 0x2800, 0xf000, 0x80a4
    };
    const uint16_t common[] = {0xf8df, 0x1a18, 0x2300, 0xf107, 0x0440, 0x9301, 0x9300,
                               0x4620, 0x4479, 0x465a, 0x3114};
    const uint16_t use[] = {0x6a7b, 0xb133, 0xf8df, 0x35d4, 0x447b, 0x7b1b, 0x2b00, 0xf040, 0x8428};
    std::memcpy(code, lookup, sizeof lookup);
    std::memcpy(code + 28 + 0x150, common, sizeof common);
    std::memcpy(code + 28 + 0x5cc, use, sizeof use);
    put<int32_t>(code + 28 + 0xb62, 0xc00 - 26);
    std::memcpy(code + 0xc00, "image/", 7);
    const auto parser = (base + 80) | 1;
    const auto starts = (base + 92) | 1;
    auto find = [&] { return svgImageCaller(memory, parser, starts); };
    require(find() == caller);
    require(!svgImageCaller(memory, 0, starts));
    require(!svgImageCaller(memory, parser, 0));
    require(!svgImageCaller(memory, parser, starts + 4));
    for (unsigned i : {0u, 14u, 18u, 26u, 28u, 34u, 28u + 0x150, 28u + 0x5cc, 0xc05u}) {
        code[i] ^= 1;
        require(!find());
        code[i] ^= 1;
    }
    memory.ranges[0].access = Read;
    require(!find());
    memory.ranges[0].access = Read | Execute;
    memory.ranges[0].end = base + 0xc06;
    require(!find());
    memory.ranges[0].end = base - 2 + sizeof storage;

    // A second site that calls the same functions is ambiguous.
    std::memcpy(code + 0x1000, code, 0xd00);
    put<uint16_t>(code + 0x1000 + 12, 0xf7ff);
    put<uint16_t>(code + 0x1000 + 24, 0xf7ff);
    require(callsSymbol(memory, base + 0x1000 + 12, parser));
    require(callsSymbol(memory, base + 0x1000 + 24, starts));
    require(!find());
    code[0x1000] ^= 1;
    require(find());

    // Relinking can move the two functions and the string independently.
    std::memcpy(code + 0xc40, "image/", 7);
    put<int32_t>(code + 28 + 0xb62, 0xc40 - 26);
    put<uint16_t>(code + 14, 0xf824);
    put<uint16_t>(code + 26, 0xf828);
    require(svgImageCaller(memory, parser + 8, starts + 16) == caller);
    require(!find());

    const QByteArray svg("image/svg+xml");
    require(useWebKitSvg(caller, caller, svg, "image/"));
    require(!useWebKitSvg(caller, 0, svg, "image/"));
    require(!useWebKitSvg(caller + 4, caller, svg, "image/"));
    require(!useWebKitSvg(caller, caller, svg, "image"));
    require(!useWebKitSvg(caller, caller, svg, nullptr));
    for (const char *other : {"image/png", "image/jpeg", "image/gif", "image/svg", "image/svg+xmlx",
                              "image/svg+xml;charset=utf-8", "image/x-kobo", "application/xhtml+xml"})
        require(!useWebKitSvg(caller, caller, other, "image/"));
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    tapTimers();
    svgImages();
#ifdef __linux__
    splitDynamicTable();
#endif
    relocatedCoverReferences();
    relocatedSingleton();
    relocatedGestureLiterals();
    using namespace nfx;
    alignas(4) unsigned char code[4096] = {};
    const uintptr_t base = reinterpret_cast<uintptr_t>(code);
    ModuleMemory memory;
    memory.ranges = {{base, base + 4096, Read | Write | Execute}};
    memory.got = base + 128;
    require(!memory.contains(UINTPTR_MAX - 2, 8));
    require(!memory.contains(base - 1, 4));
    require(!memory.contains(base + 4095, 2));
    require(memory.contains(base, 4, Read | Write));
    uint32_t value;
    require(!memory.read(base + 4095, value));

    // An unrelated byte or a different loaded address is not a firmware gate.
    put<uint32_t>(code, 124);
    QByteArray normalized(16, 0);
    const auto hash = QCryptographicHash::hash(normalized, QCryptographicHash::Sha256).toHex();
    CodeSignature signature{16, 0, 4, hash.constData(), nullptr, 0, nullptr, 0};
    const auto resolve = [](const char *) -> uintptr_t { return 0; };
    require(matchesCode(memory, base, signature, resolve));
    code[1000] = 42;
    require(matchesCode(memory, base, signature, resolve));
    code[8] = 1;
    require(!matchesCode(memory, base, signature, resolve));
    code[8] = 0;
    memory.ranges[0].access = Read;
    require(!matchesCode(memory, base, signature, resolve));
    memory.ranges[0].access = Read | Write | Execute;
    // BL +60, then BLX +60 through an ARM PLT entry. A different callee or
    // changed PLT instruction must fail even though relocations are masked.
    put<uint16_t>(code, 0xf000); put<uint16_t>(code + 2, 0xf81e);
    require(callsSymbol(memory, base, (base + 64) | 1));
    require(!callsSymbol(memory, base, (base + 68) | 1));
    require(!callsSymbol(memory, base, base + 64));
    put<uint16_t>(code + 2, 0xe81e);
    require(!callsSymbol(memory, base, (base + 64) | 1));
    put<uint32_t>(code + 64, 0xe28fc000);
    put<uint32_t>(code + 68, 0xe28cc000);
    put<uint32_t>(code + 72, 0xe5bcf008);
    put<uint32_t>(code + 80, 0x12345001);
    require(callsSymbol(memory, base, 0x12345001));
    require(!callsSymbol(memory, base, 0x12345003));
    code[64] ^= 1;
    require(!callsSymbol(memory, base, 0x12345001));

    std::memset(code, 0, sizeof code);
    memory.ranges = {{base, base + 0x700, Read | Execute},
                     {base + 0x800, base + 0x804, Read},
                     {base + 0x900, base + 0x901, Read | Write}};
    memory.got = base + 0x800;
    const uint16_t setup[] = {0xe92d,0x4ff0,0x4680,0xed2d,0x8b02,0xb0a7,
        0xaf04,0x6f05,0x460c,0x4b0b,0x6828,0x447b,0x62fb};
    std::memcpy(code, setup, sizeof setup);
    put<uint32_t>(code + 64, 0x800 - 26);
    const uint16_t selector[] = {0x4b0b,0x6afa,0x58d3,0x781b,0x9502,0x2b00,0xf000,0x8000};
    std::memcpy(code + 32, selector, sizeof selector);
    put<uint32_t>(code + 80, 0);
    put<uint32_t>(code + 0x800, uint32_t(base + 0x900));
    if (sizeof(uintptr_t) == 4) {
        require(findShaperSelector(memory, base) == code + 0x900);
        for (unsigned offset : {20u, 24u, 34u, 40u}) {
            uint16_t saved; std::memcpy(&saved, code + offset, 2);
            put<uint16_t>(code + offset, 0xbf00);
            require(findShaperSelector(memory, base) == nullptr);
            put<uint16_t>(code + offset, saved);
        }
        code[0x900] = 2;
        require(findShaperSelector(memory, base) == nullptr);
        code[0x900] = 0;
        memory.ranges[2].access = Read;
        require(findShaperSelector(memory, base) == nullptr);
        memory.ranges[2].access = Read | Write;
        // A second matching read is ambiguous, even if it points at the same byte.
        std::memcpy(code + 48, code + 32, 16);
        put<uint16_t>(code + 48, 0x4b07);
        require(findShaperSelector(memory, base) == nullptr);
        std::memset(code + 48, 0, 16);
    }
    put<uint32_t>(code + 0x800, 1);
    require(findShaperSelector(memory, base) == nullptr);
    put<uint32_t>(code + 80, 0x1000);
    require(findShaperSelector(memory, base) == nullptr);
    memory.ranges[0].end = base + 32;
    require(findShaperSelector(memory, base) == nullptr);

    unsigned char prologue[] = {0x2d,0xe9,0xf0,0x4f,0x89,0xb0,0x00,0xaf};
    require(ntf_known_detour_prologue(prologue, 8));
    require(!ntf_known_detour_prologue(prologue, 7));
    require(!ntf_known_detour_prologue(nullptr, 8));
    const unsigned char changed[][4] = {{0x7b,0x44,0x00,0xbf}, {0x7b,0x46,0x00,0xbf},
                                       {0x0f,0xf2,0x00,0x03}, {0xaf,0xf2,0x00,0x03}};
    for (const auto &instruction : changed) {
        std::memcpy(prologue + 4, instruction, 4);
        require(!ntf_known_detour_prologue(prologue, 8));
    }
    require(ntf_chapter_lifecycle_ready(true, true));
    require(!ntf_chapter_lifecycle_ready(true, false));
    require(!ntf_chapter_lifecycle_ready(false, true));
    require(!ntf_chapter_lifecycle_ready(false, false));
}
