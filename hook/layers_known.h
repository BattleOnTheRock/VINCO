// The game layers people run the game with: how each one is recognised and what VINCO does differently under it. One table for the hook, the
// menu and, compared by tests/layerstest.cpp, the installer, so that a new layer is one line. What it says comes from the layers' own guides
// and sources (read on 2026-12-27) and from the list of the save converter GTA6-Save-to-Anything; only facts, no code. Which ones have really
// been tried with VINCO stands in specs/runtime.toml, not here.
//
// Answer::unknown is an answer of its own: a gap in what we know is never taken for a "no". A layer nobody here knows gets the careful start.
#pragma once
#include <windows.h>

#include <iterator>
#include <string>
#include <string_view>

namespace vhlayers {

enum class Family { other, vodka, larp };
enum class Answer : unsigned char { unknown, no, yes };

// Several names in one text stand with '|' between them. Folders: "beside" is `data` beside the layer or its program, "L:" starts in
// %LOCALAPPDATA%, "R:" in %APPDATA%.
struct Known {
    const char* name;
    const wchar_t* programs;   // the running program
    const wchar_t* settings;   // environment variables that name the data folder
    const wchar_t* folders;
    const wchar_t* keys;       // environment variables that name the key file; LARP_MNK_BINDINGS is always asked
    Family family;
    Answer firstWindow;        // it gives its picture to the first visible window of this process, whoever it belongs to (issue 16)
    bool ownLoading = false;   // it shows a loading screen of its own at the start
    bool takesF4 = false;      // F4 opens a menu of its own
    const char* freesTick = "";  // what the player sets so that it leaves PLAYER_PED_ID to us
};
constexpr Answer kNo = Answer::no, kYes = Answer::yes, kNotKnown = Answer::unknown;
constexpr Known kLayers[] = {
    {"VODKA", L"vodka.exe", L"LARP_DATA_DIR", L"beside|R:app.skuza.vodka\\data|R:app.vglalala.vodka-rdna\\data|L:larp\\data", L"", Family::vodka, kNo},
    {"Tequila", L"tequila.exe", L"TEQUILA_DATA_DIR|LARP_DATA_DIR", L"beside|L:tequila\\data|R:app.tequila.launcher\\data|L:larp\\data", L"", Family::vodka, kNo},
    // Many forks share larp.exe: some filter our window out, SixSeven does not, the first one's source is closed.
    {"Larp (CNF, LarpCity or a fork)", L"larp.exe|larp-znver5.exe|larp-amd.exe|MiniXS.exe|bandaid.exe|ReVictory-RDNA3.exe", L"LARP_DATA_DIR", L"beside|L:larp\\data", L"", Family::larp, kNotKnown, false, false, "LARP_NO_SPAWN_SPOT_HOOK=1"},
    {"clancy-larp", L"clancy.exe", L"CLANCY_DATA_DIR", L"beside|L:clancy\\data", L"CLANCY_CONTROLS_INI", Family::larp, kNotKnown},  // the biggest one
    {"Yotikz", L"yotikz.exe", L"YOTIKZ_DATA_DIR", L"beside|L:yotikz\\data", L"YOTIKZ_MNK_BINDINGS", Family::larp, kYes},
    {"Jaxe", L"jaxe.exe", L"JAXE_DATA_DIR", L"L:jaxe\\data|beside", L"JAXE_MNK_BINDINGS", Family::other, kNo},
    {"VIctory or a fork", L"victory.exe", L"VICTORY_DATA_DIR", L"L:victory\\data|beside", L"", Family::other, kYes, true},
    {"victory-bogdy (AMD)", L"victory-amd.exe|bogdy.exe", L"BOGDY_DATA_DIR|VICTORY_DATA_DIR", L"L:VIctoryBogdy\\data|beside|L:bogdy\\data|L:victory\\data", L"BOGDY_MNK_BINDINGS", Family::other, kYes, true},
    {"victory-bogdy (NVIDIA)", L"bogdy-engine.exe", L"BOGDY_DATA_DIR", L"L:Bogdy\\data|beside", L"", Family::other, kNo, true},
    {"Mandy", L"", L"LEONIDA_DATA_DIR", L"L:Leonida\\d3d12\\data", L"", Family::other, kNotKnown},
    {"Darner", L"darner.exe", L"DARNER_DATA_DIR", L"L:darner\\data|beside", L"", Family::other, kNotKnown},
    {"JustCity", L"JustCity.exe", L"DARNER_DATA_DIR", L"L:JustCity\\data|beside", L"DARNER_MNK_BINDINGS", Family::other, kNo, false, false, "DARNER_CHEATS=0"},
    {"ReVIctory", L"revictory.exe", L"VICTORY_DATA_DIR", L"L:revictory\\data|beside", L"", Family::other, kNotKnown, true},
    {"kestrel-next", L"kestrel-next.exe", L"KN_DATA_DIR", L"beside|L:kestrel-next\\data", L"KN_CONTROLS_INI|KN_MNK_BINDINGS", Family::other, kYes},
    {"Leila", L"leila.exe", L"LEILA_DATA_DIR", L"beside|L:Leila\\data", L"LEILA_CONTROLS_INI", Family::other, kNo, false, true},
    {"ReVive", L"revive-runtime.exe|victoryx.exe", L"VICTORYX_DATA_DIR", L"L:VictoryX\\game\\data|beside", L"VICTORYX_CONTROLS_INI", Family::other, kYes},
    {"DarlingLucia", L"DarlingLucia.exe", L"LARP_DATA_DIR", L"L:DarlingLucia\\data|beside|L:larp\\data", L"LARP_CONTROLS_INI", Family::other, kNo, false, true},
    {"Kelvaroq", L"kelvaroq-engine.exe", L"KELVAROQ_DATA_DIR", L"L:Kelvaroq\\data|beside", L"", Family::other, kNotKnown},
    {"Palmline", L"palmline.exe", L"PALMLINE_DATA_DIR", L"L:palmline\\data|beside", L"PALMLINE_CONTROLS_INI", Family::other, kNo, false, false, "PALMLINE_RAXU_MENU=0"},  // old name on purpose: a layer the menu knows
    {"MacBox GDK or a fork", L"gdk-run.exe", L"MACBOX_DATA_DIR|PALMERA_DATA_DIR", L"beside|L:macbox\\data", L"", Family::other, kNotKnown},
    {"WinMac", L"winmac.exe", L"WINMAC_DATA_DIR", L"beside|L:winmac\\data", L"", Family::other, kYes},
    {"vcrr", L"vcrr.exe", L"VCRR_DATA_DIR", L"beside", L"", Family::other, kYes},
    {"SixSeven", L"sixseven.exe", L"", L"beside", L"", Family::larp, kYes},
    {"Suspect", L"victory-suspect.exe", L"SUSPECT_DATA_DIR", L"L:VIctorySuspect\\data|beside", L"", Family::other, kNotKnown, false, false, "SUSPECT_NO_SPAWN_SPOT_HOOK=1"},
};

template <class Each>
void eachOf(std::wstring_view list, Each&& each) {
    while (!list.empty()) {
        const size_t end = list.find(L'|');
        each(std::wstring(list.substr(0, end)));
        if (end == std::wstring_view::npos) return;
        list.remove_prefix(end + 1);
    }
}

inline const Known* byProgram(std::wstring_view program) {
    for (const Known& k : kLayers) {
        bool is = false;
        eachOf(k.programs, [&](const std::wstring& name) { is |= name.size() == program.size() && !_wcsnicmp(name.c_str(), program.data(), name.size()); });
        if (is) return &k;
    }
    return nullptr;
}

// A function only this program gives away. It is there from the first moment and stays when somebody renames the file, so it goes before the
// name. victory-bogdy for AMD gives both, so its own one is asked first.
struct Mark {
    const char* function;
    const wchar_t* program;  // the line of the table
};
constexpr Mark kMarks[] = {{"bogdy_menu_hold", L"victory-amd.exe"}, {"bogdy_engine_menu_open", L"bogdy-engine.exe"}};

struct Found {
    const Known* known = nullptr;
    const char* by = "nothing";  // for the log
    bool nameSaysOther = false;
};
template <class Gives>
Found identify(std::wstring_view program, Gives&& gives) {
    const Known* const named = byProgram(program);
    for (const Mark& m : kMarks)
        if (gives(m.function)) {
            const Known* const marked = byProgram(m.program);
            return {marked, named == marked ? "its mark and its name" : "its mark", named && named != marked};
        }
    return {named, named ? "its name" : "nothing", false};
}

// The file Windows started, without its folder. Not GetModuleFileName: some layers can show the mods another name while they load them.
inline std::wstring realProgram() {
    std::wstring path(32768, L'\0');
    DWORD n = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(GetCurrentProcess(), 0, path.data(), &n)) n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    path.resize(n);
    return path.substr(path.find_last_of(L'\\') + 1);
}
inline const Found& found() {
    static const Found f = identify(realProgram(), [](const char* name) { return GetProcAddress(GetModuleHandleW(nullptr), name) != nullptr; });
    return f;
}

// Our window waits until the game runs. Also where nobody knows: a start screen less is nothing against a game that stays white.
inline bool windowWaits(const Known* k) { return !k || k->firstWindow != Answer::no; }
// Our start screen stays away: it would wait for a click nobody can make, or lie over the layer's own.
inline bool startAway(const Known* k) { return windowWaits(k) || k->ownLoading; }
// Not even when the player wishes for it (show=2): here we know that the game's picture would go into our window. Where nobody knows, the wish counts.
inline bool startNever(const Known* k) { return k && k->firstWindow == Answer::yes; }

}  // namespace vhlayers
