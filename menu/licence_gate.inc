// The licence window over the game (pages, answers and rules: licence_gate.h). Pulled in by launch_screen.inc, whose drawing
// and files it uses.
//   The launch screen's thread asks before it does anything else of its own: at the first start and after a changed licence
//   the window comes by itself over the game's start screen, later only with a key that opens the menu (F4 or the player's
//   second one, B at first), wherever the game is. The thread stays
//   for as long as there is no yes.
//   The menu's script waits in waitUntilOpen() before it builds anything. So without a yes there is no page, no widget, no
//   mod, no change to the game and none of our files is touched but VINCO_Licence.ini.
//   A start of the automatic tests is never held up, and it leaves no answer behind.
// If the thread cannot do it (no frames of its own, or it broke off), the script shows the window itself, with the same keys.
// VINCO_Licence.ini   answer=accepted or refused, licence, version, date. Delete it to be asked again.
// The name of a key comes from util/windows_help.h, which whoever pulls this file in has to include before.
// Untested in the game when written (2026-12-23).
#include "licence_gate.h"

namespace vhlicence {
std::atomic<bool> g_open{false};         // the menu and the mods may run
std::atomic<bool> g_threadAsks{true};    // false: the thread is out of it, and the script asks
std::atomic<bool> g_scriptWaits{false};  // the game's scripts run and the menu's script stands in waitUntilOpen()

// Is this a start of the automatic tests? The same file as in launch_screen.inc; it goes only once the test has begun.
bool testStart() {
#if VINCO_RELEASE_TEST
    std::error_code ec;
    return std::filesystem::exists(vhlaunch::besideMenu(L"VINCO_ReleaseTest.txt"), ec);
#else
    return false;
#endif
}

// Nobody is at the keyboard: a test in the game, or the page renderer (tests/pagerender_hook.cpp), which runs the real menu
// without a game and sets VINCO_TEST_RUN in its own process. Then nothing is asked, and no answer is written.
bool nobodyThere() { return testStart() || GetEnvironmentVariableW(L"VINCO_TEST_RUN", nullptr, 0) != 0; }

void logTo(const char* fmt, ...) {
    char text[420];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    logLine((std::string("licence: ") + text).c_str());
}

// Runs the window, one round after the other, on one thread at a time.
class Window {
public:
    // DIRECT: with frames of the thread's own, else as part of the script's frame.
    void begin(bool atStart, bool direct) {
        direct_ = direct;
        const auto ini = vhlaunch::readIni();
        const auto it = ini.find("lang");
        const int lang = it == ini.end() ? -1 : vhlang::fromCode(it->second);
        s_.lang = lang < 0 ? languageOf(GetUserDefaultUILanguage()) : lang;
        s_.calm = vhlaunch::number(ini, "calm", 0, 0, 1) == 1;
        s_.version = std::string(vhcompat::kVersion).substr(0, std::string(vhcompat::kVersion).rfind('.'));
        const Kept kept = fromIni(vhlaunchfiles::readIni(vhlaunch::besideMenu(L"VINCO_Licence.ini")));
        gate_.begin(kept, nobodyThere(), atStart);
        key2_ = secondMenuKey(vhlaunchfiles::readIni(vhlaunch::besideMenu(L"VINCO_Keys.ini")));
        for (size_t i = 0; i < kKeys; ++i) was_[i] = isDown(i);
        logTo("%s %s: %s %s", kName, kVersion, gate_.why(), kept.date.c_str());
        if (gate_.open()) return;
        readTexts();
        if (gate_.window()) show();
    }
    void round(bool atStart) {
        const ULONGLONG now = GetTickCount64();
        const bool front = gameInFront();
        bool down[kKeys], edge[kKeys];
        for (size_t i = 0; i < kKeys; ++i) {
            down[i] = isDown(i);
            edge[i] = front && frontBefore_ && down[i] && !was_[i];  // the click that brings the game to the front is none of ours
            if (edge[i]) next_[i] = now + 350;
            else if (down[i] && was_[i] && front && now >= next_[i] && i >= kRepeats && v_.page == TEXT) edge[i] = true, next_[i] = now + 60;  // held: on through the text
            was_[i] = down[i];
        }
        frontBefore_ = front;
        const bool was = gate_.window();
        gate_.round(atStart, menuKey(edge));
        if (gate_.window() != was) gate_.window() ? show() : hide();
        if (!gate_.window()) return letGo(down, now), tellOnce();

        overlaySetMouseMode(true);  // again each round: the overlay drops the wish whenever the game loses the focus
        Input in;
        in.mouse = overlayMousePosition(&in.mx, &in.my);
        in.click = edge[M_CLICK], in.held = down[M_CLICK] && front, in.enter = edge[M_ENTER], in.space = edge[M_SPACE], in.esc = edge[M_ESC], in.left = edge[M_LEFT], in.right = edge[M_RIGHT];
        in.up = edge[M_UP], in.down = edge[M_DOWN], in.pageUp = edge[M_PAGEUP], in.pageDown = edge[M_PAGEDOWN], in.home = edge[M_HOME], in.end = edge[M_END];
        wheel_ += overlayTakeMouseWheel();
        if (!front) wheel_ = 0;
        in.wheel = wheel_ / WHEEL_DELTA, wheel_ -= in.wheel * WHEEL_DELTA;
        s_.t = (now - shownAt_) / 1000.f;
        block(vhlaunch::kHoldMs);
        const ui::Canvas canvas{vhlaunch::cRect, vhlaunch::cPoly, vhlaunch::cText, vhlaunch::cImage, false, nullptr, vhlaunch::blendFn()};
        if (direct_) overlayDirectBegin();
        const Act act = frame(canvas, s_, v_, in);
        if (direct_) overlayDirectEnd();
        if (act == LANGUAGE) picked_ = true, readTexts();
        if (act == ACCEPT || act == REFUSE) keep(act == ACCEPT);
        if (act == ACCEPT || act == REFUSE || act == CLOSE) {
            gate_.given(act);
            if (gate_.open()) letGoBy_ = GetTickCount64() + 2000;
            else hide();
        }
    }
    bool open() const { return gate_.open() && !letGoBy_; }  // the key of the yes is up again, too
    bool up() const { return gate_.window(); }
    int language() const { return s_.lang; }
    bool asked() const { return shownAt_ != 0; }
    // Takes the picture away and gives the game its input back. Harmless when nothing is there.
    void clear() {
        block(0);
        picture();
    }

private:
    enum { M_CLICK, M_ENTER, M_SPACE, M_ESC, M_LEFT, M_RIGHT, M_KEY, M_KEY2, M_HOME, M_END, kRepeats, M_UP = kRepeats, M_DOWN, M_PAGEUP, M_PAGEDOWN, kKeys };
    static constexpr int kKey[kKeys] = {VK_LBUTTON, VK_RETURN, VK_SPACE, VK_ESCAPE, VK_LEFT, VK_RIGHT, VK_F4, 0, VK_HOME, VK_END, VK_UP, VK_DOWN, VK_PRIOR, VK_NEXT};
    bool isDown(size_t i) const { return i == M_KEY2 ? key2_ && keyDownRaw(key2_) : keyDownRaw(kKey[i]); }
    // Was one of the two keys pressed that open the menu? A second key that the window itself uses (Space, Home) only shows it:
    // while it is up the key keeps its meaning there, or choosing a button would close the window.
    bool menuKey(const bool (&edge)[kKeys]) const {
        const bool own = gate_.window() && std::count(std::begin(kKey), std::end(kKey), key2_);
        return (edge[M_KEY] && !keyDownRaw(VK_MENU)) || (edge[M_KEY2] && !own);  // Alt+F4 is meant for Windows
    }
    std::string keys() const { return "F4" + (key2_ ? " / " + winhelp::vkName(key2_) : std::string()); }
    void block(uint32_t ms) {
        if (vinco::has(&VincoHook::blockInputFor)) blockGameInputFor(ms ? VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE : 0u, ms);
    }
    void picture() {  // ... goes, and the pointer with it
        overlaySetMouseMode(false);
        if (direct_) overlayDirectBegin(), overlayDirectEnd();
    }
    // The key or click of the answer is still down when the window goes: the game gets nothing until it is up, or it would
    // take it for its own (a click is a shot). Two seconds at most.
    void letGo(const bool (&down)[kKeys], ULONGLONG now) {
        if (!letGoBy_) return;
        if (now < letGoBy_ && gameInFront() && std::any_of(std::begin(down), std::end(down), [](bool d) { return d; })) return block(200);
        letGoBy_ = 0;
        if (!gate_.open()) block(0);  // after a yes whoever comes next gives the input back: the launch screen when it goes, or clear()
    }
    void readTexts() {
        dict_.clear();
        if (s_.lang != ui::EN) vhlang::loadFile(vhlaunch::besideMenu(L"lang") / (std::string(vhlang::kCode[s_.lang]) + ".txt"), dict_);
        s_.dict = &dict_;
    }
    void show() {
        v_ = View{}, v_.changed = gate_.changed(), v_.keys = keys();
        shownAt_ = GetTickCount64(), letGoBy_ = 0, wheel_ = 0;
        overlayTakeMouseWheel();  // what was turned before was not meant for the window
        logTo("the window is up (%s) at %llu ms", gate_.why(), vhlaunch::since());
    }
    void hide() {
        picture();
        letGoBy_ = GetTickCount64() + 2000, block(200);
        told_ = false;
        logTo("the window went at %llu ms: %s; the menu and the mods stay off", vhlaunch::since(), gate_.why());
    }
    // Once the game's scripts run (a message over the start screen would only repeat the window), and again after each time
    // the window was closed.
    void tellOnce() {
        if (told_ || gate_.open() || !g_scriptWaits) return;  // open: the yes is given, only its key is still down
        told_ = true;
        showNotification(withKeys(ui::T(s_, kOff), keys()).c_str());
    }
    void keep(bool accepted) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        char date[16];
        snprintf(date, sizeof(date), "%04u-%02u-%02u", t.wYear, t.wMonth, t.wDay);
        const bool ok = vhlaunchfiles::writeSoon(vhlaunch::besideMenu(L"VINCO_Licence.ini"), toFile(accepted, date));  // the window goes on meanwhile
        logTo("%s %s %s at %llu ms, VINCO_Licence.ini %s", kName, kVersion, accepted ? "accepted" : "not accepted", vhlaunch::since(), ok ? "written" : "NOT written");
        if (!accepted) return;
        if (!ok) showNotification(ui::T(s_, kNotKept));  // the yes counts for this start all the same
        if (picked_) vhlaunch::changeIni({{"lang", vhlang::kCode[s_.lang]}});  // chosen here: not asked for a second time
    }

    Gate gate_;
    ui::State s_;
    View v_;
    std::map<std::string, std::string> dict_;
    bool direct_ = false, frontBefore_ = false, told_ = false, picked_ = false;
    bool was_[kKeys] = {};
    ULONGLONG next_[kKeys] = {}, shownAt_ = 0, letGoBy_ = 0;
    int wheel_ = 0;
    int key2_ = 'B';  // the player's second key for the menu, 0: none
};

struct Asked {
    bool over = false;     // the window is the picture on the screen: whoever draws nothing over it takes it away with clear()
    int language = ui::EN;  // in which it was read
};
Window& window() {
    static Window w;
    return w;
}
// The launch screen's thread, before everything else of the screen. AT_START: does the game still show its start screen?
// Comes back when the menu may run, or with false when the plugin goes or the thread cannot ask (then the script does).
bool ask(const std::function<bool()>& atStart, Asked& out) {
    Window& w = window();
    const bool canDraw = vhlaunch::canDraw();
    try {
        w.begin(atStart(), canDraw);
        while (!w.open() && canDraw && !vhlaunch::g_threadEnd) {
            w.round(atStart());
            Sleep(w.up() ? 16 : 25);  // 25: a quick press of F4 is not missed
        }
    } catch (const std::exception& e) {
        logTo("the window broke off: %s", e.what());
    }
    out.over = w.up() || (w.open() && w.asked()), out.language = w.language();
    if (w.open()) return g_open = true;
    w.clear();
    g_threadAsks = false;
    return false;
}
// The menu's script, before it builds anything. Comes back when the menu may run.
void waitUntilOpen() {
    if (!g_open && nobodyThere()) g_open = true;  // at once, whatever the thread is doing: such a run counts its frames
    if (g_open) return;
    const ULONGLONG from = GetTickCount64();
    bool said = false;
    std::unique_ptr<Window> own;  // only when the thread cannot ask
    while (!g_open) {
        g_scriptWaits = true;
        if (!g_threadAsks) {
            if (!own) own = std::make_unique<Window>(), own->begin(false, false);
            if (!own->open()) own->round(false);
            if (own->open()) own->clear(), g_open = true;
        }
        if (!said && GetTickCount64() - from > 1500) said = true, logLine("VINCO: the menu waits for the licence");
        WAIT(0);
    }
    g_scriptWaits = false;
    // What was pressed meanwhile was meant for the game or for the window. onKey keeps presses in three places from the start on.
    for (auto& p : g_pressed) InterlockedExchange(&p, 0);  // the menu's own keys
    vhkeys::forget();                                      // the row keys
    luaForgetKeys();                                       // the hotkeys of the mods
    if (said) logLine("VINCO: the menu may start");
}
}  // namespace vhlicence
