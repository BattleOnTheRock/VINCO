// Checked writes into the game's memory (menu/game_write.h), here into memory of this program: two regions side by side, each asked for by
// itself, so that Windows tells them apart as it does in the game. Never a byte outside, and across the border all of it or nothing.
#include "../menu/game_write.h"

#include "support/check.h"

namespace {
constexpr std::size_t kHalf = 0x10000;  // what Windows hands out at least at one address
uint8_t* g_first = nullptr;
uint8_t* second() { return g_first + kHalf; }
bool twoRegions() {
    for (int tries = 0; tries < 20; ++tries) {
        void* const free = VirtualAlloc(nullptr, 2 * kHalf, MEM_RESERVE, PAGE_NOACCESS);
        if (!free) return false;
        VirtualFree(free, 0, MEM_RELEASE);
        void* const a = VirtualAlloc(free, kHalf, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        void* const b = VirtualAlloc(static_cast<uint8_t*>(free) + kHalf, kHalf, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (a == free && b) return g_first = static_cast<uint8_t*>(a), true;
        if (a) VirtualFree(a, 0, MEM_RELEASE);
        if (b) VirtualFree(b, 0, MEM_RELEASE);
    }
    return false;
}
void protect(void* at, DWORD how, std::size_t size = kHalf) {
    DWORD old = 0;
    VirtualProtect(at, size, how, &old);
}
void fresh() {
    protect(g_first, PAGE_READWRITE), protect(second(), PAGE_READWRITE);
    memset(g_first, 0x11, kHalf), memset(second(), 0x11, kHalf);
    g_writable.clear();
}
bool all(const uint8_t* from, std::size_t size, uint8_t is) {
    for (std::size_t i = 0; i < size; ++i) if (from[i] != is) return false;
    return true;
}
bool write(uint8_t* at, std::size_t size) {
    const std::vector<uint8_t> data(size, 0x22);
    return writeGameBytes(reinterpret_cast<uintptr_t>(at), data.data(), size);
}
}  // namespace

int main() {
    if (!twoRegions()) return vtest::skip("gamewritetest", "Windows gave no two regions side by side");
    MEMORY_BASIC_INFORMATION mbi{};
    VirtualQuery(g_first, &mbi, sizeof mbi);
    check("these are two regions for Windows", mbi.RegionSize == kHalf);

    fresh();
    check("inside one region", write(g_first + 100, 50) && all(g_first + 100, 50, 0x22) && g_first[99] == 0x11 && g_first[150] == 0x11);
    check("the region is remembered", g_writable.size() == 1 && g_writable[0].from == reinterpret_cast<uintptr_t>(g_first) && g_writable[0].to == g_writable[0].from + kHalf);
    check("up to its last byte", write(second() - 8, 8) && all(second() - 8, 8, 0x22) && *second() == 0x11 && g_writable.size() == 1);

    fresh();
    check("across the border", write(second() - 20, 30) && all(second() - 20, 30, 0x22) && second()[-21] == 0x11 && second()[10] == 0x11);
    check("both are remembered as one, from the page of the write on", g_writable.size() == 1 && g_writable[0].from == reinterpret_cast<uintptr_t>(second()) - 4096 && g_writable[0].to == reinterpret_cast<uintptr_t>(second()) + kHalf);
    check("the next one across goes the fast way", write(second() - 40, 80) && all(second() - 40, 80, 0x22) && g_writable.size() == 1);
    fresh();
    check("across, several pages on either side", write(second() - 9000, 18000) && all(second() - 9000, 18000, 0x22) && second()[-9001] == 0x11 && second()[9000] == 0x11);

    for (const DWORD how : {DWORD(PAGE_READONLY), DWORD(PAGE_NOACCESS), DWORD(PAGE_READWRITE | PAGE_GUARD)}) {
        fresh();
        protect(second(), how);
        const bool said = write(second() - 20, 30);
        protect(second(), PAGE_READWRITE);
        check("the second region cannot be written: not one byte of the first is", !said && all(second() - 20, 30, 0x11) && g_writable.empty());
    }
    fresh();
    protect(g_first, PAGE_READONLY);
    const bool first = write(second() - 20, 30);
    protect(g_first, PAGE_READWRITE);
    check("the first region cannot be written", !first && all(second() - 20, 30, 0x11));

    // the way across alone, with a page that became read-only after the check
    fresh();
    protect(second() + 4096, PAGE_READONLY, 4096);
    const std::vector<uint8_t> data(12000, 0x22);
    const bool late = writeAcross(reinterpret_cast<uintptr_t>(second() - 5000), data.data(), data.size());
    protect(second(), PAGE_READWRITE);
    check("a page that refuses in the middle: what stood before it is back", !late && all(second() - 5000, 12000, 0x11));
    protect(g_first, PAGE_NOACCESS);
    const bool unread = writeAcross(reinterpret_cast<uintptr_t>(second() - 20), data.data(), 30);
    protect(g_first, PAGE_READWRITE);
    check("cannot be read either: nothing happens", !unread && all(second() - 20, 30, 0x11));

    fresh();
    check("remembered, but read-only by now: false, no crash", write(g_first, 4));
    protect(g_first, PAGE_READONLY);
    check("... and the second try says so", !write(g_first, 4));
    fresh();
    VirtualFree(second(), 0, MEM_RELEASE);
    check("the second region is gone", !write(second() - 20, 30) && all(second() - 20, 20, 0x11));
    check("no memory there at all", !write(second() + 100, 4));
    VirtualFree(g_first, 0, MEM_RELEASE);

    // what it is all about: this program, which has the whole of it, brings in no function for writing into other programs
    uint8_t* const base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
    const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    int names = 0, writes = 0;
    for (const auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); dir.Size && d->Name; ++d)
        for (const auto* t = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk); t->u1.AddressOfData; ++t)
            if (!IMAGE_SNAP_BY_ORDINAL(t->u1.Ordinal)) ++names, writes += !strcmp(reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + t->u1.AddressOfData)->Name, "WriteProcessMemory");
    check("no import of WriteProcessMemory", names > 0 && writes == 0);
    return vtest::finish("gamewritetest");
}
