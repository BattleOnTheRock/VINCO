// The licence at the start of the real menu (VINCO.asi in the page renderer, without the game), three starts in one folder:
// a no, a yes, and the start after the yes. What each start has to show is in tests/pagerender_hook.cpp (licenceWalk); here
// is what it may leave in the folder: after a no nothing but the answer; and that a key pressed before the yes runs no row
// and no hotkey of a mod, though the same key does both after it.
//   licencestarttest <pagerender.exe> <VINCO.asi> <source folder> <work folder>
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

#include "support/check.h"
#include "support/run_program.h"

namespace fs = std::filesystem;

static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
constexpr std::chrono::minutes kPatience{3};  // measured: a start takes 4 to 9 s while all other tests run beside it
// One start of the menu in the page renderer. The variable names the walk through the licence screen.
static vtest::ProgramEnd renderer(const fs::path& program, const fs::path& menu, const fs::path& out, const wchar_t* mode) {
    return vtest::runProgram(program, {menu.wstring(), out.wstring()}, kPatience, vtest::ForTheChild{L"VH_RENDER_LICENCE", mode});
}
constexpr DWORD kNoDirect2D = 2;  // the renderer's exit code when this computer cannot draw

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return std::puts("usage: licencestarttest <pagerender.exe> <VINCO.asi> <source folder> <work folder>"), 2;
    const fs::path work = fs::path(argv[4]) / "start", menu = work / "menu", source = argv[3];
    std::error_code e;
    fs::remove_all(work, e);
    fs::create_directories(menu / "lang");
    fs::copy_file(argv[2], menu / "VINCO.asi");
    for (const char* f : {"de.txt", "es.txt"}) fs::copy_file(source / "lang" / f, menu / "lang" / f, e);
    const std::string launch = "lang=en\nshow=0\nsetup=1\n", theme = "theme=1\nstyle=0\n";
    std::ofstream(menu / "VINCO_Launch.ini", std::ios::binary) << launch;
    std::ofstream(menu / "VINCO_Theme.ini", std::ios::binary) << theme;
    std::ofstream(menu / "VINCO_RowKeys.ini", std::ios::binary) << VK_NUMPAD6 << "\t0\t0\tME / Vitals\tGod mode\t\n";
    const fs::path mod = work / "scripts" / "keytest";
    fs::create_directories(mod);
    std::ofstream(mod / "main.lua", std::ios::binary) << "vh.hotkey(\"NUMPAD6\", function() vh.log(\"HOTKEY of a mod ran\") end)\nvh.log(\"mod loaded\")\n";
    SetEnvironmentVariableW(L"VH_RENDER_RESTORE", L"1");  // with a player: the mods load only then
    const auto files = [&] {  // the logs of the renderer's own table lie in logs
        std::set<std::string> out;
        for (const auto& f : fs::recursive_directory_iterator(menu)) out.insert(fs::relative(f.path(), menu).generic_string());
        return out;
    };
    // One start, and of its report the part that says what went wrong. False: nothing can be drawn here.
    const auto start = [&](const wchar_t* mode, const char* what) {
        const vtest::ProgramEnd ended = renderer(argv[1], menu, work / mode, mode);
        const std::string log = readAll(work / mode / "render.log");
        if (vtest::exitedWith(ended, kNoDirect2D)) return false;
        std::string told = vtest::told(ended);
        for (size_t at = 0; (at = log.find("licence: ", at)) != std::string::npos;) {
            const size_t end = std::min(log.find('\n', at), log.size());
            told += "\n      " + log.substr(at, end - at), at = end;
        }
        check(what, vtest::exitedWith(ended, 0), told);
        return true;
    };

    const std::set<std::string> before = files();
    if (!start(L"refuse", "a no: no menu, and the end of a menu that was never built does no harm")) return vtest::skip("licencestarttest", "Direct2D is missing");
    std::string left;
    for (const auto& f : files())
        if (!before.count(f) && f != "VINCO_Licence.ini" && f != "logs") left += f + " ";
    check("... it writes its answer and nothing else", left.empty() && readAll(menu / "VINCO_Licence.ini").find("answer=refused\n") != std::string::npos, left);
    check("... the player's files are as they were", readAll(menu / "VINCO_Launch.ini") == launch && readAll(menu / "VINCO_Theme.ini") == theme);
    start(L"accept", "a yes after the no: the menu runs without another start");
    check("... and the yes is kept", readAll(menu / "VINCO_Licence.ini").find("answer=accepted\n") != std::string::npos);
    {
        const std::string log = readAll(work / L"accept" / "render.log");
        const size_t now = log.find("and now Num 6 counts");  // the walk writes this between the two presses
        const auto onlyAfter = [&](const char* text) { return now != std::string::npos && log.find(text) != std::string::npos && log.find(text) > now; };
        check("... a key pressed before the yes runs no row of the menu, the same key after it does", onlyAfter("VINCO: row key "));
        check("... and no hotkey of a mod", onlyAfter("HOTKEY of a mod ran"));
    }
    start(L"later", "the start after the yes: nothing is asked");
    return vtest::finish("licencestarttest");
}
