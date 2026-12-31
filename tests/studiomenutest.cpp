// The menu's side of the 3D models (menu/studio3d.inc) with a stand-in for VincoStudio.dll: when it asks for a picture, which picture is on the
// screen, when the module goes, and that a slow or missing module leaves the menu with its catalogue pictures.
//   studiomenutest <path of the stand-in DLL> [<path of the real VincoStudio.dll>]
// The real one makes pictures only where the game's files are (VINCO_GAME_EXE).
// This file is both: with STUDIO_STAND_IN it is the DLL (studiostandin). That one decides nothing, all it says and hears is in the test's own table.
#include <windows.h>

#include <cstdint>
#include <cwchar>

using Sink = int (*)(int texture, const uint32_t* bgra, int width, int height);
#include "../studio/src/pieces.h"

struct Ask { wchar_t id[64]; int texture; float yaw, elevation, zoom; int fine; unsigned paint; int count; VsPiece pieces[8]; };  // the first eight are enough here
struct StandIn {
    int version = 3, available = 1, takes = 1;     // takes 0: vsTurn refuses
    int state = 0, ends = 1;                       // ends 0: vsRelease says that something still runs
    int turns = 0, releases = 0;
    float loadMs = 0, viewMs = 0;
    const char* why = "";
    Sink sink = nullptr;
    Ask last{};
    void (*heard)() = nullptr;                     // called in vsTurn, when somebody listens
};

#ifdef STUDIO_STAND_IN
namespace {
StandIn& table() {
    static StandIn* const t = reinterpret_cast<StandIn* (*)()>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(nullptr), "standIn")))();
    return *t;
}
}  // namespace
#define OUT_OF_HERE extern "C" __declspec(dllexport)
OUT_OF_HERE int vsVersion() { return table().version; }
OUT_OF_HERE int vsAvailable() { return table().available; }
OUT_OF_HERE int vsHas(const wchar_t* id) { return id && (!wcsncmp(id, L"cars/", 5) || !wcsncmp(id, L"items/", 6)); }
OUT_OF_HERE int vsTurn(Sink sink, int texture, const wchar_t* id, float yaw, float elevation, float zoom, int fine, unsigned paint, const VsPiece* pieces, int count) {
    StandIn& t = table();
    if (!t.takes || !vsHas(id)) return 0;
    ++t.turns, t.sink = sink, t.state = 1;
    t.last = {L"", texture, yaw, elevation, zoom, fine, paint, count, {}};
    for (int i = 0; i < count && i < 8; ++i) t.last.pieces[i] = pieces[i];
    wcsncpy_s(t.last.id, id, _TRUNCATE);
    if (t.heard) t.heard();
    return 1;
}
OUT_OF_HERE int vsState() { return table().state; }
OUT_OF_HERE void vsCost(float* loadMs, float* viewMs) {
    if (loadMs) *loadMs = table().loadMs;
    if (viewMs) *viewMs = table().viewMs;
}
OUT_OF_HERE const char* vsWhy() { return table().why; }
OUT_OF_HERE int vsRelease() {
    ++table().releases, table().state = 0;
    return table().ends;
}
#else
#include "support/check.h"
#include "support/temp_folder.h"
#include "../menu/features/studio_parts.h"
#include "vinco/hook.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

// ---------------------------------------------------------------- what the menu and the hook give to studio3d.inc
namespace vhhub {
struct Rect { float x, y, w, h; };
inline float fx(float px) { return px / 1920.f; }
inline float fy(float px) { return px / 1080.f; }
}  // namespace vhhub
namespace vhui { constexpr float kRefW = 1920.f, kRefH = 1080.f; }

namespace {
StandIn g_module;
ULONGLONG g_now = 0;  // 0: the real time
ULONGLONG ticks() { return g_now ? g_now : GetTickCount64(); }
int g_loads = 0, g_frees = 0, g_sleeps = 0;
std::function<void()> g_onSleep;
HMODULE loadIt(const wchar_t* path) { return ++g_loads, LoadLibraryW(path); }
BOOL freeIt(HMODULE dll) { return ++g_frees, FreeLibrary(dll); }
void sleepIt(DWORD ms) {
    ++g_sleeps;
    if (g_onSleep) g_onSleep();
    else Sleep(ms);
}

bool g_open = true;  // the menu
fs::path g_folder;
std::vector<std::string> g_log, g_told;
void logLine(const char* s) { g_log.push_back(s); }
void notify(const std::string& s) { g_told.push_back(s); }
fs::path menuFile(const wchar_t* name) { return g_folder.empty() ? fs::path{} : g_folder / name; }

struct Texture { uint32_t colour = 0; int width = 0; bool filled = false; };
std::mutex g_textureLock;
std::map<int, Texture> g_textures;
bool g_hookTakes = true, g_hookGives = true;
int createBitmapTexture() { if (!g_hookGives) return -1; std::lock_guard<std::mutex> hold(g_textureLock); const int id = 40 + static_cast<int>(g_textures.size()); return g_textures[id] = {}, id; }
BOOL updateBitmapTexture(int id, const uint32_t* bgra, int width, int height) {
    std::lock_guard<std::mutex> hold(g_textureLock);
    if (!g_hookTakes || !bgra || width < 1 || height < 1 || !g_textures.count(id)) return FALSE;
    g_textures[id] = {bgra[0], width, true};
    return TRUE;
}
void unloadTexture(int id) { std::lock_guard<std::mutex> hold(g_textureLock); g_textures[id] = {}; }
int filled() { std::lock_guard<std::mutex> hold(g_textureLock); return static_cast<int>(std::count_if(g_textures.begin(), g_textures.end(), [](const auto& t) { return t.second.filled; })); }

uint32_t g_screen = 0;  // the picture drawn last, 0: none
int g_screenWidth = 0;
float g_drawn[4];
}  // namespace
namespace vinco::draw {
static void image(int texture, const VincoArea& at, float = 1.f) {
    std::lock_guard<std::mutex> hold(g_textureLock);
    g_screen = g_textures[texture].colour, g_screenWidth = g_textures[texture].width;
    g_drawn[0] = at.x, g_drawn[1] = at.y, g_drawn[2] = at.w, g_drawn[3] = at.h;
}
}  // namespace vinco::draw
namespace {

std::map<int, bool> g_keys;
bool g_hasMouse = true;
float g_mouse[2] = {0, 0};  // reference pixels
bool keyDownRaw(int vk) { return g_keys[vk]; }
bool overlayMousePosition(float* x, float* y) { return *x = g_mouse[0] / 1920.f, *y = g_mouse[1] / 1080.f, g_hasMouse; }

#define GetTickCount64 ticks
#define LoadLibraryW loadIt
#define FreeLibrary freeIt
#define Sleep sleepIt
#include "../menu/studio3d.inc"
#undef GetTickCount64
#undef LoadLibraryW
#undef FreeLibrary
#undef Sleep

// ---------------------------------------------------------------- helpers
const vhhub::Rect kRect{100, 200, 960, 528};
fs::path g_dllFile;
constexpr uint32_t kRed = 0xFFAA0000, kGreen = 0xFF00AA00, kBlue = 0xFF0000AA;

// One picture of the module, on a thread of its own as in truth. What it cost is written down after the menu has it.
int deliver(const Ask& a, uint32_t colour, float ms = 30.f, bool newest = true) {
    int taken = 0;
    std::thread([&] {
        const int w = a.fine ? 1600 : 800, h = a.fine ? 880 : 440;
        const std::vector<uint32_t> pixels(static_cast<size_t>(w) * static_cast<size_t>(h), colour);
        taken = g_module.sink(a.texture, pixels.data(), w, h);
    }).join();
    g_module.viewMs = ms;
    if (newest) g_module.state = taken ? 2 : -1;
    return taken;
}
int deliver(uint32_t colour, float ms = 30.f) { return deliver(g_module.last, colour, ms); }
void wait(ULONGLONG ms) { g_now += ms; }
bool draw(const wchar_t* id, const vs3d::Orbit& o, unsigned paint = 0xB42238) { g_screen = 0, g_screenWidth = 0; return vs3d::drawFree(id, o, paint, kRect); }
int logged(const std::string& part) { return static_cast<int>(std::count_if(g_log.begin(), g_log.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; })); }

// A new start of the menu.
void start(const fs::path& folder) {
    if (vs3d::g_dll) g_module.ends = 1, vs3d::stop();
    vs3d::g_off = vs3d::g_tooSlow = vs3d::g_closing = vs3d::g_askedAgain = false;
    vs3d::g_offWhy.clear();
    vs3d::g_slow = 0, vs3d::g_seen = vs3d::g_judged = vs3d::g_finished;
    vs3d::g_lastDraw = 0;
    g_module = {};
    g_loads = g_frees = g_sleeps = 0, g_onSleep = nullptr;
    g_log.clear(), g_told.clear(), g_keys.clear();
    g_open = g_hookTakes = true;
    g_folder = folder;
    g_now = 1000000;
}
fs::path withModule() { return g_dllFile.parent_path(); }

// ---------------------------------------------------------------- the module is not there, or not ours
void noModule(const vtest::TempFolder& f) {
    const auto stays = [](const char* what, int loads, const char* line, const std::string& why) {
        bool any = false;
        for (int i = 0; i < 50; ++i) any |= vs3d::canTurn() || vs3d::has(L"cars/test") || draw(L"cars/test", {}), vs3d::tick(), wait(100);
        const std::string name(what);
        check(name + ": no 3D", !any && vs3d::state() == 0 && !vs3d::reading() && !g_screen);
        check(name + ": tried once", g_loads == loads, std::to_string(g_loads));
        check(name + ": let go again", !vs3d::g_dll && g_frees <= loads);
        check(name + ": one line in the log", g_log.size() == 1 && logged(line) == 1, g_log.empty() ? "none" : g_log[0]);
        check(name + ": and the reason", vs3d::why().find(why) != std::string::npos && vs3d::whyNot(L"cars/test") == vs3d::why(), vs3d::why());
        check(name + ": the player hears what 3D needs", !vs3d::tooSlow() && !strcmp(vs3d::noModule(), vs3d::kNeedsModule));
    };
    fs::create_directories(f.path() / "empty");
    start(f.path() / "empty");
    stays("no file", 0, "VincoStudio.dll is not in the VINCO folder", "not in the VINCO folder");
    start({});
    stays("no folder", 0, "is not in the VINCO folder", "not in the VINCO folder");
    start(L"VINCO");
    stays("a path that is not whole", 0, "is not in the VINCO folder", "not in the VINCO folder");
    f.put("text/VincoStudio.dll", "this is no library");
    start(f.path() / "text");
    stays("a damaged file", 1, "cannot be loaded (Windows error ", "Windows error");
    wchar_t system[MAX_PATH] = L"";
    GetSystemDirectoryW(system, MAX_PATH);
    fs::create_directories(f.path() / "other");
    fs::copy_file(fs::path(system) / "version.dll", f.path() / "other" / "VincoStudio.dll");
    start(f.path() / "other");
    stays("another library", 1, "does not fit this menu", "does not fit");
    check("another library: given back", g_frees == 1);
    start(withModule());
    g_hookGives = false;  // before the first texture was made: they are kept for the session
    stays("no texture", 1, "no texture for its pictures", "no texture");
    g_hookGives = true;
    start(withModule());
    g_module.version = 1;
    stays("an older module", 1, "does not fit this menu", "does not fit");
    start(withModule());
    g_module.available = 0, g_module.why = "no game files found";
    stays("no game files", 1, "no matching game files (no game files found)", "no game files found");
    check("no game files: given back", g_frees == 1);
}

// ---------------------------------------------------------------- when a picture is asked for
void asking() {
    start(withModule());
    vs3d::Orbit o;
    check("a model of the index", vs3d::has(L"cars/test") && vs3d::canTurn() && logged("module loaded") == 1);
    check("a model it does not know: no 3D of it", !draw(L"boats/test", o) && !draw(L"", o) && g_module.turns == 0);
    check("and that is the reason", vs3d::whyNot(L"boats/test") == "not in the index of the module");
    check("asked for", draw(L"cars/test", o) && g_module.turns == 1 && !wcscmp(g_module.last.id, L"cars/test"));
    const Ask& a = g_module.last;
    check("as it is turned", a.yaw == 35.f && a.elevation == 12.f && a.zoom == 1.45f && a.paint == 0xB42238 && a.texture >= 0);
    check("a new model: the quick picture first", !a.fine);
    check("nothing to show yet, and nothing drawn", !g_screen && vs3d::state() == 1);
    check("the first picture is taken", deliver(kRed) == 1 && vs3d::state() == 2);
    for (int i = 0; i < 12; ++i) wait(16), vs3d::tick(), draw(L"cars/test", o);
    check("nothing changed: not asked again", g_module.turns == 1, std::to_string(g_module.turns));
    check("the picture is on the screen", g_screen == kRed && g_screenWidth == 800);
    check("where it belongs", std::fabs(g_drawn[0] - 100 / 1920.f) < 1e-6f && std::fabs(g_drawn[1] - 200 / 1080.f) < 1e-6f && g_drawn[2] == 0.5f && std::fabs(g_drawn[3] - 528 / 1080.f) < 1e-6f);
    wait(16), draw(L"cars/test", o);
    check("at rest for 200 ms: the fine picture, once", g_module.turns == 2 && a.fine, std::to_string(g_module.turns));
    check("the quick one stays until it is there", g_screen == kRed);
    deliver(kGreen), wait(16), draw(L"cars/test", o);
    check("then the fine one", g_screen == kGreen && g_screenWidth == 1600);
    for (int i = 0; i < 100; ++i) wait(16), vs3d::tick(), draw(L"cars/test", o);
    check("and never again while it rests", g_module.turns == 2);

    o.yaw += 0.05f, draw(L"cars/test", o);
    check("less than a quarter of a degree: not asked", g_module.turns == 2);
    int before = g_module.turns;
    for (int i = 0; i < 40; ++i) wait(16), o.yaw += 1.f, o.movedAt = g_now, vs3d::tick(), draw(L"cars/test", o), deliver(kBlue);
    check("while it turns: every step, quick", g_module.turns == before + 40 && !a.fine, std::to_string(g_module.turns - before));
    o.held = true, wait(5000), draw(L"cars/test", o);
    check("held still: no fine picture yet", !a.fine && g_module.turns == before + 40);
    o.held = false, before = g_module.turns, draw(L"cars/test", o);
    check("let go: the fine one", a.fine && g_module.turns == before + 1);
    o.elevation += 0.3f, draw(L"cars/test", o), o.zoom += 0.01f, draw(L"cars/test", o), draw(L"cars/test", o, 0x1B1D21);
    check("elevation, zoom and paint count as a change", g_module.turns == before + 4 && a.paint == 0x1B1D21, std::to_string(g_module.turns - before));

    g_module.takes = 0;
    check("refused: the menu's own picture", !draw(L"cars/other", o));
    check("refused: the log does not say that the model is unknown", vs3d::has(L"cars/other") && vs3d::whyNot(L"cars/other") == "the module knows it but did not take the request", vs3d::whyNot(L"cars/other"));
    g_module.takes = 1;
    check("and the next time it works again", draw(L"cars/other", o) && !wcscmp(a.id, L"cars/other"));
}

// ---------------------------------------------------------------- never the old model under a new name
void otherModel() {
    start(withModule());
    vs3d::Orbit o;
    draw(L"cars/one", o);
    const Ask one = g_module.last;
    check("reading: not at once", !vs3d::reading());
    wait(250), draw(L"cars/one", o);
    check("reading: not after 250 ms", !vs3d::reading());
    wait(1), draw(L"cars/one", o);
    check("reading: after more than that", vs3d::reading());
    deliver(kRed), draw(L"cars/one", o);
    check("reading: over when it is there", !vs3d::reading() && g_screen == kRed);
    wait(5000), o.yaw += 10, vs3d::canTurn(), draw(L"cars/one", o);
    check("a new view of the same model is no reading", !vs3d::reading() && g_screen == kRed && vs3d::state() == 1);

    check("another model: 3D goes on, nothing drawn", draw(L"cars/two", o) && !g_screen);
    const Ask two = g_module.last;
    wait(300), draw(L"cars/two", o);
    check("reading: said for the second model, too", vs3d::reading() && !g_screen);
    deliver(one, kRed, 30.f, false), draw(L"cars/two", o);
    check("a late picture of the first one is not shown", !g_screen && vs3d::reading());
    draw(L"cars/three", o);
    deliver(one, kRed, 30.f, false), deliver(two, kGreen, 30.f, false), draw(L"cars/three", o);
    check("nor two models later", !g_screen);
    deliver(kBlue), draw(L"cars/three", o);
    check("then the right one", g_screen == kBlue && !vs3d::reading());
    draw(L"cars/four", o), deliver(kGreen);
    check("two pictures only for a moment", filled() == 2, std::to_string(filled()));
    draw(L"cars/four", o);
    check("the old one is given back", g_screen == kGreen && filled() == 1, std::to_string(filled()));
    draw(L"cars/three", o);
    check("back to the one before: not the picture between", !g_screen);

    g_module.why = "cars/three: cannot be read (test)";
    g_module.heard = [] { g_module.state = -1; };  // a model that failed once fails at once
    wait(1000), draw(L"cars/three", o), wait(300);
    check("cannot be read: 3D stays chosen, nothing drawn", draw(L"cars/three", o) && !g_screen);
    check("cannot be read: said, not 'reading'", vs3d::state() == -1 && !vs3d::reading() && vs3d::why() == g_module.why);
    g_module.why = "", g_module.heard = nullptr;
    draw(L"cars/four", o), deliver(kGreen), draw(L"cars/four", o);
    check("the next model is fine", g_screen == kGreen && vs3d::state() == 2 && vs3d::why().empty());

    o.yaw += 5, draw(L"cars/four", o), g_hookTakes = false;
    check("a picture the hook does not take", deliver(kRed) == 0 && vs3d::state() == -1);
    draw(L"cars/four", o);
    check("then the menu's own picture", !g_screen);
    g_hookTakes = true, o.yaw += 5, draw(L"cars/four", o), deliver(kBlue), draw(L"cars/four", o);
    check("and the next one comes back", g_screen == kBlue);
}

// ---------------------------------------------------------------- parts on and off
void parts() {
    start(withModule());
    vs3d::Orbit o;
    const auto show = [&](const wchar_t* id, const std::vector<VsPiece>* p) { g_screen = 0; return vs3d::drawFree(id, o, 0, kRect, p); };
    std::vector<VsPiece> one(1), two(2), none;
    one[0].key = 1, two[0].key = 1, two[1].key = 2;
    check("a weapon with its pieces", show(L"items/0000000A", &one) && g_module.last.count == 1 && g_module.last.pieces[0].key == 1 && !g_module.last.fine);
    deliver(kRed), show(L"items/0000000A", &one);
    check("is shown", g_screen == kRed);
    int turns = g_module.turns;
    std::vector<VsPiece> copy = one;
    for (int i = 0; i < 10; ++i) show(L"items/0000000A", &copy);
    check("the same pieces: not asked again", g_module.turns == turns);
    show(L"items/0000000A", &two);
    check("a part comes on: asked at once, quick", g_module.turns == turns + 1 && g_module.last.count == 2 && g_module.last.pieces[1].key == 2 && !g_module.last.fine);
    check("the picture before stays until the new one is there", g_screen == kRed);
    deliver(kGreen), show(L"items/0000000A", &two);
    check("then the new one", g_screen == kGreen && filled() == 1, std::to_string(filled()));
    const Ask late = g_module.last;
    show(L"items/0000000A", &one), show(L"items/0000000A", &two), show(L"items/0000000A", &one);
    deliver(late, kBlue, 30.f, false), show(L"items/0000000A", &one);
    check("a late picture of a set two changes ago comes to nothing", g_screen != kBlue);
    deliver(kRed), show(L"items/0000000A", &one);
    check("and the newest set wins", g_screen == kRed);
    show(L"items/0000000B", &one);
    check("another weapon: never the picture of the one before", !g_screen);
    deliver(kBlue), show(L"items/0000000B", &one);
    check("but its own", g_screen == kBlue);
    show(L"items/0000000B", nullptr);
    check("without pieces: as the index has it, asked anew", g_module.last.count == 0 && g_screen == kBlue);
    turns = g_module.turns;
    show(L"items/0000000B", &none);
    check("an empty list is the same as none", g_module.turns == turns);
    check("a model the index does not know, with pieces: asked for", vs3d::has(L"boats/x") == false && (show(L"boats/x", &one), g_module.turns >= turns));

    // out of the tables
    constexpr uint32_t kRifle = 0x298D4E30, kMuzzle = 0x9BA8A4F5;
    std::vector<uint32_t> sold = vinco::studioparts::soldWith(kRifle);
    const auto* p = vs3d::withParts(false, kRifle, sold);
    const size_t all = p ? p->size() : 0;
    check("a rifle with what it is sold with", all > 9 && vs3d::withParts(false, kRifle, sold) == p);
    sold.erase(std::remove(sold.begin(), sold.end(), kMuzzle), sold.end());
    p = vs3d::withParts(false, kRifle, sold);
    check("its muzzle taken off", p && p->size() == all - 1);
    check("a weapon the tables do not know: null, the index counts", !vs3d::withParts(false, 0x12345678, sold));
}

// Which tile is tried on.
void tryingOn() {
    start(withModule());
    vs3d::Preview t;
    std::vector<uint32_t> on{1, 2};
    const vhhub::Rect tiles[3] = {{100, 800, 100, 100}, {200, 800, 100, 100}, {300, 800, 100, 100}};
    const auto frame = [&](float x, float y, int chosen, uint64_t list = 1, uint32_t what = 7) {
        g_mouse[0] = x, g_mouse[1] = y, wait(16);
        for (int i = 0; i < 3; ++i) t.tile(tiles[i], i);
        return t.shown(chosen, list, what, on);
    };
    g_hasMouse = true;
    check("the chosen tile", frame(0, 0, 2) == 2);
    check("the mouse only crosses a tile: not yet", frame(150, 850, 2) == 2 && frame(150, 850, 2) == 2);
    int tile = 0;
    for (int i = 0; i < 12; ++i) tile = frame(150, 850, 2);
    check("it rests there: that one", tile == 0, std::to_string(tile));
    for (int i = 0; i < 20; ++i) tile = frame(0, 0, 2);
    check("it leaves: the chosen one again", tile == 2, std::to_string(tile));
    on = {1, 2, 3};
    check("fitted or taken off: what is really on", frame(0, 0, 2) == -1 && frame(0, 0, 2) == -1);
    check("until another tile is meant", frame(0, 0, 1) == 1 && frame(0, 0, 2) == 2);
    on = {9};
    check("another weapon has other parts: that is no fitting", frame(0, 0, 2, 1, 8) == 2);
    check("the same tile of another list", (on = {5}, frame(0, 0, 2, 1, 8) == -1) && frame(0, 0, 2, 2, 8) == 2);
    g_hasMouse = false;
    check("no mouse: the chosen one", frame(150, 850, 1) == 1);
    g_hasMouse = true;
}

// ---------------------------------------------------------------- the module goes
void letGo() {
    start(withModule());
    vs3d::Orbit o;
    draw(L"cars/one", o), deliver(kRed), draw(L"cars/one", o);
    for (int i = 0; i < 15; ++i) wait(100), vs3d::tick();
    check("1.5 s without a picture: still there", vs3d::g_dll && g_module.releases == 0);
    wait(1), vs3d::tick();
    check("a moment later: gone", !vs3d::g_dll && g_module.releases == 1 && g_frees == 1);
    check("with its pictures", filled() == 0);
    check("and a word in the log", logged("module released (no 3D picture on screen)") == 1);
    check("no state without it", vs3d::state() == 0 && vs3d::costText().empty() && !vs3d::reading());
    check("asked for again: loaded again", draw(L"cars/one", o) && g_loads == 2 && !g_screen && g_module.turns == 2);
    deliver(kGreen), draw(L"cars/one", o);
    check("and shown again", g_screen == kGreen);
    g_open = false, vs3d::tick();
    check("menu closed: gone at once", !vs3d::g_dll && logged("module released (menu closed)") == 1);
    vs3d::tick(), vs3d::tick();
    check("once", g_frees == 2 && g_log.size() == 4, std::to_string(g_log.size()));

    start(withModule());
    for (int i = 0; i < 600; ++i) wait(16), vs3d::canTurn(), vs3d::has(L"boats/none"), vs3d::tick();
    check("asking for a model it does not know keeps it", g_loads == 1 && g_frees == 0);

    // the thread needs a moment to end
    start(withModule());
    draw(L"cars/one", o), deliver(kRed), draw(L"cars/one", o);
    g_module.ends = 0, wait(1600);
    for (int i = 0; i < 5; ++i) wait(16), vs3d::tick();
    check("still at work: asked every tick, not unloaded", g_module.releases == 5 && vs3d::g_dll && g_frees == 0 && g_sleeps == 0);
    g_module.ends = 1, vs3d::tick();
    check("then unloaded", g_module.releases == 6 && !vs3d::g_dll);

    start(withModule());
    draw(L"cars/one", o), deliver(kRed), draw(L"cars/one", o);
    g_module.ends = 0, wait(1600), vs3d::tick();
    const int turns = g_module.turns;
    check("looked at again in the meantime: the picture is still there", draw(L"cars/one", o) && g_screen == kRed && vs3d::has(L"cars/two") && vs3d::canTurn());
    check("nothing is asked for while it ends", g_module.turns == turns);
    check("another model in the meantime: nothing under its name", draw(L"cars/two", o) && !g_screen && g_module.turns == turns);
    wait(16), vs3d::tick();
    check("asked again to end", g_module.releases == 2 && vs3d::g_dll);
    g_module.ends = 1, wait(16), vs3d::tick();
    check("ended, but in use: it stays loaded", vs3d::g_dll && g_frees == 0 && g_loads == 1);
    draw(L"cars/two", o);
    check("and the next look asks anew", g_module.turns == turns + 1 && !wcscmp(g_module.last.id, L"cars/two"));
    deliver(kBlue), draw(L"cars/two", o);
    check("and shows it", g_screen == kBlue);
    for (int i = 0; i < 20; ++i) wait(16), vs3d::tick(), draw(L"cars/two", o);
    check("closing is over", g_module.releases == 3, std::to_string(g_module.releases));

    // the menu ends while the module works
    start(withModule());
    draw(L"cars/one", o);
    g_module.ends = 0;
    g_onSleep = [] { if (g_sleeps == 20) g_module.ends = 1; };
    vs3d::stop();
    check("the end of the menu waits for the module's thread", !vs3d::g_dll && g_sleeps == 20 && g_frees == 1 && filled() == 0);
    vs3d::stop(), vs3d::tick();
    check("and leaves nothing to do", g_frees == 1 && !vs3d::canTurn() && g_loads == 1);
    start(withModule());
    draw(L"cars/one", o);
    g_module.ends = 0, g_onSleep = [] { g_now += 16; };  // so long a Sleep(5) really takes with Windows' normal timer
    ULONGLONG from = g_now;
    vs3d::stop();
    check("a module that does not end stays in memory", vs3d::g_dll && g_frees == 0 && logged("does not end") == 1);
    check("and is waited for one second, however long a Sleep takes", g_now - from >= 1000 && g_now - from <= 1016, std::to_string(g_now - from) + " ms");
    check("and its late picture goes nowhere", deliver(kRed) == 1 && filled() == 0);
    g_module.ends = 1;
    start(withModule());
    draw(L"cars/one", o);
    g_module.ends = 0, g_onSleep = [] { g_now += 2000, g_module.ends = 1; };  // one very long Sleep, in which it ended
    vs3d::stop();
    check("ended in the last Sleep: that counts", !vs3d::g_dll && g_frees == 1 && g_sleeps == 1);
}

// ---------------------------------------------------------------- too slow for this PC
void brake() {
    vs3d::Orbit o;
    const auto pictures = [&](int n, float ms) {
        for (int i = 0; i < n; ++i) {
            wait(16), o.yaw += 1, o.movedAt = g_now, vs3d::tick(), draw(L"cars/one", o);
            // the cost is written down after the picture: a tick in between must not judge by the picture before
            const float was = g_module.viewMs;
            deliver(kRed, ms);
            g_module.viewMs = was, vs3d::tick(), g_module.viewMs = ms;
        }
        wait(16), vs3d::tick();
    };
    start(withModule());
    draw(L"cars/one", o), deliver(kRed, 900.f);
    for (int i = 0; i < 1000; ++i) wait(16), vs3d::tick(), draw(L"cars/one", o), g_module.state = 2;
    check("one slow picture that stays on the screen: no brake", vs3d::canTurn() && g_told.empty() && g_screen == kRed);
    start(withModule());
    pictures(4, 500.f);
    check("four slow ones: no brake", vs3d::canTurn());
    pictures(1, 399.f), pictures(4, 500.f);
    check("a quick one between: counted from the start again", vs3d::canTurn());
    pictures(3, 400.f), pictures(4, 401.f);
    check("400 ms is not slow yet", vs3d::canTurn() && g_told.empty() && !vs3d::tooSlow());
    g_module.ends = 0;  // its thread is still at a picture when the brake comes
    pictures(1, 401.f);
    deliver(kRed, 10.f), wait(16), vs3d::tick(), wait(16), vs3d::tick();
    g_module.ends = 1, vs3d::tick();
    check("five one after the other: 3D goes off", !vs3d::canTurn() && !vs3d::has(L"cars/one") && !draw(L"cars/one", o));
    check("and the studios say why, not that a file is missing", vs3d::tooSlow() && !strcmp(vs3d::noModule(), vs3d::kTooSlow) && vs3d::whyNot(L"cars/one") == vs3d::why(), vs3d::noModule());
    check("the player is told", g_told.size() == 1 && g_told[0] == "3D preview: too slow on this PC - back to pictures");
    check("the module goes", !vs3d::g_dll && filled() == 0 && logged("too slow on this PC: pictures only for this session") == 1);
    for (int i = 0; i < 100; ++i) wait(100), vs3d::tick(), vs3d::canTurn();
    check("for this session", g_loads == 1 && g_told.size() == 1 && vs3d::why().find("too slow") == 0);
}

// ---------------------------------------------------------------- the mouse and the keys
void turning() {
    start(withModule());
    vs3d::Orbit o;
    const auto mouse = [&](float x, float y, bool down, int wheel = 0) { g_mouse[0] = x, g_mouse[1] = y, g_keys[VK_LBUTTON] = down; wait(16); return vs3d::orbitInput(o, kRect, wheel); };
    const auto near_ = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
    mouse(50, 50, true), mouse(300, 300, true);
    check("pressed outside and dragged in: it does not turn", near_(o.yaw, 35) && !o.held);
    mouse(300, 300, false), mouse(300, 300, true), mouse(310, 320, true);
    check("0.40 and 0.30 degrees a pixel", near_(o.yaw, 39) && near_(o.elevation, 18) && o.held && o.movedAt == g_now, std::to_string(o.yaw));
    mouse(1500, 2000, true);
    check("held, it follows outside, too; not beyond 80 degrees", near_(o.yaw, std::fmod(39 + 1190 * 0.4f, 360.f)) && o.elevation == 80);
    mouse(-3000, -3000, true);
    check("the yaw stays within 0 and 360", o.yaw >= 0 && o.yaw < 360 && o.elevation == -80, std::to_string(o.yaw));
    g_hasMouse = false, mouse(0, 0, true);
    check("no mouse: let go", !o.held);
    g_hasMouse = true, mouse(300, 300, false);
    check("the wheel over the picture", mouse(300, 300, false, 120) && near_(o.zoom, 1.45f * 1.12f) && mouse(300, 300, false, -120) && near_(o.zoom, 1.45f));
    check("not beside it", !mouse(50, 50, false, 120) && near_(o.zoom, 1.45f));
    for (int i = 0; i < 30; ++i) mouse(300, 300, false, 120);
    const float most = o.zoom;
    for (int i = 0; i < 60; ++i) mouse(300, 300, false, -120);
    check("zoom from 0.6 to 3", near_(most, 3) && near_(o.zoom, 0.6f));
    o = {}, g_keys[VK_LEFT] = true, vs3d::orbitKeys(o);
    check("arrow left: 4 degrees", near_(o.yaw, 31));
    g_keys.clear(), g_keys[VK_RIGHT] = g_keys['Z'] = true, vs3d::orbitKeys(o);
    check("arrow right and Z", near_(o.yaw, 35) && near_(o.zoom, 1.45f * 1.03f));
    g_keys.clear(), g_keys['X'] = true;
    for (int i = 0; i < 100; ++i) vs3d::orbitKeys(o);
    check("X goes to 0.6", near_(o.zoom, 0.6f));
    o = {}, g_keys.clear(), g_keys[VK_RIGHT] = g_keys['Z'] = true, vs3d::orbitKeys(o, false);
    check("where the arrows choose they do not turn, and Z still zooms", near_(o.yaw, 35) && near_(o.zoom, 1.45f * 1.03f));
}

// ---------------------------------------------------------------- a module at work beside the menu
// It works as the real one does: the newest request counts, but the picture it is at comes, however late. Models change faster than pictures come.
std::mutex g_workLock;
std::condition_variable g_wake;
bool g_waiting = false, g_quit = false;
Ask g_next{};
uint32_t colourOf(const wchar_t* id) { return 0xFF000000u | static_cast<uint32_t>(id[5]) << 16 | static_cast<uint32_t>(id[6]); }
void hammer() {
    start(withModule());
    g_module.heard = [] { { std::lock_guard<std::mutex> hold(g_workLock); g_next = g_module.last, g_waiting = true; } g_wake.notify_one(); };
    std::thread worker([] {
        std::mt19937 dice(7);
        for (;;) {
            Ask a;
            Sink sink;
            {
                std::unique_lock<std::mutex> hold(g_workLock);
                g_wake.wait(hold, [] { return g_waiting || g_quit; });
                if (g_quit) return;
                a = g_next, g_waiting = false, sink = g_module.sink;
            }
            const std::vector<uint32_t> pixels(64 * 32, colourOf(a.id));
            for (unsigned i = dice() % 400; i; --i) YieldProcessor();
            sink(a.texture, pixels.data(), 64, 32);
        }
    });
    std::mt19937 dice(3);
    vs3d::Orbit o;
    wchar_t id[] = L"cars/aa";
    int wrong = 0, right = 0;
    for (int i = 0; i < 200000; ++i) {
        ++g_now;
        if (dice() % 12 == 0) id[5] = static_cast<wchar_t>('a' + dice() % 5), id[6] = static_cast<wchar_t>('a' + dice() % 5);
        o.yaw = static_cast<float>(dice() % 360), o.movedAt = g_now;
        draw(id, o);
        if (g_screen) ++(g_screen == colourOf(id) ? right : wrong);
        for (unsigned n = dice() % 300; n; --n) YieldProcessor();
        if (dice() % 5 == 0) vs3d::tick();
    }
    { std::lock_guard<std::mutex> hold(g_workLock); g_quit = true; }
    g_wake.notify_one();
    worker.join();
    check("200,000 looks at 25 models beside a working module: never another one's picture", wrong == 0, std::to_string(wrong) + " wrong, " + std::to_string(right) + " right");
    check("and enough of the right ones", right > 100, std::to_string(right));
    printf("note  hammer: %d right, %u pictures\n", right, vs3d::pictures());
}

// ---------------------------------------------------------------- the real module
void real(const fs::path& dll, const std::string& game) {
    start(dll.parent_path());
    g_now = 0;
    SetEnvironmentVariableW(L"LARP_GAME_DIR", fs::u8path(game).parent_path().c_str());
    if (!vs3d::canTurn()) {
        check("the real module fits this menu", logged("no matching game files") == 1, vs3d::why());
        std::printf("note  no pictures of the real module: %s\n", vs3d::why().c_str());
        return;
    }
    const auto look = [](const wchar_t* id, const vs3d::Orbit& o, int most, auto until) {
        const ULONGLONG from = GetTickCount64();
        while (GetTickCount64() - from < static_cast<ULONGLONG>(most)) {
            vs3d::g_slow = 0;  // how fast this computer is just now is not the question
            vs3d::tick(), draw(id, o);
            if (until()) return static_cast<int>(GetTickCount64() - from);
            Sleep(10);
        }
        return -1;
    };
    vs3d::Orbit o{145.f, 12.f};
    check("the real module knows vehicles and weapons", vs3d::has(L"cars/buffalo") && vs3d::has(L"items/298D4E30") && !vs3d::has(L"cars/nothing"));
    const int first = look(L"cars/buffalo", o, 30000, [] { return g_screenWidth != 0; }), fine = look(L"cars/buffalo", o, 30000, [] { return g_screenWidth == 1600; });
    check("a vehicle: first the quick picture, then the fine one", first >= 0 && fine >= 0, vs3d::why());
    const unsigned before = vs3d::pictures();
    unsigned came = 0;
    const int turned = look(L"cars/buffalo", o, 60000, [&] { return o.yaw += 1.f, o.movedAt = GetTickCount64(), (came = vs3d::pictures() - before) >= 20; });
    check("it follows while it turns", turned >= 0, std::to_string(came) + " pictures in a minute");
    const int item = look(L"items/298D4E30", {20.f, 10.f}, 30000, [] { return g_screenWidth != 0; });
    check("a weapon", item >= 0, vs3d::why());
    std::printf("note  the real module: first picture after %d ms, fine after %d ms more, 20 pictures while turning in %d ms, weapon after %d ms, %s\n", first, fine, turned, item, vs3d::costText().c_str());
    g_open = false;
    const ULONGLONG from = GetTickCount64();
    while (vs3d::g_dll && GetTickCount64() - from < 30000) vs3d::tick(), Sleep(10);
    check("the menu closes: the module is gone", !vs3d::g_dll && !GetModuleHandleW(L"VincoStudio.dll") && g_frees == 1);
    g_open = true, draw(L"cars/buffalo", o), vs3d::stop();
    check("the menu ends while it reads: gone as well", !vs3d::g_dll && !GetModuleHandleW(L"VincoStudio.dll") && g_loads == 2 && g_frees == 2);
}
}  // namespace

extern "C" __declspec(dllexport) StandIn* standIn() { return &g_module; }

int wmain(int count, wchar_t** args) {
    if (count < 2) return std::puts("studiomenutest <stand-in DLL> [<real VincoStudio.dll>]"), 2;
    vtest::TempFolder folder("studiomenutest");
    g_dllFile = folder.path() / "ours" / "VincoStudio.dll";
    fs::create_directories(g_dllFile.parent_path());
    fs::copy_file(args[1], g_dllFile);
    noModule(folder);
    asking();
    otherModel();
    parts();
    tryingOn();
    letGo();
    brake();
    turning();
    hammer();
    start({});
    char* game = nullptr;
    if (count > 2 && _dupenv_s(&game, nullptr, "VINCO_GAME_EXE") == 0 && game && fs::exists(fs::u8path(game))) real(args[2], game);
    else std::puts("note  the real module was not tried: it or the game's files are not here");
    std::free(game);
    start({});
    return vtest::finish("studiomenutest");
}
#endif
