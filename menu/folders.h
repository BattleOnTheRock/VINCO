// Where our files are. The hook says it (folder and logFolder of its table), never the path of our own module: what runs
// is a copy in a temporary folder.
//   dataFolder()     mods\VINCO: what comes with a release and what belongs to the player
//   logsFolder()     mods\VINCO\logs
//   scriptsFolder()  mods\scripts: the Lua mods, ours and other people's
//   layerFolder()    the folder above mods: the game layer with its save data and its keys
//   layerFile(name)  a file or folder of the layer. The mods folder may lie somewhere else than the layer, so the folder of the
//                    running program is asked, too
// Before vincoStart they are empty. Paths may be long: nothing here is cut at 260 characters. And they may have letters that the code page
// of Windows does not know (a Russian name on a German Windows): pass them on as paths, and as text only with u8string().
// Tested by tests/folderstest.cpp, the whole menu in such folders by tests/startfoldertest.cpp.
#pragma once
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

#include <filesystem>
#include <initializer_list>
#include <string>
#include <system_error>

#include "../sdk/vinco/calls.h"

namespace vhfolders {

// Windows opens a path of 260 characters and more only when it is written as \\?\C:\... Nobody writes it like that, so a folder stays
// as people know it for as long as the files below it fit into the 259 characters of the usual form: ROOM is what the longest of
// their names takes, with the '\' in front.
constexpr std::size_t kLongest = 259;
constexpr std::size_t kRoom = 99;                        // in mods\VINCO and mods\scripts; what comes with a release takes 60
constexpr std::size_t kPicture = 114;                    // a picture of the Release test: its name is cut to that (release_test.inc)
constexpr std::size_t kLogRoom = 1 + 30 + 1 + kPicture;  // in the logs: release-test-2026-12-23_100000\<picture>
inline std::filesystem::path reachable(const std::filesystem::path& p, std::size_t room = kRoom) {
    const std::wstring& s = p.native();
    if (s.size() + room <= kLongest || s.compare(0, 4, L"\\\\?\\") == 0) return p;
    // behind \\?\ Windows takes a path as it stands: no '/', no "..", no separator twice
    std::wstring same = p.lexically_normal().native();
    if (same.size() > 2 && same[1] == L':' && same[2] == L'\\') return L"\\\\?\\" + same;
    if (same.compare(0, 2, L"\\\\") == 0) return L"\\\\?\\UNC" + same.substr(1);
    return p;
}

// A file below one of our folders whose name comes with '/' ("thumbs/clothing_1.png"). Behind \\?\ Windows no longer turns '/'
// into '\' and finds nothing: such a name goes through here, or it is written with '\' at once.
inline std::filesystem::path inside(const std::filesystem::path& folder, const std::filesystem::path& name) { return (folder / name).make_preferred(); }

// And back: as people and the Windows Explorer write it.
inline std::filesystem::path plain(const std::filesystem::path& p) {
    const std::wstring& s = p.native();
    if (s.compare(0, 8, L"\\\\?\\UNC\\") == 0) return L"\\\\" + s.substr(8);
    if (s.compare(0, 4, L"\\\\?\\") == 0) return s.substr(4);
    return p;
}

inline std::filesystem::path from(const wchar_t* folder, std::size_t room = kRoom) { return folder && *folder ? reachable(folder, room) : std::filesystem::path(); }

// The text of an environment variable in its full length; empty when it is not set.
inline std::wstring setting(const wchar_t* name) {
    std::wstring text;
    for (DWORD need = GetEnvironmentVariableW(name, nullptr, 0); need > text.size();) {
        text.resize(need);
        const DWORD n = GetEnvironmentVariableW(name, text.data(), need);
        if (n < need) return text.resize(n), text;
        need = n;  // it has grown in between
    }
    return {};
}

// The running program (the game, started by its layer) and its folder; empty when Windows does not tell.
inline std::filesystem::path programFile() {
    for (std::wstring text(MAX_PATH, L'\0'); text.size() <= 0x10000; text.resize(text.size() * 2)) {
        const DWORD n = GetModuleFileNameW(nullptr, text.data(), static_cast<DWORD>(text.size()));
        if (n == 0) break;
        if (n < text.size()) return text.resize(n), std::filesystem::path(text);
    }
    return {};
}
inline std::filesystem::path programFolder() { return programFile().parent_path(); }

// The first of the folders that holds the name. When none does: where the first one would have it, so that a message can say so.
inline std::filesystem::path firstWith(std::initializer_list<std::filesystem::path> folders, const std::filesystem::path& name) {
    std::filesystem::path first;
    for (const auto& folder : folders) {
        if (folder.empty()) continue;
        const auto file = reachable(inside(folder, name));
        std::error_code ec;
        if (std::filesystem::exists(file, ec)) return file;
        if (first.empty()) first = file;
    }
    return first;
}

// What the Windows Explorer is handed to show FOLDER, with a '\' at its end; empty when it is no folder. Without that '\' Windows first looks for a
// program of the name: beside the folder "logs" a file "logs.cmd" ran in its place (tried on Windows 11, 2026-12-26; ".bat", ".exe" and ".com"
// go the same way). Such a file comes with any archive that is unpacked into the mods folder.
inline std::wstring folderToShow(const std::filesystem::path& folder) {
    std::error_code ec;
    if (folder.empty() || !std::filesystem::is_directory(folder, ec) || ec) return {};
    std::wstring text = plain(folder).native();
    for (wchar_t& c : text) if (c == L'/') c = L'\\';
    if (text.back() != L'\\') text += L'\\';
    return text;
}
// Shows a folder to the player, in a window of the Explorer. The one place in the menu that hands something to the shell: it starts no program
// and opens no file, whatever lies there. False: it is no folder, or Windows refused.
inline bool showFolder(const std::filesystem::path& folder) {
    const std::wstring text = folderToShow(folder);
    return !text.empty() && reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"explore", text.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

// This run's log file with this name ("VINCO_Signals"), beside the hook's own; empty when the hook cannot say.
inline std::filesystem::path runLog(const char* name) {
    if (!vinco::has(&VincoHook::logPath)) return {};
    std::string text(vinco::hook->logPath(name, nullptr, 0), '\0');
    if (text.empty() || vinco::hook->logPath(name, text.data(), static_cast<uint32_t>(text.size())) != text.size()) return {};
    text.pop_back();  // the closing 0
    return reachable(std::filesystem::u8path(text));
}

}  // namespace vhfolders

inline std::filesystem::path dataFolder() { return vinco::has(&VincoHook::folder) ? vhfolders::from(vinco::hook->folder) : std::filesystem::path(); }
inline std::filesystem::path logsFolder() { return vinco::has(&VincoHook::logFolder) ? vhfolders::from(vinco::hook->logFolder, vhfolders::kLogRoom) : std::filesystem::path(); }
inline std::filesystem::path scriptsFolder() {
    const auto data = dataFolder();
    return data.empty() ? data : data.parent_path() / L"scripts";
}
inline std::filesystem::path layerFolder() { return dataFolder().parent_path().parent_path(); }
inline std::filesystem::path layerFile(const std::filesystem::path& name) { return vhfolders::firstWith({layerFolder(), vhfolders::programFolder()}, name); }

// The file that says which keyboard key stands for which button of the pad: the one the layer names (LARP_MNK_BINDINGS), else controls.ini.
struct LayerKeys {
    std::filesystem::path file;
    bool named = false;  // the layer named it: VODKA, its bindings.ini
};
inline LayerKeys layerKeys() {
    if (const auto named = vhfolders::setting(L"LARP_MNK_BINDINGS"); !named.empty()) return {vhfolders::reachable(named), true};
    return {layerFile(L"controls.ini"), false};
}
