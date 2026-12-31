// A checked write into the game's memory. Windows is asked once for each range that is written to and never again: under the layer that
// question costs milliseconds, and the garage lists are swapped at every pause menu (46 to 124 ms menu ticks in the log of 2026-12-19).
// After that a write is a plain copy that also survives a range that went away or became read-only meanwhile. No native in here;
// tests/gamewritetest.cpp writes into memory of its own.
#pragma once
#include <windows.h>
#include <malloc.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

inline bool sehWriteBytes(uint64_t address, const void* data, std::size_t size) {
    DWORD code = 0;
    __try {
        memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(address)), data, size);
        return true;
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
        return false;
    }
}
struct WritableRegion { uint64_t from = 0, to = 0; };
inline std::vector<WritableRegion> g_writable;

// Across the border of two regions, both known to take a write: all of it or nothing. In pieces that end with a memory page, because a
// page takes a write as a whole or not at all; when one refuses, the pieces before it get their old bytes back.
inline bool writeAcross(uint64_t address, const uint8_t* data, std::size_t size) {
    constexpr uint64_t kPage = 4096;
    std::vector<uint8_t> old(size);
    if (!sehWriteBytes(reinterpret_cast<uintptr_t>(old.data()), reinterpret_cast<const void*>(static_cast<uintptr_t>(address)), size)) return false;
    const auto piece = [&](std::size_t at) { return static_cast<std::size_t>(std::min<uint64_t>(size - at, kPage - (address + at) % kPage)); };
    for (std::size_t at = 0, next = 0; at < size; at = next) {
        next = at + piece(at);
        if (sehWriteBytes(address + at, data + at, next - at)) continue;
        for (std::size_t back = 0; back < at; back += piece(back)) sehWriteBytes(address + back, old.data() + back, piece(back));
        return false;
    }
    return true;
}
inline bool writeGameBytes(uint64_t address, const void* data, std::size_t size) {
    for (const WritableRegion& r : g_writable)
        if (address >= r.from && address + size <= r.to) return sehWriteBytes(address, data, size);
    // Region after region, until the last byte lies in one: each must be there, writable and no guard page, before anything is written.
    WritableRegion all;
    bool across = false;
    do {
        MEMORY_BASIC_INFORMATION mbi{};
        const uint64_t at = all.to ? all.to : address;
        if (!VirtualQuery(reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(at)), &mbi, sizeof(mbi))) return false;
        if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) || !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY))) return false;
        across = all.to != 0;
        const uint64_t from = reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if (!across) all.from = from;
        all.to = from + mbi.RegionSize;
    } while (address + size > all.to);
    if (g_writable.size() >= 64) g_writable.erase(g_writable.begin());
    g_writable.push_back(all);
    return across ? writeAcross(address, static_cast<const uint8_t*>(data), size) : sehWriteBytes(address, data, size);
}
