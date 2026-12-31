// A stand-in for the table a plugin gets from the hook, for programs that build parts of the menu without it:
//   VincoHook table = vtest::makeHook();  table.fill = myFill;  vinco::hook = &table;
// Nothing is drawn, natives give zeros, nothing is made in the game. The folders lie in %TEMP% and go away with the program; what a
// program left there that crashed or was stopped goes when the next one makes its own.
#pragma once
#include <windows.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <string>
#include <system_error>

#include "vinco/hook.h"

namespace vtest {
namespace hook_stand {

inline bool hasEnded(DWORD process) {
    const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, process);
    if (!h) return GetLastError() == ERROR_INVALID_PARAMETER;  // there is none; one that we may not ask counts as running
    const bool ended = WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
    CloseHandle(h);
    return ended;
}
// Takes away the folders vinco-hook-<process>-<number> of programs that do not run any more. Another program may do the same right now.
inline void sweep(const std::filesystem::path& temp) {
    WIN32_FIND_DATAW found;
    const HANDLE list = FindFirstFileW((temp / L"vinco-hook-*").c_str(), &found);
    if (list == INVALID_HANDLE_VALUE) return;
    do {
        if ((found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != FILE_ATTRIBUTE_DIRECTORY) continue;
        const wchar_t* const number = found.cFileName + std::wcslen(L"vinco-hook-");
        wchar_t* end = nullptr;
        const unsigned long long process = std::iswdigit(*number) ? std::wcstoull(number, &end, 10) : ~0ull;
        if (process > 0xFFFFFFFFull || *end != L'-' || !std::iswdigit(end[1])) continue;
        std::wcstoull(end + 1, &end, 10);
        std::error_code e;
        if (!*end && hasEnded(static_cast<DWORD>(process))) std::filesystem::remove_all(temp / found.cFileName, e);
    } while (FindNextFileW(list, &found));
    FindClose(list);
}

struct Folders {  // one for the program, laid out as beside the real hook, so "scripts" beside it is the test's own as well
    std::filesystem::path root;
    std::wstring home, logs;
    Folders() {
        std::error_code e;
        const std::filesystem::path temp = std::filesystem::temp_directory_path(e);
        sweep(temp);
        const std::string name = "vinco-hook-" + std::to_string(GetCurrentProcessId()) + "-";
        for (int n = 0; n < 1000; ++n)  // a DLL of this program may have made one, too
            if (std::filesystem::create_directory(root = temp / (name + std::to_string(n)), e)) break;
        home = (root / "VINCO").wstring(), logs = home + L"\\logs";
        std::filesystem::create_directories(logs, e);
        if (e) std::printf("the stand-in table has no folder: %s\n", e.message().c_str());
    }
    ~Folders() {
        std::error_code e;
        std::filesystem::remove_all(root, e);
        if (e) std::printf("left behind: %s\n", root.string().c_str());
    }
    Folders(const Folders&) = delete;
    Folders& operator=(const Folders&) = delete;
};
inline const Folders& folders() {
    static const Folders f;
    return f;
}
inline void empty(char* out, uint32_t size) {
    if (out && size) *out = 0;
}
inline uint32_t logPath(const char* base, char* out, uint32_t size) {
    if (!base || !*base || std::strlen(base) > 127 || std::strpbrk(base, "\\/:*?\"<>|")) return 0;
    const std::string path = std::filesystem::path(folders().logs + L"\\").u8string() + base + ".log";
    const uint32_t need = static_cast<uint32_t>(path.size()) + 1;
    if (out && size >= need) std::memcpy(out, path.c_str(), need);
    return need;
}
inline int nextTexture() {
    static std::atomic<int> next{0};
    return next++;
}

}  // namespace hook_stand

inline VincoHook makeHook() {
    using namespace hook_stand;
    VincoHook h = {};
    h.size = sizeof(VincoHook), h.version = VINCO_VERSION, h.oldest = 1, h.hookVersion = 0x010000;
    h.gameBuild = 1794606036u, h.facts = VINCO_KNOWN_BUILD;  // but no image: gameBase stays null
    h.folder = folders().home.c_str(), h.logFolder = folders().logs.c_str();

    h.addScript = [](VincoScriptFn main) { return main ? 1 : 0; };  // never run
    h.wait = [](uint32_t) {};
    h.callNative = [](uint64_t, const uint64_t*, int count, uint64_t* result, uint32_t* fault) -> int {
        std::memset(result, 0, 16 * sizeof(uint64_t));
        if (fault) *fault = 0;
        return count < 0 || count > 32 ? VINCO_CALL_BAD_COUNT : VINCO_CALL_DONE;
    };
    h.hasNative = [](uint64_t) { return 1; };

    h.addKeys = h.dropKeys = [](VincoKeyFn) {};
    h.keyDown = [](int) { return 0; };
    h.blockInput = [](uint32_t) {};
    h.blockInputFor = [](uint32_t, uint32_t) {};
    h.blockKey = h.mouseMode = [](int) {};
    h.mousePosition = [](float* x, float* y) -> int {  // the main screen stands for the window
        POINT p;
        if (!GetCursorPos(&p)) return 0;
        *x = static_cast<float>(p.x) / static_cast<float>(GetSystemMetrics(SM_CXSCREEN));
        *y = static_cast<float>(p.y) / static_cast<float>(GetSystemMetrics(SM_CYSCREEN));
        return 1;
    };
    h.mouseWheel = [] { return 0; };

    h.fill = [](const VincoArea*, uint32_t) {};
    h.text = [](const char*, float, float, const VincoTextLook*) {};
    h.polygon = [](const float*, int, uint32_t) {};
    h.polygonBlend = [](const float*, int, uint32_t, uint32_t, float, float, float, float) {};
    h.textureFile = [](const char* path) { return path && *path ? nextTexture() : -1; };
    h.textureBitmap = [] { return nextTexture(); };
    h.textureUpdate = [](int texture, const uint32_t* bgra, int width, int height) {
        return texture >= 0 && bgra && width >= 1 && width <= 2048 && height >= 1 && height <= 2048 ? 1 : 0;
    };
    h.textureFree = [](int) {};
    h.image = [](int, const VincoArea*, const VincoPixels*, float) {};
    h.directBegin = h.directEnd = h.directStays = [] {};
    h.textFilter = [](VincoTextFn) {};
    h.sharp = h.notifyPlace = [](int) {};
    h.notify = [](const char* text) { std::printf("[notice] %s\n", text ? text : ""); };

    h.freezeClock = [](int) { return 0; };
    h.hidePhase = [](int, int) { return 0; };
    h.showPhase = [](int, int, const uint8_t*) {};
    h.mirrorGlass = h.mirrorView = [](const VincoRef*, const float*, uint32_t*) { return -1; };
    h.mirrorOff = [] {};
    h.mirrorHold = [](const VincoRef*, const VincoRef*, const VincoMirrorHold*, VincoMirrorHeld*) { return -1; };
    h.startPed = h.startVehicle = [](uint64_t, const float*, float) -> uint32_t { return 0; };
    h.startObject = [](uint64_t, const float*) -> uint32_t { return 0; };
    h.startGive = [](const VincoRef*, uint32_t) -> uint32_t { return 0; };
    h.taskState = [](uint32_t, VincoRef*) { return 3; };
    h.vehicleParts = [](const VincoRef*, uint32_t*, int) { return -1; };
    h.addVehiclePart = h.dropVehiclePart = [](const VincoRef*, uint32_t) { return 0; };

    h.log = [](const char* text) { std::printf("[log] %s\n", text ? text : ""); };
    h.logPath = logPath;
    h.hookList = [](char* out, uint32_t size) -> uint32_t { return empty(out, size), 1; };  // an empty text needs its 0
    h.lastCrash = [](char*, uint32_t) -> uint32_t { return 0; };
    h.setDoing = [](const char*) {};
    h.noteStep = [](const char*, const char*) {};
    h.noteState = [](const char*) {};
    h.steps = [](char* out, uint32_t size) -> uint32_t { return empty(out, size), 1; };
    h.padButtons = [](uint32_t* buttons) { return buttons ? static_cast<int>(*buttons = 0) : 0; };
    h.watchNames = [](const char*, char* out, uint32_t size) { empty(out, size); };
    h.watchCount = [](int, char* out, uint32_t size) { empty(out, size); };
    h.watchStop = [](char* out, uint32_t size) { empty(out, size); };
    h.watchState = [](char* out, uint32_t size) { return empty(out, size), 0; };
    h.watchNext = [](uint64_t, char* out, uint32_t size) -> uint64_t { return empty(out, size), 0; };
    h.padStick = [](int, float* x, float* y) { return *x = *y = 0.f, 0; };
    h.keepPicture = [] {};
    h.holdPictures = [](const VincoHeld*, int, int, VincoHeldCount* out) { return (out ? void(*out = {}) : void()), 0; };
    h.holdLights = [](const VincoLight*, int, int, VincoHeldCount* out) { return (out ? void(*out = {}) : void()), 0; };
    h.answerNative = [](uint64_t, VincoAnswerFn, void*) { return 0; };
    h.limitShots = [](const VincoRef*, int, int, int, VincoShots* out) { return (out ? void(*out = {}) : void()), 0; };
    h.ownPixels = [](const VincoOwnPixels*, int, VincoOwnPixelsCount* out) { return (out ? void(*out = {}) : void()), 0; };
    h.padFeel = [](const VincoPadFeel*, int, VincoPadState* out) { return (out ? void(*out = {}) : void()), 0; };
    return h;
}

// The place in the table of the first function that is missing, 0: all are there. Finds a new field that was forgotten above.
inline size_t missingFunction(const VincoHook& h) {
    for (size_t at = offsetof(VincoHook, addScript); at < sizeof(VincoHook); at += sizeof(void*)) {
        void* function;
        std::memcpy(&function, reinterpret_cast<const char*>(&h) + at, sizeof function);
        if (!function) return at;
    }
    return 0;
}

}  // namespace vtest
