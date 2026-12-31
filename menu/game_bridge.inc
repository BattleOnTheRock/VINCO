// The game's own menu, seen from ours (2026-12-22): holds off the idle camera, reads and changes the settings of the game, leads
// to its pause menu and its map, and lists the saves. The interface is game_bridge.h; what is known of the game's memory, and how
// it is checked, stands in game_bridge_core.h and is tested without the game. In testing.
//   idle camera  one byte of the game's tunables, asked by the game every frame: 0 while the row is on, its old value afterwards
//   settings     written where the game's settings page writes them, and handed over as that page does when it is left; the game
//                applies and saves them itself. We never write a file of the game
//   tips         View > Tips of the game holds the setting "Tips" at off while you play (menu/tips.inc says when), without telling the game:
//                its file keeps your own value, and the setting has it again on every page of the game, in a mission and when the menu goes
//   pages        the game's own keys, from the layer's key file, by a thread of ours that calls no native: no call of the game that
//                opens a page is known, and the script may stand still under a page. Only while the game is in front
//   saves        read only. Nothing in here saves, loads or deletes a save
// All of it belongs to the script fiber, only the key thread is its own. Included by menu.cpp after game_state.inc.
#pragma once
#include "game_bridge_core.h"

namespace vhgame {
struct Rd { template <class T> bool operator()(uint64_t at, T& out) const { return vhgs::rd(at, out); } };
struct Wr {  // data of the game that is writable as it is: no page protection is touched
    template <class T> bool operator()(uint64_t at, T v) const {
        DWORD code = 0;
        __try {
            *reinterpret_cast<volatile T*>(at) = v;
            return true;
        } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
            if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
            return false;
        }
    }
};
void logMenu(const std::string& s) { logLine(("VINCO: game menu: " + s).c_str()); }
bool no(std::string* why, const std::string& s) {
    if (why) *why = s;
    return false;
}

// ---- the idle camera ------------------------------------------------------------------------------------------------------
bool g_noIdle = false;  // the row
int g_idleTest = -1;    // the release test: 0 may start, 1 held off, whatever the row says; -1 the row
vhbridge::Idle g_idle;
bool idleReady() {
    static int state = 0;
    if (!state && vhgs::ready()) {
        state = vhbridge::idleKnown(vhgs::at(0), Rd{}) ? 1 : -1;
        if (state < 0) logMenu("the idle camera cannot be held off: the code that starts it differs in this game");
    }
    return state == 1;
}
void idleStep() {
    if (!idleReady()) return;
    const bool hold = g_idleTest >= 0 ? g_idleTest == 1 : g_noIdle;
    const int writes = g_idle.writes;
    static int logs = 0;
    g_idle.step(vhgs::at(0), hold, Rd{}, Wr{});
    if (g_idle.writes != writes && logs < 40) ++logs, logMenu(g_idle.ours ? "the idle camera is held off" : "the idle camera may start again");
}
int idleCamera() {
    if (!idleReady()) return -1;
    if (g_idle.state < 0) idleStep();
    return g_idle.state;
}
bool setIdleCamera(bool allowed, std::string* why) {
    if (!idleReady()) return no(why, vhgs::ready() ? "the game's camera code differs (another mod or another build)" : "only for game build 1.0.2.1");
    g_noIdle = !allowed;
    idleStep();
    if (g_idleTest < 0 && g_idle.state != (allowed ? 1 : 0)) return no(why, "the game did not take it");
    return true;
}
void idleRow(bool on) {  // the row under View
    std::string why;
    if (!setIdleCamera(!on, &why) && on) g_noIdle = false, notify("Idle camera: " + why);
}

// ---- the settings ---------------------------------------------------------------------------------------------------------
vhbridge::Teller g_teller;
vhbridge::TipsOff g_tipsOff;
uint32_t g_subtitlesOn = 0;  // the kind of subtitles before they were switched off
uint64_t block(std::string* why) {  // the provider, looked up again after a tenth of a second: 0, and why not
    static uint64_t p = 0;
    static ULONGLONG at = 0;
    static const char* reason = nullptr;
    static const char* told = nullptr;
    if (!vhgs::ready()) return no(why, "only for game build 1.0.2.1"), 0;
    const ULONGLONG now = GetTickCount64();
    if (!at || now - at > 100) {
        at = now, reason = nullptr;
        p = vhbridge::provider(vhgs::at(0), Rd{}, &reason);
        uint32_t v = 0;
        if (const auto* d = vhbridge::defOf(vhbridge::kSubtitles); p && vhbridge::raw(p + vhbridge::kUsed, *d, v, Rd{}) && v) g_subtitlesOn = v;
        const char* const state = p ? "readable" : reason;
        if (state != told) told = state, logMenu(std::string("the settings: ") + state);
    }
    if (!p) no(why, reason ? reason : "not readable");
    return p;
}
const std::vector<Setting>& settings() {
    static const std::vector<Setting> none;
    static std::vector<Setting> all;
    if (!block(nullptr)) return none;
    if (all.empty())
        for (const vhbridge::Def& d : vhbridge::defs()) {
            Setting s;
            s.key = d.key, s.group = d.group, s.kind = d.kind, s.name = d.name, s.help = d.help;
            s.choices.assign(d.choices.begin(), d.choices.end());
            s.hi = d.kind == TOGGLE ? 1 : d.top - d.low;
            s.live = true;  // the game takes them over as when its own settings page is left
            all.push_back(std::move(s));
        }
    return all;
}
bool get(uint32_t key, double* value) {
    const vhbridge::Def* d = vhbridge::defOf(key);
    const uint64_t p = d ? block(nullptr) : 0;
    uint32_t v = 0;
    if (!p || !vhbridge::raw(p + vhbridge::kUsed, *d, v, Rd{}) || v < d->low) return false;  // "none": the game's page has no name for it
    if (key == vhbridge::kTips && g_tipsOff.ours) v = 1;  // held off by our row: what the player has chosen is still on
    if (value) *value = vhbridge::shown(*d, v);
    return true;
}
bool set(uint32_t key, double value, std::string* why) {
    const vhbridge::Def* d = vhbridge::defOf(key);
    if (!d) return no(why, "this setting is not known");
    const uint64_t p = block(why);
    uint32_t was = 0, v = 0;
    if (!p) return false;
    if (key == vhbridge::kTips) g_tipsOff.step(p, false, Rd{}, Wr{});  // the player's own value first
    if (!vhbridge::raw(p + vhbridge::kUsed, *d, was, Rd{})) return no(why, "not readable");
    if (!vhbridge::rawFor(*d, value, was ? was : g_subtitlesOn, v)) return no(why, "not a value of this setting");
    if (v == was) return true;
    if (key == vhbridge::kSubtitles && was) g_subtitlesOn = was;
    if (!vhbridge::free(p, Rd{})) return no(why, "the game is reading or saving its settings, try again");
    if (!vhbridge::put(p, *d, v, Rd{}, Wr{})) return no(why, "the game did not take it");
    g_teller.changed = GetTickCount64();
    logMenu(std::string("setting \"") + d->name + "\" " + std::to_string(was) + " -> " + std::to_string(v));
    return true;
}
// Once a frame, before the game is told of anything: it must never save a value that is only held.
void holdTips(bool hold) {
    if (!hold && !g_tipsOff.ours) return;
    const uint64_t p = block(nullptr);
    if (!p) return;
    const int writes = g_tipsOff.writes;
    const bool stained = g_tipsOff.stained(p, Rd{});
    g_tipsOff.step(p, hold && !stained && !g_teller.changed && !g_teller.hold && vhbridge::calm(p, Rd{}), Rd{}, Wr{});
    if (stained && !g_tipsOff.ours) g_teller.changed = GetTickCount64(), logMenu("the game saved its settings while the tips were held off: it gets your own value to save again");
    static int logs = 0;
    if (g_tipsOff.writes != writes && logs < 40) ++logs, logMenu(g_tipsOff.ours ? "the game's tips are held off" : "the game's tips have your own setting again");
}
void tellStep(ULONGLONG now) {
    if (!g_teller.changed || g_teller.hold) return;
    const uint64_t p = block(nullptr);
    if (!p) return;
    switch (g_teller.step(p, now, Rd{}, Wr{})) {
        case vhbridge::Teller::TOLD: logMenu("the changed settings are handed to the game, which applies and saves them"); break;
        case vhbridge::Teller::LATER: logMenu("the game was busy for 30 s: the changed settings apply, but it saves them only with its next own change"); break;
        default: break;
    }
}

// ---- the pages ------------------------------------------------------------------------------------------------------------
struct { uint32_t hash; const char* name; int page; } const kPages[] = {
    {0x8646B488, "map", PAGE_MAP}, {0x72417E17, "settings", PAGE_SETTINGS}, {0xD18A333E, "help", PAGE_HELP}, {0x40F57733, "progress", PAGE_PROGRESS}};
const char* const kPageWord[PAGES] = {"pause menu", "map", "settings", "save", "load", "progress", "help"};
std::thread& g_keys = *new std::thread;  // never destroyed: the game may end while it presses, and a thread that still runs then ends the program with a fault
std::atomic<bool> g_keysStop{false}, g_keysBusy{false};

// Memory only, any thread may ask.
bool flagAt(uint32_t rva) {
    uint8_t v = 0;
    return vhgs::rd(vhgs::at(rva), v) && v != 0;
}
bool asksSomething() {
    uint64_t modal = 0;
    uint32_t n = 0;
    return vhgs::rd(vhgs::at(vhgs::kModalMgr), modal) && vhgs::pointerOk(modal) && vhgs::rd(modal + 0x14, n) && n != 0;
}
const char* pageOpen() {
    if (!vhgs::ready()) return nullptr;
    for (const auto& p : kPages) if (vhgs::hudShown(p.hash) == 1) return p.name;
    if (vhgs::hudShown(vhgs::kHudPauseMenu) == 1 || flagAt(vhgs::kMenuPause) || flagAt(vhgs::kUserPause)) return kPageWord[PAGE_PAUSE];
    return flagAt(vhgs::kSysPause) ? "system pause" : nullptr;
}
int keyOf(int page) {  // from the layer's key file, read again after ten seconds: it may be changed while you play
    static int pause = 0, map = 0;
    static ULONGLONG at = 0;
    if (const ULONGLONG now = GetTickCount64(); !at || now - at > 10000) {
        at = now;
        const auto file = vhlayers::keyFile().file;
        std::ifstream a(file), b(file);
        const int wasPause = pause, wasMap = map;
        pause = vhbridge::keyFor(a, {"menu", "start", "pause", "options"});
        map = vhbridge::keyFor(b, {"map", "openmap", "view", "back", "select", "touchpad"});  // as menu/map_probe.inc looks for it
        if (!pause) pause = VK_ESCAPE;
        if (!map && runsOnVodka()) map = 'V';
        if (pause != wasPause || map != wasMap) logMenu("the game's keys: pause " + vkName(pause) + ", map " + (map ? vkName(map) : std::string("not found")));
    }
    return page == PAGE_MAP ? map : pause;
}
bool canOpen(int page, std::string* why) {
    if (!vhgs::ready()) return no(why, "only for game build 1.0.2.1");
    if (page < 0 || page >= PAGES) return no(why, "no such page");
    if (page != PAGE_PAUSE && page != PAGE_MAP) return no(why, "the game's own pause menu leads there");
    const char* s = vhgs::readScreen();
    if (s && (!strcmp(s, "front end") || !strcmp(s, "no player yet"))) return no(why, "you are not in the game yet");
    if (s && !strcmp(s, "shop menu")) return no(why, "a shop is open");
    if (asksSomething()) return no(why, "the game asks you something");
    if (g_open) return no(why, "close the menu first");
    if (!gameInFront()) return no(why, "the game is not in front");
    if (!keyOf(page)) return no(why, "the key for the map is not in the key file");
    return true;
}
// Presses keys for the game: down, 90 ms, up. A key is let go again in every case, and none goes to another window.
bool press(int vk) {
    if (g_keysStop || !gameInFront()) return false;
    const auto send = [vk](bool up) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = static_cast<WORD>(vk), in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
        in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0u) | ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0u);
        SendInput(1, &in, sizeof(in));
    };
    send(false);
    Sleep(90);
    send(true);
    return true;
}
bool waitFor(bool there, ULONGLONG ms) {  // any page there, or none
    for (const ULONGLONG from = GetTickCount64(); !g_keysStop && GetTickCount64() - from < ms; Sleep(16))
        if ((pageOpen() != nullptr) == there) return true;
    return false;
}
bool leavePages(int pauseKey) {  // back into the game: a page inside the pause menu goes back to it first, so up to three times
    for (int i = 0; i < 3 && pageOpen(); ++i) {
        if (asksSomething()) return logMenu("the game asks something: that is yours to answer"), false;
        if (!press(pauseKey)) return false;
        waitFor(false, 2000);  // long enough that no second key opens it again while it fades
    }
    return pageOpen() == nullptr;
}
bool begin(std::function<void()> job, std::string* why) {
    if (g_keysBusy) return no(why, "the last page is still on its way");
    if (g_keys.joinable()) g_keys.join();
    g_keysStop = false, g_keysBusy = true;
    g_keys = std::thread([job = std::move(job)] { job(), g_keysBusy = false; });
    return true;
}
bool open(int page, std::string* why) {
    if (!canOpen(page, why)) return false;
    const char* now = pageOpen();
    if (now && !strcmp(now, kPageWord[page])) return true;
    if (now && page == PAGE_PAUSE) return no(why, "another page of the game is open");
    const int key = keyOf(page), pause = keyOf(PAGE_PAUSE);
    return begin([page, key, pause, inside = now != nullptr] {
        const ULONGLONG from = GetTickCount64();
        if (inside && !leavePages(pause)) return logMenu(std::string("page \"") + kPageWord[page] + "\": the pause menu did not close");
        if (inside) Sleep(250);  // the game takes no key in the frames in which its menu goes
        const bool sent = press(key), there = sent && waitFor(true, 3000);
        const char* is = pageOpen();
        logMenu(std::string("page \"") + kPageWord[page] + "\": " + (!sent ? "no key sent, the game is not in front" : !there ? "asked for, it did not come" : std::string("there, the game shows \"") + (is ? is : "nothing") + "\"") +
            ", " + std::to_string(GetTickCount64() - from) + " ms");
    }, why);
}
// From the game's pause menu on to one of its pages: the key that turns them, one at a time, with a look after each whether the wanted one is there. Nothing
// is ever confirmed on the way, so at worst another page of the menu stands there. One that did not come is not tried again in this run.
int keyNamed(int button) {
    static int keys[2] = {};
    static ULONGLONG at = 0;
    if (const ULONGLONG now = GetTickCount64(); !at || now - at > 10000) {
        at = now;
        const std::vector<const char*> names[2] = {{"b", "circle", "cancel"}, {"y", "triangle"}};
        for (int i = 0; i < 2; ++i) {
            std::ifstream file(vhlayers::keyFile().file);
            keys[i] = vhbridge::keyFor(file, names[i]);
        }
        if (!keys[0] && runsOnVodka()) keys[0] = 'E';
    }
    return button >= 0 && button < 2 ? keys[button] : 0;
}
std::atomic<int> g_leafed{2};
int leafed() { return g_leafed; }
bool leaf(int page, std::string* why) {
    static std::atomic<uint32_t> never{0};
    if (!vhgs::ready()) return no(why, "only for game build 1.0.2.1");
    if (page <= PAGE_MAP || page >= PAGES) return no(why, "no such page");
    if (never >> page & 1u) return no(why, "turning the pages did not lead there before");
    if (!pageOpen()) return no(why, "the game's pause menu is not open");
    if (asksSomething()) return no(why, "the game asks you something");
    if (!gameInFront()) return no(why, "the game is not in front");
    std::ifstream file(vhlayers::keyFile().file);
    const int key = vhbridge::keyFor(file, {"rb", "r1", "rightshoulder"});
    if (!key) return no(why, "the key that turns the pages is not in the key file");
    uint32_t part = vhstate::partHash("saveload_menu");  // one page for both
    if (page != PAGE_SAVE && page != PAGE_LOAD) for (const auto& p : kPages) if (p.page == page) part = p.hash;
    g_leafed = 0;
    if (!begin([page, key, part] {
            const ULONGLONG from = GetTickCount64();
            constexpr int kMost = 9;
            int turned = 0;
            const auto there = [part] { return vhgs::hudShown(part) == 1; };
            Sleep(120);  // our page has just let the keys go
            while (!there() && turned < kMost && pageOpen() && !asksSomething() && press(key)) {
                ++turned;
                for (const ULONGLONG at = GetTickCount64(); !g_keysStop && !there() && GetTickCount64() - at < 320; Sleep(16)) {}
            }
            const bool is = there();
            if (!is && turned == kMost) never |= 1u << page;
            logMenu(std::string("page \"") + kPageWord[page] + "\" from the pause menu: " + (is ? "there" : "did not come") + " after " + std::to_string(turned) + " times " + vkName(key) + ", " + std::to_string(GetTickCount64() - from) + " ms");
            g_leafed = is ? 1 : 2;
        }, why)) return g_leafed = 2, false;
    return true;
}
bool close(std::string* why) {
    if (!vhgs::ready()) return no(why, "only for game build 1.0.2.1");
    if (!pageOpen()) return true;
    if (asksSomething()) return no(why, "the game asks you something");
    if (!gameInFront()) return no(why, "the game is not in front");
    return begin([pause = keyOf(PAGE_PAUSE)] {
        const ULONGLONG from = GetTickCount64();
        const bool gone = leavePages(pause);
        logMenu(std::string("back into the game: ") + (gone ? "done" : "a page is still open") + ", " + std::to_string(GetTickCount64() - from) + " ms");
    }, why);
}

// ---- the saves ------------------------------------------------------------------------------------------------------------
std::vector<Slot> slots(std::string* why) {
    std::vector<Slot> out;
    if (!vhgs::ready()) return no(why, "only for game build 1.0.2.1"), out;
    std::vector<vhbridge::Save> all;
    if (!vhbridge::saves(vhgs::at(0), Rd{}, all)) return no(why, "the game keeps its list of saves in another way"), out;
    if (all.empty()) no(why, "the game has not listed its saves yet");
    for (vhbridge::Save& s : all) {
        if (s.at) {
            const __time64_t at = s.at;
            tm t{};
            char b[32] = {};
            if (_localtime64_s(&t, &at) == 0) snprintf(b, sizeof(b), "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min);
            s.slot.when = b;
        }
        out.push_back(std::move(s.slot));
    }
    return out;
}

void bridgeTick() {  // twice in a frame does no harm
    idleStep();
    tellStep(GetTickCount64());
}
void shutdown() {  // the plugin goes: the game has its idle camera again, no key stays down
    g_keysStop = true;
    if (g_keys.joinable()) g_keys.join();
    g_idleTest = -1, g_noIdle = false;
    idleStep();
    holdTips(false);
    if (g_teller.changed) tellStep(g_teller.changed + vhbridge::Teller::kAfter);
}
}  // namespace vhgame
