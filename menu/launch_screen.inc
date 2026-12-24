// The launch screen (2026-12-21; redrawn in the Slate look 2026-12-22): language choice, home and the setup assistant,
// over the game from vincoStart on until "Start". The pages themselves are in launch_ui.h, the files in
// launch_files.h; this file runs them: its own thread, the hand-over to the game, and what the script fiber does with
// the choices afterwards.
//
// Why a thread: the script fiber only runs once the game's scripts do (27 to 38 s after the load, after the game's own
// start screen; VINCO/logs 2026-12-21). The thread draws frames of its own (overlayDirectBegin / End) and keeps every
// input from the game with blockGameInputFor (which also holds back mouse and key messages while it is held).
//
// Before all of it comes the licence (licence_gate.inc): at the first start, and after a changed licence.
//
// Files in the data folder (menu/folders.h):
//   VINCO_Launch.ini     lang, show, setup, seen (version), profile, calm, look, theme, style, apply. The language
//                           and "show this screen" are written when they are changed; everything else when the
//                           assistant is finished ("Save and finish") or skipped. Lines it does not know stay.
//   VINCO_LuaMods.ini    the mods' switches, as MODS > Built-in writes them; the menu reads it when the game is
//                           reached, so what the assistant writes before "Start" is what runs. Lines it does not
//                           know stay as they are, and the file is left alone when nothing in it would change.
//   VINCO_Silent.txt     only there while the game is muted behind the screen (launch_sound_win.h)
//   VINCO_NoLaunch.txt   if there, the screen never shows (an emergency switch that needs no menu)
//   VINCO_Launch.png / .jpg optional: a background picture for the language, home and loading pages. Without it
//                           the pages draw their own quiet coast; with "Calm start screen" neither shows.
// The menu's look, colours and size are handed to the script fiber (apply=1) and set there with the menu's own
// functions. Esc on the home page closes the screen, and it goes by itself when the game goes on.
// A save that fails is said on the screen and in the log, and "Skip" then does not start the game.
// In game the screen is switched under Settings ("Launch screen at start", "Language"); nothing needs a restart
// except the screen itself, which by its nature only shows at the next start.
// In game the first version was seen working on 2026-12-21 (shown before the shaders, the block, the setup saved in
// German, the hand-over click; VINCO/logs). The Slate redraw is untested in game on the day it was written.
#include "folders.h"
#include "launch_files.h"
#include "launch_ui.h"

namespace vhgs { const char* readScreen(); bool ready(); }

namespace vhgs { void hudTick(uint32_t n); }
// esc_menu.inc: the loading page from "Start" until you stand in the game; EACH runs once a round (2026-12-22).
namespace vhesc {
void startCover(const vhlaunchui::Canvas& canvas, vhlaunchui::State& s, bool autoRun, const std::function<void()>& each);
bool question();  // a message box of the game is open
}
namespace vhlaunch {
namespace ui = vhlaunchui;
namespace files = vhlaunchfiles;
using files::Ini;
std::atomic<uint32_t> g_ticks{0};
std::atomic<bool> g_threadEnd{false};
std::atomic<bool> g_threadDone{false};  // the screen has gone, or it never came
std::atomic<bool> g_pagesDone{false};   // the pages have gone, only the loading page may still be there: the assistant writes nothing more
// handed from the thread to the fiber: the menu's look (-1: nothing to set)
std::atomic<int> g_applyLook{-1}, g_applyTheme{-1}, g_applyStyle{-1};
std::atomic<bool> g_applyPending{false};
const ULONGLONG g_loaded = GetTickCount64();
ULONGLONG since() { return GetTickCount64() - g_loaded; }

void say(const char* fmt, ...) {
    char text[420];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    logLine((std::string("launch screen: ") + text).c_str());
}
const char* nameOf(const char* screen) { return screen ? screen : "in game"; }

// ---- the screen's own file -------------------------------------------------------------------------------------
std::filesystem::path besideMenu(const wchar_t* name) {
    const auto dir = dataFolder();
    return dir.empty() ? std::filesystem::path{} : dir / name;
}
Ini readIni() { return files::readIni(besideMenu(L"VINCO_Launch.ini")); }
// Changes only the given keys, so the thread and the fiber never undo each other's keys.
bool changeIni(const Ini& changes) { return files::changeIni(besideMenu(L"VINCO_Launch.ini"), changes) != files::FAILED; }
int number(const Ini& ini, const char* key, int fallback, int lo, int hi) {
    const auto it = ini.find(key);
    if (it == ini.end() || it->second.empty()) return fallback;
    const int v = std::atoi(it->second.c_str());
    return v < lo || v > hi ? fallback : v;
}

// ---- the mods ---------------------------------------------------------------------------------------------------
std::vector<ui::ModInfo> findMods() { return files::findMods(besideMenu(L"VINCO_LuaMods.ini"), scriptsFolder()); }
files::Wrote writeMods(const std::vector<ui::ModInfo>& mods) { return files::writeMods(besideMenu(L"VINCO_LuaMods.ini"), mods); }

// ---- drawing ----------------------------------------------------------------------------------------------------
// Frames of our own thread, and input kept from the game meanwhile: the launch screen, the loading page and the page over the pause menu.
bool canDraw() { return vinco::has(&VincoHook::directBegin) && vinco::has(&VincoHook::directEnd) && vinco::has(&VincoHook::blockInputFor); }
// Each round of a screen keeps the input for as long as one call can. A round is over after some 30 ms, but one that has to wait (for a file
// on a busy disk, for its turn on a busy processor) must not let the player's keys through to the game's start menu. The way out gives them back.
constexpr uint32_t kHoldMs = 2000;
void holdInput() { blockGameInputFor(VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE, kHoldMs); }
int g_backTex = -1;  // the optional background picture beside the menu

float g_alpha = 1.f;  // of the whole picture, for its way out; only the thread that draws touches it
uint32_t faded(uint32_t rgba) { return g_alpha >= 1.f ? rgba : (rgba & 0xFFFFFF00u) | static_cast<uint32_t>((rgba & 0xFFu) * g_alpha); }
void cRect(float x, float y, float w, float h, uint32_t rgba) { vinco::draw::fill({x, y, w, h}, faded(rgba)); }
void cPoly(const float* xy, int count, uint32_t rgba) { vinco::draw::polygon(xy, count, faded(rgba)); }
void cText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) { vinco::draw::text(utf8, x, y, size, faded(rgba), align); }
void cImage(int which, float x, float y, float w, float h, float opacity) {
    if (which == 0 && g_backTex >= 0) vinco::draw::image(g_backTex, {x, y, w, h}, opacity * g_alpha);
}
void cBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    vinco::draw::polygonBlend(xy, count, faded(from), faded(to), x0, y0, x1, y1);
}
// The blend of two colours for a canvas, if the running hook has it; without it the pages draw their blends in bands.
auto blendFn() -> decltype(&cBlend) { return vinco::has(&VincoHook::polygonBlend) ? &cBlend : nullptr; }
// The window's width over its height, for the pages' fit (launch_look.h): they are laid out for 16:9 and keep their
// proportions on any other window. While another program is in front, what was known last.
float windowWide() {
    static float last = 16.f / 9.f;
    RECT r{};
    if (const HWND front = GetForegroundWindow(); front && gameInFront() && GetClientRect(front, &r) && r.right >= 320 && r.bottom >= 200)
        last = static_cast<float>(r.right) / static_cast<float>(r.bottom);
    return last;
}

std::atomic<ULONGLONG> g_clickAt{0};  // our own last click: the loading page must not take it for the player's
void sendClick() {
    g_clickAt = GetTickCount64();
    INPUT in[2] = {};
    in[0].type = in[1].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &in[0], sizeof(INPUT));
    Sleep(70);
    SendInput(1, &in[1], sizeof(INPUT));
    g_clickAt = GetTickCount64();
}

}  // namespace vhlaunch
#include "licence_gate.inc"  // the licence window: before the screen, and before the menu
namespace vhlaunch {
void screenLife() {
    if (!vhgs::ready()) return;  // not the known game build (or a test host): nothing to do
    // Before anything else: if the last run ended while the game was muted, its sound comes back now (launch_sound_win.h).
    vhsound::begin({[](const std::string& t) { logLine(t.c_str()); }, gameInFront, besideMenu(L"VINCO_Silent.txt")}, number(readIni(), "silent", 1, 0, 1) == 1);
    if (number(readIni(), "sharp", 0, 0, 2) == 1) overlaySetSharp(TRUE);  // from the first picture on (Settings > Sharp drawing on scaled displays)
    vhlicence::Asked licence;
    const auto starting = [] {
        const std::string now = nameOf(vhgs::readScreen());
        return now == "no player yet" || now == "front end";
    };
    if (!vhlicence::ask(starting, licence)) return;  // the menu goes, or its script has to ask
    std::error_code ec;
    const Ini ini = readIni();  // only now: the licence window can have changed the language
    const bool file = std::filesystem::exists(besideMenu(L"VINCO_NoLaunch.txt"), ec);
    const bool off = file || number(ini, "show", 1, 0, 1) == 0;
    std::string screen = nameOf(vhgs::readScreen());
    if (!canDraw() || off) {
        say("off at %llu ms: %s; game state \"%s\"", since(),
            file ? "VINCO_NoLaunch.txt" : off ? "switched off (Settings > Launch screen at start)" : "frames of our own are not in this version",
            screen.c_str());
        if (licence.over) vhlicence::window().clear();
        return;
    }
    if (screen != "no player yet" && screen != "front end") {
        say("not shown: the game state is already \"%s\" at %llu ms (plugins reloaded in game, or a licence that was read for long?)", screen.c_str(), since());
        if (licence.over) vhlicence::window().clear();
        return;
    }
    holdInput();  // from here on: what is loaded for the first picture may take a moment, and the licence window has let go

    ui::State s;
    std::map<std::string, std::string> dict;
    const auto loadDict = [&] {
        dict.clear();
        if (s.lang != ui::EN) {
            const auto path = besideMenu(L"lang") / (std::string(vhlang::kCode[s.lang]) + ".txt");
            const size_t n = vhlang::loadFile(path, dict);
            say("language %s: %zu texts%s", vhlang::kName[s.lang], n, n ? "" : " (lang file missing: English is shown)");
        }
        s.dict = &dict;
        vhlang::current() = s.lang;
    };
    {
        const auto it = ini.find("lang");
        const int lang = it == ini.end() ? -1 : vhlang::fromCode(it->second);
        s.lang = lang < 0 ? licence.language : lang;  // not chosen yet: the one Windows speaks is marked
        s.firstLang = lang < 0;
        s.setupDone = number(ini, "setup", 0, 0, 1) == 1;
        const auto seen = ini.find("seen");
        s.newVersion = s.setupDone && (seen == ini.end() || seen->second != vhcompat::kVersion);
        s.profile = number(ini, "profile", -1, -1, 3);
        s.calm = number(ini, "calm", 0, 0, 1) == 1;
        s.hud = vhiface::read(ini);  // the interface of an earlier setup; a file without it proposes "Standard"
        s.page = s.firstLang ? ui::LANG : ui::HOME;
        s.version = std::string(vhcompat::kVersion).substr(0, std::string(vhcompat::kVersion).rfind('.'));
        // the menu's look as it is saved (VINCO_Theme.ini), for the assistant's settings page
        std::ifstream in(besideMenu(L"VINCO_Theme.ini"));
        std::string line;
        while (in && std::getline(in, line)) {
            if (line.rfind("theme=", 0) == 0 && line.size() > 6 && line[6] >= '0' && line[6] <= '2') s.theme = line[6] - '0';
            if (line.rfind("style=", 0) == 0) s.style = line == "style=1" ? 1 : 0;
            if (line.rfind("look=", 0) == 0) s.look = line == "look=1" ? 1 : 0;
        }
    }
    loadDict();
    s.mods = findMods();
    const std::string unread = files::beginInterface(s, dataFolder(), scriptsFolder());
    if (!unread.empty()) say("%s is in use by another program: the setup does not know your interface", unread.c_str());
    say("setup interface: %s, %d displays, %d put by hand", s.hudNow.there ? "begins with the one there is" : "a new player's, proposed", ui::hudCount(s.hud.choice), ui::hudMovedCount(s));
    for (const char* name : {"VINCO_Launch.png", "VINCO_Launch.jpg"})  // a picture of the player's own, if one lies beside the menu
        if (g_backTex < 0 && std::filesystem::exists(dataFolder() / name, ec)) g_backTex = createTexture(name);
    const ui::Canvas canvas{cRect, cPoly, cText, cImage, g_backTex >= 0, nullptr, blendFn()};
    s.motion = true;  // pages glide in (launch_look.h); the calm start screen keeps everything still

    const ULONGLONG shownAt = GetTickCount64();
    const int keys[] = {VK_LBUTTON, VK_RETURN, VK_ESCAPE, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_SPACE};
    bool was[8], frontBefore = false;
    for (int i = 0; i < 8; ++i) was[i] = keyDownRaw(keys[i]);
    say("shown at %llu ms, game state \"%s\", page %s, %zu mods, setup %s, background %s", since(), screen.c_str(),
        s.page == ui::LANG ? "language" : "home", s.mods.size(), s.setupDone ? "done before" : "not done yet",
        s.calm ? "plain (calm start screen)" : g_backTex >= 0 ? "the picture beside the menu" : "drawn");
    const auto readState = [&](const char* when) {
        const std::string now = nameOf(vhgs::readScreen());
        if (now == screen) return;
        say("%s, %llu ms: game state \"%s\" (was \"%s\"), script ticks %u", when, since(), now.c_str(), screen.c_str(), g_ticks.load());
        screen = now;
    };
    // The language and the switch for this screen are written at once; the rest only when the assistant is finished.
    bool justMenu = false;  // "Just the menu": the interface is left as it is
    const auto savePrefs = [&](bool whole) {
        Ini c{{"lang", vhlang::kCode[s.lang]}, {"show", s.show ? "1" : "0"}};
        if (whole) {
            c["calm"] = s.calm ? "1" : "0";
            c["setup"] = "1", c["seen"] = vhcompat::kVersion, c["profile"] = std::to_string(s.profile);
            c["look"] = std::to_string(s.look), c["theme"] = std::to_string(s.theme), c["style"] = std::to_string(s.style), c["apply"] = "1";
            // the interface (interface_file.h): the menu takes it over once, when hud_apply is not hud_applied
            if (!justMenu)
                for (const auto& [key, value] : ui::hudToWrite(s, vhiface::count(readIni(), "hud_apply"))) c[key] = value;
        }
        const bool ok = changeIni(c);
        if (!ok) say("VINCO_Launch.ini could NOT be written (%s)", whole ? "the setup" : "language and the switch for this screen");
        return ok;
    };
    // True when everything that could be written was written. The page shows what went wrong (s.saveFailed, s.modsLate).
    const auto saveSetup = [&] {
        const bool early = g_ticks.load() == 0;  // the menu has not read the mods' file yet
        const files::Wrote mods = early ? writeMods(s.mods) : files::UNCHANGED;
        const bool same = ui::hudAsItIs(s);
        const bool prefs = savePrefs(true);
        const bool ok = prefs && mods != files::FAILED;
        s.saveFailed = !ok, s.modsLate = !early;
        if (ok) g_applyLook = s.look, g_applyTheme = s.theme, g_applyStyle = s.style, g_applyPending = true;
        else s.saved = false;
        if (prefs && !justMenu && !same) ui::hudWritten(s);
        if (justMenu || same) say("setup interface: left as it is (%s)", justMenu ? "just the menu" : "nothing about it was changed");
        else say("setup interface: set %s, %d displays, %d put by hand, bundle parts \"%s\"", vhiface::written(s.hud)["hud_set"].c_str(),
            ui::hudCount(s.hud.choice), ui::hudMovedCount(s), vhiface::bundleParts(s.hud.choice).c_str());
        say("setup %s: profile %d, %d of %zu mods on, look %d, colours %d, size %d; mods file %s, own file %s", ok ? "saved" : "NOT saved",
            s.profile, ui::modsOn(s), s.mods.size(), s.look, s.theme, s.style,
            !early ? "left alone (the menu already runs)" : mods == files::WRITTEN ? "written" : mods == files::UNCHANGED ? "as it was" : "NOT written",
            prefs ? "written" : "NOT written");
        return ok;
    };
    // release-test: nobody is at the keyboard (release_auto.inc), so nothing is asked and the clicks go on for longer.
    const bool autoRun = vhlicence::testStart();
    const char* how = autoRun ? "the release test" : nullptr;
    while (!g_threadEnd && !how) {
        vhsound::said(vhquiet::LAUNCH);  // the game's menu music stays silent as long as this comes round
        readState("shown");
        overlaySetMouseMode(true);  // again each round: the overlay drops the wish whenever the game loses the focus
        ui::Input in;
        in.mouse = overlayMousePosition(&in.mx, &in.my);
        bool down[8], edge[8];
        // Only while the game is in front (2026-12-22): Enter or a click in another window counted here as well, and the
        // click that brings the game back to the front is no click on a button yet.
        const bool front = gameInFront();
        for (int i = 0; i < 8; ++i) down[i] = keyDownRaw(keys[i]), edge[i] = front && frontBefore && down[i] && !was[i], was[i] = down[i];
        frontBefore = front;
        in.held = front && down[0];
        in.click = edge[0], in.enter = edge[1], in.esc = edge[2], in.left = edge[3], in.right = edge[4], in.up = edge[5], in.down = edge[6],
        in.space = edge[7];
        if (screen != "no player yet" && screen != "front end") {
            how = "the game going on by itself";
            break;
        }
        s.t = (GetTickCount64() - shownAt) / 1000.f;
        s.wide = windowWide();
        holdInput();
        const int pageBefore = s.page;
        overlayDirectBegin();
        const ui::Action act = ui::frame(canvas, s, in);
        overlayDirectEnd();
        if (s.page != pageBefore) say("page %d -> %d at %llu ms", pageBefore, s.page, since());
        switch (act) {
            case ui::LANG_CHANGED:
                loadDict();
                savePrefs(false);
                break;
            case ui::PREFS: savePrefs(false); break;
            case ui::SAVE: justMenu = false, saveSetup(); break;
            case ui::SKIP:
                justMenu = true;
                if (saveSetup()) how = "Start";
                else s.setupDone = false;  // stays on the home page with the note: the game is not started on half a setup
                break;
            case ui::START: how = "Start"; break;
            case ui::CLOSE: how = "Esc"; break;
            default: break;
        }
        Sleep(ui::moving(s) ? 12 : 33);  // a page on its way in gets more frames for its fifth of a second
    }
    say("left by %s at %llu ms after %llu s on screen, game state \"%s\", script ticks %u", how ? how : "the plugin's unload", since(),
        (GetTickCount64() - shownAt) / 1000, screen.c_str(), g_ticks.load());
    g_pagesDone = true;  // the menu takes the interface over with the first rows it puts back: you see it from the first picture on
    const bool handOver = how && (autoRun || !strcmp(how, "Start"));
    vhsound::said(handOver ? vhquiet::COVER : vhquiet::NONE);
    overlaySetMouseMode(false);
    const ULONGLONG leftAt = GetTickCount64();
    // The key or click that ended it is still down: the game gets nothing until it is up, or it would take it for its own
    // (Esc is its pause menu). Two seconds at most. True while it still waits.
    bool holds = true;
    const auto letGo = [&] {
        if (!holds) return false;
        holds = GetTickCount64() - leftAt < 2000 && !g_threadEnd && gameInFront() && std::any_of(std::begin(keys), std::end(keys), [](int vk) { return keyDownRaw(vk); });
        blockGameInputFor(holds ? VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE : 0u, holds ? 200 : 0);
        return holds;
    };
    int clicks = 0;
    bool awayTold = false;
    ULONGLONG nextClick = leftAt + 400;  // the keys are up and the overlay lets the mouse through again by then
    s.page = ui::COVER;
    // The cover stays until you stand in the game (esc_menu.inc); the game has its input back and gets "start" as a click,
    // again every 3 s while it has not gone on (the first test: 4 clicks, about 11 s of loading, nothing else happened).
    bool askedBefore = vhesc::question();  // said to be open before the first click: whether the start screen counts as one is not known
    const auto handing = [&] {
        readState("handing over");
        if (letGo()) return;
        const bool waiting = screen == "no player yet" || screen == "front end";
        // SendInput clicks whatever window is under the mouse: never while another one is in front.
        const bool front = gameInFront();
        const bool asks = vhesc::question();
        askedBefore = askedBefore && asks;
        if (asks && (!askedBefore || (!autoRun && GetTickCount64() - leftAt > 12000))) return;  // a message of the game: no click of ours answers it
        if (waiting && !front && !awayTold) awayTold = true, say("handing over: another window is in front, the click waits");
        if (waiting && front && clicks < (autoRun ? 120 : 10) && GetTickCount64() >= nextClick && !keyDownRaw(VK_RETURN) && !keyDownRaw(VK_LBUTTON)) {
            sendClick();
            ++clicks;
            nextClick = GetTickCount64() + 3000;
            say("handing over: click %d sent at %llu ms (%llu ms after leaving), game state \"%s\"", clicks, since(), GetTickCount64() - leftAt,
                screen.c_str());
        }
    };
    if (handOver) vhesc::startCover(canvas, s, autoRun, handing);
    overlayDirectBegin();
    overlayDirectEnd();  // an empty frame takes the screen away
    say("screen gone at %llu ms (%llu ms after leaving), game state \"%s\", %d click(s) handed over", since(), GetTickCount64() - leftAt,
        screen.c_str(), clicks);
    while (letGo()) Sleep(16);
}
// The thread holds the module itself: when the menu goes and it needs longer than stop() waits, its code is still there.
DWORD WINAPI screenThread(LPVOID) {
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&screenThread), &self);
    try {
        screenLife();
    } catch (const std::exception& e) {  // the game goes on without the screen, and has its keys and its mouse
        say("stopped: %s", e.what());
        if (canDraw()) overlayDirectBegin(), overlayDirectEnd(), blockGameInputFor(0, 0);
        overlaySetMouseMode(false);
    }
    vhsound::said(vhquiet::NONE);
    if (!vhlicence::g_open) vhlicence::g_threadAsks = false;  // nobody is left here to ask for the licence: the menu's script does
    g_threadDone = true;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
std::atomic<bool> g_started{false};
void start() {  // from vincoStart, once: nothing before it may use the hook
    if (g_started.exchange(true)) return;
    if (const HANDLE t = CreateThread(nullptr, 0, screenThread, nullptr, 0, nullptr)) CloseHandle(t);
    else vhlicence::g_threadAsks = false, g_threadDone = true, say("not shown: Windows gave no thread (error %lu)", GetLastError());
}
void stop() {  // from vincoStop: away with the screen, and with the way our texts go through the languages
    g_threadEnd = true;
    for (int i = 0; i < 300 && g_started && !g_threadDone; ++i) Sleep(10);
    overlaySetTextFilter(nullptr);
}

// ---- the script fiber's part ------------------------------------------------------------------------------------
// The menu's languages: the tables are loaded once, and every text the plugin draws passes vhlang::tr on its way to
// the screen (overlaySetTextFilter), but those that are in the player's language already (vhlang::Shown, AsItIs).

int g_langRow = 0;
bool g_showRow = true;
// Sharp drawing (overlaySetSharp): kept in VINCO_Launch.ini as sharp=0|1|2, off by default. 2 (2026-12-22):
// only while the menu is closed. The widgets are small, so real pixels cost next to nothing there, and the menu itself
// stays as light as before; the overlay window is made anew when the menu opens and closes.
int g_sharpRow = 0;
void sharpTick() {  // every tick: only does something when the menu opened or closed, or the row changed
    static int now = -1;
    const int want = g_sharpRow == 1 || (g_sharpRow == 2 && !g_open) ? 1 : 0;
    if (want == now) return;
    if (now >= 0 || want) overlaySetSharp(want);
    now = want;
}
// Switches and choices kept by themselves (2026-12-21, reported: a choice was gone after the restart, and an old
// VINCO_Settings.ini put older values back at every start). The same rows as "Save current settings", written to the
// same file a few seconds after the last change. Looked at about once a second; never before the start's restore is done.
bool g_keepRow = true;
bool g_keepKnown = false;  // the row says what VINCO_Launch.ini says, or what you set
bool ownRow(const MenuRow& item) {  // its value stands in VINCO_Launch.ini
    return item.onOff.at ? item.onOff.at == &g_showRow || item.onOff.at == &g_keepRow : item.oneOf.at && (item.oneOf.at == &g_langRow || item.oneOf.at == &g_sharpRow);
}
void keepWhatIsDue() {  // asks the game nothing: a reload needs it when no native works any more
    if (!g_keepRow || g_restorePending) return;
#if VINCO_RELEASE_TEST
    if (vhrt::running()) return;  // release-test: what the test switches is not yours
#endif
    const ULONGLONG now = GetTickCount64();
    if (!g_keepClock.due(settingsNumber(), now)) return;
    if (!g_keepKnown) {  // another program held the file that says whether you want this at all
        std::string text;
        if (filecore::readWhole(besideMenu(L"VINCO_Launch.ini"), text) == filecore::Read::held) return;
        g_keepRow = number(readIni(), "keep", 1, 0, 1) == 1, g_keepKnown = true;
        if (!g_keepRow) return;
    }
    size_t rows = 0;
    // Not written while the file is held, nor when somebody else has just written it: tickSettingsWatch reads it first.
    const bool written = writeSettings(rows);
    const bool news = g_keepClock.wrote(written, now) || written;
    static int logs = 0;
    if (!news || logs++ >= 40) return;
    logLine(written ? ("VINCO: settings kept by themselves: " + std::to_string(rows) + " switches and choices written to VINCO_Settings.ini").c_str()
                    : "VINCO: settings: VINCO_Settings.ini cannot be written over just now, so your last changes wait");
}
void tickKeep(uint32_t n) {
    if (n % 30 == 0 && me().valid()) keepWhatIsDue();
}
// The game or this menu is about to end: what you have changed goes to the writer now. Only where the rows may be read: in the script, or
// when it runs no more.
void keepAtTheEnd() {
    g_keepClock.hurry();
    keepWhatIsDue();
}
void setLanguage(int lang) {
    vhlang::current() = lang;
    changeIni({{"lang", vhlang::kCode[lang]}});
    notify(std::string("Language: ") + vhlang::kName[lang] + (lang != vhlang::EN && !vhlang::entries(lang) ? " - its lang file is missing, texts stay English" : ""));
}
void writeMissingTexts() {
    const bool ok = files::writeSoon(besideMenu(L"VINCO_Untranslated.txt"), vhlang::missingList());
    notify(ok ? "Untranslated texts written to VINCO_Untranslated.txt beside the menu" : "Could not write VINCO_Untranslated.txt");
}
// The rows live in Settings, right under "Menu look". They are put there from here, so menu.cpp stays as it is.
void addSettingsRows() {
    auto& rows = g_book.sheets[SETTINGS_P].rows;
    size_t at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].caption == "Language") return;  // already there
        if (rows[i].caption == "Menu look") at = i + 1;
    }
    if (at > rows.size()) return;
    g_langRow = vhlang::current().load();
    std::vector<MenuRow> add;
    add.push_back(oneOf("Language", &g_langRow, {vhlang::kName[0], vhlang::kName[1], vhlang::kName[2]}, [](int v) { setLanguage(v); }).explain(
                            "The menu's language. Switches at once. Texts without a translation yet stay English; the tables are "
                            "lang/de.txt and lang/es.txt beside the menu, and anybody can add to them. Search still looks for the "
                            "English words. Kept in VINCO_Launch.ini."));
    add.push_back(onOff("Launch screen at start", &g_showRow, [](bool on) {
                                changeIni({{"show", on ? "1" : "0"}});
                                notify(on ? "The launch screen shows at the next start of the game" : "The launch screen stays away from the next start on");
                            }).explain(
                            "The screen over the game's start screen: Start, the language and the setup assistant. It can only show "
                            "when the game starts, so this switch works from the next start on. Kept in VINCO_Launch.ini."));
    add.push_back(oneOf("Sharp drawing on scaled displays", &g_sharpRow, {"Off", "On", "Only the widgets"}, [](int i) {
                                changeIni({{"sharp", std::to_string(i)}});
                                notify(i == 1 ? "Sharp drawing on: the menu is drawn in the screen's real pixels"
                                              : i == 2 ? "Sharp drawing for the widgets: real pixels while the menu is closed" : "Sharp drawing off");
                            }).explain(
                            "For screens with a Windows scale above 100 % (a 4K TV at 225 %, for example), where the menu, its "
                            "pictures and the 3D preview look soft: the menu is then drawn in the screen's real pixels instead of "
                            "being stretched by Windows. Switches at once. A full repaint costs more that way, which the menu makes "
                            "up for by only painting what changed. Only the widgets: sharp while the menu is closed, the menu itself as "
                            "light as before. If anything looks out of place, switch it off again (or set "
                            "sharp=0 in VINCO_Launch.ini)."));
    add.push_back(onOff("Keep switches and choices by themselves", &g_keepRow, [](bool on) {
                                changeIni({{"keep", on ? "1" : "0"}});
                                g_keepKnown = true;
                                g_keepClock = {};
                                if (on) g_keepClock.owe();  // also what you changed while it was off
                                notify(on ? "Switches and choices are kept by themselves from now on (VINCO_Settings.ini)"
                                          : "Switches and choices are only kept with Save current settings now");
                            }).explain(
                            "ON: a few seconds after you change a switch or a choice, all of them are written to "
                            "VINCO_Settings.ini, the same file and the same rows as Save current settings, and put back at the "
                            "next start. OFF: nothing is written until you press Save current settings. Rows that can change the "
                            "save are never kept. Kept in VINCO_Launch.ini (keep=0|1)."));
    add.push_back(buttonFor("Run the setup assistant at the next start", [] {
                                const bool ok = changeIni({{"setup", "0"}, {"show", "1"}});
                                g_showRow = true;
                                notify(ok ? "The setup assistant opens at the next start of the game" : "Could not write VINCO_Launch.ini");
                            }).explain(
                            "Opens the assistant again at the next start: kind of game, proposed mods, how they work, the menu's look."));
    add.push_back(buttonFor("Write the list of untranslated texts", [] { writeMissingTexts(); }).explain(
                            "For translators: writes every text that was shown without a translation in this session to "
                            "VINCO_Untranslated.txt beside the menu, ready to be filled in and added to a lang file."));
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), add.begin(), add.end());
}

void tick() {
    const uint32_t n = ++g_ticks;
    if (n == 1) {
        const Ini ini = files::readIni(besideMenu(L"VINCO_Launch.ini"), &g_keepKnown);
        const auto it = ini.find("lang");
        const int lang = it == ini.end() ? -1 : vhlang::fromCode(it->second);
        if (lang >= 0) vhlang::current() = lang;
        g_showRow = number(ini, "show", 1, 0, 1) == 1;
        g_sharpRow = number(ini, "sharp", 0, 0, 2);
        g_keepRow = number(ini, "keep", 1, 0, 1) == 1;
        vhlang::load(dataFolder());
        overlaySetTextFilter(&vhlang::screenText);
        logLine(("launch screen: language " + std::string(vhlang::kName[vhlang::current().load()]) + ", " + std::to_string(vhlang::entries(vhlang::DE)) +
                 " German and " + std::to_string(vhlang::entries(vhlang::ES)) + " Spanish texts loaded")
                    .c_str());
        // a setup that was saved while the menu did not run yet (or in an earlier start that ended before the game)
        if (!g_applyPending && number(ini, "apply", 0, 0, 1) == 1) {
            g_applyLook = number(ini, "look", -1, 0, 1), g_applyTheme = number(ini, "theme", -1, 0, 2), g_applyStyle = number(ini, "style", -1, 0, 1);
            g_applyPending = true;
        }
    }
    if (n % 120 == 1) addSettingsRows();  // again now and then: the pages may have been built anew
    tickKeep(n);
    sharpTick();
    vhgs::hudTick(n);  // hud_widgets.inc: the rows of the money, compass and rear-view widgets, the reversing camera
    if (g_langRow != vhlang::current().load() && n % 30 == 0) g_langRow = vhlang::current().load();
    if (g_applyPending.exchange(false)) {
        const ByYourHand hand;  // what you chose in the assistant counts more than the settings from before
        const int look = g_applyLook.load(), theme = g_applyTheme.load(), style = g_applyStyle.load();
        if (look >= 0) vhtheme::look() = look ? vhtheme::STUDIO : vhtheme::CLASSIC;
        if (theme >= 0 && theme < vhtheme::kModeCount) vhtheme::mode() = theme;
        if (style >= 0) g_panelStyle = style;
        saveTheme();
        applyPanelStyle();
        changeIni({{"apply", "0"}});
        say("the assistant's menu settings are set: look %d, colours %d, size %d", look, theme, style);
    }
}
}  // namespace vhlaunch
