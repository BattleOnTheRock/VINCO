// ------------------------------------------------------------------------- the loading page and the page over the pause menu
// 2026-12-22, asked for by a player. Two things of one kind, both drawn from a thread over everything the game shows:
//
//   the loading page   what the launch screen shows after "Start" stays until you stand in the game and the display is there,
//                      and comes back by itself while a save is loaded from the running game. It takes no input from the
//                      game: it only lies over it. SETTINGS > Menu > "Loading page until you play", on.
//   the pause page     our own page over the game's pause menu: Continue, Map, Settings, Save, Load, the VINCO menu, the mod
//                      library. The game's pause stays the game's: it opens it, it stands still in it, it ends it.
//                      SETTINGS > Menu > "VINCO pause menu", at first the game's own.
//
// When they come and go is decided in esc_logic.h, what they look like in esc_menu.h, both without the game and tested.
// This file looks at the game, draws, and does what was chosen. The game's settings and pages come through game_bridge.h only:
// what it cannot do, the player does in the game's own menu, and our page makes room for it. Nothing here saves or loads.
//
// The same thread keeps a save away from a borrowed body: it closes the game's page for saving and loading (watchSave, body_save.h).
//
// Why a thread: under the pause the script mostly ticks on, but the logs have gaps of 14, 69 and 219 s. The page must not
// stand still then, and nothing may stay blocked: input is kept from the game for 400 ms at a time, so it is free again by
// itself, whatever hangs. The thread calls no native; it asks the script (g_orders) and goes on without it if no answer comes.
//
// Log lines: "cover: up / waits for / gone after N s because", "pause menu: ...". Untested in game on the day it was written;
// the release test's part "Pause menu and loading page" (esc_probe.inc, word escmenu) measures it.
#include "esc_logic.h"
#include "esc_menu.h"
#include "game_bridge.h"

namespace vhesc {
namespace ui = vhlaunchui;
namespace ec = vhescui;
namespace lg = vhesclogic;

int g_style = 0;      // the row: 0 the game's own pause menu, 1 ours over it
int g_look = ec::OPEN_LOOK;  // the row: how ours looks (ec::Look)
int g_solid = 7;      // the row: how much of the game the ground of the open look covers, in tenths
bool g_cover = true;  // the row: the loading page stays until you play, and comes when a save is loaded
bool g_silent = true;  // the row: no sound of the game while the launch screen or the loading page is up (launch_sound.h)

// What the script tells the thread, once a tick.
struct Told {
    std::atomic<uint32_t> ticks{0};
    std::atomic<bool> playing{false}, player{false}, loading{false}, fade{false}, fadeIn{false}, camera{false}, display{false}, talk{false}, cut{false}, menu{false}, pad{false}, taken{false};
    std::atomic<uint64_t> body{0};
    std::atomic<int> wandered{0};  // metres the game's own camera went while the page waited for a key
} g_told;
std::atomic<bool> g_stop{false}, g_running{false}, g_covering{false}, g_pageUp{false}, g_startCovered{false};
// for the release test
std::atomic<int> g_upAfterMenu{-1}, g_upAfterKey{-1}, g_timesUp{0};
std::atomic<uint64_t> g_goneAt{0};
std::atomic<int> g_held{-1};         // how long the loading page held at the end, 0 it went for another reason, -1 there was none
std::atomic<uint64_t> g_cameAt{0};   // the last loading page came then
void (*g_onGone)() = nullptr;        // the release test's pictures right after it (esc_probe.inc)
std::atomic<uint64_t> g_wentAt{0};   // it went then: does any loading come after it (watchAfter)?
std::atomic<int> g_backMs{-1};       // ... after that many ms; -2 nothing in 10 s; -1 not known (yet)
std::mutex g_lock;        // for what the script and the thread hand each other as text
std::string g_coverLog;  // how the last loading page ended
bool g_coverGood = false;

void logTo(const char* what, const std::string& text) { logLine((std::string(what) + ": " + text).c_str()); }
std::string seconds(ULONGLONG ms) {
    char b[32];
    snprintf(b, sizeof(b), "%.1f s", static_cast<double>(ms) / 1000.0);
    return b;
}

// ---------------------------------------------------------------------------------------------------- looking at the game
// Memory only, every read guarded: any thread may do it.
bool question() {
    uint64_t modal = 0;
    uint32_t open = 0;
    return vhgs::rd(vhgs::at(vhgs::kModalMgr), modal) && vhgs::pointerOk(modal) && vhgs::rd(modal + 0x14, open) && open != 0;
}
struct Look {
    int screen = lg::WORLD, pauseMenu = 0;
    int pages = 0, doubtful = 0;  // the game's other pages and screens: shown, and not to be read
    bool question = false;
    uint64_t player = 0;
};
Look look() {
    Look l;
    l.screen = lg::screenOf(vhgs::readScreen());
    l.pauseMenu = vhgs::hudShown(vhgs::kHudPauseMenu);
    // map, settings, help, progress, store, credits, one without a name that was seen inside the pause menu, shop, cash machine, weapon wheel
    for (const uint32_t h : {0x8646B488u, 0x72417E17u, 0xD18A333Eu, 0x40F57733u, 0x89979773u, 0xA053BDA2u, 0x440059D3u, vhgs::kHudShopMenu, 0x81B00DFBu, 0x2C790E9Cu}) {
        const int s = vhgs::hudShown(h);
        l.pages += s == 1, l.doubtful += s < 0;
    }
    l.question = question();
    vhgs::rd(vhgs::at(vhgs::kLocalPlayer), l.player);
    return l;
}
// A key or button of the game, for "press any key". Our own ones and those of Windows do not count.
bool anyKeyDown() {
    if (vhpad::g_held) return true;
    for (const int vk : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_RETURN, VK_SPACE, VK_SHIFT, VK_CONTROL, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT})
        if (keyDownRaw(vk)) return true;
    for (int vk = 'A'; vk <= 'Z'; ++vk) if (keyDownRaw(vk)) return true;
    for (int vk = '0'; vk <= '9'; ++vk) if (keyDownRaw(vk)) return true;
    for (int vk = VK_NUMPAD0; vk <= VK_NUMPAD9; ++vk) if (keyDownRaw(vk)) return true;
    return false;
}
// The launch screen's emergency file keeps both pages away too, at once and without a restart.
bool emergency() {  // asked by the script and by the page's own thread
    static std::atomic<ULONGLONG> at{0};
    static std::atomic<bool> there{false};
    const ULONGLONG now = GetTickCount64(), was = at.load();
    std::error_code ec;
    if (!was || now - was > 2000) at = now, there = std::filesystem::exists(vhlaunch::besideMenu(L"VINCO_NoLaunch.txt"), ec);
    return there;
}
void clearFrame() { overlayDirectBegin(), overlayDirectEnd(); }  // an empty frame takes the picture away
void hold(uint32_t ms) { blockGameInputFor(ms ? VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV | VH_BLOCK_MOUSE : 0u, ms); }
ui::Canvas canvasNow() { return {vhlaunch::cRect, vhlaunch::cPoly, vhlaunch::cText, vhlaunch::cImage, vhlaunch::g_backTex >= 0, nullptr, vhlaunch::blendFn()}; }
// The language, the version and the calm start screen, as the launch screen has them.
struct Speech {
    std::map<std::string, std::string> dict;
    int lang = -1;
    bool calm = false;
    void on(ui::State& s) {
        const int now = vhlang::current().load();
        if (now != lang) {
            lang = now;
            dict.clear();
            vhlang::loadWords(dataFolder(), lang, dict);
            calm = vhlaunch::number(vhlaunch::readIni(), "calm", 0, 0, 1) == 1;
        }
        s.lang = lang, s.dict = &dict, s.calm = calm;
        const std::string whole = vhcompat::kVersion;
        s.version = whole.substr(0, whole.rfind('.'));
    }
};

// ---------------------------------------------------------------------------------------------------- the loading page
// Draws S (its language is set) until the logic says it is over. EACH runs once a round: the launch screen's clicks.
void coverRun(const ui::Canvas& canvas, ui::State& s, bool ofLoad, bool whole, ULONGLONG most, const char* because, const std::function<void()>& each) {
    lg::Cover c;
    const ULONGLONG from = GetTickCount64();
    const float t0 = s.t;  // the coast moves on where it was
    const bool asksAlready = question();
    c.begin(ofLoad, from, most, asksAlready);
    c.brief = !whole;  // switched off: only till the game is there and has held for a moment
    static const char* const kPhase[] = {lg::logWord("nothing"), lg::logWord("the game to come up"), lg::logWord("the place where you stand"), lg::logWord("your first key"), lg::logWord("your display"), lg::logWord("1.5 s without a break"), lg::logWord("the end of its fade")};
    logTo("cover", std::string("up (") + because + ")" + (asksAlready ? ", the game says a question is open already" : ""));
    g_cameAt = from, g_covering = true, g_told.cut = false, g_told.wandered = 0;
    s.page = ui::COVER;
    int phase = c.phase, lastScreen = -1;
    const auto awayDown = [] { return keyDownRaw(VK_BACK) || keyDownRaw(VK_ESCAPE); };
    bool drawn = false, wasAway = awayDown(), wasAny = anyKeyDown(), wasHidden = false, wasClick = keyDownRaw(VK_LBUTTON);
    bool was[lg::Arrived::ALL] = {};
    int told = 0;
    while (c.up() && !g_stop && !vhlaunch::g_threadEnd) {
        if (each) each();
        const Look l = look();
        lg::CoverSigns g;
        g.now = GetTickCount64();
        g.screen = l.screen, g.question = l.question, g.ticks = g_told.ticks;
        g.player = g_told.player, g.loading = g_told.loading, g.fade = g_told.fade, g.fadeIn = g_told.fadeIn, g.camera = g_told.camera, g.playing = g_told.playing, g.display = g_told.display, g.talk = g_told.talk, g.cut = g_told.cut.exchange(false), g.taken = g_told.taken;
        g.prompt = vhgs::promptsShown() > 0, g.ourMenu = g_told.menu;
        const bool front = gameInFront(), away = awayDown(), any = anyKeyDown(), click = keyDownRaw(VK_LBUTTON);
        g.away = front && away && !wasAway, g.key = front && any && !wasAny;
        g.click = front && click && !wasClick && g.now - std::min<uint64_t>(g.now, vhlaunch::g_clickAt) > 500;  // the launch screen clicks "start" by itself
        wasAway = away, wasAny = any, wasClick = click;
        c.step(g);
        vhsound::said(c.leaves() ? vhquiet::NONE : vhquiet::COVER);  // silent as long as this comes round, heard from the first moment of the fade
        for (int i = 0; i < lg::Arrived::ALL; ++i) {  // when did each of them become true, and was it lost again?
            if (c.is.on[i] == was[i]) continue;
            was[i] = c.is.on[i];
            if (++told <= 60) logTo("cover", std::string(lg::Arrived::name(i, was[i])) + ", after " + seconds(g.now - from) + (c.worldAt ? " (" + seconds(g.now - c.worldAt) + " in the world)" : ""));
        }
        if (l.screen != lastScreen && c.worldAt) logTo("cover", std::string("the game shows: ") + vhlaunch::nameOf(vhgs::readScreen()) + ", after " + seconds(g.now - from));
        lastScreen = l.screen;
        if (c.phase != phase && c.up())
            logTo("cover", std::string("waits for ") + kPhase[c.phase] + ", after " + seconds(g.now - from) + (c.worldAt ? " (" + seconds(g.now - c.worldAt) + " in the world)" : "") +
                             "; game camera " + (g.camera ? "1" : "0") + ", you play " + (g.playing ? "1" : "0") + ", display " + (g.display ? "1" : "0"));
        phase = c.phase;
        if (c.hidden != wasHidden) logTo("cover", c.hidden ? "makes room for a question of the game" : "back, the question is answered"), wasHidden = c.hidden;
        if (c.shows()) {
            s.t = t0 + static_cast<float>(g.now - from) / 1000.f;
            s.coverTitle = lg::coverTitle(c), s.coverLine = lg::coverLine(c, l.screen), s.coverWaits = c.phase == lg::Cover::READY;
            if (c.phase == lg::Cover::FADING) s.coverLine = nullptr;
            s.coverKey = c.phase == lg::Cover::FADING ? nullptr : "Backspace";
            vhlaunch::g_alpha = c.alpha(g.now);
            s.wide = vhlaunch::windowWide();  // after a load nobody else has told it; and the window may have changed since the launch screen
            overlayDirectBegin();
            vhlaunch::staysBehind();
            ui::frame(canvas, s, ui::Input{});
            overlayDirectEnd();
            drawn = true;
        } else if (drawn) {
            clearFrame(), drawn = false;
        }
        Sleep(c.phase == lg::Cover::FADING ? 16 : 33);
    }
    vhlaunch::g_alpha = 1.f;
    clearFrame();
    vhsound::said(vhquiet::NONE);
    g_covering = false;
    s.coverTitle = s.coverLine = s.coverKey = nullptr, s.coverWaits = false;
    const ULONGLONG now = GetTickCount64();
    const std::string end = "gone after " + seconds(now - from) + (c.worldAt ? " (" + seconds(now - c.worldAt) + " in the world)" : ", never in the world") + " because " +
                            (c.why.empty() ? "the menu is unloaded" : c.why) + (c.pressed ? "; you pressed a key" : "");
    logTo("cover", end + "; the game's own camera went " + std::to_string(g_told.wandered.load()) + " m meanwhile");
    logTo("cover", "it took: " + lg::stages(c));
    g_held = static_cast<int>(c.held), g_backMs = -1, g_wentAt = c.worldAt ? now : 0;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_coverLog = end, g_coverGood = c.worldAt && c.why.rfind("the limit", 0) != 0;
    }
    if (g_onGone && c.worldAt) g_onGone();
}
// From the launch screen, after its "Start".
void startCover(const ui::Canvas& canvas, ui::State& s, bool autoRun, const std::function<void()>& each) {
    g_startCovered = true;
    const bool whole = vhlaunch::number(vhlaunch::readIni(), "cover", 1, 0, 1) == 1;
    coverRun(canvas, s, false, whole, autoRun ? 420000u : lg::kLimit, "a start of the game", each);
}

// ---------------------------------------------------------------------------------------------------- orders for the script
enum Order { SET_ROW, RUN_ROW, OPEN_PAGE, LEAF_PAGE, CLOSE_PAUSE, OPEN_MENU };
struct Ask {
    int what = 0, ticket = 0, arg = 0;
    uint64_t id = 0;
    double value = 0;
};
struct Answer {
    int ticket = 0;
    bool ok = false;
    std::string why;
};
struct Rows {  // what the page shows, read by the script
    std::vector<ec::Row> rows;
    std::vector<ec::Save> saves;
    bool progress = false, help = false, gameRows = false;
    uint32_t opens = 0;
    std::string clock, keys, cash, account;
    int modsOn = -1, day = -1;
    int64_t played = -1;
    vhpanel::Skin skin{};  // the colours are asked for on the script only: theme.h keeps a table without a lock
    float size = 1.f;
};
std::deque<Ask> g_orders;  // under g_lock, as the three below
std::vector<Answer> g_answers;
Rows g_rows;
bool g_rowsNew = false;
std::atomic<int> g_ticket{0};
int order(int what, int arg = 0, uint64_t id = 0, double value = 0) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_orders.push_back({what, ++g_ticket, arg, id, value});
    return g_ticket;
}
bool answered(int ticket, Answer& out) {
    std::lock_guard<std::mutex> lock(g_lock);
    for (size_t i = 0; i < g_answers.size(); ++i)
        if (g_answers[i].ticket == ticket) {
            out = g_answers[i];
            g_answers.erase(g_answers.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    return false;
}

// ---- our rows: rows of the menu, looked up by page and name (kPicks in esc_menu.h)
using ec::kPicks;
int pageOf(const ec::Pick& p) { return p.from == ec::F_SETTINGS ? SETTINGS_P : p.from == ec::F_MISC ? MISC_P : p.from == ec::F_WEATHER ? WEATHER_P : p.from == ec::F_ABOUT ? ABOUT_P : -1; }
MenuRow* rowOf(size_t i) {
    static int cache[std::size(kPicks)];
    static const bool once = [] { std::fill(std::begin(cache), std::end(cache), -1); return true; }();
    (void)once;
    const int page = pageOf(kPicks[i]);
    return page < 0 ? nullptr : rdFind(page, kPicks[i].row, cache[i]);
}
constexpr uint64_t kOurs = 1ull << 40;  // ids of our rows; the game's are 32 bit names
std::string menuKeys() { const int a = g_secondKey[actOpen], b = g_secondKey[actMenu]; return a && b ? vkName(a) + " / " + vkName(b) : vkName(a ? a : b); }
// The game's page behind each entry of ours; -1 none.
constexpr int kPage[ec::ENTRIES] = {-1, vhgame::PAGE_MAP, vhgame::PAGE_SETTINGS, vhgame::PAGE_SAVE, vhgame::PAGE_LOAD, vhgame::PAGE_PROGRESS, vhgame::PAGE_HELP, -1, -1, -1};
int64_t minutesSince(const std::string& when) {  // of "2026-12-22 14:20", the clock of this computer; -1 when it is no such time
    std::tm t{};
    if (sscanf_s(when.c_str(), "%d-%d-%d %d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min) != 5) return -1;
    t.tm_year -= 1900, t.tm_mon -= 1, t.tm_isdst = -1;
    const std::time_t then = std::mktime(&t), now = std::time(nullptr);
    return then == -1 || then > now + 60 ? -1 : static_cast<int64_t>(std::max<std::time_t>(0, now - then) / 60);
}
void readRows() {  // on the script
    Rows out;
    try {
        for (const vhgame::Setting& g : vhgame::settings()) {
            ec::Row r;
            r.id = g.key, r.area = ec::GAME, r.group = g.group;
            r.kind = g.kind == vhgame::TOGGLE ? ec::R_TOGGLE : g.kind == vhgame::CHOICE ? ec::R_CHOICE : ec::R_SLIDER;
            r.name = g.name, r.help = g.help, r.choices = g.choices, r.lo = g.lo, r.hi = g.hi, r.step = g.step, r.live = g.live;
            if (vhgame::get(g.key, &r.now)) out.rows.push_back(std::move(r));
        }
        out.gameRows = !out.rows.empty();
        std::string why;
        for (int e = 0; e < ec::ENTRIES; ++e)
            if (kPage[e] >= 0 && vhgame::canOpen(kPage[e], &why)) out.opens |= 1u << e;
        out.progress = vhgame::canOpen(vhgame::PAGE_PROGRESS, &why), out.help = vhgame::canOpen(vhgame::PAGE_HELP, &why);
        static std::vector<ec::Save> saves;  // may come from the disk: not with every reading
        static ULONGLONG savesAt = 0;
        if (g_pageUp && (!savesAt || GetTickCount64() - savesAt > 10000)) {
            saves.clear(), savesAt = GetTickCount64();
            for (const vhgame::Slot& v : vhgame::slots(&why)) saves.push_back({v.name, v.when, v.automatic, minutesSince(v.when)});
        }
        out.saves = saves;
    } catch (const std::exception&) {
        out = {};  // the game's side is left out, ours goes on
    }
    for (size_t i = 0; i < std::size(kPicks); ++i) {
        const ec::Pick& p = kPicks[i];
        ec::Row r;
        r.id = kOurs + i, r.area = ec::OURS, r.group = p.group;
        r.name = p.shown(), r.help = p.help;
        if (p.verb) r.verb = p.verb;
        if (p.special == ec::S_KEY) {
            r.kind = ec::R_ACTION, r.value = menuKeys();
        } else if (p.special == ec::S_IDLE) {
            const int idle = vhgame::idleCamera();
            if (idle < 0) continue;  // not possible in this build: not shown
            r.now = idle;
        } else {
            const MenuRow* it = rowOf(i);
            if (!it || it->held.locked) continue;
            if (it->onOff.at) r.now = *it->onOff.at ? 1 : 0;
            else if (it->oneOf.at) r.kind = ec::R_CHOICE, r.now = *it->oneOf.at, r.choices = it->oneOf.texts;
            else if (it->button.run) r.kind = ec::R_ACTION;
            else continue;
        }
        out.rows.push_back(std::move(r));
    }
    char clock[16];
    snprintf(clock, sizeof(clock), "%02d:%02d", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
    out.clock = clock, out.keys = menuKeys();
    int on = 0;
    for (const auto& m : g_lua.mods()) on += m->on;
    out.modsOn = on;
    // for the open look: what is not known stays away
    const int64_t cash = vinco::ledger::cash(), account = vinco::ledger::accountAndSavings();
    if (cash >= 0) out.cash = vinco::moneyText(cash);
    if (account >= 0) out.account = vinco::moneyText(account);
    out.day = CLOCK::GET_CLOCK_DAY_OF_WEEK(), out.played = static_cast<int64_t>(vhstats::g_total.playS / 60);
    out.skin = vhpanel::panelSkin(vhtheme::mode() == vhtheme::DARK, vhtheme::colour);
    static const float kSize[4] = {0.9f, 1.f, 1.15f, 1.3f};
    out.size = kSize[std::clamp(vhpanels::g_textSize, 0, 3)];
    std::lock_guard<std::mutex> lock(g_lock);
    g_rows = std::move(out), g_rowsNew = true;
}
void serve(const Ask& a) {  // on the script
    Answer r;
    r.ticket = a.ticket;
    const vhpanels::ByPlayer answer;  // what a row says is an answer to the player
    const ByYourHand hand;
    if (a.what == SET_ROW || a.what == RUN_ROW) {
        if (a.id < kOurs) {
            r.ok = vhgame::set(static_cast<uint32_t>(a.id), a.value, &r.why);
        } else if (const size_t i = static_cast<size_t>(a.id - kOurs); i < std::size(kPicks)) {
            if (kPicks[i].special == ec::S_IDLE) {
                r.ok = vhgame::setIdleCamera(a.value != 0, &r.why);
            } else if (MenuRow* t = rowOf(i); !t || t->held.locked) {
                r.why = "the row is not in the menu right now";
            } else if (t->onOff.at) {
                *t->onOff.at = a.value != 0;
                callRow(t->onOff.then, *t->onOff.at), r.ok = true;
            } else if (t->oneOf.at && !t->oneOf.texts.empty()) {
                *t->oneOf.at = std::clamp(static_cast<int>(a.value + 0.5), 0, static_cast<int>(t->oneOf.texts.size()) - 1);
                callRow(t->oneOf.then, *t->oneOf.at), r.ok = true;
            } else if (t->button.run) {
                const auto run = t->button.run;
                run(), r.ok = true;
            }
        }
        logTo("pause menu", (a.id < kOurs ? "the game's setting " + std::to_string(a.id) : "our row \"" + std::string(kPicks[std::min(static_cast<size_t>(a.id - kOurs), std::size(kPicks) - 1)].row) + "\"") +
                              (a.what == RUN_ROW ? ": run" : ": set to " + ec::number(a.value, 0.01)) + (r.ok ? "" : ", NOT taken: " + r.why));
    } else if (a.what == OPEN_PAGE) {
        r.ok = vhgame::canOpen(a.arg, &r.why) && vhgame::open(a.arg, &r.why);
    } else if (a.what == LEAF_PAGE) {
        r.ok = vhgame::leaf(a.arg, &r.why);
    } else if (a.what == CLOSE_PAUSE) {
        r.ok = vhgame::close(&r.why);
    } else {
        setMenuOpen(true);
        selectMenuPage(a.arg);
        r.ok = true;
    }
    std::lock_guard<std::mutex> lock(g_lock);
    if (g_answers.size() > 32) g_answers.erase(g_answers.begin());
    g_answers.push_back(std::move(r));
}

// ---------------------------------------------------------------------------------------------------- the thread
struct Runner {
    lg::Bound keys;
    lg::Mask mask;
    lg::LoadWatch loads;
    Speech speech;
    ui::State coverState;
    ec::State page;
    std::vector<ec::Pending> waiting;  // changes the script has not answered
    struct Sent { int ticket; uint64_t id; ULONGLONG at; bool run; };
    std::vector<Sent> sent;
    ULONGLONG keyAt = 0, menuAt = 0, drawnAt = 0, upSince = 0;
    bool wasPause = false;
    int neverRead = 0;
    float mouseX = 0, mouseY = 0;
    static constexpr int kKeys[] = {VK_LBUTTON, VK_RETURN, VK_ESCAPE, VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_SPACE, VK_TAB};
    static constexpr int kPads[] = {0, VK_GAMEPAD_A, VK_GAMEPAD_B, VK_GAMEPAD_DPAD_LEFT, VK_GAMEPAD_DPAD_RIGHT, VK_GAMEPAD_DPAD_UP, VK_GAMEPAD_DPAD_DOWN, 0, VK_GAMEPAD_LEFT_SHOULDER};
    bool was[std::size(kKeys)] = {};
    bool wasFront = false;
    vhbodysave::Guard saveGuard;

    void readKeys() {
        std::ifstream in(vhlayers::keyFile().file);
        keys = lg::pauseKeys(in);
        std::string list;
        for (const int vk : keys.keys) list += (list.empty() ? "" : ", ") + std::to_string(vk);
        logTo("pause menu", "the game's pause keys: " + list + (keys.from.empty() ? " (nothing in the key file: Esc)" : " (\"" + keys.from + "\" in the key file)"));
    }
    bool down(size_t i) { return keyDownRaw(kKeys[i]) || (g_told.pad && kPads[i] && vhpad::held(kPads[i])); }
    bool pauseKeyDown() {
        for (const int vk : keys.keys) if (keyDownRaw(vk)) return true;
        return g_told.pad && vhpad::held(VK_GAMEPAD_MENU);
    }
    lg::MaskSigns signs(const Look& l) {
        lg::MaskSigns m;
        m.now = GetTickCount64(), m.on = g_style == 1 && !emergency(), m.front = gameInFront();
        const bool now = pauseKeyDown();
        m.key = now && !wasPause, wasPause = now;
        if (m.key) keyAt = m.now;
        if (l.pauseMenu != 1) menuAt = 0;
        else if (!menuAt) menuAt = m.now;
        m.ourMenu = g_told.menu || vhscreens::up(), m.played = g_told.playing, m.screen = l.screen, m.pauseMenu = l.pauseMenu;
        m.pages = l.pages > 0, m.question = l.question;
        return m;
    }

    // ---- drawing
    void takeSnapshot() {
        Rows fresh;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            if (!g_rowsNew) return;
            fresh = g_rows, g_rowsNew = false;
        }
        ec::takeRows(page, std::move(fresh.rows), waiting);
        page.saves = std::move(fresh.saves), page.progress = fresh.progress, page.help = fresh.help, page.opens = fresh.opens;
        page.gameRows = fresh.gameRows, page.clock = fresh.clock, page.menuKeys = fresh.keys, page.modsOn = fresh.modsOn;
        page.cash = std::move(fresh.cash), page.account = std::move(fresh.account), page.day = fresh.day, page.played = fresh.played;
        page.skin = fresh.skin, page.size = fresh.size;
    }
    void takeAnswers() {
        const ULONGLONG now = GetTickCount64();
        for (size_t i = 0; i < sent.size();) {
            Answer a;
            const bool here = answered(sent[i].ticket, a);
            if (!here && now - sent[i].at < 60000) { ++i; continue; }
            if (here && !a.ok) page.trouble = "The change was not taken: see the log for the reason.";
            else if (here && sent[i].run && sent[i].id >= kOurs)
                if (const char* done = kPicks[std::min(static_cast<size_t>(sent[i].id - kOurs), std::size(kPicks) - 1)].done) page.done = done;
            const uint64_t id = sent[i].id;
            sent.erase(sent.begin() + static_cast<std::ptrdiff_t>(i));
            const bool more = std::any_of(sent.begin(), sent.end(), [id](const Sent& s) { return s.id == id; });
            if (!more) waiting.erase(std::remove_if(waiting.begin(), waiting.end(), [id](const ec::Pending& p) { return p.id == id; }), waiting.end());
        }
    }
    ec::Action draw(const ui::Input& in, int wheel, bool tab, bool leaving) {
        static uint32_t ticks = 0;
        static ULONGLONG tickAt = 0;
        const ULONGLONG now = GetTickCount64();
        if (g_told.ticks != ticks) ticks = g_told.ticks, tickAt = now;
        page.asleep = now - tickAt > 1500;
        speech.on(page.base);
        page.base.t = static_cast<float>(now % 600000) / 1000.f;
        page.look = g_look, page.solid = static_cast<float>(g_solid) / 10.f;
        page.base.wide = vhlaunch::windowWide();  // the page keeps its proportions on a window that is not 16:9
        const ui::Canvas canvas = canvasNow();
        overlayDirectBegin();
        const ec::Action act = ec::frame(canvas, page, in, wheel, tab, leaving);
        overlayDirectEnd();
        drawnAt = now;
        return act;
    }

    // ---- leaving our page
    // Until nothing that was pressed on our page is held any more, so that the game never sees half of it. 700 ms at most.
    void letGo() {
        const ULONGLONG from = GetTickCount64();
        while (!g_stop && GetTickCount64() - from < 700) {
            bool held = pauseKeyDown();
            for (size_t i = 0; i < std::size(kKeys); ++i) held = held || down(i);
            if (!held) break;
            hold(200);
            draw({}, 0, false, true);
            Sleep(10);
        }
        hold(0);
        Sleep(30);  // the layer looks at the keys again before ours comes
    }
    bool worldWithin(ULONGLONG ms) {
        for (const ULONGLONG from = GetTickCount64(); !g_stop && GetTickCount64() - from < ms; Sleep(8)) {
            const Look l = look();
            if (l.screen == lg::WORLD && l.pauseMenu != 1) return true;
            if (l.question || g_told.menu) return false;
            if (GetTickCount64() - drawnAt > 100) draw({}, 0, false, true);  // no input is kept back meanwhile
        }
        return false;
    }
    static void key(int vk, bool up) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = static_cast<WORD>(vk), in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
        in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0u) | ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0u);
        SendInput(1, &in, sizeof(in));
    }
    struct Press {  // let go again in every case
        int vk;
        explicit Press(int k) : vk(k) { key(vk, false); }
        ~Press() { key(vk, true); }
    };
    bool stayed = false;  // the pause did not end the last time, and our page stayed
    // Ends the game's pause: by the game's own way if the bridge knows one, else with its pause key. True: the game goes on.
    bool endPause() {
        letGo();
        mask.quiet(GetTickCount64() + 2500);
        Answer a;
        const int ticket = order(CLOSE_PAUSE);
        for (int i = 0; i < 30 && !g_stop && !answered(ticket, a); ++i) Sleep(10);
        if (a.ok) return worldWithin(6500);  // the bridge presses the game's key by itself, up to three times: none of ours beside it
        const Look l = look();
        if (l.screen == lg::WORLD && l.pauseMenu != 1) return true;
        if (l.pauseMenu != 1 || l.question || l.pages || !gameInFront()) return false;  // whatever is there now, no key of ours belongs into it
        mask.quiet(GetTickCount64() + 2500);
        if (!pauseKeyDown()) {  // still held after all: the game sees it now, a second press would open the pause again
            const Press press(lg::pressFor(keys));
            Sleep(80);
        }
        return worldWithin(1500);
    }
    void off(const std::string& why) {
        clearFrame();
        if (!g_told.menu) overlaySetMouseMode(false);  // else our menu has it now
        hold(0);
        g_pageUp = false, g_goneAt = GetTickCount64();
        logTo("pause menu", "page away after " + seconds(GetTickCount64() - upSince) + ": " + why);
    }
    void leave(const ec::Action& act) {
        if (act.what == ec::GAME_MENU) {
            letGo();
            // One of its pages was chosen, such as Save or Load (2026-12-29: "that only opens the old menu"): on to it, with ours over the way there.
            if (act.arg > ec::E_MAP && act.arg < ec::ENTRIES && kPage[act.arg] > vhgame::PAGE_MAP) {
                Answer a;
                a.why = "the script did not answer";
                const int ticket = order(LEAF_PAGE, kPage[act.arg]);
                for (int i = 0; i < 80 && !g_stop && !answered(ticket, a); ++i) {
                    if (i % 8 == 0) draw({}, 0, false, true);
                    Sleep(10);
                }
                for (const ULONGLONG from = GetTickCount64(); a.ok && !vhgame::leafed() && !g_stop && GetTickCount64() - from < 6000; Sleep(8))
                    if (GetTickCount64() - drawnAt > 100) draw({}, 0, false, true);
                if (!a.ok) logTo("pause menu", std::string("the game's page \"") + ec::kEntry[act.arg].name + "\" is yours to choose there: " + a.why);
            }
            mask.let(false, "you went to the game's own menu");
            return off(mask.why);
        }
        if (act.what == ec::OPEN) {
            const int entry = std::clamp(act.arg, 0, static_cast<int>(ec::ENTRIES) - 1);
            letGo();
            Answer a;
            a.why = "the script did not answer";
            const int ticket = order(OPEN_PAGE, kPage[entry]);
            for (int i = 0; i < 80 && !g_stop && !answered(ticket, a); ++i) {
                if (i % 8 == 0) draw({}, 0, false, true);
                Sleep(10);
            }
            logTo("pause menu", std::string("asked the game for its page \"") + ec::kEntry[entry].name + "\": " + (a.ok ? "it opens" : "not possible, " + a.why));
            bool there = false;
            // The bridge goes there with the game's own keys: out of the pause menu and into the page. Ours stays over it until then.
            for (const ULONGLONG from = GetTickCount64(); a.ok && !there && !g_stop && GetTickCount64() - from < 5000; Sleep(8)) {
                const Look l = look();
                there = l.pages > 0 || l.question;
                if (GetTickCount64() - drawnAt > 100) draw({}, 0, false, true);
            }
            mask.let(a.ok && there, a.ok ? there ? "the game's page is open" : "the game's page did not come" : "the game's own menu takes over");
            return off(mask.why);
        }
        const int then = act.what == ec::MENU ? static_cast<int>(MAIN) : act.what == ec::LIBRARY ? static_cast<int>(vhmodlib::g_mode == 0 ? MODS_LIBRARY_P : MODS_BUILTIN_P) : act.what == ec::RUN ? static_cast<int>(KEYS_P) : -1;
        const bool gone = endPause();
        if (!gone && act.what == ec::CONTINUE) {  // Esc pressed so fast that the pause opened again: our page stays, once. The second time the game's menu takes over, so nobody is locked in
            const Look l = look();
            if (l.pauseMenu == 1 && !l.pages && !l.question && !g_told.menu && gameInFront() && !stayed) {
                stayed = true;
                return logTo("pause menu", "the pause did not end: our page stays");
            }
        }
        stayed = false;
        mask.let(false, gone ? "the game goes on" : "the pause did not end: the game's own menu takes over");
        off(mask.why);
        if (then >= 0) order(OPEN_MENU, then);
    }

    // ---- one round while our page is up
    void pageRound() {
        overlaySetMouseMode(true);  // again each round: the overlay drops the wish whenever the game loses the focus
        ui::Input in;
        in.mouse = overlayMousePosition(&in.mx, &in.my);
        const bool front = gameInFront();
        bool edge[std::size(kKeys)];
        for (size_t i = 0; i < std::size(kKeys); ++i) {
            const bool d = down(i);
            edge[i] = front && wasFront && d && !was[i], was[i] = d;
        }
        wasFront = front;
        if (keyDownRaw(VK_MENU) || keyDownRaw(VK_LWIN)) edge[8] = false;  // Alt + Tab
        in.click = edge[0], in.enter = edge[1], in.esc = edge[2], in.left = edge[3], in.right = edge[4], in.up = edge[5], in.down = edge[6], in.space = edge[7];
        for (const int vk : keys.keys)  // the other pause key closes as well
            if (vk != VK_ESCAPE && keyAt && GetTickCount64() - keyAt < 20 && keyDownRaw(vk) && GetTickCount64() - upSince > 300) in.esc = true, page.page = ec::P_HOME;
        const int wheel = front ? overlayTakeMouseWheel() / WHEEL_DELTA : 0;
        hold(vhlaunch::kHoldMs);
        // Drawn when something happens, and else often enough for the coast on the first page; the open look has none.
        const ULONGLONG age = GetTickCount64() - drawnAt;
        const bool moved = in.mx != mouseX || in.my != mouseY;
        bool pressed = in.esc || wheel || jump;
        for (const bool e : edge) pressed = pressed || e;
        if (!pressed && age < (moved ? 16u : page.page == ec::P_HOME && page.look == ec::BEFORE ? 33u : 100u)) return;
        mouseX = in.mx, mouseY = in.my;
        ec::Action act;
        {
            std::lock_guard<std::mutex> lock(pageLock);
            takeAnswers();
            takeSnapshot();
            if (jump) page.sel = jumpTo.sel, page.page = jumpTo.page, page.area = jumpTo.area, ec::pickRow(page, page.area, rowIndex(jumpRow)), jump = false;
            act = draw(in, wheel, edge[8], false);
            shown.page = page.page, shown.sel = page.sel, shown.area = page.area, shown.rows = page.rows, shown.opens = page.opens, shown.look = page.look;
        }
        if (act.what == ec::NOTHING) return;
        if ((act.what == ec::SET || act.what == ec::RUN) && act.arg >= 0 && act.arg < static_cast<int>(page.rows.size())) {
            const uint64_t id = page.rows[static_cast<size_t>(act.arg)].id;
            const bool run = act.what == ec::RUN;
            if (run && id == kOurs + keyRow()) return leave(act);  // to the page with the second keys
            std::lock_guard<std::mutex> lock(pageLock);
            sent.push_back({order(run ? RUN_ROW : SET_ROW, 0, id, act.value), id, GetTickCount64(), run});
            if (!run) {
                waiting.erase(std::remove_if(waiting.begin(), waiting.end(), [id](const ec::Pending& p) { return p.id == id; }), waiting.end());
                waiting.push_back({id, act.value});
            }
            return;
        }
        if (act.what != ec::SET && act.what != ec::RUN) leave(act);
    }
    static size_t keyRow() {
        for (size_t i = 0; i < std::size(kPicks); ++i) if (kPicks[i].special == ec::S_KEY) return i;
        return std::size(kPicks);
    }
    // for the release test: what the page shows, and going to a place on it
    std::mutex pageLock;
    ec::State shown, jumpTo;
    uint64_t jumpRow = 0;
    std::atomic<bool> jump{false};
    int rowIndex(uint64_t id) const {
        for (size_t i = 0; i < page.rows.size(); ++i) if (page.rows[i].id == id) return static_cast<int>(i);
        return -1;
    }

    void round() {
        const Look l = look();
        // the load of a save
        if (l.screen == lg::WORLD && l.doubtful != neverRead) {  // pages that cannot be read while you play say nothing about a load either
            neverRead = l.doubtful;
            logTo("cover", std::to_string(neverRead) + " of the game's 10 pages cannot be read in this build");
        }
        lg::LoadSigns s;
        s.now = GetTickCount64(), s.screen = l.screen, s.pauseMenu = l.pauseMenu, s.pages = l.pages + std::max(0, l.doubtful - neverRead), s.question = l.question;
        s.ticks = g_told.ticks, s.player = l.player, s.body = g_told.body;
        const bool loading = loads.step(s);
        if (loading) logTo("cover", "a save is being loaded: " + loads.why + (g_cover ? "" : " (the row is off, no page)"));
        if (loading && g_cover && mask.phase != lg::Mask::UP && !emergency()) {
            speech.on(coverState);
            coverRun(canvasNow(), coverState, true, true, lg::kLimit, "a save is being loaded", nullptr);
            return;
        }
        // the pause menu
        if (mask.step(signs(l))) {
            if (mask.phase == lg::Mask::UP) {
                const ULONGLONG now = GetTickCount64();
                upSince = now, g_pageUp = true, ++g_timesUp;
                g_upAfterMenu = menuAt ? static_cast<int>(now - menuAt) : -1, g_upAfterKey = keyAt ? static_cast<int>(now - keyAt) : -1;
                page.page = ec::P_HOME, page.sel = mask.why == "the pause key" ? static_cast<int>(ec::E_CONTINUE) : page.sel, page.trouble.clear(), page.done.clear();
                for (size_t i = 0; i < std::size(kKeys); ++i) was[i] = true;  // what is down now was not meant for the page
                overlayTakeMouseWheel();
                logTo("pause menu", "page up, " + std::to_string(g_upAfterMenu.load()) + " ms after the game's own, because: " + mask.why);
            } else if (g_pageUp) {
                off(mask.why);
            } else if (g_style == 1 && mask.phase == lg::Mask::GAME) {
                logTo("pause menu", "the game's own stays: " + mask.why);
            }
        }
        if (mask.phase == lg::Mask::UP) pageRound();
    }
    // ---- the game's page for saving and loading while you are in a borrowed body (body_save.h)
    // Closes it with the game's pause key, and the pause menu behind it. Nothing you press reaches the page meanwhile, except in the tenth of a
    // second of our own key. Over after 10 s at the latest, and then every key is free again. True: you stand in the world.
    bool closeSavePage() {
        const auto away = [] { const Look l = look(); return !savePageUp() && l.pauseMenu != 1 && l.screen == lg::WORLD; };
        const ULONGLONG from = GetTickCount64();
        while (!g_stop && GetTickCount64() - from < 700 && (pauseKeyDown() || anyKeyDown())) hold(200), Sleep(10);
        for (int i = 0; i < 4 && !g_stop && !away() && !question() && gameInFront(); ++i) {
            hold(0);
            Sleep(30);  // the layer looks at the keys again before ours comes
            mask.quiet(GetTickCount64() + 2500);
            {
                const Press press(lg::pressFor(keys));
                Sleep(80);
            }
            // Two seconds, so that no second key opens the pause again while it fades; less when only the first of two pages has gone.
            ULONGLONG pageGone = 0;
            for (const ULONGLONG pressed = GetTickCount64(); !g_stop && !away() && GetTickCount64() - pressed < 2000; Sleep(10)) {
                hold(200);
                if (savePageUp()) pageGone = 0;
                else if (!pageGone) pageGone = GetTickCount64();
                else if (GetTickCount64() - pageGone > 900) break;
            }
        }
        hold(0);
        return away();
    }
    void watchSave() {
        vhbodysave::Signs s;
        s.foreign = g_bodySave.foreign, s.canReturn = g_bodySave.canReturn;
        s.page = s.foreign && savePageUp(), s.front = gameInFront(), s.question = s.page && question();
        const vhbodysave::Act act = saveGuard.step(s);
        if (act == vhbodysave::Act::nothing) return;
        if (act == vhbodysave::Act::warn) return logTo("borrowed body", "the game's page for saving is open and stays open"), void(g_bodySave.came = BodySave::WARNED);
        const ULONGLONG from = GetTickCount64();
        const bool gone = closeSavePage();
        logTo("borrowed body", std::string("the game's page for saving ") + (gone ? "was closed" : "did NOT close") + ", " + seconds(GetTickCount64() - from));
        g_bodySave.came = gone ? BodySave::CLOSED : BodySave::STAYED;
    }
    void run() {
        while (!g_stop && !vhlaunch::g_threadDone) Sleep(50);  // the launch screen draws with the same means
        if (g_stop || !vhlaunch::canDraw()) return;
        readKeys();
        // A start without our launch screen, or one that was left with Esc: the page comes as soon as the game's scripts run.
        const int first = look().screen;  // the game is loading; its start screen or its pause menu is not covered
        if (g_cover && !g_startCovered && (first == lg::PAUSED || first == lg::SYSTEM_PAUSE) && !emergency()) {
            speech.on(coverState);
            coverRun(canvasNow(), coverState, false, true, lg::kLimit, "a start of the game, without the launch screen", nullptr);
        }
        while (!g_stop) {
            round();
            watchSave();
            vhscreens::watch();  // a screen of a mod whose script stands still
            Sleep(mask.phase == lg::Mask::UP ? 12 : g_style == 1 ? 10 : 50);
        }
        if (g_pageUp) off("the menu is unloaded");
    }
};
Runner* g_runner = nullptr;  // lives as long as the thread; the release test looks at it
DWORD WINAPI escThread(LPVOID) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&escThread), &self);
    {
        static Runner runner;
        g_runner = &runner;
        try {
            runner.run();
        } catch (const std::exception& e) {
            logTo("pause menu", std::string("the page stopped: ") + e.what());
            if (vhlaunch::canDraw()) hold(0), clearFrame();
            if (g_pageUp && !g_told.menu) overlaySetMouseMode(false);  // the page had the pointer: back to the game with it, as off() does
            g_pageUp = g_covering = false;
            vhsound::said(vhquiet::NONE);
        }
        g_runner = nullptr;
    }
    g_running = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
void shutdown() {
    vhsound::shutdown();  // the game is heard again first
    g_stop = true;
    for (int i = 0; i < 100 && g_running; ++i) Sleep(10);
}
bool takesKeys() { return g_pageUp; }  // no hotkey of a mod or a row while our page has the keyboard

// ---------------------------------------------------------------------------------------------------- the script's part
void addRows() {  // under "Launch screen at start"; menu.cpp stays as it is
    auto& rows = g_book.sheets[SETTINGS_P].rows;
    size_t at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].caption == "Loading page until you play") return;  // already there
        if (rows[i].caption == "Launch screen at start") at = i + 1;
    }
    std::vector<MenuRow> add;
    add.push_back(onOff("Loading page until you play", &g_cover, [](bool on) { vhlaunch::changeIni({{"cover", on ? "1" : "0"}}); }).explain(
                            "ON: after Start the loading page stays until you stand in the game and your widgets are there, and it comes by itself when "
                            "you load a saved game. It says what it waits for, and stays 1.5 s longer than that, so that nothing of the game's own loading page is seen. When the game waits for your first key, it says so. Scenes, questions "
                            "and menus of the game are never covered, Backspace or Esc takes the page away, and it goes by itself after three minutes in any case. "
                            "OFF: it goes 3 s after the game is there, and does not come when you load. Kept in VINCO_Launch.ini. Confirmed in game 2026-12-23 "
                            "at the start, loading a saved game is in testing."));
    add.push_back(onOff("Silent while loading", &g_silent, [](bool on) { vhlaunch::changeIni({{"silent", on ? "1" : "0"}}), vhsound::turn(on); }).explain(
                            "ON: the game makes no sound while the launch screen or the loading page is up, and is heard again as soon as the page "
                            "goes. Only the game's own entry in Windows' mixer is switched, never the volume of anything else, and a game you muted "
                            "yourself stays muted. If the game ends in between, the next start switches it on again first. Works at once. Kept in "
                            "VINCO_Launch.ini. Confirmed in game 2026-12-22."));
    add.push_back(oneOf("VINC\xC3\x98 pause menu", &g_style, {"The game's own", "New"}, [](int i) { vhlaunch::changeIni({{"pausepage", std::to_string(i)}}); }).explain(
                            "New: when you pause, a page of VINC\xC3\x98 lies over the game's pause menu, with Continue, Map, Settings, Save, Load, this menu and "
                            "the mod library. Settings has the game's and the most used ones of VINC\xC3\x98 side by side. Map, saving, loading and leaving the "
                            "game stay on the game's own pages, and what is not known shows the game's own menu. The game's own: nothing changes. "
                            "Switches at once. Kept in VINCO_Launch.ini. Confirmed in game 2026-12-23."));
    add.push_back(oneOf("Look of the pause page", &g_look, {"See-through", "As before"}, [](int i) { vhlaunch::changeIni({{"pauselook", std::to_string(i)}}); }).explain(
                            "How the pause page of VINC\xC3\x98 looks when the row above is on New. See-through: you go on seeing the game behind it, with the "
                            "entries at the left and a card with your money, your play time and your saved games. As before: the page with the coast. Both can do "
                            "the same, with the same keys. It takes the panel colours and the panel text size. Works at once. Kept in VINCO_Launch.ini. "
                            "In testing: not yet seen in the game."));
    add.push_back(oneOf("How solid the pause page is", &g_solid, {"0 %", "10 %", "20 %", "30 %", "40 %", "50 %", "60 %", "70 %", "80 %", "90 %", "100 %"},
                        [](int i) { vhlaunch::changeIni({{"pausesolid", std::to_string(i)}}); }).explain(
                            "The ground of the see-through pause page: how much of the game it covers. Behind words it is always denser, so that they stay "
                            "readable. Choose more when the game's own pause menu shows through. High contrast keeps it dense. Kept in VINCO_Launch.ini. In testing."));
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), add.begin(), add.end());
}
void watchCamera() {  // while the loading page is up: does the game's own picture jump?
    static Vector3 last{};
    static ULONGLONG lastAt = 0;
    static float way = 0.f;
    const ULONGLONG now = GetTickCount64();
    const Vector3 at = CAM::GET_FINAL_RENDERED_CAM_COORD();
    if (lastAt && now - lastAt < 200 && !g_told.fade && !g_told.loading) {
        const float d = std::hypot(at.x - last.x, at.y - last.y, at.z - last.z);
        way += d;
        if (d > 8.f) g_told.cut = true;
        g_told.wandered = static_cast<int>(way);
    } else if (now - lastAt > 5000) {
        way = 0.f;
    }
    last = at, lastAt = now;
}
// Everything the game can be asked about loading, a line whenever an answer changes, while the page is up and for 10 s after
// it: which of them is honest while the game's loading screen is still drawn? (Seen for 1 to 2 s after the first "in game".)
bool framesStand() {  // the garages ask this too: two ticks on one frame of the game
    static int last = -1, still = 0;
    const int frame = MISC::GET_FRAME_COUNT();
    still = frame == last ? still + 1 : 0, last = frame;
    return still >= 2;
}
void tellSigns(bool stand) {
    static int was[10];
    static int lines = 0;
    static uint64_t page = 0;
    if (page != g_cameAt) page = g_cameAt, lines = 0, std::fill(std::begin(was), std::end(was), -1);
    const struct { const char* name; bool now; } signs[] = {
        {lg::logWord("loading screen"), DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE}, {lg::logWord("faded out"), CAM::IS_SCREEN_FADED_OUT() != FALSE},
        {lg::logWord("fading out"), CAM::IS_SCREEN_FADING_OUT() != FALSE}, {lg::logWord("fading in"), CAM::IS_SCREEN_FADING_IN() != FALSE},
        {lg::logWord("faded in"), CAM::IS_SCREEN_FADED_IN() != FALSE}, {lg::logWord("game camera"), CAM::IS_GAMEPLAY_CAM_RENDERING() != FALSE},
        {lg::logWord("cinema camera"), CAM::IS_CINEMATIC_CAM_RENDERING() != FALSE}, {lg::logWord("player playing"), PLAYER::IS_PLAYER_PLAYING(PLAYER::GET_PLAYER_INDEX()) != FALSE},
        {lg::logWord("player switch"), STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() != FALSE}, {lg::logWord("frames stand still"), stand}};
    for (size_t i = 0; i < std::size(signs); ++i) {
        if (was[i] == static_cast<int>(signs[i].now)) continue;
        was[i] = signs[i].now;
        if (++lines <= 80) logTo("cover", std::string("the game answers: ") + signs[i].name + (signs[i].now ? " yes" : " no") + ", after " + seconds(GetTickCount64() - g_cameAt));
    }
}
bool watchAfter() {  // true while it watches: for 10 s after the loading page went: did it go too early?
    static lg::After after;
    const ULONGLONG now = GetTickCount64();
    if (g_wentAt.exchange(0)) after.begin(now);
    if (!after.runs()) return false;
    const Look l = look();
    const std::string news = after.step(now, l.screen, DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE, CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT(), l.pauseMenu == 1 || l.pages > 0 || g_open);
    if (!news.empty()) logTo("cover", news);
    if (!after.runs()) g_backMs = after.first < 0 ? -2 : after.first;
    return true;
}
void tick() {  // at the end of every script tick, after everything of ours was drawn
    const uint32_t n = ++g_told.ticks;
    if (n == 1) {
        const auto ini = vhlaunch::readIni();
        g_cover = vhlaunch::number(ini, "cover", 1, 0, 1) == 1;
        g_style = vhlaunch::number(ini, "pausepage", 0, 0, 1);
        g_look = vhlaunch::number(ini, "pauselook", ec::OPEN_LOOK, ec::OPEN_LOOK, ec::BEFORE);
        g_solid = vhlaunch::number(ini, "pausesolid", 7, 0, 10);
        if (vhgs::ready()) {
            g_running = true;
            if (HANDLE t = CreateThread(nullptr, 0, escThread, nullptr, 0, nullptr)) CloseHandle(t);
            else g_running = false;
        }
        g_silent = vhlaunch::number(ini, "silent", 1, 0, 1) == 1;
    }
    if (n % 120 == 1) addRows();  // again now and then: the pages may have been built anew
    const bool plays = vhgs::playing(), clear = !vhgs::gameScreen();
    const Ped p = me();
    g_told.body = p.valid() ? p.a * 1099511628211ull ^ p.b : 0;
    g_told.player = p.valid(), g_told.playing = plays && clear, g_told.display = plays && clear && !g_restorePending;
    g_told.menu = static_cast<bool>(g_open), g_told.pad = g_padMenu, g_told.taken = vhback::holdsPage();
    if (g_covering) {
        const bool stand = framesStand();
        g_told.loading = DLC::GET_IS_LOADING_SCREEN_ACTIVE() || stand;  // these two are what the garages ask (lotsMustRest in menu.cpp)
        g_told.fade = CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT();
        g_told.fadeIn = CAM::IS_SCREEN_FADING_IN() != FALSE;
        g_told.camera = !vhgs::ownCamera() && CAM::IS_GAMEPLAY_CAM_RENDERING() && !CAM::IS_CINEMATIC_CAM_RENDERING();
        g_told.talk = vhgs::conversationUp();
        watchCamera();
        tellSigns(stand);
    } else if (watchAfter()) {
        tellSigns(framesStand());
    }
    std::deque<Ask> todo;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        todo.swap(g_orders);
    }
    for (const Ask& a : todo) serve(a);
    static ULONGLONG read = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_style == 1 && (!todo.empty() || now - read > (g_pageUp ? 300u : 3000u))) read = now, readRows();
}
}  // namespace vhesc
