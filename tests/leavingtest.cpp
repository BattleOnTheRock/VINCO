// The menu goes while it holds, hides, drives or slows down something (menu/leaving.inc), and the next one gives it back
// (menu/lent_guards.inc), in a small stand-in for the menu and against a made-up game. Two ways: a reload, in which no native works any
// more, and a fault of the script, after which they still do and everything goes back at once.
#include <array>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../menu/borrowed_guard.h"
#include "../menu/fault_guard.h"
#include "../menu/features/autodrive.h"
#include "../menu/features/moving.h"
#include "../menu/features/viewing.h"
#include "../menu/host.h"
#include "../menu/left_behind.h"
#include "../menu/sunset_core.h"
#include "../menu/wishes.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "vinco/calls.h"
#include "vinco/natives.h"

namespace {

// ---- The made-up game ----
constexpr Entity kMe{1, 11}, kCar{3, 33}, kOther{4, 44};
struct Body { bool still = false, ghost = false, hidden = false, whole = false, police = false, everyone = false; };
struct Game {
    std::map<uint64_t, Body> body;            // by the first half of the handle
    bool police = false, everyone = false;    // what the game keeps with the player, whoever that is
    float pace = 1.f;
    int minute = 2000;                        // real ms a minute of the clock takes
    bool ownPicture = true, focusHere = true;  // the game's camera; the world loads round you
    Entity me = kMe, car;
    bool driven = false;                      // a driving task is with you
    float power = 1.f, top = 0.f;             // of kCar, as the menu has set them
    int natives = 0;
} game;

// ---- The menu around the two files, as small as it goes ----
PlayerWishes g_wish;
struct { bool zeroDamage = false; } g_more;
struct { bool proofs = false; } g_labs;
std::string g_log;
void logLine(const char* text) { g_log += std::string(text) + "\n"; }
Ped me() { return game.me; }
Vehicle myVehicle() { return game.car; }
Entity mover() { return game.car.valid() ? game.car : game.me; }
Vector3 vec(float x, float y, float z) { return {x, y, z, 0.f}; }
void moreSetZeroDamage(bool) {}
void labsApplyProofs(const Ped&) {}
void labsRestoreProofs() {}
Vector3 g_undoSpot{};
bool g_undoValid = false;
bool groundUnder(Vector3, float* z) { return *z = 0.f, true; }
bool groundZ(Vector3, float* z) { return *z = 0.f, true; }
void placeAt(const Entity&, Vector3) {}
std::vector<Entity> g_removed;
bool removeEntity(const Entity& e) { return g_removed.push_back(e), true; }
void shieldVehicle(const Vehicle& v, bool on) { game.body[v.a].whole = on; }
constexpr uint64_t kIgnorePolice = 1, kIgnoreEveryone = 2;
void setIgnore(uint64_t who, const Ped& p, bool on) {
    if (p.valid()) (who == kIgnorePolice ? game.body[p.a].police : game.body[p.a].everyone) = on;
    (who == kIgnorePolice ? game.police : game.everyone) = on;
}

vinco::moving::Held g_trip;           // what the parts of the menu hold
vinco::viewing::Held g_camera;
int g_freeCamera = -1, g_wideView = -1;
bool g_studioCamera = false;
vinco::autodrive::Held g_drive;
bool g_paused = false;                // the wheel cannot be taken back just now
int g_goOnFails = 0;                  // so many teleports are refused
vinco::autodrive::Held g_takenOver;
vinco::leftbehind::Tally g_modsHeld;
Entity g_noclipHeld;
struct { Entity who; ULONGLONG since = 0; } g_arrival;
std::vector<Ped> g_aiFrozenPeds, g_guards;
std::vector<Vehicle> g_aiFrozenCars;
template <class T> bool listed(const std::vector<T>& list, const T& e) { return std::find(list.begin(), list.end(), e) != list.end(); }
Ped g_lastYou = kMe;
struct { bool valid = false; Ped ped; int mask = 0; } g_proofsSaved;
struct { bool valid = false; Vehicle veh; int mask = 0; } g_vehProofsSaved;
Vehicle g_vehGodApplied, g_vehInvisApplied;
int g_guardHealth = 0;
namespace vhphoneui { Entity g_hidden; }
namespace istudio { Entity g_ent; }
namespace vhx {
vinco::sunset::Sunset g_sunset;
Vehicle g_ownWay;  // the car that drives as it is kept for its model
Vehicle drivesOwnWay() { return g_ownWay; }
void driveLamps(bool) {}
}  // namespace vhx
int g_streetsBack = 0;  // and the four under them
int g_skyBack = 0;  // and the sky of the snow
int g_densityBack = 0;  // how often the two density numbers were given back to the game
namespace vhgs { struct { Entity glass; } g_rm; void densityUnpatch(int) { ++g_densityBack; } int scaleStreets(const std::array<float, 4>& times) { g_streetsBack += times == std::array<float, 4>{1.f, 1.f, 1.f, 1.f}; return 0; } }

}  // namespace

namespace vinco {
namespace moving {
Held held() { return g_trip; }
Answer teleportTo(Vector3 goal, const std::string&, bool, bool) {
    if (g_goOnFails > 0) return --g_goOnFails, Answer{Outcome::refused, 0, ""};
    return g_trip = {mover(), true, goal}, Answer{Outcome::waiting, 0, ""};
}
}  // namespace moving
namespace weather { void lendBack() { ++g_skyBack; } }
namespace viewing {
bool worldPaced() { return false; }
Held held() { return g_camera; }
int freeCameraHandle() { return g_freeCamera; }
int wideViewHandle() { return g_wideView; }
}  // namespace viewing
namespace autodrive {
Held held() { return g_drive; }
Answer stop(const char*) {
    if (g_drive.you.valid() && !g_paused) g_drive = {}, game.driven = false;
    return {};
}
void takeOver(const Held& left) { g_takenOver = left; }
}  // namespace autodrive
namespace body {
bool borrowed() { return false; }
Ped ownPerson() { return {}; }
Ped onTheWay() { return {}; }
bool takeUp(const Ped&, uint64_t) { return true; }
}  // namespace body
namespace fleet { std::vector<Vehicle> helpers() { return {}; } }
namespace dresser { std::vector<Ped> helpers() { return {}; } }
namespace people::guards {
struct Health { bool invincible; };
constexpr Health kHealth[] = {{false}, {true}};
}  // namespace people::guards
}  // namespace vinco
namespace host { bool cameraTaken() { return g_studioCamera; } }

namespace {

#include "../menu/lent_guards.inc"
namespace vhback { LentGuard g_hold; }  // start_place.inc: you, while the place loads
namespace vstudio { void unpaidOffNow() {} }  // workshop_bill.inc: parts that were not paid come off
namespace vhwhole {                     // scene.inc: who is being staged round you, and you meanwhile
std::vector<Entity> g_made;
LentGuard g_you, g_yours;
void letGo() { g_yours.giveBack(), g_you.giveBack(); }
void heldBy(std::vector<vinco::Left>& all) {
    for (const Entity& e : g_made) { vinco::Left l; l.who = e, l.away = true, all.push_back(l); }
}
}  // namespace vhwhole
#include "../menu/leaving.inc"

// The ids of the natives, found out by calling each one of them, so that no number is written down twice.
uint64_t g_lastId = 0;
bool g_learning = false;
template <class Call> uint64_t idOf(Call call) { return g_learning = true, call(), g_learning = false, g_lastId; }
struct Ids {
    uint64_t there = idOf([] { ENTITY::DOES_ENTITY_EXIST(kMe); }), still = idOf([] { ENTITY::FREEZE_ENTITY_POSITION(kMe, TRUE); }), solid = idOf([] { ENTITY::SET_ENTITY_COLLISION(kMe, TRUE, TRUE, FALSE); }),
             seen = idOf([] { ENTITY::SET_ENTITY_VISIBLE(kMe, TRUE); }), whole = idOf([] { ENTITY::SET_ENTITY_INVINCIBLE(kMe, TRUE); }), loaded = idOf([] { ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(kMe); }),
             isCar = idOf([] { ENTITY::IS_ENTITY_A_VEHICLE(kMe); }), cameras = idOf([] { CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0); }), focus = idOf([] { STREAMING::CLEAR_FOCUS(); }),
             pace = idOf([] { MISC::SET_TIME_SCALE(1.f); }), minuteIs = idOf([] { CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE(); }), minuteTo = idOf([] { CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(1); }),
             power = idOf([] { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(kCar, 1.f); }), top = idOf([] { VEHICLE::MODIFY_VEHICLE_TOP_SPEED(kCar, 0.f); });
};
const Ids* g_ids = nullptr;
int native(uint64_t id, const uint64_t* cells, int, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    g_lastId = id;
    if (g_learning || !g_ids) return VINCO_CALL_DONE;
    ++game.natives;
    const Ids& is = *g_ids;
    const bool on = (cells[2] & 0xFFFFFFFFu) != 0;
    if (id == is.there || id == is.loaded) result[0] = cells[0] != 0;
    if (id == is.isCar) result[0] = cells[0] == kCar.a;
    if (id == is.still) game.body[cells[0]].still = on;
    if (id == is.solid) game.body[cells[0]].ghost = !on;
    if (id == is.seen) game.body[cells[0]].hidden = !on;
    if (id == is.whole) game.body[cells[0]].whole = on;
    if (id == is.cameras) game.ownPicture = (cells[0] & 0xFFFFFFFFu) == 0;
    if (id == is.focus) game.focusHere = true;
    if (id == is.minuteIs) result[0] = static_cast<uint64_t>(game.minute);
    if (id == is.minuteTo) game.minute = static_cast<int>(cells[0] & 0xFFFFFFFFu);
    if (id == is.pace) std::memcpy(&game.pace, &cells[0], sizeof game.pace);
    if (id == is.power && cells[0] == kCar.a) std::memcpy(&game.power, &cells[2], sizeof game.power);
    if (id == is.top && cells[0] == kCar.a) std::memcpy(&game.top, &cells[2], sizeof game.top);
    return VINCO_CALL_DONE;
}

// A menu that has just been loaded: its globals are new, the game's side stays as it is.
void newMenu() {
    g_wish.you.rooted = g_wish.you.unseen = g_wish.you.unharmed = g_wish.you.throughWalls = g_wish.law.blindPolice = g_wish.law.blindPeople = false;
    g_wish.clock.pace = 0;
    g_trip = {}, g_camera = {}, g_freeCamera = g_wideView = -1, g_studioCamera = false, g_drive = {}, g_paused = false, g_takenOver = {}, g_goOnFails = 0;
    vhx::g_sunset = {}, vhx::g_ownWay = {};
    g_modsHeld = {}, g_lastYou = kMe, g_leftBehind.list.clear(), g_leftBehind.since = 0, g_gameOutOfReach = g_whatWasHeldIsLeft = false, g_log.clear();
}
void fresh() {
    for (const wchar_t* note : {vinco::leftbehind::kNote, vinco::leftbehind::kCameraNote, vinco::leftbehind::kTimeNote, vinco::leftbehind::kClockNote, vinco::leftbehind::kPowerNote, vinco::leftbehind::kDriveNote}) SetEnvironmentVariableW(note, nullptr);
    game = Game{};
    newMenu();
}
// The old menu goes. In a reload it may not call a single native; afterwards the next menu is there and has read the notes.
void goes(bool reload) {
    const int before = game.natives;
    g_gameOutOfReach = reload;
    g_densityBack = g_streetsBack = g_skyBack = 0;
    leaveWhatIsHeld();
    leaveWhatIsHeld();  // vincoStop comes once more after a fault
    check("the old menu goes: the weather from before the snow goes on, once, and only while the game can be asked", g_skyBack == (g_gameOutOfReach ? 0 : 1));
    if (!reload) return;
    check("reload: the old menu calls no native", game.natives == before);
    check("the old menu goes: both density numbers go back to the game's own, once", g_densityBack == 2);
    check("and so do the numbers of the empty test streets", g_streetsBack == 1);
    newMenu();
    takeLeftBehind();
}
void later() { g_leftBehind.since = GetTickCount64() - 10001; }  // ten seconds have passed
const char* way(bool reload) { return reload ? " (reload)" : " (fault)"; }

void ghost() {  // the ghost observer runs: its four switches are on, and none of them is saved as yours
    for (const bool reload : {true, false}) {
        fresh();
        g_wish.you.rooted = g_wish.you.unseen = g_wish.law.blindPolice = g_wish.law.blindPeople = true;
        game.body[kMe.a] = {true, false, true, false, true, true}, game.police = game.everyone = true;
        g_camera = {kMe, false, {}}, g_freeCamera = 7, game.ownPicture = game.focusHere = false;
        goes(reload);
        if (reload) {
            tickLeftBehind(false);
            check("ghost: until your rows are read everybody goes on ignoring you", game.police && game.everyone && !g_leftBehind.list.empty());
            tickLeftBehind(true);
        }
        const Body& you = game.body[kMe.a];
        check(std::string("ghost: the police and everybody else see you again") + way(reload), !game.police && !game.everyone && !you.police && !you.everyone);
        check(std::string("ghost: you move and are drawn") + way(reload), !you.still && !you.hidden && g_leftBehind.list.empty());
        check(std::string("ghost: the picture is the game's, the world loads round you") + way(reload), game.ownPicture && game.focusHere);
    }
    fresh();
    g_wish.law.blindPolice = true, setIgnore(kIgnorePolice, kMe, true), goes(true);
    g_wish.law.blindPolice = true;  // your own row, saved and on again
    tickLeftBehind(true);
    check("ignored: your own row is on again: the police go on ignoring you, everybody else does not", game.police && game.body[kMe.a].police && !game.everyone && g_leftBehind.list.empty());

    fresh();
    g_wish.law.blindPeople = true, setIgnore(kIgnoreEveryone, kMe, true), goes(true);
    game.me = kOther, game.body[kMe.a].everyone = true;
    tickLeftBehind(true);
    check("ignored: somebody else by now: neither of the two is ignored", !game.everyone && !game.body[kMe.a].everyone && !game.body[kOther.a].everyone);
}
void pace() {
    for (const bool reload : {true, false})
        for (const bool mod : {true, false}) {
            fresh();
            const std::string who = std::string(mod ? "pace: a mod had stopped the world" : "pace: your row had slowed it down") + way(reload);
            if (mod) g_modsHeld.paced(0.f);
            else g_wish.clock.pace = 2;
            game.pace = mod ? 0.f : 0.5f;
            goes(reload);
            check(who + ": it goes on", game.pace == 1.f);
        }
    fresh();
    game.pace = 0.7f;  // the game's own, in the middle of something
    goes(true);
    g_modsHeld.paced(0.f), g_modsHeld.paced(1.f), goes(true);
    check("pace: nobody of ours has changed it, or it was given back: left alone", game.pace == 0.7f);
}
void sunsets() {
    const auto slower = [] {
        vinco::sunset::Now n;
        n.may = true, n.factor = 5, n.minute = 19 * 60, n.dusk = 19.f, n.pace = game.minute;
        game.minute = vhx::g_sunset.step(n);
    };
    for (const bool reload : {true, false}) {
        fresh(), game.minute = 2345, slower();
        const bool held = game.minute == 2345 * 5;
        goes(reload);
        check(std::string("sunset: the clock has its own pace again") + way(reload), held && game.minute == 2345, std::to_string(game.minute));
        fresh(), slower(), game.minute = 700;
        goes(reload);
        check(std::string("sunset: somebody else has set it meanwhile: his stays") + way(reload), game.minute == 700, std::to_string(game.minute));
    }
    fresh(), goes(true), goes(false);
    check("sunset: nothing held, nothing touched", game.minute == 2000);
}
void ownWay() {  // a car that drives as it is kept for its model
    for (const bool reload : {true, false}) {
        fresh(), vhx::g_ownWay = kCar, game.power = 5.f, game.top = 50.f;
        goes(reload);
        check(std::string("driving by model: the car has its own power and top speed again") + way(reload), game.power == 1.f && game.top == 0.f);
        fresh(), game.power = 5.f, game.top = 50.f;
        goes(reload);
        check(std::string("driving by model: a car that has none of ours is left alone") + way(reload), game.power == 5.f && game.top == 50.f);
    }
}
void cameras() {
    for (const bool reload : {true, false})
        for (int which = 0; which < 3; ++which) {
            fresh();
            (which == 0 ? g_freeCamera : g_wideView) = which == 2 ? -1 : 5, g_studioCamera = which == 2;
            game.ownPicture = false;
            goes(reload);
            check(std::string("camera ") + std::to_string(which) + ": the picture is the game's again" + way(reload), game.ownPicture);
        }
    fresh();
    game.ownPicture = false;  // a scene of the game
    goes(true), goes(false);
    check("camera: one that is not ours is left alone", !game.ownPicture);
}
void wheel() {
    fresh();
    g_drive = {kMe, kCar}, game.driven = true;
    goes(true);
    check("wheel: after a reload the next menu knows who is driven in which car", g_takenOver.you == kMe && g_takenOver.car == kCar);
    g_takenOver = {}, takeLeftBehind();
    check("wheel: once", !g_takenOver.you.valid());
    fresh();
    g_drive = {kMe, kCar}, game.driven = true;
    goes(false);
    check("wheel: after a fault you have it at once", !game.driven && !g_drive.you.valid());
    newMenu(), takeLeftBehind();
    check("wheel: and nothing is left for the next menu", !g_takenOver.you.valid());
    fresh();
    g_drive = {kMe, kCar}, game.driven = g_paused = true;
    goes(false), newMenu(), takeLeftBehind();
    check("wheel: a fault in the game's pause: the next menu takes it back", g_takenOver.you == kMe && g_takenOver.car == kCar);
    SetEnvironmentVariableW(vinco::leftbehind::kDriveNote, L"1 11 3");
    Entity you, car;
    check("wheel: half a note is none, and it is gone", !vinco::leftbehind::takeDrive(you, car) && GetEnvironmentVariableW(vinco::leftbehind::kDriveNote, nullptr, 0) == 0);
    const Entity large{0xFFFFFFFFFFFFFFFFull, 0x8000000000000001ull};
    vinco::leftbehind::leaveDrive(large, large);
    check("wheel: whole handles", vinco::leftbehind::takeDrive(you, car) && you == large && car == large);
}
void teleport() {
    const auto began = [](int refused) {
        fresh();
        g_trip = {kMe, true, vec(7, 8, 9)}, game.body[kMe.a].still = true;
        goes(true);
        g_goOnFails = refused;
    };
    began(3);
    for (int i = 0; i < 3; ++i) tickLeftBehind(true);
    check("teleport: refused three times: held up there, although the ground round him is there", game.body[kMe.a].still && !g_trip.thing.valid() && g_leftBehind.list.size() == 1);
    tickLeftBehind(true);
    check("teleport: the fourth look takes him over", g_trip.thing == kMe && g_trip.goal.x == 7.f && game.body[kMe.a].still && g_leftBehind.list.empty());

    began(1);
    game.me = {};
    tickLeftBehind(true), later(), tickLeftBehind(true);
    check("teleport: nobody there yet: the ten seconds have not begun", game.body[kMe.a].still && g_leftBehind.list.size() == 1);
    game.me = kMe, g_goOnFails = 0, tickLeftBehind(true);
    check("teleport: he is there: on he goes", g_trip.thing == kMe && g_leftBehind.list.empty());

    began(1000);
    tickLeftBehind(true), later(), tickLeftBehind(true);
    check("teleport: never possible: let go after ten seconds", !game.body[kMe.a].still && g_leftBehind.list.empty());

    began(1);
    tickLeftBehind(true);
    g_trip = {kMe, true, vec(100, 0, 0)};
    tickLeftBehind(true);
    check("teleport: a goal you have chosen meanwhile stays", g_trip.goal.x == 100.f && g_leftBehind.list.empty() && game.body[kMe.a].still);
}

void scene() {  // the menu goes while the scene of a save is being staged: you are free and not safe for ever, and the others go
    for (const bool reload : {true, false}) {
        fresh();
        vhback::g_hold.hold(kMe, true), vhwhole::g_you.protect(kMe), vhwhole::g_yours.hold(kMe, true);
        vhwhole::g_made = {kOther}, g_removed.clear();
        check(std::string("scene: you stand still meanwhile") + way(reload), game.body[kMe.a].still && game.body[kMe.a].whole);
        goes(reload);
        vhwhole::g_made.clear();
        if (reload) for (int i = 0; i < 3; ++i) tickLeftBehind(true);
        check(std::string("scene: you move again and can be hurt") + way(reload), !game.body[kMe.a].still && !game.body[kMe.a].whole);
        check(std::string("scene: who was staged and is not the game's yet is taken away") + way(reload), !g_removed.empty() && std::all_of(g_removed.begin(), g_removed.end(), [](const Entity& e) { return e == kOther; }));
    }
    fresh();
}

}  // namespace

int main() {
    VincoHook table = vtest::makeHook();
    table.callNative = native;
    vinco::hook = &table;
    const Ids ids;
    g_ids = &ids;
    ghost();
    pace();
    sunsets();
    ownWay();
    cameras();
    wheel();
    teleport();
    scene();
    fresh();
    return vtest::finish("leavingtest");
}
