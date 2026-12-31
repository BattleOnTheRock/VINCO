// The layer this game runs under: where it keeps the saves and its keys. The table of the layers is hook/layers_known.h.
//
//   running()    the layer this game runs under; `known` null when nobody knows its program
//   saveRoots()  its data folders, where <title>\saves lies. Only those that exist
//   system()     "Windows", or "Wine 9.0 on Linux", "Wine 9.0 on macOS"
//
// For a layer we know only its own folders count. Two layers on one PC have saves of their own, and a copy of the wrong ones would look
// like a safety that is none. Only when the program is unknown all folders are asked, and the newest saves win.
//
// Tested by tests/layerstest.cpp.
#pragma once
#include "../hook/layers_known.h"
#include "folders.h"

#include <functional>
#include <iterator>
#include <string_view>
#include <vector>

namespace vhlayers {

struct Running {
    std::string program;           // "vodka.exe"
    const Known* known = nullptr;
};
inline const Running& running() {
    static const Running r{std::filesystem::path(realProgram()).u8string(), found().known};
    return r;
}
inline bool startAway() { return startAway(running().known); }
inline bool startNever() { return startNever(running().known); }
inline bool takesF4() { return running().known && running().known->takesF4; }
inline bool isFamily(Family f) { return running().known && running().known->family == f; }

// "--data <folder>" or "--data=<folder>" on the command line of the layer, as clancy-larp takes it; empty when there is none.
inline std::wstring dataArgument(std::wstring_view line) {
    constexpr std::wstring_view kName = L"--data";
    for (size_t at = line.find(kName); at != std::wstring_view::npos; at = line.find(kName, at + 1)) {
        if (at && line[at - 1] != L' ' && line[at - 1] != L'"') continue;
        size_t from = at + kName.size();
        if (from >= line.size() || (line[from] != L' ' && line[from] != L'=')) continue;
        while (from < line.size() && (line[from] == L' ' || line[from] == L'=')) ++from;
        const bool quoted = from < line.size() && line[from] == L'"';
        if (quoted) ++from;
        return std::wstring(line.substr(from, line.find(quoted ? L'"' : L' ', from) - from));
    }
    return {};
}

// Where the saves of this layer may lie, the likeliest first; `known` null: of every layer. Whether a folder exists is not asked here.
inline std::vector<std::filesystem::path> dataFolders(const Known* known, const std::function<std::wstring(const wchar_t*)>& setting = vhfolders::setting,
                                                      std::wstring_view commandLine = GetCommandLineW()) {
    std::vector<std::filesystem::path> out;
    const auto add = [&out](const std::filesystem::path& p) {
        if (!p.empty()) out.push_back(vhfolders::reachable(p));
    };
    add(dataArgument(commandLine));
    const auto each = [&](auto&& what) {
        if (known) what(*known);
        else
            for (const Known& k : kLayers) what(k);
    };
    each([&](const Known& k) { eachOf(k.settings, [&](const std::wstring& name) { add(setting(name.c_str())); }); });
    const std::wstring local = setting(L"LOCALAPPDATA"), roaming = setting(L"APPDATA");
    each([&](const Known& k) {
        eachOf(k.folders, [&](const std::wstring& folder) {
            if (folder == L"beside") add(layerFile(L"data"));
            else if (const std::wstring& base = folder[0] == L'L' ? local : roaming; !base.empty()) add(std::filesystem::path(base) / folder.substr(2));
        });
    });
    return out;
}

inline std::vector<std::filesystem::path> saveRoots(const Known* known = running().known) {
    std::vector<std::filesystem::path> roots;
    for (const std::filesystem::path& p : dataFolders(known)) {
        std::error_code e;
        if (!std::filesystem::is_directory(p, e)) continue;
        bool there = false;
        for (const std::filesystem::path& r : roots) there = there || std::filesystem::equivalent(r, p, e);
        if (!there) roots.push_back(p);
    }
    return roots;
}

// The file with the keys: folders.h knows the two usual ones. Some layers name theirs in a setting of their own, others have a bindings.ini
// beside them and no controls.ini.
inline LayerKeys keyFile(const Known* known = running().known) {
    LayerKeys keys = layerKeys();
    if (keys.named) return keys;
    if (known)
        eachOf(known->keys, [&](const std::wstring& name) {
            if (const std::wstring file = vhfolders::setting(name.c_str()); !file.empty() && !keys.named) keys = {vhfolders::reachable(file), true};
        });
    std::error_code e;
    if (!keys.named && !std::filesystem::exists(keys.file, e))
        if (const auto other = layerFile(L"bindings.ini"); std::filesystem::exists(other, e)) keys.file = other;
    return keys;
}

// Wine says what it is in ntdll.dll. Some builds hide it; then it reads "Windows", as the game does.
inline std::string systemText(const char* wine, const char* host) {
    if (!wine) return "Windows";
    const std::string on = !host ? "" : !strcmp(host, "Darwin") ? " on macOS" : std::string(" on ") + host;
    return std::string("Wine ") + wine + on;
}
inline const std::string& system() {
    static const std::string text = [] {
        const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        const auto version = nt ? reinterpret_cast<const char*(__cdecl*)()>(reinterpret_cast<void*>(GetProcAddress(nt, "wine_get_version"))) : nullptr;
        const auto host = nt ? reinterpret_cast<void(__cdecl*)(const char**, const char**)>(reinterpret_cast<void*>(GetProcAddress(nt, "wine_get_host_version"))) : nullptr;
        const char *name = nullptr, *release = nullptr;
        if (host) host(&name, &release);
        return systemText(version ? version() : nullptr, name);
    }();
    return text;
}

// "Tequila (tequila.exe), Wine 9.0 on Linux": for the log, About and the Release test. No path in it.
inline std::string text() {
    const Running& r = running();
    return (r.known ? std::string(r.known->name) + " (" + r.program + ")" : r.program + " (a layer we do not know)") + ", " + system();
}

}  // namespace vhlayers
