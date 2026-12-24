// hook/takeover.cpp: what an older version left in the mods folder comes along into the new one, once and without harm to the old files.
// And menu/old_files.h, which says how much of it is left. Everything happens in a folder of its own. Old names on purpose: these are the files players have.
#include <windows.h>
#include <winioctl.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "../hook/takeover.h"
#include "../menu/old_files.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace vinco;

using Files = std::map<std::wstring, std::string>;  // path below the folder, with / between, and the bytes
static Files filesIn(const fs::path& folder) {
    Files all;
    std::error_code e;
    for (fs::recursive_directory_iterator it(folder, e), end; it != end; it.increment(e)) {
        if (!it->is_regular_file()) continue;
        std::ifstream in(it->path(), std::ios::binary);
        all[fs::relative(it->path(), folder).generic_wstring()] = std::string(std::istreambuf_iterator<char>(in), {});
    }
    return all;
}
static std::string shown(const Files& files) {
    std::string all;
    for (const auto& f : files) all += "\n      " + fs::path(f.first).u8string();
    return all;
}
static std::string difference(const Files& is, const Files& expected) {  // empty: the same names with the same bytes
    std::string all;
    for (const auto& f : expected)
        if (const auto at = is.find(f.first); at == is.end()) all += " missing:" + fs::path(f.first).u8string();
        else if (at->second != f.second) all += " other bytes:" + fs::path(f.first).u8string();
    for (const auto& f : is)
        if (!expected.count(f.first)) all += " too many:" + fs::path(f.first).u8string();
    return all;
}
static std::string joined(const TakeOver& t) {
    std::string all;
    for (const std::string& line : t.lines) all += "\n      " + line;
    return all;
}
static bool tells(const TakeOver& t, const std::string& a, const std::string& b = "") {
    return std::any_of(t.lines.begin(), t.lines.end(), [&](const std::string& l) { return l.find(a) != std::string::npos && l.find(b) != std::string::npos; });
}
static const wchar_t kMarker[] = L"VINCO_Takeover.txt";

struct Folders {  // mods with VINCO in it, as beside the hook
    vtest::TempFolder own{"takeovertest"};
    const fs::path mods = own.path() / "mods", now = mods / "VINCO";
    Folders() { fs::create_directories(now / "logs"); }
    void old(const std::wstring& name, const std::string& bytes) { own.put(L"mods/" + name, bytes); }
    void neu(const std::wstring& name, const std::string& bytes) { own.put(L"mods/VINCO/" + name, bytes); }
    Files newOnes() const {
        Files all = filesIn(now);
        all.erase(kMarker);
        return all;
    }
    Files oldOnes() const {
        Files all;
        for (const auto& f : filesIn(mods))
            if (f.first.rfind(L"VINCO/", 0) != 0) all.insert(f);
        return all;
    }
    TakeOver run(bool oldFiles = false) const { return takeOver(mods, now, oldFiles); }
};

static void wholeCase() {
    Folders f;
    Files expected;
    int n = 0;
    const auto comes = [&](const std::wstring& name, const std::wstring& newName) {
        const std::string bytes = "content " + std::to_string(++n) + "\r\n" + std::string(static_cast<size_t>(n) * 37, '\0');
        f.old(name, bytes), expected[newName] = bytes;
    };
    for (const wchar_t* ini : {L"Settings", L"Profile_1", L"Profile_2", L"Profile_3", L"Launch", L"LuaMods", L"ModLibrary", L"Widgets", L"Theme", L"Keys", L"RowKeys",
                               L"Pins", L"Recent", L"Positions", L"Sets", L"Garage", L"Guides", L"Looks", L"Body", L"WeaponBuilds", L"Stats", L"Training", L"Unlock",
                               L"TestResults", L"Import"})
        comes(std::wstring(L"ViceMenu_") + ini + L".ini", std::wstring(L"VINCO_") + ini + L".ini");
    for (const wchar_t* file : {L"Settings.ini.old", L"Cars.txt", L"People.txt", L"NoLaunch.txt", L"Silent.txt", L"MyVehicles.tsv"})
        comes(std::wstring(L"ViceMenu_") + file, std::wstring(L"VINCO_") + file);
    for (const wchar_t* file : {L"Catalog.tsv", L"Candidates.tsv", L"UserNames.tsv", L"ModelTraits.tsv", L"NameGuesses.txt", L"Discoveries.jsonl"})
        comes(std::wstring(L"ViceHook_") + file, std::wstring(L"VINCO_") + file);
    comes(L"ViceMenu_Backups/Settings_2026-12-20_before-update.ini", L"VINCO_Backups/Settings_2026-12-20_before-update.ini");
    comes(L"ViceMenu_Backups/older/Settings_2026-11-01_by-hand.ini", L"VINCO_Backups/older/Settings_2026-11-01_by-hand.ini");
    comes(L"ViceMenu props/Beach party.txt", L"props/Beach party.txt");
    comes(L"ViceMenu props/f\u00FCr sp\u00E4ter/\u0142\u00F3dka.txt", L"props/f\u00FCr sp\u00E4ter/\u0142\u00F3dka.txt");
    comes(L"VINCO_Launch.png", L"VINCO_Launch.png"), comes(L"VINCO_Launch.jpg", L"VINCO_Launch.jpg");
    comes(L"mapnames/20-mine.tsv", L"mapnames/20-mine.tsv");
    // What a release brings, what the menu writes for others, test files, mods, logs, and files of other people:
    for (const wchar_t* stays : {L"VINCO-VERSION.txt", L"VINCO_Logo.png", L"ViceHook_BaseCatalog.tsv", L"ViceHook_Clothing.tsv", L"ViceHook_ModelNames.tsv", L"ViceHook_Thumbs.tsv",
                                 L"ViceHook_Workshop.tsv", L"thumbs/page_001.webp", L"lang/de.txt", L"mapnames/10-leonida.tsv", L"mapnames/readme.txt", L"ViceMenu_Mods.json",
                                 L"ViceMenu_ModReport.txt", L"ViceMenu_Untranslated.txt", L"ViceMenu_ReleaseTest.txt", L"ViceMenu_RealMirror.try", L"ViceHook_FullRepaint.txt",
                                 L"ViceHook.dll", L"ViceMenu.asi", L"scripts/better-life/main.lua", L"scripts/better-life/store.json", L"ViceLogs/ViceHook_2026-12-22_08-35-00.log",
                                 L"SomebodyElse.ini", L"MyViceMenu_Settings.ini", L"ViceHook_Settings.ini"})
        f.old(stays, "stays");
    const Files before = f.oldOnes();

    check("before the first start of 1.0 there is no marker", !tookOver(f.now));
    const TakeOver t = f.run();
    const Files after = f.newOnes();
    check("everything that belongs to the player is there with its new name and its bytes, and nothing else", difference(after, expected).empty(), difference(after, expected));
    check("... counted, one line for each file and one for all", t.copied == n && !t.there && !t.failed && t.lines.size() == static_cast<size_t>(n) + 1, joined(t));
    check("... the lines are UTF-8 and name both", tells(t, u8"f\u00FCr sp\u00E4ter\\\u0142\u00F3dka.txt", u8"props\\f\u00FCr sp\u00E4ter\\\u0142\u00F3dka.txt"), joined(t));
    check("the old files are as they were", difference(f.oldOnes(), before).empty(), difference(f.oldOnes(), before));
    const std::string marker = f.own.read(L"mods/VINCO/VINCO_Takeover.txt");
    check("the marker tells the day, from where, and what", tookOver(f.now) && marker.find("20") != std::string::npos && marker.find(f.mods.u8string()) != std::string::npos &&
                                                               marker.find("VINCO_Settings.ini") != std::string::npos, marker);

    f.neu(L"VINCO_Settings.ini", "changed in 1.0");
    f.old(L"ViceMenu_Later.ini", "changed in an old version that was used again");
    const Files then = f.newOnes();
    const TakeOver again = f.run(true);
    check("a second start does nothing at all", again.lines.empty() && !again.copied && !again.there && !again.failed && difference(f.newOnes(), then).empty(), joined(again));
}

static void noTextCase() {  // Windows allows half of a pair of UTF-16 in a name. That is no text, and must not end the whole takeover
    Folders f;
    const std::wstring half = L"b\xD83D.txt", pair = L"c\xD83D\xDE00.txt";
    f.old(L"ViceMenu_Settings.ini", "settings"), f.old(L"ViceMenu props/a.txt", "a"), f.old(L"ViceMenu props/" + pair, "c"), f.old(L"ViceMenu props/zebra.txt", "z");
    f.old(L"mapnames/mine.tsv", "names");
    std::error_code e;
    const fs::path odd = f.mods / L"ViceMenu props" / half;
    std::ofstream(odd) << "b";
    if (!check("(a file with half a pair in its name)", fs::exists(odd, e))) return;
    const TakeOver t = f.run(true);
    const fs::path props = f.now / "props";
    check("a name that is no text: its file comes along with all the others", t.copied == 6 && !t.failed && fs::exists(props / half, e) && fs::exists(props / pair, e) &&
                                                                                 fs::exists(props / "zebra.txt", e) && fs::exists(f.now / "mapnames/mine.tsv", e), joined(t));
    check("... the log shows what can be shown of it, and a whole pair as it is", tells(t, u8"props\\b\uFFFD.txt") && tells(t, u8"props\\c\U0001F600.txt"), joined(t));
    check("... and it is done: the next start does not look again", tookOver(f.now) && f.run(true).lines.empty());
}

static void thereCase() {
    Folders f;
    f.old(L"ViceMenu_Settings.ini", "old"), f.old(L"ViceMenu_Keys.ini", "old keys"), f.old(L"ViceMenu_Backups/a.ini", "old a"), f.old(L"ViceMenu_Backups/b.ini", "old b");
    f.neu(L"VINCO_Settings.ini", "new"), f.neu(L"VINCO_Backups/a.ini", "new a");
    const TakeOver t = f.run(true);
    check("a file that is there already stays as it is", f.own.read(L"mods/VINCO/VINCO_Settings.ini") == "new" && f.own.read(L"mods/VINCO/VINCO_Backups/a.ini") == "new a");
    check("... the others come", f.own.read(L"mods/VINCO/VINCO_Keys.ini") == "old keys" && f.own.read(L"mods/VINCO/VINCO_Backups/b.ini") == "old b");
    check("... counted and told, and that is no failure", t.copied == 2 && t.there == 2 && !t.failed && tells(t, "ViceMenu_Settings.ini", "there already") && tookOver(f.now), joined(t));
}

static void signCases() {
    {
        Folders f;
        f.old(L"ViceMenu_Settings.ini", "of somebody else's menu");
        const TakeOver t = f.run();
        check("no sign that the files are ours: nothing is taken", f.newOnes().empty() && !t.copied && t.lines.size() == 1, joined(t));
        check("... and it does not look again", tookOver(f.now));
    }
    for (const wchar_t* sign : {L"VINCO-VERSION.txt", L"VINCO_Logo.png", L"VINCO-backups/0.10.0/x.txt", L""}) {
        Folders f;
        if (*sign) f.old(sign, "sign");
        f.old(L"ViceMenu_Settings.ini", "ours");
        const TakeOver t = f.run(!*sign);
        check("taken because of " + (*sign ? fs::path(sign).u8string() : std::string("one of our old program files")), t.copied == 1 && f.newOnes().size() == 1, joined(t));
    }
    Folders f;
    f.old(L"VINCO-VERSION.txt", "0.9.0");
    const TakeOver t = f.run();
    check("an old version without a file of the player: nothing to copy, and that is noted", !t.copied && !t.failed && tookOver(f.now) && t.lines.size() == 1, joined(t));
}

static void failCases() {
    Folders f;
    f.old(L"ViceMenu_Settings.ini", "settings"), f.old(L"ViceMenu_Keys.ini", "keys"), f.old(L"ViceMenu_Pins.ini", "pins");
    const HANDLE held = CreateFileW((f.mods / "ViceMenu_Keys.ini").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    const TakeOver t = f.run(true);
    check("a file that another program holds: the others come", t.copied == 2 && t.failed == 1 && f.newOnes().size() == 2, joined(t) + shown(f.newOnes()));
    check("... it is told with the error of Windows, and nothing half is left", tells(t, "ViceMenu_Keys.ini", "32") && !fs::exists(f.now / "VINCO_Keys.ini.part"), joined(t));
    check("... and no marker, so the next start tries again", !tookOver(f.now));
    CloseHandle(held);
    f.neu(L"VINCO_Settings.ini", "changed since then");
    const TakeOver again = f.run(true);
    check("the next start: only what was missing", again.copied == 1 && again.there == 2 && !again.failed && f.own.read(L"mods/VINCO/VINCO_Keys.ini") == "keys" &&
                                                       f.own.read(L"mods/VINCO/VINCO_Settings.ini") == "changed since then" && tookOver(f.now), joined(again));

    // A start that was cut short left half a copy, which on top of that may only be read.
    Folders g;
    g.old(L"ViceMenu_Settings.ini", "whole"), g.neu(L"VINCO_Settings.ini.part", "wh");
    SetFileAttributesW((g.now / "VINCO_Settings.ini.part").c_str(), FILE_ATTRIBUTE_READONLY);
    const TakeOver half = g.run(true);
    check("half a copy of an earlier start does not count", half.copied == 1 && !half.failed && g.newOnes() == Files{{L"VINCO_Settings.ini", "whole"}}, joined(half) + shown(g.newOnes()));

    // The place of a file is a folder: that is not ours to clear.
    Folders h;
    h.old(L"ViceMenu_Backups/a.ini", "a"), h.neu(L"VINCO_Backups", "a file where the folder should be"), h.old(L"ViceMenu_Keys.ini", "keys");
    const TakeOver blocked = h.run(true);
    check("a folder that cannot be made: told, the rest comes", blocked.failed == 1 && blocked.copied == 1 && h.own.read(L"mods/VINCO/VINCO_Backups") == "a file where the folder should be",
          joined(blocked));

    vtest::TempFolder none("takeovertest");
    const TakeOver nowhere = takeOver(none.path() / "not there", none.path() / "neither", true);
    check("folders that are not there: no exception, a line about it", !nowhere.lines.empty() && !nowhere.copied, joined(nowhere));
}

static bool link(const fs::path& from, const fs::path& to) {  // a junction, as "mklink /J" makes it: needs no rights
    const std::wstring shown = fs::absolute(to).wstring(), real = L"\\??\\" + shown;
    struct {
        DWORD tag;
        WORD length, reserved, realAt, realLength, shownAt, shownLength;
        wchar_t names[1024];
    } data = {IO_REPARSE_TAG_MOUNT_POINT};
    if (real.size() + shown.size() + 2 > std::size(data.names) || !CreateDirectoryW(from.c_str(), nullptr)) return false;
    data.realLength = static_cast<WORD>(real.size() * 2), data.shownAt = static_cast<WORD>(data.realLength + 2), data.shownLength = static_cast<WORD>(shown.size() * 2);
    std::copy(real.begin(), real.end(), data.names), std::copy(shown.begin(), shown.end(), data.names + real.size() + 1);
    data.length = static_cast<WORD>(8 + data.realLength + data.shownLength + 4);
    const HANDLE folder = CreateFileW(from.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    DWORD got = 0;
    const bool done = DeviceIoControl(folder, FSCTL_SET_REPARSE_POINT, &data, 8u + data.length, nullptr, 0, &got, nullptr) != 0;
    CloseHandle(folder);
    return done;
}

static void formCases() {
    {
        Folders f;
        f.old(L"vicemenu_SETTINGS.INI", "s"), f.old(L"VICEHOOK_catalog.TSV", "c");
        const TakeOver t = f.run(true);
        check("small and large letters do not matter", t.copied == 2 && f.own.read(L"mods/VINCO/VINCO_Settings.ini") == "s" && f.own.read(L"mods/VINCO/VINCO_Catalog.tsv") == "c", joined(t));
    }
    {
        Folders f;
        f.old(L"ViceMenu_Settings.ini", "read only");
        SetFileAttributesW((f.mods / "ViceMenu_Settings.ini").c_str(), FILE_ATTRIBUTE_READONLY);
        const TakeOver t = f.run(true);
        const DWORD now = GetFileAttributesW((f.now / "VINCO_Settings.ini").c_str());
        check("a file that may only be read becomes one that the menu can write", t.copied == 1 && now != INVALID_FILE_ATTRIBUTES && !(now & FILE_ATTRIBUTE_READONLY), joined(t));
        check("... and the old one stays as it was", (GetFileAttributesW((f.mods / "ViceMenu_Settings.ini").c_str()) & FILE_ATTRIBUTE_READONLY) != 0);
        SetFileAttributesW((f.mods / "ViceMenu_Settings.ini").c_str(), FILE_ATTRIBUTE_NORMAL);  // so that the test can clear up
    }
    {
        Folders f;
        f.old(L"ViceMenu_Looks.ini", "");
        const TakeOver t = f.run(true);
        check("an empty file comes, too", t.copied == 1 && f.newOnes().count(L"VINCO_Looks.ini") == 1, joined(t));
    }
    {
        Folders f;
        std::wstring deep = L"ViceMenu props";
        for (int i = 0; i < 12; ++i) deep += L"/d";
        f.old(deep + L"/x.txt", "too deep"), f.old(L"ViceMenu props/y.txt", "y");
        const TakeOver t = f.run(true);
        check("folders without end: it stops and says so", t.copied == 1 && t.failed == 1, joined(t));
    }
    {   // props and backups kept elsewhere, and a link in them that leads back to where it lies
        Folders f;
        f.own.put(L"other drive/Beach party.txt", "beach"), f.own.put(L"other drive/more/Pier.txt", "pier"), f.old(L"ViceMenu_Backups/a.ini", "a");
        const bool linked = link(f.mods / "ViceMenu props", f.own.path() / "other drive") && link(f.mods / "ViceMenu_Backups" / "round", f.mods / "ViceMenu_Backups");
        const TakeOver t = f.run(true);
        const Files expected = {{L"props/Beach party.txt", "beach"}, {L"props/more/Pier.txt", "pier"}, {L"VINCO_Backups/a.ini", "a"}};
        check("a folder that is a link to another drive: what lies there comes, too", linked && !difference(f.newOnes(), expected).size() && t.copied == 3, difference(f.newOnes(), expected) + joined(t));
        check("... a link inside of a folder is left out, with a line, and that is no failure", !t.failed && tells(t, "left out", "round") && tookOver(f.now), joined(t));
        RemoveDirectoryW((f.mods / "ViceMenu props").c_str()), RemoveDirectoryW((f.mods / "ViceMenu_Backups" / "round").c_str());  // the links only
    }
    {   // Windows itself gives up at 260 letters
        vtest::TempFolder own("takeovertest");
        std::wstring mods = L"\\\\?\\" + fs::absolute(own.path()).wstring();
        while (mods.size() < 300) mods += L"\\a folder with a long name", CreateDirectoryW(mods.c_str(), nullptr);
        const std::wstring now = mods + L"\\VINCO";
        CreateDirectoryW(now.c_str(), nullptr);
        std::ofstream(fs::path(mods + L"\\ViceMenu_Settings.ini"), std::ios::binary) << "far away";
        const TakeOver t = takeOver(mods.substr(4), now.substr(4), true);
        std::ifstream in(fs::path(now + L"\\VINCO_Settings.ini"), std::ios::binary);
        const std::string got(std::istreambuf_iterator<char>(in), {});
        in.close();
        check("paths of more than 260 letters", t.copied == 1 && !t.failed && got == "far away" && tookOver(now.substr(4)), joined(t));
        std::error_code e;
        fs::remove_all(fs::path(L"\\\\?\\" + fs::absolute(own.path()).wstring() + L"\\a folder with a long name"), e);
    }
}

static void leftCases() {
    Folders f;
    const std::string kilobyte(1024, 'x');
    const std::vector<std::wstring> ours = {
        L"VINCO-VERSION.txt", L"VINCO_Logo.png", L"VINCO_Thumbs.tsv", L"VINCO-LICENSE.txt", L"ViceMenu_Settings.ini", L"vicemenu_pins.INI", L"ViceHook_Catalog.tsv", L"ViceHook.dll.disabled",
        L"ViceMenu.asi.2026-12-23_10-00-00.disabled", L"VincoStudio.dll.disabled", L"thumbs/page_001.webp", L"thumbs/more/page_002.webp", L"mapnames/10-leonida.tsv",
        L"ViceMenu_Backups/a.ini", L"ViceMenu props/Pier.txt", L"ViceLogs/ViceHook_2026-12-22_08-35-00.log", L"lang/de.txt", L"lang/es.txt"};
    for (const std::wstring& name : ours) f.old(name, kilobyte);
    for (const wchar_t* others : {L"ViceHook.dll", L"SomebodyElse.ini", L"MyViceMenu_Settings.ini", L"lang/fr.txt", L"scripts/better-life/main.lua", L"VINCO-backups/0.10.0/ViceMenu.asi",
                                  L"VINCO/VINCO_Settings.ini", L"VINCO/thumbs/page_001.webp", L"VINCOHook.dll"})
        f.old(others, kilobyte);
    const auto left = [&] { return oldfiles::countIn(f.mods); };
    const auto told = [](const oldfiles::Count& c) { return std::to_string(c.files) + " files, " + std::to_string(c.bytes) + " bytes"; };
    check("what is left of an older version: its files and folders, none of today's and none of other people's", left().files == ours.size() && left().bytes == ours.size() * 1024, told(left()));
    f.own.put("other drive/page_003.webp", kilobyte);
    fs::remove_all(f.mods / "thumbs");
    check("... a folder that is a link does not count", link(f.mods / "thumbs", f.own.path() / "other drive") && left().files == ours.size() - 2, told(left()));
    RemoveDirectoryW((f.mods / "thumbs").c_str());
    fs::remove(f.mods / "VINCO-VERSION.txt");
    check("... one of the two signs is enough", left().files == ours.size() - 3, told(left()));
    fs::remove(f.mods / "VINCO_Logo.png");
    check("... without them nothing is said to be ours", left().files == 0, told(left()));
    check("... and a folder that is not there is no trouble", oldfiles::countIn(f.mods / "nowhere").files == 0 && oldfiles::countIn({}).files == 0);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    wholeCase();
    noTextCase();
    thereCase();
    signCases();
    failCases();
    formCases();
    leftCases();
    return vtest::finish("takeovertest");
}
