// The start of VINCOHook.dll: hook/guard_start.cpp by itself, and hook/entry.cpp with the whole core of the hook in other processes that load
// it as the game's layer does. Old names on purpose: the guard has to know what our versions before 1.0 were called.
//   startguardtest <new hook> <old hook> <old menu> <other hook> <game> <plugin>
// This file is all of them. What it becomes says a definition (tests/cmake/H-B.cmake):
//   OLD_HOOK, OLD_MENU, OTHER_HOOK   the two files of our old versions and somebody else's hook, as far as they can be told apart
//   GAME                             an image that the hook takes for the game: four natives in it, and functions that play a frame
//   HOOK_PARTS                       what the core needs of overlay, input, tasks, parts, phases, mirror and watcher: with it the core is a DLL
//   none                             the test, and with --layer the process that stands for the layer
#include <windows.h>

#include <cstdint>
#include <cstring>

#if defined(OLD_HOOK) || defined(OTHER_HOOK)
// ======== hooks that are not the new one ==========================================================================================================
static volatile int g_calls = 0;
extern "C" __declspec(dllexport) int keyDownRaw(int) { return ++g_calls; }  // both have it, so it says nothing
extern "C" __declspec(dllexport) int nativeLastFault() { return --g_calls; }
#ifdef OLD_HOOK
extern "C" __declspec(dllexport) void scriptSetUnloadCallback(void (*)()) { g_calls = 0; }
#else
extern "C" __declspec(dllexport) int xsAvailable() { return g_calls = 0; }  // the test makes the old 3D module of it
#endif

#elif defined(OLD_MENU)
extern "C" __declspec(dllimport) void scriptSetUnloadCallback(void (*)());
extern "C" __declspec(dllexport) void oldMenu() { scriptSetUnloadCallback(nullptr); }

#elif defined(GAME)
// ======== the game =====================================================================================================================================
// 80 MB, because smaller images are not looked at; four natives of the shape that the hook looks for; and a list of functions with only these.
static volatile char g_room[80 << 20];
static int32_t g_frame = 1000, g_thread = 7, g_ped = 77, g_timer = 0;
#pragma section(".text")
__declspec(allocate(".text")) extern const uint8_t g_code[4 * 0x50] = {0xCC};  // filled when the DLL is loaded
extern "C" __declspec(dllexport) RUNTIME_FUNCTION g_functions[4] = {};  // the file's header names this as the list of functions: gameFile()

static void write(HMODULE self) {
    constexpr struct { uint64_t id; int32_t* number; } kNatives[] = {
        {0x6471F11FF69D8A77ull, &g_ped}, {0x030EFF3E882056A7ull, &g_frame}, {0x9410969FAAADA3CBull, &g_thread}, {0x582C0998B0981713ull, &g_timer}};
    constexpr uint8_t kNative[0x40] = {
        0x56, 0x48, 0x83, 0xEC, 0x20,        // push rsi; sub rsp, 20h
        0x83, 0x79, 0x10, 0x00, 0x78, 0x1F,  // cmp dword ptr [rcx+10h], 0; js to the side path
        0x48, 0x89, 0xCE, 0xE8, 0, 0, 0, 0,  // mov rsi, rcx; call the function below
        0x48, 0x63, 0xC0, 0x48, 0x8B, 0x4E, 0x08, 0x48, 0x89, 0x01,  // movsxd rax, eax; mov rcx, [rsi+8]; mov [rcx], rax
        0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
        0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0,  // the side path: mov rax, id; mov rcx, [rcx]; mov [rcx], rax
        0x48, 0x8B, 0x09, 0x48, 0x89, 0x01, 0x48, 0x83, 0xC4, 0x20, 0x5E, 0xC3};
    auto* const code = const_cast<uint8_t*>(g_code);
    auto* const base = reinterpret_cast<uint8_t*>(self);
    DWORD before;
    VirtualProtect(code, sizeof g_code, PAGE_EXECUTE_READWRITE, &before);
    for (int i = 0; i < 4; ++i) {
        uint8_t *const native = code + i * 0x40, *const function = code + 4 * 0x40 + i * 0x10;
        std::memcpy(native, kNative, sizeof kNative);
        const int32_t toFunction = static_cast<int32_t>(function - (native + 0x13)), toNumber = static_cast<int32_t>(reinterpret_cast<uint8_t*>(kNatives[i].number) - (function + 6));
        std::memcpy(native + 0x0F, &toFunction, 4), std::memcpy(native + 0x2C, &kNatives[i].id, 8);
        function[0] = 0x8B, function[1] = 0x05, std::memcpy(function + 2, &toNumber, 4), function[6] = 0xC3;  // mov eax, [number]; ret
        g_functions[i] = {static_cast<DWORD>(native - base), static_cast<DWORD>(native - base) + 0x40, {0}};
    }
    VirtualProtect(code, sizeof g_code, before, &before);
}
extern "C" __declspec(dllexport) int askNative(int which) {  // 0 PLAYER_PED_ID, 3 GET_GAME_TIMER, as a script of the game does it
    uint64_t cells[4] = {}, results[4] = {};
    struct { uint64_t *cells, *results; int32_t count, resultCount; } call = {cells, results, 0, 4};
    g_room[which] = 1;
    reinterpret_cast<void (*)(void*)>(reinterpret_cast<uintptr_t>(g_code) + static_cast<uintptr_t>(which) * 0x40)(&call);
    return static_cast<int>(results[0]);
}
extern "C" __declspec(dllexport) int playFrame() {
    ++g_frame, g_timer += 16;
    return askNative(0);
}
BOOL APIENTRY DllMain(HMODULE self, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) write(self);
    return TRUE;
}

#elif defined(HOOK_PARTS)
// ======== the parts of the hook that other packages write =======================================================================================================
#include "../hook/inner.h"
#include "../hook/pointer.h"

static std::atomic<int> g_key{0};
extern "C" __declspec(dllexport) void standInKey(int vk) { g_key = vk; }  // this one is held; 0: none

namespace vinco {
namespace tasks {
uint32_t startPed(uint64_t, const float*, float) { return 0; }
uint32_t startVehicle(uint64_t, const float*, float) { return 0; }
uint32_t startObject(uint64_t, const float*) { return 0; }
uint32_t startGive(const VincoRef*, uint32_t) { return 0; }
int state(uint32_t, VincoRef*) { return 3; }
void tick() {}
void resetAfterPlugin() {}
}
namespace parts {
void decide() {}
int list(const VincoRef*, uint32_t*, int) { return -1; }
int add(const VincoRef*, uint32_t) { return 0; }
int drop(const VincoRef*, uint32_t) { return 0; }
}
namespace phases {
int hide(int, int) { return 0; }
bool possible() { return false; }
void show(int, int, const uint8_t*) {}
void resetAfterPlugin() {}
}
namespace mirror {
int glass(const VincoRef*, const float*, uint32_t*) { return -1; }
int view(const VincoRef*, const float*, uint32_t*) { return -1; }
int hold(const VincoRef*, const VincoRef*, const VincoMirrorHold*, VincoMirrorHeld*) { return -1; }
void off() {}
void resetAfterPlugin() {}
}
int ownpixels::hold(const VincoOwnPixels*, int, VincoOwnPixelsCount*) { return -1; }
void watchNames(const char*, char*, uint32_t) {}
void watchCount(int, char*, uint32_t) {}
void watchStop(char*, uint32_t) {}
int watchText(char*, uint32_t) { return 0; }
uint64_t watchNext(uint64_t, char*, uint32_t) { return 0; }
int answerNative(uint64_t, VincoAnswerFn, void*) { return 0; }
void watchTick() {}
std::string valuesText(std::string_view, const uint64_t*, int) { return {}; }
void watch::resetAfterPlugin() {}
namespace overlay {
void start() {
    say("stand-in: overlay start");
    if (GetEnvironmentVariableW(L"VINCO_STANDIN", nullptr, 0)) *static_cast<volatile int*>(nullptr) = 1;  // a fault in the middle of the start
}
void waitUntilItPaints(DWORD) {}
void beginTick() {}
void drawNotices() {}
void endTick() {}
void keepPicture() {}
bool gameInFront() { return true; }
bool underWine() { return false; }
DWORD threadId() { return 0; }
void resetAfterPlugin() {}
void fill(const VincoArea*, uint32_t) {}
void text(const char* utf8, float, float, const VincoTextLook*) {
    static std::atomic<int> lines{0};
    if (++lines <= 2) say("stand-in text: %s", utf8);
}
void polygon(const float*, int, uint32_t) {}
void polygonBlend(const float*, int, uint32_t, uint32_t, float, float, float, float) {}
int textureFile(const char*) { return -1; }
int textureBitmap() { return -1; }
int textureUpdate(int, const uint32_t*, int, int) { return 0; }
void textureFree(int) {}
void image(int, const VincoArea*, const VincoPixels*, float) {}
void directBegin() {}
void directStays() {}
void directEnd() {
    static std::atomic<bool> once{false};
    if (!once.exchange(true)) say("stand-in: the picture is there");
}
void textFilter(VincoTextFn) {}
void sharp(int) {}
void notify(const char* utf8) { say("stand-in notice: %s", utf8); }
void notifyPlace(int) {}
void mouseMode(int) {}
int mousePosition(float*, float*) { return 0; }
int mouseWheel() { return 0; }
}
namespace input {
void start() { say("stand-in: input start"); }
void endTick() {}
int keyDown(int vk) { return g_key == vk; }
Pads pads() { return {}; }
int keySide(int) { return 1; }
bool numLockOn() { return true; }
bool keptFromGame(int) { return false; }
void blockInput(uint32_t) {}
int padButtons(uint32_t* buttons) { if (buttons) *buttons = 0; return 0; }
void blockInputFor(uint32_t, uint32_t) {}
void blockKey(int) {}
int pointerWish() { return -1; }
GameClip clipWish() { return {}; }
void resetAfterPlugin() {}
}
}  // namespace vinco

#else
// ======== the test ==============================================================================================================================================
#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../hook/guard_start.h"
#include "../hook/inner.h"
#include "support/check.h"
#include "support/imports.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace vinco;

// ---- what guard_start.cpp needs of the hook ---------------------------------------------------------------------------------------------------------------------
static std::wstring g_home;
static std::vector<std::string> g_lines, g_notices;
namespace vinco {
const std::wstring& homeFolder() { return g_home; }
void say(const char* format, ...) {
    char line[2048];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    g_lines.push_back(line);
}
void overlay::notify(const char* text) { g_notices.push_back(text); }
}  // namespace vinco

static std::string joined(const std::vector<std::string>& all) {
    std::string text;
    for (const std::string& s : all) text += "\n      " + s;
    return text;
}
static bool has(const std::vector<std::string>& lines, const std::string& a, const std::string& b = "") {
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(a) != std::string::npos && l.find(b) != std::string::npos; });
}
static std::string bytesOf(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}
static bool there(const fs::path& file) {
    std::error_code e;
    return fs::exists(file, e);
}
static std::vector<std::wstring> namesInFolder(const fs::path& folder) {
    std::vector<std::wstring> names;
    std::error_code e;
    for (fs::directory_iterator it(folder, e), end; !e && it != end; it.increment(e))
        if (it->is_regular_file()) names.push_back(it->path().filename().wstring());
    std::sort(names.begin(), names.end());
    return names;
}

struct Files {  // the bytes of the made-up DLLs
    std::string newHook, oldHook, oldMenu, oldStudio, otherHook, plugin;
    fs::path game;
};
static Files g_files;

// ---- reading names ---------------------------------------------------------------------------------------------------------------------------------------------------
static DllNames read(const std::string& bytes) { return namesIn(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()); }
static bool readFaults(const uint8_t* bytes, size_t size, bool* readable) {
    __try {
        const auto look = [&] { *readable = namesIn(bytes, size).readable; };
        look();
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return true;
    }
}
struct AtTheEdge {  // bytes behind which nothing can be read
    uint8_t* room = nullptr;
    size_t size;
    explicit AtTheEdge(size_t bytes) : size(bytes) {
        SYSTEM_INFO system;
        GetSystemInfo(&system);
        const size_t page = system.dwPageSize, pages = (bytes + page - 1) / page * page;
        auto* const all = static_cast<uint8_t*>(VirtualAlloc(nullptr, pages + page, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        DWORD before;
        VirtualProtect(all + pages, page, PAGE_NOACCESS, &before);
        room = all + pages - bytes, whole_ = all;
    }
    ~AtTheEdge() { VirtualFree(whole_, 0, MEM_RELEASE); }

private:
    void* whole_;
};

static std::string byNumber(std::string bytes, const std::string& name) {  // the same DLL, which takes this function by its number
    const auto* const head = reinterpret_cast<const IMAGE_NT_HEADERS64*>(bytes.data() + *reinterpret_cast<const int32_t*>(bytes.data() + 0x3C));
    const size_t at = bytes.find(name + '\0') - 2;  // two bytes of a hint stand in front
    uint64_t address = 0;
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(head);
    for (int i = 0; i < head->FileHeader.NumberOfSections; ++i, ++section)
        if (at >= section->PointerToRawData && at - section->PointerToRawData < section->SizeOfRawData) address = at - section->PointerToRawData + section->VirtualAddress;
    const uint64_t number = IMAGE_ORDINAL_FLAG64 | 7;
    const std::string is(reinterpret_cast<const char*>(&address), 8), becomes(reinterpret_cast<const char*>(&number), 8);
    for (size_t cell = 0; (cell = bytes.find(is, cell)) != std::string::npos; cell += 8) bytes.replace(cell, 8, becomes);
    return bytes;
}

static void readerCases() {
    const DllNames hook = read(g_files.oldHook), menu = read(g_files.oldMenu), other = read(g_files.otherHook), plugin = read(g_files.plugin);
    check("names: the exports of a DLL", hook.readable && hook.exports.size() == 3 && hook.gives("scriptSetUnloadCallback") && hook.gives("keyDownRaw") && !hook.gives("keyDownRa"));
    check("names: the imports of another one, by DLL and name", menu.readable && menu.takesFrom("ViceHook.dll", "scriptSetUnloadCallback") && menu.takesFrom("vicehook.DLL") &&
                                                                     !menu.takesFrom("ViceHook.dll", "keyDownRaw") && !menu.takesFrom("ViceHook") && menu.takesFrom("KERNEL32.dll"));
    check("names: a plugin of 1.0", plugin.gives("vincoStart") && plugin.gives("vincoStop") && !plugin.takesFrom("ViceHook.dll"));
    check("names: the new hook has no mark of the old one and gives nothing to anybody", [] {
        const DllNames n = read(g_files.newHook);
        return n.readable && n.exports == std::vector<std::string>{"standInKey"};
    }());
    const auto needsRuntime = [](const DllNames& n) {
        return std::any_of(n.imports.begin(), n.imports.end(), [](const DllNames::Import& i) {
            return _strnicmp(i.dll.c_str(), "VCRUNTIME", 9) == 0 || _strnicmp(i.dll.c_str(), "MSVCP", 5) == 0 || _strnicmp(i.dll.c_str(), "api-ms-win-crt", 14) == 0;
        });
    };
    check("names: the new hook needs no package of Microsoft", !needsRuntime(read(g_files.newHook)));
    const DllNames numbers = read(byNumber(g_files.oldMenu, "scriptSetUnloadCallback"));
    check("names: what is taken by number has no name; the DLL and all others are read", numbers.readable && numbers.takesFrom("ViceHook.dll") && !numbers.takesFrom("ViceHook.dll", "scriptSetUnloadCallback") &&
                                                                                               numbers.imports.size() + 1 == menu.imports.size() && numbers.takesFrom("KERNEL32.dll"));
    check("names: the other hook", other.readable && other.gives("keyDownRaw") && !other.gives("scriptSetUnloadCallback"));

    wchar_t system[MAX_PATH];
    GetSystemDirectoryW(system, MAX_PATH);
    std::string wrong;
    for (const wchar_t* name : {L"kernel32.dll", L"user32.dll", L"ntdll.dll", L"ws2_32.dll"}) {
        const HMODULE module = LoadLibraryW(name);
        const DllNames n = namesOf(fs::path(system) / name);
        const auto* const base = reinterpret_cast<const uint8_t*>(module);
        const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const auto* const list = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
        const size_t bad = static_cast<size_t>(std::count_if(n.exports.begin(), n.exports.end(), [&](const std::string& s) { return !GetProcAddress(module, s.c_str()); }));
        if (!n.readable || n.exports.size() != list->NumberOfNames || bad) wrong += " " + fs::path(name).u8string() + ": " + std::to_string(n.exports.size()) + ", " + std::to_string(bad);
    }
    check("names: four DLLs of Windows, every export that Windows itself finds", wrong.empty(), wrong);

    check("not readable: nothing, no DLL, a file that is not there, a folder", !read("").readable && !read("MZ").readable && !read(std::string(4096, 'x')).readable &&
                                                                                   !namesOf(L"C:\\there is no such file.dll").readable && !namesOf(system).readable);
    std::string other32 = g_files.oldHook;
    const int32_t nt = *reinterpret_cast<const int32_t*>(other32.data() + 0x3C);
    other32[static_cast<size_t>(nt) + 4] = 0x4C, other32[static_cast<size_t>(nt) + 5] = 0x01;
    check("not readable: a DLL of 32 bits", !read(other32).readable);

    // Cut off at every length, the end of the memory right behind it.
    int faults = 0, readable = 0;
    size_t shortest = g_files.oldHook.size();
    for (size_t size = 1; size < g_files.oldHook.size(); size += size < 2048 ? 1 : 97) {
        AtTheEdge cut(size);
        std::memcpy(cut.room, g_files.oldHook.data(), size);
        bool ok = false;
        faults += readFaults(cut.room, size, &ok);
        if (ok) ++readable, shortest = std::min(shortest, size);
    }
    check("a file that is cut off never faults", faults == 0, std::to_string(faults));
    check("... and is readable only when both lists are whole", readable == 0 || read(g_files.oldHook.substr(0, shortest)).exports.size() == 3, std::to_string(readable));

    // Broken files: some bytes changed by chance, half of them where the lists and the header lie; and nothing but chance.
    std::mt19937 dice(20261223);
    AtTheEdge broken(g_files.oldMenu.size());
    const auto listsAt = [&](int which) {
        const auto* const head = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_files.oldMenu.data() + *reinterpret_cast<const int32_t*>(g_files.oldMenu.data() + 0x3C));
        const auto* section = IMAGE_FIRST_SECTION(head);
        const DWORD at = head->OptionalHeader.DataDirectory[which].VirtualAddress;
        for (int i = 0; i < head->FileHeader.NumberOfSections; ++i, ++section)
            if (at >= section->VirtualAddress && at - section->VirtualAddress < section->SizeOfRawData) return static_cast<size_t>(at - section->VirtualAddress + section->PointerToRawData);
        return size_t{0};
    };
    const size_t places[] = {0, listsAt(IMAGE_DIRECTORY_ENTRY_EXPORT), listsAt(IMAGE_DIRECTORY_ENTRY_IMPORT)};
    int stillReadable = 0;
    faults = 0;
    for (int round = 0; round < 10000; ++round) {
        std::memcpy(broken.room, g_files.oldMenu.data(), broken.size);
        if (round % 10 == 9)
            for (size_t i = 2; i < 4096; ++i) broken.room[i] = static_cast<uint8_t>(dice());  // the header is chance from the first byte on
        for (int changes = 1 + dice() % 20; changes; --changes) {
            const size_t at = dice() % 2 ? dice() % broken.size : places[dice() % 3] + dice() % 1024;
            if (at < broken.size) broken.room[at] = static_cast<uint8_t>(dice() % 3 ? dice() : dice() % 2 ? 0xFF : 0);
        }
        bool ok = false;
        faults += readFaults(broken.room, broken.size, &ok), stillReadable += ok;
    }
    check("10,000 broken files: never a fault", faults == 0, std::to_string(faults));
    check("... some of them could be read all the same, most could not", stillReadable > 100 && stillReadable < 9900, std::to_string(stillReadable));
}

// ---- the files in the folder of the hook ---------------------------------------------------------------------------------------------------------------------------------
static HANDLE g_scanner = nullptr;  // looks at a file that was just copied, and is done at the third attempt to rename it
static int g_moves = 0;
static BOOL(WINAPI* g_moveFile)(LPCWSTR, LPCWSTR, DWORD) = nullptr;
static BOOL WINAPI moveFile(LPCWSTR from, LPCWSTR to, DWORD flags) {
    if (++g_moves == 3) CloseHandle(g_scanner);
    return g_moveFile(from, to, flags);
}

static void folderCases() {
    using Names = std::vector<std::wstring>;
    {
        vtest::TempFolder f("startguardtest");
        f.put("ViceHook.dll", g_files.oldHook), f.put("ViceMenu.asi", g_files.oldMenu), f.put("VincoStudio.dll", g_files.oldStudio), f.put("VINCOHook.dll", g_files.newHook);
        f.put("VINCO/VincoStudio.dll", g_files.oldStudio), f.put("other.asi", g_files.oldMenu), f.put("ours.asi", g_files.plugin), f.put("readme.txt", "text");
        check("folder: there are old files of ours", hasOldFiles(f.path()));
        const std::vector<std::string> lines = switchOffOldFiles(f.path());
        const Names expected = {L"VINCOHook.dll", L"ViceHook.dll.disabled", L"ViceMenu.asi.disabled", L"VincoStudio.dll.disabled", L"other.asi", L"ours.asi", L"readme.txt"};
        check("folder: hook, menu and 3D module of the old version are switched off, nothing else", namesInFolder(f.path()) == expected, joined(lines));
        check("folder: ... with their bytes", bytesOf(f.path() / "ViceHook.dll.disabled") == g_files.oldHook && bytesOf(f.path() / "ViceMenu.asi.disabled") == g_files.oldMenu);
        check("folder: the 3D module in VINCO stays", there(f.path() / "VINCO" / "VincoStudio.dll"));
        check("folder: one line for each file", lines.size() == 4 && has(lines, "ViceHook.dll", "ViceHook.dll.disabled") && has(lines, "ViceMenu.asi") && has(lines, "VincoStudio.dll"), joined(lines));
        check("folder: ... and the name of the plugin that loses its hook", has(lines, "other.asi") && !has(lines, "ours.asi"), joined(lines));
        check("folder: switched off, they are still a sign that the files here are ours", hasOldFiles(f.path()));
        check("folder: a second time there is nothing to do", switchOffOldFiles(f.path()).empty() && namesInFolder(f.path()) == expected);

        f.put("ViceHook.dll", g_files.oldHook + "newer"), f.put("ViceHook.dll.disabled", "of the player");
        const std::vector<std::string> again = switchOffOldFiles(f.path());
        const Names now = namesInFolder(f.path());
        const auto dated = std::find_if(now.begin(), now.end(), [](const std::wstring& n) { return n.rfind(L"ViceHook.dll.20", 0) == 0 && n.size() == 41; });
        check("folder: the name is taken: the date comes into it, and nobody's file is replaced", bytesOf(f.path() / "ViceHook.dll.disabled") == "of the player" && !there(f.path() / "ViceHook.dll") &&
                                                                                               dated != now.end() && bytesOf(f.path() / *dated) == g_files.oldHook + "newer", joined(again));
    }
    {
        vtest::TempFolder f("startguardtest");
        f.put("ViceHook.dll", g_files.otherHook), f.put("other.asi", g_files.oldMenu), f.put("VincoStudio.dll", g_files.otherHook);
        const std::vector<std::string> lines = switchOffOldFiles(f.path());
        check("folder: somebody else's hook is not touched", lines.empty() && namesInFolder(f.path()).size() == 3 && there(f.path() / "ViceHook.dll") && !hasOldFiles(f.path()), joined(lines));
    }
    {
        vtest::TempFolder f("startguardtest");
        f.put("ViceHook.dll", g_files.oldHook.substr(0, 3000)), f.put("ViceMenu.asi", "no DLL");
        check("folder: files that cannot be read are not touched", switchOffOldFiles(f.path()).empty() && there(f.path() / "ViceHook.dll") && there(f.path() / "ViceMenu.asi"));
    }
    {
        vtest::TempFolder f("startguardtest");
        const fs::path hook = f.put("ViceHook.dll", g_files.oldHook), menu = f.put("ViceMenu.asi", g_files.oldMenu);
        const HMODULE module = LoadLibraryW(hook.c_str());
        const HANDLE held = CreateFileW(menu.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const std::vector<std::string> lines = switchOffOldFiles(f.path());
        check("folder: a hook that is loaded can be renamed all the same", module && !there(hook) && there(f.path() / "ViceHook.dll.disabled"), joined(lines));
        check("folder: a file that is held stays, with the error in the line", there(menu) && has(lines, "ViceMenu.asi", "32"), joined(lines));
        CloseHandle(held);
        if (module) FreeLibrary(module);
        SetFileAttributesW(menu.c_str(), FILE_ATTRIBUTE_READONLY);
        switchOffOldFiles(f.path());
        check("folder: a file that may only be read is switched off, too", !there(menu) && there(f.path() / "ViceMenu.asi.disabled"));
        SetFileAttributesW((f.path() / "ViceMenu.asi.disabled").c_str(), FILE_ATTRIBUTE_NORMAL);
    }
    {
        vtest::TempFolder f("startguardtest");
        const fs::path hook = f.put("ViceHook.dll", g_files.oldHook);
        g_scanner = CreateFileW(hook.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const bool placed = vtest::redirectImport(GetModuleHandleW(nullptr), "KERNEL32.dll", "MoveFileExW", reinterpret_cast<void*>(moveFile), reinterpret_cast<void**>(&g_moveFile));
        const std::vector<std::string> lines = switchOffOldFiles(f.path());
        check("folder: a file that somebody looks at for a moment is switched off all the same", placed && g_moves == 3 && there(f.path() / "ViceHook.dll.disabled") && !there(hook), joined(lines));
        vtest::redirectImport(GetModuleHandleW(nullptr), "KERNEL32.dll", "MoveFileExW", reinterpret_cast<void*>(g_moveFile), nullptr);
    }
    vtest::TempFolder empty("startguardtest");
    check("folder: an empty one, and one that is not there", switchOffOldFiles(empty.path()).empty() && !hasOldFiles(empty.path()) && switchOffOldFiles(empty.path() / "no").empty() &&
                                                                 !hasOldFiles(empty.path() / "no"));
}

// ---- hooks in memory, and the player's language ----------------------------------------------------------------------------------------------------------------------------
static void memoryCases() {
    vtest::TempFolder f("startguardtest");
    g_home = (f.path() / "VINCO").wstring();
    std::wstring path = L"unchanged";
    check("memory: no other hook", otherHook(&path) == OtherHook::kNone && path == L"unchanged");
    g_lines.clear(), g_notices.clear();
    lookForLateHook();
    check("memory: ... and no word about it", g_lines.empty() && g_notices.empty());
    for (const bool old : {true, false}) {
        const fs::path file = f.put(old ? "a/ViceHook.dll" : "b/ViceHook.dll", old ? g_files.oldHook : g_files.otherHook);
        const HMODULE module = LoadLibraryW(file.c_str());
        check(old ? "memory: our old hook" : "memory: somebody else's", module && otherHook(&path) == (old ? OtherHook::kOldOurs : OtherHook::kForeign) && fs::path(path) == file, fs::path(path).u8string());
        g_lines.clear(), g_notices.clear();
        lookForLateHook();
        check("memory: ... one that came later: a line and a notice", g_lines.size() == 1 && g_notices.size() == 1 && g_notices[0].find("ViceHook.dll") != std::string::npos, joined(g_lines));
        if (module) FreeLibrary(module);
    }
    const HMODULE menu = LoadLibraryW(f.put("c/ViceMenu.asi", g_files.otherHook).c_str());
    check("memory: our old menu without its hook: two menus would be there, so it counts as our old version", menu && otherHook(&path) == OtherHook::kOldOurs && fs::path(path).filename() == "ViceMenu.asi");
    if (menu) FreeLibrary(menu);
}
static void languageCases() {
    vtest::TempFolder f("startguardtest");
    g_home = (f.path() / "VINCO").wstring();
    const Language windows = playersLanguage();
    const auto is = [&](const char* what, const char* now, const char* old, Language expected) {
        if (now) f.put("VINCO/VINCO_Launch.ini", now);
        else DeleteFileW((g_home + L"\\VINCO_Launch.ini").c_str());
        if (old) f.put("ViceMenu_Launch.ini", old);
        else DeleteFileW((f.path() / "ViceMenu_Launch.ini").c_str());
        check(what, playersLanguage() == expected);
    };
    is("language: the one of the menu", "# a word\r\nshow=1\r\nlang=de\r\nstyle=0\r\n", nullptr, Language::kGerman);
    is("language: Spanish", "lang=es\n", nullptr, Language::kSpanish);
    is("language: English, whatever Windows speaks", "lang=en", nullptr, Language::kEnglish);
    is("language: a file with the mark of an editor in front", "\xEF\xBB\xBFlang=es\r\n", nullptr, Language::kSpanish);
    is("language: the old menu's, when the new one has none", nullptr, "lang=de\r\n", Language::kGerman);
    is("language: ... whatever Windows speaks", nullptr, "lang=es\r\n", Language::kSpanish);
    is("language: the new one goes before the old one", "lang=es\r\n", "lang=de\r\n", Language::kSpanish);
    is("language: one that the hook does not have, or none: that of Windows", "lang=xx\r\n#lang=de\r\n", nullptr, windows);
    is("language: ... also without files", nullptr, nullptr, windows);
    f.put("VINCO/VINCO_Launch.ini", "lang=de");
    check("language: texts are picked by it", std::string(inLanguage("one", "eins", "uno")) == "eins" && std::string(otherHookText(OtherHook::kOldOurs)).find("ist installiert") != std::string::npos &&
                                                  std::string(otherHookText(OtherHook::kForeign)).find("ein anderer Hook") != std::string::npos);
    check("start screen: wished for on every layer only by show=2", !startScreenWished());
    f.put("VINCO/VINCO_Launch.ini", "lang=de\r\nshow = 2\r\n");
    check("start screen: ... also with spaces", startScreenWished());
    f.put("VINCO/VINCO_Launch.ini", "lang=de\r\nshow=1\r\n");
    check("start screen: ... and show=1 is not that", !startScreenWished());
    for (const char* lang : {"lang=en", "lang=de", "lang=es"}) {
        f.put("VINCO/VINCO_Launch.ini", lang);
        const std::string named = tickTakenText("Suspect", "SUSPECT_NO_SPAWN_SPOT_HOOK=1"), plain = tickTakenText("", "");
        check(std::string("tick taken: the layer's switch when it has one, else the log, ") + lang,
              named.find("Suspect") != std::string::npos && named.find("SUSPECT_NO_SPAWN_SPOT_HOOK=1") != std::string::npos && plain.find("VINCO\\logs") != std::string::npos &&
                  plain.find("  ") == std::string::npos, named + " / " + plain);
        const std::string off = otherHookText(OtherHook::kOldOurs), still = otherHookText(OtherHook::kOldOurs, true);
        check(std::string("language: the old version that could not be switched off has a text of its own, ") + lang,
              off != still && still.find("ViceHook.dll") != std::string::npos && still.find("ViceMenu.asi") != std::string::npos && off.find("ViceHook.dll") == std::string::npos, still);
    }
}

// ---- the layer: a process that loads mods and then the game -------------------------------------------------------------------------------------------------------------------
// startguardtest --layer <report> <game> <steps ...>: a folder is loaded by the rules of the layer that players use, a file is loaded at once,
// and the words are: key (Insert is pressed and let go), late:<file> (loaded after the start of the hook), wait:<text> (until the log has it; wait:2x<text>: twice),
// early (the game plays as fast as it can while the hook still starts).
// It writes what it did into the report.
static std::string logsOf(const fs::path& mods) {
    std::string all;
    std::error_code e;
    for (fs::directory_iterator it(mods / "VINCO" / "logs", e), end; !e && it != end; it.increment(e))
        if (it->path().filename().wstring().rfind(L"VINCOHook_", 0) == 0) all += bytesOf(it->path());
    return all;
}
static int countOf(const std::string& text, const std::string& part) {
    int n = 0;
    for (size_t at = 0; (at = text.find(part, at)) != std::string::npos; at += part.size()) ++n;
    return n;
}
// Ends as soon as it holds, so the times below are only for when something is broken. They are long, because a busy machine can stop for half a minute,
// and such a stop alone never counts as time: enough looks belong to it, too.
constexpr int kReadyMs = 60000, kTextMs = 40000, kWindowMs = 45000, kProcessMs = 200000;
static bool until(const std::function<bool()>& holds, int ms) {
    const ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(ms);
    for (int looks = 0; !holds(); ++looks, Sleep(5))
        if (GetTickCount64() > end && looks > ms / 50) return false;
    return true;
}
static BOOL CALLBACK window(HWND w, LPARAM report) {
    DWORD process = 0;
    wchar_t kind[32] = L"", title[64] = L"", text[512] = L"";
    GetWindowThreadProcessId(w, &process), GetClassNameW(w, kind, 32);
    if (process != GetCurrentProcessId() || wcscmp(kind, L"#32770") != 0 || !IsWindowVisible(w)) return TRUE;
    GetWindowTextW(w, title, 64), GetDlgItemTextW(w, 0xFFFF, text, 512);
    *reinterpret_cast<std::string*>(report) += "window [" + fs::path(title).u8string() + "] " + fs::path(text).u8string() + "\n";
    PostMessageW(w, WM_COMMAND, IDOK, 0);
    return FALSE;
}
static int layer(int argc, wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    std::string report;
    std::vector<fs::path> folders;
    std::vector<std::wstring> seen, later;
    std::vector<std::string> awaited;
    int hooks = 0;
    bool key = false, early = false;
    const auto load = [&](const fs::path& file) {
        const std::string name = file.filename().u8string();
        const HMODULE module = LoadLibraryW(file.c_str());
        const DWORD error = module ? 0 : GetLastError();
        report += (module ? "loaded " : "failed ") + name + (module ? "" : " " + std::to_string(error)) + "\n";
        hooks += module && name == "VINCOHook.dll";
        return module != nullptr;
    };
    const auto small = [](std::wstring s) { return std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return c < 128 ? static_cast<wchar_t>(towlower(c)) : c; }), s; };
    const auto note = [&](const fs::path& folder) {
        if (std::find(folders.begin(), folders.end(), folder) == folders.end()) folders.push_back(folder);
    };
    for (int i = 4; i < argc; ++i) {
        const std::wstring step = argv[i];
        if (step == L"key") key = true;
        else if (step == L"early") early = true;
        else if (step.rfind(L"wait:", 0) == 0) awaited.push_back(fs::path(step.substr(5)).u8string());
        else if (step.rfind(L"late:", 0) == 0) later.push_back(step.substr(5));
        else if (!fs::is_directory(step)) load(step), note(fs::path(step).parent_path());
        else {
            note(step);
            std::vector<std::wstring> names = namesInFolder(step), waiting;
            bool host = false;
            for (const std::wstring& n : names) host |= small(n) == L"vicehook.dll";
            bool hostRuns = false;
            for (const std::wstring& n : names) {
                const std::wstring end = small(n).substr(n.size() < 4 ? 0 : n.size() - 4);
                if ((end != L".dll" && end != L".asi") || std::find(seen.begin(), seen.end(), small(n)) != seen.end()) continue;
                seen.push_back(small(n));
                if (host && end == L".asi") waiting.push_back(n);
                else if (load(fs::path(step) / n) && small(n) == L"vicehook.dll") hostRuns = true;
            }
            if (!hostRuns)
                for (const std::wstring& n : waiting) load(fs::path(step) / n);
        }
    }
    const auto logs = [&] {
        std::string all;
        for (const fs::path& f : folders) all += logsOf(f);
        return all;
    };
    const HMODULE game = LoadLibraryW(argv[3]);
    const auto playFrame = game ? reinterpret_cast<int (*)()>(GetProcAddress(game, "playFrame")) : nullptr;
    if (!playFrame) report += "no game\n";
    std::atomic<bool> began{false};
    std::thread play;  // the game's own thread, busy with frames
    if (early && playFrame) play = std::thread([&] {
        while (!began) playFrame();
    });
    until([&] {
        const std::string l = logs();
        return countOf(l, "ready ") + countOf(l, "stays off") + countOf(l, "this one does nothing") + countOf(l, "the hook stops here") >= hooks;
    }, kReadyMs);
    began = true;
    if (play.joinable()) play.join();
    for (const std::wstring& l : later) load(l);
    for (int i = 0; playFrame && i < 100; ++i)
        if (playFrame() != 77) report += "wrong answer\n";
    if (key)
        for (const int vk : {VK_INSERT, 0}) {
            for (const std::wstring& n : seen)
                if (const HMODULE module = GetModuleHandleW(n.c_str()))
                    if (const auto press = reinterpret_cast<void (*)(int)>(GetProcAddress(module, "standInKey"))) press(vk);
            for (int i = 0; playFrame && i < 10; ++i) playFrame();
        }
    for (const std::string& a : awaited) {
        const bool twice = a.rfind("2x", 0) == 0;
        if (!until([&] { return playFrame && playFrame(), countOf(logs(), twice ? a.substr(2) : a) > (twice ? 1 : 0); }, kTextMs)) report += "not in the log: " + a + "\n";
    }
    if (countOf(logs(), "is in this game") > 0) {
        std::string windows;
        until([&] { return EnumWindows(window, reinterpret_cast<LPARAM>(&windows)), !windows.empty(); }, countOf(logs(), "no window about it") ? 300 : kWindowMs);
        report += windows;
    }
    report += GetModuleHandleW(L"ViceHook.dll") ? "old name in memory\n" : "";
    std::ofstream(fs::path(argv[2]), std::ios::binary) << report << "end\n";
    TerminateProcess(GetCurrentProcess(), 0);  // so ends the game
    return 0;
}

struct Run {
    std::string report, log;
    bool active() const { return countOf(log, "ready ") > 0; }
    bool played() const { return countOf(log, "testplugin VINCO.asi: turn 1") > 0; }
    std::string all() const { return "\n--- layer\n" + report + "--- log\n" + log; }
};
static std::wstring g_desktop;
static Run start(const vtest::TempFolder& f, const std::vector<std::wstring>& steps) {  // one start of the game; the logs of earlier ones are cleared away
    wchar_t self[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, self, static_cast<DWORD>(std::size(self)));
    const fs::path report = f.path() / "report.txt";
    std::error_code e;
    fs::remove(report, e);
    std::wstring line = L"\"" + std::wstring(self) + L"\" --layer \"" + report.wstring() + L"\" \"" + g_files.game.wstring() + L"\"";
    std::vector<fs::path> mods;
    for (std::wstring s : steps) {
        const bool late = s.rfind(L"late:", 0) == 0;
        if (s != L"key" && s != L"early" && s.rfind(L"wait:", 0) != 0) {
            s = (f.path() / (late ? s.substr(5) : s)).wstring();
            const fs::path folder = fs::is_directory(s) ? fs::path(s) : fs::path(s).parent_path();
            if (std::find(mods.begin(), mods.end(), folder) == mods.end()) mods.push_back(folder), fs::remove_all(folder / "VINCO" / "logs", e);
        }
        line += L" \"" + ((late ? L"late:" : L"") + s) + L"\"";
    }
    STARTUPINFOW how = {sizeof how};
    how.lpDesktop = g_desktop.empty() ? nullptr : g_desktop.data();
    PROCESS_INFORMATION child = {};
    if (!CreateProcessW(self, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &how, &child)) return {"it did not start", {}};
    if (WaitForSingleObject(child.hProcess, kProcessMs) != WAIT_OBJECT_0) TerminateProcess(child.hProcess, 99), WaitForSingleObject(child.hProcess, 5000);
    DWORD code = 0;
    GetExitCodeProcess(child.hProcess, &code);
    CloseHandle(child.hThread), CloseHandle(child.hProcess);
    Run r;
    r.report = bytesOf(report);
    if (r.report.find("end\n") == std::string::npos) r.report += "it did not come to its end: " + std::to_string(code) + "\n";
    for (const fs::path& m : mods) r.log += logsOf(m);
    return r;
}
static bool inOrder(const std::string& text, std::initializer_list<const char*> parts) {
    size_t at = 0;
    for (const char* p : parts) {
        at = text.find(p, at);
        if (at == std::string::npos) return false;
        at += std::strlen(p);
    }
    return true;
}

// Paths in the log say <user> where the name of the player's folder stood: people attach it to public reports.
static bool namesNobody(const std::string& log) {
    const std::string users = ":\\Users\\";
    for (size_t at = 0; (at = log.find(users, at)) != std::string::npos;)
        if (log.compare(at += users.size(), 6, "<user>") != 0) return false;
    return true;
}

// The game's file under the name that the layer gives it. Its header names the made-up list of functions from the start: the hook may look at the
// image while Windows is still loading it.
static bool gameFile(const fs::path& from, const fs::path& to) {
    std::string bytes = bytesOf(from);
    const HMODULE module = LoadLibraryW(from.c_str());
    const auto* const list = module ? reinterpret_cast<const uint8_t*>(GetProcAddress(module, "g_functions")) : nullptr;
    if (!list) return false;
    const IMAGE_DATA_DIRECTORY place = {static_cast<DWORD>(list - reinterpret_cast<const uint8_t*>(module)), 4 * sizeof(RUNTIME_FUNCTION)};
    FreeLibrary(module);
    const size_t header = static_cast<size_t>(*reinterpret_cast<const int32_t*>(bytes.data() + 0x3C));
    std::memcpy(bytes.data() + header + offsetof(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION]), &place, sizeof place);
    std::ofstream(to, std::ios::binary) << bytes;
    return true;
}

static void startCases() {
    const HDESK desktop = CreateDesktopW((L"startguardtest-" + std::to_wstring(GetCurrentProcessId())).c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (desktop) g_desktop = L"startguardtest-" + std::to_wstring(GetCurrentProcessId());  // so that no window of a test comes before the user's eyes
    const auto newOnes = [](const vtest::TempFolder& f, const std::string& mods) {
        f.put(mods + "/VINCOHook.dll", g_files.newHook), f.put(mods + "/VINCO/VINCO.asi", g_files.plugin);
    };
    const auto oldOnes = [](const vtest::TempFolder& f, const std::string& mods) {
        f.put(mods + "/ViceHook.dll", g_files.oldHook), f.put(mods + "/ViceMenu.asi", g_files.oldMenu);
    };
    const auto switchedOff = [](const fs::path& mods) {
        return !there(mods / "ViceHook.dll") && !there(mods / "ViceMenu.asi") && there(mods / "ViceHook.dll.disabled") && there(mods / "ViceMenu.asi.disabled");
    };
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("mods/VINCO-VERSION.txt", "0.10.0"), f.put("mods/ViceMenu_Settings.ini", "settings"), f.put("mods/somebody.asi", "no DLL");
        const Run r = start(f, {L"mods", L"key"});
        check("start: the new one alone runs: its plugin's script has turns in the ticks", r.active() && r.played() && r.report.find("wrong answer") == std::string::npos, r.all());
        check("start: ... in the order of the specification",
              inOrder(r.log, {"VINCOHook 1.", "folder: ", "Windows ", "when the hook was loaded", "taken over: ViceMenu_Settings.ini", "image: ", "natives: 4 found", "stand-in: input start",
                              "stand-in: overlay start", "crash report: armed", "testplugin VINCO.asi: started", "detours: 2 of 2 on", "ready ", "tick: script thread 7 is chosen",
                              "tick: the first one", "read from its place", "testplugin VINCO.asi: turn 1"}), r.all());
        check("start: ... the log does not say whose folder it is", namesNobody(r.log), r.all());
        check("start: ... with the settings of the old version", bytesOf(f.path() / "mods/VINCO/VINCO_Settings.ini") == "settings" && there(f.path() / "mods/VINCO/VINCO_Takeover.txt"));
        check("start: ... no window, one hook", r.report.find("window") == std::string::npos && countOf(r.log, "ready ") == 1, r.all());
        check("start: Insert loads the plugins again", inOrder(r.log, {"plugins: reload", "testplugin VINCO.asi: stopped", "testplugin VINCO.asi: started", "plugins: 1 stopped, 1 started",
                                                                      "stand-in notice: ", "testplugin VINCO.asi: turn 1"}) && countOf(r.log, "plugins: reload") == 1, r.all());
        check("start: nothing went wrong on the way", r.log.find("a fault") == std::string::npos && r.log.find("could not") == std::string::npos, r.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), oldOnes(f, "mods");
        const Run first = start(f, {L"mods"});  // the layer goes on to the old hook while our thread renames it: who is first decides chance
        const bool oldRuns = first.report.find("old name in memory") != std::string::npos;
        check("start: copied over an old version: never two hooks at work", first.active() != oldRuns && first.played() != oldRuns, first.all());
        check("start: ... the old files are switched off", switchedOff(f.path() / "mods"), first.all());
        check("start: ... a window asks for another start when the old one was faster", (first.report.find("window [VINC\u00D8]") != std::string::npos) == oldRuns, first.all());
        const Run second = start(f, {L"mods"});
        check("start: ... the second start is the new one alone", second.active() && second.played() && second.report.find("ViceHook") == std::string::npos, second.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), oldOnes(f, "mods");
        const Run r = start(f, {L"mods/VINCOHook.dll"});
        check("start: old files that nobody has loaded: switched off first of all, and the new one runs", r.active() && r.played() && switchedOff(f.path() / "mods") &&
                                                                                                                   inOrder(r.log, {"ViceHook.dll is switched off", "ViceMenu.asi is switched off", "image: ", "ready "}), r.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods");
        const Run r = start(f, {L"mods", L"early"});
        check("start: the game calls all the time: the first tick comes when the plugins have started", r.active() && inOrder(r.log, {"testplugin VINCO.asi: started", "plugin: VINCO.asi runs", "tick: the first one",
                                                                                                                                     "testplugin VINCO.asi: turn 1"}) && r.report.find("wrong answer") == std::string::npos, r.all());
        SetEnvironmentVariableW(L"VINCO_STANDIN", L"fault");
        const Run bad = start(f, {L"mods"});
        SetEnvironmentVariableW(L"VINCO_STANDIN", nullptr);
        check("start: a fault in it: a line, the hook stops there, and the game plays on", countOf(bad.log, "the hook stops here") == 1 && bad.log.find("C0000005") != std::string::npos && !bad.active() && !bad.played() &&
                                                                                                 bad.report.find("wrong answer") == std::string::npos && bad.report.find("did not come to its end") == std::string::npos, bad.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), oldOnes(f, "mods"), f.put("mods/VINCO/VINCO_Launch.ini", "lang=de\r\n");
        const Run r = start(f, {L"mods/ViceHook.dll", L"mods/ViceMenu.asi", L"mods/VINCOHook.dll"});
        check("start: the old one was first: the new one stays off", !r.active() && !r.played() && countOf(r.log, "another hook is in this game") == 1 && countOf(r.log, "our own old version") == 1, r.all());
        check("start: ... and the path of the old one names nobody", namesNobody(r.log), r.all());
        check("start: ... before it touched anything of the game", r.log.find("natives: ") == std::string::npos && r.log.find("stand-in: ") == std::string::npos, r.all());
        check("start: ... DllMain had seen both", inOrder(r.log, {"an older hook was in memory and its menu was"}), r.all());
        check("start: ... the window says what to do, in the player's language", inOrder(r.report, {u8"window [VINC\u00D8]", "ist installiert", "Bitte starte das Spiel einmal neu."}), r.all());
        check("start: ... and the old files are switched off", switchedOff(f.path() / "mods"));
        const Run next = start(f, {L"mods"});
        check("start: ... so the next start is the new one", next.active() && next.played(), next.all());
    }
    {   // somebody holds the old file, so it cannot be renamed. Another start would only bring the same window
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), oldOnes(f, "mods"), f.put("mods/VINCO/VINCO_Launch.ini", "lang=de\r\n");
        const HANDLE held = CreateFileW((f.path() / "mods" / "ViceHook.dll").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        const Run r = start(f, {L"mods/ViceHook.dll", L"mods/ViceMenu.asi", L"mods/VINCOHook.dll"});
        CloseHandle(held);
        check("start: the old one was first and cannot be switched off: the window does not say it was", !r.active() && there(f.path() / "mods/ViceHook.dll") && countOf(r.report, "window ") == 1 &&
                                                                                                             r.report.find("abgeschaltet") == std::string::npos, r.all());
        check("start: ... but what the player has to do, and the log says it, too", inOrder(r.report, {u8"lie\u00DF sich nicht abschalten", "ViceHook.dll", "ViceMenu.asi", "Mod-Ordner"}) &&
                                                                                        countOf(r.log, "our own old version, not switched off") == 1, r.all());
        const Run next = start(f, {L"mods"});
        check("start: ... it is free again: switched off at the next start, or then the usual window", switchedOff(f.path() / "mods"), next.all());
    }
    {   // one bad plugin in the folder for plugins: the menu runs all the same
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("mods/VINCO/plugins/m_hangs.asi", g_files.plugin), f.put("mods/VINCO/plugins/n_next.asi", g_files.plugin);
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", L";m_hangs.asi:hang;");
        const Run r = start(f, {L"mods", L"key", L"wait:2xplugin: n_next.asi runs"});
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", nullptr);
        check("start: a plugin hangs in its vincoStart: the menu and the next one have their turns, it has none", r.active() && r.played() && countOf(r.log, "testplugin n_next.asi: turn 1") > 0 &&
                                                                                                                       r.log.find("testplugin m_hangs.asi: turn") == std::string::npos, r.all());
        check("start: ... the log names it, and the player is told", inOrder(r.log, {"plugin: m_hangs.asi is being started", "plugin: m_hangs.asi has not come back", "ready ", "stand-in notice: m_hangs.asi"}), r.all());
        check("start: ... and Insert loads the others again", inOrder(r.log, {"plugins: reload", "m_hangs.asi is still in the vincoStart", "plugins: 2 stopped, ", "testplugin VINCO.asi: turn 1"}) && r.report.find("not in the log") == std::string::npos, r.all());
    }
    {   // one that hangs already while Windows loads it: the event comes after half a minute, so there is time for ticks and for Insert
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("mods/VINCO/plugins/m_hangs.asi", g_files.plugin), f.put("mods/VINCO/plugins/n_next.asi", g_files.plugin);
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", L";m_hangs.asi:hang-load;");
        const Run r = start(f, {L"mods", L"key"});
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", nullptr);
        check("start: a plugin hangs while Windows loads it: the menu has its turns", r.active() && r.played() && inOrder(r.log, {"plugin: VINCO.asi runs", "plugin: m_hangs.asi is being started", "Windows has not finished loading m_hangs.asi",
                                                                                                                                 "ready ", "tick: the first one", "testplugin VINCO.asi: turn 1"}), r.all());
        check("start: ... Insert is heard, and the game does not wait for Windows", inOrder(r.log, {"testplugin VINCO.asi: turn 1", "plugins: the reload waits"}) && r.log.find("testplugin m_hangs.asi") == std::string::npos &&
                                                                                          r.report.find("did not come to its end") == std::string::npos, r.all());
    }
    {   // a plugin whose thread registers something as its last act
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("mods/VINCO/plugins/m_late.asi", g_files.plugin), f.put("mods/VINCO/plugins/n_no.asi", g_files.plugin);
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", L";m_late.asi:last-act;n_no.asi:last-act;n_no.asi:refuse;");
        const Run r = start(f, {L"mods", L"key", L"wait:2xplugin: m_late.asi runs", L"wait:2xplugin: n_no.asi does not want to run"});
        SetEnvironmentVariableW(L"VINCO_TESTPLUGIN", nullptr);
        check("start: a thread that registers a script until vincoStop has its end: the game plays on after a reload", r.report.find("did not come to its end") == std::string::npos && r.report.find("not in the log") == std::string::npos &&
                                                                                                                          inOrder(r.log, {"testplugin m_late.asi: stopped", "plugins: 2 stopped, ", "testplugin VINCO.asi: turn 1"}) &&
                                                                                                                          r.log.find("a fault") == std::string::npos && r.log.find("C0000005") == std::string::npos && r.log.find("has ended") == std::string::npos, r.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("mods/ViceHook.dll", g_files.otherHook), f.put("mods/theirs.asi", "no DLL"), f.put("mods/VINCO/VINCO_Launch.ini", "lang=en\r\n");
        const Run r = start(f, {L"mods"});
        check("start: somebody else's hook is there: ours stays off", !r.active() && !r.played() && inOrder(r.log, {"another hook is in this game", "not ours"}), r.all());
        check("start: ... says why, once", countOf(r.report, "window ") == 1 && inOrder(r.report, {"Another hook (ViceHook.dll) is already in this game."}), r.all());
        check("start: ... and does not touch it", bytesOf(f.path() / "mods/ViceHook.dll") == g_files.otherHook);
        f.put("mods/VINCO/VINCO_ReleaseTest.txt", "");
        const Run quiet = start(f, {L"mods"});
        check("start: an automatic test gets no window that nobody closes", !quiet.active() && countOf(quiet.report, "window ") == 0 && countOf(quiet.log, "no window about it") == 1, quiet.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "a"), newOnes(f, "b");
        const Run r = start(f, {L"a/VINCOHook.dll", L"b/VINCOHook.dll"});
        check("start: two copies of ours: one works, the other one says a word and does nothing", countOf(r.log, "ready ") == 1 && countOf(r.log, "this one does nothing") == 1 && r.played() &&
                                                                                                    countOf(r.log, "testplugin VINCO.asi: started") == 1, r.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "a"), oldOnes(f, "b");
        const Run r = start(f, {L"a", L"b"});
        check("start: the old one lies in a second folder: ours stays off and switches it off there", !r.active() && countOf(r.report, "window ") == 1 && switchedOff(f.path() / "b") &&
                                                                                                            countOf(r.log, "is switched off") == 2, r.all());
        const Run next = start(f, {L"a", L"b"});
        check("start: ... the next start is the new one", next.active() && next.played(), next.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        f.put("mods/VINCOHook.dll", g_files.newHook);
        const Run r = start(f, {L"mods", L"wait:stand-in: the picture is there"});
        check("start: without the folder VINCO: no menu, but the log and the screen say why", r.active() && inOrder(r.log, {"the menu is missing", "ready "}) && countOf(r.log, "stand-in text: ") == 2, r.all());
    }
    {
        vtest::TempFolder f("startguardtest");
        newOnes(f, "mods"), f.put("late/ViceHook.dll", g_files.otherHook);
        const Run r = start(f, {L"mods", L"late:late/ViceHook.dll"});
        check("start: another hook that comes later: ours goes on, with a line and a notice", r.active() && r.played() && inOrder(r.log, {"ready ", "came into the game after ours", "stand-in notice: "}),
              r.all());
    }
    if (desktop) CloseDesktop(desktop);
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc > 4 && !wcscmp(argv[1], L"--layer")) return layer(argc, argv);
    for (int i = 1; i < argc; ++i)
        if (!there(argv[i])) argc = 0;
    if (argc != 7) return std::puts("startguardtest <new hook> <old hook> <old menu> <other hook> <game> <plugin>"), 2;
    g_files = {bytesOf(argv[1]), bytesOf(argv[2]), bytesOf(argv[3]), {}, bytesOf(argv[4]), bytesOf(argv[6]), fs::absolute(argv[5])};
    g_files.oldStudio = g_files.otherHook;
    const size_t at = g_files.oldStudio.find("xsAvailable");
    if (!check("(the old 3D module can be made)", at != std::string::npos)) return vtest::finish("startguardtest");
    g_files.oldStudio[at] = 'v';
    vtest::TempFolder own("startguardtest");  // copies of plugins go here, too
    SetEnvironmentVariableW(L"TMP", own.path().c_str()), SetEnvironmentVariableW(L"TEMP", own.path().c_str());
    {
        vtest::TempFolder game("game");  // the layer names its images like this
        const fs::path image = game.path() / "victory-image-0123456789.dll";
        check("(the made-up game can be made)", gameFile(g_files.game, image));
        g_files.game = image;
        readerCases();
        folderCases();
        memoryCases();
        languageCases();
        startCases();
    }
    return vtest::finish("startguardtest");
}
#endif
