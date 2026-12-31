// menu/layers.h: which layer a program is, where its saves lie, which system this is. Folders of its own, never those of whoever runs it.
#include "../menu/layers.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <set>

#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using vtest::check;

namespace {
VincoHook g_hook{};
bool holds(const std::vector<fs::path>& in, const fs::path& p) {
    for (const fs::path& x : in)
        if (x == p) return true;
    return false;
}
}  // namespace

int main(int count, char** args) {
    const vtest::TempFolder temp("layerstest");
    const fs::path layer = temp.path() / "layer", local = temp.path() / "local", roaming = temp.path() / "roaming";
    fs::create_directories(layer / "mods" / "VINCO");
    const std::wstring home = (layer / "mods" / "VINCO").wstring();
    g_hook = {};
    g_hook.size = sizeof g_hook, g_hook.version = VINCO_VERSION, g_hook.folder = home.c_str();
    vinco::hook = &g_hook;

    // ---- the table
    std::set<std::wstring> programs;
    std::set<std::string> names;
    int twice = 0, odd = 0;
    for (const auto& k : vhlayers::kLayers) {
        twice += !names.insert(k.name).second;
        vhlayers::eachOf(k.programs, [&](std::wstring p) {
            for (wchar_t& c : p) c = static_cast<wchar_t>(towlower(c));
            twice += !programs.insert(p).second;
            odd += p.size() < 5 || p.substr(p.size() - 4) != L".exe";
        });
        vhlayers::eachOf(k.folders, [&](const std::wstring& f) { odd += f != L"beside" && f.rfind(L"L:", 0) && f.rfind(L"R:", 0); });
        odd += !*k.folders;
    }
    check("table: each name and each program stands there once", !twice);
    check("table: programs end in .exe, folders say where they start", !odd);
    const auto named = [](const wchar_t* p) { const auto* k = vhlayers::byProgram(p); return std::string(k ? k->name : "-"); };
    check("programs: VODKA, Tequila, Larp, VIctory, MacBox", named(L"vodka.exe") == "VODKA" && named(L"Tequila.EXE") == "Tequila" && named(L"larp.exe").rfind("Larp", 0) == 0 &&
          named(L"victory.exe").rfind("VIctory", 0) == 0 && named(L"gdk-run.exe").rfind("MacBox", 0) == 0);
    const auto away = [](const wchar_t* p) { return vhlayers::startAway(vhlayers::byProgram(p)); };
    check("start screen: stays on VODKA and Tequila", !away(L"vodka.exe") && !away(L"tequila.exe") && !away(L"leila.exe"));
    check("start screen: away beside a loading screen of the layer's own", away(L"bogdy-engine.exe") && away(L"victory.exe") && away(L"victory-amd.exe"));
    check("start screen: away where nobody knows", away(L"larp.exe") && away(L"darner.exe") && away(L"new.exe") && away(L""));
    bool both = true;
    const auto never = [](const wchar_t* p) { return vhlayers::startNever(vhlayers::byProgram(p)); };
    check("a wish for the start screen counts where nobody knows, never where it takes the picture", never(L"victory-amd.exe") && never(L"yotikz.exe") && !never(L"larp.exe") && !never(L"new.exe") && !never(L"bogdy-engine.exe") && !never(L"vodka.exe"));
    for (const auto& k : vhlayers::kLayers) both &= !vhlayers::windowWaits(&k) || vhlayers::startAway(&k);
    check("start screen: never one that waits for a click behind a hidden window", both);
    const auto marked = [](const wchar_t* program, std::string_view only) { return vhlayers::identify(program, [&](const char* f) { return only.find(f) != std::string_view::npos; }); };
    const auto amd = marked(L"game.exe", "bogdy_menu_hold bogdy_engine_menu_open"), nvidia = marked(L"game.exe", "bogdy_engine_menu_open");
    check("marks: renamed, both editions of Bogdy are known", amd.known == vhlayers::byProgram(L"bogdy.exe") && nvidia.known == vhlayers::byProgram(L"bogdy-engine.exe") && !amd.nameSaysOther);
    const auto other = marked(L"vodka.exe", "bogdy_menu_hold"), plain = marked(L"vodka.exe", ""), none = marked(L"new.exe", "");
    check("marks: they go before the name, and the log says so", other.known == vhlayers::byProgram(L"bogdy.exe") && other.nameSaysOther);
    check("marks: without one the name counts", plain.known == vhlayers::byProgram(L"vodka.exe") && !plain.nameSaysOther && !none.known);
    bool lines = true;
    for (const auto& m : vhlayers::kMarks) lines &= vhlayers::byProgram(m.program) != nullptr;
    check("marks: each one leads to a line of the table", lines);
    check("name: the file Windows started", _wcsicmp(vhlayers::realProgram().c_str(), L"layerstest.exe") == 0);
    check("F4: Leila and DarlingLucia, not VODKA", vhlayers::byProgram(L"leila.exe")->takesF4 && vhlayers::byProgram(L"DarlingLucia.exe")->takesF4 && !vhlayers::byProgram(L"vodka.exe")->takesF4);
    check("programs: Bogdy's two editions are not VIctory", named(L"victory-amd.exe") == "victory-bogdy (AMD)" && named(L"bogdy.exe") == "victory-bogdy (AMD)" && named(L"bogdy-engine.exe") == "victory-bogdy (NVIDIA)");
    check("programs: others and none", named(L"game.exe") == "-" && named(L"") == "-" && named(L"vodka.exe.exe") == "-");

    // ---- the folders of one layer and of all
    std::map<std::wstring, std::wstring> set{{L"LOCALAPPDATA", local.wstring()}, {L"APPDATA", roaming.wstring()}};
    const auto setting = [&](const wchar_t* n) { const auto i = set.find(n); return i == set.end() ? std::wstring() : i->second; };
    const auto* tequila = vhlayers::byProgram(L"tequila.exe");
    const auto* victory = vhlayers::byProgram(L"victory.exe");
    auto f = vhlayers::dataFolders(tequila, setting, L"tequila.exe");
    check("Tequila: beside it, its own folder, its launcher's", holds(f, layer / "data") && holds(f, local / "tequila" / "data") && holds(f, roaming / "app.tequila.launcher" / "data"));
    check("Tequila: never VODKA's or VIctory's", !holds(f, roaming / "app.skuza.vodka" / "data") && !holds(f, local / "victory" / "data"));
    set[L"TEQUILA_DATA_DIR"] = L"D:\\Saves";
    f = vhlayers::dataFolders(tequila, setting, L"tequila.exe");
    check("a setting comes first", !f.empty() && f[0] == L"D:\\Saves" && !holds(vhlayers::dataFolders(victory, setting, L""), L"D:\\Saves"));
    f = vhlayers::dataFolders(nullptr, setting, L"new.exe");
    check("a program nobody knows: the folders of all", holds(f, local / "victory" / "data") && holds(f, roaming / "app.skuza.vodka" / "data") && holds(f, L"D:\\Saves") && holds(f, layer / "data"));
    set.erase(L"LOCALAPPDATA"), set.erase(L"APPDATA");
    check("without the two user folders: no half path", vhlayers::dataFolders(victory, setting, L"").size() == 1);

    using vhlayers::dataArgument;
    check("--data on the command line", dataArgument(L"clancy.exe --data D:\\My --x") == L"D:\\My" && dataArgument(L"clancy.exe --data \"D:\\My Saves\" --x") == L"D:\\My Saves" &&
          dataArgument(L"clancy.exe --data=D:\\S") == L"D:\\S");
    check("no --data", dataArgument(L"").empty() && dataArgument(L"x.exe --database D:\\S").empty() && dataArgument(L"x.exe --data").empty() && dataArgument(L"x.exe a--data b").empty());

    // ---- only what exists, and each folder once
    SetEnvironmentVariableW(L"LOCALAPPDATA", local.c_str()), SetEnvironmentVariableW(L"APPDATA", roaming.c_str());
    for (const auto& k : vhlayers::kLayers) vhlayers::eachOf(k.settings, [](const std::wstring& n) { SetEnvironmentVariableW(n.c_str(), nullptr); });
    check("nothing there: no folder", vhlayers::saveRoots(tequila).empty() && vhlayers::saveRoots(nullptr).empty());
    fs::create_directories(roaming / "app.skuza.vodka" / "data"), fs::create_directories(local / "tequila" / "data");
    auto roots = vhlayers::saveRoots(tequila);
    check("two layers on one PC: only the running one's saves", roots.size() == 1 && roots[0] == local / "tequila" / "data");
    SetEnvironmentVariableW(L"LARP_DATA_DIR", (local / "tequila" / "." / "data").c_str());
    check("the same folder named twice counts once", vhlayers::saveRoots(tequila).size() == 1);
    SetEnvironmentVariableW(L"LARP_DATA_DIR", nullptr);
    check("unknown layer: both", vhlayers::saveRoots(nullptr).size() == 2);

    // ---- keys
    for (const wchar_t* n : {L"LARP_MNK_BINDINGS", L"CLANCY_CONTROLS_INI", L"JAXE_MNK_BINDINGS"}) SetEnvironmentVariableW(n, nullptr);
    const auto* clancy = vhlayers::byProgram(L"clancy.exe");
    check("keys: none there, controls.ini is where they would be", vhlayers::keyFile(clancy).file == layer / "controls.ini" && !vhlayers::keyFile(clancy).named);
    std::ofstream(layer / "bindings.ini") << "x";
    check("keys: only a bindings.ini", vhlayers::keyFile(clancy).file == layer / "bindings.ini");
    std::ofstream(layer / "controls.ini") << "x";
    check("keys: controls.ini first", vhlayers::keyFile(clancy).file == layer / "controls.ini");
    SetEnvironmentVariableW(L"CLANCY_CONTROLS_INI", L"C:\\K\\c.ini");
    check("keys: the layer's own setting", vhlayers::keyFile(clancy).file == L"C:\\K\\c.ini" && vhlayers::keyFile(clancy).named && !vhlayers::keyFile(tequila).named);
    SetEnvironmentVariableW(L"LARP_MNK_BINDINGS", L"C:\\K\\b.ini");
    check("keys: LARP_MNK_BINDINGS goes before", vhlayers::keyFile(clancy).file == L"C:\\K\\b.ini");

    // ---- the installer looks for the same programs before it changes anything
    if (count > 1) {
        std::ifstream in(fs::u8path(args[1]) / "tools" / "install-vinco.ps1", std::ios::binary);
        const std::string script{std::istreambuf_iterator<char>(in), {}};
        std::string missing;
        for (const std::wstring& p : programs) {
            const std::string stem = fs::path(p).stem().u8string();
            if (script.find("|" + stem + "|") == std::string::npos && script.find("(" + stem + "|") == std::string::npos && script.find("'" + stem + "|") == std::string::npos) missing += stem + " ";
        }
        check("the installer knows every program of the table", !script.empty() && missing.empty(), missing);
    }

    // ---- the system
    using vhlayers::systemText;
    check("system: Windows, Linux, macOS, a Wine that does not say", systemText(nullptr, nullptr) == "Windows" && systemText("9.0", "Linux") == "Wine 9.0 on Linux" &&
          systemText("10.0", "Darwin") == "Wine 10.0 on macOS" && systemText("9.0", nullptr) == "Wine 9.0");
    check("one line for the log, without a path", vhlayers::text().find('\\') == std::string::npos && vhlayers::text().rfind("layerstest.exe (a layer we do not know), ", 0) == 0, vhlayers::text());
    return vtest::finish("layerstest");
}
