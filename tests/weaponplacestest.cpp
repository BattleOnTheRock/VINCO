// Parts from any weapon, in the real menu (VINCO.asi in the page renderer, with the made-up game of tests/sample_goods.h): the places of a gun
// without a known kind (handguard, rail plate, slide ...) stand under their own tab in the weapon studio, and under their own name in the row
// "Slot" and in the rows of the parts on the page. VH_RENDER_PLACES gives the rifle four of them (addPlaces in tests/pagerender_hook.cpp).
//   weaponplacestest <pagerender.exe> <VINCO.asi> <work folder>
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

#include "support/check.h"
#include "support/run_program.h"

namespace fs = std::filesystem;

constexpr std::chrono::minutes kPatience{3};  // it takes a few seconds; all other tests may run beside it
constexpr DWORD kNoDirect2D = 2;              // the renderer's exit code when this computer cannot draw

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: weaponplacestest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    const fs::path work = fs::path(argv[3]) / "places", menu = work / "menu", out = work / "out";
    std::error_code e;
    fs::remove_all(work, e);
    fs::create_directories(menu);
    fs::copy_file(argv[2], menu / "VINCO.asi");
    std::ofstream(menu / "VINCO_Launch.ini", std::ios::binary) << "lang=en\nshow=0\nsetup=1\n";
    std::ofstream(menu / "VINCO_Unlock.ini", std::ios::binary) << "unlock=1\n";  // Labs
    // A click on a text that is not there ends the renderer with 10; a picture's texts are in pages.tsv.
    std::ofstream(work / "steps.txt", std::ios::binary) << "weapon\t0x298D4E30\nsettle\t300\nclick\tINVENTORY\nsettle\t15\nclick\tWorkshop\nsettle\t20\nclick\tANY WEAPON  \xE2\x80\xBA\nsettle\t120\nshot\tpage.png\nkey\tNUM8\nsettle\t20\nshot\tend.png\n"
                                                           "key\tESC\nsettle\t20\nclick\tOPEN\nsettle\t90\nkey\tNUM*\nsettle\t30\nshot\tstudio.png\n"
                                                           "click\tHandguard\nsettle\t10\nshot\tguard.png\nclick\tRail plate\nsettle\t10\nshot\trail.png\nclick\tMore\nsettle\t10\nshot\tmore.png\n";
    SetEnvironmentVariableW(L"VH_RENDER_WEAPON", L"0x298D4E30");
    SetEnvironmentVariableW(L"VH_RENDER_PLACES", L"1");
    const vtest::ProgramEnd end = vtest::runProgram(argv[1], {menu.wstring(), out.wstring()}, kPatience, vtest::ForTheChild{L"VH_RENDER_SCRIPT", (work / "steps.txt").wstring()});
    if (vtest::exitedWith(end, kNoDirect2D)) return vtest::skip("weaponplacestest", "Direct2D is missing");
    vtest::check("the tabs Handguard, Rail plate and More are there", vtest::exitedWith(end, 0), vtest::told(end));
    std::map<std::string, std::string> shown;  // picture, its texts
    std::ifstream pages(out / "pages.tsv", std::ios::binary);
    pages.ignore(3);  // the mark in front of the file
    for (std::string text; std::getline(pages, text);) shown[text.substr(0, text.find('\t'))] = text;
    const auto has = [&](const char* picture, const char* text) { return shown[picture].find(text) != std::string::npos; };
    for (const char* row : {"Vorderschaft: Long one", "Handguard: Ribbed one", "Rail plate: Flat one", "Schlitten: Polished one", "Magazine: Extended"})
        vtest::check(std::string("the page has the row ") + row, has("page.png", row) || has("end.png", row), shown["page.png"] + "\n" + shown["end.png"]);  // NUM 8 on the first row: the end of the list
    vtest::check("the tab Handguard: both places, by the word and with the game's name",
                 has("guard.png", "Long one") && has("guard.png", "Vorderschaft") && has("guard.png", "Ribbed one") && !has("guard.png", "Flat one"), shown["guard.png"]);
    vtest::check("the tab Rail plate", has("rail.png", "Flat one") && !has("rail.png", "Long one"), shown["rail.png"]);
    vtest::check("the tab More: what is nothing else, with the game's name", has("more.png", "Polished one") && has("more.png", "Schlitten") && !has("more.png", "Long one"), shown["more.png"]);
    return vtest::finish("weaponplacestest");
}
