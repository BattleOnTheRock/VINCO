// The real menu (VINCO.asi in the page renderer, without the game) in a folder with letters that no code page of Windows has all of, and in
// one so long that it comes as \\?\C:\... (menu/folders.h). Whoever turns such a path into narrow text gets an exception, and one that
// nobody catches ends the whole menu. Then once through the character editor: the widest use of what comes from the game, with no game.
//   startfoldertest <pagerender.exe> <VINCO.asi> <source folder> <work folder>
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "../menu/lang.h"
#include "support/check.h"
#include "support/run_program.h"

namespace fs = std::filesystem;

static std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
constexpr std::chrono::minutes kPatience{3};  // measured: a start takes 4 to 13 s while all other tests run beside it
// One start of the menu in the page renderer, whose switches are variables of this process.
static vtest::ProgramEnd renderer(const fs::path& program, const fs::path& menu, const fs::path& out) {
    return vtest::runProgram(program, {menu.wstring(), out.wstring()}, kPatience);
}
// The line of the log with this text in it; empty when there is none.
static std::string lineWith(const std::string& log, const char* part) {
    const size_t at = log.find(part);
    if (at == std::string::npos) return {};
    const size_t from = log.rfind('\n', at) + 1;  // npos + 1 is 0: the first line
    return log.substr(from, log.find('\n', at) - from);
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return std::puts("usage: startfoldertest <pagerender.exe> <VINCO.asi> <source folder> <work folder>"), 2;
    const fs::path source = argv[3], work = fs::path(argv[4]) / "f";
    std::error_code e;
    fs::remove_all(work, e);
    fs::create_directories(work);
    std::ofstream(work / "steps.txt", std::ios::binary) << "settle\t60\nkey\tNUM*\nsettle\t10\nshot\tfull.png\n";

    // One start of the menu: what the renderer wrote, and that the menu's script was still there at its end.
    struct Start { bool canDraw = true; std::string log, pages; };
    int number = 0;
    const auto start = [&](const std::string& what, const std::wstring& folder, int lang, const wchar_t* walk, const std::wstring& how) {
        const fs::path menu = work / folder / L"mods" / L"VINCO", out = work / std::to_string(++number);
        fs::create_directories(menu);
        fs::copy_file(argv[2], menu / "VINCO.asi", fs::copy_options::overwrite_existing);
        for (const char* one : {"lang", "mapnames"}) fs::copy(source / one, menu / one, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
        std::ofstream(menu / "VINCO_Launch.ini", std::ios::binary) << "lang=" << vhlang::kCode[lang] << "\nsetup=1\n";
        SetEnvironmentVariableW(walk, how.c_str());
        Start s;
        const vtest::ProgramEnd end = renderer(argv[1], menu, out);
        SetEnvironmentVariableW(walk, nullptr);
        s.log = readAll(out / "render.log"), s.pages = readAll(out / "pages.tsv");
        s.canDraw = !vtest::exitedWith(end, 2);
        if (!s.canDraw) return s;  // no Direct2D here
        check(what + ": the renderer comes to its end", vtest::exitedWith(end, 0), vtest::told(end));
        std::string broke = lineWith(s.log, "script exception");
        if (broke.empty()) broke = lineWith(s.log, "the script stopped");
        check(what + ": the menu's script runs on", !s.log.empty() && broke.empty(), broke);
        return s;
    };

    const std::wstring letters = L"\x0418\x0433\x0440\x044B \x0142\x0105 \x65E5\x672C \x00FC";  // Russian, Polish, Japanese, German
    std::wstring deep = letters;  // the renderer loads VINCO.asi by its usual path, so not longer than Windows takes
    const size_t most = 185, have = work.native().size() + 1 + letters.size() + 11;  // "\mods\VINCO"
    if (have < most) deep.append(most - have, L'x');
    struct Case { const char* what; std::wstring folder; int lang; };
    for (const Case& c : {Case{"letters of many languages, in German", letters, vhlang::DE}, Case{"letters of many languages, in Spanish", letters, vhlang::ES}, Case{"the same in a long folder", deep, vhlang::DE}}) {
        const std::string what = c.what;
        const Start s = start(what, c.folder, c.lang, L"VH_RENDER_SCRIPT", (work / "steps.txt").wstring());
        if (!s.canDraw) return vtest::skip("startfoldertest", "Direct2D is missing");
        const std::string loaded = lineWith(s.log, "Spanish texts loaded");
        int german = 0, spanish = 0;
        if (const size_t at = loaded.find(vhlang::kName[c.lang]); at != std::string::npos)
            if (sscanf_s(loaded.c_str() + at + std::strlen(vhlang::kName[c.lang]), ", %d German and %d", &german, &spanish) != 2) german = spanish = 0;
        check(what + ": both tables are found", german > 8000 && spanish > 8000, loaded.empty() ? "no word about them in the log" : loaded);
        std::map<std::string, std::string> words;
        vhlang::loadFile(source / "lang" / (std::string(vhlang::kCode[c.lang]) + ".txt"), words);
        const std::string wanted = words["MINI BAR"];
        check(what + ": the menu is there, in its language", !wanted.empty() && s.pages.find("\t" + wanted + "\t") != std::string::npos, "nowhere: \"" + wanted + "\"");
    }
    // Every part of the character editor. The clothes come from the running game (menu/clothes_live.h), and here is none: the wardrobe has
    // no list at all, as in the game until its lists are read. The page has to say so, not to end the menu.
    const Start s = start("the character editor without a list of clothes", letters, vhlang::EN, L"VH_RENDER_CHARACTER", L"1");
    const std::string wardrobe = lineWith(s.log, "char_08_wardrobe.png");
    check("the wardrobe without a list is drawn", !wardrobe.empty() && wardrobe.find("(0 items)") == std::string::npos, wardrobe);
    if (!vtest::failed) fs::remove_all(work, e);  // after a fault the logs and the pictures are of use
    return vtest::finish("startfoldertest");
}
