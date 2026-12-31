// Release test, part "Pause menu and loading page" (2026-12-22, word escmenu): the page over the game's pause menu
// (menu/esc_menu.inc), used as a player uses it. The game's real pause key opens it, every page is photographed, one setting
// of ours and one of the game are changed on the page and put back, the map is opened and closed through it, and in the end the
// world, the keys and the display have to be as before. It never chooses Save or Load, and never presses a key inside a page
// of the game but its own pause key and its key for the map.
// The loading page can only be seen while the game starts: its times are in the log ("cover: ..."), and the last ones are repeated
// here, with what Windows' mixer said meanwhile: the game's sound off while the page was up, and on again afterwards. Turning
// it off and on is tried once more by itself, without a page. While the page is up the script may stand still, so the test has a thread of its own that calls no native.
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
const char* const kEscRow = "Menu" VH_IN "VINC\xC3\x98 pause menu";
const char* const kEscLookRow = "Menu" VH_IN "Look of the pause page";
const char* const kEscSolidRow = "Menu" VH_IN "How solid the pause page is";
const char* const kSilentRow = "Menu" VH_IN "Silent while loading";
struct {
    bool set = false;
    std::thread worker;
    Vector3 at{};
    int timer = 0, minutes = 0;
    int hudTicks = 0, hudUp = 0;
    int pageTicks = 0, oursUp = 0;  // frames with the page up, and those in which a widget was drawn all the same
    int key = 0;  // of the last step, held down right now
    bool silentSet = false;  // the row "Silent while loading" was switched on for the test
    ULONGLONG saidNone = 0;  // the test's own silence is over since
    int silentPart = 0;
} g_escRun;
std::atomic<bool> g_escStop{false}, g_escDone{true}, g_escCloseMenu{false};
std::atomic<int> g_escTimer{0}, g_escMenuOpen{0}, g_escWatchHud{0};
std::mutex g_escLock;
std::vector<Result> g_escResults;
std::vector<Station> g_escPictures;
// Right after the loading page went, on its thread: is the game's own loading screen still there? Four pictures in 3 s, only when
// a run has been asked for. The run's folder does not exist yet; the first step moves them there.
std::vector<std::filesystem::path> g_escGone;  // under g_escLock
void escGonePictures() {
    std::error_code ec;
    if (!std::filesystem::exists(dataFolder() / L"VINCO_ReleaseTest.txt", ec)) return;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const auto before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const ULONGLONG from = GetTickCount64();
    for (const int at : {0, 700, 1600, 3000}) {
        while (GetTickCount64() - from < static_cast<ULONGLONG>(at) && !vhlaunch::g_threadEnd && !vhesc::g_stop) Sleep(20);
        const HWND w = GetForegroundWindow();
        RECT r{};
        if (vhlaunch::g_threadEnd || vhesc::g_stop) break;
        if (!w || !gameInFront() || !GetWindowRect(w, &r)) continue;
        const int ms = static_cast<int>(GetTickCount64() - from);
        const auto file = logsFolder() / fmt("escmenu-after-the-loading-page-%04d-ms.jpg", ms);
        if (!vhshot::write(r, file, 1920)) continue;
        logLine(fmt("cover: a picture %d ms after it went", ms).c_str());
        std::lock_guard<std::mutex> lock(g_escLock);
        g_escGone.push_back(file);
    }
    if (before) SetThreadDpiAwarenessContext(before);
    if (SUCCEEDED(co)) CoUninitialize();
}
[[maybe_unused]] const bool g_escHook = [] { vhesc::g_onGone = &escGonePictures; return true; }();

void escTell(int verdict, const std::string& name, const std::string& detail) {
    std::lock_guard<std::mutex> lock(g_escLock);
    g_escResults.push_back({verdict, "Pause menu: " + name, detail});
}
bool escWait(int ms) {  // false: the test is being stopped
    for (int t = 0; t < ms && !g_escStop; t += 10) Sleep(10);
    return !g_escStop;
}
template <class F> bool escUntil(int ms, F good, int* took = nullptr) {
    const ULONGLONG from = GetTickCount64();
    while (!g_escStop) {
        const int t = static_cast<int>(GetTickCount64() - from);
        if (good()) { if (took) *took = t; return true; }
        if (t > ms) return false;
        Sleep(5);
    }
    return false;
}
void escPress(int vk, int ms = 70) {  // always let go again
    if (!gameInFront()) return;
    vhesc::Runner::key(vk, false);
    escWait(ms);
    vhesc::Runner::key(vk, true);
    escWait(60);
}
void escPicture(const std::string& name) {
    static int number = 0;
    escWait(350);
    const HWND w = GetForegroundWindow();
    RECT r{};
    if (g_escStop || !w || !gameInFront()) { ++g_shotBad; line("escmenu: no picture of " + name + ": the game is not in front"); return; }
    const auto before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    GetWindowRect(w, &r);
    std::string file = fmt("escmenu-%02d-", ++number);
    for (const char c : name) file += isalnum(static_cast<unsigned char>(c)) ? c : '_';
    file = file.substr(0, 100) + ".jpg";
    const int way = vhshot::write(r, g_folder / file, 1920);
    if (before) SetThreadDpiAwarenessContext(before);
    way ? ++g_shotGood : ++g_shotBad;
    line((way ? "escmenu: PICTURE " : "escmenu: NO picture ") + file + " - " + name);
    if (!way) return;
    std::lock_guard<std::mutex> lock(g_escLock);
    g_escPictures.push_back({"pause menu: " + name, file});
}
// ---- what the page shows, and going to a place on it
vhescui::State escShown() {
    vhesc::Runner* const r = vhesc::g_runner;
    std::lock_guard<std::mutex> lock(r->pageLock);
    return r->shown;
}
void escGo(int page, int entry, int area = 0, uint64_t row = 0) {
    vhesc::Runner* const r = vhesc::g_runner;
    {
        std::lock_guard<std::mutex> lock(r->pageLock);
        r->jumpTo.page = page, r->jumpTo.sel = entry, r->jumpTo.area = area, r->jumpRow = row, r->jump = true;
    }
    escWait(120);
}
const vhescui::Row* escRow(const vhescui::State& s, uint64_t id) {
    for (const auto& r : s.rows) if (r.id == id) return &r;
    return nullptr;
}
bool escWorld() { const vhesc::Look l = vhesc::look(); return l.screen == vhesclogic::WORLD && l.pauseMenu != 1; }
bool escUp() { return vhesc::g_pageUp; }
int escKey() { return vhesclogic::pressFor(vhesc::g_runner->keys); }
bool escOpen() {  // the page, with the game's own key
    if (escUp()) return true;
    if (!escWorld() || !escUntil(3000, [] { return vhesc::g_told.playing.load(); }) || !escWait(450)) return false;  // the pause before has to be over for the page as well
    escPress(escKey());
    return escUntil(3000, escUp);
}
bool escShut() {  // back into the world from wherever this is: only the pause key, at most four times
    for (int i = 0; i < 4 && !g_escStop; ++i) {
        if (escUntil(400, escWorld)) return true;
        escPress(escKey());
        if (escUntil(2500, [] { return !escUp() && escWorld(); })) return true;
    }
    return escWorld();
}
// In the world for two seconds without a break: a map that comes late is closed again.
bool escCalm() {
    for (int i = 0; i < 3 && !g_escStop; ++i) {
        if (escShut() && !escUntil(2000, [] { return !escWorld(); })) return true;
    }
    return false;
}
// Changes the row by one step with a key, waits until the script has read the new value back, and puts it back the same way.
void escChange(const vhescui::Row& row, const char* whose) {
    const double was = row.now, to = vhescui::stepped(row, row.kind == vhescui::R_SLIDER && row.now >= row.hi ? -1 : 1);
    const uint64_t id = row.id;
    const auto now = [id] { const auto s = escShown(); const auto* r = escRow(s, id); return r ? r->now : -1e9; };
    const auto waits = [] { vhesc::Runner* const r = vhesc::g_runner; std::lock_guard<std::mutex> lock(r->pageLock); return !r->waiting.empty(); };
    escGo(vhescui::P_SETTINGS, vhescui::E_SETTINGS, row.area, id);
    const int there = row.kind == vhescui::R_TOGGLE ? (to != 0 ? VK_RIGHT : VK_LEFT) : row.kind == vhescui::R_SLIDER && to < was ? VK_LEFT : VK_RIGHT;
    escPress(there);
    int took = 0;
    const bool set = escUntil(4000, [&] { return !waits(); }, &took) && escWait(700) && now() == to;  // 700 ms: the rows are read anew every 300
    escPicture(std::string(whose) + " changed");
    escPress(there == VK_RIGHT ? VK_LEFT : VK_RIGHT);
    const bool back = escUntil(4000, [&] { return !waits(); }) && escWait(700) && now() == was;
    escTell(set && back ? PASS : FAIL, std::string("a setting of ") + whose, "\"" + row.name + "\": " + vhescui::number(was, 0.01) + " to " + vhescui::number(to, 0.01) + (set ? ", read back" : ", NOT there") +
                                                                                 fmt(" after %d ms, and ", took) + (back ? "back again" : "NOT back"));
}
void escSession() {
    using namespace vhescui;
    if (!vhesc::g_runner || !vhesc::g_running) return escTell(FAIL, "its thread runs", "it does not: see \"pause menu:\" and \"launch screen:\" in the log");
    if (!escUntil(4000, [] { return !vhesc::g_runner->keys.keys.empty(); })) return escTell(FAIL, "its thread runs", "it has not read the game's key file: the launch screen may still be up");
    if (!escWorld()) return escTell(SKIP, "all of it", "the game shows a screen of its own already");
    // open
    const int timer = g_escTimer;
    escPress(escKey());
    if (!escUntil(3000, escUp)) {
        const vhesc::Look l = vhesc::look();
        escPicture("the page did not come");
        escTell(FAIL, "the page comes with the game's own key", fmt("key %d, the game's pause menu %d, other pages %d, screen %d. See \"pause menu:\" in the log", escKey(), l.pauseMenu, l.pages, l.screen));
        escShut();
        return;
    }
    const int late = vhesc::g_upAfterMenu;
    escTell(late >= 0 && late <= 120 ? PASS : LOOK, "the page comes with the game's own key", fmt("%d ms after the game's own menu, %d ms after the key: that long the game's own can be seen", late, vhesc::g_upAfterKey.load()));
    escPicture("home");
    const int before = g_escTimer;
    escWait(1500);
    escTell(g_escTimer == before ? PASS : LOOK, "the world stands still", fmt("the game's clock went on by %d ms in 1.5 s; %d ms since the key", g_escTimer - before, g_escTimer - timer));
    // the pages
    escPress(VK_DOWN);
    escTell(escShown().sel == E_MAP ? PASS : FAIL, "the arrow keys move", fmt("entry %d after one step down", escShown().sel));
    for (const int e : {static_cast<int>(E_SAVE), static_cast<int>(E_LOAD), static_cast<int>(E_MENU), static_cast<int>(E_LIBRARY), static_cast<int>(E_GAME)}) escGo(P_HOME, e), escPicture(std::string("home, ") + (e == E_MENU ? "our menu" : kEntry[e].name));
    escGo(P_SETTINGS, E_SETTINGS, GAME), escPicture("settings, the game's side");
    escGo(P_SETTINGS, E_SETTINGS, OURS), escPicture("settings, our side");
    // the looks, and what the game draws behind the see-through one: at 0 % nothing but the patches behind the words is over it. Only
    // the page's thread looks at the two values; the rows get their own back in putBackEscRows().
    escGo(P_HOME, E_CONTINUE);
    for (const int solid : {0, 4, 10}) vhesc::g_solid = solid, escWait(200), escPicture(fmt("see-through, the ground at %d %%", solid * 10));
    vhesc::g_solid = 7, vhesc::g_look = BEFORE;
    const bool before2 = escUntil(1500, [] { return escShown().look == BEFORE; });
    escPicture("as before, home");
    escGo(P_SETTINGS, E_SETTINGS, OURS), escPicture("as before, settings");
    vhesc::g_look = OPEN_LOOK;
    const bool open2 = escUntil(1500, [] { return escShown().look == OPEN_LOOK; });
    escTell(before2 && open2 ? PASS : FAIL, "both looks, while the page is up", before2 && open2 ? "as before, and see-through again" : "the page did not take the look");
    escTell(LOOK, "what the game shows behind the page", "the picture \"see-through, the ground at 0 %\": is the world there, standing still, and does the game's own pause menu show through?");
    const State s = escShown();
    std::string left;
    for (size_t i = 0; i < std::size(vhesc::kPicks); ++i)
        if (!vhesc::kPicks[i].special && !escRow(s, vhesc::kOurs + i)) left += std::string(left.empty() ? "" : ", ") + vhesc::kPicks[i].row;
    escTell(left.empty() ? PASS : FAIL, "our rows are found", fmt("%zu rows of ours, %zu of the game", rowsOf(s, OURS, -1).size(), rowsOf(s, GAME, -1).size()) + (left.empty() ? "" : "; not found: " + left));
    // one of ours, one of the game's
    for (size_t i = 0; i < std::size(vhesc::kPicks); ++i)
        if (!std::strcmp(vhesc::kPicks[i].row, "Widget units"))
            if (const Row* r = escRow(s, vhesc::kOurs + i)) escChange(*r, "VINCO");
    const Row* games = nullptr;
    for (const Row& r : s.rows)
        if (!games && r.area == GAME && r.live && r.kind == R_TOGGLE && r.group != vhgame::DISPLAY && r.group != vhgame::CONTROLS) games = &r;
    if (games) escChange(*games, "the game");
    else escTell(SKIP, "a setting of the game", "none can be changed from here in this build");
    // and out with the key
    escGo(P_HOME, E_CONTINUE);
    g_escWatchHud = 1;
    escPress(escKey());
    int took = 0;
    const bool world = escUntil(3500, [] { return !escUp() && escWorld(); }, &took);
    escWait(2500);
    g_escWatchHud = 0;
    escTell(world ? PASS : FAIL, "it closes with the same key", world ? fmt("the world went on %d ms after the key", took) : "the game's pause is still on");
    if (!world && !escShut()) return;
    // the map, through the page
    if (escOpen()) {
        escGo(P_HOME, E_MAP);
        const bool direct = vhescui::direct(escShown(), E_MAP);
        escPress(VK_RETURN);
        const bool away = escUntil(7000, [] { return !escUp(); });
        const bool map = away && direct && escUntil(3000, [] { return vhgs::hudShown(0x8646B488u) == 1; });
        if (map) escWait(1200);  // it draws itself a moment later, and it does not hear a key before that (2026-12-22)
        escPicture(map ? "the map, opened from the page" : "after Map on the page");
        if (!direct) {
            const vhesc::Look l = vhesc::look();
            escTell(away && l.pauseMenu == 1 ? PASS : FAIL, "Map leaves the game's own menu", away ? fmt("the page went, the game's pause menu stands (%d). The map cannot be opened from here, the reason is in the log", l.pauseMenu) : "the page did not go");
        } else {
            escTell(map ? PASS : FAIL, "the map opens through it", map ? "the game's map is up" : "no map was seen within 3 s");
            for (int i = 0; i < 2 && !escUp() && !escWorld(); ++i) escPress(escKey()), escUntil(3000, [] { return escUp() || escWorld(); });
            escTell(escUp() || escWorld() ? PASS : FAIL, "back from the map", escUp() ? "our page is back" : escWorld() ? "back in the world" : "the game shows something else");
        }
        escTell(escShut() ? PASS : FAIL, "and back into the game", "");
    } else escTell(FAIL, "it opens a second time", "");
    // the map with its own key: none of our business
    if (const int key = mapOpenKey(); key && escWorld()) {
        const int times = vhesc::g_timesUp;
        escWait(1500);  // the map has just been closed: the game does not take the key at once
        escPress(key);
        const bool open = escUntil(3000, [] { return vhgs::hudShown(0x8646B488u) == 1; });
        escWait(1200);
        escTell(!open ? SKIP : vhesc::g_timesUp == times ? PASS : FAIL, "the map's own key", !open ? "the map did not open" : vhesc::g_timesUp == times ? "the game's map, without our page" : "our page came over the map");
        if (open) escPress(key);  // a second press without a map would open it now, and it would stay for the parts that follow
        escUntil(2500, escWorld);
        escCalm();
    }
    // our menu, through the page
    if (escWorld() && escOpen()) {
        escGo(P_HOME, E_MENU);
        escPress(VK_RETURN);
        const bool menu = escUntil(5000, [] { return g_escMenuOpen == 1; });
        const bool plays = vhesc::look().pauseMenu != 1;  // our menu may stop the world itself
        escPicture("our menu, opened from the page");
        escTell(menu && plays ? PASS : FAIL, "our menu opens through it", fmt("menu open %d, the pause over %d", menu, plays));
        g_escCloseMenu = true;
        escUntil(2000, [] { return g_escMenuOpen == 0; });
        escShut();
    }
    escCalm();
    std::string held;
    for (int vk = 1; vk < 255; ++vk)
        if (keyDownRaw(vk) && vk != VK_NUMLOCK && vk != VK_CAPITAL && vk != VK_SCROLL) held += fmt(" %d", vk);
    escTell(held.empty() ? PASS : FAIL, "no key is left down", held.empty() ? "none" : "still down:" + held);
}
void escThreadOfTest() {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        escSession();
        if (g_escStop) for (const int vk : {VK_RETURN, VK_DOWN, VK_LEFT, VK_RIGHT, VK_ESCAPE}) if (keyDownRaw(vk)) vhesc::Runner::key(vk, true);
    } catch (const std::exception& e) {
        escTell(FAIL, "the test itself", e.what());
    }
    if (SUCCEEDED(co)) CoUninitialize();
    g_escDone = true;
}

// ---- the steps
void escWorkerStop() {
    g_escStop = true;
    if (g_escRun.worker.joinable()) g_escRun.worker.join();
    g_escWatchHud = 0, g_escCloseMenu = false;
}
void putBackEscRows() { putBack(kEscRow), putBack(kEscLookRow), putBack(kEscSolidRow); }
void escEnd() {
    if (g_escRun.key) sendKey(static_cast<WORD>(g_escRun.key), false), g_escRun.key = 0;
    if (g_escRun.silentSet) vhsound::said(vhquiet::NONE), putBack(kSilentRow), g_escRun.silentSet = false;
    if (!g_escRun.set) return;
    escWorkerStop();
    putBackEscRows();
    g_escRun.set = false;
}
void addEsc() {
    once("loading page: what it did at this start", [] {
        std::string said;
        bool good = false;
        {
            std::lock_guard<std::mutex> lock(vhesc::g_lock);
            said = vhesc::g_coverLog, good = vhesc::g_coverGood;
        }
        std::vector<std::filesystem::path> gone;
        {
            std::lock_guard<std::mutex> lock(g_escLock);
            gone.swap(g_escGone);
        }
        for (const auto& file : gone) {
            std::error_code ec;
            std::filesystem::rename(file, g_folder / file.filename(), ec);
            if (!ec) g_stations.push_back({"right after the loading page: " + file.stem().u8string(), file.filename().u8string()});
        }
        if (!gone.empty()) result(LOOK, "Loading page: pictures right after it", fmt("%zu pictures: the game's own loading screen may be on none of them", gone.size()));
        if (said.empty()) result(SKIP, "Loading page: at this start", "it did not come: the game was running already, or the row is off");
        else result(good ? PASS : LOOK, "Loading page: at this start", said + ". The whole course: \"cover:\" in the log");
    });
    once("loading page: its hold and the game's sound at this start", [] {
        const int held = vhesc::g_held, back = vhesc::g_backMs;
        const char* const none = "there was no loading page at this start";
        if (held < 0) result(SKIP, "Loading page: it holds for 1.5 s", none);
        else result(held >= 1500 ? PASS : LOOK, "Loading page: it holds for 1.5 s", held ? fmt("%d ms without a break", held) : "it went for another reason, see \"cover:\" in the log");
        if (held <= 0 || back == -1) result(SKIP, "Loading page: nothing of the game's own after it", held < 0 ? none : "it went for another reason, see \"cover:\" in the log");
        else result(back == -2 ? PASS : FAIL, "Loading page: nothing of the game's own after it", back == -2 ? "no loading screen and no fade in the 10 s after it went" : fmt("a loading screen or a fade came %d ms after it: \"came back after the cover\" in the log", back));
        const auto& p = vhsound::g_proof;
        if (!p.times) {
            result(SKIP, "Loading page: the game is silent meanwhile", held < 0 ? none : !vhesc::g_silent ? "the row \"Silent while loading\" is off" : "no sound session of the game was found, or all of them were muted already");
            return;
        }
        const int muted = p.muted, read = p.readMuted, still = p.stillMuted;
        result(muted > 0 && read >= muted ? PASS : FAIL, "Loading page: the game is silent meanwhile", fmt("%d session(s) switched off, %d read back as muted", muted, read));
        result(still == 0 && !vhsound::markerThere() ? PASS : FAIL, "Loading page: the game is heard again",
               fmt("%s after %d ms, the marker file is %s", still == 0 ? "on again" : "NOT on again", p.silentMs.load(), vhsound::markerThere() ? "STILL THERE" : "gone"));
    });
    // Three times, each with another way out: the page goes, the row is switched off, and a page that hangs and never says so.
    add("sound: off for a moment, three times", 24000, [](ULONGLONG t) {
        static const char* const names[] = {"Silent while loading: off and on", "Silent while loading: the row works at once", "Silent while loading: on by itself when a page hangs"};
        const auto& p = vhsound::g_proof;
        auto& r = g_escRun;
        static int times = 0, muted = 0, read = 0;
        static ULONGLONG from = 0;
        const ULONGLONG now = GetTickCount64();
        if (t == 0) {
            if (vhesc::g_covering) { result(SKIP, names[0], "a loading page is up"); return true; }
            if (!press(kSilentRow, 1)) { result(FAIL, "Silent while loading: its row", "not found in SETTINGS > Menu"); return true; }
            r.silentSet = true, r.silentPart = 0, r.saidNone = 0, times = p.times, from = now;
            if (rehearsal()) {
                const bool off = press(kSilentRow, 0) && !vhsound::g_on, on = press(kSilentRow, 1) && vhsound::g_on;
                putBack(kSilentRow), r.silentSet = false;
                result(off && on ? PASS : FAIL, "Silent while loading: its row", "switched off and on");
                result(SKIP, names[0], "a rehearsal: there is no sound of the game here");
                return true;
            }
        }
        if (r.saidNone) {
            const int gone = static_cast<int>(now - r.saidNone);
            if (r.silentPart == 1) vhsound::said(vhquiet::COVER);  // the page is still up: only the row says no
            if (r.silentPart == 2 && gone < 1500) muted = p.muted, read = p.readMuted;
            const bool off = p.times > times, on = off && p.stillMuted == 0 && !vhsound::markerThere();
            if (!on && gone < (r.silentPart == 2 ? 8000 : 2500)) return false;
            const char* const name = names[r.silentPart];
            if (!off) result(LOOK, name, fmt("nothing to switch: %d sound session(s) of the game found", p.found.load()));
            else result(on && muted > 0 && read >= muted ? PASS : FAIL, name, fmt("%d session(s) off, %d read back as muted; %s %d ms later, marker file %s", muted, read, on ? "on again" : "NOT on again", gone, vhsound::markerThere() ? "STILL THERE" : "gone"));
            vhsound::said(vhquiet::NONE);
            press(kSilentRow, 1);
            r.saidNone = 0, from = now, times = p.times;
            if (off && ++r.silentPart < 3) return false;
            putBack(kSilentRow), r.silentSet = false;
            return true;
        }
        vhsound::said(vhquiet::COVER);
        muted = p.muted, read = p.readMuted;
        if (r.silentPart < 2 && now - from < 1500) return false;  // the page that hangs says it once
        r.saidNone = now;
        if (r.silentPart == 0) vhsound::said(vhquiet::NONE);
        if (r.silentPart == 1) press(kSilentRow, 0);
        return false;
    });
    once("pause menu: the rows by hand", [] {  // what the page asks the script for, without the page: also in the rehearsal
        setMenuOpen(false);
        vhesc::readRows();
        size_t ours = 0, at = std::size(vhesc::kPicks);
        {
            std::lock_guard<std::mutex> lock(vhesc::g_lock);
            for (const auto& r : vhesc::g_rows.rows) ours += r.area == vhescui::OURS;
        }
        std::string missing;
        for (size_t i = 0; i < std::size(vhesc::kPicks); ++i) {
            if (vhesc::kPicks[i].special) continue;
            if (!vhesc::rowOf(i)) missing += std::string(missing.empty() ? "" : ", ") + vhesc::kPicks[i].row;
            if (!std::strcmp(vhesc::kPicks[i].row, "Widget units")) at = i;
        }
        result(missing.empty() ? PASS : FAIL, "Pause menu: every row of ours is in the menu", missing.empty() ? fmt("%zu shown", ours) : "not found: " + missing);
        const MenuRow* it = at < std::size(vhesc::kPicks) ? vhesc::rowOf(at) : nullptr;
        if (!it || !it->oneOf.at) return;
        const int was = *it->oneOf.at, to = was ? 0 : 1;
        const auto ask = [&](int v) {
            vhesc::Ask a;
            a.what = vhesc::SET_ROW, a.id = vhesc::kOurs + at, a.value = v, a.ticket = ++vhesc::g_ticket;
            vhesc::serve(a);
            vhesc::Answer answer;
            return vhesc::answered(a.ticket, answer) && answer.ok && *it->oneOf.at == v;
        };
        const bool set = ask(to), back = ask(was);
        result(set && back ? PASS : FAIL, "Pause menu: a row takes a value and its old one again", fmt("\"Widget units\" %d, %d, %d", was, to, *it->oneOf.at));
    });
    if (rehearsal()) {
        once("pause menu", [] { result(SKIP, "Pause menu: the page itself", "a rehearsal: there is no pause menu of the game here"); });
        return;
    }
    once("pause menu: ready", [] {
        setMenuOpen(false);
        escEnd();
        g_escRun.set = true;
        g_escRun.at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        g_escRun.minutes = CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
        g_escRun.hudTicks = g_escRun.hudUp = g_escRun.pageTicks = g_escRun.oursUp = 0;
        if (!press(kEscRow, 1)) result(FAIL, "Pause menu: its row", "not found in SETTINGS > Menu");
        const bool look = press(kEscLookRow, vhescui::OPEN_LOOK), solid = press(kEscSolidRow, 7);
        result(look && solid ? PASS : FAIL, "Pause menu: the rows for its look", look && solid ? "found, see-through at 70 %" : "not found in SETTINGS > Menu");
    });
    wait(3500, "the page reads its rows");
    add("pause menu: hands off, it opens by itself", 150000, [](ULONGLONG t) {
        g_quiet = true;  // no banner over the page
        g_escTimer = MISC::GET_GAME_TIMER(), g_escMenuOpen = g_open ? 1 : 0;
        if (g_escCloseMenu.exchange(false)) setMenuOpen(false);
        if (g_escWatchHud && g_hideGameHud && escWorld() && !escUp())  // the page still covers the first frame
            ++g_escRun.hudTicks, g_escRun.hudUp += vhgs::g_gameHudUp;
        static ULONGLONG upSince = 0;
        if (!escUp()) upSince = 0;
        else if (!upSince) upSince = GetTickCount64();
        else if (GetTickCount64() - upSince > 1000) {
            bool ours = false;
            for (const auto& p : vhgs::g_here) ours = ours || (p.v > 0.f && GetTickCount64() - p.at < 100);
            ++g_escRun.pageTicks, g_escRun.oursUp += ours;
        }
        if (t == 0) {
            if (g_shotBusy) return false;
            g_escStop = false, g_escDone = false;
            {
                std::lock_guard<std::mutex> lock(g_escLock);
                g_escResults.clear(), g_escPictures.clear();
            }
            g_escRun.worker = std::thread(escThreadOfTest);
            return false;
        }
        return g_escDone.load();
    });
    once("pause menu: what came out", [] {
        const bool whole = g_escDone;
        escWorkerStop();
        for (const Result& r : g_escResults) result(r.verdict, r.name, r.detail);
        for (const Station& p : g_escPictures) g_stations.push_back(p);
        g_escResults.clear(), g_escPictures.clear();
        if (!whole) result(FAIL, "Pause menu: the test itself", "it took too long and was stopped");
        const float moved = distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), g_escRun.at);
        const int minutes = CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES() - g_escRun.minutes;
        result(moved < 3.f ? PASS : FAIL, "Pause menu: you stand where you stood", fmt("%.1f m away, %d minutes of the game later", moved, minutes));
        if (!g_hideGameHud) result(SKIP, "Pause menu: the game's display stays away", "\"Hide the game's HUD\" is off");
        else result(!g_escRun.hudTicks ? SKIP : g_escRun.hudUp > 1 ? FAIL : PASS, "Pause menu: the game's display stays away", fmt("drawn in %d of %d frames after the page closed", g_escRun.hudUp, g_escRun.hudTicks));
        result(!g_escRun.pageTicks ? SKIP : g_escRun.oursUp ? FAIL : PASS, "Pause menu: no widget of ours over it", fmt("drawn in %d of %d frames while the page was up", g_escRun.oursUp, g_escRun.pageTicks));
        putBackEscRows();
        g_escRun.set = false;
    });
    add("pause menu: the keys are the game's again", 6000, [](ULONGLONG t) {
        static Vector3 from{};
        static float way = 0.f;
        int& key = g_escRun.key;
        const ULONGLONG part = t % 2000;
        if (t == 0) from = ENTITY::GET_ENTITY_COORDS(me(), FALSE), way = 0.f;
        if (key && (part >= 900 || !gameInFront())) sendKey(static_cast<WORD>(key), false), key = 0;
        if (!key && part < 800 && gameInFront() && !(t >= 2000 && way > 0.5f)) key = t < 2000 ? 'W' : 'S', sendKey(static_cast<WORD>(key), true);
        way = std::max(way, distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), from));
        if (key || (t < 4000 && way <= 0.5f)) return false;
        result(way > 0.5f ? PASS : FAIL, "Pause menu: the keys are the game's again", fmt("%.1f m with W and S", way));
        return true;
    });
}
}  // namespace vhrt
#undef VH_IN
