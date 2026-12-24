#include "body.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
#include "../../sdk/vinco/invoke.h"
#include "../compat.h"
#include "../game/image.h"
#include "../host.h"
#include "viewing.h"

namespace vinco::body {
namespace {

// ---- The game's functions used here, each once ------------------------------------------------------------------------
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }         // GET_ENTITY_COORDS
bool exists(Entity e) { return e.valid() && vh::invoke<BOOL>(0xD1F0E9882BD42914ull, e) != FALSE; }  // DOES_ENTITY_EXIST
bool dead(Entity e) { return vh::invoke<BOOL>(0x18AFB44582A4E077ull, e) != FALSE; }                 // IS_ENTITY_DEAD
uint64_t modelOf(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }               // GET_ENTITY_MODEL
float headingOf(Entity e) { return vh::invoke<float>(0x91D0AAF83DCF226Aull, e); }                   // GET_ENTITY_HEADING, radians
void turn(Entity e, float heading) { vh::invoke<void>(0xBA3B9AE430D463F9ull, e, heading); }         // SET_ENTITY_HEADING
void freeze(Entity e, bool on) { vh::invoke<void>(0x294E68AB82610485ull, e, on ? TRUE : FALSE); }   // FREEZE_ENTITY_POSITION
void show(Entity e, bool on) { vh::invoke<void>(0x37B27ED0E86B4B03ull, e, on ? TRUE : FALSE); }     // SET_ENTITY_VISIBLE
void solid(Entity e, bool on) { vh::invoke<void>(0xF6BAC47309907DF6ull, e, on ? TRUE : FALSE, FALSE, FALSE); }  // SET_ENTITY_COLLISION
void unhurt(Entity e, bool on) { vh::invoke<void>(0x3BD903475A3C78C9ull, e, on ? TRUE : FALSE); }   // SET_ENTITY_INVINCIBLE
void keepForUs(Entity e) { vh::invoke<void>(0xF7D1A79123E63D77ull, e, TRUE, TRUE); }                // SET_ENTITY_AS_MISSION_ENTITY
bool arrested(Ped p) { return vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0; }                     // IS_PED_BEING_ARRESTED
bool loadingOrDark() {
    return vh::invoke<BOOL>(0x6F9A64F38E2B40A7ull) != FALSE || vh::invoke<BOOL>(0x20D007B80AB8D37Full) != FALSE ||  // GET_IS_LOADING_SCREEN_ACTIVE, IS_SCREEN_FADED_OUT
           vh::invoke<BOOL>(0xAD6886E212DF34E0ull) != FALSE;                                                         // IS_PLAYER_SWITCH_IN_PROGRESS
}
bool usable(Vector3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void hide(Ped p) { show(p, false), solid(p, false), freeze(p, true), unhurt(p, true); }
void unhide(Ped p) { show(p, true), solid(p, true), freeze(p, false), unhurt(p, false); }  // the menu's tick puts its rows onto you again
void move(Ped to, const Options& o) {  // the control goes to somebody else; whether it did shows in the next ticks
    const int player = vh::invoke<int>(0x26A8372BB81C7A4Full);                                      // GET_PLAYER_INDEX
    const BOOL first = o.gameFlags ? FALSE : TRUE, second = o.gameFlags ? TRUE : FALSE;
    vh::invoke<BOOL>(0x0AB768C90340657Cull, player, to, first, second, FALSE);                      // _CHANGE_PLAYER_TO_PED
}

// ---- Who you are ------------------------------------------------------------------------------------------------------
constexpr Hash kCharacter[2] = {0x072B3FF4u, 0xD058819Fu};  // Jason, Lucia
struct Known {
    Ped person{};
    int who = -1;
    uint64_t until = 0;
} g_known;
struct Record {  // the game's permanent record of a story person
    Entity id{};
    uint64_t askAgain = 0;
} g_record[2];

int asked(const Ped& you, uint64_t now) {
    const Hash hash = vh::invoke<Hash>(0xE14D40F7F7B2B95Dull, you);                                 // VI_GET_PERSCHAR_CHARACTER_HASH
    for (int i = 0; i < 2; ++i)
        if (hash == kCharacter[i]) return i;
    for (int i = 0; i < 2; ++i) {  // it often answers 0 for the person you play
        Record& r = g_record[i];
        const auto played = [&] { return r.id.valid() ? vh::invoke<Entity>(0x9351E011CE38F58Eull, r.id) : Entity{}; };  // _GET_PERSCHAR_PED_INDEX
        Entity person = played();
        if (!person.valid() && now >= r.askAgain) {
            r.id = vh::invoke<Entity>(0x9A7C26AEB0891C98ull, kCharacter[i]);                        // _CREATE_PERSISTENT_CHARACTER
            r.askAgain = now + 30000;
            person = played();
        }
        if (person == you) return i;
    }
    return -1;
}

// ---- The body you borrow ----------------------------------------------------------------------------------------------
constexpr uint64_t kPersonMs = 20000, kControlMs = 1500, kShowMs = 2000, kDeadMs = 2500, kFreeMs = 2000, kTakenMs = 60000;
constexpr float kBelow = 25.f;
constexpr const char* kStill = "Body change: still switching, try again in a moment";
constexpr const char* kGone = "Body change: your story character is gone - load the last save";
constexpr const char* kNotMade = "Body change: the game did not create the ped (see the VINCOHook log)";
constexpr const char* kNotMoved = "Body change: control did not move to the new ped - nothing changed";
constexpr const char* kNotNow = "Body change: not now - wait until you are alive and free and the game neither loads nor saves";

struct Change {
    Phase phase = Phase::self;
    Ped own{}, from{}, to{};      // your hidden person; the body you leave; the one you get or have
    uint32_t ticket = 0;          // the new person is under way
    uint64_t model = 0, worn = 0;  // of the one asked for; of the body you have borrowed
    uint64_t since = 0, showUntil = 0, nextHold = 0;
    Vector3 at{}, held{};         // where you stood last; where your own person is kept
    float heading = 0.f;
    bool away = false;            // you are in a borrowed body
    bool backWanted = false;
    bool goneTold = false;
    uint64_t deadSince = 0, arrestSeen = 0;  // for the way back by itself: only while its option is on
    uint64_t takenAt = 0;  // when the body you are in was last seen dead or arrested, whatever that option says
    int failed = 0;               // ways back in a row that did not work
    const char* endText = nullptr;  // what the way back says when it is done
} g;
std::vector<uint32_t> g_late;  // tickets nobody waits for any more: who still comes is sent away

void log(const std::string& text) { host::logLine("VINCO: body change: " + text); }
std::string hex(uint64_t v) {
    char b[24];
    snprintf(b, sizeof b, "0x%016llX", static_cast<unsigned long long>(v));
    return b;
}
void giveUpTicket() {
    if (g.ticket) g_late.push_back(g.ticket);
    g.ticket = 0;
}
void sendLateAway() {
    const auto over = [](uint32_t late) {
        Entity made{};
        const int state = host::spawnPersonState(late, &made);
        if (state == 2) remove(made);
        return state != 1;
    };
    g_late.erase(std::remove_if(g_late.begin(), g_late.end(), over), g_late.end());
}
// The change is over, well or not. Whoever asked for the way back meanwhile gets it now, everybody else the answer.
Answer settle(const Options& o, uint64_t now, Answer answer) {
    const bool backWanted = g.backWanted;
    g.phase = g.away ? Phase::borrowed : Phase::self;
    g.from = {}, g.backWanted = false;
    if (!backWanted) return answer;
    return g.away ? back(o, now) : Answer{Outcome::nothing, 0, {}};
}
void standsHere(const Ped& you) {  // where the next body, or your own, is put
    const Vector3 here = coordsOf(you);
    if (usable(here)) g.at = here, g.heading = headingOf(you);
}
// Your own person hangs in the ground: before it is solid again it needs a place to stand.
void ownBackUp() {
    if (!exists(g.own)) return;
    if (host::distanceBetween(coordsOf(g.own), g.held) < 3.f) host::placeAt(g.own, g.at);
    unhide(g.own);
}
// Control is with somebody we did not give it to: a load, a scene, the game's own switch.
void letGo(const char* why) {
    log(std::string("over, ") + why);
    giveUpTicket();
    ownBackUp();
    remove(g.to);
    if (g.away) remove(g.from);  // else that is your own person, whom you have just left
    g = Change{}, g_known = Known{};
}
void hold(const Ped& you, uint64_t now) {  // your own person stays near the body you are in, or the game would lose it
    g.nextHold = now + 1000;
    if (!exists(g.own)) return void(g.own = Ped{});
    if (!exists(you)) return;  // it would stand at 0, 0, 0
    const Vector3 here = coordsOf(you);
    if (!usable(here)) return;
    g.at = here, g.held = Vector3{here.x, here.y, here.z - kBelow, 0.f};
    hide(g.own);
    host::placeAt(g.own, g.held);
}
// Within a minute after a death or an arrest the game may set another person of the same kind in the place of the borrowed body. Yours still waits, so it
// goes on with that one and the old one goes. Anybody else is a scene or a switch of the game's own: control came back by itself.
bool replaced(Ped& body, const Ped& you, uint64_t now) {
    if (!g.away || modelOf(you) != g.worn || !exists(g.own) || asked(you, now) >= 0) return false;
    if (exists(body) && !dead(body) && !arrested(body) && !g.takenAt) return false;
    log("the game changed the borrowed person");
    const Ped before = body;
    body = you, g.showUntil = now + kShowMs, g.deadSince = 0;
    remove(before);
    return true;
}
const char* notPossible(const Ped& you, uint64_t model) {
    if (host::myVehicle().valid()) return "Body change: get out of the vehicle first";
    if (modelOf(you) == model) return "Body change: you already are that model";
    return dead(you) || arrested(you) || loadingOrDark() || host::gameIsSaving() ? kNotNow : nullptr;
}

// How the body you are in fares, each tick and in every phase.
void watch(const Ped& body, const Options& o, uint64_t now) {
    const bool isDead = dead(body), isArrested = arrested(body);
    if (isDead || isArrested) g.takenAt = now;
    else if (now - g.takenAt > kTakenMs) g.takenAt = 0;
    if (!o.byItself) return void(g.deadSince = g.arrestSeen = 0);
    if (!isDead) g.deadSince = 0;
    else if (!g.deadSince) g.deadSince = now;
    if (isArrested) g.arrestSeen = now;
    if (!isDead && !g.arrestSeen) g.failed = 0;
}
const char* dueBack(uint64_t now) {  // the way back by itself: what it says, or nullptr
    if (g.failed >= 3 || !g.own.valid()) return nullptr;
    if (g.arrestSeen && now - g.arrestSeen >= kFreeMs) return "Arrested as the borrowed ped: back to your story character";
    if (g.deadSince && now - g.deadSince >= kDeadMs) return "The borrowed ped died: back to your story character";
    return nullptr;
}
Answer backByItself(const char* text, const Options& o, uint64_t now) {
    const Answer a = back(o, now);
    g.endText = text;
    return a;
}

Answer waitForPerson(const Ped& you, const Options& o, uint64_t now) {
    if (you != g.from && replaced(g.from, you, now)) g.to = you;
    if (you != g.from) return letGo("somebody else is played before the new person came"), Answer{Outcome::failed, 0, kNotMoved};
    if (g.away && now >= g.nextHold) hold(you, now);
    const char* const due = g.away ? dueBack(now) : nullptr;
    if (g.backWanted || due) {
        giveUpTicket();
        const Answer a = settle(o, now, {});
        return due && g.phase == Phase::borrowed ? backByItself(due, o, now) : a;
    }
    Entity made{};
    const int state = host::spawnPersonState(g.ticket, &made);
    if (state == 1 && now - g.since < kPersonMs) return {};
    if (state != 2 || !made.valid()) {
        log("no person of model " + hex(g.model) + (state == 1 ? " within 20 s" : ": refused by the game"));
        if (state == 1) giveUpTicket();
        g.ticket = 0;
        return settle(o, now, {Outcome::failed, 0, kNotMade});
    }
    g.ticket = 0;
    if (const char* const no = notPossible(you, g.model)) {  // you went on playing meanwhile
        remove(made);
        return settle(o, now, {Outcome::refused, 0, no});
    }
    viewing::freeCameraOff(nullptr);
    keepForUs(made);
    g.to = made, g.since = now;
    standsHere(you);
    move(made, o);
    return {};
}
Answer waitForControl(const Ped& you, const Options& o, uint64_t now) {
    if (you != g.to) {
        if (you != g.from && !replaced(g.from, you, now)) return letGo("somebody else is played now"), Answer{Outcome::failed, 0, kNotMoved};
        standsHere(you);  // not where the new one waits: you go on playing until the control moves
        if (g.away && now >= g.nextHold) hold(you, now);
        if (now - g.since < kControlMs) return {};
        remove(g.to);
        g.to = g.away ? g.from : Ped{};
        log("control did not move");
        return settle(o, now, {Outcome::failed, 0, kNotMoved});
    }
    if (g.away) remove(g.from);  // from one borrowed body into the next
    else g.own = g.from;
    g.away = true, g.worn = modelOf(g.to), g.goneTold = false, g.failed = 0, g.deadSince = g.arrestSeen = g.takenAt = 0;
    if (g.own.valid()) hide(g.own);  // out of the way before the new one gets its place
    host::placeAt(g.to, g.at), turn(g.to, g.heading);
    g.showUntil = now + kShowMs;
    hold(g.to, now);
    log("done, model " + hex(g.model));
    return settle(o, now, {Outcome::done, 1, "Body change done - use 'Back to my character' before you save"});
}
Answer whileBorrowed(const Ped& you, const Options& o, uint64_t now) {
    if (you == g.own) return letGo("the game gave you your own person back"), Answer{};
    if (you != g.to && !replaced(g.to, you, now)) return letGo("somebody else is played now"), Answer{};
    if (g.backWanted) return g.backWanted = false, back(o, now);
    if (now < g.showUntil && !host::ownRows().unseen && !viewing::ghostRuns()) show(g.to, true);
    if (now >= g.nextHold) hold(g.to, now);
    if (!g.own.valid() && !g.goneTold) return g.goneTold = true, log("your own person is gone"), Answer{Outcome::failed, 0, kGone};
    const char* const due = dueBack(now);
    return due ? backByItself(due, o, now) : Answer{};
}
Answer whileReturning(const Ped& you, uint64_t now) {
    if (you == g.own) {
        const std::string text = g.endText ? g.endText : "Back to your story character";
        remove(g.to);
        host::placeAt(g.own, g.at), turn(g.own, g.heading);
        log("your own person again");
        g = Change{}, g_known = Known{};
        return {Outcome::done, 1, text};
    }
    if (you != g.to && !replaced(g.to, you, now)) return letGo("somebody else is played now"), Answer{};
    if (now - g.since < kControlMs) return {};
    g.phase = Phase::borrowed, g.endText = nullptr, ++g.failed;
    hold(g.to, now);
    log("control did not come back");
    return {Outcome::failed, 0, "Body change: control did not come back - try again"};
}

}  // namespace

int who(uint64_t now) {
    const Ped you = host::me();
    if (!you.valid() || g.away) return -1;
    if (you != g_known.person || now >= g_known.until) g_known = {you, asked(you, now), now + 2000};
    return g_known.who;
}

Phase phase() { return g.phase; }
bool changing() { return g.phase == Phase::going || g.phase == Phase::returning; }
bool borrowed() { return g.away; }
const Ped& ownPerson() { return g.own; }
Ped onTheWay() { return g.phase == Phase::going && !g.ticket ? g.to : Ped{}; }
bool takeUp(const Ped& own, uint64_t now) {
    const Ped you = host::me();
    if (!you.valid()) return false;
    if (you == own || g.phase != Phase::self) {
        if (g.own != own) unhide(own);
        return true;
    }
    g = Change{}, g_known = Known{};
    g.phase = Phase::borrowed, g.away = true, g.own = own, g.to = you, g.worn = modelOf(you);
    standsHere(you);
    hold(you, now);
    log("you were in a borrowed body before the reload: your own person still waits");
    return true;
}

void remove(Ped person) {
    if (!person.valid() || person == host::me() || person == g.own || !exists(person)) return;
    keepForUs(person);  // only a script's own person may be deleted
    Out<Entity> out(person);
    vh::invoke<void>(0x42E65B68B32C7387ull, out.cell());  // DELETE_ENTITY takes the address of a reference and clears it
}

Answer become(uint64_t model, const char* why, uint64_t now) {
    if (changing()) return {Outcome::busy, 0, kStill};
    const Ped you = host::me();
    if (!you.valid()) return {Outcome::refused, 0, kNotNow};
    if (const char* const no = notPossible(you, model)) return {Outcome::refused, 0, no};
    const Vector3 at = coordsOf(you);
    const uint32_t ticket = model && usable(at) ? host::spawnPersonSoon(model, Vector3{at.x, at.y, at.z + 0.5f, 0.f}, headingOf(you)) : 0;
    log(std::string(why ? why : "") + ", model " + hex(model) + (ticket ? "" : ": refused"));
    if (!ticket) return {Outcome::failed, 0, kNotMade};
    viewing::freeCameraOff(nullptr);  // it holds the body that you leave
    g.phase = Phase::going, g.from = you, g.ticket = ticket, g.model = model, g.since = now, g.at = at, g.backWanted = false;
    if (!g.away) g.to = {};
    return {Outcome::waiting, 0, {}};
}

Answer back(const Options& o, uint64_t now) {
    if (g.phase == Phase::returning) return {Outcome::busy, 0, kStill};
    if (g.phase == Phase::going) return g.backWanted = true, Answer{Outcome::waiting, 0, {}};
    if (!g.away) return {Outcome::nothing, 0, "Body change: you are your own character"};
    if (!exists(g.own)) return g.own = {}, g.goneTold = true, Answer{Outcome::failed, 0, kGone};
    const Ped you = host::me();
    if (!exists(you)) return g.backWanted = true, Answer{Outcome::waiting, 0, {}};  // a load or a switch: there is no place to come back to yet
    viewing::freeCameraOff(nullptr);
    standsHere(you);
    if (host::myVehicle().valid()) {  // not into the car, but to its left
        constexpr float kAside = 2.5f;
        g.at.x -= std::cos(g.heading) * kAside, g.at.y -= std::sin(g.heading) * kAside;
    }
    unhide(g.own);
    host::placeAt(g.own, g.at), turn(g.own, g.heading);
    g.phase = Phase::returning, g.since = now, g.endText = nullptr;
    move(g.own, o);
    return {Outcome::waiting, 0, {}};
}

Answer tick(const Options& o, uint64_t now) {
    sendLateAway();
    if (g.phase == Phase::self) return {};
    const Ped you = host::me();
    if (!you.valid()) return {};  // the world is away; what is left of it shows afterwards
    if (const Ped& body = g.phase == Phase::going ? g.from : g.to; g.away && you == body) watch(body, o, now);
    switch (g.phase) {
    case Phase::going:
        return g.ticket ? waitForPerson(you, o, now) : waitForControl(you, o, now);
    case Phase::borrowed: return whileBorrowed(you, o, now);
    case Phase::returning: return whileReturning(you, now);
    case Phase::self: break;
    }
    return {};
}

// ---- The shape: what it asks for --------------------------------------------------------------------------------------
namespace shape {

const Control kList[kControls] = {
    {0x334633C1u, 0xEFC4DBFFu, 5, kFat, "Neck fat"},
    {0x97D111CFu, 0, 5, kMuscle, "Neck muscle"},
    {0x722B3991u, 0xE79422CFu, 5, kFat, "Back fat"},
    {0x083E8443u, 0, 5, kMuscle, "Back muscle"},
    {0x6D8264CAu, 0xFB039566u, 4, kFat, "Shoulder fat"},
    {0xAB82DA7Bu, 0, 4, kMuscle, "Shoulder muscle"},
    {0xC8A41369u, 0x5A7029E5u, 4, kFat, "Upper arm fat"},
    {0x37657A6Bu, 0, 4, kMuscle, "Upper arm muscle"},
    {0xC0FD5915u, 0, 4, kMuscle, "Biceps"},
    {0xA981E727u, 0, 4, kMuscle, "Triceps"},
    {0x7E5F130Bu, 0x49C5AC98u, 4, kFat, "Forearm fat"},
    {0x33C4E1EAu, 0, 4, kMuscle, "Forearm muscle"},
    {0xFBC18785u, 0x47164EB7u, 0, kFat, "Chest fat"},
    {0xF8CA1901u, 0, 0, kMuscle, "Chest muscle"},
    {0x377B0101u, 0x48F90678u, 0, kForm, "Bust size"},
    {0xF9BC636Eu, 0x12B6DD5Fu, 0, kForm, "Bust height"},
    {0xB3E7142Fu, 0x36C800C8u, 0, kForm, "Bust spacing"},
    {0x8A7D0C78u, 0xB2EFCB7Fu, 0, kForm, "Bust roundness"},
    {0xF9DC7B4Cu, 0xC7717EDFu, 0, kForm, "Bust closeness"},
    {0xA064C82Bu, 0x9B89A2B0u, 0, kForm, "Chest height"},
    {0xEFC858C0u, 0x74A5940Eu, 1, kFat, "Belly fat"},
    {0x860A629Au, 0, 1, kMuscle, "Belly muscle"},
    {0xA1AEDE2Au, 0, 1, kForm, "Belly roundness"},
    {0xB0C81E7Fu, 0x9FFEC641u, 1, kFat, "Waist fat"},
    {0x3F088CD7u, 0, 1, kMuscle, "Waist muscle"},
    {0x0978BF99u, 0x596B89F1u, 2, kFat, "Hip fat"},
    {0xFC1AAED3u, 0, 2, kMuscle, "Hip muscle"},
    {0x6C83D62Bu, 0, 2, kForm, "Hip width"},
    {0xA64A2B22u, 0xEE16A69Cu, 2, kForm, "Hip height"},
    {0xB65F7951u, 0x1D70BFC2u, 2, kFat, "Butt fat"},
    {0x2267FEEBu, 0, 2, kMuscle, "Butt muscle"},
    {0x5A502AE2u, 0, 2, kForm, "Butt size"},
    {0x525A6395u, 0x7636CA63u, 3, kFat, "Thigh fat"},
    {0x9E37DC2Eu, 0, 3, kMuscle, "Thigh muscle"},
    {0x4C92B04Au, 0xB3925C52u, 3, kFat, "Calf fat"},
    {0x798AA11Fu, 0, 3, kMuscle, "Calf muscle"},
};
namespace {
constexpr int kPlaces = Fights::kPlaces;
uint32_t idOf(int place) { return place % 2 ? kList[place / 2].less : kList[place / 2].more; }
}  // namespace

int find(uint32_t id) {
    for (int i = 0; i < kControls; ++i)
        if (id && (kList[i].more == id || kList[i].less == id)) return i;
    return -1;
}
int wished(const Rows& rows, int single, int control) {
    const auto step = [](int s) { return kStepPct[std::clamp(s, 0, kSteps - 1)]; };
    const Control& c = kList[control];
    const int whole = c.kind == kFat ? step(rows.fat) : c.kind == kMuscle ? step(rows.muscle) : 0;
    return std::clamp(step(rows.group[c.group]) + whole + std::clamp(single, -100, 100), -100, 100);
}
Pair aimed(Pair own, bool hasLess, int percent) {
    if (!percent) return own;
    const float share = static_cast<float>(percent) / 100.f;
    const auto within = [](float v) { return std::clamp(v, kMin, kMax); };
    return hasLess ? Pair{within(own.more + std::max(share, 0.f)), within(own.less + std::max(-share, 0.f))} : Pair{within(own.more + share), own.less};
}
bool Fights::again(int place, uint64_t now) {
    auto& s = seen_[place];
    if (!s.times || now - s.since > kSpan) s.since = now, s.times = 0;
    if (++s.times <= kMost || left_[place]) return left_[place];
    ++count_;
    return left_[place] = true;
}

// ---- The shape: where the values lie ----------------------------------------------------------------------------------
namespace {
// Every body holds a store of controls, found through two lists of its parts. Three numbers of the game say which part it is.
constexpr uint32_t kBodyOf = 0x526E340, kPartsHolder = 0x4D9FA40, kSetControl = 0x4F95310;  // first_bytes.h has their first bytes
constexpr uint32_t kFirstNumber = 0xABC3B18, kSecondNumber = 0x99A9FE8, kThirdNumber = 0xA95DF30;
constexpr uint32_t kBodyControl = 0x2DEEFADD, kMostControls = 4096;

bool g_off = false;  // a fault: for this session
std::string g_why;

void fault(const char* where, unsigned long code) {
    if (g_off) return;
    g_off = true;
    g_why = std::string("a fault in ") + where + " - switched off for this session";
    host::logLine("VINCO: body shape: fault " + hex(code) + " in " + where);
    host::notify("Body shape: locked - " + g_why);
}

enum class Found { yes, no, unreadable };
// Asked anew for each pass: the game makes a new store when the clothes change.
Found pointer(uint64_t at, uint64_t& out) {
    if (!image::plausible(at)) return Found::no;
    if (!image::read(at, out)) return Found::unreadable;
    return image::plausible(out) ? Found::yes : Found::no;
}
Found part(uint64_t holder, uint8_t number, uint64_t& out) {
    uint8_t slots[6];  // 0x1E: none
    if (!image::copyOut(holder + 0x18 + number * 6ull, slots, sizeof slots)) return Found::unreadable;
    const uint8_t* const slot = std::find_if(std::begin(slots), std::end(slots), [](uint8_t s) { return s != 0x1E; });
    return slot == std::end(slots) ? Found::no : pointer(holder + 0xA0 + *slot * 8ull, out);
}
Found storeOf(const Ped& person, uint64_t& store) {
    if (!person.valid() || !shape::usable()) return Found::no;
    alignas(16) Ped who = person;
    uint64_t object = 0, holder = 0;
    unsigned long code = 0;
    const auto bodyOf = reinterpret_cast<uint64_t (*)(const Ped*)>(image::at(kBodyOf));
    if (!image::guarded([&] { object = bodyOf(&who); }, &code)) return fault("the ped lookup", code), Found::no;
    if (!image::plausible(object)) return Found::no;
    uint32_t id = 0;
    if (!image::read(object + 0x9C, id)) return Found::unreadable;
    if (!id) return Found::no;  // no entry, a person who is being removed; the lookup would answer with somebody else's
    const auto partsHolder = reinterpret_cast<uint64_t (*)(uint32_t)>(image::at(kPartsHolder));
    if (!image::guarded([&] { holder = partsHolder(id); }, &code)) return fault("the entity lookup", code), Found::no;
    if (!image::plausible(holder)) return Found::no;

    uint8_t first = 0, second = 0, third = 0, index = 0;
    if (!image::read(image::place(kFirstNumber), first) || !image::read(image::place(kSecondNumber), second) || !image::read(image::place(kThirdNumber), third))
        return Found::unreadable;
    uint64_t outer = 0, inner = 0, element = 0, data = 0;
    if (const Found f = part(holder, first, outer); f != Found::yes) return f;
    if (const Found f = pointer(outer + 8, inner); f != Found::yes) return f;
    if (const Found f = part(inner, second, element); f != Found::yes) return f;
    if (const Found f = pointer(element + 0x18, data); f != Found::yes) return f;
    if (!image::read(data + 0xC0 + third, index)) return Found::unreadable;
    return index == 0xFF ? Found::no : pointer(data + 0x10 + index * 8ull, store);
}

struct Head {  // of a store
    uint64_t list = 0;
    uint32_t count = 0;
};
Found headOf(uint64_t store, Head& h) {
    if (!image::read(store + 0x50, h.count)) return Found::unreadable;
    return !h.count || h.count > kMostControls ? Found::no : pointer(store + 0x20, h.list);
}
struct Entry {
    uint32_t id, type;
    uint16_t other, place;
};
static_assert(sizeof(Entry) == 12);
Found placesIn(const Head& h, int (&place)[kPlaces], int& found) {
    static Entry list[kMostControls];
    struct Wanted {
        uint32_t id;
        int at;
    };
    static const auto wanted = [] {  // by id, for a quick search
        struct {
            Wanted row[kPlaces];
            int count = 0;
        } w;
        for (int i = 0; i < kPlaces; ++i)
            if (idOf(i)) w.row[w.count++] = {idOf(i), i};
        std::sort(w.row, w.row + w.count, [](const Wanted& a, const Wanted& b) { return a.id < b.id; });
        return w;
    }();
    if (!image::copyOut(h.list, list, h.count * sizeof(Entry))) return Found::unreadable;
    std::fill(std::begin(place), std::end(place), -1);
    found = 0;
    for (uint32_t i = 0; i < h.count; ++i) {
        const Entry& e = list[i];
        if (e.type != kBodyControl || e.place >= kMostControls) continue;
        const Wanted* const end = wanted.row + wanted.count;
        const Wanted* const w = std::lower_bound(wanted.row, end, e.id, [](const Wanted& a, uint32_t id) { return a.id < id; });
        if (w != end && w->id == e.id && place[w->at] < 0) place[w->at] = e.place, ++found;
    }
    return found ? Found::yes : Found::no;
}
// All of ours in one copy; what is not there or no number becomes NaN.
Found valuesAt(uint64_t store, const int (&place)[kPlaces], float (&value)[kPlaces]) {
    static float block[kMostControls];
    int low = static_cast<int>(kMostControls), high = -1;
    for (const int p : place)
        if (p >= 0) low = std::min(low, p), high = std::max(high, p);
    uint64_t values = 0;
    if (high < 0) return Found::no;
    if (const Found f = pointer(store + 0x68, values); f != Found::yes) return f;
    if (!image::copyOut(values + low * 4ull, block, (high - low + 1) * sizeof(float))) return Found::unreadable;
    for (int i = 0; i < kPlaces; ++i) value[i] = place[i] >= 0 && std::isfinite(block[place[i] - low]) ? block[place[i] - low] : NAN;
    return Found::yes;
}
}  // namespace

bool usable() {
    if (g_off) return false;
    g_why.clear();
    if (!image::known()) g_why = "needs game build " + vhcompat::supportedList();
    else if (!image::at(kBodyOf) || !image::at(kPartsHolder) || !image::at(kSetControl) || !image::place(kFirstNumber) || !image::place(kSecondNumber) || !image::place(kThirdNumber))
        g_why = "the game's body routines differ from " + vhcompat::supportedList();
    return g_why.empty();
}
const std::string& whyNot() { return g_why; }

bool read(const Ped& person, Values& out) {
    out = {};
    uint64_t store = 0;
    Head h;
    int place[kPlaces];
    float value[kPlaces];
    if (storeOf(person, store) != Found::yes || headOf(store, h) != Found::yes || placesIn(h, place, out.count) != Found::yes || valuesAt(store, place, value) != Found::yes)
        return out = {}, false;
    out.count = 0;
    for (int i = 0; i < kPlaces; ++i)
        if (std::isfinite(value[i])) out.has[i] = true, out.value[i] = value[i], ++out.count;
    return out.count > 0;
}
namespace {
bool write(uint64_t store, uint32_t id, float value) {  // false: a fault
    const auto setControl = reinterpret_cast<void (*)(uint64_t, uint32_t, float)>(image::at(kSetControl));
    unsigned long code = 0;
    if (image::guarded([&] { setControl(store, id, value); }, &code)) return true;
    fault("the body setter", code);
    return false;
}
}  // namespace

// ---- The shape: one pass over one person ------------------------------------------------------------------------------
int Shape::pass(const Ped& person, const int (&percent)[kControls], uint64_t now, Fights& fights) {
    constexpr int kRounds = 3;
    if (!person.valid()) return kNone;
    if (person != person_) *this = Shape{}, person_ = person;
    if (!holding_ && std::all_of(std::begin(percent), std::end(percent), [](int p) { return p == 0; })) return 0;
    if (unreadable_ >= kRounds || now < tryAgain_) return kNone;

    uint64_t store = 0;
    Head h;
    float value[kPlaces];
    Found f = storeOf(person, store);
    if (f == Found::yes) f = headOf(store, h);
    if (f == Found::yes && (store != store_ || h.list != list_ || h.count != size_ || now >= lookAgain_)) {
        f = placesIn(h, place_, found_);
        store_ = f == Found::yes ? store : 0, list_ = h.list, size_ = h.count, lookAgain_ = now + 5000;
    }
    if (f == Found::yes) f = valuesAt(store, place_, value);
    if (f == Found::unreadable) {
        tryAgain_ = now + 500;
        if (++unreadable_ == kRounds) host::logLine("VINCO: body shape: the values could not be read three times in a row - rests until the next load");
        return kNone;
    }
    if (f != Found::yes) return kNone;
    unreadable_ = 0;
    for (int i = 0; i < kPlaces; ++i)  // the person's own, before we change anything
        if (!known_[i] && std::isfinite(value[i])) own_[i] = value[i], known_[i] = true;

    const auto put = [&](int i, float target, bool own) {  // false: a fault
        if (fights.left(i)) return held_[i] = false, true;
        if (own && !held_[i]) return true;
        if (std::fabs(value[i] - target) > 0.0001f) {
            if (held_[i] && !own && put_[i] == target && fights.again(i, now)) {
                host::logLine(std::string("VINCO: body shape: ") + kList[i / 2].name + (i % 2 ? " (less)" : "") + " is set back again and again by an animation: left to the game");
                return held_[i] = false, true;
            }
            if (!write(store, idOf(i), target)) return false;
        }
        put_[i] = target, held_[i] = !own;
        return true;
    };
    for (int c = 0; c < kControls; ++c) {
        const int more = c * 2, less = more + 1;
        if (!std::isfinite(value[more])) continue;
        const bool pair = std::isfinite(value[less]), own = percent[c] == 0;
        const Pair aim = aimed({own_[more], pair ? own_[less] : 0.f}, pair, percent[c]);
        if (!put(more, aim.more, own) || (pair && !put(less, aim.less, own))) return kNone;
    }
    holding_ = static_cast<int>(std::count(std::begin(held_), std::end(held_), true));
    return holding_;
}

// ---- Your own shape ---------------------------------------------------------------------------------------------------
namespace {
constexpr const wchar_t* kFile = L"VINCO_Body.ini";
int g_single[kControls] = {};  // what counts now: tests and the "your own body" key write here directly
int g_kept[kControls] = {};    // what the player has set: only this goes into the file
uint64_t g_changed = 0, g_nextFile = 0;
bool g_loaded = false, g_writeTold = false;
Shape g_yours[2];  // Jason, Lucia: whoever you leave keeps what was read of them
Fights g_fights;
Rest g_rest;
struct Watch {
    Ped person{};
    uint64_t since = 0;
    int passes = 0;
    double sum = 0.0, worst = 0.0;
} g_watch;

double clockMs() {
    static LARGE_INTEGER rate{};
    if (!rate.QuadPart) QueryPerformanceFrequency(&rate);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(rate.QuadPart);
}
void load() {  // a file that is there but cannot be opened now is asked for again: writing over it would lose everything in it
    const std::filesystem::path path = host::menuFile(kFile);
    if (path.empty()) return;
    std::error_code error;
    const bool there = std::filesystem::exists(path, error);
    if (error) return;
    std::ifstream in;
    if (there) {
        in.open(path);
        if (!in) return;
    }
    g_loaded = true;
    int known = 0;
    for (std::string line; std::getline(in, line);) {
        unsigned id = 0;
        int percent = 0;
        if (line.empty() || line[0] == '#' || sscanf_s(line.c_str(), "%8x=%d", &id, &percent) != 2) continue;
        const int i = find(id);
        if (i < 0) continue;
        ++known;
        const uint64_t changed = g_changed;
        if (!g_kept[i]) setSingle(i, percent), g_changed = changed;
    }
    if (known) host::logLine("VINCO: body shape: " + std::to_string(known) + " single values read");
}
bool save() {
    std::string text = "# VINCO: single body controls set in the character editor, in per cent. Keep this file on an update.\n";
    char line[32];
    for (int i = 0; i < kControls; ++i)
        if (g_kept[i]) snprintf(line, sizeof line, "%08X=%d\n", kList[i].more, g_kept[i]), text += line;
    const std::filesystem::path path = host::menuFile(kFile);
    return !path.empty() && host::writeFileAtomic(path, text);
}
void measured(double ms, int who) {
    Watch& w = g_watch;
    ++w.passes, w.sum += ms, w.worst = std::max(w.worst, ms);
    if (w.passes != 1 && w.passes != 2000) return;
    char line[160];
    snprintf(line, sizeof line, "VINCO: body shape: %s, %d values found, %d pass%s, %.3f ms each, %.3f ms at worst", who ? "Lucia" : "Jason", g_yours[who].found(), w.passes,
             w.passes == 1 ? "" : "es", w.sum / w.passes, w.worst);
    host::logLine(line);
}
}  // namespace

int (&single())[kControls] { return g_single; }
uint64_t& singleChanged() { return g_changed; }
void setSingle(int control, int percent) {
    if (control < 0 || control >= kControls) return;
    percent = std::clamp(percent, kLowest, kHighest);
    percent = (percent - kLowest + kStep / 2) / kStep * kStep + kLowest;
    g_single[control] = percent;
    if (g_kept[control] != percent) g_kept[control] = percent, g_changed = GetTickCount64();
}
void keepSingle(uint64_t now) {
    if (now < g_nextFile) return;
    if (!g_loaded) return g_nextFile = now + 1000, load();
    if (!g_changed || now < g_changed + 1000) return;
    if (save()) {
        g_changed = 0, g_writeTold = false;
        return;
    }
    g_nextFile = now + 5000;
    if (!g_writeTold) host::logLine("VINCO: body shape: VINCO_Body.ini could not be written, tried again every five seconds");
    g_writeTold = true;
}
void tick(const Rows& rows, uint64_t now, bool force) {
    int percent[kControls];
    bool any = g_yours[0].holds() || g_yours[1].holds();
    for (int i = 0; i < kControls; ++i) percent[i] = wished(rows, g_single[i], i), any = any || percent[i] != 0;
    if (!any || g_off) return;
    const double from = clockMs();
    if (!force && !g_rest.over(from)) return;
    const int you = who(now);
    if (you < 0) return;
    const Ped person = host::me();
    if (person != g_watch.person) g_watch = Watch{person, now};
    if (!force && now - g_watch.since < 1000) return;  // just loaded: first the game gives this person its own values
    const int held = g_yours[you].pass(person, percent, now, g_fights);
    const double spent = clockMs() - from;
    g_rest.after(spent, from + spent);
    if (held > 0) measured(spent, you);
}
int leftToGame() { return g_fights.count(); }

}  // namespace shape

void startAnew() {
    using namespace shape;
    g = Change{}, g_known = Known{}, g_record[0] = g_record[1] = Record{};
    g_late.clear();
    std::fill(std::begin(g_single), std::end(g_single), 0), std::fill(std::begin(g_kept), std::end(g_kept), 0);
    g_changed = g_nextFile = 0, g_loaded = g_writeTold = g_off = false;
    g_yours[0] = g_yours[1] = Shape{}, g_fights = Fights{}, g_rest = Rest{}, g_watch = Watch{};
    g_why.clear();
}

}  // namespace vinco::body
