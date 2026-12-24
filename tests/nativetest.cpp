// hook/image.cpp and hook/natives.cpp without a running game: the names, the game found among modules, the handlers found in a made-up image
// and in the game's own file, and calls of natives that work, fault, take the game's lock and run out of stack.
//   nativetest [<the game's exe>] [--addresses <id, name, address with tabs between>]
// Without a path the file is the one VINCO_GAME_EXE names; is there none, that part is left out. Exit code 2: a path that cannot be opened.
#include "../hook/natives.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "support/check.h"

using namespace vinco;

// ---- what both parts need of the hook -----------------------------------------------------------------------------------------------
static std::mutex g_linesLock;
static std::vector<std::string> g_lines;
static thread_local bool t_script = false;
static const char* g_doing = "";
namespace vinco {
void say(const char* format, ...) {
    char text[2000];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    const std::lock_guard<std::mutex> hold(g_linesLock);
    g_lines.emplace_back(text);
}
bool inScript() { return t_script; }
const char* doing() { return g_doing; }
}  // namespace vinco

static int said(const std::string& part, const std::string& also = "") {
    int n = 0;
    for (const std::string& l : g_lines) n += l.find(part) != std::string::npos && l.find(also) != std::string::npos;
    return n;
}
static std::string lastLine() { return g_lines.empty() ? "no line" : g_lines.back(); }
static std::string hex(uint64_t v) {
    char s[32];
    std::snprintf(s, sizeof s, "0x%llX", static_cast<unsigned long long>(v));
    return s;
}
static std::string number(long long v) { return std::to_string(v); }

// ---- names --------------------------------------------------------------------------------------------------------------------------
static void names() {
    int count = 0;
    const NativeLine* const all = nativeLines(&count);
    check("names: 6,829 natives", count == 6829 && all, number(count));
    int wrong = 0;
    std::set<uint64_t> ids;
    for (int i = 0; i < count; ++i) wrong += nativeLine(all[i].id) != &all[i] || nativeNamed(all[i].name) != &all[i] || !ids.insert(all[i].id).second;
    check("names: each one is found by its id and by its name", wrong == 0, number(wrong));
    const NativeLine* const l = nativeNamed("SET_ENTITY_COORDS");
    check("names: SET_ENTITY_COORDS", l && l->id == 0xF9F5FD94F97BC258ull && !std::strcmp(l->takes, "evbbbbf") && !*l->gives);
    check("names: what is not there", !nativeNamed("SET_ENTITY_COORD") && !nativeNamed("set_entity_coords") && !nativeNamed("") && !nativeNamed(nullptr) &&
                                          !nativeNamed("~") && !nativeLine(0) && !nativeLine(0x1111) && !nativeLine(~0ull));
    for (const uint64_t id : {kPlayerPedId, kGetFrameCount, kGetIdOfThisThread, kGetGameTimer})
        check("names: the tick's own " + hex(id), nativeLine(id) != nullptr);
    check("names: which they are", !std::strcmp(nativeLine(kPlayerPedId)->name, "PLAYER_PED_ID") && !std::strcmp(nativeLine(kGetGameTimer)->name, "GET_GAME_TIMER") &&
                                       !std::strcmp(nativeLine(kGetFrameCount)->name, "GET_FRAME_COUNT") &&
                                       !std::strcmp(nativeLine(kGetIdOfThisThread)->name, "GET_ID_OF_THIS_THREAD"));
    const struct { const char* letter; int cells; } kCells[] = {{"v", 2}, {"e", 2}, {"i", 1}, {"h", 1}, {"f", 1}, {"b", 1}, {"a", 1}, {"", 0}, {"c4", 4},
                                                                {"c", 1}, {"c0", 1}, {"c12", 12}, {"vi", 2}, {"iv", 1}, {"c3i", 3}};
    for (const auto& c : kCells) check(std::string("cells of '") + c.letter + "'", cellsOf(c.letter) == c.cells, number(cellsOf(c.letter)));
    check("cells of nothing", cellsOf(nullptr) == 0);
    int letters = 0;
    for (int i = 0; i < count; ++i) {
        for (const char* c = all[i].takes; *c; ++c) letters += !std::strchr("ihfbaev", *c);
        letters += *all[i].gives && !std::strchr("ihfbaevc", *all[i].gives);
    }
    check("names: only letters we know", letters == 0, number(letters));
}

// ---- made-up images -------------------------------------------------------------------------------------------------------------------
// Laid out as in memory, so the places in the file and in memory are the same.
struct Made {
    uint8_t* base = nullptr;
    uint32_t size, text = 0x1000, textSize, functions = 0, count = 0;
    static constexpr uint32_t kNt = 0x80;

    explicit Made(uint32_t bytes = 0x20000, const char* section = ".text", uint32_t claims = 0) : size(bytes), textSize(bytes - 0x8000) {
        base = static_cast<uint8_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
        dos->e_magic = IMAGE_DOS_SIGNATURE, dos->e_lfanew = kNt;
        nt()->Signature = IMAGE_NT_SIGNATURE;
        nt()->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64, nt()->FileHeader.NumberOfSections = 2, nt()->FileHeader.TimeDateStamp = 1234567890;
        nt()->FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER64);
        nt()->OptionalHeader.Magic = IMAGE_NT_OPTIONAL_HDR64_MAGIC, nt()->OptionalHeader.SizeOfImage = claims ? claims : bytes;
        nt()->OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
        IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt());
        std::memcpy(s[0].Name, ".text2", 6), s[0].VirtualAddress = 0x800, s[0].Misc.VirtualSize = 0x100;  // a longer name is another one
        std::memcpy(s[1].Name, section, std::min<size_t>(std::strlen(section), 8)), s[1].VirtualAddress = text, s[1].Misc.VirtualSize = textSize;
        std::memset(base + text, 0xCC, textSize);
        functions = bytes - 0x7000;
        directory(IMAGE_DIRECTORY_ENTRY_EXCEPTION) = {functions, 0};
    }
    ~Made() { free(); }
    Made(const Made&) = delete;
    Made& operator=(const Made&) = delete;
    void free() {
        if (base) VirtualFree(base, 0, MEM_RELEASE);
        base = nullptr;
    }
    IMAGE_NT_HEADERS64* nt() const { return reinterpret_cast<IMAGE_NT_HEADERS64*>(base + kNt); }
    IMAGE_DATA_DIRECTORY& directory(int which) const { return nt()->OptionalHeader.DataDirectory[which]; }
    HMODULE module() const { return reinterpret_cast<HMODULE>(base); }
    void function(uint32_t from, uint32_t to, uint32_t unwind = 0) {
        reinterpret_cast<RUNTIME_FUNCTION*>(base + functions)[count++] = {from, to, {unwind}};
        directory(IMAGE_DIRECTORY_ENTRY_EXCEPTION).Size = count * sizeof(RUNTIME_FUNCTION);
    }
    void bytes(uint32_t at, std::initializer_list<int> code) {
        for (const int b : code) base[at++] = static_cast<uint8_t>(b);
    }
    template <class T>
    void set(uint32_t at, T value) { std::memcpy(base + at, &value, sizeof value); }
    void debugFile(const char* path, bool closed = true, const char* mark = "RSDS") {
        constexpr uint32_t kDirectory = 0x400, kRecord = 0x500;
        auto* d = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(base + kDirectory);
        std::memset(d, 0, 3 * sizeof *d);
        const auto length = static_cast<uint32_t>(std::strlen(path));
        d[0].Type = IMAGE_DEBUG_TYPE_POGO, d[0].SizeOfData = 100, d[0].AddressOfRawData = 0x700;
        d[1].Type = IMAGE_DEBUG_TYPE_CODEVIEW, d[1].SizeOfData = 24 + length + (closed ? 1 : 0), d[1].AddressOfRawData = kRecord;
        directory(IMAGE_DIRECTORY_ENTRY_DEBUG) = {kDirectory, 2 * sizeof *d};
        std::memset(base + kRecord, 'x', 0x200);
        std::memcpy(base + kRecord, mark, 4), std::memcpy(base + kRecord + 24, path, length);
        if (closed) base[kRecord + 24 + length] = 0;
    }
    // compare the count; js to a side path that writes the id
    void handler(uint32_t at, uint64_t id, bool longBranch = false, uint32_t side = 0, uint32_t length = 0x80, int before = 6, int between = 3) {
        uint32_t p = at;
        for (int i = 0; i < before; ++i) base[p++] = 0x90;
        bytes(p, {0x83, 0x79, 0x10, 0x00}), p += 4;
        for (int i = 0; i < between; ++i) base[p++] = 0x90;
        if (!side) side = at + 0x60;
        if (longBranch) bytes(p, {0x0F, 0x88}), set(p + 2, static_cast<int32_t>(side) - static_cast<int32_t>(p + 6));
        else base[p] = 0x78, base[p + 1] = static_cast<uint8_t>(side - (p + 2));
        bytes(side, {0x48, 0x8B, 0x0E, 0x48, 0xB8}), set(side + 5, id);
        function(at, at + length);
    }
};

static void image() {
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    check("game: kernel32.dll is not it", !isGame(kernel) && !isGame(nullptr) && !isGame(GetModuleHandleW(nullptr)));
    check("game: the names two layers give it", layerNamesItGame(L"victory-image-12ab.dll") && layerNamesItGame(L"Darner-Image-7.dll") &&
                                                    !layerNamesItGame(L"larp-image-7.dll") && !layerNamesItGame(L"image-victory-image-1") && !layerNamesItGame(L""));
    Made a;
    check("game: no debug file, no name", !isGame(a.module()));
    const struct { const char* path; bool closed; const char* mark; bool is; } kFiles[] = {
        {"X:\\build\\game_scarlett_master.pdb", true, "RSDS", true}, {"D:/GAME_Scarlett_Master.PDB", true, "RSDS", true}, {"game_scarlett_master.pdb", true, "RSDS", true},
        {"X:\\game_scarlett_master.pdb.bak", true, "RSDS", false},   {"X:\\game_scarlett_master.pdb", false, "RSDS", false}, {"X:\\game_scarlett_master.pdb", true, "NB10", false},
        {"master.pdb", true, "RSDS", false},                         {"", true, "RSDS", false}};
    for (const auto& f : kFiles) {
        a.debugFile(f.path, f.closed, f.mark);
        check(std::string("game: debug file '") + f.path + "' " + f.mark + (f.closed ? "" : " without its end"), isGame(a.module()) == f.is);
    }
    a.debugFile("X:\\game_scarlett_master.pdb");
    reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(a.base + 0x400)[1].AddressOfRawData = 0x7FFFFFF0;
    check("game: a record outside of the image is not read", !isGame(a.module()));

    Made small(0x20000, ".text", 63u << 20), big(0x20000, ".text", 64u << 20), bigger(0x20000, ".text", 240u << 20), other(0x20000, ".text", 500u << 20);
    for (Made* m : {&small, &big, &bigger}) m->debugFile("X:\\game_scarlett_master.pdb");
    const auto pick = [](std::initializer_list<const Made*> made) {
        std::vector<HMODULE> m{GetModuleHandleW(L"ntdll.dll"), nullptr};
        for (const Made* one : made) m.push_back(one->module());
        return pickGame(m.data(), m.size());
    };
    check("game: nothing below 64 MB", pick({&small, &other}) == nullptr);
    check("game: from 64 MB on", pick({&small, &big, &other}) == big.module());
    check("game: the largest one", pick({&big, &bigger, &small}) == bigger.module() && pick({&bigger, &big}) == bigger.module());
    const HMODULE gone = big.module();
    big.free();
    check("game: a module that goes away meanwhile", pickGame(&gone, 1) == nullptr && !isGame(gone) && !useImage(gone));

    g_lines.clear();
    Made noText(0x20000, ".code");
    noText.function(0x1000, 0x1100);
    check("game: an image without .text", !useImage(noText.module()) && said("no code section") == 1 && !gameBase(), lastLine());
    Made noFunctions;
    check("game: an image without a list of functions", !useImage(noFunctions.module()) && said("no list of functions") == 1 && !gameBase(), lastLine());
    Made broken;
    broken.nt()->OptionalHeader.NumberOfRvaAndSizes = 2;
    check("game: a header without these directories", !useImage(broken.module()));
    broken.nt()->Signature = 0;
    check("game: not an image", !useImage(broken.module()) && !gameBase() && !gameSize() && !gameBuild() && !knownBuild());
    Made endless;
    endless.function(0x1000, 0x1100);
    endless.directory(IMAGE_DIRECTORY_ENTRY_EXCEPTION).Size = 0xFFFFFFF0;
    check("game: a list of functions that is longer than the image", !useImage(endless.module()));

    const ULONGLONG from = GetTickCount64();
    check("game: it does not come", !findGame(120) && GetTickCount64() - from >= 100 && said("did not appear") == 1, lastLine());
}

static void memory() {
    auto* m = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x5000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    for (int i = 0; i < 0x5000; ++i) m[i] = static_cast<uint8_t>(i * 7);
    DWORD old;
    VirtualProtect(m + 0x3000, 0x1000, PAGE_NOACCESS, &old);
    VirtualProtect(m + 0x4000, 0x1000, PAGE_READWRITE | PAGE_GUARD, &old);
    std::vector<uint8_t> to(0x5000, 0xEE);
    const auto untouched = [&] { return std::all_of(to.begin(), to.end(), [](uint8_t b) { return b == 0xEE; }); };
    check("memory: over the edge nothing is written, small", !readMemory(m + 0x2FF8, to.data(), 16) && untouched());
    check("memory: over the edge nothing is written, large", !readMemory(m + 0x100, to.data(), 0x3000) && untouched());
    check("memory: nothing there", !readMemory(nullptr, to.data(), 8) && !readMemory(reinterpret_cast<void*>(0x650), to.data(), 8) && !readMemory(m + 0x3000, to.data(), 1) &&
                                       !readMemory(reinterpret_cast<void*>(~0ull - 100), to.data(), 4000) && untouched());
    check("memory: a guard page is not read", !readMemory(m + 0x4000, to.data(), 2000) && untouched());
    check("memory: up to the edge", readMemory(m + 0x2FF8, to.data(), 8) && !std::memcmp(to.data(), m + 0x2FF8, 8) && to[8] == 0xEE);
    check("memory: large", readMemory(m, to.data(), 0x3000) && !std::memcmp(to.data(), m, 0x3000) && to[0x3000] == 0xEE);
    check("memory: no bytes", readMemory(nullptr, nullptr, 0));
    VirtualFree(m, 0, MEM_RELEASE);
}

// ---- the search for handlers -----------------------------------------------------------------------------------------------------------
static uint64_t foundAt(const NativeScan& s, const Made& m, uint64_t id) {  // 0: not found
    for (const FoundNative& n : s.natives)
        if (n.id == id) return static_cast<uint64_t>(reinterpret_cast<uint8_t*>(n.handler) - m.base);
    return 0;
}
static void search() {
    Made m;
    constexpr uint64_t kId = 0x1000000000000000ull;
    const uint32_t end = m.text + m.textSize;
    m.handler(0x1000, kId + 1);
    m.handler(0x1100, kId + 2, true);
    m.handler(0x1200, kId + 3, true, 0x1010 + 0x3000);                 // the side path far away
    m.handler(0x1300, kId + 4), m.handler(0x1400, kId + 4);            // the same id twice
    m.handler(0x1500, kId + 5, false, 0, 0x0F);                        // a function too short to be one
    m.handler(0x1600, kId + 6, false, 0, 0x80, 0x4F);                  // the compare begins at the last place that is looked at
    m.handler(0x1700, kId + 7, true, 0x17C0, 0xC0, 0x50);              // one behind it
    m.handler(0x1800, kId + 8, false, 0, 0x80, 6, 11);                 // the branch at the last place behind the compare
    m.handler(0x1900, kId + 9, false, 0, 0x80, 6, 12);                 // one behind it
    m.handler(0x1A00, kId + 10, true, end - 24);                       // the side path ends with the code
    m.handler(0x1B00, kId + 11, true, 0x5000);
    m.set<int32_t>(0x1B00 + 6 + 4 + 3 + 2, static_cast<int32_t>(end - 23) - static_cast<int32_t>(0x1B00 + 6 + 4 + 3 + 6));  // one byte too near to the end
    m.handler(0x1C00, kId + 12, true, 0x5100);
    m.set<int32_t>(0x1C00 + 6 + 4 + 3 + 2, 0x7FFFFFFF);                // leads out of the image
    m.handler(0x1D00, kId + 13), m.bytes(0x1D60, {0x49, 0xBF}), m.set(0x1D62, kId + 14);  // another register, right at the beginning
    m.handler(0x1E00, kId + 15), m.bytes(0x1E60, {0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x48, 0xB9});
    m.set(0x1E6F, kId + 16);                                           // the last place where the id may begin
    m.handler(0x1F00, kId + 17), std::memset(m.base + 0x1F60, 0x90, 0x20);  // no id
    m.handler(0x2000, kId + 18), m.bytes(0x2006, {0x83, 0x79, 0x10, 0x01}); // compared with 1
    m.function(0x100, 0x200), m.function(end - 0x10, end + 0x10), m.function(0x3000, 0x2F00), m.function(0xFFFFFF00, 0xFFFFFFF0);  // outside, or upside down
    check("search: the image is taken", useImage(m.module()) && gameBase() == m.base && gameSize() == m.size && gameBuild() == 1234567890 && !knownBuild() && said("1234567890") == 1);
    const NativeScan s = scanNatives(gameImage());
    const struct { int id; uint32_t at; const char* what; } kWanted[] = {
        {1, 0x1000, "short branch"}, {2, 0x1100, "long branch"}, {3, 0x1200, "side path far away"}, {4, 0, "an id twice"}, {5, 0, "too short"},
        {6, 0x1600, "compare at the last place"}, {7, 0, "compare too late"}, {8, 0x1800, "branch at the last place"}, {9, 0, "branch too late"},
        {10, 0x1A00, "side path at the very end"}, {11, 0, "side path cut off"}, {12, 0, "side path outside"}, {13, 0, "overwritten"},
        {14, 0x1D00, "id in r15 at the start"}, {15, 0, "overwritten"}, {16, 0x1E00, "id at the last place"}, {17, 0, "no id"}, {18, 0, "compared with another number"}};
    for (const auto& w : kWanted) check(std::string("search: ") + w.what, foundAt(s, m, kId + static_cast<uint64_t>(w.id)) == w.at, hex(foundAt(s, m, kId + static_cast<uint64_t>(w.id))));
    check("search: how many", s.natives.size() == 8 && s.doubles == 1 && s.fault == 0 && s.functions == m.count, number(static_cast<long long>(s.functions)));

    Image broken = gameImage();
    broken.functionCount = 0x100000;  // runs out of the memory
    check("search: a fault ends it and nothing else", scanNatives(broken).fault == EXCEPTION_ACCESS_VIOLATION);
    check("search: no image", scanNatives(Image{}).natives.empty());
}

// ---- the game's own file ----------------------------------------------------------------------------------------------------------------
static bool readAddresses(const char* path, std::map<uint64_t, uint64_t>& out) {
    std::ifstream in(path);
    std::string line;
    std::getline(in, line);
    while (std::getline(in, line)) {
        const size_t last = line.find_last_of('\t');
        if (last != std::string::npos) out[std::strtoull(line.c_str(), nullptr, 16)] = std::strtoull(line.c_str() + last + 1, nullptr, 16);
    }
    return !out.empty();
}
static int gameFile(const wchar_t* path, const char* addresses) {
    const HMODULE file = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!file) {
        std::printf("cannot open %ls (error %lu)\n", path, GetLastError());
        return 2;
    }
    const auto module = reinterpret_cast<HMODULE>(reinterpret_cast<uintptr_t>(file) & ~static_cast<uintptr_t>(3));  // the lowest bits are flags
    check("the game's file: recognised", isGame(module) && pickGame(&module, 1) == module);
    check("the game's file: taken, known build", useImage(module) && knownBuild() && gameBuild() == 1794606036u, lastLine());
    const auto from = std::chrono::steady_clock::now();
    const NativeScan s = scanNatives(gameImage());
    std::printf("      the search took %lld ms\n", static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count()));
    check("the game's file: 6,820 natives, none double", s.natives.size() == 6820 && !s.doubles && !s.fault, number(static_cast<long long>(s.natives.size())));
    check("the game's file: 299,257 functions", s.functions == 299257, number(static_cast<long long>(s.functions)));

    std::map<uint64_t, uint64_t> found;
    uint64_t sum = 0xCBF29CE484222325ull;  // FNV-1a over id and address, in the order of the ids
    for (const FoundNative& n : s.natives) {
        const uint64_t at = static_cast<uint64_t>(reinterpret_cast<uint8_t*>(n.handler) - gameBase());
        found[n.id] = at;
        for (const uint64_t v : {n.id, at})
            for (int i = 0; i < 64; i += 8) sum = (sum ^ (v >> i & 0xFF)) * 0x100000001B3ull;
    }
    check("the game's file: the checksum of all ids and addresses", sum == 0x7FE34D88578A693Dull, hex(sum));
    if (addresses) {
        std::map<uint64_t, uint64_t> wanted;
        check("the game's file: the list of addresses can be read", readAddresses(addresses, wanted) && wanted.size() == 6820, addresses);
        int same = 0;
        for (const auto& w : wanted) same += found.count(w.first) && found[w.first] == w.second;
        check("the game's file: every address as in the list", same == 6820 && found.size() == wanted.size(), number(same) + " of 6820");
    }
    const std::map<const char*, uint64_t> kSome = {{"PLAYER_PED_ID", 0x4504480}, {"GET_FRAME_COUNT", 0x3E85700}, {"SET_ENTITY_COORDS", 0x3C13760}, {"GET_GAME_TIMER", 0x3E85810}};
    for (const auto& w : kSome) check(std::string("the game's file: ") + w.first, found[nativeNamed(w.first)->id] == w.second, hex(found[nativeNamed(w.first)->id]));
    std::set<uint64_t> missing;
    int count = 0;
    const NativeLine* const all = nativeLines(&count);
    for (int i = 0; i < count; ++i)
        if (!found.count(all[i].id)) missing.insert(all[i].id);
    check("the game's file: the nine without a handler of this shape",
          missing == std::set<uint64_t>{0x05F33D59170214EA, 0x0FB59CA149FB9AD1, 0x1E250D26787BFAE6, 0x532057B50B55360F, 0x883D8E165F579543, 0x883D8E175F579543, 0x883D8E185F579543,
                                        0xA45AD5720492E7C4, 0xC20A8681434F3F40},
          number(static_cast<long long>(missing.size())));

    bindNatives(s.natives.data(), s.natives.size());
    check("the game's file: bound", hasNative(kPlayerPedId) == 1 && reinterpret_cast<uint8_t*>(handlerOf(kPlayerPedId)) == gameBase() + 0x4504480 && !hasNative(0x1111));
    vhguard::Lock lock;
    int agreed = 0;
    const bool there = findGameLock(lock, agreed);
    const auto place = [](uintptr_t p) { return p - reinterpret_cast<uintptr_t>(gameBase()); };
    check("the game's file: the lock around the natives",
          there && agreed == 256 && place(lock.object) == 0xAAD44E0 && place(reinterpret_cast<uintptr_t>(lock.take)) == 0x4B40 && place(reinterpret_cast<uintptr_t>(lock.give)) == 0x4D9DAB0,
          number(agreed) + " handlers, " + hex(place(lock.object)));

    // The rest of the test makes its own game.
    std::vector<FoundNative> none = s.natives;
    for (FoundNative& n : none) n.handler = nullptr;
    bindNatives(none.data(), none.size());
    check("the game's file: taken back", !hasNative(kPlayerPedId) && !handlerOf(kPlayerPedId));
    FreeLibrary(file);
    return 0;
}

// ---- a game whose natives can be called --------------------------------------------------------------------------------------------------
// The handlers have the shape of the real ones: they take the lock, do their work, give it back; asked with a negative count they write
// their id. The lock has the game's layout, its two functions begin with the game's bytes.
struct alignas(16) GameLock {
    std::atomic<uint64_t> state;  // high half the owner, low half holders and waiters
    uint64_t pad;
    uint32_t depth, a, b, spin;
};
static GameLock* g_lock;
static std::atomic<uint32_t> g_nextIndex{7};
static thread_local uint32_t t_index = 0;
static void __fastcall takeBody(GameLock* l) {
    if (!t_index) t_index = g_nextIndex++;
    if ((l->state.load() >> 32) == t_index) {
        ++l->depth;
        return;
    }
    for (uint64_t none = 0xFFFFFFFF00000000ull; !l->state.compare_exchange_strong(none, (static_cast<uint64_t>(t_index) << 32) + 1); none = 0xFFFFFFFF00000000ull) Sleep(0);
    l->depth = 1;
}
static bool othersGetIt(DWORD ms) {
    std::atomic<bool> got{false};
    std::thread([&] {
        t_index = g_nextIndex++;
        for (const ULONGLONG end = GetTickCount64() + ms; !got && GetTickCount64() < end; Sleep(1)) {
            uint64_t none = 0xFFFFFFFF00000000ull;
            if (g_lock->state.compare_exchange_strong(none, (static_cast<uint64_t>(t_index) << 32) + 1)) got = true, g_lock->state = 0xFFFFFFFF00000000ull;
        }
    }).join();
    return got;
}

static struct Got {
    int calls = 0;
    uint64_t cells[kMostCells] = {};
    int32_t count = 0, resultCount = 0;
    bool aligned = false, empty = true;  // empty: the results were zero before
    uint64_t running = 0;
} g_got;
static std::atomic<int> g_mode{0};
enum Mode { kEcho, kRead, kWrite, kRun, kThrow, kOverflow, kVector, kNegative, kBool, kAll, kScribble };
static volatile int g_deep = 0;
#pragma warning(push)
#pragma warning(disable : 4717)  // without end, on purpose
__declspec(noinline) static int deeper(int n) {
    volatile char room[4000];
    room[n % 4000] = static_cast<char>(n);
    return deeper(n + 1) + room[(n * 7) % 4000] + g_deep;
}
#pragma warning(pop)

static void __fastcall work(NativeCall* c) {
    ++g_got.calls;
    std::memcpy(g_got.cells, c->cells, sizeof g_got.cells);
    g_got.count = c->count, g_got.resultCount = c->resultCount, g_got.running = runningNative();
    g_got.aligned = !(reinterpret_cast<uintptr_t>(c->cells) & 15) && !(reinterpret_cast<uintptr_t>(c->results) & 15);
    g_got.empty = std::all_of(c->results, c->results + kResultCells, [](uint64_t v) { return !v; });
    switch (g_mode) {
        case kEcho: c->results[0] = c->cells[0] + 1; break;
        case kRead: c->results[0] = 77, c->results[1] = *reinterpret_cast<volatile uint64_t*>(0x650); break;
        case kWrite: *reinterpret_cast<volatile int*>(0x10) = 1; break;
        case kRun: reinterpret_cast<void (*)()>(0x20)(); break;
        case kThrow: throw 5;
        case kOverflow: c->results[0] = static_cast<uint64_t>(deeper(1)); break;
        case kVector: {
            const float v[4] = {1.5f, -2.f, 3.25f, 0.f};
            _mm_store_ps(reinterpret_cast<float*>(c->results), _mm_loadu_ps(v));  // faults when the place is not at a multiple of 16
            break;
        }
        case kNegative: c->results[0] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(-5))); break;
        case kBool: c->results[0] = 0xABCDEF01; break;
        case kAll: for (int i = 0; i < kResultCells; ++i) c->results[i] = static_cast<uint64_t>(i) + 100; break;
        case kScribble: for (int i = 0; i < kMostCells; ++i) c->cells[i] = ~0ull; break;
    }
}

constexpr uint64_t kNative = 0x7700000000000000ull, kUnlisted = kNative + 5;
static const uint64_t kKnown = 0xF9F5FD94F97BC258ull;  // SET_ENTITY_COORDS
struct Game : Made {
    static constexpr uint32_t kTakeAt = 0x9000, kGiveAt = 0x9100, kLockAt = 0x19F00, kUnwindAt = 0xA00;
    uint32_t reserved = 0;  // place in the list of functions
    void call(uint32_t& p, void* function) { bytes(p, {0x48, 0xB8}), set(p + 2, reinterpret_cast<uint64_t>(function)), bytes(p + 10, {0xFF, 0xD0}), p += 12; }
    void lead(uint32_t at, uint32_t to) { set(at, static_cast<int32_t>(to) - static_cast<int32_t>(at + 4)); }
    void real(uint32_t at, uint64_t id) {
        bytes(at, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x3D});       // push, push, sub, cmp, mov rsi rcx, js
        bytes(at + 15, {0x48, 0x8D, 0x3D}), lead(at + 18, kLockAt), bytes(at + 22, {0x48, 0x89, 0xF9, 0xE8}), lead(at + 26, kTakeAt);  // lea rdi lock; call take
        uint32_t p = at + 30;
        bytes(p, {0x48, 0x89, 0xF1}), p += 3, call(p, reinterpret_cast<void*>(work));
        bytes(p, {0x48, 0x89, 0xF9, 0x48, 0x83, 0xC4, 0x38, 0x5F, 0x5E, 0xE9}), lead(p + 10, kGiveAt);               // jmp give
        p = at + 15 + 0x3D;
        bytes(p, {0x48, 0x8B, 0x0E, 0x48, 0xB8}), set(p + 5, id), bytes(p + 13, {0x48, 0x89, 0x01, 0x48, 0x83, 0xC4, 0x38, 0x5F, 0x5E, 0xC3});
        function(at, p + 23, kUnwindAt);
    }
    // As for a module that Windows has loaded: without it no fault gets past these functions.
    void known() { RtlAddFunctionTable(reinterpret_cast<RUNTIME_FUNCTION*>(base + functions), count, reinterpret_cast<uint64_t>(base)); }
    Game() {
        bytes(kUnwindAt, {0x01, 6, 3, 0, 6, 0x62, 2, 0x70, 1, 0x60, 0, 0});  // after 6 bytes: 0x38 of stack, after 2: rdi, after 1: rsi
        std::memcpy(base + kTakeAt, vhguard::kTake, sizeof vhguard::kTake);
        uint32_t p = kTakeAt + sizeof vhguard::kTake;
        call(p, reinterpret_cast<void*>(takeBody));
        bytes(p, {0x48, 0x83, 0xC4, 0x28, 0x5B, 0x5D, 0x5F, 0x5E, 0x41, 0x5E, 0x41, 0x5F, 0xC3});
        std::memcpy(base + kGiveAt, vhguard::kGive, sizeof vhguard::kGive);
        bytes(kGiveAt + 18, {0x4C, 0x89, 0x01, 0xC3}), base[kGiveAt + 8 + 0x2A] = 0xC3;
        g_lock = reinterpret_cast<GameLock*>(base + kLockAt);
        g_lock->state = 0xFFFFFFFF00000000ull;
        real(0x1000, kPlayerPedId), real(0x1100, kGetIdOfThisThread), real(0x1200, kKnown);
        for (uint32_t i = 0; i < 40; ++i) real(0x1300 + i * 0x100, kNative + i + 1);
        reserved = count, function(0, 0);  // the list has its length from the start, what stands in it may come later
    }
};

static void start() {
    static Game& game = *new Game;  // stays: its natives stay in the table
    g_lines.clear();
    check("start: the made-up game is taken", useImage(game.module()));
    check("start: GET_FRAME_COUNT is missing for good", !startNatives(120, 20) && said("stays off") == 1 && !hasNative(kPlayerPedId) && !hasNative(kKnown), lastLine());
    g_lines.clear();
    std::thread later([] {
        Sleep(150);
        game.count = game.reserved, game.real(0x5000, kGetFrameCount);
    });
    const ULONGLONG from = GetTickCount64();
    const bool found = startNatives(10000, 20);
    later.join();
    game.known();
    check("start: it looks again until all three are there", found && GetTickCount64() - from >= 100 && said("44 found") == 1 && g_lines.size() == 1, lastLine());
    check("start: bound", hasNative(kPlayerPedId) == 1 && reinterpret_cast<uint8_t*>(handlerOf(kKnown)) == game.base + 0x1200 && nativeLine(kKnown) && hasNative(kUnlisted) == 1 &&
                              !nativeLine(kUnlisted) && !ownDetourOn(kPlayerPedId));
}

static void cutSearch() {  // the three of the tick are there, but behind them the code cannot be read (yet)
    static Made& m = *new Made;
    static constexpr uint32_t kHole = 0x3000;
    constexpr uint64_t kBehind = 0x2200000000000000ull;
    m.handler(0x1000, kPlayerPedId), m.handler(0x1100, kGetFrameCount), m.handler(0x1200, kGetIdOfThisThread), m.handler(kHole, kBehind + 1), m.handler(0x4000, kBehind + 2);
    const auto hole = [](bool there) {
        DWORD old;
        VirtualProtect(m.base + kHole, 0x1000, there ? PAGE_EXECUTE_READWRITE : PAGE_NOACCESS, &old);
    };
    hole(false);
    g_lines.clear();
    check("cut: the made-up game is taken", useImage(m.module()));
    const ULONGLONG from = GetTickCount64();
    check("cut: it stays that way: it is looked at again for as long as allowed, then the three are enough", startNatives(200, 20) && GetTickCount64() - from >= 200 && hasNative(kPlayerPedId) == 1 && !hasNative(kBehind + 1) &&
                                                                                                                 !hasNative(kBehind + 2), lastLine());
    check("cut: and the log says that some are missing", said("3 found", "could not be read to its end") == 1 && said("are missing") == 1 && !said("stays off"), lastLine());
    g_lines.clear();
    std::thread later([&] { Sleep(100), hole(true); });
    const bool found = startNatives(10000, 20);
    later.join();
    check("cut: the rest comes later: all are found", found && hasNative(kPlayerPedId) == 1 && hasNative(kBehind + 1) == 1 && hasNative(kBehind + 2) == 1 && said("5 found") == 1 && !said("could not be read"), lastLine());
    std::vector<FoundNative> none;
    for (const uint64_t id : {kPlayerPedId, kGetFrameCount, kGetIdOfThisThread, kBehind + 1, kBehind + 2}) none.push_back({id, nullptr});
    bindNatives(none.data(), none.size());
}

struct Answer {
    int code;
    uint64_t result[kResultCells];
    uint32_t fault;
    bool zero() const { return std::all_of(result, result + kResultCells, [](uint64_t v) { return !v; }); }
};
static Answer ask(uint64_t id, const std::vector<uint64_t>& cells = {}, Mode mode = kEcho) {
    g_mode = mode, g_got = {};
    Answer a{-1, {}, 0xEEEEEEEE};
    std::memset(a.result, 0xEE, sizeof a.result);
    a.code = callNative(id, cells.data(), static_cast<int>(cells.size()), a.result, &a.fault);
    return a;
}

static void calls() {
    constexpr uint64_t a = kNative + 1, b = kNative + 2, c = kNative + 3, d = kNative + 4;
    // From the wrong place first: that must not use up what is told about the same native later.
    g_lines.clear();
    for (int i = 0; i < 3; ++i) {
        const Answer w = ask(a, {1});
        check("call: outside of a script it is refused", w.code == VINCO_CALL_NOT_HERE && w.zero() && !w.fault && !g_got.calls, number(w.code));
    }
    check("call: one line about it", g_lines.size() == 1 && said("outside of a script") == 1, lastLine());
    t_script = true;
    g_lines.clear();
    Answer r = ask(a, {41, 7});
    check("call: answer and code", r.code == VINCO_CALL_DONE && r.result[0] == 42 && !r.fault && g_got.calls == 1, number(r.code));
    check("call: the lock guard is on", said("native guard: on") == 1 && said("40 handlers") + said("41 handlers") + said("42 handlers") + said("43 handlers") + said("44 handlers") == 1, lastLine());
    check("call: cells as given, the rest zero, 4 results announced", g_got.cells[0] == 41 && g_got.cells[1] == 7 && g_got.count == 2 && g_got.resultCount == 4 && g_got.empty && g_got.aligned &&
                                                                          std::all_of(g_got.cells + 2, g_got.cells + kMostCells, [](uint64_t v) { return !v; }));
    check("call: which native runs is known meanwhile", g_got.running == a && runningNative() == 0);
    std::vector<uint64_t> full(kMostCells);
    for (size_t i = 0; i < full.size(); ++i) full[i] = i * 3 + 1;
    r = ask(a, full);
    check("call: 32 cells", r.code == VINCO_CALL_DONE && !std::memcmp(g_got.cells, full.data(), sizeof g_got.cells) && g_got.count == 32);
    r = ask(a, {}, kAll);
    check("call: no cells; all 16 results come back", r.code == VINCO_CALL_DONE && g_got.count == 0 && r.result[0] == 100 && r.result[15] == 115);
    r = ask(a, {9}, kVector);
    float v[4];
    std::memcpy(v, r.result, sizeof v);
    check("call: a vector takes the first two cells", r.code == VINCO_CALL_DONE && v[0] == 1.5f && v[1] == -2.f && v[2] == 3.25f && r.result[2] == 0);
    r = ask(a, {}, kNegative);
    check("call: a number with its sign", static_cast<int64_t>(r.result[0]) == -5);
    r = ask(a, {}, kBool);
    check("call: a yes in the lowest byte", (r.result[0] & 0xFF) == 1);
    const std::vector<uint64_t> mine{1, 2, 3};
    ask(a, mine, kScribble);
    check("call: a native that writes into its cells does not reach ours", mine == std::vector<uint64_t>{1, 2, 3});
    g_mode = kEcho;
    const uint64_t one = 5;
    check("call: neither result nor fault wanted", callNative(a, &one, 1, nullptr, nullptr) == VINCO_CALL_DONE && g_got.cells[0] == 5);

    uint64_t both[kResultCells] = {41, 7};
    g_got = {};
    check("call: the same array for the cells and the results", callNative(a, both, 2, both, nullptr) == VINCO_CALL_DONE && g_got.cells[0] == 41 && g_got.cells[1] == 7 && both[0] == 42 && !both[1], number(static_cast<long long>(both[0])));

    g_lines.clear();
    for (int i = 0; i < 2; ++i) {
        r = ask(b, std::vector<uint64_t>(33, 1));
        check("call: 33 cells are refused", r.code == VINCO_CALL_BAD_COUNT && r.zero() && !g_got.calls);
        check("call: less than none, or none where some are announced", callNative(b, &one, -1, r.result, nullptr) == VINCO_CALL_BAD_COUNT &&
                                                                            callNative(b, nullptr, 1, r.result, nullptr) == VINCO_CALL_BAD_COUNT && !g_got.calls);
        r = ask(0x1234, {1});
        check("call: an id this game does not have", r.code == VINCO_CALL_UNKNOWN && r.zero() && ask(0).code == VINCO_CALL_UNKNOWN);
        r = ask(nativeNamed("SET_ENTITY_HEADING")->id);
        check("call: a name this game does not have", r.code == VINCO_CALL_UNKNOWN);
    }
    check("call: one line for each native and kind", g_lines.size() == 4 && said("33") == 1 && said("0x0000000000001234") == 1 && said("SET_ENTITY_HEADING") == 1, number(static_cast<long long>(g_lines.size())));
    t_script = false;
    ask(0x1234);
    ask(0x1234);
    t_script = true;
    check("call: the same unknown one from a wrong place is another kind", g_lines.size() == 5 && said("0x0000000000001234", "outside") == 1);

    // Faults.
    g_lines.clear();
    g_doing = "VEHICLE > Repair";
    r = ask(a, {1}, kRead);
    check("fault: caught, the code is told, results are zero", r.code == VINCO_CALL_FAULT && r.fault == EXCEPTION_ACCESS_VIOLATION && r.zero() && g_got.calls == 1, number(r.code));
    check("fault: a line with name, code, place, address and what was done, although this native was refused once before",
          said("0x7700000000000001", "0xC0000005") == 1 && said("nativetest", "reading address 0x650") == 1 && said("VEHICLE > Repair") == 1, g_lines.empty() ? "" : g_lines.front());
    check("fault: the lock is free again", vhguard::ownerOf(reinterpret_cast<uintptr_t>(g_lock)) == vhguard::kNobody && othersGetIt(2000) && said("given back") == 1, lastLine());
    check("fault: nothing runs any more", runningNative() == 0);
    r = ask(a, {1}, kWrite);
    check("fault: the second one in a row", r.code == VINCO_CALL_FAULT && r.fault == EXCEPTION_ACCESS_VIOLATION && said("0xC0000005") == 1);
    check("fault: a good call in between", ask(a, {1}).code == VINCO_CALL_DONE);
    ask(a, {}, kRead), ask(a, {}, kRead);
    check("fault: sets the count back", ask(a, {1}).code == VINCO_CALL_DONE && !said("in a row"));
    for (int i = 0; i < 3; ++i) check("fault: three in a row", ask(a, {}, kRead).code == VINCO_CALL_FAULT);
    r = ask(a, {1});
    check("fault: then it is not called any more and says so", r.code == VINCO_CALL_CUT_OFF && r.zero() && !r.fault && !g_got.calls && said("in a row") == 1, lastLine());
    ask(a, {1});
    check("fault: one line about that", said("in a row") == 1);
    g_doing = "";

    r = ask(kKnown, {}, kRun);
    check("fault: a jump into nothing", r.code == VINCO_CALL_FAULT && said("SET_ENTITY_COORDS", "running address 0x20") == 1, lastLine());
    r = ask(c, {}, kThrow);
    check("fault: a C++ exception of the game", r.code == VINCO_CALL_FAULT && r.fault == 0xE06D7363 && said("C++ exception", "doing: -") == 1, lastLine());
    r = ask(d, {}, kOverflow);
    check("fault: the stack ran out", r.code == VINCO_CALL_FAULT && r.fault == EXCEPTION_STACK_OVERFLOW && othersGetIt(2000));
    r = ask(d, {}, kOverflow);
    check("fault: and once more on the same thread", r.code == VINCO_CALL_FAULT && r.fault == EXCEPTION_STACK_OVERFLOW);

    // The script that called us had the lock already.
    takeBody(g_lock);
    ask(b, {}, kRead);
    check("fault: only what the native took is given back", g_lock->depth == 1 && (g_lock->state >> 32) == t_index);
    const uint32_t before = lockDepth();
    takeBody(g_lock), takeBody(g_lock);
    giveLockBack(before, "a test");
    check("lock: down to a depth of ours", before == 1 && g_lock->depth == 1 && said("a test", "2x") == 1);
    giveLockBack(0, "a test");
    check("lock: and all of it", othersGetIt(2000));
    ask(b);

    // Another thread carries the tick now.
    int code = 0;
    std::thread([&] {
        t_script = true;
        g_mode = kRead;
        code = callNative(b, nullptr, 0, nullptr, nullptr);
    }).join();
    check("lock: also on another thread", code == VINCO_CALL_FAULT && othersGetIt(2000));
    ask(b);
}

static void unknownIds() {
    static constexpr uint64_t kNobodys = 0xAB00000000000000ull;
    const auto askFor = [](uint64_t from, uint64_t to) {
        g_lines.clear();
        for (uint64_t i = from; i < to; ++i)
            for (int k = 0; k < 2; ++k) callNative(kNobodys + i, nullptr, 0, nullptr, nullptr);
        return static_cast<int>(g_lines.size());
    };
    const int seventy = askFor(0, 70);
    check("unknown: 70 ids, each asked for twice: a line for each", seventy == 70 && said("this game has none") == 70, number(seventy));
    const int thousands = askFor(70, 6000);
    check("unknown: thousands of them do not fill the log, and it says where it ends", thousands > 4000 && thousands < 4100 && said("not written any more") == 1 && said("this game has none") == thousands - 1, number(thousands));
    check("unknown: that is said once", askFor(6000, 6100) == 0);
    t_script = false;
    check("unknown: one that was told before can still be told about something else", askFor(5, 6) == 1 && said("outside of a script") == 1, lastLine());
    t_script = true;
}

static void ownDetour() {
    static NativeHandler original;
    original = handlerOf(kPlayerPedId);
    static int through = 0;
    static const NativeHandler instead = [](NativeCall* call) { ++through, original(call), call->results[0] += 1000; };
    bindOriginal(kPlayerPedId, instead);
    check("detour: our calls go to what the detour part gave", ask(kPlayerPedId, {1}).result[0] == 1002 && through == 1);
    check("detour: the place stays, the watcher leaves it out", handlerOf(kPlayerPedId) == original && ownDetourOn(kPlayerPedId) && !ownDetourOn(kNative + 6) && !ownDetourOn(0x1234));
    bindOriginal(kNative + 6, nullptr), bindOriginal(0x1234, instead);
    check("detour: none for nothing", !ownDetourOn(kNative + 6) && !hasNative(0x1234) && !ownDetourOn(0x1234) && ask(kNative + 6, {1}).result[0] == 2);
}

static void manyThreads() {  // any thread may ask what there is while the script calls
    std::atomic<bool> stop{false};
    std::atomic<int> wrong{0};
    std::vector<std::thread> all;
    for (int t = 0; t < 6; ++t)
        all.emplace_back([&] {
            while (!stop) wrong += !hasNative(kKnown) || hasNative(0x4321) || !nativeLine(kKnown) || handlerOf(kNative + 6) == nullptr || callNative(kNative + 7, nullptr, 0, nullptr, nullptr) != VINCO_CALL_NOT_HERE;
        });
    int bad = 0;
    for (uint64_t i = 0; i < 20000; ++i) {
        uint64_t result[16];
        g_mode = kEcho;
        bad += callNative(kNative + 6, &i, 1, result, nullptr) != VINCO_CALL_DONE || result[0] != i + 1;
    }
    stop = true;
    for (std::thread& t : all) t.join();
    check("threads: 20,000 calls while six threads ask", !bad && !wrong, number(bad) + ", " + number(wrong));
    const auto from = std::chrono::steady_clock::now();
    for (uint64_t i = 0; i < 1000000; ++i) {
        uint64_t result[16];
        callNative(kNative + 6, &i, 1, result, nullptr);
    }
    std::printf("      a call costs %.0f ns, the made-up native and its lock included\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() * 1000);
}

// The watcher asks a native on every script thread of the game while another one carries the tick: each gives back its own, all of it.
static void lockOnManyThreads() {
    g_mode = kEcho;
    std::atomic<bool> stop{false};
    std::atomic<int> kept{0}, rounds{0};
    const auto mine = [] { return (g_lock->state.load() >> 32) == t_index ? g_lock->depth : 0; };
    const auto letGo = [&] { if (mine()) ++kept, g_lock->depth = 0, g_lock->state = 0xFFFFFFFF00000000ull; };
    std::vector<std::thread> all;
    for (int t = 0; t < 6; ++t)
        all.emplace_back([&] {
            while (!stop) {
                const uint32_t before = lockDepth();
                takeBody(g_lock), takeBody(g_lock);  // a handler that never came to its end
                giveLockBack(before, "a watched thread");
                letGo(), ++rounds;
            }
        });
    int bad = 0;
    for (int i = 0; i < 2000 || rounds < 2000; ++i) {
        bad += ask(kNative + 7, {}, kRead).code != VINCO_CALL_FAULT;
        letGo();
        bad += ask(kNative + 7, {1}).code != VINCO_CALL_DONE;
        letGo();
    }
    stop = true;
    for (std::thread& t : all) t.join();
    check("lock: seven threads at once, none keeps it", !kept && !bad && othersGetIt(2000) && !said("native guard: off"), number(kept) + ", " + number(bad));
}

// The guard has to stop before the lock is free: the log says that, and not that the game goes on.
static void lockThatStays() {
    const auto taken = [](uint32_t depth) { g_lines.clear(), takeBody(g_lock), g_lock->depth = depth; };
    const auto free = [] { g_lock->depth = 0, g_lock->state = 0xFFFFFFFF00000000ull; };
    const auto told = [](const char* numbers) { return g_lines.size() == 1 && said("a stuck lock", numbers) == 1 && said("may end") == 1 && !said("goes on"); };
    // After the many good ones above: those do not use up the lines about this.
    taken(5000);
    giveLockBack(0, "a stuck lock");
    check("lock: more levels than are given back in one go: the log says that it is still held", g_lock->depth == 4936 && told("(64x), but it is held 4936x instead of 0x"), lastLine());
    free();

    uint8_t* const give = reinterpret_cast<uint8_t*>(g_lock) - Game::kLockAt + Game::kGiveAt;
    const uint8_t first = *give;
    *give = 0xC3;  // ret: the game's function gives nothing back any more
    FlushInstructionCache(GetCurrentProcess(), give, 1);
    taken(5);
    giveLockBack(2, "a stuck lock");
    check("lock: a function that gives nothing back: the log says that too", g_lock->depth == 5 && told("(1x), but it is held 5x instead of 2x"), lastLine());
    free();
    g_lines.clear();
    const Answer r = ask(kNative + 8, {}, kRead);
    check("lock: and for a native that faulted", r.code == VINCO_CALL_FAULT && g_lock->depth == 1 && said("0x7700000000000008", "held 1x instead of 0x") == 1 && !said("goes on"), lastLine());
    free();
    *give = first;
    FlushInstructionCache(GetCurrentProcess(), give, 1);

    for (int i = 0; i < 30; ++i) takeBody(g_lock), g_lock->depth = 100, giveLockBack(0, "again and again"), free();
    check("lock: 20 lines about it and no more", said("again and again") == 17, number(said("again and again")));
    taken(3);
    giveLockBack(0, "a test");
    check("lock: afterwards it is given back as before", othersGetIt(2000) && !said("held"));
}

int main(int argc, char** argv) {
    const char* addresses = nullptr;
    std::wstring file;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--addresses") && i + 1 < argc) addresses = argv[++i];
        else file.assign(argv[i], argv[i] + std::strlen(argv[i]));
    }
    if (file.empty())
        if (const wchar_t* named = _wgetenv(L"VINCO_GAME_EXE")) file = named;
    names();
    image();
    memory();
    search();
    if (file.empty()) std::puts("SKIPPED: the natives in the game's own file (no path as argument, and VINCO_GAME_EXE names none)");
    else if (const int bad = gameFile(file.c_str(), addresses)) return bad;
    cutSearch();
    start();
    calls();
    unknownIds();
    ownDetour();
    manyThreads();
    lockOnManyThreads();
    lockThatStays();
    return vtest::finish("nativetest");
}
