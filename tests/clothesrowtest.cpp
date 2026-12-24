// ME, Look in the real menu (VINCO.asi in the page renderer, with the made-up lists of tests/sample_lists.h): the row of the clothing
// catalogue says how many clothes the running game has. A number that is read, not written down.
//   clothesrowtest <pagerender.exe> <VINCO.asi> <work folder>
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "sample_lists.h"
#include "support/check.h"
#include "support/run_program.h"

namespace fs = std::filesystem;

constexpr std::chrono::minutes kPatience{3};  // it takes a few seconds; all other tests may run beside it
constexpr DWORD kNoDirect2D = 2;              // the renderer's exit code when this computer cannot draw

int wmain(int argc, wchar_t** argv) {
    if (argc != 4) return std::puts("usage: clothesrowtest <pagerender.exe> <VINCO.asi> <work folder>"), 2;
    const fs::path work = fs::path(argv[3]) / "row", menu = work / "menu", out = work / "out";
    std::error_code e;
    fs::remove_all(work, e);
    fs::create_directories(menu);
    fs::copy_file(argv[2], menu / "VINCO.asi");
    std::ofstream(menu / "VINCO_Launch.ini", std::ios::binary) << "lang=en\nshow=0\nsetup=1\n";
    const std::string row = std::to_string(vinco::sample::madeUpLists().clothes.size()) + " items";
    // A click on a text that is not there ends the renderer with 10.
    std::ofstream(work / "steps.txt", std::ios::binary) << "settle\t600\nclick\tME\nsettle\t20\nclick\tLOOK\nsettle\t20\nshot\tlook.png\nclick\t" << row << "\n";
    SetEnvironmentVariableW(L"VH_RENDER_VEHICLE", L"foot");
    const vtest::ProgramEnd end = vtest::runProgram(argv[1], {menu.wstring(), out.wstring()}, kPatience, vtest::ForTheChild{L"VH_RENDER_SCRIPT", (work / "steps.txt").wstring()});
    if (vtest::exitedWith(end, kNoDirect2D)) return vtest::skip("clothesrowtest", "Direct2D is missing");
    vtest::check("the row says " + row + ", as many as this game has", vtest::exitedWith(end, 0), vtest::told(end));
    return vtest::finish("clothesrowtest");
}
