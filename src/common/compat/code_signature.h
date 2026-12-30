#pragma once
#include "memory.h"
#include <QByteArray>
#include <QCryptographicHash>
#include <functional>

namespace nfx {
enum class Branch { Call, Tail };
struct CodeReference {
    size_t offset;
    const char *symbol;
    Branch branch;
    constexpr CodeReference(size_t at, const char *name, Branch kind = Branch::Call)
        : offset(at), symbol(name), branch(kind) {}
};

// A local data block has no dynamic symbol. Require its position relative
// to both exported neighbours and verify every reference to the same base.
struct RelativeLiteral { size_t offset, pc; };
struct LocalBlock {
    const char *before, *after;
    size_t fromBefore, toAfter, alternateToAfter;
    const RelativeLiteral *references;
    size_t count;
};
// A PC-relative load can point at a symbol, a constant string, or another
// copy of the GOT base used by a different path through the same function.
struct LiteralTarget {
    enum class Kind { Symbol, Bytes, Got, DsoHandle };
    size_t offset, pc;
    const char *target;
    size_t length;
    Kind kind;

    constexpr LiteralTarget(size_t at, size_t relativePc, const char *name, size_t bytes)
        : offset(at), pc(relativePc), target(name), length(bytes),
          kind(bytes ? Kind::Bytes : Kind::Symbol) {}
    constexpr LiteralTarget(size_t at, size_t relativePc, Kind type)
        : offset(at), pc(relativePc), target(nullptr), length(0), kind(type) {}
};
struct CodeSignature {
    size_t size, gotLiteral, gotPc;
    const char *sha256;
    const CodeReference *calls; size_t callCount;
    const CodeReference *data; size_t dataCount;
    const LiteralTarget *literals; size_t literalCount;

    constexpr CodeSignature(size_t bytes, size_t got, size_t pc, const char *hash,
                            const CodeReference *branches, size_t branchesSize,
                            const CodeReference *globals, size_t globalsSize,
                            const LiteralTarget *values = nullptr, size_t valuesSize = 0)
        : size(bytes), gotLiteral(got), gotPc(pc), sha256(hash),
          calls(branches), callCount(branchesSize), data(globals), dataCount(globalsSize),
          literals(values), literalCount(valuesSize) {}
};
inline uint32_t armImmediate(uint32_t word) {
    const unsigned rotate = ((word >> 8) & 15) * 2;
    const uint32_t value = word & 255;
    return rotate ? (value >> rotate) | (value << (32 - rotate)) : value;
}
// Accept a direct Thumb call or the standard three-instruction ARM PLT entry.
// Follow only checked reads, and require the resulting callee to be the symbol
// specified by the local signature. Merely masking a BL displacement is unsafe.
inline bool callsSymbol(const ModuleMemory &memory, uintptr_t at, uintptr_t expected,
                        Branch branch = Branch::Call, uintptr_t *redirectedSlot = nullptr)
{
    if (redirectedSlot) *redirectedSlot = 0;
    uint16_t first, second;
    if (!expected || !memory.read(at, first) || !memory.read(at + 2, second)
        || (first & 0xf800) != 0xf000) return false;
    const bool blx = (second & 0xd001) == 0xc000;
    const bool tail = branch == Branch::Tail;
    if (tail ? (second & 0xd000) != 0x9000 : (!blx && (second & 0xd000) != 0xd000)) return false;
    const unsigned sign = (first >> 10) & 1;
    const unsigned i1 = (~((second >> 13) ^ sign)) & 1;
    const unsigned i2 = (~((second >> 11) ^ sign)) & 1;
    const uint32_t immediate = (sign << 24) | (i1 << 23) | (i2 << 22)
        | ((first & 1023) << 12) | ((second & (blx ? 0x7fe : 0x7ff)) << 1);
    const int32_t displacement = int32_t(immediate << 7) >> 7;
    uintptr_t target;
    if (!addOffset(blx ? ((at + 4) & ~uintptr_t(3)) : at + 4, displacement, target)) return false;
    if (target == (expected & ~uintptr_t(1))) return bool(expected & 1) != blx;
    // The Thumb PLT entry switches to ARM with bx pc. The unreachable
    // halfword after it is a nop on Qt5 and a branch back on Qt6.
    // A tail jump must never satisfy a required link-register call.
    if (tail) {
        uint32_t veneer;
        if ((target & 3) || !memory.contains(target, 4, Read | Execute)
            || !memory.read(target, veneer)
            || (veneer != 0x46c04778 && veneer != 0xe7fd4778)) return false;
        target += 4;
    } else if (!blx) return false;
    if (!memory.contains(target, 12, Read | Execute)) return false;
    uint32_t a, b, c;
    if (!memory.read(target, a) || !memory.read(target + 4, b) || !memory.read(target + 8, c)
        || (a & 0xfffff000) != 0xe28fc000 || (b & 0xfffff000) != 0xe28cc000
        || (c & 0xfffff000) != 0xe5bcf000) return false;
    uintptr_t slot;
    const uint64_t offset = uint64_t(armImmediate(a)) + armImmediate(b) + (c & 4095) + 8;
    if (offset > INT64_MAX || !addOffset(target, int64_t(offset), slot)) return false;
    uint32_t callee;
    if (!memory.read(slot, callee) || !callee) return false;
    if (uintptr_t(callee) == expected) return true;
    // Keep strict matching for all existing callers. A failed comparison
    // can expose a decoded slot for a separate relocation check.
    if (redirectedSlot) *redirectedSlot = slot;
    return false;
}
inline bool matchesCode(const ModuleMemory &memory, uintptr_t fn, const CodeSignature &signature,
                        const std::function<uintptr_t(const char *)> &resolve,
                        const LocalBlock *block = nullptr)
{
    if (signature.size > INT32_MAX || !memory.contains(fn, signature.size, Read | Execute)) return false;
    QByteArray code(reinterpret_cast<const char *>(fn), int(signature.size));
    uint32_t value;
    uintptr_t got = 0;
    // Small helpers without a GOT load specify zero for both offsets.
    if (signature.gotPc || signature.gotLiteral || signature.dataCount) {
        if (!memory.got || signature.gotLiteral > signature.size || signature.size - signature.gotLiteral < 4
            || signature.gotPc >= signature.size || !signature.gotPc
            || !memory.read(fn + signature.gotLiteral, value)
            || !addOffset(fn + signature.gotPc, int32_t(value), got) || got != memory.got) return false;
        std::memset(code.data() + signature.gotLiteral, 0, 4);
    }
    for (size_t i = 0; i < signature.literalCount; ++i) {
        const auto &ref = signature.literals[i];
        uintptr_t target;
        if (ref.offset > signature.size || signature.size - ref.offset < 4 || ref.pc >= signature.size
            || !memory.read(fn + ref.offset, value)
            || !addOffset(fn + ref.pc, int32_t(value), target) || !target) return false;
        switch (ref.kind) {
        case LiteralTarget::Kind::Got:
            if (target != memory.got) return false;
            break;
        case LiteralTarget::Kind::Bytes:
            if (!ref.target || !memory.contains(target, ref.length)
                || std::memcmp(reinterpret_cast<const void *>(target), ref.target, ref.length)) return false;
            break;
        case LiteralTarget::Kind::Symbol:
            if (!ref.target || target != resolve(ref.target)) return false;
            break;
        case LiteralTarget::Kind::DsoHandle: {
            // Qt6 passes __aeabi_atexit a self-pointer in the first
            // writable word after the module's RELRO segment.
            uintptr_t self;
            if (target != memory.relroEnd || !memory.contains(target, sizeof self, Read | Write)
                || !memory.read(target, self) || self != target) return false;
            break;
        }
        default: return false;
        }
        std::memset(code.data() + ref.offset, 0, 4);
    }
    if (block) {
        const uintptr_t before = resolve(block->before), after = resolve(block->after);
        uintptr_t base;
        if (!block->count || !block->references || !before || before >= after
            || !addOffset(before, block->fromBefore, base) || base >= after || (base & 3)
            || (after - base != block->toAfter && after - base != block->alternateToAfter)
            || !memory.contains(before, after - before + 1, Read | Write)) return false;
        for (size_t i = 0; i < block->count; ++i) {
            const auto &ref = block->references[i];
            uintptr_t target;
            if (ref.offset > signature.size || signature.size - ref.offset < 4 || ref.pc >= signature.size
                || !memory.read(fn + ref.offset, value)
                || !addOffset(fn + ref.pc, int32_t(value), target) || target != base) return false;
            std::memset(code.data() + ref.offset, 0, 4);
        }
    }
    for (size_t i = 0; i < signature.callCount; ++i) {
        const auto &reference = signature.calls[i];
        if (reference.offset > signature.size || signature.size - reference.offset < 4
            || !callsSymbol(memory, fn + reference.offset, resolve(reference.symbol), reference.branch)) return false;
        std::memset(code.data() + reference.offset, 0, 4);
    }
    for (size_t i = 0; i < signature.dataCount; ++i) {
        const auto &reference = signature.data[i];
        uintptr_t slot;
        uint32_t pointer;
        const auto expected = resolve(reference.symbol);
        if (!expected || reference.offset > signature.size || signature.size - reference.offset < 4
            || !memory.read(fn + reference.offset, value)
            || !addOffset(got, int32_t(value), slot) || !memory.read(slot, pointer)
            || uintptr_t(pointer) != expected) return false;
        std::memset(code.data() + reference.offset, 0, 4);
    }
    return QCryptographicHash::hash(code, QCryptographicHash::Sha256).toHex() == signature.sha256;
}
}
