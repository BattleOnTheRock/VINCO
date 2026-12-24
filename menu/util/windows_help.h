// Three questions to Windows that the menu asks: the name of a key, the module an address lies in, a text into the clipboard.
// Windows only, nothing of the game. Tested by tests/helperstest.cpp.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "../key_names.h"
#include "../text_core.h"

namespace winhelp {

// Windows' own name of the key at this place of the keyboard, "" when it has none.
inline std::string nameAtScan(UINT scan, bool extended) {
    wchar_t name[64] = {};
    const int n = GetKeyNameTextW(static_cast<LONG>(scan << 16 | (extended ? 1u << 24 : 0u)), name, 64);
    return n > 0 ? textcore::fromWide(std::wstring_view(name, static_cast<std::size_t>(n))) : std::string();
}

// Windows' name of a key as people can read it. The German layout calls Num * and Num / both " (ZEHNERTASTATUR)": the sign in front is lost.
// Such a name says nothing, so the text on the cap stands in for it ("Num *"); "" when there is none.
inline std::string readableName(const std::string& windows, int vk) {
    if (!windows.empty() && windows[0] != ' ') return windows;
    const char* cap = windows.empty() ? nullptr : vhkeyname::capOf(vk);
    return cap ? cap : "";
}

// The name of a key for people, UTF-8, in the language of the keyboard: "none" for 0, "key N" when Windows has no name.
// (The fixed short names of the menu are in key_names.h; keyLabel asks those first.)
inline std::string vkName(int vk) {
    if (vk == 0) return "none";
    const std::string number = "key " + std::to_string(vk);
    if (vk < 0 || vk > 0xFF) return number;
    // Low byte: the scan code. The byte above says E0 or E1 for a key with a prefix, but not for all of them, so these are named:
    // without the "extended" bit Windows answers with the key of the number pad that has the same scan code.
    const UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC_EX);
    bool extended = (scan >> 8 & 0xFF) == 0xE0;
    switch (vk) {
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN: case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_INSERT: case VK_DELETE: case VK_DIVIDE: case VK_NUMLOCK: case VK_RCONTROL: case VK_RMENU: case VK_LWIN: case VK_RWIN:
        case VK_APPS: extended = true; break;
        case VK_PAUSE: extended = false; break;  // shares its scan code with Num Lock
        case VK_SNAPSHOT: extended = true; break;  // Windows gives 0x54, the code of Alt + Print Screen, which has no name
        default: break;
    }
    const UINT code = vk == VK_PAUSE ? 0x45 : vk == VK_SNAPSHOT ? 0x37 : scan & 0xFF;
    if (code == 0) return number;
    const std::string text = nameAtScan(code, extended);
    // A key with a prefix that has no name of its own (volume, browser, player) gets that of the key without the prefix: volume up was "B".
    if (extended && text == nameAtScan(code, false)) return number;
    const std::string name = readableName(text, vk);
    return name.empty() ? number : name;
}

// Where an address lies, for the log: "VINCO.asi+0x1A2B3C", "game+0x..." for the program itself (as the hook writes it), "?" for no module.
inline std::string placeInCode(const void* at) {
    HMODULE module = nullptr;
    if (!at || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<const wchar_t*>(at), &module) || !module) return "?";
    std::string name = "game";
    if (module != GetModuleHandleW(nullptr)) {
        wchar_t file[MAX_PATH] = {};
        const DWORD n = GetModuleBaseNameW(GetCurrentProcess(), module, file, MAX_PATH);
        if (n == 0) return "?";
        name = textcore::fromWide(std::wstring_view(file, n));
    }
    char offset[24];
    std::snprintf(offset, sizeof offset, "+0x%llX",
                  static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(at) - reinterpret_cast<uintptr_t>(module)));
    return name + offset;
}

// The text into the clipboard. False, and the clipboard as it was as far as possible, when the text is no UTF-8, when there is no memory
// or when another program holds the clipboard. One try, no waiting. `owner` is a window of ours or the game's: without one, emptying the
// clipboard can make the next step fail.
inline bool copyToClipboard(HWND owner, const std::string& utf8) {
    if (utf8.size() >= INT_MAX) return false;
    // Everything is ready before the clipboard is opened: a bad text must not empty it.
    const int bytes = static_cast<int>(utf8.size());
    const int letters = bytes ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, nullptr, 0) : 0;
    if (bytes && letters <= 0) return false;
    const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (static_cast<SIZE_T>(letters) + 1) * sizeof(wchar_t));
    if (!memory) return false;
    bool good = false;
    if (auto* to = static_cast<wchar_t*>(GlobalLock(memory))) {
        good = letters == 0 || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, to, letters) == letters;
        to[letters] = 0;
        GlobalUnlock(memory);
    }
    if (good && OpenClipboard(owner)) {
        good = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        CloseClipboard();
        if (good) return true;  // the memory belongs to the clipboard now
    }
    GlobalFree(memory);
    return false;
}

}  // namespace winhelp
