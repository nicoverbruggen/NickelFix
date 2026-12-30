#include "memory.h"
#include <cstdio>
#include <algorithm>
#ifdef __linux__
#include <link.h>
#endif

namespace nfx {
#ifdef __linux__
uintptr_t ModuleMemory::globalOffsetTable(uintptr_t dynamic, size_t size, uintptr_t loadBias) const
{
    // On 4.45 the dynamic table crosses a page boundary. Making a GOT
    // page writable can split the mapping partway through the table.
    // Check each complete entry in its own mapping and stop at any gap.
    if (size > UINTPTR_MAX - dynamic) return 0;
    for (size_t i = 0; i < size / sizeof(ElfW(Dyn)); ++i) {
        ElfW(Dyn) entry;
        if (!read(dynamic + i * sizeof(entry), entry) || entry.d_tag == DT_NULL) break;
        if (entry.d_tag != DT_PLTGOT) continue;
        const uintptr_t got = entry.d_un.d_ptr;
        if (!got) return 0;
        if (contains(got, sizeof(uintptr_t))) return got;
        if (got > UINTPTR_MAX - loadBias) return 0;
        return contains(loadBias + got, sizeof(uintptr_t)) ? loadBias + got : 0;
    }
    return 0;
}
#endif

// A NickelHook plugin can change a slot's live destination. The ARM ELF
// relocation still identifies the function the firmware compiled against.
// Read only the loaded module's metadata. Never call or replace the hook.
bool ModuleMemory::armJumpSlot(uintptr_t slot, const char *name, uintptr_t expected) const
{
#ifdef __linux__
    if (!name || !*name || !expected || !dynamicTable || dynamicBytes > UINTPTR_MAX - dynamicTable
        || slot < loadBase || (slot & 3) || !contains(slot, sizeof(uint32_t))) return false;
    uintptr_t rel = 0, sym = 0, str = 0;
    size_t relBytes = 0, strBytes = 0;
    bool terminated = false, armRel = false, symSize = false;
    auto pointer = [this](uintptr_t address) -> uintptr_t {
        if (!address || contains(address, 1)) return address;
        return address <= UINTPTR_MAX - loadBase ? loadBase + address : 0;
    };
    for (size_t i = 0; i < dynamicBytes / sizeof(Elf32_Dyn); ++i) {
        Elf32_Dyn entry;
        if (!read(dynamicTable + i * sizeof(entry), entry)) return false;
        if (entry.d_tag == DT_NULL) { terminated = true; break; }
        switch (entry.d_tag) {
        case DT_JMPREL: rel = pointer(entry.d_un.d_ptr); break;
        case DT_PLTREL: armRel = entry.d_un.d_val == DT_REL; break;
        case DT_PLTRELSZ: relBytes = entry.d_un.d_val; break;
        case DT_SYMTAB: sym = pointer(entry.d_un.d_ptr); break;
        case DT_SYMENT: symSize = entry.d_un.d_val == sizeof(Elf32_Sym); break;
        case DT_STRTAB: str = pointer(entry.d_un.d_ptr); break;
        case DT_STRSZ: strBytes = entry.d_un.d_val; break;
        }
    }
    if (!terminated || !armRel || !symSize || !sym || sym >= str || relBytes % sizeof(Elf32_Rel)
        || !contains(rel, relBytes) || !contains(str, strBytes)) return false;

    const size_t length = std::strlen(name) + 1;
    bool matched = false;
    for (size_t i = 0; i < relBytes / sizeof(Elf32_Rel); ++i) {
        Elf32_Rel record;
        std::memcpy(&record, reinterpret_cast<const void *>(rel + i * sizeof(record)), sizeof(record));
        if (record.r_offset != slot - loadBase) continue;
        const size_t index = ELF32_R_SYM(record.r_info);
        if (matched || ELF32_R_TYPE(record.r_info) != R_ARM_JUMP_SLOT
            || !index || index >= (str - sym) / sizeof(Elf32_Sym)) return false;
        Elf32_Sym fn;
        if (!read(sym + index * sizeof(fn), fn) || ELF32_ST_TYPE(fn.st_info) != STT_FUNC
            || fn.st_name >= strBytes || length > strBytes - fn.st_name
            || std::memcmp(reinterpret_cast<const void *>(str + fn.st_name), name, length)) return false;
        // Locally defined functions must also match the exported address.
        if (fn.st_shndx != SHN_UNDEF && (expected < loadBase || fn.st_value != expected - loadBase))
            return false;
        matched = true;
    }
    return matched;
#else
    (void)slot; (void)name; (void)expected;
    return false;
#endif
}

ModuleMemory ModuleMemory::containing(const void *symbol)
{
    ModuleMemory result;
#ifdef __linux__
    if (!symbol) return result;
    struct Search { uintptr_t address; ModuleMemory *result; } search{
        reinterpret_cast<uintptr_t>(symbol) & ~uintptr_t(1), &result};
    dl_iterate_phdr([](dl_phdr_info *info, size_t, void *opaque) -> int {
        auto &s = *static_cast<Search *>(opaque);
        bool owner = false;
        for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
            const auto &p = info->dlpi_phdr[i];
            if (p.p_type != PT_LOAD || p.p_vaddr > UINTPTR_MAX - info->dlpi_addr) continue;
            const uintptr_t begin = info->dlpi_addr + p.p_vaddr;
            if (s.address >= begin && s.address - begin < p.p_memsz) owner = true;
        }
        if (!owner) return 0;
        FILE *maps = fopen("/proc/self/maps", "r");
        if (!maps) return 1;
        char line[1024], flags[5];
        unsigned long lo, hi;
        while (fgets(line, sizeof line, maps)) {
            if (sscanf(line, "%lx-%lx %4s", &lo, &hi, flags) != 3) continue;
            const unsigned access = (flags[0] == 'r' ? Read : 0)
                | (flags[1] == 'w' ? Write : 0) | (flags[2] == 'x' ? Execute : 0);
            for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
                const auto &p = info->dlpi_phdr[i];
                if (p.p_type != PT_LOAD || p.p_vaddr > UINTPTR_MAX - info->dlpi_addr) continue;
                const uintptr_t begin = info->dlpi_addr + p.p_vaddr;
                if (p.p_memsz > UINTPTR_MAX - begin) continue;
                const uintptr_t first = std::max(begin, uintptr_t(lo));
                const uintptr_t last = std::min(begin + p.p_memsz, uintptr_t(hi));
                if (first < last) s.result->ranges.push_back({first, last, access});
            }
        }
        fclose(maps);
        for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
            const auto &p = info->dlpi_phdr[i];
            if (p.p_vaddr > UINTPTR_MAX - info->dlpi_addr) continue;
            if (p.p_type == PT_GNU_RELRO)
                addOffset(info->dlpi_addr + p.p_vaddr, p.p_memsz, s.result->relroEnd);
            if (p.p_type != PT_DYNAMIC) continue;
            const uintptr_t begin = info->dlpi_addr + p.p_vaddr;
            s.result->loadBase = info->dlpi_addr;
            s.result->dynamicTable = begin;
            s.result->dynamicBytes = p.p_memsz;
            s.result->got = s.result->globalOffsetTable(begin, p.p_memsz, info->dlpi_addr);
        }
        return 1;
    }, &search);
#else
    (void)symbol;
#endif
    return result;
}
}
