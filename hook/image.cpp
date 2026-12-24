#include "image.h"

#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <cstring>

#include "inner.h"
#include "log.h"

namespace vinco {
namespace {

constexpr DWORD kLookEvery = 50;
constexpr size_t kMostModules = 1024;
constexpr char kDebugFile[] = "game_scarlett_master.pdb";

Image g_image;                          // written once, before g_base
std::atomic<uint8_t*> g_base{nullptr};  // null as long as g_image is not ready

template <class T>
bool read(uint64_t address, T& to) {
    return readMemory(reinterpret_cast<const void*>(address), &to, sizeof to);
}

struct Header {
    uint64_t base = 0, sections = 0;  // addresses
    IMAGE_NT_HEADERS64 nt;
    uint64_t size() const { return nt.OptionalHeader.SizeOfImage; }
    bool holds(uint64_t rva, uint64_t bytes) const { return rva && rva <= size() && bytes <= size() - rva; }
    IMAGE_DATA_DIRECTORY directory(int which) const {
        if (static_cast<DWORD>(which) >= nt.OptionalHeader.NumberOfRvaAndSizes) return {};
        return nt.OptionalHeader.DataDirectory[which];
    }
};

bool readHeader(HMODULE module, Header& h) {
    h.base = reinterpret_cast<uintptr_t>(module);
    IMAGE_DOS_HEADER dos;
    if (!h.base || !read(h.base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < static_cast<LONG>(sizeof dos)) return false;
    const uint64_t at = h.base + static_cast<uint32_t>(dos.e_lfanew);
    if (!read(at, h.nt) || h.nt.Signature != IMAGE_NT_SIGNATURE || h.nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    h.sections = at + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + h.nt.FileHeader.SizeOfOptionalHeader;
    return static_cast<uint64_t>(dos.e_lfanew) + sizeof h.nt <= h.size();
}

bool endsLike(const char* text, size_t length, const char* end) {
    const size_t n = std::strlen(end);
    return length >= n && _strnicmp(text + length - n, end, n) == 0;
}

// The debug directory names the file with the symbols: "RSDS", 20 bytes, the path.
bool debugFileIsGames(const Header& h) {
    const IMAGE_DATA_DIRECTORY dir = h.directory(IMAGE_DIRECTORY_ENTRY_DEBUG);
    if (!h.holds(dir.VirtualAddress, dir.Size)) return false;
    const size_t count = std::min<size_t>(dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY), 32);
    for (size_t i = 0; i < count; ++i) {
        IMAGE_DEBUG_DIRECTORY entry;
        if (!read(h.base + dir.VirtualAddress + i * sizeof entry, entry)) return false;
        constexpr uint32_t kPath = 24;
        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW || entry.SizeOfData <= kPath || !h.holds(entry.AddressOfRawData, entry.SizeOfData)) continue;
        char record[kPath + 520];
        const size_t bytes = std::min<size_t>(entry.SizeOfData, sizeof record);
        if (!readMemory(reinterpret_cast<const void*>(h.base + entry.AddressOfRawData), record, bytes) || std::memcmp(record, "RSDS", 4) != 0) continue;
        const size_t length = strnlen(record + kPath, bytes - kPath);
        if (length < bytes - kPath && endsLike(record + kPath, length, kDebugFile)) return true;
    }
    return false;
}

void nameOf(HMODULE module, wchar_t (&name)[MAX_PATH]) {
    if (!K32GetModuleBaseNameW(GetCurrentProcess(), module, name, MAX_PATH)) name[0] = 0;
}

bool isGame(HMODULE module, const Header& h) {
    if (debugFileIsGames(h)) return true;
    wchar_t name[MAX_PATH];
    nameOf(module, name);
    return layerNamesItGame(name);
}

}  // namespace

uint8_t* gameBase() { return g_base.load(std::memory_order_acquire); }
uint64_t gameSize() { return gameBase() ? g_image.size : 0; }
uint32_t gameBuild() { return gameBase() ? g_image.build : 0; }
bool knownBuild() { return gameBuild() == kKnownBuild; }
const Image& gameImage() { return g_image; }

bool readMemory(const void* from, void* to, size_t bytes) {
    if (!bytes) return true;
    // Windows copies as far as it gets, but `to` must stay as it is when not all can be read.
    char first[1024];
    SIZE_T done = 0;
    if (bytes <= sizeof first) {
        if (!ReadProcessMemory(GetCurrentProcess(), from, first, bytes, &done) || done != bytes) return false;
        std::memcpy(to, first, bytes);
        return true;
    }
    constexpr DWORD kReadable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    const auto start = reinterpret_cast<uintptr_t>(from), end = start + bytes;
    if (end < start) return false;
    for (uintptr_t at = start; at < end;) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof m)) return false;
        if (m.State != MEM_COMMIT || !(m.Protect & kReadable) || (m.Protect & PAGE_GUARD)) return false;
        at = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
    }
    return ReadProcessMemory(GetCurrentProcess(), from, to, bytes, &done) && done == bytes;
}

bool layerNamesItGame(const wchar_t* fileName) {
    for (const wchar_t* start : {L"victory-image-", L"darner-image-"})
        if (_wcsnicmp(fileName, start, wcslen(start)) == 0) return true;
    return false;
}

bool isGame(HMODULE module) {
    Header h;
    return readHeader(module, h) && isGame(module, h);
}

HMODULE pickGame(const HMODULE* modules, size_t count) {
    HMODULE best = nullptr;
    uint64_t most = kSmallestGame - 1;
    for (size_t i = 0; i < count; ++i) {
        Header h;
        if (readHeader(modules[i], h) && h.size() > most && isGame(modules[i], h)) best = modules[i], most = h.size();
    }
    return best;
}

bool useImage(HMODULE module) {
    Header h;
    if (!readHeader(module, h)) return false;
    Image found;
    found.base = reinterpret_cast<uint8_t*>(module);
    found.size = h.size();
    found.build = h.nt.FileHeader.TimeDateStamp;
    wchar_t name[MAX_PATH];
    nameOf(module, name);
    PlainText(found.name, sizeof found.name).add(name[0] ? name : L"no name");
    for (uint32_t i = 0; i < h.nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER s;
        if (!read(h.sections + i * sizeof s, s)) break;
        if (std::memcmp(s.Name, ".text\0\0", sizeof s.Name) != 0 || !h.holds(s.VirtualAddress, s.Misc.VirtualSize)) continue;
        found.text = found.base + s.VirtualAddress, found.textSize = s.Misc.VirtualSize;
        break;
    }
    const IMAGE_DATA_DIRECTORY functions = h.directory(IMAGE_DIRECTORY_ENTRY_EXCEPTION);
    if (h.holds(functions.VirtualAddress, functions.Size)) {
        found.functions = reinterpret_cast<const RUNTIME_FUNCTION*>(found.base + functions.VirtualAddress);
        found.functionCount = functions.Size / sizeof(RUNTIME_FUNCTION);
    }
    if (!found.textSize || !found.functionCount) {
        say("image: %s has no %s, so nothing can be found in it. VINCO stays off and the game is not touched", found.name, found.textSize ? "list of functions" : "code section");
        return false;
    }
    g_image = found;
    g_base.store(found.base, std::memory_order_release);
    say("image: %s at 0x%llX, %llu MB, build %u (%s)", found.name, static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(found.base)),
        static_cast<unsigned long long>(found.size >> 20), found.build,
        found.build == kKnownBuild ? "1.0.2.1, known" : "not known: what needs fixed addresses switches itself off");
    return true;
}

bool findGame(DWORD atMost) {
    static HMODULE modules[kMostModules];
    const ULONGLONG start = GetTickCount64();
    for (;;) {
        DWORD bytes = 0;
        if (K32EnumProcessModules(GetCurrentProcess(), modules, sizeof modules, &bytes))
            if (const HMODULE game = pickGame(modules, std::min<size_t>(bytes / sizeof(HMODULE), kMostModules))) {
                if (useImage(game)) return true;
                if (isGame(game)) return false;  // else it has gone away again
            }
        const ULONGLONG gone = GetTickCount64() - start;
        if (gone >= atMost) {
            say("image: the game did not appear within %llu s. VINCO stays off", static_cast<unsigned long long>(gone / 1000));
            return false;
        }
        Sleep(static_cast<DWORD>(std::min<ULONGLONG>(kLookEvery, atMost - gone)));
    }
}

}  // namespace vinco
