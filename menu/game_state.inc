// game_state.inc (2026-12-19) - what the game shows (pause, shop, message box), a small weather widget, parked-car and
// scenario-people density, the game camera's field of view and teleport on a map click. Game build 1.0.2.1 only.
//
// Addresses and offsets are facts about this one build, checked before their first use (gate). The field of view changes
// one store instruction into a jump to a stub, and only the final frame is widened (fov_stub.asm, vhFovFilter below).
// All reads here are SEH-guarded direct reads of the game image's own data: no VirtualQuery in a loop, at most every
// 250 ms for the screen state and once a second for the widget.
#include <intrin.h>
}  // namespace
#include "../sdk/vinco/values.h"
#include "cruise_core.h"
#include "forward/M3.state.h"
#include "game/image.h"
#include "parts_read.h"
#include "more_widgets_core.h"
#include "route_path.h"
#include "shape_core.h"
#include "features/weather_care.h"  // whether a mission runs
namespace {

extern "C" void vhFovStub();
extern "C" uint64_t vhFovReturn;
float luaDimNow();  // platform_pages.inc

namespace vhgs {
uint8_t* g_image = nullptr;

bool ready() {
    static int state = 0;
    if (state == 0) {
        state = -1;
        if (vhcompat::known() && getGameBase()) {
            g_image = static_cast<uint8_t*>(getGameBase());
            state = 1;
        }
    }
    return state == 1;
}
uint64_t at(uint32_t rva) { return reinterpret_cast<uint64_t>(g_image) + rva; }
bool pointerOk(uint64_t p) { return vhwallet::plausiblePointer(p); }

// One SEH-guarded read of a plain value or of a block of them (no C++ object in this frame).
template <typename T>
bool rd(uint64_t address, T& out) {
    static_assert(std::is_trivially_copyable_v<T>);
    DWORD code = 0;
    __try {
        if constexpr (std::is_scalar_v<T>) out = *reinterpret_cast<const volatile T*>(address);
        else std::memcpy(&out, reinterpret_cast<const void*>(address), sizeof(T));
        return true;
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
        return false;
    }
}
bool bytesAt(uint64_t address, const uint8_t* want, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        uint8_t b = 0;
        if (!rd(address + i, b) || b != want[i]) return false;
    }
    return true;
}

// ---- Screen state: the game's pause flags and the parts of its display (M3.state.h; tests/screentest.cpp) -----------
using vhstate::kExtraPause, vhstate::kHudPauseMenu, vhstate::kHudShopMenu, vhstate::kLocalPlayer, vhstate::kMenuPause, vhstate::kModalMgr, vhstate::kSysPause,
    vhstate::kUiFrontend, vhstate::kUserPause;

// Is this part of the game's own display up? 1 yes, 0 no, -1 cannot tell. Any thread.
int hudShown(uint32_t hash) { return ready() ? vhstate::partShown(vinco::image::copyOut, at(0), hash) : -1; }
// What covers the world now, null: nothing. Any thread; the words are compared in other files.
const char* readScreen() { return ready() ? vhstate::coveredBy(vinco::image::copyOut, at(0)) : nullptr; }

// The world stands still: one of the game's pause flags is set and its own clock has not moved for a quarter of a second.
// Both have to hold, so neither a flag that stays set nor a frozen mission timer alone stops the mods.
bool worldStands() {
    static int clock = -1, logs = 0;
    static ULONGLONG moved = 0, flagged = 0;
    static bool was = false, told = false;
    const ULONGLONG now = GetTickCount64();
    const int timer = MISC::GET_GAME_TIMER();
    if (timer != clock) clock = timer, moved = now;
    bool flag = false;
    if (ready())
        for (const uint32_t rva : {kUserPause, kMenuPause, kSysPause}) {
            uint8_t v = 0;
            flag = flag || (rd(at(rva), v) && v != 0);
        }
    if (!flag) flagged = 0;
    else if (!flagged) flagged = now;
    const bool still = flag && now - moved >= 250;
    if (still != was && logs < 12) {
        ++logs;
        logLine(still ? "VINCO: the game stands still, the mods' clock too" : "VINCO: the game goes on, the mods' clock too");
    }
    if (flagged && !still && !told && now - flagged > 5000) {
        told = true;
        logLine("VINCO: a pause flag is set for 5 s while the game's clock runs on: the mods keep running");
    }
    return was = still;
}

// A page of ours covers the whole screen: the one over the pause menu, or one of the setup that the release test shows over the game. Then no
// display and no mark of a mod may lie on it.
ULONGLONG g_pageOverAt = 0;  // when it was drawn last
bool pageOver() { return (g_pageOverAt && GetTickCount64() - g_pageOverAt < 200) || ::vhesc::takesKeys() || ::vhscreens::up(); }
const char* g_screen = nullptr;
ULONGLONG g_screenAt = 0;
int g_screenLogs = 0;
// What the game shows over the world, nullptr in the world. Cached for 250 ms; changes are logged (first 40).
const char* gameScreen() {
    if (!ready()) return nullptr;
    const ULONGLONG now = GetTickCount64();
    if (now - g_screenAt < 250) return g_screen;
    g_screenAt = now;
    const char* s = readScreen();
    if (s != g_screen && (!s || !g_screen || strcmp(s, g_screen) != 0) && g_screenLogs < 40) {
        ++g_screenLogs;
        logLine((std::string("VINCO: game screen: ") + (s ? s : "world")).c_str());
    }
    g_screen = s;
    return s;
}
// The same with our own pages: what covers the world, so that nothing of ours belongs on it.
const char* screen() { return ::vhscreens::up() ? "shop menu" : pageOver() ? "a page of ours" : gameScreen(); }  // a screen of a mod is a shop to everybody

// ---- Playing or watching (2026-12-21, reported by a player: the speedometer stood in the opening shots of a load) ----
// Widgets show only once the player really plays: after a load (or a character switch) that is when the game's own camera is
// back and the character has moved a metre. During a scene, a fade or the cinema camera they go, and come back by themselves.
// IS_GAMEPLAY_CAM_RENDERING counts only once it was seen true in this session, so a native that never answers cannot keep
// the widgets away; until then a movement key (or a minute of playing) has to prove it. Our own cameras are no scene.
// Except those of the studios: there the widgets have to stay away, so playing() says no. Whoever wants to know whether something may be
// done while a studio films (2026-12-24: no part could be fitted in the weapon studio) asks host::away(), host_side.inc.
struct { ULONGLONG at = 0, since = 0, camSince = 0, waitSince = 0; bool waitTold = false; bool entered = false, film = true, camSeen = false, sitSeen = false, anchored = false; Ped who; Vector3 from{}; int logs = 0; } g_stage;
void stageLog(const char* what) {
    if (g_stage.logs >= 40) return;
    ++g_stage.logs;
    char b[160];
    snprintf(b, sizeof(b), "VINCO: widgets: %s (game camera %d, cinema camera %d)", what,
             CAM::IS_GAMEPLAY_CAM_RENDERING() ? 1 : 0, CAM::IS_CINEMATIC_CAM_RENDERING() ? 1 : 0);
    logLine(b);
}
extern int g_rearHandle;  // the reversing camera, hud_widgets.inc
bool g_testCamera = false;  // the release test's own camera (release_mirror.inc)
// A take of a camera ride that keeps displays on the screen. The camera is no reason then to put them away.
bool rideKeeps() { const auto s = vinco::viewing::rideShows(); return s == vinco::film::Shows::displays || s == vinco::film::Shows::all; }
bool rideBlack() { return rideKeeps() && ::luaDimNow() > 0.99f; }        // the black moment at both ends of such a take: black, whatever lies over it
bool rideBare() { return vinco::viewing::quietRide() || rideBlack(); }    // nothing of ours now
bool rideNoNotes() { return rideBare() || vinco::viewing::rideShows() == vinco::film::Shows::displays; }  // no message, question or prompt
bool ownCamera() { return g_freecam || g_wideFov || g_rearHandle >= 0 || g_testCamera; }  // 2026-12-22: the reversing camera counts too
bool playing() {
    auto& s = g_stage;
    const ULONGLONG now = GetTickCount64();
    if (now - s.at < 100) return s.entered && !s.film;
    s.at = now;
    const Ped p = me();
    if (!p.valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || !(p == s.who)) {
        if (s.entered) stageLog("away until you play again (load or another character)");
        s.entered = s.anchored = false;
        s.camSince = s.waitSince = 0, s.waitTold = false;
        s.film = true;
        s.who = p;
        return false;
    }
    static ULONGLONG ownUntil = 0;  // the game's camera needs a moment to report itself after one of ours has gone
    if (ownCamera()) ownUntil = now + 1000;
    const bool own = now < ownUntil;
    const bool cam = CAM::IS_GAMEPLAY_CAM_RENDERING() != FALSE;
    if (cam && !own) s.camSeen = true;
    const bool film = CAM::IS_SCREEN_FADED_OUT() || (!own && (CAM::IS_CINEMATIC_CAM_RENDERING() || (s.camSeen && !cam)));
    if (film != s.film && s.entered) stageLog(film ? "away, a scene or the cinema camera" : "back, the scene is over");
    s.film = film;
    if (s.entered) return !film;
    if (film || gameScreen()) { s.anchored = false, s.camSince = 0; return false; }  // measured from the first moment of real play
    // 2026-12-21, reported: after a load the widgets took minutes, because they waited for a step and the player stood still
    // (in the menu, in a car). The game's own camera on the character for three seconds without a break is play as well.
    if (cam && !own) { if (!s.camSince) s.camSince = now; } else s.camSince = 0;
    if (s.camSince && now - s.camSince >= 3000) {
        s.entered = true;
        stageLog("shown, the game's camera has been on you for 3 s");
        return true;
    }
    if (!s.waitSince) s.waitSince = now;
    if (!s.waitTold && now - s.waitSince > 15000) s.waitTold = true, stageLog("still waiting after 15 s of play for a step or the game's camera");
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const float dx = at.x - s.from.x, dy = at.y - s.from.y, moved = std::sqrt(dx * dx + dy * dy);
    if (!s.anchored || moved > 30.f) {  // the game placing the character is no step
        s.anchored = true, s.from = at, s.since = now;
        return false;
    }
    if (moved < 1.f) return false;
    bool sure = s.camSeen || now - s.since > 60000;
    for (const int vk : std::initializer_list<int>{'W', 'A', 'S', 'D', VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT}) sure = sure || keyHeld(vk);
    if (!sure) return false;
    s.entered = true;
    stageLog("shown, you are playing");
    return true;
}
bool sceneRuns() { return !playing() && g_stage.entered && g_stage.film; }  // a scene or the cinema camera, not a load
// Of those only the idle camera (it comes by itself without a key for a while) and the cinema camera you call in a car: they film what goes
// on anyway. No scene, no black screen. The first native is the idle camera, whatever our table calls it (see idleFilm in release_test.inc).
bool onlyFilmed() {
    return sceneRuns() && !CAM::IS_SCREEN_FADED_OUT() && (CAM::IS_CINEMATIC_FIRST_PERSON_VEHICLE_INTERIOR_CAM_RENDERING() || CAM::IS_CINEMATIC_CAM_RENDERING());
}
// The game's HUD phase also carries its pause menu, map, shops, weapon wheel and what a scene shows (2026-12-21, reported:
// with the HUD hidden neither menu nor map appeared). What has to be drawn of the hidden phases right now, asked fresh every
// frame. A second report the same day: the minimap flashed up whenever the pause menu closed, because the menu's record
// says "open" a little longer than the game is paused. So in a pause both phases hang on the game's pause byte itself
// (gate, checked by the hook at the moment of drawing), and the closing after it draws nothing. The minimap is only
// ever drawn in a pause. Our own menu may pause the game too: that alone keeps the HUD hidden.
// The key prompts of the game (2026-12-22, reported: with the HUD hidden no key showed when a person grabbed the player, and
// nobody could be talked to, because the prompts are drawn in the HUD phase too). The game keeps a list of its
// prompts; which of them stand on the screen says features/game_hints.h. While there is one,
// the phase is drawn again, so the prompt is seen; a moment longer so that nothing flickers.
int g_gamePrompts = 1;  // 0 never, 1 draw the game's HUD while it asks for a key
bool everyHint(std::vector<vinco::gamehints::Hint>& out) {  // also those with a grey key, "(full)"; false: not readable
    return ready() && vinco::gamehints::shown(reinterpret_cast<uint64_t>(g_image), [](uint64_t a, auto& v) { return rd(a, v); }, out, true);
}
bool offeredActions(std::vector<vinco::gamehints::Offer>& out) {
    return ready() && vinco::gamehints::offers(reinterpret_cast<uint64_t>(g_image), [](uint64_t a, auto& v) { return rd(a, v); }, out);
}
const std::vector<vinco::gamehints::Hint>* gameHints() {  // those whose key does something; null: not readable
    static std::vector<vinco::gamehints::Hint> list;
    static ULONGLONG at = 0;
    static bool good = false;
    if (!ready()) return nullptr;
    if (const ULONGLONG now = GetTickCount64(); now != at) at = now, good = vinco::gamehints::shown(reinterpret_cast<uint64_t>(g_image), [](uint64_t a, auto& v) { return rd(a, v); }, list);
    return good ? &list : nullptr;
}
// The pickup hint in our look (menu/notes.inc draws it). Only on foot with keyboard and mouse, never in a mission: there the game speaks for itself.
bool g_pickupLook = false;      // View > Pickup hint in our look
bool g_pickupDrawn = false;  // ours was on the screen in the last frame
vinco::gamehints::TakeOver g_pickup;
const char* pickupWhose() { return !g_pickupLook ? "off" : g_pickup.left() ? "left" : g_pickup.held() && g_pickupDrawn ? "ours" : "game"; }  // for the tests (T.hints)
void hidePickup(bool on) { PLAYER::_MODIFY_PLAYER_UI_PROMPT(PLAYER::GET_PLAYER_INDEX(), joaat("player_action_entity_interaction_pickup"), 0, on ? TRUE : FALSE); }
std::string pickupHint(bool free) {  // free: nothing of ours stands there
    static std::string said;
    const ULONGLONG now = GetTickCount64();
    const bool drawn = g_pickupDrawn;
    g_pickupDrawn = false;
    static vinco::gamehints::Standing standing;
    const Ped mine = me();
    if (!g_pickupLook || !ready() || !mine.valid()) return standing.forget(), g_pickup.end(hidePickup), std::string();
    vinco::gamehints::Action a;
    const bool read = vinco::gamehints::action(reinterpret_cast<uint64_t>(g_image), joaat("player_action_entity_interaction_pickup"), [](uint64_t at, auto& v) { return rd(at, v); }, a);
    const char* const against = !free ? "something of ours or the game's stands there" : myVehicle().valid() ? "you are in a vehicle" : vhports::wfix::missionNow() != 0 ? "a mission, or not known"
                                : vhpad::inUse() ? "you play with the pad" : nullptr;
    const bool allowed = read && !against;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(mine, FALSE);
    const bool still = standing.tick(now, at.x, at.y, at.z, headingDeg(mine), CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f));
    const std::string text = g_pickup.tick(now, allowed, a, drawn, still, keyHeld('F'), hidePickup);
    static int logs = 0;
    std::string is = !read ? "not readable" : !a.there ? "none" : a.text + (a.stands ? ", stands" : a.grey ? ", stands with a grey key: cannot be used now" : ", not shown, reason " + std::to_string(a.why));
    is += g_pickup.left() ? std::string("; left to the game, its key does nothing while its hint is hidden") : g_pickup.held() ? std::string("; hidden, ours stands") : a.stands && against ? std::string("; left to the game: ") + against : a.stands && !still ? std::string("; left to the game until you stand still") : a.stands && g_pickup.rests() ? std::string("; left to the game until your next step") : std::string();
    if (is != said && logs < 60) ++logs, said = is, logLine(("VINCO: pickup hint: " + is).c_str());
    return text;
}
void pickupStop() { g_pickup.end(hidePickup); }
int promptsShown() {
    const auto* const list = gameHints();
    return list ? static_cast<int>(list->size()) : -1;
}
int g_keyGames = 0;  // 0 its display stands meanwhile, 1 the menu presses the key as well
vinco::gamehints::KeyGame g_keyGame;
bool keyGameUp(ULONGLONG now) {
    static Vector3 at{};
    static bool was = false;
    const Ped p = me();
    if (!p.valid()) return false;
    int key = 0;
    for (const int vk : {0x45, 0x52, 0x46, 0x51, VK_SPACE, VK_RETURN, VK_LBUTTON})  /* E R F Q */ if (!key && gameInFront() && keyDownRaw(vk)) key = vk;
    const Vector3 here = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    if (!g_keyGame.up()) at = g_keyGame.waits() ? at : here;
    const auto* const list = gameHints();
    const Vehicle car = myVehicle();
    const bool up = g_keyGame.tick(now, list, key, distanceBetween(at, here), car.valid() && ENTITY::GET_ENTITY_SPEED(car) > 4.f);
    if (up != was) logLine(up ? ("VINCO: a game of one key began with " + vkName(g_keyGame.with()) + ": the game's display stands meanwhile").c_str() : "VINCO: the game of one key is over");
    return was = up;
}
bool promptUp() {
    static ULONGLONG until = 0, since = 0;
    static int last = 0, logs = 0;
    const ULONGLONG now = GetTickCount64();
    const int n = promptsShown();
    if (n != last && logs < 40) {
        ++logs;
        std::string b = n < 0 ? "VINCO: game prompts: not readable" : "VINCO: game prompts: " + std::to_string(n) + " shown";
        if (n > 0) for (const auto& h : *gameHints()) b += ", " + h.text;
        logLine(b.c_str());
    }
    last = n;
    if (n > 0) { if (!since) since = now; until = now + 350; }
    else if (now >= until) since = 0;
    const bool game = keyGameUp(now);
    return g_gamePrompts && (now < until || game);
}
// Conversations of the story while you play (2026-12-22, asked for): their subtitles are drawn by the game in the HUD phase, so
// with the HUD hidden they were gone outside of scenes. While the game plays a conversation the phase is drawn, and 1.2 s longer
// for the gap between two lines. A conversation that is said to run for ten minutes without a break is taken for a wrong answer.
bool conversationUp() {
    static const bool any = nativeExists(0x0FE6A1905D353621ull) != FALSE, own = nativeExists(0x338F7B0B33655E72ull) != FALSE;
    static ULONGLONG next = 0, until = 0, since = 0;
    static bool was = false;
    static int logs = 0;
    const ULONGLONG now = GetTickCount64();
    if (now >= next) {
        next = now + 100;
        const Ped p = me();
        const bool talks = p.valid() && ((any && AUDIO::_IS_ANY_CONVERSATION_PLAYING(FALSE)) || (own && AUDIO::IS_SCRIPTED_SPEECH_PLAYING(p)));
        if (talks) { if (!since) since = now; until = now + 1200; }
        else if (now >= until) since = 0;
    }
    const bool up = now < until && !(since && now - since > 600000);
    if (up != was && logs < 40) ++logs, logLine(up ? "VINCO: a conversation of the game runs: its subtitles are drawn" : "VINCO: the game's conversation is over");
    return was = up;
}
struct GamePhases { bool hud = false, radar = false; const uint8_t* gate = nullptr; };
int missionRuns();
bool missionMayRun();     // hud_scene.inc, both
bool g_gameMapUp = false;  // the hidden small map is drawn right now, for a mission
// The two layers the player hid by hand come back while a mission runs, since only they show its objective, and when he dies or is
// arrested. What a mod hid, the mod brings back: "Game HUD automatic" has a switch for it. While the mods stand still the menu does it for
// them. When the menu goes, the hook draws both again.
const char* theEnd() {
    const Ped p = me();
    if (!p.valid()) return nullptr;
    return ENTITY::IS_ENTITY_DEAD(p) ? "you died" : PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) ? "you are being arrested" : nullptr;
}
GamePhases gamePhases() {
    static int logs = 0;
    static bool was = false, wasMap = false, paused = false;  // paused: the game's own screen was up in a pause and has not closed yet
    static ULONGLONG closing = 0;
    GamePhases out;
    const ULONGLONG now = GetTickCount64();
    const char* why = nullptr;
    if (!ready()) {
        out.hud = true;
        return out;
    }
    bool menu = false, other = false;
    static vhstate::PartsRead parts(vinco::image::copyOut);  // the game's list of parts once a frame for all twelve questions below
    parts.again(at(0));
    for (const uint32_t h : {kHudPauseMenu, 0x8646B488u, 0x72417E17u, 0xD18A333Eu, 0x40F57733u, 0x89979773u, 0xA053BDA2u})
        menu = menu || parts.shown(h) == 1;  // pause menu, map, settings, help, progress, store, credits
    for (const uint32_t h : {kHudShopMenu, 0x81B00DFBu, 0x2C790E9Cu}) other = other || parts.shown(h) == 1;  // shop, cash machine, weapon wheel
    const char* const s = parts.coveredBy();
    uint8_t sys = 0;
    rd(at(kSysPause), sys);
    // Reported 2026-12-22: the HUD stood on the screen for the first seconds of a session ("paused", then "not playing").
    // Until the player has played after a load only a real screen of the game or a prompt brings it back, or a scene that
    // goes on for 20 s (its subtitles).
    static ULONGLONG filmSince = 0;
    const bool started = g_stage.entered;
    if (started || !g_stage.film || DLC::GET_IS_LOADING_SCREEN_ACTIVE()) filmSince = 0;
    else if (!filmSince) filmSince = now;
    const bool longScene = filmSince && now - filmSince > 20000;
    if (sys && (menu || other || (!g_open && started))) {
        why = "a screen of the game is open";
        paused = true, closing = 0;
        out.hud = out.radar = true;
        out.gate = reinterpret_cast<const uint8_t*>(at(kSysPause));
    } else {
        if (paused && !closing) closing = now;
        if (paused && ((!menu && !s && playing()) || now - closing > 1200 || CAM::IS_SCREEN_FADED_OUT())) paused = false;
        if (!paused || other) {
            if (menu || other) why = "a screen of the game is open";
            else if (promptUp()) why = "the game asks for a key";
            else if (conversationUp() && (missionMayRun() || PED::IS_PED_RUNNING_MOBILE_PHONE_TASK(me(), FALSE))) why = "a conversation";  // not for talk on the street: its subtitles share one layer with the bars and the map
            else if (s && !(g_open && sys) && (started || strcmp(s, "message box") == 0)) why = s;
            else if (!playing() && (started || longScene)) why = "a scene";
        }
        out.hud = why != nullptr;
        const char* const end = started ? theEnd() : nullptr;  // counts for what a mod hid as well
        const char* const back = end ? end : !started || !missionMayRun() ? nullptr : missionRuns() == 1 ? "a mission" : "the game does not say whether a mission runs";
        const auto itsMod = [](const bool* row) { return !::luaRests() && ::hiddenByMod(row); };  // a mod hid it, and will bring it back
        if (back && !out.hud && (end || !itsMod(&g_hideGameHud))) out.hud = true, why = back;
        out.radar = back && (end || !itsMod(g_hideGameRadar ? &g_hideGameRadar : &g_hideGameHud));  // the map goes with the HUD: see hideMapPhase
        g_gameMapUp = out.radar && !end;
        if (out.radar != wasMap && logs < 400) ++logs, logLine((std::string("VINCO: gamehud: minimap ") + (out.radar ? std::string("back, ") + back : std::string("away"))).c_str());
        wasMap = out.radar;
    }
    if (g_hideGameHud && out.hud != was && logs < 400) {
        ++logs;
        logLine((std::string("VINCO: gamehud: ") + (out.hud ? std::string("back, ") + why + (out.gate ? " (paused)" : "") : std::string("away"))).c_str());
    }
    was = out.hud;
    return out;
}
// In the seat, not on the way to it. A car that already moves counts as well, should the native never say yes.
bool seated() {
    if (PED::IS_PED_SITTING_IN_ANY_VEHICLE(me())) return g_stage.sitSeen = true;
    return !g_stage.sitSeen && myVehicle().valid() && ENTITY::GET_ENTITY_SPEED(myVehicle()) > 5.f;
}

// ---- Memory near the game image (for the jump stub and the density values) --------------------------------------
// One page (4,096 bytes) that the game's code can reach with a signed 32-bit distance, and that reaches all of the game. Asked for at the
// first use, then always the same one, never given back. Null: not the known build, or no room; both rows then say so. Script thread.
// Used: the density values at +0x100, the jump of the wide view (viewing.cpp).
uint8_t* nearPage() {
    static uint8_t* page = nullptr;
    static bool asked = false;
    if (asked || !ready()) return page;
    asked = true;
    constexpr uint64_t kImageSize = 0x0B06D000;  // of this build
    page = vhstate::pageNear(at(0), kImageSize);
    if (!page) logLine("VINCO: no free memory near the game's image: the wide view and the density of parked cars and scenario people do without it");
    return page;
}

// ---- Weather now: the two weather types being blended and how far --------------------------------
constexpr uint32_t kWxCount = 0x0AB45E80, kWxTable = 0x0AB45EB8, kWxPrev = 0x0AB46190, kWxNext = 0x0AB46194,
                   kWxInterp = 0x0AB46198, kWxStride = 0x38;
struct Weather { bool ok = false; Hash prev = 0, next = 0; bool blending = false; float interp = 0.f; };
Weather readWeather() {
    Weather w;
    uint32_t count = 0;
    uint64_t table = 0;
    int32_t prev = -1, next = -1;
    float interp = 0.f;
    if (!ready() || !rd(at(kWxCount), count) || !rd(at(kWxTable), table) || !rd(at(kWxPrev), prev) || !rd(at(kWxNext), next) ||
        !rd(at(kWxInterp), interp))
        return w;
    if (count == 0 || count > 512 || !pointerOk(table) || prev < 0 || static_cast<uint32_t>(prev) >= count) return w;
    if (!rd(table + static_cast<uint64_t>(prev) * kWxStride, w.prev)) return w;
    if (next >= 0 && static_cast<uint32_t>(next) < count && next != prev)
        w.blending = rd(table + static_cast<uint64_t>(next) * kWxStride, w.next) && w.next != 0 && w.next != w.prev;
    w.interp = std::isfinite(interp) ? std::clamp(interp, 0.f, 1.f) : 0.f;
    w.ok = w.prev != 0;
    return w;
}

vinco::skies::Change changeOf(const Weather& w) { return {w.prev, w.blending ? w.next : 0, w.interp}; }

std::unordered_map<Hash, std::string> g_wxNames;
const std::string& weatherName(Hash h) {
    auto it = g_wxNames.find(h);
    if (it != g_wxNames.end()) return it->second;
    if (g_nameGuesses.empty()) loadNameGuesses();
    return g_wxNames.emplace(h, nameForHash(h, kWeatherNameGuesses, std::size(kWeatherNameGuesses))).first->second;
}

// The kinds of sky and what the game's names mean: sky_kinds.h.
using vinco::skies::Sky, vinco::skies::skyNamed;
using vinco::skies::CLEAR, vinco::skies::PARTLY, vinco::skies::CLOUDY, vinco::skies::HAZE, vinco::skies::FOG, vinco::skies::DRIZZLE, vinco::skies::RAIN,
      vinco::skies::HEAVY, vinco::skies::STORM, vinco::skies::HURRICANE, vinco::skies::HAIL, vinco::skies::SAND, vinco::skies::SUNSHOWER, vinco::skies::UNKNOWN;
// "am_scattered_clouds_su" -> "Scattered clouds"
std::string friendlyName(std::string n, Hash h) {
    if (n.empty()) {
        char b[24];
        snprintf(b, sizeof(b), "Weather 0x%08X", h);
        return b;
    }
    return vinco::weather::words(n);
}
// Symbols drawn by Segoe UI's font fallback (DirectWrite), so no picture files are needed.
const char* skyIcon(Sky s, bool night) {
    switch (s) {
        case CLEAR: return night ? "\xE2\x98\xBE" : "\xE2\x98\x80";          // moon / sun
        case PARTLY: return night ? "\xE2\x98\x81" : "\xE2\x9B\x85";         // cloud / sun behind cloud
        case CLOUDY: return "\xE2\x98\x81";                                  // cloud
        case HAZE: case FOG: return "\xE2\x89\x8B";                          // three waves; the sign for fog came as a framed box (2026-12-25)
        case DRIZZLE: case RAIN: return "\xF0\x9F\x8C\xA7";                  // cloud with rain
        case HEAVY: return "\xE2\x98\x94";                                   // umbrella with rain
        case STORM: return "\xE2\x9B\x88";                                   // thunder cloud and rain
        case HURRICANE: return "\xF0\x9F\x8C\x80";                           // cyclone
        case HAIL: return "\xE2\x9D\x84";                                    // snowflake
        case SAND: return "\xF0\x9F\x92\xA8";                                // dash (wind)
        case SUNSHOWER: return night ? "\xF0\x9F\x8C\xA7" : "\xF0\x9F\x8C\xA6";  // rain cloud / sun behind rain cloud
        default: return "\xE2\x98\x81";
    }
}
uint32_t skyColour(Sky s, bool night) {
    switch (s) {
        case CLEAR: return night ? 0xC9D4FFFF : 0xFFD54AFF;
        case PARTLY: return 0xFFE08AFF;
        case DRIZZLE: case RAIN: case HEAVY: return 0x6FB7FFFF;
        case SUNSHOWER: return night ? 0x6FB7FFFF : 0xB8DCA0FF;  // between sun yellow and rain blue
        case STORM: case HURRICANE: return 0xC9A2FFFF;
        default: return 0xD6DCE5FF;
    }
}
// The game has no temperature. An estimate from the in-game month (Miami-like normals: Vice City is Miami), the hour
// and the sky: the daily swing above the night low shrinks under clouds and rain.
float temperatureC(int month, float hour, Sky sky) {
    static const float kHigh[12] = {24.5f, 25.5f, 26.5f, 28.f, 30.f, 31.5f, 32.5f, 32.5f, 31.5f, 29.5f, 27.f, 25.f};
    static const float kLow[12] = {16.f, 17.f, 18.5f, 20.5f, 23.f, 24.5f, 25.f, 25.5f, 25.f, 23.f, 20.f, 17.5f};
    struct Mod { float swing, offset; };
    static const Mod kMods[] = {{1.0f, 0.5f}, {0.9f, 0.f}, {0.6f, -0.5f}, {0.9f, 0.5f}, {0.4f, -0.5f}, {0.5f, -1.5f},
                                {0.35f, -2.5f}, {0.25f, -3.5f}, {0.3f, -3.5f}, {0.2f, -4.f}, {0.3f, -6.f}, {1.f, 1.f}, {0.6f, -1.f} /* sun shower */, {0.8f, 0.f}};
    month = std::clamp(month, 0, 11);
    constexpr float kPi = 3.14159265f;
    float curve;
    if (hour >= 6.f && hour <= 15.f) curve = 0.5f - 0.5f * std::cos(kPi * (hour - 6.f) / 9.f);
    else curve = 0.5f + 0.5f * std::cos(kPi * std::fmod(hour - 15.f + 24.f, 24.f) / 15.f);
    const Mod m = kMods[static_cast<int>(sky)];
    return kLow[month] + (kHigh[month] - kLow[month]) * curve * m.swing + m.offset;
}

// ---- The widget ------------------------------------------------------------------------------------------------
int g_widget = 0;     // 0 off, 1 in game, 2 in the menu (Home), 3 both
int g_widgetPos = 4;  // in game: 0 top right, 1 top left, 2 bottom right, 3 bottom left, 4 by itself (vhlayout::Corner)
bool inGame() { return g_widget == 1 || g_widget == 3; }
bool inMenu() { return g_widget == 2 || g_widget == 3; }
int g_unitPick = 0;  // Widget units: 0 like the game, 1 Celsius and kph, 2 Fahrenheit and mph
int g_unit = 0;      // in use for speed and distance: 0 kph and km, 1 mph and miles
bool g_tempF = false;  // in use for temperature: Fahrenheit
// Like the game (2026-12-20): the game's own settings, SHOULD_USE_METRIC_MEASUREMENTS (speed, distance) and
// _SHOULD_USE_METRIC_TEMPERATURE; Vice City is in the US, so the game itself says miles. Read every two seconds and
// logged when they change.
ULONGLONG g_unitAt = 0;
int g_unitLogged = -1;
void tickUnits() {
    if (g_unitPick == 1) { g_unit = 0; g_tempF = false; return; }
    if (g_unitPick == 2) { g_unit = 1; g_tempF = true; return; }
    const ULONGLONG now = GetTickCount64();
    if (now - g_unitAt < 2000 || !ready()) return;
    g_unitAt = now;
    const bool metric = MISC::SHOULD_USE_METRIC_MEASUREMENTS() != FALSE, celsius = MISC::_SHOULD_USE_METRIC_TEMPERATURE() != FALSE;
    g_unit = metric ? 0 : 1;
    g_tempF = !celsius;
    const int state = (metric ? 1 : 0) | (celsius ? 2 : 0);
    if (state != g_unitLogged) {
        g_unitLogged = state;
        logLine((std::string("VINCO: units like the game: ") + (metric ? "metric" : "miles") + ", " +
                 (celsius ? "Celsius" : "Fahrenheit")).c_str());
    }
}
struct WidgetText { bool valid = false; std::string icon, temp, sky, next, extra, wind; uint32_t iconColour = 0xFFFFFFFF; int kind = -1; bool night = false; } g_wt;
ULONGLONG g_wtAt = 0;
Hash g_lastPrev = 0, g_lastNext = 0;

void updateWidget() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_wtAt < 1000) return;
    g_wtAt = now;
    const int hours = CLOCK::GET_CLOCK_HOURS(), minutes = CLOCK::GET_CLOCK_MINUTES(), month = CLOCK::GET_CLOCK_MONTH();
    const float hour = static_cast<float>(hours) + static_cast<float>(minutes) / 60.f;
    const bool night = hours < 6 || hours >= 20;
    const Weather w = readWeather();
    WidgetText t;
    Sky prevSky = UNKNOWN, nextSky = UNKNOWN;
    // The weather that dominates names the card and picks the symbol: past half way the next weather is the one you see,
    // and from 97 % on the change is done (the game can sit at 100 % for a long time before it swaps the pair).
    const vinco::skies::Change change = changeOf(w);
    const bool nextRules = w.ok && w.blending && change.seen() == w.next, done = w.ok && change.done();
    if (w.ok) {
        const std::string& pn = weatherName(w.prev);
        prevSky = skyNamed(pn);
        if (w.blending) nextSky = skyNamed(weatherName(w.next));
        const std::string prevName = friendlyName(pn, w.prev);
        const std::string nextName = w.blending ? friendlyName(weatherName(w.next), w.next) : std::string();
        t.sky = nextRules ? nextName : prevName;
        char line[96];
        if (!w.blending || done) {
            t.next = "Steady";
        } else if (!nextRules) {  // turning into the next one
            snprintf(line, sizeof(line), "\xE2\x86\x92 %s  %d %%", nextName.c_str(), static_cast<int>(w.interp * 20.f + 0.5f) * 5);
            t.next = line;
        } else {  // mostly the next one already, the last of the old one fading
            snprintf(line, sizeof(line), "after %s  %d %%", prevName.c_str(), static_cast<int>(w.interp * 20.f + 0.5f) * 5);
            t.next = line;
        }
        if (w.prev != g_lastPrev || w.next != g_lastNext) {
            g_lastPrev = w.prev;
            g_lastNext = w.next;
            char b[160];
            snprintf(b, sizeof(b), "VINCO: weather now %s (0x%08X)%s%s", prevName.c_str(), w.prev, w.blending ? " turning into " : "",
                     w.blending ? friendlyName(weatherName(w.next), w.next).c_str() : "");
            logLine(b);
        }
    } else {
        t.sky = ready() ? "Weather not readable" : "Weather: build 1.0.2.1 only";
        t.next = "";
    }
    // Rounded so the overlay repaints rarely: whole degrees, 5 % steps, 10 game minutes.
    float c = temperatureC(month, hour, prevSky);
    if (w.ok && w.blending) c = c + (temperatureC(month, hour, nextSky) - c) * w.interp;
    const float wind = MISC::GET_WIND_SPEED();  // m/s
    char temp[32], extra[64];
    if (g_tempF) snprintf(temp, sizeof(temp), "%d \xC2\xB0" "F", static_cast<int>(std::lround(c * 1.8f + 32.f)));
    else snprintf(temp, sizeof(temp), "%d \xC2\xB0" "C", static_cast<int>(std::lround(c)));
    const int shownWind = std::isfinite(wind) && wind >= 0.f ? static_cast<int>(std::lround(wind * (g_unit == 1 ? 2.237f : 3.6f))) : -1;
    // The day of the week (2026-12-19): GET_CLOCK_DAY_OF_WEEK, 0 = Sunday as in GTA V; logged once with the date to
    // check that in this build. Left out when the value is not 0..6.
    static const char* const kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const int dow = CLOCK::GET_CLOCK_DAY_OF_WEEK();
    static bool dowLogged = false;
    if (!dowLogged) {
        dowLogged = true;
        char b[128];
        snprintf(b, sizeof(b), "VINCO: weather widget: day of week %d (%s) on day %d of month %d", dow,
                 dow >= 0 && dow < 7 ? kDays[dow] : "?", CLOCK::GET_CLOCK_DAY_OF_MONTH(), month);
        logLine(b);
    }
    char when[24];
    if (dow >= 0 && dow < 7) snprintf(when, sizeof(when), "%s %02d:%02d", kDays[dow], hours, minutes / 10 * 10);
    else snprintf(when, sizeof(when), "%02d:%02d", hours, minutes / 10 * 10);
    char blow[24] = "";
    if (shownWind >= 0) snprintf(blow, sizeof(blow), "wind %d %s", shownWind, g_unit == 1 ? "mph" : "kph");
    snprintf(extra, sizeof(extra), *blow ? "%s  \xC2\xB7  %s" : "%s%s", when, blow);
    // Symbol and words from one rule (2026-12-20, "the symbols sometimes do not fit the words"): before, the symbol
    // switched to sun shower at 20 % of a sun-to-rain change while the words still named the old weather.
    Sky shown = nextRules ? nextSky : prevSky;
    using vinco::skies::sunny, vinco::skies::wet;
    if (w.ok && w.blending && !done && w.interp >= 0.2f && w.interp <= 0.8f &&
        ((sunny(prevSky) && wet(nextSky) && nextSky != STORM && nextSky != HURRICANE) ||
         (wet(prevSky) && prevSky != STORM && prevSky != HURRICANE && sunny(nextSky)))) {
        shown = SUNSHOWER;
        t.sky = "Sun and showers";  // both are out in the middle of the change: the words say it too
    }
    // What falls now (GET_RAIN_LEVEL, 0..1): a shower weather is not wet all the time, and a change brings rain before
    // its name. Used once the game has reported rain at all this session (a build that always says 0 changes nothing).
    const float rainRaw = MISC::GET_RAIN_LEVEL();
    const float rain = std::isfinite(rainRaw) ? std::clamp(rainRaw, 0.f, 1.f) : 0.f;
    static bool rainSeen = false;
    static int rainLogged = -1;
    if (rain > 0.02f && !rainSeen) { rainSeen = true; logLine("VINCO: weather widget: the game reports rain - the symbol follows it now"); }
    const int rainState = rain < 0.02f ? 0 : rain < 0.5f ? 1 : 2;
    if (rainState != rainLogged) {
        rainLogged = rainState;
        char b[96];
        snprintf(b, sizeof(b), "VINCO: weather widget: rain level %.2f (%s)", rain, rainState == 0 ? "dry" : rainState == 1 ? "light" : "heavy");
        logLine(b);
    }
    if (w.ok && rainSeen) {
        const vinco::skies::Fall fall = vinco::skies::withRain(shown, rain, night);
        shown = fall.sky;
        if (fall.how == vinco::skies::Falls::Unnamed) {
            t.next = (!w.blending || done) ? std::string("Steady \xC2\xB7 raining now") : t.next + "  \xC2\xB7 raining";
        } else if (fall.how == vinco::skies::Falls::DrySpell) {
            t.next = (!w.blending || done) ? std::string("Steady \xC2\xB7 dry spell") : t.next + "  \xC2\xB7 dry now";
        }
    }
    if (vinco::snow::snows() || vinco::weather::lent()) {  // our snow: the game itself still speaks of the rain cloud it falls from
        shown = HAIL;  // its symbol is the snowflake
        t.sky = vinco::snow::snows() ? "Snowfall" : "Snow on the ground", t.next = "Steady";
    }
    t.icon = skyIcon(shown, night);
    t.kind = w.ok ? static_cast<int>(shown) : -1, t.night = night;
    t.iconColour = skyColour(shown, night);
    t.temp = temp;
    t.extra = extra, t.wind = blow;
    t.valid = true;
    g_wt = std::move(t);
}

bool routeAhead(float ahead, float step, std::vector<lh::RoutePoint>* out);
vinco::ScreenPlace screenPlace(const Vector3& at);
// Where a widget sits: its own default, or where it was moved to (Arrange widgets).
struct Place { float x = -1.f, y = -1.f; bool mid = false; };  // top left in screen fractions, -1 = by itself; MID: centred, whatever its width
constexpr int kWidgets = 20;  // 8 money, 9 compass, 10 rear view (hud_widgets.inc)
constexpr int kFirstMore = 11, kMore = 6;  // 11 to 16, more_widgets.inc: flight and boat, swim climb fall, cabin, carried weapons, clock, finds
constexpr int W_MINIMAP = 17, W_RADIO = 18, W_TRIP = 19;  // minimap_widget.inc, radio_widget.inc, trip_widget.inc
Place g_place[kWidgets];                      // 0 weather, 1 speedometer, 2 navigation, 3 story meters, 4 mod meters, 5 status, 6 wanted, 7 weapon
bool placed(int i) { return g_place[i].x >= 0.f && g_place[i].y >= 0.f; }

struct Kept { bool ok = false; float v = 0.f; } g_critKept[2];  // Jason's and Lucia's last criminal value (story meters)
bool g_critKeep = false;

// ---- Widget sizes (2026-12-20): each widget 60 to 160 % (menu rows, or + / - while arranging), kept in
// VINCO_Widgets.ini. The widgets draw at their normal size around their top left; wText / wRect / wImg scale that
// drawing while a WidgetScale is alive (nothing else changes, no extra cost).
int g_sizePick[8] = {4, 4, 4, 4, 4, 4, 4, 4};
int g_sizeMore[kWidgets - 8] = {4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4};  // menu.cpp knows the first eight by their size (extern int g_sizePick[8]); the newer ones are kept here
int& sizeOf(int i) { return i < 8 ? g_sizePick[i] : g_sizeMore[i - 8]; }  // index into 60, 70 ... 160 %: weather, speedometer, navigation, story meters
float widgetScale(int i) { return 0.6f + 0.1f * std::clamp(sizeOf(i), 0, 10); }
struct Xf { bool on = false; float ox = 0.f, oy = 0.f, s = 1.f, dx = 0.f, dy = 0.f; } g_xf;  // dx, dy: on its way in or out
// ---- Widget designs and opacity (2026-12-21): each widget its own, chosen in the arrange screen (click a widget).
// VINCO: the atlas art. Game dark: the game's own turn banner - a slate card, a cyan square, white text. Game light: the
// game's minimap and message cards - translucent white, dark text. No background: only text and lines with a shadow.
// The cards are polygons (vinco::draw::polygon).
enum Design { D_VINCO, D_GAME_DARK, D_GAME_LIGHT, D_CLEAR, D_GLASS, D_PULSE, D_SLATE, D_MODERN, kDesigns };  // Glass (2026-12-21): thin see-through cards for every widget, as the small ones have
// Pulse (2026-12-22, widget_pulse.inc): deep glass with a fine rim, pink to orange blends, large narrow figures.
// Slate (2026-12-26, widget_slate.inc): as the shop windows and conversations. Seven displays keep their look and are not offered it (widget_looks.h).
// Modern (2026-12-31, widget_modern.inc): night blue and cyan with a fine rim, for all of them, and the look of whoever never chose one.
static_assert(D_SLATE == vhwlook::kSlate && D_MODERN == vhwlook::kModern && kDesigns == vhwlook::kLooks);  // their names, and what goes with them: vhwlook::kAll
static_assert(D_MODERN == vhplaces::kStart, "what a file without a choice means");
int g_design[8] = {D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN};
int g_designMore[kWidgets - 8] = {D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN, D_MODERN};
int& designOf(int i) { return i < 8 ? g_design[i] : g_designMore[i - 8]; }
void setDesign(int widget, int design) { if (vhwlook::offered(widget, design)) designOf(widget) = design; }  // one that is not offered changes nothing
// These four had a look of their own before the others came: the art of VINCO_Speedo.png, and cards of other measures. It stays a choice of each.
constexpr int kOlder = 4;  // weather, speedometer, navigation, story meters
bool g_older[kOlder] = {};
void setOlder(int widget, bool on) { if (widget >= 0 && widget < kOlder) g_older[widget] = on; }
bool olderKept(int widget) { return widget >= 0 && widget < kOlder && g_older[widget]; }
bool older(int widget) { return olderKept(widget) && designOf(widget) != D_MODERN; }  // Modern has no look from before; the choice comes back with the others
int g_opacity[kWidgets] = {100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100};  // percent, 20 to 100
#include "widget_motion.inc"
#include "widget_spots.inc"
// The choice of each widget: by the situation, when needed, always (vhscene::When).
int whenOf(int widget) { const int k = vhscene::kindOfWidget(widget); return k < 0 ? 0 : g_scene.when[static_cast<size_t>(k)]; }
void setWhen(int widget, int when) { if (const int k = vhscene::kindOfWidget(widget); k >= 0) g_scene.when[static_cast<size_t>(k)] = static_cast<uint8_t>(std::clamp(when, 0, 2)); }
struct Style { int design = D_VINCO; float op = 1.f, text = 1.f; bool older = false; } g_style;  // op: cards, bars, symbols; text stays readable longer
bool slatePale();  // widget_slate.inc
struct WidgetScale {
    WidgetScale(float ox, float oy, float s, int widget, bool whole = false) {  // whole: at full strength, also while the widget is away or steps back
        const float here = whole ? 1.f : presenceOf(widget), back = whole || g_still ? 1.f : g_here[widget].rest;
        const float rest = designOf(widget) == D_GAME_LIGHT || (designOf(widget) == D_SLATE && slatePale()) ? 0.45f + 0.55f * back : back;  // dark text on a faint white card would be lost at night
        float dx = 0.f, dy = 0.f;
        if (here < 1.f && motionFull()) {  // slides in from the edge it sits at
            if (ox < 0.22f) dx = -0.014f * (1.f - here);
            else if (ox > 0.62f) dx = 0.014f * (1.f - here);
            else dy = (oy < 0.5f ? -0.022f : 0.022f) * (1.f - here);
        }
        g_xf = Xf{s != 1.f || dx != 0.f || dy != 0.f, ox, oy, s, dx, dy};
        const float op = std::clamp(g_opacity[widget], 20, 100) / 100.f;
        g_style = Style{vhwlook::drawnAs(widget, designOf(widget)), op * here * rest, (0.45f + 0.55f * op) * here * (0.3f + 0.7f * rest), older(widget)};
    }
    ~WidgetScale() { g_xf = Xf{}; g_style = Style{}; }
};
bool styled() { return g_style.design != D_VINCO; }
bool slate();  // widget_slate.inc
bool modern();  // widget_modern.inc
namespace md {
void word(const char* s, float x, float y, float size, uint32_t c, int align);
void put(const char* s, float x, float y, float size, uint32_t c, int align);
void cardOf(float x, float y, float w, float h, uint32_t tint);
void barOf(float x, float y, float w, float h, float value, float trail, uint32_t tone);
}  // namespace md
bool pale();
uint32_t slateColour(uint32_t c);
void slateText(const char* s, float x, float y, float size, uint32_t c, int align);
void slateCard(float x, float y, float w, float h, float radius, uint32_t tint);
void slateBar(float x, float y, float w, float h, float value, float trail, uint32_t tone);
float daylight();
uint32_t fade(uint32_t c, float k) { return (c & 0xFFFFFF00) | static_cast<uint32_t>(std::clamp((c & 0xFF) * k, 0.f, 255.f) + 0.5f); }
constexpr uint32_t kGameCyan = 0x35C4E8FF;
uint32_t accentNow();  // the filled colour of the styled looks: the game's cyan, VINCO's mint in Glass
uint32_t accentNow() { return modern() ? vhwlook::modern::kAccent : slate() ? slateColour(0x7CF0B4FF) : g_style.design == D_GAME_LIGHT ? 0x0E7FA3FF : g_style.design == D_GLASS ? 0x7CF0B4FF : g_style.design == D_PULSE ? 0xFF4F9AFF : kGameCyan; }
uint32_t styleColour(uint32_t c) {  // the widget's colours as this design shows them
    if (slate()) return slateColour(c);
    if (modern()) return vhwlook::modern::named(c);
    if (g_style.design == D_GAME_LIGHT) return vhtheme::detail::convert(vhtheme::LIGHT, c);
    if (styled() && g_style.design != D_GLASS && g_style.design != D_PULSE && (c >> 8) == 0x7CF0B4) return (kGameCyan & 0xFFFFFF00) | (c & 0xFF);  // the menu's mint: the game's cyan
    if (g_style.design == D_CLEAR && !g_style.older && ((c >> 8) == 0x8C95A3 || (c >> 8) == 0xAEB6C2)) return 0xE8ECF100 | (c & 0xFF);
    if (g_style.design == D_CLEAR && (c >> 8) == 0x8C95A3) return 0xC4CBD600 | (c & 0xFF);  // the quiet greys, lighter: no card behind them
    if (g_style.design == D_CLEAR && (c >> 8) == 0xAEB6C2) return 0xD6DCE400 | (c & 0xFF);
    return c;
}
using WidgetPolyFn = void (*)(const float*, int, uint32_t);
// The hook leaves out a plain shape with more than 32 corners without a word, and a large round one has up to 64: on 2026-12-26 the coin of the
// casino was gone and only the sign on it was seen. A blend takes 64, so it draws those, from one colour to the same.
void anyPolygon(const float* xy, int n, uint32_t c) {
    if (n <= VINCO_MOST_CORNERS || !vinco::has(&VincoHook::polygonBlend)) vinco::draw::polygon(xy, n, c);
    else vinco::draw::polygonBlend(xy, n, c, c, 0.f, 0.f, 1.f, 1.f);
}
WidgetPolyFn widgetPoly() { return &anyPolygon; }
// A display drawn as a picture of itself somewhere else (SETTINGS > Designs): what stands at (FX, FY) comes to (X, Y), K times as large.
struct Elsewhere { bool on = false; float fx = 0.f, fy = 0.f, x = 0.f, y = 0.f, k = 1.f; } g_elsewhere;
float xfX(float x) { x = g_xf.on ? g_xf.ox + g_xf.dx + (x - g_xf.ox) * g_xf.s : x; return g_elsewhere.on ? g_elsewhere.x + (x - g_elsewhere.fx) * g_elsewhere.k : x; }
float xfY(float y) { y = g_xf.on ? g_xf.oy + g_xf.dy + (y - g_xf.oy) * g_xf.s : y; return g_elsewhere.on ? g_elsewhere.y + (y - g_elsewhere.fy) * g_elsewhere.k : y; }
float xfL(float l) { return (g_xf.on ? l * g_xf.s : l) * (g_elsewhere.on ? g_elsewhere.k : 1.f); }
bool pulse();  // widget_pulse.inc
void pText(const char* s, float x, float y, float size, uint32_t c, int align, int weight);
void pCard(float x, float y, float w, float h, float radius, uint32_t tint);
void wText(const char* s, float x, float y, float size, uint32_t c, int align) {
    if (pulse()) return pText(s, x, y, size, c, align, size > 0.018f ? 600 : 500);
    if (slate()) return slateText(s, x, y, size, slateColour(c), align);
    if (modern()) return md::word(s, x, y, size, vhwlook::modern::named(c), align);
    const float k = g_style.text;  // text stays readable longer than its card
    if (!styled()) return vinco::draw::text(s, xfX(x), xfY(y), xfL(size), vhtheme::onDark(fade(c, k)), align);  // its cards are dark glass in every mode
    if (g_style.design == D_CLEAR) {
        // No card: the edge has to carry it. Small words get one all round, at least a pixel wide, or a pale street swallows them (2026-12-25).
        const bool small = size < 0.020f && !g_style.older;
        const float o = small ? std::max(xfL(size) * 0.05f, 0.00095f) : xfL(size) * 0.05f;
        const uint32_t edge = fade(small ? 0x000000D8 : 0x000000C0, k);
        for (const float d : {-o, o}) {
            vinco::draw::text(s, xfX(x) + d * 9.f / 16.f, xfY(y) + d, xfL(size), edge, align);
            if (small) vinco::draw::text(s, xfX(x) + d * 9.f / 16.f, xfY(y) - d, xfL(size), edge, align);
        }
    }
    vinco::draw::text(s, xfX(x), xfY(y), xfL(size), fade(styleColour(c), k), align);
}
void wRect(float x, float y, float w, float h, uint32_t c) {
    if (!styled()) return vinco::draw::fill({xfX(x), xfY(y), xfL(w), xfL(h)}, vhtheme::onDark(fade(c, g_style.op)));
    vinco::draw::fill({xfX(x), xfY(y), xfL(w), xfL(h)}, fade(styleColour(c), g_style.op));
}
// A word beside a value (widget_words.h): where it would run into it, it gets smaller and then shorter. ROOM: a share of the width.
void wBeside(const std::string& s, float x, float y, float size, uint32_t c, int align, float room, bool number = false) {
    const vhwords::Fit fit = vhwords::beside(vhlang::tr(s), size, room, number);
    if (fit.as_is) return wText(s.c_str(), x, y, size, c, align);
    if (fit.text.empty()) return;
    const vhlang::AsItIs plain;
    wText(fit.text.c_str(), x, y + fit.down, fit.size, c, align);
}
void wImg(int tex, float x, float y, float w, float h, int sx, int sy, int sw, int sh, float opacity) {
    vinco::draw::image(tex, {xfX(x), xfY(y), xfL(w), xfL(h)}, {sx, sy, sw, sh}, opacity * g_style.op);
}
bool roundLarge(float x, float y, float w, float h, float ry, uint32_t c);  // widget_pulse.inc
// Text in exactly this colour, whatever the design (on a coloured ground of its own).
void wTextRaw(const char* s, float x, float y, float size, uint32_t c, int align) {
    if (pulse()) return pText(s, x, y, size, c, align, 600);
    if (modern()) return md::put(s, x, y, size, c, align);
    vinco::draw::text(s, xfX(x), xfY(y), xfL(size), fade(c, g_style.text), align);
}
// A part of a widget with round corners. Large corners get 16 points each (a dial had visible corners on 4K, 2026-12-22), the others 8.
void wRound(float x, float y, float w, float h, float radius, uint32_t c) {
    x = xfX(x), y = xfY(y), w = xfL(w), h = xfL(h), radius = xfL(radius);
    if (!(w > 0.f) || !(h > 0.f)) return;
    c = fade(c, g_style.op);
    if (!vinco::has(&VincoHook::polygon)) return vinco::draw::fill({x, y, w, h}, c);
    radius = std::min({radius, h / 2, w * 16.f / 9.f / 2});
    if (radius > 0.03f && vinco::has(&VincoHook::polygonBlend) && roundLarge(x, y, w, h, radius, c)) return;
    constexpr int kSteps = 8;
    float p[8 * kSteps];
    vinco::draw::polygon(p, shapecore::roundPath(p, x, y, w, h, radius, kSteps), c);
}
// A piece of a ring round (cx, cy): from FROM degrees (counter-clockwise from the right) clockwise over SWEEP.
void wArc(float cx, float cy, float outer, float inner, float from, float sweep, uint32_t c) {
    if (!widgetPoly() || sweep <= 0.2f) return;
    c = fade(c, g_style.op);
    cx = xfX(cx), cy = xfY(cy), outer = xfL(outer), inner = xfL(inner);
    const int parts = std::max(1, static_cast<int>(std::ceil(sweep / 60.f)));
    for (int k = 0; k < parts; ++k) {
        float p[64];
        const float a0 = from - sweep * k / parts, step = sweep / parts / 15.f;
        for (int i = 0; i < 16; ++i) {
            const float a = (a0 - step * i) * 0.01745329f, ca = std::cos(a), sa = std::sin(a);
            p[i * 2] = cx + ca * outer * 9.f / 16.f, p[i * 2 + 1] = cy - sa * outer;
            p[62 - i * 2] = cx + ca * inner * 9.f / 16.f, p[63 - i * 2] = cy - sa * inner;
        }
        widgetPoly()(p, 32, c);
    }
}
#include "widget_pulse.inc"
#include "widget_slate.inc"
#include "widget_modern.inc"
// Thin glass for the night, denser in the sun: white words on a pale street or a wall could not be read through it (2026-12-25). From the
// game's hour, once in five seconds; dawn and dusk take a while, in steps, so that nothing is painted again for a change nobody sees.
float daylight() {  // 1 by day, 0 at night
    static ULONGLONG asked = 0, moved = 0;
    static float to = 0.f, now = -1.f;
    const ULONGLONG t = GetTickCount64();
    if (!asked || t - asked > 5000) {
        const int hour = CLOCK::GET_CLOCK_HOURS();
        asked = t, to = hour >= 8 && hour < 18 ? 1.f : hour >= 20 || hour < 5 ? 0.f : hour < 8 ? static_cast<float>(hour - 4) / 4.f : static_cast<float>(20 - hour) / 3.f;
    }
    if (now < 0.f || g_still) now = to, moved = t;
    if (t - moved >= 250) now += std::clamp(to - now, -1.f / 24.f, 1.f / 24.f), moved = t;
    return now;
}
uint32_t glassNow() { return 0x080B1100 | (g_style.older ? 0x66u : 0x66u + static_cast<uint32_t>(std::lround(daylight() * 0x3E))); }
// The card behind a widget in the game designs (nothing for "No background"). TINT: what matters now, shown by Pulse.
void wCard(float x, float y, float w, float h, float radius, uint32_t tint = 0) {
    if (pulse()) return pCard(x, y, w, h, radius, tint);
    if (slate()) return slateCard(x, y, w, h, radius, tint);
    if (modern()) return md::cardOf(x, y, w, h, tint);
    if (g_style.design == D_GAME_DARK) wRound(x, y, w, h, radius, vhwlook::kAll[D_GAME_DARK].card);
    else if (g_style.design == D_GAME_LIGHT) wRound(x, y, w, h, radius, vhwlook::kAll[D_GAME_LIGHT].card);
    else if (g_style.design == D_GLASS) wRound(x, y, w, h, radius, glassNow());
}
// The VINCO card of the small widgets (2026-12-21): thin glass instead of a black box, so it hides little of the game,
// and a slim line on the left in the colour of what matters right now.
void wGlass(float x, float y, float w, float h, uint32_t accent) {
    wRound(x, y, w, h, 0.007f, glassNow());
    if (accent) wRect(x, y + 0.005f, 0.0013f, h - 0.010f, accent);
}
// A small bar: track and filled part.
// TONE: a colour with a meaning instead of the design's own (0).
void wBar(int tex, float x, float y, float w, float h, float frac, uint32_t tone = 0) {
    frac = std::clamp(frac, 0.f, 1.f);
    if (pulse()) return pBar(x, y, w, h, frac, frac, tone ? tone : kPulsePink, tone ? lighter(tone) : kPulseOrange);
    if (slate()) return slateBar(x, y, w, h, frac, frac, tone ? tone : 0x7CF0B4FF);
    if (modern()) return md::barOf(x, y, w, h, frac, frac, tone ? vhwlook::modern::named(tone) : vhwlook::modern::kAccent);
    const float least = h * 9.f / 16.f;
    if (styled() || widgetPoly()) {  // 2026-12-22: also in the VINCO look, whose stretched picture ran out to points on a long bar
        if (g_style.design == D_CLEAR) wRound(x - 0.0005f, y - 0.0009f, w + 0.0010f, h + 0.0018f, h / 2 + 0.0009f, 0x00000070);
        wRound(x, y, w, h, h / 2, g_style.design == D_GAME_LIGHT ? 0x2B283840 : styled() ? 0xFFFFFF48 : 0xFFFFFF30);
        if (frac > 0.02f) wRound(x, y, std::max(w * frac, least), h, h / 2, tone ? styleColour(tone) : styled() ? accentNow() : 0x7CF0B4FF);
        return;
    }
    if (tex >= 0) {
        const int* t = vhspeedo::kBarTrack;
        const int* f = vhspeedo::kBarFill;
        wImg(tex, x, y, w, h, t[0], t[1], t[2], t[3], 0.22f);
        if (frac > 0.02f) wImg(tex, x, y, std::max(w * frac, least), h, f[0], f[1], f[2], f[3], 1.f);
        return;
    }
    wRect(x, y, w, h, 0xFFFFFF30);
    wRect(x, y, w * frac, h, 0x7CF0B4FF);
}
// The signs statusIcon draws (status_widget.inc), after those of the mods' values (vhmeter).
enum StIcon { ST_HEART = 10, ST_BOLT, ST_EYE, ST_STAR, ST_SHIELD, ST_UP, ST_DOWN, ST_FACE, ST_SHIRT, ST_CAR, ST_CAMERA };
#include "widget_same.inc"
#include "bare_looks.inc"
#include "modern_widgets.inc"

constexpr float kWeatherW = 0.135f, kWeatherH = 0.108f;  // h: the panel tile's aspect (2.22 : 1)
void weatherBox(float& x, float& y) { standAt(0, kWeatherW * widgetScale(0), kWeatherH * widgetScale(0), x, y); }
int speedoTexture();
void drawWeatherBody();
bool g_widgetsHidden = false;  // ME > View > Hide all widgets (0.8.4): every widget off at once, settings kept
void drawWidget() {
    if (!inGame() || g_open || screen() || g_widgetsHidden || !playing()) return;  // hidden in the pause menu, shops, the menu
    drawWeatherBody();
}
// Under water there is no weather, and the game shows your air where this widget stands (seen on 2026-12-25).
bool underWater() {
    static ULONGLONG at = 0;
    static bool is = false;
    if (const ULONGLONG now = GetTickCount64(); now - at > 250) at = now, is = me().valid() && PED::IS_PED_SWIMMING_UNDER_WATER(me()) != FALSE;
    return is;
}
void drawWeatherBody() {
    updateWidget();
    const WidgetText kept = g_wt;
    if (g_still && (!g_wt.valid || !ready()))  // the arrange screen before the game has a weather
        g_wt = {true, skyIcon(PARTLY, false), g_tempF ? "81\xC2\xB0" "F" : "27\xC2\xB0" "C", "Partly cloudy", "", "14:32", g_unit == 1 ? "wind 8 mph" : "wind 12 kph", skyColour(PARTLY, false), static_cast<int>(PARTLY)};
    if (!g_wt.valid || !appear(0, g_still || !underWater())) return;
    stirOn(0, 1, static_cast<double>(glideKey((g_wt.sky + g_wt.next).c_str(), 0)), 0.5);
    constexpr float w = kWeatherW, h = kWeatherH;
    float x, y;
    weatherBox(x, y);
    WidgetScale scaled(x, y, widgetScale(0), 0);
    if (!older(0)) {
        const std::string& last = homes().clockInWeather ? g_wt.extra : g_wt.wind;
        modern() ? md::weather(x, y, w, h, g_wt, last) : same::weather(x, y, w, h, g_wt, last);
        if (g_still) g_wt = kept;
        return;
    }
    const int tex = speedoTexture();  // the rounded glass panel (2026-12-19: more see-through), the old box without it
    if (styled()) {
        wCard(x, y, w, h, 0.014f, g_wt.iconColour);
    } else if (tex >= 0) {
        wImg(tex, x, y, w, h, vhspeedo::kPanel[0], vhspeedo::kPanel[1], vhspeedo::kPanel[2], vhspeedo::kPanel[3], 1.f);
    } else {
        wRect(x, y, w, h, 0x0E111890);
        wRect(x, y, 0.003f, h, g_wt.iconColour);
    }
    // Symbol and temperature on one line at the top, then the weather, what it turns into, time and wind, with the
    // same inset on every side of the rounded panel.
    constexpr float in = 0.0105f;
    wText(g_wt.icon.c_str(), x + in, y + 0.0075f, 0.036f, g_wt.iconColour, 0);
    wText(g_wt.temp.c_str(), x + w - in, y + 0.012f, 0.031f, 0xF2F5F8FF, 2);
    wText(g_wt.sky.c_str(), x + in, y + 0.0535f, 0.0155f, 0xF2F5F8FF, 0);
    if (!g_wt.next.empty()) wText(g_wt.next.c_str(), x + in, y + 0.0705f, 0.0125f, 0xAEB6C2FF, 0);
    wText((homes().clockInWeather ? g_wt.extra : g_wt.wind).c_str(), x + in, y + 0.0850f, 0.0115f, 0x8C95A3FF, 0);
    if (g_still) g_wt = kept;
}

// ---- Speedometer and cruise control (2026-12-19) ------------------------------------------------------------------
// A round gauge at the bottom while you drive, drawn from tiles of VINCO_Speedo.png (tools/gen_speedo_atlas.py renders
// it anti-aliased; the overlay itself has only rects, text and images): the speed ring fills with your speed up to the
// car's own top speed (GET_VEHICLE_ESTIMATED_MAX_SPEED; the build has no known native for engine revs or the gear), the
// speed in the middle, the units of Widget units. In the bottom gap two small arcs: fuel (petrol level / capacity) and
// repair (the lower of engine and body health). A NOS badge when nitrous is fitted, blue while it burns. Under the speed the
// cruise control, all its messages in the widget and none as notifications: NUM 9 on and off, NUM + / NUM - change the set
// speed while it holds. The brake (S or Space), leaving the car, a crash, a stopped engine or an empty tank end it, W
// overtakes. SET_VEHICLE_FORWARD_SPEED eased towards the set speed while all wheels are on the ground; the arithmetic is in
// cruise_core.h. About 110 image tiles and 15 texts a frame at full speed. The Lua mod Cruise control asks
// vh.speedometer_cruise() and stands aside for this one (no double keys, no two that hold the same car).
int g_speedoLook = 0;    // 0 gauge (in a vehicle), 1 simple text (always, the old look)
int g_speedoPos = 0;     // 0 bottom right, 1 bottom centre, 2 right, middle
bool g_cruiseKeys = true;
struct Cruise : vhcruise::Notice {  // what it says stays 2.5 s; from the menu on, those begin when the menu closes
    bool on = false; float target = 80.f;  // the set speed as the eye reads it; what counts is hold.set(), in m/s
    vhcruise::Holder hold; Vehicle car{};
    bool keys[3] = {}, fresh = true;  // which of NUM 9, + and - are down; no picture since it was switched on
    std::chrono::steady_clock::time_point at{};  // the last picture: GetTickCount64 moves in steps of 10 to 16 ms
    ULONGLONG underNext = 0;  // engine and tank, twice a second
    unsigned sayDrawn = 0;    // pictures with a message in them, for the release test
} g_cruise;
struct SpeedoCar {
    Vehicle car{}; float scale = 240.f;
    ULONGLONG nextRead = 0; float fuel = -1.f, repair = -1.f; bool nos = false, nosOn = false;
    float limit = -1.f; ULONGLONG limitAt = 0;                        // the road's speed limit in m/s, -1 none
    bool engine = false, engineOff = false, tyre = false, brake = false;  // warning lights
} g_speedoCar;
bool g_limitSign = true;   // the road's speed limit as a sign beside the dial (2026-12-22)
bool g_warnLights = true;  // engine, tyre and handbrake lights in the dial (2026-12-22, in testing)

float unitPerMs() { return vhcruise::unitPerMs(g_unit == 1); }
const char* unitName() { return g_unit ? "mph" : "kph"; }
void cruiseSay(const std::string& what, bool off) { g_cruise.tell(what, off, GetTickCount64(), g_open); }
void cruiseStop(const char* why) {  // null: no reason to name
    if (!g_cruise.on) return;
    g_cruise.on = false;
    g_cruise.hold.stop();
    cruiseSay(why ? std::string("CRUISE OFF  \xC2\xB7  ") + why : "CRUISE OFF", true);
}
// You drive this one: it is the one you use, and you sit at its wheel. While you get in or jump out you do not.
bool cruiseDrives(const Vehicle& v) { return v.valid() && wheelNow() == v && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) == meNow(); }
// The game never says "on all wheels" of a motorbike (measured on 2026-12-25): then not in the air and not lying on its side has to do.
bool cruiseHolds(const Vehicle& v) {
    return VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v) || (!ENTITY::IS_ENTITY_IN_AIR(v) && ENTITY::GET_ENTITY_UPRIGHT_VALUE(v) > 0.5f);
}
float cruiseForward(const Vehicle& v) {  // m/s along the car's nose, below 0: it rolls backwards
    const Vector3 way = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, v, FALSE), nose = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);  // world axes both
    const float f = way.x * nose.x + way.y * nose.y + way.z * nose.z;
    return std::isfinite(f) ? f : 0.f;
}
void cruiseToggle() {
    if (g_cruise.on) return cruiseStop(nullptr);
    const Vehicle v = wheelNow();
    if (!cruiseDrives(v)) return cruiseSay("CRUISE  \xC2\xB7  GET IN A VEHICLE", true);
    const bool mph = g_unit == 1;
    if (!g_cruise.hold.start(ENTITY::GET_ENTITY_SPEED(v), cruiseForward(v), mph, VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v)))
        return cruiseSay(mph ? "CRUISE  \xC2\xB7  FROM 15 MPH ON" : "CRUISE  \xC2\xB7  FROM 20 KPH ON", true);
    g_cruise.on = g_cruise.fresh = true;
    g_cruise.car = v;
    g_cruise.underNext = 0;
    g_cruise.target = static_cast<float>(g_cruise.hold.number(mph));
}
// Does the engine run and is there fuel? Asked by itself: the gauges and the warning lights stand still while they are switched off.
vhcruise::End cruiseUnder(const Vehicle& v) {
    static const bool knowsEngine = nativeExists(0xD33613CFE552CF8Aull) != FALSE, knowsTank = nativeExists(0x9D3825FF88C2ACF0ull) != FALSE;
    Out<Vector3> capacity, level;  // the first number of each counts
    if (knowsTank) vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, capacity.cell(), level.cell());
    return g_cruise.hold.lookUnder(knowsEngine && vh::invoke<BOOL>(0xD33613CFE552CF8Aull, v) != FALSE, capacity.value().x, level.value().x, VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v));
}
void tickCruise() {
    g_cruise.tick(GetTickCount64(), g_open);
    // The keys are noted while the menu is open as well (NUM 9 is "next page" there): a finger that is still on one when it closes is no press.
    static constexpr int kKeys[3] = {VK_NUMPAD9, VK_ADD, VK_SUBTRACT};
    bool pressed[3];
    for (int i = 0; i < 3; ++i) {
        const bool down = keyHeld(kKeys[i]);
        pressed[i] = down && !g_cruise.keys[i] && g_cruiseKeys && !g_open && keyDown(kKeys[i]);
        g_cruise.keys[i] = down;
    }
    if (!g_cruise.on && !pressed[0]) return;
    if (worldStands()) {  // in the game's pause: S moves its map there, and the car stands
        g_cruise.fresh = true;
        return;
    }
    if (pressed[0]) cruiseToggle();
    auto& hold = g_cruise.hold;
    if (!g_cruise.on) return;
    const bool mph = g_unit == 1;  // read anew every tick: the unit may change while it holds
    if (pressed[1]) hold.change(10, mph);
    if (pressed[2]) hold.change(-10, mph);

    const Vehicle v = g_cruise.car;
    const auto now = std::chrono::steady_clock::now();
    vhcruise::Moment m;
    m.seconds = g_cruise.fresh ? 0.f : std::chrono::duration<float>(now - g_cruise.at).count();
    g_cruise.at = now, g_cruise.fresh = false;
    m.atWheel = cruiseDrives(v);
    if (m.atWheel) {
        m.brake = keyDown('S') || keyDown(VK_SPACE) || vhpad::brake();
        m.gas = keyDown('W') || vhpad::gas();
        m.speed = ENTITY::GET_ENTITY_SPEED(v);
        m.forward = cruiseForward(v);
    }
    vhcruise::End end = hold.look(m);
    if (const ULONGLONG t = GetTickCount64(); end == vhcruise::End::none && t >= g_cruise.underNext) g_cruise.underNext = t + 500, end = cruiseUnder(v);
    if (end != vhcruise::End::none) return cruiseStop(vhcruise::reasonOf(end));
    g_cruise.target = static_cast<float>(hold.number(mph));
    if (const auto speed = hold.wish(m); speed && cruiseHolds(v)) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, *speed, FALSE);
}
void tripFuel(const Vehicle& v, float fuel);
void readCarGauges(const Vehicle& v) {  // fuel, repair and nitrous five times a second, not every frame
    const ULONGLONG now = GetTickCount64();
    if (now < g_speedoCar.nextRead) return;
    g_speedoCar.nextRead = now + 200;
    alignas(16) Vector3 capacity{}, level{};
    vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
    g_speedoCar.fuel = capacity.x > 0.f && std::isfinite(level.x) ? std::clamp(level.x / capacity.x, 0.f, 1.f) : -1.f;
    tripFuel(v, g_speedoCar.fuel);
    auto norm = [](float h) { return std::isfinite(h) ? std::clamp(h > 1.5f ? h / 1000.f : h, 0.f, 1.f) : 1.f; };
    // This build keeps vehicle health in 0..1; a 0..1000 value is scaled for safety.
    g_speedoCar.repair = std::min(norm(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v)), norm(VEHICLE::GET_VEHICLE_BODY_HEALTH(v)));
    g_speedoCar.nos = vh::invoke<BOOL>(0xCAC43A3DF62352DDull, v) != FALSE;
    g_speedoCar.nosOn = g_speedoCar.nos && vh::invoke<BOOL>(0x6A3A984C13B3B0E7ull, v) != FALSE;
    // The limit of the road under the car (2026-12-22): metres a second, -1 where a road has none; 40, 50 and 60 mph came
    // back exactly in game. Kept for two seconds, so it does not blink at a junction.
    static const bool hasLimit = nativeExists(0x0E2EAF351DD42328ull) != FALSE;
    const float limit = g_limitSign && hasLimit ? _UNNAMED::_0x0E2EAF351DD42328(v, FALSE) : -1.f;
    if (std::isfinite(limit) && limit > 1.f && limit < 90.f) g_speedoCar.limit = limit, g_speedoCar.limitAt = now;
    else if (!g_limitSign || now - g_speedoCar.limitAt > 2000) g_speedoCar.limit = -1.f;
    // Warning lights: engine damage (0 to 1), engine running, any tyre burst, handbrake.
    static const bool hasLights = nativeExists(0xC26C7E69CF94CBB1ull) != FALSE && nativeExists(0xD33613CFE552CF8Aull) != FALSE &&
                                  nativeExists(0xF6EEA69D3C3FC26Aull) != FALSE && nativeExists(0x2BDACD959D4223F0ull) != FALSE;
    if (g_warnLights && hasLights) {
        const float harm = vh::invoke<float>(0xC26C7E69CF94CBB1ull, v);
        g_speedoCar.engine = std::isfinite(harm) && harm > 0.45f && harm < 1.5f;
        g_speedoCar.engineOff = vh::invoke<BOOL>(0xD33613CFE552CF8Aull, v) == FALSE;
        g_speedoCar.tyre = vh::invoke<BOOL>(0xF6EEA69D3C3FC26Aull, v) != FALSE;
        g_speedoCar.brake = vh::invoke<BOOL>(0x2BDACD959D4223F0ull, v) != FALSE;
    } else g_speedoCar.engine = g_speedoCar.engineOff = g_speedoCar.tyre = g_speedoCar.brake = false;
}

// ---- Trip computer (2026-12-19): one value in the pill under the speed while the cruise control is off, or in a display
// of its own (trip_widget.inc, 2026-12-26), never in both; NUM 3 steps
// trip -> average -> time -> range, NUM 3 held for a second resets the trip. Counted five times a second from the
// vehicle's speed (GET_ENTITY_SPEED), only while it moves. Range: the distance driven in this car since the fuel was
// last higher, divided by the fuel it used (from 2 % on), times the fuel left - an estimate, the game has no
// consumption value.
bool g_tripOn = true;
int g_tripWidget = 0;  // 0 off, 1 small: one value, 2 large: all four
struct Trip {
    double dist = 0, moveS = 0, fuelDist = 0;
    ULONGLONG at = 0, downAt = 0;
    ULONGLONG askedAt = 0, newAt = 0;  // for the display: NUM 3 was pressed; a new trip began
    int page = 0;
    bool down = false, resetDone = false;
    Vehicle fuelCar{};
    float fuelStart = -1.f;
} g_trip;
void cruiseSay(const std::string& what, bool off);
void tickTrip() {
    if (!ready()) return;
    const ULONGLONG now = GetTickCount64();
    if ((g_tripOn || g_tripWidget) && !g_open) {
        const bool down = keyDown(VK_NUMPAD3);
        if (down && !g_trip.down) { g_trip.downAt = g_trip.askedAt = now; g_trip.resetDone = false; }
        if (down && !g_trip.resetDone && now - g_trip.downAt > 1000) {
            g_trip.dist = g_trip.moveS = 0;
            g_trip.resetDone = true;
            g_trip.newAt = now;
            if (!g_tripWidget) cruiseSay("TRIP RESET", false);  // the display says it itself
        }
        if (!down && g_trip.down && !g_trip.resetDone && g_tripWidget != 2) g_trip.page = (g_trip.page + 1) % 4;
        g_trip.down = down;
    }
    if (now - g_trip.at < 200) return;
    const double dt = g_trip.at ? std::min(1.0, (now - g_trip.at) / 1000.0) : 0.0;
    g_trip.at = now;
    const Vehicle v = wheelNow();
    if (!v.valid() || screen()) return;
    if (v != g_trip.fuelCar) { g_trip.fuelCar = v; g_trip.fuelStart = -1.f; g_trip.fuelDist = 0; }
    const float s = ENTITY::GET_ENTITY_SPEED(v);
    if (std::isfinite(s) && s > 0.5f && s < 150.f) {
        g_trip.dist += s * dt;
        g_trip.moveS += dt;
        g_trip.fuelDist += s * dt;
    }
}
void tripFuel(const Vehicle& v, float fuel) {  // from readCarGauges: a higher level (filled up) starts the measure again
    if (v != g_trip.fuelCar || fuel < 0.f) return;
    if (g_trip.fuelStart < 0.f || fuel > g_trip.fuelStart + 0.02f) { g_trip.fuelStart = fuel; g_trip.fuelDist = 0; }
}
std::string tripValue(const Trip& t, int page, float fuel) {  // of the four: distance, average, driving time, range
    char b[64];
    const double perKm = g_unit ? 1609.344 : 1000.0;
    const char* unitFar = g_unit ? "mi" : "km";
    switch (page) {
        case 0: snprintf(b, sizeof(b), "%.1f %s", t.dist / perKm, unitFar); break;
        case 1:
            if (t.moveS < 5) snprintf(b, sizeof(b), "\xE2\x80\x93");
            else snprintf(b, sizeof(b), "%.0f %s", t.dist / t.moveS * (g_unit ? 2.23694 : 3.6), g_unit ? "mph" : "kph");
            break;
        case 2: {
            const long m = static_cast<long>(t.moveS / 60);
            if (m >= 60) snprintf(b, sizeof(b), "%ld h %02ld min", m / 60, m % 60);
            else snprintf(b, sizeof(b), "%ld min", m);
            break;
        }
        default: {
            const float used = t.fuelStart - fuel;
            if (fuel >= 0.f && t.fuelStart >= 0.f && used >= 0.02f && t.fuelDist > 500)
                snprintf(b, sizeof(b), "~%.0f %s", t.fuelDist / used * fuel / perKm, unitFar);
            else snprintf(b, sizeof(b), "measuring");
        }
    }
    return b;
}
std::string tripText(float fuel) {
    static const char* const kNames[4] = {"TRIP  ", "AVERAGE  ", "TIME  ", "RANGE  "};
    return kNames[g_trip.page & 3] + tripValue(g_trip, g_trip.page, fuel);
}

// The cruise control inside the gauge, under the speed: a green pill while it holds a speed, a dim pill for 2.5 s after
// a change (off, brake, crash) or a refusal, otherwise the key hint. h: the pill's height (screen height).
void cruisePill(int tex, float cx, float y, float w, float h, float opacity, uint32_t card) {
    const int* p = vhspeedo::kCruisePill;
    if (!styled() && tex < 0) return wRound(cx - w / 2, y, w, h, h / 2, 0x0E1118B0);  // without the art
    if (!styled()) return wImg(tex, cx - w / 2, y, w, h, p[0], p[1], p[2], p[3], opacity);
    if (g_style.design != D_CLEAR) wRound(cx - w / 2, y, w, h, h * 0.32f, card);
}
std::string cruiseHolds() { return vhcruise::holdsText(static_cast<int>(g_cruise.target), g_unit == 1); }
void drawCruise(float cx, float y, float h, float size, int tex, bool hint) {
    const int* p = vhspeedo::kCruisePill;
    const float w = h * p[2] / p[3] * (9.f / 16.f);
    const uint32_t quiet = g_style.design == D_GAME_LIGHT ? 0xFFFFFF90 : modern() ? 0x0F3B44D8 : 0x4A4660D0;
    if (g_cruise.on) {
        const std::string holds = cruiseHolds();
        const char* const b = holds.c_str();
        cruisePill(tex, cx, y, w, h, 1.f, modern() ? accentNow() : kGameCyan);
        if (styled() && g_style.design != D_CLEAR) vinco::draw::text(b, xfX(cx), xfY(y + h * 0.5f - size * 0.58f), xfL(size), 0x101820FF, 1);
        else wText(b, cx, y + h * 0.5f - size * 0.58f, size, 0x7CF0B4FF, 1);
    } else if (!g_still && g_cruise.says(GetTickCount64())) {  // not in the arrange screen: there the message still waits for the menu to close
        ++g_cruise.sayDrawn;
        const float wide = vhlaunchui::textWidth(vhlang::tr(g_cruise.say).c_str(), size * 0.88f) + h * 0.6f;  // the text and round ends
        cruisePill(tex, cx, y, std::max(w * 1.3f, wide), h, 0.45f, quiet);
        wText(g_cruise.say.c_str(), cx, y + h * 0.5f - size * 0.52f, size * 0.88f, g_cruise.sayOff ? 0xF2C4A0FF : 0xF2F5F8FF, 1);
    } else if (hint && g_tripOn && !homes().tripInDial) {  // the trip computer has a display of its own: no value twice
    } else if (hint && g_tripOn) {  // the trip computer (NUM 3)
        cruisePill(tex, cx, y, w, h, 0.5f, quiet);
        wText(tripText(g_speedoCar.car == carNow() ? g_speedoCar.fuel : -1.f).c_str(), cx, y + h * 0.5f - size * 0.58f,
                      size, 0x8FD3FFFF, 1);
    } else if (hint && g_cruiseKeys) {
        wText("CRUISE OFF  \xC2\xB7  NUM 9", cx, y + h * 0.5f - size * 0.45f, size * 0.78f, 0x8C95A3D0, 1);
    }
}

int speedoTexture() {  // VINCO_Speedo.png in the data folder, loaded once; -1 when it is missing
    static int tex = -2;
    if (tex == -2) {
        tex = createTexture("VINCO_Speedo.png");
        logLine(tex >= 0 ? "VINCO: VINCO_Speedo.png loaded (speedometer, weather panel)"
                         : "VINCO: VINCO_Speedo.png not found - the speedometer shows the simple line");
    }
    return tex;
}

// The speedometer's box (top left, size) as drawSpeedo places it: the dial, or the one line of the simple look.
constexpr float kLineW = 0.12f, kLineH = 0.05f;
void speedoBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(1);
    w = (g_speedoLook == 1 ? kLineW : 0.215f * 9.f / 16.f) * s, h = (g_speedoLook == 1 ? kLineH : 0.215f) * s;
    standAt(1, w, h, x, y);
}
#include "speedo_extras.inc"
void cruiseLine(same::Dial& d) {  // what drawCruise says in the older dial, as the one line of the new one
    if (g_cruise.on) {
        d.line = cruiseHolds(), d.holds = true;
        d.lineTone = g_style.design == D_GAME_LIGHT ? 0xF2F5F8FF : same::accent();
    } else if (!g_still && g_cruise.says(GetTickCount64())) {
        ++g_cruise.sayDrawn;
        d.line = g_cruise.say, d.lineTone = g_cruise.sayOff ? 0xF2C4A0FF : same::kText;
    } else if (g_tripOn && !homes().tripInDial) {  // it has a display of its own
    } else if (g_tripOn) d.line = tripText(g_speedoCar.car == carNow() ? g_speedoCar.fuel : -1.f), d.lineTone = same::kBlue;
    else if (g_cruiseKeys) d.line = "CRUISE OFF  \xC2\xB7  NUM 9", d.lineTone = same::kSoft;
}
void gaugesOf(const Vehicle& v) {  // for the speedometer and the trip computer, whichever is there
    if (v != g_speedoCar.car) {  // the scale once per car: its top speed, rounded up
        g_speedoCar.car = v;
        g_speedoCar.nextRead = 0;
        const float top = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v) * unitPerMs();
        // In steps of 40 for both units (2026-12-22): an eighth of the scale is then a round number (it was 22, 45, 68 at 180 mph).
        g_speedoCar.scale = std::clamp(std::ceil((std::isfinite(top) ? top : 0.f) * 1.1f / 40.f) * 40.f, g_unit ? 80.f : 120.f, g_unit ? 280.f : 440.f);
    }
    readCarGauges(v);
}
void drawSpeedo(bool shown, bool preview) {  // preview: the arrange screen, with sample values
    if (!preview && (g_open || screen() || g_widgetsHidden || !playing())) return;
    const bool rides = !preview && ridingNow();
    const Vehicle v = preview || rides ? Vehicle{} : carNow();
    const int tex = speedoTexture();
    constexpr float D = 0.215f, aspect = 9.f / 16.f, Dw = D * aspect, k = D / vhspeedo::kDial, kx = Dw / vhspeedo::kDial;
    float boxX, boxY, boxW, boxH;
    speedoBox(boxX, boxY, boxW, boxH);
    if (g_speedoLook == 1) boxX += boxW - Dw * widgetScale(1), boxY += boxH - D * widgetScale(1);  // the dial's place over the line: for the cruise control alone
    const float cx = boxX + Dw / 2, cy = boxY + D / 2;  // drawn at the normal size, scaled around the box's top left
    if (preview) shown = true;
    // The dial only once the character sits in it; on the way out it is drawn a moment longer from its last values.
    const bool simple = g_speedoLook == 1 || (tex < 0 && !preview && older(1)), drives = !preview && v.valid() && seatedNow();
    const bool gone = rides || (!preview && shown && !simple && !drives);
    const bool says = !preview && g_cruise.says(GetTickCount64());
    const vhcruise::Pill pill = preview ? vhcruise::Pill::dial : vhcruise::pillPlace({shown, simple, rides, drives}, g_cruise.on, says);
    if (says) stir(1);
    const bool here = appear(1, !gone);
    if (pill == vhcruise::Pill::alone) {  // no gauge that carries it: where the gauge would be. A message does not fade with a dial that goes
        WidgetScale scaled(boxX, boxY, widgetScale(1), 1, says && !g_cruise.on);
        drawCruise(cx, cy + D / 2 - 0.030f, 0.026f, 0.0145f, tex, false);
    }
    if (!here || !shown) return;
    g_wheelDrawn += !preview;
    WidgetScale scaled(boxX, boxY, widgetScale(1), 1);
    if (simple) {  // the old look: one line, on foot too
        const float lx = boxX + Dw - kLineW, ly = boxY + D - kLineH;
        const auto plate = [](float px, float py, float pw, float ph) { older(1) ? wRect(px, py, pw, ph, 0x0E1118A0) : moreCard(px, py, pw, ph, 0); };
        char b[48];
        snprintf(b, sizeof(b), "%.0f %s", preview ? 112.f : ENTITY::GET_ENTITY_SPEED(v.valid() ? Entity(v) : Entity(meNow())) * unitPerMs(), unitName());
        plate(lx, ly, kLineW, kLineH);
        wText(b, lx + kLineW / 2, ly + 0.006f, 0.030f, 0x7CF0B4FF, 1);
        if (g_cruise.on) {
            wText(vhcruise::holdsText(static_cast<int>(g_cruise.target), g_unit == 1).c_str(), lx + kLineW / 2, ly - 0.025f, 0.016f, 0x7CF0B4FF, 1);
        } else if (pill == vhcruise::Pill::line && says) {  // on a card above the line, its right edge under the text's
            ++g_cruise.sayDrawn;
            const float wide = std::max(0.12f, vhlaunchui::textWidth(vhlang::tr(g_cruise.say).c_str(), 0.0135f) + 0.012f);
            plate(lx + kLineW - wide, ly - 0.032f, wide, 0.028f);
            wText(g_cruise.say.c_str(), lx + kLineW - wide / 2, ly - 0.0285f, 0.0135f, g_cruise.sayOff ? 0xF2C4A0FF : 0xF2F5F8FF, 1);
        }
        return;
    }
    if (tex < 0 && older(1)) return wRound(boxX, boxY, Dw, D, D / 2, 0x0E111880);  // the arrange screen without the art
    const SpeedoCar kept = g_speedoCar;
    if (preview) {
        g_speedoCar.scale = 240.f, g_speedoCar.fuel = 0.62f, g_speedoCar.repair = 0.9f, g_speedoCar.nos = false;
    }
    if (!preview && !gone) gaugesOf(v);
    if (preview) g_speedoCar.limit = (g_unit ? 60.f : 100.f) / unitPerMs(), g_speedoCar.engine = g_speedoCar.tyre = true, g_speedoCar.engineOff = g_speedoCar.brake = false;
    static float lastSpeed = 0.f;
    if (!preview && !gone) lastSpeed = ENTITY::GET_ENTITY_SPEED(v) * unitPerMs();
    const float speed = preview ? 112.f : lastSpeed;
    if (speed > 3.f || g_cruise.on) stir(1);
    const float shownShare = glideBar(glideKey("speed", 1), std::clamp(speed / g_speedoCar.scale, 0.f, 1.f));  // the ring glides, the number is exact
    const float fuelShown = g_speedoCar.fuel < 0.f ? -1.f : glideBar(glideKey("fuel", 1), g_speedoCar.fuel);
    const float repairShown = g_speedoCar.repair < 0.f ? -1.f : glideBar(glideKey("repair", 1), g_speedoCar.repair);
    if (!older(1)) {
        same::Dial d;
        d.speed = speed, d.share = shownShare, d.scale = g_speedoCar.scale, d.fuel = g_speedoCar.fuel, d.repair = g_speedoCar.repair, d.limit = g_speedoCar.limit, d.unit = unitName();
        d.nos = g_speedoCar.nos, d.nosOn = g_speedoCar.nosOn, d.lights = g_warnLights, d.engine = g_speedoCar.engine, d.engineOff = g_speedoCar.engineOff, d.tyre = g_speedoCar.tyre;
        d.brake = g_speedoCar.brake, d.belt = g_beltOpen.now();
        if (pill != vhcruise::Pill::alone) cruiseLine(d);
        modern() ? md::dial(boxX, boxY, Dw, D, d) : same::dial(boxX, boxY, Dw, D, d);
        if (preview) g_speedoCar = kept;
        return;
    }
    if (pulse()) {
        pulseDial(cx, cy, speed, shownShare, fuelShown, repairShown);
        if (pill != vhcruise::Pill::alone) drawCruise(cx, cy + 0.040f, 0.0165f, 0.0095f, tex, true);
        speedoExtras(boxX, boxY, cx, cy, speed, tex);
        if (preview) g_speedoCar = kept;
        return;
    }
    auto tile = [&](const vhspeedo::Seg& s, float opacity) {
        wImg(tex, cx + s.ox * kx, cy + s.oy * k, vhspeedo::kCell * kx, vhspeedo::kCell * k, s.sx, s.sy,
                        vhspeedo::kCell, vhspeedo::kCell, opacity);
    };
    if (styled()) {  // the game designs: a round card, plain rings, no atlas art
        wCard(cx - Dw / 2, cy - D / 2, Dw, D, D / 2);
        const float outer = D * 0.462f, inner = D * 0.428f, frac = shownShare;
        const uint32_t track = g_style.design == D_GAME_LIGHT ? 0x2B283838 : 0xFFFFFF38, low = 0xFF5A5AFF;
        const uint32_t full = accentNow();
        if (g_style.design == D_CLEAR) wArc(cx, cy, outer + 0.0012f, inner - 0.0012f, vhspeedo::kMainFrom, vhspeedo::kMainSweep, 0x00000060);
        wArc(cx, cy, outer, inner, vhspeedo::kMainFrom, vhspeedo::kMainSweep, track);
        wArc(cx, cy, outer, inner, vhspeedo::kMainFrom, vhspeedo::kMainSweep * frac, full);
        // the arcs in the bottom gap: fuel left (fills up from the middle outwards and up), repair right
        auto small = [&](float from, float to, float f, bool warn) {  // from the lower end to the upper end, in degrees
            const float a = from, b = from + (to - from) * std::clamp(f, 0.f, 1.f), in = inner + D * 0.012f;
            wArc(cx, cy, outer, in, std::max(from, to), std::fabs(to - from), track);
            if (f > 0.02f) wArc(cx, cy, outer, in, std::max(a, b), std::fabs(b - a), warn ? low : full);
        };
        if (g_speedoCar.fuel >= 0.f) small(264.f, 216.f, fuelShown, g_speedoCar.fuel < 0.2f);
        if (g_speedoCar.repair >= 0.f) small(276.f, 324.f, repairShown, g_speedoCar.repair < 0.3f);
    } else {
        wImg(tex, cx - Dw / 2, cy - D / 2, Dw, D, 0, 0, vhspeedo::kDial, vhspeedo::kDial, 1.f);
        // The speed ring: whole segments, the last one faded in by how far it is reached.
        const float lit = shownShare * vhspeedo::kMainSegments;
        for (int i = 0; i < vhspeedo::kMainSegments && i < lit; ++i) tile(vhspeedo::kMain[i], std::min(1.f, lit - i));
        // The two small arcs: low colour under 20 % fuel / 30 % repair.
        if (g_speedoCar.fuel >= 0.f) {
            const float n = fuelShown * vhspeedo::kSubSegments;
            const int low = g_speedoCar.fuel < 0.2f ? vhspeedo::kSubSegments : 0;
            for (int i = 0; i < vhspeedo::kSubSegments && i < n; ++i) tile(vhspeedo::kFuel[low + i], std::min(1.f, n - i));
        }
        if (g_speedoCar.repair >= 0.f) {
            const float n = repairShown * vhspeedo::kSubSegments;
            const int low = g_speedoCar.repair < 0.3f ? vhspeedo::kSubSegments : 0;
            for (int i = 0; i < vhspeedo::kSubSegments && i < n; ++i) tile(vhspeedo::kRepair[low + i], std::min(1.f, n - i));
        }
    }
    // Nine scale numbers inside the ticks, in plain kph or mph (2026-12-22: no tens any more, they were rounded wrongly).
    for (int i = 0; i <= 8; ++i) {
        const float f = i / 8.f, a = (vhspeedo::kMainFrom - vhspeedo::kMainSweep * f) * 0.01745329f;
        const float rr = 0.328f * vhspeedo::kDial;  // inside the ticks
        char n[8];
        snprintf(n, sizeof(n), "%.0f", g_speedoCar.scale * f);
        wText(n, cx + std::cos(a) * rr * kx, cy - std::sin(a) * rr * k - 0.0062f, 0.0105f,
                      f * g_speedoCar.scale <= speed ? 0xF2F5F8FF : 0x8C95A3FF, 1);
    }
    char b[48];
    snprintf(b, sizeof(b), "%.0f", speed);
    wText(b, cx, cy - 0.034f, 0.046f, 0xF2F5F8FF, 1);
    snprintf(b, sizeof(b), "%s", unitName());
    wText(b, cx, cy + 0.0160f, 0.0110f, 0xAEB6C2FF, 1);
    speedoExtras(boxX, boxY, cx, cy, speed, tex);  // NOS badge, warning lights, the road's limit
    // Labels of the small arcs, just inside them.
    auto pct = [](const char* what, float f) {
        static char s[2][24];
        static int which = 0;
        which ^= 1;
        snprintf(s[which], sizeof(s[which]), "%s %.0f%%", what, f * 100.f);
        return s[which];
    };
    if (g_speedoCar.fuel >= 0.f)
        wText(pct("FUEL", g_speedoCar.fuel), cx - Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                      g_speedoCar.fuel < 0.2f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    wText(pct("CAR", g_speedoCar.repair), cx + Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                  g_speedoCar.repair < 0.3f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    if (pill != vhcruise::Pill::alone) drawCruise(cx, cy + 0.031f, 0.0165f, 0.0095f, tex, true);  // under the speed, inside the dial
    if (preview) g_speedoCar = kept;
}

// ---- Navigation banner (2026-12-19; new look and the game's own route 2026-12-20): only while a waypoint is set.
// A capsule at the top of the screen with a glowing round badge: the next turn as a symbol, the distance to it, the
// instruction and the distance left, a small arrow that points where the road takes you, and a bar that fills as the
// turn comes closer. The route is the game's own (read from its GPS data, see below); without one: the direct distance.
// Resource-friendly: the route is copied a few times a second (at most 256 points, 4 KB), where you are on it and the
// arrow are worked out every frame from that copy (a few dozen segments, no game calls), nothing without a waypoint.
// Readable in any light: dark glass a little denser by day, white text with a soft rim, the mint ring and arrow.
int g_navWidget = 1;  // 0 off, 1 on
int g_navLook = vhlayout::NAV_BANNER;  // the bar and the card (2026-12-26) stand in bare_looks.inc
constexpr int kRoutePts = 256;
enum NavTurnKind { T_STRAIGHT, T_SLIGHT_RIGHT, T_RIGHT, T_SHARP_RIGHT, T_UTURN, T_SLIGHT_LEFT, T_LEFT, T_SHARP_LEFT, T_ARRIVE };  // = atlas icons
struct NavTurn { float along = 0.f; int kind = T_STRAIGHT; Vector3 at{}; };
struct Nav {
    bool on = false, byRoad = false, haveRoute = false, offRoute = false;
    Vector3 dest{};
    float straight = 0.f, route = 0.f, speed = 0.f, light = 0.f, bearing = 0.f, angle = 0.f;
    int head = 0, logs = 0, slot = -1, slotLogs = 0;
    ULONGLONG slowAt = 0, setAt = 0, frameAt = 0;
    bool foundLogged = false;
    // The route as last copied (from you to the waypoint, as the game keeps it) and where you are on it.
    int n = 0, seg = 0;
    Vector3 pts[kRoutePts]{};
    float cum[kRoutePts]{};
    float length = 0.f, along = 0.f;
    NavTurn turns[4];
    int turnCount = 0;
    // What the banner shows.
    int turn = -1, then = -1;
    float turnIn = -1.f, turnFrom = 0.f, remaining = 0.f;
    Vector3 turnAt{};
} g_nav;

// ---- The game's GPS route (2026-12-20, own research on build 1.0.2.1, read from the game code) -----------------
// GET_GPS_BLIP_ROUTE_LENGTH (handler 0x445E060 -> 0x4484A30) reads slot 1 of the game's GPS slots; the slots sit at
// [[image+0x7BC7E88]+0x30], four of them (0x936C78 walks slots 0..3), 0x2FB90 bytes each. In a slot: +0x10 the number
// of route points (int), +0xA0 + i*16 point i (x, y, z, w floats), +0x2FA78 the route length (float, metres),
// +0x2FA7C the index of a point kept apart at +0x2FA90 (0x2A77A00 swaps it in the same way). Your waypoint's route is
// slot 0 and starts a few metres from you (checked in game 2026-12-20). Copied under SEH (navCopy), never dereferenced.
constexpr uint64_t kRvaGpsSlots = 0x07BC7E88;
constexpr uint64_t kGpsSlotSize = 0x2FB90, kGpsCount = 0x10, kGpsPoints = 0xA0, kGpsLength = 0x2FA78, kGpsApartIndex = 0x2FA7C,
                   kGpsApartPoint = 0x2FA90;
constexpr int kGpsMaxPoints = 5800, kGpsReadPoints = kRoutePts;
// Reads under SEH without asking Windows about the region first (2026-12-20): copyGameMemory's VirtualQuery is slow
// under the layer, and with no route the poll read all four slots three times a second - the log showed the HUD
// drawing taking about 50 ms each time. The same guarded copy as the garage and inventory reads.
bool navCopy(uint64_t address, void* out, std::size_t bytes) {
    return vhwallet::plausiblePointer(address) && vhgaragegame::sehCopyBytes(address, out, bytes);
}
template <class T> bool gameRead(uint64_t address, T& out) { return navCopy(address, &out, sizeof(T)); }
struct GpsSlot { bool ok = false; int count = 0; float length = 0.f; uint64_t at = 0; };
GpsSlot gpsSlot(int i) {
    GpsSlot s;
    uint64_t gps = 0, slots = 0;
    if (!gameRead(reinterpret_cast<uintptr_t>(getGameBase()) + kRvaGpsSlots, gps) || !gps) return s;
    if (!gameRead(gps + 0x30, slots) || !slots) return s;
    s.at = slots + static_cast<uint64_t>(i) * kGpsSlotSize;
    if (!gameRead(s.at + kGpsCount, s.count) || !gameRead(s.at + kGpsLength, s.length)) return s;
    s.ok = s.count >= 2 && s.count <= kGpsMaxPoints && std::isfinite(s.length) && s.length > 0.f && s.length < 100000.f;
    return s;
}
int gpsPoints(const GpsSlot& s, Vector3* out, int most) {  // the first points of a slot's route
    const int n = std::min(s.count, most);
    static float raw[kGpsReadPoints][4];
    if (n <= 0 || !navCopy(s.at + kGpsPoints, raw, sizeof(float) * 4 * static_cast<std::size_t>(n))) return 0;
    int apart = -1;
    gameRead(s.at + kGpsApartIndex, apart);
    for (int i = 0; i < n; ++i) {
        if (i == apart) {
            float pt[4];
            if (navCopy(s.at + kGpsApartPoint, pt, sizeof(pt))) for (int k = 0; k < 4; ++k) raw[i][k] = pt[k];
        }
        if (!std::isfinite(raw[i][0]) || !std::isfinite(raw[i][1]) || std::fabs(raw[i][0]) > 20000.f || std::fabs(raw[i][1]) > 20000.f) return i;
        out[i] = Vector3{raw[i][0], raw[i][1], raw[i][2]};
    }
    return n;
}
Vector3 routeAt(float a) {  // the point a metres along the copied route
    const int n = g_nav.n;
    if (n < 2 || a <= 0.f) return g_nav.pts[0];
    if (a >= g_nav.cum[n - 1]) return g_nav.pts[n - 1];
    int i = std::clamp(g_nav.seg, 0, n - 2);
    while (i > 0 && g_nav.cum[i] > a) --i;
    while (i + 2 < n && g_nav.cum[i + 1] <= a) ++i;
    const float len = g_nav.cum[i + 1] - g_nav.cum[i], t = len > 0.01f ? (a - g_nav.cum[i]) / len : 0.f;
    const Vector3& p = g_nav.pts[i];
    const Vector3& q = g_nav.pts[i + 1];
    return Vector3{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t};
}
// The turns on the first 1.5 km: the route sampled every 8 m, a bend is a run of samples turning the same way; a
// short bend of 30 degrees or more is a turn (long gentle curves of the road are not). Left: counter-clockwise.
void findTurns() {
    g_nav.turnCount = 0;
    constexpr float kStep = 8.f;
    constexpr int kMax = 190;
    const float upTo = std::min(g_nav.cum[g_nav.n - 1], 1500.f);
    float heading[kMax];
    int m = 0;
    g_nav.seg = 0;
    Vector3 prev = routeAt(0.f);
    for (float a = kStep; a <= upTo && m < kMax; a += kStep) {
        const Vector3 q = routeAt(a);
        heading[m++] = std::atan2(q.y - prev.y, q.x - prev.x) * 57.29578f;
        prev = q;
    }
    g_nav.seg = 0;
    float d[kMax] = {};
    for (int k = 1; k < m; ++k) d[k] = std::fmod(heading[k] - heading[k - 1] + 540.f, 360.f) - 180.f;
    int k = 1;
    while (k < m && g_nav.turnCount < 4) {
        if (std::fabs(d[k]) < 4.f) { ++k; continue; }
        const float sign = d[k] > 0.f ? 1.f : -1.f;
        float total = 0.f;
        int start = k, end = k, quiet = 0;
        for (; k < m; ++k) {
            if (d[k] * sign > 1.5f) { total += d[k]; end = k; quiet = 0; }
            else if (++quiet > 1) break;
        }
        const float a = std::fabs(total), bendLen = (end - start + 1) * kStep;
        if (a < 30.f || (a < 70.f && bendLen > 64.f) || (a < 120.f && bendLen > 120.f)) continue;  // a curve of the road
        const bool left = total > 0.f;
        const int kind = a > 165.f ? T_UTURN : a > 125.f ? (left ? T_SHARP_LEFT : T_SHARP_RIGHT)
                       : a > 60.f ? (left ? T_LEFT : T_RIGHT) : (left ? T_SLIGHT_LEFT : T_SLIGHT_RIGHT);
        const float at = (start + end) * 0.5f * kStep;
        g_nav.turns[g_nav.turnCount++] = NavTurn{at, kind, routeAt(at)};
    }
}
// Copies the waypoint's route: the slot whose route ends at the waypoint (slot 0 first).
bool readGpsRoute() {
    if (!vhcompat::known()) return false;
    GpsSlot best;
    int bestIndex = -1;
    for (int i = 0; i < 4; ++i) {
        const GpsSlot s = gpsSlot(i);
        if (!s.ok) continue;
        float last[4] = {};
        const bool readLast = navCopy(s.at + kGpsPoints + static_cast<uint64_t>(s.count - 1) * 16, last, sizeof(last));
        const float toDest = readLast ? vinco::mapDistance(Vector3{last[0], last[1], last[2]}, g_nav.dest) : 1e9f;
        if (g_nav.slotLogs < 16 && i != g_nav.slot && toDest < 150.f) {
            char b[200];
            snprintf(b, sizeof(b), "VINCO: GPS slot %d: %d points, length %.0f m, last point %.0f m from the waypoint, you %.0f m from it",
                     i, s.count, s.length, toDest, g_nav.straight);
            logLine(b);
            ++g_nav.slotLogs;
        }
        if (toDest < 150.f) { best = s; bestIndex = i; break; }
    }
    g_nav.slot = bestIndex;
    if (bestIndex < 0) return false;
    const int n = gpsPoints(best, g_nav.pts, kGpsReadPoints);
    if (n < 2) return false;
    g_nav.n = n;
    g_nav.length = best.length;
    g_nav.cum[0] = 0.f;
    for (int i = 1; i < n; ++i) g_nav.cum[i] = g_nav.cum[i - 1] + vinco::mapDistance(g_nav.pts[i - 1], g_nav.pts[i]);
    findTurns();
    g_nav.seg = 0;
    return true;
}
// The same line for auto-drive, whole or not at all, without the navigation's state.
bool mapLine(const Vector3& to, std::vector<Vector3>* out) {
    out->clear();
    if (!vhcompat::known()) return false;
    for (int i = 0; i < 4; ++i) {
        const GpsSlot s = gpsSlot(i);
        float last[4] = {};
        if (!s.ok || !navCopy(s.at + kGpsPoints + static_cast<uint64_t>(s.count - 1) * 16, last, sizeof(last)) || !(vinco::mapDistance(Vector3{last[0], last[1], last[2]}, to) < 150.f)) continue;
        if (s.count > kGpsReadPoints) return false;
        out->resize(static_cast<std::size_t>(s.count));
        if (gpsPoints(s, out->data(), s.count) == s.count) return true;
        return out->clear(), false;
    }
    return false;
}
// Every frame: where you are on the copied route (the nearest piece near the last one), what is next.
void trackRoute(const Vector3& p) {
    const int n = g_nav.n;
    if (n < 2) return;
    float bestD = 1e9f, bestA = 0.f;
    int best = g_nav.seg;
    const int from = std::max(0, g_nav.seg - 4), to = std::min(n - 2, g_nav.seg + 48);
    for (int i = from; i <= to; ++i) {
        const Vector3& a = g_nav.pts[i];
        const Vector3& b = g_nav.pts[i + 1];
        const float vx = b.x - a.x, vy = b.y - a.y, len2 = vx * vx + vy * vy;
        const float t = len2 > 0.0001f ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.f, 1.f) : 0.f;
        const float qx = a.x + vx * t - p.x, qy = a.y + vy * t - p.y, dd = qx * qx + qy * qy;
        if (dd < bestD) { bestD = dd; best = i; bestA = g_nav.cum[i] + t * std::sqrt(len2); }
    }
    g_nav.seg = best;
    g_nav.along = bestA;
    g_nav.offRoute = bestD > 60.f * 60.f;
    g_nav.remaining = std::max(0.f, g_nav.length - g_nav.along);
    g_nav.turn = g_nav.then = -1;
    for (int i = 0; i < g_nav.turnCount; ++i) {
        const float in = g_nav.turns[i].along - g_nav.along;
        if (in < -4.f) continue;
        g_nav.turn = i;
        g_nav.turnIn = std::max(0.f, in);
        if (i + 1 < g_nav.turnCount && g_nav.turns[i + 1].along - g_nav.turns[i].along < 250.f) g_nav.then = i + 1;
        break;
    }
    if (g_nav.turn >= 0) {  // the bar: from when this turn became the next one
        const NavTurn& t = g_nav.turns[g_nav.turn];
        if (vinco::mapDistance(t.at, g_nav.turnAt) > 30.f || g_nav.turnIn > g_nav.turnFrom) {
            g_nav.turnAt = t.at;
            g_nav.turnFrom = std::max(g_nav.turnIn, 120.f);
        }
    }
}

bool g_navLastByRoad = false;
bool g_navArrived = false;
Vector3 g_navArrivedAt{};
constexpr float kNavArrive = 20.f;  // metres to the waypoint that count as arrived
void laneTick(const Vehicle& v, const Vector3& p);  // the route arrows, below
ULONGLONG g_routeWantedAt = 0;  // a Lua mod asked for the route (vh.gps_route): it is read even with the banner off
void tickNav() {
    if ((!g_navWidget && GetTickCount64() - g_routeWantedAt > 2000) || !ready()) { g_nav.on = false; return; }
    const ULONGLONG now = GetTickCount64();
    if (now >= g_nav.slowAt) {
        // Quick while the game is still working out a new route, then a few times a second.
        g_nav.slowAt = now + (g_nav.on && !g_nav.haveRoute && now - g_nav.setAt < 8000 ? 150 : 300);
        const Vector3 before = g_nav.dest;
        const bool was = g_nav.on;
        const bool waypoint = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
        if (!waypoint) g_navArrived = false;  // the waypoint is gone: the next one shows again, even at the same spot
        g_nav.on = !screen() && waypoint && readWaypointPlace(&g_nav.dest);
        // Arrived (2026-12-20): the game keeps the waypoint, the banner goes and stays away until a new waypoint
        // (more than 5 m from the reached one, or one set again after it was removed).
        if (g_nav.on && g_navArrived && vinco::mapDistance(g_navArrivedAt, g_nav.dest) <= 5.f) g_nav.on = false;
        if (g_nav.on && g_navArrived) g_navArrived = false;
        if (!g_nav.on) { g_nav.haveRoute = false; g_nav.n = 0; return; }
        if (!was || vinco::mapDistance(before, g_nav.dest) > 5.f) {  // a new waypoint: start over at once
            g_nav.setAt = now;
            g_nav.haveRoute = false;
            g_nav.n = 0;
            g_nav.turnFrom = 0.f;
            g_nav.foundLogged = false;
            g_nav.slowAt = now + 150;
        }
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        g_nav.straight = vinco::mapDistance(p, g_nav.dest);
        bool found = false;
        int len = 0;
        VH_PERF_CALL("nav.routeNatives", found = PATHFIND::GET_GPS_BLIP_ROUTE_FOUND() != FALSE;
                     len = found ? PATHFIND::GET_GPS_BLIP_ROUTE_LENGTH() : 0);
        // The waypoint's own route from the game's GPS slots; a route only when it is plausible for this waypoint (at
        // least most of the straight line, not absurd). The blip-route native stays as a fallback for the length.
        bool read = false;
        VH_PERF_CALL("nav.readGpsRoute", read = readGpsRoute());
        const bool gps = read && g_nav.length >= g_nav.straight * 0.8f && g_nav.length < g_nav.straight * 6.f + 500.f;
        if (!gps) { g_nav.n = 0; g_nav.turnCount = 0; }
        g_nav.haveRoute = gps;
        if (gps) trackRoute(p);
        g_nav.byRoad = gps || (len > 0 && len >= g_nav.straight * 0.8f && len < g_nav.straight * 6.f + 500.f);
        g_nav.route = gps ? g_nav.remaining : g_nav.byRoad ? static_cast<float>(len) : g_nav.straight;
        if (gps && !g_nav.foundLogged) {
            g_nav.foundLogged = true;
            char b[200];
            snprintf(b, sizeof(b), "VINCO: navigation: route from GPS slot %d %llu ms after the waypoint: %d points, %.0f m, %d turns on the first 1.5 km",
                     g_nav.slot, static_cast<unsigned long long>(now - g_nav.setAt), g_nav.n, g_nav.length, g_nav.turnCount);
            logLine(b);
        }
        if (g_nav.logs < 12 && (g_nav.logs == 0 || g_nav.byRoad != g_navLastByRoad)) {
            ++g_nav.logs;
            char b[160];
            snprintf(b, sizeof(b), "VINCO: navigation widget: route found %d, route length %d m, straight line %.0f m -> %s",
                     found ? 1 : 0, len, g_nav.straight, g_nav.byRoad ? "by road" : "straight line");
            logLine(b);
        }
        g_navLastByRoad = g_nav.byRoad;
        const int hr = CLOCK::GET_CLOCK_HOURS();  // 1 by day, 0 by night, ramps at dawn and dusk
        g_nav.light = hr >= 8 && hr < 18 ? 1.f : hr >= 20 || hr < 5 ? 0.f : hr < 8 ? (hr - 5) / 3.f : (20 - hr) / 2.f;
    }
    if (!g_nav.on) return;
    // Every frame: in a vehicle from the car's nose, as a car navigation does; on foot from where the camera looks.
    const Vehicle v = myVehicle();
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float s = ENTITY::GET_ENTITY_SPEED(v.valid() ? Entity(v) : Entity(me()));
    g_nav.speed = std::isfinite(s) ? s : 0.f;
    g_nav.straight = vinco::mapDistance(p, g_nav.dest);
    if (g_nav.straight < kNavArrive) {  // there: hide until the next waypoint
        g_navArrived = true;
        g_navArrivedAt = g_nav.dest;
        g_nav.on = false;
        g_nav.haveRoute = false;
        g_nav.n = 0;
        logLine("VINCO: navigation: arrived - the banner hides until the next waypoint");
        return;
    }
    if (g_nav.haveRoute) {
        trackRoute(p);
        g_nav.route = g_nav.remaining;
    }
    laneTick(v, p);
    // on foot the camera's yaw: radians in this build (degrees only when the rotation check found degrees)
    const float facing = v.valid() ? headingDeg(v) : CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f);
    // Headings as the game counts them: 0 = north, growing to the left (west = 90). The arrow aims a little ahead on
    // the road (further at speed), back to the road when you left it, straight at the waypoint without a route.
    const Vector3 aim = !g_nav.haveRoute ? g_nav.dest
                        : g_nav.offRoute ? routeAt(g_nav.along)
                                         : routeAt(g_nav.along + std::clamp(g_nav.speed * 2.2f, 25.f, 70.f));
    const float toAim = std::atan2(-(aim.x - p.x), aim.y - p.y) * 57.29578f;
    const float target = std::atan2(-(g_nav.dest.x - p.x), g_nav.dest.y - p.y) * 57.29578f;
    float cw = std::fmod(-(toAim - facing), 360.f);  // clockwise on screen from straight ahead
    if (cw < 0.f) cw += 360.f;
    float diff = std::fmod(cw - g_nav.angle + 540.f, 360.f) - 180.f;  // the shorter way round
    if (!std::isfinite(diff)) diff = 0.f;
    // Smooth at any frame rate: about 90 % of the way in a quarter of a second.
    const float dt = std::clamp((now - g_nav.frameAt) / 1000.f, 0.f, 0.25f);
    g_nav.frameAt = now;
    const float k = std::fabs(diff) > 150.f ? 1.f : 1.f - std::exp(-dt * 9.f);
    g_nav.angle = std::fmod(g_nav.angle + diff * k + 360.f, 360.f);
    g_nav.head = static_cast<int>(g_nav.angle / (360.f / vhspeedo::kHeads) + 0.5f) % vhspeedo::kHeads;
    g_nav.bearing = std::fmod(360.f - target, 360.f);  // clockwise from north, as on a compass
    if (g_nav.bearing < 0.f) g_nav.bearing += 360.f;
}

// Text with a dark rim (four shadows, then the text): readable on any background.
void rimText(const char* s, float x, float y, float size, uint32_t colour, int align, uint32_t rimAlpha) {
    const float oy = std::max(0.0007f, size * 0.045f), ox = oy * 9.f / 16.f;
    const uint32_t rim = rimAlpha & 0xFF;
    const float dx[4] = {-ox, ox, -ox, ox}, dy[4] = {-oy, -oy, oy, oy};
    for (int i = 0; i < 4 && !styled(); ++i) wText(s, x + dx[i], y + dy[i], size, rim, align);
    wText(s, x, y, size, colour, align);
}

std::string navDistance(float m) {
    char b[32];
    if (g_unit) {
        if (m < 320.f) snprintf(b, sizeof(b), "%.0f yd", std::round(m * 1.0936f / 10.f) * 10.f);
        else snprintf(b, sizeof(b), "%.1f mi", m / 1609.344f);
    } else {
        if (m < 1000.f) snprintf(b, sizeof(b), "%.0f m", std::round(m / 10.f) * 10.f);
        else snprintf(b, sizeof(b), "%.1f km", m / 1000.f);
    }
    return b;
}

// The banner's box: kNavW wide, kNavBoxH high (the badge; the capsule is kNavH high, centred on it).
constexpr float kNavW = 0.235f, kNavH = 0.066f, kNavBoxH = kNavH * 1.16f;
vhlayout::Size navSize() { return g_navLook == vhlayout::NAV_BANNER ? vhlayout::Size{kNavW, kNavBoxH} : vhlayout::kNavSizes[std::clamp(g_navLook, 0, 2)]; }
void navBox(bool, float& x, float& y) { standAt(2, navSize().w * widgetScale(2), navSize().h * widgetScale(2), x, y); }

const char* navInstruction(int kind) {
    static const char* const k[9] = {"Straight on", "Bear right", "Turn right", "Sharp right", "Make a U-turn",
                                     "Bear left", "Turn left", "Sharp left", "You have arrived"};
    return k[std::clamp(kind, 0, 8)];
}
void drawIcon(int tex, int kind, float cx, float cy, float h, float opacity) {
    const float w = h * 9.f / 16.f;
    const int* a = vhspeedo::kIconAt[std::clamp(kind, 0, 8)];
    wImg(tex, cx - w / 2, cy - h / 2, w, h, a[0], a[1], vhspeedo::kIcon, vhspeedo::kIcon, opacity);
}
void drawHead(int tex, int index, float x, float y, float h, float opacity) {
    const int* a = vhspeedo::kHeadAt[((index % vhspeedo::kHeads) + vhspeedo::kHeads) % vhspeedo::kHeads];
    wImg(tex, x, y, h * 9.f / 16.f, h, a[0], a[1], vhspeedo::kHead, vhspeedo::kHead, opacity);
}

void drawNav(bool, bool preview) {
    if (!preview && (!g_navWidget || g_open || screen() || g_widgetsHidden || !playing())) return;
    const bool gone = !preview && (!g_nav.on || ridingNow());  // on its way out: what it showed last
    if (!appear(2, !gone)) return;
    g_wheelDrawn += !preview;
    const int tex = speedoTexture();
    const bool banner = g_navLook == vhlayout::NAV_BANNER, before = banner && older(2);
    if (tex < 0 && before) return;  // that banner is all art from VINCO_Speedo.png
    float x, y;
    navBox(true, x, y);
    WidgetScale scaled(x, y, widgetScale(2), 2);
    constexpr float ax = 9.f / 16.f;  // height units to width units
    const float light = preview ? 1.f : g_nav.light, D = kNavBoxH, H = kNavH, cy = y + D / 2;
    // The state: arrived, a turn ahead, follow the road, the game still finding the route, or the direct line.
    const ULONGLONG now = GetTickCount64();
    const bool here = !preview && (g_nav.straight < 40.f || (g_nav.haveRoute && g_nav.remaining < 25.f));
    static bool lastRoute = false;
    const bool route = preview || (gone ? lastRoute : g_nav.haveRoute);
    if (!preview) lastRoute = route;
    const bool turnShown = preview || (route && g_nav.turn >= 0 && g_nav.turnIn < 1500.f);
    const bool finding = !preview && !route && !g_nav.byRoad && now - g_nav.setAt < 4000;
    const int kind = preview ? T_RIGHT : here ? T_ARRIVE : turnShown ? g_nav.turns[g_nav.turn].kind : T_STRAIGHT;
    const float turnIn = preview ? 184.f : g_nav.turnIn;
    const float left = preview ? 3060.f : g_nav.byRoad ? g_nav.route : g_nav.straight;
    const float bcx = x + D / 2 * ax;
    // The next turn took the place of the last one: its symbol swells for a moment (2026-12-22).
    static float lastIn = 0.f;
    static ULONGLONG turnedAt = 0;
    if (!preview && turnShown && turnIn > lastIn + 30.f) turnedAt = now;
    if (!preview) lastIn = turnShown ? turnIn : 0.f;
    const float pop = 1.f + 0.20f * after(turnedAt, 380.f);
    std::string big, line;
    if (here) { big = "Here"; line = navInstruction(T_ARRIVE); }
    else if (finding) { big = navDistance(g_nav.straight); line = "Finding the route\xE2\x80\xA6"; }
    else if (turnShown) { big = navDistance(turnIn); line = std::string(navInstruction(kind)) + (banner ? "  \xC2\xB7  " + navDistance(left) + " left" : ""); }
    else if (route || g_nav.byRoad) { big = navDistance(left); line = "Follow the road"; }
    else {
        static const char* const kCompass[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        big = navDistance(g_nav.straight);
        line = std::string("Direct  \xC2\xB7  towards ") + vhwords::point(kCompass[static_cast<int>(g_nav.bearing / 45.f + 0.5f) % 8], [](const std::string& s) { return vhlang::tr(s); });
    }
    const int then = preview ? -1 : g_nav.then;
    char time[32] = "";
    if (const float speed = preview ? 17.f : g_nav.speed; speed >= 2.f && !here) {
        const long s = static_cast<long>(left / speed);
        if (s >= 3600) snprintf(time, sizeof(time), "%ld h %02ld", s / 3600, s / 60 % 60);
        else if (s >= 60) snprintf(time, sizeof(time), "%ld min", (s + 30) / 60);
        else snprintf(time, sizeof(time), "%ld s", s);
    }
    if (!before) {
        same::Banner n;
        n.kind = route || here ? kind : static_cast<int>(T_STRAIGHT), n.big = std::move(big), n.line = std::move(line), n.dim = finding, n.swell = pop;
        n.arrow = !route && !here, n.angle = static_cast<float>(g_nav.head * 360 / vhspeedo::kHeads);
        if (then >= 0 && turnShown && !here) n.then = g_nav.turns[then].kind;
        n.time = time;  // the banner has room for one of the two: the turn after the next
        if (turnShown && !here) n.share = preview ? 0.6f : std::clamp(1.f - turnIn / std::max(g_nav.turnFrom, 1.f), 0.f, 1.f);
        if (banner) return modern() ? md::banner(x, y, kNavW, kNavBoxH, n) : same::banner(x, y, kNavW, kNavBoxH, n);
        if (preview) n.then = T_LEFT;
        if (turnShown && !here) n.left = navDistance(left) + " left";
        const vhlayout::Size size = navSize();
        return g_navLook == vhlayout::NAV_BAR ? bare::bar(x, y, size.w, size.h, n) : bare::card(x, y, size.w, size.h, n);
    }
    if (styled()) {  // like the game's turn banner: a card and a cyan square with the turn in it
        wCard(x, cy - H / 2, kNavW, H, 0.012f, pulse() ? kPulsePink : 0);
        const float q = H * 0.74f * pop;
        if (pulse()) pRound(bcx - q / 2 * ax, cy - q / 2, q * ax, q, 0.010f, kPulsePink, kPulseOrange, false);
        else wRound(bcx - q / 2 * ax, cy - q / 2, q * ax, q, 0.009f, g_style.design == D_GAME_LIGHT ? 0x1597BEFF : slate() && !pale() ? slateNow().k.chosen : accentNow());
        drawIcon(tex, route || here ? kind : static_cast<int>(T_STRAIGHT), bcx, cy, q * 0.74f, finding ? 0.5f : 1.f);
    } else {
        // The capsule, three slices so its round ends keep their shape; the badge covers its left end.
        const int* c = vhspeedo::kCap;
        const float sc = H / (c[3] - 2 * vhspeedo::kCapMargin), m = vhspeedo::kCapMargin * sc;
        const float end = (vhspeedo::kCapMargin + vhspeedo::kCapRadius) * sc * ax;
        const float x0 = x + D * 0.12f * ax - m * ax, x1 = x + kNavW + m * ax, top = cy - H / 2 - m, hh = H + 2 * m;
        const float glass = 0.62f + 0.28f * light;
        wImg(tex, x0, top, end, hh, c[0], c[1], vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[3], glass);
        wImg(tex, x0 + end, top, std::max(0.f, x1 - x0 - 2 * end), hh, c[0] + vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[1],
                        c[2] - 2 * (vhspeedo::kCapMargin + vhspeedo::kCapRadius), c[3], glass);
        wImg(tex, x1 - end, top, end, hh, c[0] + c[2] - vhspeedo::kCapMargin - vhspeedo::kCapRadius, c[1],
                        vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[3], glass);
        // The badge: dark glass, a mint ring with a glow; the turn symbol (or, without a route, the arrow) inside.
        const int* bd = vhspeedo::kBadge;
        const float bs = D / (bd[3] - 2 * vhspeedo::kBadgeMargin), outer = bd[3] * bs;
        wImg(tex, bcx - outer / 2 * ax, cy - outer / 2, outer * ax, outer, bd[0], bd[1], bd[2], bd[3], 0.42f + 0.18f * light);
        if (route || here) drawIcon(tex, kind, bcx, cy, D * 0.58f * pop, 1.f);
        else drawHead(tex, g_nav.head, bcx - D * 0.3f * ax, cy - D * 0.3f, D * 0.6f, finding ? 0.5f : 1.f);
    }
    // A thin divider, then the text: the small arrow and the big distance, the instruction below.
    const float div = styled() ? bcx + H * 0.37f * ax - 0.0020f : bcx + (D / 2 + 0.012f) * ax;
    if (!styled()) wRect(div, cy - H * 0.27f, 0.0011f, H * 0.54f, 0xFFFFFF40);
    const float tx = div + 0.011f, row1 = cy - H * 0.43f, row2 = cy + H * 0.08f;
    const uint32_t rim = 0x30 + static_cast<uint32_t>((1.f - light) * 0x30);
    const float hs = H * 0.30f;
    const bool head = !here && (!styled() || !route);  // the game's banner has no second arrow
    if (head) drawHead(tex, preview ? 0 : g_nav.head, tx, row1 + H * 0.05f, hs, 1.f);
    rimText(big.c_str(), tx + (head ? hs * ax + 0.005f : 0.f), row1, H * 0.40f, 0xF4F7FAFF, 0, rim);
    {  // a long sentence gets smaller, then shorter, before it runs into the bar on its right
        const std::string shown = vhlang::tr(line);
        const float most = (x + kNavW - 0.016f - (turnShown && !here ? 0.052f + 0.006f : 0.f) - tx) * 16.f / 9.f, wide = vhfont::width(shown, H * 0.205f);
        const float size = H * 0.205f * std::clamp(most / std::max(wide, 0.001f), 0.82f, 1.f);
        const vhlang::AsItIs plain;
        rimText(vhfont::cut(shown, size, most * 1.005f).c_str(), tx, row2, size, 0xE6EBF1FF, 0, rim);
    }
    // On the right: the turn after this one when it follows closely, else the time to the waypoint; the bar fills as
    // the turn comes closer.
    const float rx = x + kNavW - 0.016f, barW = 0.052f;
    if (then >= 0 && turnShown && !here) {
        wText("then", rx - H * 0.36f * ax - 0.003f, row1 + H * 0.12f, H * 0.15f, 0xC9D1DBFF, 2);
        if (pale()) wRound(rx - H * 0.36f * ax, row1 + H * 0.02f, H * 0.36f * ax, H * 0.36f, 0.005f, 0x2B2838D0);
        drawIcon(tex, g_nav.turns[then].kind, rx - H * 0.18f * ax, row1 + H * 0.20f, H * 0.36f, 0.95f);
    } else if (!here) {
        rimText(time, rx, row1 + H * 0.07f, H * 0.22f, 0xC9D1DBFF, 2, rim);
    }
    if (turnShown && !here) {
        const float frac = preview ? 0.6f : glideBar(glideKey("turn", 2), std::clamp(1.f - turnIn / std::max(g_nav.turnFrom, 1.f), 0.f, 1.f));
        const float bh = H * 0.085f, by = row2 + H * 0.07f, bx = rx - barW;
        wBar(tex, bx, by, barW, bh, frac);
    }
}

// ---- Arrange widgets (2026-12-19): the weather widget, the speedometer and the navigation widget can be dragged with
// the mouse anywhere on the screen (Arrange widgets: menu.cpp drives the mode, here are the boxes, the drawing and the
// file). The places are kept in VINCO_Widgets.ini beside the menu, as screen fractions, so they fit any resolution.
const char* const kWidgetNames[kWidgets] = {"Weather", "Speedometer", "Navigation", "Story meters", "Mod meters", "Status", "Wanted", "Weapon", "Money", "Compass", "Rear view",
                                          "Flight and boat", "Swim, climb and fall", "Cabin", "Carried weapons", "Clock", "Finds", "Minimap", "Radio", "Trip computer"};
void metersBox(float& x, float& y, float& w, float& h);
void modMetersBox(bool preview, float& x, float& y, float& w, float& h);  // mod_meters.inc
void statusBox(bool preview, float& x, float& y, float& w, float& h);  // status_widget.inc
void wantedBox(float& x, float& y, float& w, float& h);  // wanted_widget.inc
void weaponBox(float& x, float& y, float& w, float& h);  // weapon_widget.inc
void moneyBox(float& x, float& y, float& w, float& h);  // hud_widgets.inc
void compassBox(float& x, float& y, float& w, float& h);
void mirrorBox(float& x, float& y, float& w, float& h);
void moreBox(int i, float& x, float& y, float& w, float& h);  // more_widgets.inc
bool moreChosen(int i);
void drawMore(bool preview);
void radioBox(float& x, float& y, float& w, float& h);  // radio_widget.inc
bool radioUp();
void tripBox(float& x, float& y, float& w, float& h);  // trip_widget.inc
extern int g_moneyWidget, g_compassWidget, g_streetNames, g_mirrorWidget, g_minimap, g_radioWidget;
void minimapBox(float& x, float& y, float& w, float& h);  // minimap_widget.inc
extern bool g_modMeters, g_status;
extern int g_weaponWidget, g_wantedWidget, g_policeSight, g_meters, g_navWidget;
// Where the story values (relationship, Jason, Lucia) go while the status widget is on (2026-12-22, asked for): part of it,
// hidden at first, folded out to one side, or a widget of their own as before.
enum StoryPlace { STORY_HIDDEN, STORY_RIGHT, STORY_LEFT, STORY_BELOW, STORY_ABOVE, STORY_OWN };
int g_statusStory = STORY_HIDDEN;
bool storyInStatus() { return g_status && g_statusStory != STORY_OWN; }
bool storyBox(bool preview, float& x, float& y, float& w, float& h);  // status_widget.inc: where the folded-out part is
// The arrange screen shows what is on (2026-12-21); nothing on: all of them, to set up first.
bool widgetChosen(int i) {
    if (i >= kFirstMore && i < kFirstMore + kMore) return moreChosen(i);
    if (i == W_MINIMAP) return g_minimap != 0;
    if (i == W_TRIP) return g_tripWidget != 0;
    if (i == W_RADIO) return radioUp() || (::g_arrange && g_radioWidget != 0);  // it is arranged without music, too
    const bool on[kFirstMore] = {g_widget != 0, g_wish.screen.dial, g_navWidget != 0, g_meters != 0 && !storyInStatus(), g_modMeters && !g_status && !vhmeter::all().empty(), g_status, g_wantedWidget != 0 || g_policeSight != 0, g_weaponWidget != 0, g_moneyWidget != 0, g_compassWidget != 0 || g_streetNames != 0, g_mirrorWidget != 0};
    return on[i];
}
// Somebody switched it on: the street line and the radio's widget are on from the start, neither of them alone says so.
bool widgetWanted(int i) { return widgetChosen(i) && (i != 9 || g_compassWidget) && (i != W_RADIO || radioUp()); }
bool widgetOn(int i) {
    bool any = false;
    for (int k = 0; k < kWidgets; ++k) any = any || widgetWanted(k);
    return !any || widgetChosen(i);
}
void widgetBox(int i, float& x, float& y, float& w, float& h) {
    if (i == 0) { weatherBox(x, y); w = kWeatherW * widgetScale(0); h = kWeatherH * widgetScale(0); return; }
    if (i == 1) { speedoBox(x, y, w, h); return; }
    if (i == 3) { metersBox(x, y, w, h); return; }
    if (i == 4) { modMetersBox(true, x, y, w, h); return; }
    if (i == 5) { statusBox(true, x, y, w, h); return; }
    if (i == 6) { wantedBox(x, y, w, h); return; }
    if (i == 7) { weaponBox(x, y, w, h); return; }
    if (i == 8) { moneyBox(x, y, w, h); return; }
    if (i == 9) { compassBox(x, y, w, h); return; }
    if (i == 10) { mirrorBox(x, y, w, h); return; }
    if (i == W_MINIMAP) { minimapBox(x, y, w, h); return; }
    if (i == W_RADIO) { radioBox(x, y, w, h); return; }
    if (i == W_TRIP) { tripBox(x, y, w, h); return; }
    if (i >= kFirstMore) { moreBox(i, x, y, w, h); return; }
    navBox(true, x, y);
    w = navSize().w * widgetScale(2); h = navSize().h * widgetScale(2);
}
int widgetAt(float mx, float my) {  // the topmost under the mouse: navigation, speedometer, weather
    for (int i = kWidgets - 1; i >= 0; --i) {
        if (!widgetOn(i)) continue;
        float x, y, w, h;
        widgetBox(i, x, y, w, h);
        if (mx >= x && mx <= x + w && my >= y && my <= y + h) return i;
    }
    return -1;
}
void placeWidget(int i, float x, float y, bool mid = false) {
    float bx, by, w, h;
    widgetBox(i, bx, by, w, h);
    g_place[i] = {std::clamp(mid ? vhlayout::midX(w) : x, 0.f, std::max(0.f, 1.f - w)), std::clamp(y, 0.f, std::max(0.f, 1.f - h)), mid};
    standsAgain();
}
// The magnet (2026-12-22, asked for): while a widget is dragged it catches on its neighbours - side by side with a small
// gap, or edge to edge and centre to centre - and on the screen's margins. Near the middle of the screen it goes there, and stays centred
// whatever its size becomes (2026-12-24); the middle comes before the neighbours. ALT held: free.
bool g_magnet = true;
struct Guide { float at = -1.f, from = 0.f, to = 1.f; } g_guideX, g_guideY;  // the line it caught on, drawn while it is in hand
constexpr float kSnapX = 0.0085f, kSnapY = 0.0150f, kGapX = 0.0030f, kGapY = 0.0053f, kEdgeX = 0.012f, kEdgeY = 0.021f;
void moveWidget(int i, float x, float y) {
    g_guideX = g_guideY = Guide{};
    if (!g_magnet || (GetAsyncKeyState(VK_MENU) & 0x8000)) return placeWidget(i, x, y);
    float ox, oy, w, h;
    widgetBox(i, ox, oy, w, h);
    const bool mid = vhlayout::nearMid(x, w);
    if (mid) x = vhlayout::midX(w);
    float bestX = mid ? 0.f : kSnapX, bestY = kSnapY, toX = x, toY = y;
    Guide gx, gy;
    if (mid) gx = {0.5f, 0.f, 1.f};
    const auto tryX = [&](float want, float line, float from, float to) {
        if (want < 0.f || want + w > 1.f || std::fabs(want - x) >= bestX) return;
        bestX = std::fabs(want - x), toX = want, gx = {line, from, to};
    };
    const auto tryY = [&](float want, float line, float from, float to) {
        if (want < 0.f || want + h > 1.f || std::fabs(want - y) >= bestY) return;
        bestY = std::fabs(want - y), toY = want, gy = {line, from, to};
    };
    for (int j = 0; j <= kWidgets; ++j) {  // the last one: the story values folded out of the status widget
        float bx, by, bw, bh;
        if (j < kWidgets) {
            if (j == i || !widgetOn(j)) continue;
            widgetBox(j, bx, by, bw, bh);
        } else if (i == 5 || !widgetOn(5) || !storyBox(true, bx, by, bw, bh)) continue;
        const float apartX = std::max(bx - (x + w), x - (bx + bw)), apartY = std::max(by - (y + h), y - (by + bh));  // below 0: they overlap that way
        const float fromY = std::min(y, by), toYl = std::max(y + h, by + bh), fromX = std::min(x, bx), toXl = std::max(x + w, bx + bw);
        if (apartY < 0.010f) {  // beside it
            tryX(bx + bw + kGapX, bx + bw + kGapX / 2, fromY, toYl);
            tryX(bx - w - kGapX, bx - kGapX / 2, fromY, toYl);
        }
        if (apartX < 0.006f) {  // above or below it
            tryY(by + bh + kGapY, by + bh + kGapY / 2, fromX, toXl);
            tryY(by - h - kGapY, by - kGapY / 2, fromX, toXl);
        }
        if (apartX > 0.08f || apartY > 0.12f) continue;  // edges only with a neighbour, not across the screen
        tryX(bx, bx, fromY, toYl), tryX(bx + bw - w, bx + bw, fromY, toYl), tryX(bx + (bw - w) / 2, bx + bw / 2, fromY, toYl);
        tryY(by, by, fromX, toXl), tryY(by + bh - h, by + bh, fromX, toXl), tryY(by + (bh - h) / 2, by + bh / 2, fromX, toXl);
    }
    tryX(kEdgeX, kEdgeX, 0.f, 1.f), tryX(1.f - kEdgeX - w, 1.f - kEdgeX, 0.f, 1.f);
    tryY(kEdgeY, kEdgeY, 0.f, 1.f), tryY(1.f - kEdgeY - h, 1.f - kEdgeY, 0.f, 1.f), tryY(0.5f - h / 2, 0.5f, 0.f, 1.f);
    g_guideX = gx, g_guideY = gy;
    placeWidget(i, toX, toY, mid);
}
KeptFile g_widgetFile;
bool g_centredOnce = false, g_homesOnce = false;  // done for this file: see interface.inc
static_assert(vhplaces::kKept == kWidgets, "each widget has its lines in the file");
vhplaces::File placesNow() {
    vhplaces::File f;
    for (int i = 0; i < kWidgets; ++i) f.widget[i] = {g_place[i].x, g_place[i].y, 60 + 10 * sizeOf(i), designOf(i), g_opacity[i], whenOf(i), g_place[i].mid, olderKept(i)};
    for (int i = 0; i < 2; ++i) f.who[i] = {g_critKept[i].ok, g_critKept[i].v};
    f.centred = g_centredOnce, f.homes = g_homesOnce, f.looks = true;
    return f;
}
CopyBeside g_testCopy;     // VINCO_Widgets.before-test.ini, see keepForTest
std::string g_placesText;  // what the file is to hold
void savePlaces() {
    if (g_widgetFile.unread()) return;  // loadPlaces said so
    g_placesText = vhplaces::fileText(placesNow()), g_testCopy.look();
    if (!g_widgetFile.write(menuFile(L"VINCO_Widgets.ini"), g_placesText)) logLine("VINCO: widgets: VINCO_Widgets.ini could not be written"), notWritten("VINCO_Widgets.ini");
}
void loadPlaces() {
    static bool done = false;
    if (done) return;
    done = true;
    std::error_code ec;  // the game ended in the middle of a release test: the file from before it counts
    if (std::filesystem::exists(menuFile(L"VINCO_Widgets.before-test.ini"), ec)) {
        std::filesystem::rename(menuFile(L"VINCO_Widgets.before-test.ini"), menuFile(L"VINCO_Widgets.ini"), ec);
        logLine(ec ? "VINCO: widgets: the file from before the release test could not be put back" : "VINCO: widgets: places and looks from before the release test are back");
    }
    textcore::Lines lines = g_widgetFile.read(menuFile(L"VINCO_Widgets.ini"));
    if (g_widgetFile.unread()) logLine("VINCO: VINCO_Widgets.ini cannot be read just now: the widgets stand where they stand by themselves, and the file is left alone until the next start");
    vhplaces::File f = placesNow();
    f.looks = false;  // only the file itself can say that
    vhplaces::readFile(lines, f, kDesigns);
    for (int i = 0; i < kWidgets; ++i) {
        const vhplaces::Widget& w = f.widget[i];
        g_place[i] = {w.x, w.y, w.mid}, sizeOf(i) = (w.size - 60 + 5) / 10, designOf(i) = vhwlook::drawnAs(i, w.design), g_opacity[i] = w.opacity, setWhen(i, w.when);
        if (i < kOlder) g_older[i] = w.earlier;
    }
    // "Skin for all widgets" is kept nowhere by itself (put back from the settings it gave every widget that look again, over the looks
    // read just now). The row shows the look they all have, when they have one.
    if (const int all = vhwlook::lookOfAll(kWidgets, [](int i) { return designOf(i); }); all >= 0) g_skinAll = all;
    for (int i = 0; i < 2; ++i) g_critKept[i] = {f.who[i].known, f.who[i].value};
    g_centredOnce = f.centred, g_homesOnce = f.homes;
    standsAgain();
}
struct Before { Place place; int size = 4, design = 0, opacity = 100, when = 0; bool older = false; } g_before[kWidgets];  // when it started, for ESC
void arrangeBegin() { for (int i = 0; i < kWidgets; ++i) g_before[i] = {g_place[i], sizeOf(i), designOf(i), g_opacity[i], whenOf(i), olderKept(i)}; }
void arrangeCancel() {
    for (int i = 0; i < kWidgets; ++i)
        standsAgain(), g_place[i] = g_before[i].place, sizeOf(i) = g_before[i].size, designOf(i) = g_before[i].design, g_opacity[i] = g_before[i].opacity, setWhen(i, g_before[i].when), setOlder(i, g_before[i].older);
}
// The release test tries every design and every mod that moves widgets (2026-12-22: afterwards yours had changed): all of it is
// kept at its start and put back at its end, and the file beside it covers a crash in between.
Before g_testBefore[kWidgets];
bool g_testKept = false;
void keepForTest() {
    if (g_testKept) return;
    savePlaces();
    // From what stands now, not from the file: that one may still have the test before this one in it. A file that could not be read at the
    // start is not written by the test either, and needs no copy.
    if (!g_widgetFile.unread() && !g_testCopy.make(menuFile(L"VINCO_Widgets.before-test.ini"), g_placesText))
        logLine("VINCO: widgets: no copy of your places could be made for the release test; they come back only if the game does not end in between");
    for (int i = 0; i < kWidgets; ++i) g_testBefore[i] = {g_place[i], sizeOf(i), designOf(i), g_opacity[i], whenOf(i), olderKept(i)};
    g_testKept = true;
}
void tickTestCopy() {
    if (g_testCopy.goes()) g_testCopy.tick(g_widgetFile, menuFile(L"VINCO_Widgets.ini"), g_placesText, menuFile(L"VINCO_Widgets.before-test.ini"), GetTickCount64());
}
void backFromTest() {
    if (!g_testKept) return;
    g_testKept = false;
    for (int i = 0; i < kWidgets; ++i)
        standsAgain(), g_place[i] = g_testBefore[i].place, sizeOf(i) = g_testBefore[i].size, designOf(i) = g_testBefore[i].design, g_opacity[i] = g_testBefore[i].opacity, setWhen(i, g_testBefore[i].when), setOlder(i, g_testBefore[i].older);
    savePlaces();
    if (g_widgetFile.unread()) return;  // there is no copy
    filecore::settle(menuFile(L"VINCO_Widgets.ini"));
    g_testCopy.mayGo(), tickTestCopy();  // it goes only when yours are on the disk again
    if (g_testCopy.goes()) logLine("VINCO: widgets: VINCO_Widgets.ini cannot be written just now: the copy from before the release test stays until it can");
}
void resetPlace(int i) {
    if (i < 0 || i >= kWidgets) return;
    g_place[i] = Place{}, standsAgain();
    sizeOf(i) = 4, designOf(i) = D_MODERN, g_opacity[i] = 100, setWhen(i, 0), setOlder(i, false);
}
// + / - while arranging, and the menu's size rows: keeps the widget on screen and the file current.
void resizeWidget(int i, int step) {
    if (i < 0 || i >= kWidgets) return;
    float x, y, w, h, wide, tall;
    widgetBox(i, x, y, w, h);
    sizeOf(i) = std::clamp(sizeOf(i) + step, 0, 10), standsAgain();
    if (!placed(i)) return;
    widgetBox(i, x, y, wide, tall);
    const vhlayout::Spot at = vhlayout::resized({g_place[i].x, g_place[i].y, g_place[i].mid}, {w, h}, {wide, tall});
    g_place[i] = {at.x, at.y, at.mid}, standsAgain();
}
// vh.widget_look (2026-12-21): size, opacity and design of one widget (its key in VINCO_Widgets.ini) or of all; values
// below 0 stay as they are. out: the values now (all: those of the status widget).
bool widgetLook(const std::string& name, int* size, int* opacity, int* design) {
    int one = -1;
    for (int i = 0; i < kWidgets; ++i) if (name == vhplaces::kKeys[i]) one = i;
    if (one < 0 && name != "all") return false;
    bool changed = false;
    for (int i = 0; i < kWidgets; ++i) {
        if (one >= 0 && i != one) continue;
        if (*size >= 0) resizeWidget(i, (std::clamp(*size, 60, 160) - 60 + 5) / 10 - sizeOf(i)), changed = true;
        if (*opacity >= 0) g_opacity[i] = std::clamp(*opacity, 20, 100), changed = true;
        if (*design >= 0) setDesign(i, std::clamp(*design, 0, kDesigns - 1)), changed = true;
    }
    if (changed) savePlaces();
    const int i = one >= 0 ? one : 5;
    *size = 60 + 10 * sizeOf(i), *opacity = g_opacity[i];
    const int look = one >= 0 ? -1 : vhwlook::lookOfAll(kWidgets, [](int k) { return designOf(k); });  // of all: the status widget keeps its look when they get Slate
    *design = look >= 0 ? look : designOf(i);
    return true;
}
// The row "Skin for all widgets". Those that keep their look do not follow Slate; and as the arrow keys pass every other look on the way to it,
// they get back what they had before the last twenty seconds of trying.
void designAll(int design) {
    static int had[kWidgets];
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (!at || now - at > 20000)
        for (int i = 0; i < kWidgets; ++i) had[i] = designOf(i);
    at = now;
    for (int i = 0; i < kWidgets; ++i) setDesign(i, vhwlook::afterAll(i, design, had[i]));
    savePlaces();
}
void resetPlaces() {
    for (int i = 0; i < kWidgets; ++i) resetPlace(i);
    savePlaces();
}
// "Put all in order": every widget where it stands by itself. Its size, opacity and look stay.
void orderPlaces() {
    for (Place& p : g_place) p = Place{};
    g_widgetPos = vhlayout::BY_ITSELF, standsAgain();
}
void frameBox(float x, float y, float w, float h, uint32_t c) {
    const float t = 0.0022f, tx = t * 9.f / 16.f;
    vhtheme::rect(x, y, w, t, c);
    vhtheme::rect(x, y + h - t, w, t, c);
    vhtheme::rect(x, y, tx, h, c);
    vhtheme::rect(x + w - tx, y, tx, h, c);
}
void drawMeters(bool preview);
void drawModMeters(bool preview);  // mod_meters.inc
void drawStatus(bool preview);  // status_widget.inc
void drawWanted(bool preview);  // wanted_widget.inc
void drawWeapon(bool preview);  // weapon_widget.inc
void drawMoney(bool preview);  // hud_widgets.inc
void drawCompass(bool preview);
void drawRadio(bool preview);
void drawTrip(bool preview);
void drawMirror(bool preview);
void drawMinimap(bool preview);  // minimap_widget.inc
void talkDraw(bool preview);  // talk_menu.inc
extern bool g_talkSheet;
// The panel at the edge of the widget that was clicked: opacity, size, design, back to normal. Hit areas and drawing use
// the same boxes (screen fractions).
constexpr float kEditW = 0.176f, kEditH = 0.271f, kEditIn = 0.010f;
int g_editWidget = -1;
enum EditPart { E_NONE = -1, E_PANEL, E_OPACITY, E_SIZE, E_DESIGN0, E_WHEN0 = E_DESIGN0 + kDesigns, E_RESET = E_WHEN0 + vhscene::kWhens, E_CLOSE, E_STORY0, E_LAST = E_STORY0 + 5, E_OLDER };
constexpr float kEditStory = 0.074f;  // more height for the status widget: where its story values fold out to
constexpr float kEditOlder = 0.029f;  // and for the four that had a look of their own
constexpr float kEditLook = 0.026f;  // for a fourth line of looks
float editLooks() { return vhwlook::looksOf(g_editWidget) > 6 ? kEditLook : 0.f; }
float editHeight() { return kEditH + editLooks() + (g_editWidget == 5 ? kEditStory : g_editWidget < kOlder ? kEditOlder : 0.f); }
struct Box { float x, y, w, h; bool has(float mx, float my) const { return mx >= x && mx <= x + w && my >= y && my <= y + h; } };
float g_editX = 0.f, g_editY = 0.f;  // fixed while a slider is in hand, so the panel does not run away from the mouse
std::pair<std::vector<vhplaces::Box>, std::vector<int>> widgetBoxes();
void editPlace() {
    float wx, wy, ww, wh;
    widgetBox(g_editWidget, wx, wy, ww, wh);
    // Beside, over or under it, where no other widget lies: the weapon shone through the speedometer's panel (2026-12-22).
    const float eh = editHeight(), sx = std::clamp(wx + ww - kEditW, 0.005f, 0.995f - kEditW), sy = std::clamp(wy, 0.030f, 0.985f - eh);
    const vhplaces::Box spots[] = {{wx + ww + 0.008f, sy, kEditW, eh}, {wx - kEditW - 0.008f, sy, kEditW, eh},
                                   {sx, wy - eh - 0.034f, kEditW, eh}, {sx, wy + wh + 0.034f, kEditW, eh}};
    const auto others = widgetBoxes();
    for (const vhplaces::Box& s : spots) {
        bool free = vhplaces::onScreen(s);
        for (size_t i = 0; i < others.first.size() && free; ++i) free = others.second[i] == g_editWidget || !vhplaces::meet(s, others.first[i]);
        if (!free) continue;
        g_editX = s.x, g_editY = s.y;
        return;
    }
    float x = wx + ww + 0.008f;  // right of it, else left, else inside the screen
    if (x + kEditW > 0.995f) x = wx - kEditW - 0.008f;
    if (x < 0.005f) x = std::clamp(wx + ww / 2 - kEditW / 2, 0.005f, 0.995f - kEditW);
    g_editX = x;
    g_editY = std::clamp(wy, 0.100f, 0.985f - editHeight());
}
Box editPart(int part) {
    const float x = g_editX, y = g_editY, in = kEditIn, w = kEditW - 2 * in;
    if (part == E_OPACITY) return {x + in, y + 0.053f, w, 0.018f};
    if (part == E_SIZE) return {x + in, y + 0.092f, w, 0.018f};
    if (part >= E_DESIGN0 && part < E_DESIGN0 + kDesigns) {
        const int i = vhwlook::slotOf(g_editWidget, part - E_DESIGN0);  // no gap where one is not offered
        return {x + in + (i % 2) * (w / 2 + 0.002f), y + 0.116f + (i / 2) * 0.026f, w / 2 - 0.002f, 0.023f};
    }
    if (part >= E_WHEN0 && part < E_RESET) return {x + in + static_cast<float>(part - E_WHEN0) * (w / 3 + 0.001f), y + 0.212f + editLooks(), w / 3 - 0.002f, 0.023f};
    if (part == E_RESET) return {x + in, y + 0.242f + editLooks(), w / 2 - 0.002f, 0.021f};
    if (part == E_CLOSE) return {x + in + w / 2 + 0.002f, y + 0.242f + editLooks(), w / 2 - 0.002f, 0.021f};
    if (part >= E_STORY0 && part <= E_LAST) {
        const int i = part - E_STORY0;
        const float third = w / 3;
        return {x + in + (i % 3) * (third + 0.001f), y + kEditH + 0.012f + (i / 3) * 0.026f, third - 0.002f, 0.023f};
    }
    if (part == E_OLDER) return {x + in, y + kEditH + editLooks(), w, 0.021f};
    return {x, y, kEditW, editHeight()};
}
int editAt(float mx, float my) {
    if (g_editWidget < 0) return E_NONE;
    if (g_editWidget < kOlder && editPart(E_OLDER).has(mx, my)) return E_OLDER;
    for (int p = g_editWidget == 5 ? E_LAST : E_CLOSE; p >= E_PANEL; --p)
        if (!(p >= E_DESIGN0 && p < E_WHEN0 && !vhwlook::offered(g_editWidget, p - E_DESIGN0)) && editPart(p).has(mx, my)) return p;
    return E_NONE;
}
bool editIsSlider(int part) { return part == E_OPACITY || part == E_SIZE; }
void editSlide(int part, float mx) {  // a slider in hand
    if (g_editWidget < 0) return;
    const Box b = editPart(part);
    const float f = std::clamp((mx - b.x) / b.w, 0.f, 1.f);
    if (part == E_OPACITY) g_opacity[g_editWidget] = 20 + static_cast<int>(std::lround(f * 16.f)) * 5;
    if (part == E_SIZE) resizeWidget(g_editWidget, static_cast<int>(std::lround(f * 10.f)) - sizeOf(g_editWidget));
}
void editClick(int part) {
    if (g_editWidget < 0) return;
    if (part >= E_DESIGN0 && part < E_DESIGN0 + kDesigns) setDesign(g_editWidget, part - E_DESIGN0);
    if (part >= E_WHEN0 && part < E_RESET) setWhen(g_editWidget, part - E_WHEN0);
    if (part == E_RESET) resetPlace(g_editWidget);
    if (part == E_OLDER) {
        const bool on = !older(g_editWidget);
        if (on && designOf(g_editWidget) == D_MODERN) setDesign(g_editWidget, D_VINCO);  // before Modern there was that one
        setOlder(g_editWidget, on);
    }
    if (part == E_CLOSE) g_editWidget = -1;
    if (part >= E_STORY0 && part <= E_LAST) {
        g_statusStory = part - E_STORY0;
        if (g_statusStory != STORY_HIDDEN && !g_meters) g_meters = 2;  // folded out: then they are meant to be seen
    }
}
void drawEditPanel(int hot) {
    if (g_editWidget < 0) return;
    const Box p = editPart(E_PANEL);
    const int i = g_editWidget;
    wRound(p.x, p.y, p.w, p.h, 0.012f, 0x0E1118F4);
    const auto word = [](const char* s, float x, float y, float size, uint32_t c, int align) { vinco::draw::text(s, x, y, size, vhtheme::onDark(c), align); };  // the panel is dark in every mode
    word(kWidgetNames[i], p.x + kEditIn, p.y + 0.009f, 0.0165f, 0x7CF0B4FF, 0);
    auto slider = [&](int part, const char* name, const std::string& value, float f) {
        const Box b = editPart(part);
        word(name, b.x, b.y - 0.015f, 0.0125f, 0xAEB6C2FF, 0);
        word(value.c_str(), b.x + b.w, b.y - 0.015f, 0.0125f, 0xF2F5F8FF, 2);
        const float ty = b.y + b.h / 2 - 0.002f, kr = 0.0065f;
        wRound(b.x, ty, b.w, 0.004f, 0.002f, 0xFFFFFF38);
        wRound(b.x, ty, std::max(0.002f, b.w * f), 0.004f, 0.002f, 0x7CF0B4FF);
        wRound(b.x + b.w * f - kr * 9.f / 16.f, ty + 0.002f - kr, kr * 9.f / 8.f, kr * 2, kr, hot == part ? 0xFFFFFFFF : 0xDDE4ECFF);
    };
    slider(E_OPACITY, "Opacity", std::to_string(g_opacity[i]) + " %", (g_opacity[i] - 20) / 80.f);
    slider(E_SIZE, "Size", std::to_string(60 + 10 * sizeOf(i)) + " %", sizeOf(i) / 10.f);
    auto button = [&](int part, const char* label, bool on) {
        const Box b = editPart(part);
        wRound(b.x, b.y, b.w, b.h, 0.006f, on ? 0x7CF0B4FF : hot == part ? 0x3A4657FF : 0x232C39FF);
        vinco::draw::text(label, b.x + b.w / 2, b.y + b.h / 2 - 0.0078f, 0.0125f, on ? 0x0A2A23FF : 0xF2F5F8FF, 1);
    };
    for (int d = 0; d < vhwlook::looksOf(i); ++d) {
        if (!vhwlook::offered(i, d)) continue;
        const Box b = editPart(E_DESIGN0 + d);
        const bool on = designOf(i) == d;
        wRound(b.x, b.y, b.w, b.h, 0.006f, on ? 0x7CF0B4FF : hot == E_DESIGN0 + d ? 0x3A4657FF : 0x232C39FF);
        // what it looks like (2026-12-22): its card and its accent as a small sample, then its name
        const vhwlook::Look& is = vhwlook::kAll[d];
        const float sw = 0.0100f, sh = 0.0130f, sx = b.x + 0.0040f, sy = b.y + (b.h - sh) / 2;
        wRound(sx - 0.0005f, sy - 0.0009f, sw + 0.0010f, sh + 0.0018f, 0.0036f, on ? 0x0A2A23A0 : 0xFFFFFF50);
        wRound(sx, sy, sw, sh, 0.0030f, is.chip);
        if (is.mark != is.mark2) pRound(sx + 0.0016f, sy + 0.0050f, sw - 0.0032f, 0.0030f, 0.0015f, is.mark, is.mark2, true);
        else wRound(sx + 0.0016f, sy + 0.0050f, sw - 0.0032f, 0.0030f, 0.0015f, is.mark);
        vinco::draw::text(is.name, sx + sw + 0.0040f, b.y + b.h / 2 - 0.0074f, 0.0118f, on ? 0x0A2A23FF : 0xF2F5F8FF);
    }
    static const char* const kWhenNames[vhscene::kWhens] = {"By situation", "When needed", "Always"};
    word("Shown", p.x + kEditIn, p.y + 0.195f + editLooks(), 0.0125f, 0xAEB6C2FF, 0);
    for (int w = 0; w < vhscene::kWhens; ++w) button(E_WHEN0 + w, kWhenNames[w], whenOf(i) == w);
    button(E_RESET, "Back to normal", false);
    button(E_CLOSE, "Done", false);
    if (i < kOlder) button(E_OLDER, "As it looked before", older(i));
    if (i != 5) return;
    static const char* const kStoryNames[6] = {"Hidden", "Right", "Left", "Below", "Above", "Own widget"};
    word("Story values: fold out", p.x + kEditIn, p.y + kEditH - 0.005f, 0.0125f, 0xAEB6C2FF, 0);
    for (int s = 0; s < 6; ++s) button(E_STORY0 + s, kStoryNames[s], g_statusStory == s);
}
// The arrange screen: every widget with sample values, a frame and its name; the one under the mouse or in hand mint.
// The boxes of the widgets that are shown, and which widget each one is.
std::pair<std::vector<vhplaces::Box>, std::vector<int>> widgetBoxes() {
    std::pair<std::vector<vhplaces::Box>, std::vector<int>> out;
    for (int i = 0; i < kWidgets; ++i) {
        if (!widgetOn(i)) continue;
        vhplaces::Box b;
        widgetBox(i, b.x, b.y, b.w, b.h);
        out.first.push_back(b), out.second.push_back(i);
    }
    return out;
}
// "Weapon on Speedometer, ...": the widgets that lie on each other at their default places; one that was moved is where its
// owner wants it. Empty when none do. For the log and the tests.
std::string widgetsOverlapping() {
    const auto shown = widgetBoxes();
    std::string out;
    for (size_t a = 0; a < shown.first.size(); ++a)
        for (size_t b = 0; b < a; ++b)
            if (!placed(shown.second[a]) && !placed(shown.second[b]) && vhplaces::meet(shown.first[a], shown.first[b]))
                out += (out.empty() ? "" : ", ") + std::string(kWidgetNames[shown.second[a]]) + " on " + kWidgetNames[shown.second[b]];
    return out;
}
// What to do, in the middle (2026-12-21): the top centre is the compass's place. Under it the button "Put all in order".
constexpr Box kHelp{0.30f, 0.445f, 0.40f, 0.102f}, kOrder{0.425f, 0.518f, 0.15f, 0.023f};
bool g_orderHot = false;
bool orderAt(float mx, float my) { return g_orderHot = kOrder.has(mx, my); }
void drawArrange(int hot, int held, int editHot) {
    // A faint veil over the whole screen (2026-12-20). The overlay is a layered window, and Windows sends the mouse
    // through every fully transparent pixel to the game below, whose layer (VODKA) hides the pointer: with only the
    // widgets drawn, the pointer vanished everywhere else. Any pixel with some alpha keeps the mouse on the overlay.
    vhtheme::rect(0.f, 0.f, 1.f, 1.f, 0x0000001C);
    g_still = true;  // sample values, nothing glides or fades here
    if (widgetOn(W_MINIMAP)) drawMinimap(true);
    if (widgetOn(0)) drawWeatherBody();
    if (widgetOn(1)) drawSpeedo(true, true);
    float x, y, w, h;
    if (widgetOn(2)) drawNav(true, true);
    if (widgetOn(3)) drawMeters(true);
    if (widgetOn(4)) drawModMeters(true);
    if (widgetOn(5)) drawStatus(true);
    if (widgetOn(6)) drawWanted(true);
    if (widgetOn(7)) drawWeapon(true);
    if (widgetOn(8)) drawMoney(true);
    if (widgetOn(10)) drawMirror(true);
    if (widgetOn(9)) drawCompass(true);  // over the mirror's mount
    drawMore(true);
    if (widgetOn(W_RADIO)) drawRadio(true);
    if (widgetOn(W_TRIP)) drawTrip(true);
    if (g_talkSheet) talkDraw(true);
    g_still = false;
    for (int i = 0; i < kWidgets; ++i) {
        if (!widgetOn(i)) continue;
        widgetBox(i, x, y, w, h);
        const bool on = i == hot || i == held || i == g_editWidget;
        frameBox(x, y, w, h, on ? 0x7CF0B4FF : 0xFFFFFF70);
    }
    // The names: each where nothing else stands (vhplaces::nameSpot), "default place" only while there is room for it.
    std::vector<vhplaces::Box> names{{kHelp.x, kHelp.y, kHelp.w, kHelp.h}};  // the help in the middle
    if (g_editWidget >= 0) names.push_back({g_editX, g_editY, kEditW, editHeight()});
    const auto shown = widgetBoxes();
    for (size_t k = 0; k < shown.first.size(); ++k) {
        const int i = shown.second[k];
        const bool on = i == hot || i == held || i == g_editWidget;
        const std::string dot = "  \xC2\xB7  ", name = vhlang::tr(kWidgetNames[i]) + (placed(i) && g_place[i].mid ? dot + vhlang::tr("centred") : ""),
                          full = placed(i) ? name : name + dot + vhlang::tr("default place");
        const auto wide = [](const std::string& s) { return vhfont::width(s, 0.0140f) * 9.f / 16.f + 0.002f; };  // a wider screen: narrower
        bool useShort = false;
        const vhplaces::Box at = vhplaces::nameSpot(shown.first, k, names, wide(full), wide(name), &useShort);
        names.push_back(at);
        const vhlang::AsItIs plain;
        rimText((useShort ? name : full).c_str(), at.x, at.y - 0.002f, 0.0140f, on ? 0x7CF0B4FF : 0xF2F5F8FF, 0, 0xA0);
    }
    if (held >= 0) {  // what the magnet caught on
        if (g_guideX.at >= 0.f) vhtheme::rect(g_guideX.at - 0.0004f, g_guideX.from, 0.0008f, g_guideX.to - g_guideX.from, 0x7CF0B4C0);
        if (g_guideY.at >= 0.f) vhtheme::rect(g_guideY.from, g_guideY.at - 0.0007f, g_guideY.to - g_guideY.from, 0.0014f, 0x7CF0B4C0);
    }
    vhtheme::rect(kHelp.x, kHelp.y, kHelp.w, kHelp.h, 0x0E1118D8);
    vhtheme::text("Arrange widgets", 0.50f, 0.452f, 0.020f, 0x7CF0B4FF, 1);
    vhtheme::text("Drag to move  \xC2\xB7  click for opacity, size and design  \xC2\xB7  R puts the one under the mouse back", 0.50f, 0.477f,
                  0.0125f, 0xF2F5F8FF, 1);
    vhtheme::text(g_magnet ? "Near the middle a widget centres itself, hold ALT to move freely  \xC2\xB7  ENTER or F4 keeps  \xC2\xB7  ESC cancels"
                           : "ENTER or F4 keeps  \xC2\xB7  ESC cancels", 0.50f, 0.496f, 0.0125f, 0xAEB6C2FF, 1);
    wRound(kOrder.x, kOrder.y, kOrder.w, kOrder.h, 0.006f, g_orderHot ? 0x3A4657FF : 0x232C39FF);
    vinco::draw::text("Put all in order  (O)", 0.50f, kOrder.y + kOrder.h / 2 - 0.0078f, 0.0125f, vhtheme::onDark(0xF2F5F8FF), 1);  // a dark button in every mode
    drawEditPanel(editHot);
}

// The same card in the menu: Home's right column (redesign_view.inc), in the menu's pixel layout.
float drawMenuCard(float x, float y, float w) {
    if (!inMenu()) return 0.f;
    updateWidget();
    if (!g_wt.valid) return 0.f;
    const vhhub::Rect card{x - 8, y, w + 16, 104};
    vhhub::softR(card, vhui::kSelected, vhui::kRadControl);
    vhhub::R(card.x, card.y + 10, 3, card.h - 20, g_wt.iconColour);
    vhui::kicker("Weather", x + 6, y + 10, vhui::kSoft);
    vhhub::T(g_wt.icon, x + 6, y + 30, 34, g_wt.iconColour);
    vhhub::T(g_wt.temp, x + 58, y + 30, 26, vhui::kText);
    vhhub::T(vhui::cutTo(g_wt.sky, 13, 150), x + w - 150, y + 32, 13, vhui::kText);
    if (!g_wt.next.empty()) vhhub::T(vhui::cutTo(g_wt.next, 12, 150), x + w - 150, y + 52, 12, vhui::kSoft);
    vhhub::T(g_wt.extra, x + 6, y + 80, 11.5f, vhui::kMuted);
    return card.h + 12.f;
}

// ---- Route arrows (2026-12-20): what the built-in Lua mod Route arrows asks for --------------------------------------
// The route is the navigation's copy (read a few times a second from the game's GPS slot). Points are spaced from the
// route's end, so they stay put while the route is read again (it starts at the player each time). Each point stands on
// the ground: GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD, once per metre (kept), and only when that lies near where the road goes on.
// 2026-12-21: far ahead the road's collision is not loaded yet and the question finds nothing. Only real answers are kept; without one the
// height goes on from the last ground that was found, and the question comes again a second later.
// 2026-12-25: the way itself is laid in route_path.h: round corners, your side of the road, up and down with it, under a bridge and on it. What is
// kept of the ground knows its height, too: of two roads over each other each has its own.
struct GroundSpot { float z = 0.f; bool ok = false; ULONGLONG again = 0; };
std::unordered_map<uint64_t, GroundSpot> g_groundCache;
int g_groundAsked = 0;  // questions to the game, for the performance log
bool routeGround(float x, float y, float from, float* z) {  // the first ground below FROM
    const auto part = [](float v, float each) { return static_cast<uint64_t>(static_cast<int64_t>(std::lround(v / each)) & 0x1FFFFF); };
    const uint64_t key = part(x, 1.f) << 42 ^ part(y, 1.f) << 21 ^ part(from, 2.f);
    const ULONGLONG now = GetTickCount64();
    const auto it = g_groundCache.find(key);
    if (it != g_groundCache.end() && (it->second.ok || now < it->second.again)) return *z = it->second.z, it->second.ok;
    if (g_groundCache.size() > 4000) g_groundCache.clear();
    alignas(16) float normal[4] = {}, found[4] = {};
    ++g_groundAsked;
    const bool ok = MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(Vector3{x, y, from}, reinterpret_cast<Any>(found), reinterpret_cast<Any>(normal)) && std::isfinite(found[0]) &&
                    std::fabs(found[0] - from) < 12.f;
    g_groundCache[key] = {found[0], ok, now + 1000};
    return *z = found[0], ok;
}
// Which side of the route you drive on (vhroute::Lane), once a tick from tickNav.
vhroute::Lane g_lane;
void laneTick(const Vehicle& v, const Vector3& p) {
    static ULONGLONG at = 0;
    static float along = 0.f;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 100) return;
    const float seconds = std::min(static_cast<float>(now - at) / 1000.f, 0.25f);
    at = now;
    g_lane.now(seconds);
    const float moved = std::fabs(g_nav.along - along);
    along = g_nav.along;
    if (!v.valid() || !g_nav.haveRoute || g_nav.offRoute || g_nav.along < 3.f || moved > 40.f || ridingNow()) return;
    float way = 0.f;
    const float right = vhroute::rightOf(vhroute::Way<Vector3>{g_nav.pts, g_nav.cum, g_nav.n}, g_nav.along, p.x, p.y, &way);
    g_lane.told(right, vhroute::between(way, headingDeg(v)), g_nav.speed * 3.6f, moved);
    static int told = 0;
    if (g_lane.readings() >= 12 * (told + 1) && told < 5) {
        ++told;
        char b[140];
        snprintf(b, sizeof(b), "VINCO: route arrows: lane: you drive %.1f m to the right of the game's route (%d readings), the arrows lie there", g_lane.goal(), g_lane.readings());
        logLine(b);
    }
}
bool routeAhead(float ahead, float step, std::vector<lh::RoutePoint>* out) {
    g_routeWantedAt = GetTickCount64();
    if (!g_nav.on || !g_nav.haveRoute || g_nav.n < 2 || g_open || screen()) return false;
    static std::vector<vhroute::Arrow> way;
    vhroute::Turn turns[4];
    for (int i = 0; i < g_nav.turnCount; ++i) turns[i] = {g_nav.turns[i].along, g_nav.turns[i].kind};
    vhroute::Wish wish;
    wish.along = g_nav.along, wish.ahead = ahead, wish.step = step, wish.lane = g_lane.now(0.f), wish.turns = turns, wish.turnCount = g_nav.turnCount;
    wish.whole = g_nav.length - g_nav.cum[g_nav.n - 1] < 25.f;  // of a long route only its first points are read: their end is not the goal
    if (!wish.whole) wish.end = g_nav.length;
    const vhroute::Way<Vector3> line{g_nav.pts, g_nav.cum, g_nav.n};
    vhroute::lay(line, wish, routeGround, &way);
    for (const vhroute::Arrow& a : way) {
        const vhroute::Point mid = line.point(a.dist + g_nav.along);
        lh::RoutePoint r;
        r.x = mid.x, r.y = mid.y, r.z = a.z, r.heading = a.heading, r.dist = a.dist, r.turn = a.turn;
        r.laneX = a.x, r.laneY = a.y, r.pitch = a.pitch, r.toTurn = a.to, r.id = a.id, r.goal = a.goal;
        out->push_back(r);
    }
    return true;
}
// Where a point of the world is on the screen, by the game's own projection. The first six answers of a session go into the log with the raw
// numbers: they show whether this build gives fractions of the screen or pixels. Script fiber only, never waits.
vinco::ScreenPlace screenPlace(const Vector3& at) {
    static const bool there = nativeExists(0x3374F13934AF2850ull) != FALSE;
    if (!there || !vinco::finite(at)) return {};
    Out<float> across, down;
    const bool said = GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(at, across.cell(), down.cell()) != FALSE;
    static int told = 0;
    if (told < 6) {
        ++told;
        char b[160];
        snprintf(b, sizeof(b), "VINCO: screen place: %.1f %.1f %.1f in the world: the game says %s, %.4f %.4f", at.x, at.y, at.z, said ? "yes" : "no", across.value(), down.value());
        logLine(b);
    }
    return vinco::judgedPlace(said, across.value(), down.value());
}

// ---- Story meters (2026-12-20): the Jason & Lucia relationship and both criminal profiles, live --------------------
// Values: the game's own story natives. Relationship value 0..100 (0x90E741FD01D39097, no arguments, float),
// temperament score per character -100..+10 (0xDBC5FD94E329B1B7, joaat("jason") / joaat("lucia"), float); score bands
// Professional above -11, Hardened above -41, Violent above -71, else Psycho. Read once a second, nothing is written.
int g_meters = 0;  // 0 off, 1 when a value changes (6 s), 2 always
struct Meters { bool ok = false; float rel = -1.f, crim[2] = {0.f, 0.f}; bool crimOk[2] = {false, false}; ULONGLONG changedAt = 0; int flash[3] = {0, 0, 0}; } g_mt;
const char* crimBand(float s) { return s > -11.f ? "Professional" : s > -41.f ? "Hardened" : s > -71.f ? "Violent" : "Psycho"; }
void tickMeters() {
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_meters || now - at < 1000) return;
    at = now;
    static const bool hasRel = nativeExists(0x90E741FD01D39097ull) != FALSE, hasCrim = nativeExists(0xDBC5FD94E329B1B7ull) != FALSE;
    Meters m = g_mt;
    const float rel = hasRel ? PLAYER::_0x90E741FD01D39097() : NAN;
    m.rel = std::isfinite(rel) && rel >= 0.f && rel <= 100.5f ? rel : -1.f;
    static const Hash kKeys[2] = {0x257E5BACu, 0x2FE5AF54u};  // joaat("jason"), joaat("lucia")
    for (int c = 0; c < 2; ++c) {
        const float s = hasCrim ? PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(kKeys[c])) : NAN;
        // 2026-12-21: the game answers only for one of the two at times (the other came back outside the scale and the
        // widget showed a dash). The last good value stays, also over a restart; the raw answer goes into the log once.
        const bool good = std::isfinite(s) && s >= -100.5f && s <= 10.5f;
        if (good) {
            m.crimOk[c] = true, m.crim[c] = s;
            if (!g_critKept[c].ok || std::fabs(g_critKept[c].v - s) >= 0.5f) g_critKeep = true;
            g_critKept[c] = {true, s};
        } else if (!m.crimOk[c] && g_critKept[c].ok) {
            m.crimOk[c] = true, m.crim[c] = g_critKept[c].v;
        }
        static bool told[2] = {false, false};
        if (!good && !told[c]) {
            told[c] = true;
            char b[160];
            snprintf(b, sizeof(b), "VINCO: story meters: %s's value is not readable now (the game says %.3f) - %s", c ? "Lucia" : "Jason", s,
                     m.crimOk[c] ? "the last one stays" : "none kept yet");
            logLine(b);
        }
        if (good) told[c] = false;
    }
    if (g_critKeep) { g_critKeep = false; if (!g_open) savePlaces(); else g_critKeep = true; }
    m.ok = m.rel >= 0.f || m.crimOk[0] || m.crimOk[1];
    if (g_mt.ok) {  // what moved: green up, red down, for 6 s
        const float before[3] = {g_mt.rel, g_mt.crim[0], g_mt.crim[1]}, after[3] = {m.rel, m.crim[0], m.crim[1]};
        for (int i = 0; i < 3; ++i)
            if (std::fabs(after[i] - before[i]) >= 0.5f) { m.flash[i] = after[i] > before[i] ? 1 : -1; m.changedAt = now; }
    }
    if (now - m.changedAt > 6000) m.flash[0] = m.flash[1] = m.flash[2] = 0;
    static bool logged = false;
    if ((!logged && m.ok) || m.changedAt == now) {
        logged = true;
        char b[200];
        snprintf(b, sizeof(b), "VINCO: story meters: relationship %.1f, Jason %.1f (%s), Lucia %.1f (%s)", m.rel, m.crim[0],
                 m.crimOk[0] ? crimBand(m.crim[0]) : "n/a", m.crim[1], m.crimOk[1] ? crimBand(m.crim[1]) : "n/a");
        logLine(b);
    }
    if (!g_mt.ok && m.ok) m.changedAt = now;  // shown once at the start in the "when it changes" mode
    g_mt = m;
}
constexpr float kMetersW = 0.150f, kMetersH = 0.098f;
void metersBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(3);
    w = kMetersW * s; h = kMetersH * s;
    standAt(3, w, h, x, y);
}
void drawMeters(bool preview) {
    if (!preview) {
        tickMeters();
        if (!g_meters || storyInStatus() || !g_mt.ok || g_open || screen() || g_widgetsHidden || !playing()) return;
    }
    if (!appear(3, preview || g_meters != 1 || GetTickCount64() - g_mt.changedAt <= 6000)) return;
    if (GetTickCount64() - g_mt.changedAt <= 6000) stir(3);
    float x, y, w, h;
    metersBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(3), 3);
    w = kMetersW; h = kMetersH;
    const int tex = speedoTexture();
    if (!older(3)) moreCard(x, y, w, h, 0);
    else if (styled()) wCard(x, y, w, h, 0.014f);
    else if (tex >= 0) wImg(tex, x, y, w, h, vhspeedo::kPanel[0], vhspeedo::kPanel[1], vhspeedo::kPanel[2], vhspeedo::kPanel[3], 1.f);
    else wRect(x, y, w, h, 0x0E111890);
    const Meters m = preview && !g_mt.ok ? Meters{true, 72.f, {-18.f, 4.f}, {true, true}, 0, {0, 1, 0}} : g_mt;
    constexpr float in = 0.0095f, rowH = 0.0270f;  // 2026-12-22: the value stood below its bar, out of line with its name
    const char* labels[3] = {"Together", "Jason", "Lucia"};
    for (int i = 0; i < 3; ++i) {
        const float ry = y + 0.0085f + rowH * i;
        const bool have = i == 0 ? m.rel >= 0.f : m.crimOk[i - 1];
        const float v = i == 0 ? m.rel : m.crim[i - 1];
        const float frac = !have ? 0.f : i == 0 ? v / 100.f : (v + 100.f) / 110.f;
        const uint32_t flash = m.flash[i] > 0 ? 0x7CF0B4FF : m.flash[i] < 0 ? 0xFF7A7AFF : 0xF2F5F8FF;
        char val[40];
        if (!have) snprintf(val, sizeof(val), "-");
        else if (i == 0) snprintf(val, sizeof(val), "%d", static_cast<int>(std::lround(v)));
        else snprintf(val, sizeof(val), "%s", crimBand(v));
        if (modern()) {
            md::lineOf(x + in, ry, w - 2 * in, {labels[i], val, frac, i && have ? v : NAN, m.flash[i], glideKey(labels[i], 3)}, 0.0128f, 0.0178f);
            continue;
        }
        wBeside(labels[i], x + in, ry, 0.0125f, flash, 0, vhwords::roomBeside(w - 2 * in, vhlang::tr(std::string(val)), 0.0115f));
        wText(val, x + w - in, ry + 0.0006f, 0.0115f, m.flash[i] ? flash : 0xAEB6C2FF, 2);
        // How far down the scale a character is shows in the colour as well (2026-12-22).
        const uint32_t band = i == 0 || !have || v > -11.f ? 0 : v > -41.f ? 0xFFC45AFF : v > -71.f ? 0xFF8A4DFF : 0xFF5A5AFF;
        wBar(tex, x + in, ry + 0.0180f, w - 2 * in, 0.0050f, glideBar(glideKey(labels[i], 3), frac), band);
    }
}

#include "mod_meters.inc"
#include "status_widget.inc"
#include "wanted_widget.inc"
#include "weapon_widget.inc"
#include "hud_widgets.inc"
#include "radio_widget.inc"
#include "trip_widget.inc"
#include "more_widgets.inc"
#include "minimap_widget.inc"
#include "game_people.inc"
#include "talk_menu.inc"

// ---- Parked cars and scenario people: the game's density getters ---------------------------------------------------
// Each getter is vmovss xmm0, [rip+disp32]; ret. Its disp is pointed at our own value (near the image), which the tick
// keeps at the game's value times the factor, so mission settings still count. Back to the old disp when switched off
// (vhstate::Reader in M3.state.h; tests/screentest.cpp).
constexpr uint32_t kDensityGetters[2] = {0x000E9F40 /* scenario peds */, 0x04F566A0 /* parked vehicles */};
const float kDensityFactors[] = {1.f, 0.f, 0.25f, 0.5f, 0.75f, 1.25f, 1.5f};
int g_densPick[2] = {0, 0};
vhstate::Reader g_dens[2];
// 2026-12-19: VODKA always detours these getters (its crowd/traffic density, even at 1.0), so the disp cannot be
// pointed elsewhere there. Then the factor goes through the game's per-frame natives instead, as Traffic does.
bool g_densNative[2] = {false, false};

// Changes the distance inside an instruction that other threads may run at this moment: all four bytes in one step. The caller has checked
// that they lie at a multiple of 4. False: another build, other bytes than `from`, or the memory cannot be changed.
bool writeDisp(uint64_t address, int32_t from, int32_t to) {
    vinco::image::Code before, after;
    before.size = after.size = sizeof to;
    std::memcpy(before.byte, &from, sizeof from), std::memcpy(after.byte, &to, sizeof to);
    const auto result = vinco::image::patchWord(static_cast<uint32_t>(address - at(0)), 0, before, after);
    return result == vinco::image::PatchResult::done || result == vinco::image::PatchResult::already;
}
vhstate::Reader::Back densityUnpatch(int i) { return g_dens[i].giveBack(vinco::image::copyOut, writeDisp); }
const char* densityPatch(int i) {  // null: the getter reads our value, else why not
    if (g_dens[i].leads()) return nullptr;
    if (!ready()) return "only for game build 1.0.2.1";
    uint8_t* const page = nearPage();
    return g_dens[i].take(vinco::image::copyOut, writeDisp, at(kDensityGetters[i]), page ? reinterpret_cast<float*>(page + 0x100 + i * 8) : nullptr);
}
void densityChanged(int i) {
    static const char* const kWhat[2] = {"scenario people", "parked cars"};
    char b[200];
    g_densNative[i] = false;
    if (g_densPick[i] == 0) {
        using Back = vhstate::Reader::Back;
        const Back back = densityUnpatch(i);
        snprintf(b, sizeof(b), "VINCO: %s density: the game's own again%s", kWhat[i],
                 back == Back::elsewhere ? " (another program holds the getter now: our value follows the game's)"
                 : back == Back::refused ? " (the getter could not be changed back: our value follows the game's)" : "");
    } else if (const char* const why = densityPatch(i); !why) {
        snprintf(b, sizeof(b), "VINCO: %s density x%.2f (getter 0x%X now reads our value)", kWhat[i], kDensityFactors[g_densPick[i]], kDensityGetters[i]);
    } else {
        g_densNative[i] = true;
        snprintf(b, sizeof(b), "VINCO: %s density x%.2f through the game's per-frame native (getter: %s)", kWhat[i],
                 kDensityFactors[g_densPick[i]], why);
    }
    logLine(b);
}
// The numbers above hold for one picture only: the game sets them back to 1 in each one, and between two of our ticks a picture often passes without
// us. Under each lies a number the game writes only while it starts (mod-planung/spielwissen/bevoelkerung.md). Measured on 2026-12-26 downtown,
// 40 s after arriving, with 0 there and as usual: 2 and 11 people, 4 and 23 parked cars.
struct BaseNumber { uint32_t rva; float was, ours; };  // was < 0: ours is not there
BaseNumber g_baseNumbers[4] = {{0x06DD5870, -1.f, 0.f}, {0x06DD5878, -1.f, 0.f}, {0x0A4A7D40, -1.f, 0.f}, {0x0A4A7D3C, -1.f, 0.f}};
// Each becomes the game's own times this; 1: the game's own again. In this order: people, people in a scene, cars that drive, parked cars.
// Gives back which are held (bit i), for where they are not the numbers of the picture have to do.
int g_scaled = 0;
int scaleStreets(const std::array<float, 4>& times) {
    int held = 0;
    for (int i = 0; i < 4; ++i) {
        BaseNumber& b = g_baseNumbers[i];
        if (times[i] == 1.f && b.was < 0.f) continue;
        float now = -1.f;
        if (!ready() || !readGame(at(b.rva), now)) continue;
        if (b.was < 0.f || now != b.ours) {  // first time, or the game wrote it anew meanwhile
            if (!(now > 0.05f && now < 10.f)) continue;
            b.was = now;
        }
        const float put = b.was * times[i];
        if (now != put && !writeGameBytes(at(b.rva), &put, sizeof(put))) continue;
        b.ours = put;
        if (times[i] == 1.f) b.was = -1.f;
        else held |= 1 << i;
    }
    return g_scaled = held;
}
std::string streetNumbers() {
    float v[4] = {-1.f, -1.f, -1.f, -1.f};
    for (int i = 0; i < 4; ++i) if (ready()) readGame(at(g_baseNumbers[i].rva), v[i]);
    char b[120];
    snprintf(b, sizeof(b), "people %.2f, in a scene %.2f, cars that drive %.2f, parked %.2f", v[0], v[1], v[2], v[3]);
    return b;
}
void tickDensity() {
    // Natives each script tick, after the Traffic / Pedestrians rows (their factor is multiplied in).
    if (g_densNative[1] && g_densPick[1] > 0)
        VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensityFactors[std::clamp(g_densPick[1], 0, 6)] *
                                                                  (g_wish.streets.cars != 4 && !(g_scaled & 8) ? kDensity[g_wish.streets.cars] : 1.f));
    if (g_densNative[0] && g_densPick[0] > 0)
        PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensityFactors[std::clamp(g_densPick[0], 0, 6)] *
                                                            (g_wish.streets.walkers != 4 && !(g_scaled & 2) ? kDensity[g_wish.streets.walkers] : 1.f));
    // Also when switched off: whoever took over the getter after us may still read our value.
    for (int i = 0; i < 2; ++i) g_dens[i].follow(vinco::image::copyOut, g_dens[i].leads() ? kDensityFactors[std::clamp(g_densPick[i], 0, 6)] : 1.f);
}

#include "forward/K1.lens.inc"

// ---- Teleport on a map click: a new waypoint teleports once the map is closed and the game runs again ---------------
bool g_mapClickTp = false;
Vector3 g_lastWp{};
bool g_haveLastWp = false;
ULONGLONG g_mapAt = 0;
int g_frameSeen = -1;
void mapClickRemember() {
    g_haveLastWp = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
    if (g_haveLastWp) g_lastWp = MAP::_GET_WAYPOINT_COORDS();
}
void tickMapClick() {
    if (!g_mapClickTp) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_mapAt < 300) return;
    g_mapAt = now;
    const int frame = MISC::GET_FRAME_COUNT();
    const bool running = frame != g_frameSeen;
    g_frameSeen = frame;
    if (!HUD::IS_WAYPOINT_ACTIVE()) { g_haveLastWp = false; return; }
    const Vector3 w = MAP::_GET_WAYPOINT_COORDS();
    if (g_haveLastWp && std::fabs(w.x - g_lastWp.x) < 2.f && std::fabs(w.y - g_lastWp.y) < 2.f) return;
    if (!running || screen() || g_open) return;  // wait: map closed, game running, menu closed
    g_lastWp = w;
    g_haveLastWp = true;
    logLine("VINCO: teleport on map click: new waypoint");
    startWaypointTeleport();
}

// Labs OFF: the Lab rows here go back (density getters read the game's value again).
void labsOff() {  // Field of view left Labs 2026-12-20 (confirmed in game): it stays
    for (int i = 0; i < 2; ++i) { g_densPick[i] = 0; g_densNative[i] = false; densityUnpatch(i); }
    if (g_weightPick) g_weightPick = 0, weightRelease();  // a Lab row since 2026-12-22
}
// The game's weather list, once per game start: 10 s after the world is first shown (no pause menu, no loading), so
// the Game weather list row and the log have it without a click. Explorer > Read the game's weather list reads again.
void tickWeatherListAtStart() {
    static bool done = false;
    static ULONGLONG since = 0;
    if (done) return;
    if (screen()) { since = 0; return; }
    const ULONGLONG now = GetTickCount64();
    if (!since) { since = now; return; }
    if (now - since < 10000) return;
    done = true;
    logLine(("VINCO: at start: " + readGameWeatherList()).c_str());
}

// Radio: next track on NUM * (2026-12-19, Lab like the row it uses): in a vehicle with the menu closed, the game's own
// SKIP_RADIO_FORWARD, quietly (the game shows the station itself); the station index goes into the log as the row does.
bool g_radioKey = false;
bool g_radioKeyDown = false;
void tickRadioKey() {
    if (!g_radioKey || !g_labsEnabled || g_open) return;
    const bool down = keyDown(VK_MULTIPLY);
    if (down && !g_radioKeyDown && myVehicle().valid()) moreRadioSkip(true);
    g_radioKeyDown = down;
}

// ---- Vehicle weight (2026-12-20): the car's own mass
// The way to a vehicle's handling component is the one GET_VEHICLE_ESTIMATED_MAX_SPEED's handler takes (build 1.0.2.1:
// body 0x4AABD90 calls the entity lookup 0xD35050 with the 16-byte handle, reads the object id at +0x9C, asks 0x42E6B0
// whether it has the component and gets it from 0x5056860). The body's bytes are checked before any call. The mass sits
// in the car's physics, component+0x8 -> +0x38 -> +0x22C, its inverse 0x10 further; written only when the two multiply
// to 1, and again each frame (the game puts its own back a few seconds into a drive). A heavier car spins its wheels
// less under a lot of engine power and is pushed around less. 2026-12-22, measured: in this build the game writes its own mass
// within a frame (2879 written, 1890 read 47 ms later, every time), so the row is a Lab row and says so. The place where
// the game takes that mass from is not known.
int g_weightPick = 0;  // 0 normal, then x1.25, x1.5, x2
constexpr float kWeightFactors[] = {1.f, 1.25f, 1.5f, 2.f};
struct WeightHold { Vehicle car{}; float stock = 0.f; bool held = false; } g_weight;
int g_weightState = 0;  // 0 not checked, 1 usable, -1 not this build
using LookupFn = uint8_t* (*)(const Vehicle*);
using HasFn = bool (*)(uint32_t);
using CompFn = uint8_t* (*)(uint32_t);
struct { LookupFn vehicle; HasFn there; CompFn part; } g_massWay{};  // the game's functions, once weightUsable() said yes
bool weightUsable() {
    if (g_weightState) return g_weightState > 0;
    g_weightState = -1;
    if (!ready()) return false;
    constexpr uint32_t kMaxSpeed = 0x4AABD90, kVehicleOf = 0x0D35050, kMotionThere = 0x042E6B0, kMotionOf = 0x5056860;  // game/first_bytes.h
    const uint64_t b = vinco::image::at(kMaxSpeed), vehicle = vinco::image::at(kVehicleOf), there = vinco::image::at(kMotionThere), part = vinco::image::at(kMotionOf);
    static const uint8_t kLookupCall[] = {0x48, 0x8D, 0x4C, 0x24, 0x20, 0xE8};           // lea rcx, [rsp+0x20]; call lookup
    static const uint8_t kId[] = {0x8B, 0xB8, 0x9C, 0x00, 0x00, 0x00};                    // mov edi, [rax+0x9C]
    static const uint8_t kHasCall[] = {0x89, 0xF9, 0xE8};                                 // mov ecx, edi; call has
    static const uint8_t kData[] = {0x48, 0x8B, 0x48, 0x18};                               // mov rcx, [rax+0x18]
    static const uint8_t kMul[] = {0xC5, 0xFA, 0x59, 0x81, 0x9C, 0x00, 0x00, 0x00};       // vmulss xmm0, [rcx+0x9C]
    auto target = [&](uint64_t call) -> uint64_t { int32_t rel = 0; return rd(call + 1, rel) ? call + 5 + rel : 0; };
    if (!b || !vehicle || !there || !part || !bytesAt(b + 0x20, kLookupCall, 6) || !bytesAt(b + 0x2F, kId, 6) || !bytesAt(b + 0x38, kHasCall, 3) ||
        !bytesAt(b + 0x43, kHasCall, 3) || !bytesAt(b + 0x4A, kData, 4) || !bytesAt(b + 0x5B, kMul, 8) ||
        target(b + 0x25) != vehicle || target(b + 0x3A) != there || target(b + 0x45) != part) {
        logLine("VINCO: vehicle weight: not available in this build (the max-speed function's bytes differ)");
        return false;
    }
    g_massWay = {reinterpret_cast<LookupFn>(vehicle), reinterpret_cast<HasFn>(there), reinterpret_cast<CompFn>(part)};
    g_weightState = 1;
    return true;
}
// The address of the car's mass, null when anything on the way is not as expected. The caller has asked weightUsable().
float* massOfGuarded(const Vehicle* v) {
    return vhstate::massOf(v, g_massWay.vehicle, g_massWay.there, g_massWay.part);
}
bool writeMassGuarded(float* m, float v) {
    DWORD code = 0;
    __try { m[0] = v; m[4] = 1.f / v; return true; } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();
        return false;
    }
}
void weightRelease() {
    if (g_weight.held && g_weight.car.valid() && ENTITY::DOES_ENTITY_EXIST(g_weight.car)) {
        if (float* m = massOfGuarded(&g_weight.car)) writeMassGuarded(m, g_weight.stock);
    }
    g_weight = WeightHold{};
}
void tickWeight() {
    const Vehicle v = myVehicle();
    const int pick = std::clamp(vinco::modeldrive::g_now.of(vinco::modeldrive::weight, g_weightPick), 0, 3);
    if (pick == 0 || !v.valid()) { if (g_weight.held) weightRelease(); return; }
    if (!weightUsable()) return;
    if (g_weight.held && g_weight.car != v) weightRelease();
    float* m = massOfGuarded(&v);
    if (!m) return;
    if (!g_weight.held) {
        g_weight = WeightHold{v, m[0], true};
        char b[128];
        snprintf(b, sizeof(b), "VINCO: vehicle weight: %.0f kg -> %.0f kg", m[0], m[0] * kWeightFactors[pick]);
        logLine(b);
    }
    const float want = g_weight.stock * kWeightFactors[pick];
    static int s_told = 0;  // the game puts its own mass back now and then (seen 3.5 s into a drive)
    const bool lost = m[0] != want;
    if (lost && s_told < 3) {
        ++s_told;
        const bool ok = writeMassGuarded(m, want);
        char b[128];
        snprintf(b, sizeof(b), "VINCO: vehicle weight: wrote %.0f, %s, reads %.0f", want, ok ? "taken" : "the game's memory refused it", m[0]);
        logLine(b);
    } else if (lost) writeMassGuarded(m, want);
}

void interfaceTick();  // interface.inc
void tick() {  // each part measured in the performance log (2026-12-20)
    VH_PERF_CALL("gs.weight", tickWeight());
    VH_PERF_CALL("gs.density", tickDensity());
    VH_PERF_CALL("gs.fov", tickFov());
    VH_PERF_CALL("gs.radioKey", tickRadioKey());
    VH_PERF_CALL("gs.mapClick", tickMapClick());
    VH_PERF_CALL("gs.weatherListAtStart", tickWeatherListAtStart());
    VH_PERF_CALL("gs.loadPlaces", loadPlaces());
    VH_PERF_CALL("gs.interface", interfaceTick());
    VH_PERF_CALL("gs.units", tickUnits());
    VH_PERF_CALL("gs.cruise", tickCruise());
    VH_PERF_CALL("gs.trip", tickTrip());
    VH_PERF_CALL("gs.nav", tickNav());
}
}  // namespace vhgs

// Called by fov_stub.asm on the game's camera thread for every frame copy at 0x053AFAC5. Only the final frame is
// widened; a value this function returned a moment ago (the game copying the final frame back) passes unchanged.
extern "C" float vhFovFilter(float fov, void* frame) {
    const float s = vhgs::g_fovScale.load(std::memory_order_relaxed);
    if (s == 1.f || reinterpret_cast<uintptr_t>(frame) != vhgs::g_fovFinal || !(fov > 1.f && fov < 120.f)) return fov;
    uint32_t bits = 0;
    memcpy(&bits, &fov, 4);
    for (uint32_t r : vhgs::g_fovRecent)
        if (r == bits) return fov;
    float out = static_cast<float>(std::atan(std::tan(static_cast<double>(fov) * 0.008726646259971648) * s) * 114.59155902616465);
    out = std::clamp(out, 1.f, 130.f);
    memcpy(&bits, &out, 4);
    vhgs::g_fovRecent[vhgs::g_fovRecentAt++ & 63u] = bits;
    return out;
}
