// What a version before 1.0 left in the mods folder: its files lay there, not in mods\VINCO. Who copies the new version over it by hand
// keeps them, about 300 MB with the pictures, and nothing reads them any more: hook/takeover.cpp has copied what belongs to the player.
// Old names on purpose. Tested by tests/takeovertest.cpp.
#pragma once
#include <cstdint>
#include <cwctype>
#include <filesystem>
#include <string>
#include <system_error>

namespace oldfiles {

struct Count {
    std::size_t files = 0;
    std::uint64_t bytes = 0;
};

inline Count countIn(const std::filesystem::path& mods) {
    namespace fs = std::filesystem;
    Count all;
    std::error_code e;
    // Other people's menus use some of the names below, too. These two were in every version of ours.
    if (!fs::exists(mods / L"VINCO-VERSION.txt", e) && !fs::exists(mods / L"VINCO_Logo.png", e)) return all;
    const auto add = [&](const fs::directory_entry& file) {
        std::error_code own;
        if (!file.is_regular_file(own)) return;
        const std::uint64_t bytes = file.file_size(own);
        if (!own) ++all.files, all.bytes += bytes;
    };
    for (fs::directory_iterator it(mods, e), end; !e && it != end; it.increment(e)) {
        std::wstring name = it->path().filename().wstring();
        for (wchar_t& c : name) c = static_cast<wchar_t>(std::towlower(c));
        for (const wchar_t* start : {L"vinco_", L"vinco-", L"vicemenu_", L"vicehook_", L"vicehook.dll.", L"vicemenu.asi.", L"vincostudio.dll."})  // the last three: switched off
            if (name.rfind(start, 0) == 0) add(*it);
    }
    for (const wchar_t* folder : {L"thumbs", L"mapnames", L"ViceMenu_Backups", L"ViceMenu props", L"ViceLogs"}) {
        std::error_code own;
        if (!fs::is_directory(fs::symlink_status(mods / folder, own))) continue;  // a link: what is behind it does not lie here
        for (fs::recursive_directory_iterator it(mods / folder, own), end; !own && it != end; it.increment(own)) add(*it);
    }
    for (const wchar_t* text : {L"de.txt", L"es.txt"}) {  // others may have a folder "lang", too
        std::error_code own;
        if (const fs::directory_entry file(mods / L"lang" / text, own); !own) add(file);
    }
    return all;
}

}  // namespace oldfiles
