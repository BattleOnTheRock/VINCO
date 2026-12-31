// The switches the game undoes, against a made-up game that writes down what it is told: what each one says when it goes on, again and
// again, and when it goes off; the high jump, the shots, healing and stars, and who limits them. And the pages of the menu against the
// record: every row that is built from it is in it, and nothing in it is without a row. ARGS: the source folder.
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../menu/held_on_one.h"
#include "../menu/kept_switches.h"
#include "../menu/model_drive_core.h"
#include "../menu/wishes.h"
#include "../sdk/vinco/calls.h"
#include "../sdk/vinco/natives.h"
#include "support/check.h"
#include "support/hook_table.h"

namespace vinco::viewing { bool worldPaced() { return false; } }  // no camera ride here
namespace vhlua { void tickAskedThings() {} }                       // and no mods
namespace {

constexpr Entity kMe{1, 11}, kFoe{2, 22}, kCar{3, 33};

struct Game {
    Entity me = kMe, aimed, car;
    Vector3 nose{0.f, 1.f, 0.f, 0.f};
    bool other = false;  // the one you were is still there
    bool jumping = false, inAir = false, shooting = false, foeIsPed = true;
    int stars = 0, topStars = 5, hour = 0, minute = 0, life = 90;
    std::map<int, float> now;  // of the values of the body; none: 0
    std::map<int, float> vitals{{0, 100.f}, {1, 50.f}, {2, 30.f}, {3, 0.f}, {4, std::numeric_limits<float>::quiet_NaN()}, {5, 80.f}};
    std::vector<std::string> told;
} game;

// ---- The menu around the record, as small as it goes ----
PlayerWishes g_wish;
constexpr float kRates[] = {1.25f, 1.5f, 2.f}, kScales[] = {1.f, 0.75f, 0.5f}, kPower[] = {1.f, 2.f, 5.f};
template <std::size_t N>
float ofTable(const float (&table)[N], int entry) { return table[std::clamp(entry, 0, static_cast<int>(N) - 1)]; }
bool g_labsEnabled = true;
struct { int weaponMult = 0; } g_more;

void tell(const std::string& what) { game.told.push_back(what); }
std::string name(const Entity& e) { return e == kMe ? "me" : e == kFoe ? "foe" : e == kCar ? "car" : e.valid() ? "?" : "none"; }
Ped me() { return game.me; }
Vehicle myVehicle() { return game.car; }
Entity aimedAt() { return game.aimed; }
Vector3 vec(float x, float y, float z) { return {x, y, z, 0.f}; }
void setWhole(const Entity& e, bool on) { tell("whole " + name(e) + (on ? " on" : " off")); }
void stopFastRun() { tell("stop running"); }
void tickNoclip() { tell("fly"); }
void stopNoclip() { tell("land"); }
constexpr uint64_t kIgnorePolice = 1, kIgnoreEveryone = 2;
void setIgnore(uint64_t who, const Ped& p, bool on) { tell(std::string(who == kIgnorePolice ? "police" : "everyone") + " blind for " + name(p) + (on ? " on" : " off")); }
void calmFighters(bool policeOnly) { tell(policeOnly ? "calm police" : "calm all"); }
void holdWeatherTick(int sky) { tell("weather " + std::to_string(sky)); }
void weatherGoesOn() { tell("weather goes on"); }
void gravityChanged() { tell("gravity"); }
void tickGravity() { tell("falling"); }
void tickRainLook() { tell("rain"); }
void tickPendingLibrarySpawns() { tell("spawns"); }
namespace vhdown { void tick() { tell("set down"); } }
void tickRun(const Ped& p) { tell("run " + name(p)); }
void tickCrowds() { tell("crowds"); }
void tickPhoneGuard() { tell("phone"); }
void tickAimMemory() { tell("aim"); }
void moreTickAimedDamage(const Ped&) { tell("damage"); }
float powerShaped(float full, const Vehicle& v) { return v.valid() ? full * 0.5f : full; }
#define VH_PERF_CALL(what, call) call

#include "../menu/feats.inc"
#include "../menu/kept_switches.inc"

// ---- The made-up game ----
template <class T>
T as(uint64_t cell) {
    T value;
    std::memcpy(&value, &cell, sizeof value);
    return value;
}
void answer(uint64_t* result, const Vector3& v) { std::memcpy(result, &v, sizeof v); }

// The ids of the natives that answer something. Found out by calling each one of them, so no number is written down twice.
std::map<uint64_t, std::string> g_asks;
bool g_learning = false;
uint64_t g_lastId = 0, g_limitsStars = 0, g_exists = 0;

int native(uint64_t id, const uint64_t* cells, int count, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    g_lastId = id;
    if (g_learning) return VINCO_CALL_DONE;
    if (game.other && id == g_exists) return result[0] = 1, VINCO_CALL_DONE;
    if (id == g_limitsStars) game.topStars = as<int>(cells[0]);
    const auto it = g_asks.find(id);
    if (it == g_asks.end()) {
        std::string line = std::to_string(id);
        for (int i = 0; i < count; ++i) line += " " + std::to_string(cells[i]);
        tell(line);
        return VINCO_CALL_DONE;
    }
    const std::string& what = it->second;
    if (what == "jumping") result[0] = game.jumping;
    if (what == "in air") result[0] = game.inAir;
    if (what == "shooting") result[0] = game.shooting;
    if (what == "is a person") result[0] = game.foeIsPed;
    if (what == "stars") result[0] = static_cast<uint64_t>(game.stars);
    if (what == "top stars") result[0] = static_cast<uint64_t>(game.topStars);
    if (what == "hours") result[0] = static_cast<uint64_t>(game.hour);
    if (what == "minutes") result[0] = static_cast<uint64_t>(game.minute);
    if (what == "most life") result[0] = 250;
    if (what == "life") result[0] = static_cast<uint64_t>(game.life);
    if (what == "most of a value") {
        const float most = game.vitals[as<int>(cells[2])];
        std::memcpy(result, &most, sizeof most);
    }
    if (what == "a value") {
        const float has = game.now[as<int>(cells[2])];
        std::memcpy(result, &has, sizeof has);
    }
    if (what == "forward") answer(result, game.nose);
    if (what == "place") answer(result, {5.f, 6.f, 7.f});
    if (what == "ahead") answer(result, {5.f, 18.f, 7.f});
    return VINCO_CALL_DONE;
}
template <class Call>
void learn(const char* what, Call call) {
    g_learning = true;
    call();
    g_learning = false;
    g_asks[g_lastId] = what;
}

using Lines = std::vector<std::string>;
template <class Do>
Lines said(Do what) {
    game.told.clear();
    what();
    return game.told;
}
std::string shown(const Lines& l) {
    std::string s;
    for (const auto& x : l) s += "[" + x + "]";
    return s.empty() ? "nothing" : s;
}
template <class Do, class Want>
void same(const std::string& what, Do does, Want want) {
    const Lines a = said(does), b = said(want);
    check(what, a == b, shown(a) + " instead of " + shown(b));
}
const auto nothing = [] {};

const kept::Switch& of(const char* caption) {
    static const kept::Switch none = kKeptSwitches[0];
    const kept::Switch* s = kept::find(kKeptSwitches, std::string_view(caption));
    check(std::string("the record knows ") + caption, s);
    return s ? *s : none;
}
void reset() {
    game = Game{};
    for (const kept::Switch& s : kKeptSwitches) *s.on = false;
    g_wish.law.topBefore = -1;
    g_wish.law.sixStars = false;
    g_wish.car.push = g_wish.clock.pace = g_wish.nature.sky = 0;
}

// One switch from on to off: at once, every frame, every half second, off.
template <class On, class Frame, class Half, class Off>
void all(const char* caption, On on, Frame frame, Half half, Off off) {
    reset();
    const kept::Switch& s = of(caption);
    const std::string n = std::string(caption) + ": ";
    *s.on = true;
    same(n + "on", [&] { kept::turned(s, true, kMe); }, on);
    same(n + "every frame", [&] { kept::frameStep(kKeptSwitches, kMe); }, frame);
    same(n + "every half second", [&] { heldPlayer(kMe), heldWorld(kMe); }, half);
    *s.on = false;
    same(n + "off", [&] { kept::turned(s, false, kMe); }, off);
    same(n + "off, and quiet afterwards", [&] { kept::frameStep(kKeptSwitches, kMe), heldPlayer(kMe), heldWorld(kMe); }, nothing);
}
template <class Say, class Off>
void halfSecond(const char* caption, Say say, Off off) { all(caption, say, nothing, say, off); }

void eachOne() {
    halfSecond("God mode", [] { tell("whole me on"); }, [] { tell("whole me off"); });
    halfSecond("No ragdoll", [] { PED::SET_PED_CAN_RAGDOLL(kMe, FALSE); }, [] { PED::SET_PED_CAN_RAGDOLL(kMe, TRUE); });
    halfSecond("Unlimited stamina", [] { PED::_RESTORE_PED_STAMINA(kMe, 100.f); }, nothing);
    all("Fast run", nothing, [] { TASK::_0x80F03F9F84F9BF26(2.f, FALSE); }, nothing, [] { tell("stop running"); });
    all("Super jump", nothing, nothing, nothing, nothing);
    halfSecond("Invisible", [] { ENTITY::SET_ENTITY_VISIBLE(kMe, FALSE); }, [] { ENTITY::SET_ENTITY_VISIBLE(kMe, TRUE); });
    halfSecond("Hold your position", [] { ENTITY::FREEZE_ENTITY_POSITION(kMe, TRUE); }, [] { ENTITY::FREEZE_ENTITY_POSITION(kMe, FALSE); });
    all("Fly through everything", nothing, [] { tell("fly"); }, nothing, [] { tell("land"); });
    halfSecond("Always strapped in", [] { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(kMe, 1); }, [] { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(kMe, 0); });
    all("Never wanted",
        [] { PLAYER::SET_MAX_WANTED_LEVEL(0), PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe); },
        [] { PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(kMe, TRUE); },
        [] { PLAYER::SET_MAX_WANTED_LEVEL(0); },
        [] { PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(kMe, FALSE), PLAYER::SET_MAX_WANTED_LEVEL(5); });
    reset();  // stars that are there go in the same picture; with none, nothing is cleared (above)
    *of("Never wanted").on = true, game.stars = 3;
    same("Never wanted: three stars", [] { kept::frameStep(kKeptSwitches, kMe); }, [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe), PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(kMe, TRUE); });
    reset();
    halfSecond("Police ignore you", [] { tell("police blind for me on"), tell("calm police"); }, [] { tell("police blind for me off"); });
    halfSecond("Everyone ignores you", [] { tell("everyone blind for me on"), tell("calm all"); }, [] { tell("everyone blind for me off"); });
    halfSecond("No police patrols", [] { PED::SET_CREATE_RANDOM_COPS(FALSE); }, [] { PED::SET_CREATE_RANDOM_COPS(TRUE); });
    halfSecond("Never reload", [] { WEAPON::SET_PED_INFINITE_AMMO_CLIP(kMe, TRUE); }, [] { WEAPON::SET_PED_INFINITE_AMMO_CLIP(kMe, FALSE); });
    all("Exploding shots", nothing, nothing, nothing, nothing);
    all("One shot is enough", nothing, nothing, nothing, nothing);
    all("Stop the clock", [] { CLOCK::PAUSE_CLOCK(TRUE, FALSE); }, nothing, nothing, [] { CLOCK::PAUSE_CLOCK(FALSE, FALSE); });
    halfSecond("Weather stays like this", [] { tell("weather 0"); }, [] { tell("weather goes on"); });
    halfSecond("Rails without trains", [] { VEHICLE::SET_RANDOM_TRAINS(FALSE); }, [] { VEHICLE::SET_RANDOM_TRAINS(TRUE); });
    halfSecond("Water without boats", [] { VEHICLE::SET_RANDOM_BOATS(FALSE); }, [] { VEHICLE::SET_RANDOM_BOATS(TRUE); });
    all("People run away", nothing, [] { PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(kMe); }, nothing, nothing);
}

void sameTime() {
    // the deciding part: minutes since midnight, the game's first
    check("clocks: the same minute", !clocksDiffer(0, 0) && !clocksDiffer(817, 817));
    check("clocks: a minute more or less is let be", !clocksDiffer(818, 817) && !clocksDiffer(816, 817));
    check("clocks: two are not", clocksDiffer(819, 817) && clocksDiffer(815, 817));
    check("clocks: half a day", clocksDiffer(97, 817) && clocksDiffer(817, 97));
    check("clocks: near each other on both sides of midnight", !clocksDiffer(0, 1439) && !clocksDiffer(1439, 0));
    check("clocks: not so near", clocksDiffer(1, 1439) && clocksDiffer(1439, 1) && clocksDiffer(0, 1438));

    // and what the switch says with it
    reset();
    const auto step = [] { of("Same time as your PC").everyHalfSecond(kMe); };
    SYSTEMTIME before, after;
    Lines set, right, shifted;
    do {  // once more when a second went by in between
        GetLocalTime(&before);
        const int pc = before.wHour * 60 + before.wMinute;
        const auto at = [&](int minutes) { game.hour = minutes % 1440 / 60, game.minute = minutes % 60; };
        at(pc + 700), set = said(step);
        at(pc), right = said(step);
        at(pc + 3), shifted = said(step);
        GetLocalTime(&after);
    } while (before.wSecond != after.wSecond);
    const Lines want = said([&] { CLOCK::SET_CLOCK_TIME(before.wHour, before.wMinute, before.wSecond, FALSE); });
    check("Same time as your PC: a clock far off is set to now", set == want, shown(set));
    check("Same time as your PC: one a little off as well", shifted == want, shown(shifted));
    check("Same time as your PC: one that is right is left alone", right.empty(), shown(right));
    same("Same time as your PC: off, and nothing is taken back", [] { of("Same time as your PC").off(kMe); }, nothing);
}

void theRecord() {
    std::set<std::string> captions;
    std::set<const bool*> bools;
    for (const kept::Switch& s : kKeptSwitches) {
        check(std::string(s.caption) + ": has an off, a help and something to say", kept::whole(s) && *s.help);
        captions.insert(s.caption), bools.insert(s.on);
        check(std::string(s.caption) + ": found by its bool", kept::find(kKeptSwitches, s.on) == &s);
    }
    check("every caption stands there once", captions.size() == std::size(kKeptSwitches));
    check("every bool stands there once", bools.size() == std::size(kKeptSwitches));
    check("22 switches", std::size(kKeptSwitches) == 22, std::to_string(std::size(kKeptSwitches)));
    check("an unknown caption is not found", !kept::find(kKeptSwitches, std::string_view("Hold your positio")));
    bool other = false;
    check("an unknown bool is not found", !kept::find(kKeptSwitches, &other));

    constexpr kept::Say say = [](const Ped&) {};
    bool on = false;
    const kept::Switch bare = kept::switchAbout(kept::About::you, "A", &on, "why");
    check("without anything to say it is not whole", !kept::whole(bare) && !kept::whole(bare.andOff(say)));
    check("without an off it is not whole", !kept::whole(bare.eachFrame(say)) && !kept::whole(bare.atOnce(say)) && !kept::whole(bare.eachHalfSecond(say)));
    check("with both it is", kept::whole(bare.eachFrame(say).andOff(say)) && kept::whole(bare.atOnce(say).andOff(say)));
}

void nobody() {  // while a save loads there is no player
    for (const kept::Switch& s : kKeptSwitches) {
        reset();
        *s.on = true;
        const bool about = s.about == kept::About::you;
        const Lines on = said([&] { kept::turned(s, true, {}); });
        *s.on = false;
        const Lines off = said([&] { kept::turned(s, false, {}); });
        if (about) check(std::string(s.caption) + ": nothing is said to nobody", on.empty() && off.empty(), shown(on) + shown(off));
    }
    reset();
    g_wish.law.noStars = true;
    same("Never wanted without a player: only the limit", [] { kept::turned(of("Never wanted"), true, {}); }, [] { PLAYER::SET_MAX_WANTED_LEVEL(0); });
    g_wish.law.noStars = false;
    same("Never wanted off without a player: the limit comes back", [] { kept::turned(of("Never wanted"), false, {}); }, [] { PLAYER::SET_MAX_WANTED_LEVEL(5); });
}

void stars() {
    reset();
    const kept::Switch& s = of("Never wanted");
    const auto offGives = [](int top) { return [top] { PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(kMe, FALSE), PLAYER::SET_MAX_WANTED_LEVEL(top); }; };
    game.topStars = 3;
    g_wish.law.noStars = true;
    kept::turned(s, true, kMe);
    check("now the limit is ours", game.topStars == 0, std::to_string(game.topStars));
    kept::turned(s, true, kMe);
    g_wish.law.noStars = false;
    same("the highest level of before comes back, also after it was switched on twice", [&] { kept::turned(s, false, kMe); }, offGives(3));
    reset();
    game.topStars = 0;
    g_wish.law.noStars = true;
    kept::turned(s, true, kMe);
    g_wish.law.noStars = false;
    same("a limit of 0 is never taken for the game's own", [&] { kept::turned(s, false, kMe); }, offGives(5));
    reset();
    same("0 stars only takes them away", [] { giveStars(0); }, [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe); });
    same("4 stars: the old ones go first", [] { giveStars(4); }, [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe), PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(kMe, 4); });
    same("fewer than none is none", [] { giveStars(-1); }, [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe); });
    same("no star any more", [] { dropStars(); }, [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(kMe); });
    game.me = {};
    same("nobody there: no star is given or taken", [] { dropStars(), giveStars(0), giveStars(3); }, nothing);
}

// Never wanted and Allow six stars set the same limit. Whatever the order: what the rows show is what the game allows.
void starRow(bool six) {  // the way the pages do it: the bool first, then the row's own
    if (six) return g_wish.law.sixStars = !g_wish.law.sixStars, sixStarsTurned(g_wish.law.sixStars);
    g_wish.law.noStars = !g_wish.law.noStars;
    kept::turned(of("Never wanted"), g_wish.law.noStars, kMe);
}
void starLimits() {
    struct Order { const char* name; const char* steps; int limit; };  // n: Never wanted, 6: Allow six stars, a dot: half a second goes by
    static const Order kOrders[] = {{"never on, six on, half a second, never off", "n6.n", 6}, {"six on, never on, six off, never off", "6n.6.n", 5}, {"six on, never on, never off", "6n.n", 6},
                                    {"six on under Never wanted", "n6", 0}, {"six off under Never wanted", "6n6", 0}, {"six on and off", "66", 5}, {"both twice", "n6.nn.6n", 5}};
    const auto step = [](char c) { c == '.' ? heldPlayer(kMe), heldWorld(kMe) : starRow(c == '6'); };
    for (const Order& o : kOrders) {
        reset();
        for (const char* c = o.steps; *c; ++c) step(*c);
        check(std::string("the most stars after: ") + o.name, game.topStars == o.limit, std::to_string(game.topStars) + " instead of " + std::to_string(o.limit));
    }
    // every order of up to eight steps
    std::string wrong;
    int orders = 0;
    for (int length = 1; length <= 8; ++length)
        for (int n = 0, all = static_cast<int>(std::pow(3, length)); n < all && wrong.empty(); ++n) {
            reset();
            std::string steps;
            for (int left = n, i = 0; i < length; ++i, left /= 3) steps += "n6."[left % 3], step(steps.back());
            const int want = g_wish.law.noStars ? 0 : g_wish.law.sixStars ? 6 : 5;
            if (game.topStars != want) wrong = steps + ": " + std::to_string(game.topStars) + " instead of " + std::to_string(want);
            ++orders;
        }
    check("the rows and the limit agree in every order", wrong.empty() && orders == 9840, wrong + " (" + std::to_string(orders) + " orders)");

    reset();
    game.topStars = 3;  // the game allows less for now
    step('n'), step('n');
    check("a limit of the game's own comes back, and is forgotten then", game.topStars == 3 && g_wish.law.topBefore < 1, std::to_string(game.topStars) + ", remembered " + std::to_string(g_wish.law.topBefore));
    reset();
    game.topStars = 1;  // a mod gives one star and holds them down for two seconds
    step('n'), step('n');
    check("what a mod holds for a moment is not remembered as the game's limit", game.topStars == 5, std::to_string(game.topStars));
    reset();
    game.topStars = 3;
    step('n'), step('6'), step('n');
    check("Allow six stars counts more than what the game allowed before", game.topStars == 6, std::to_string(game.topStars));
    reset();
    g_wish.law.sixStars = true;
    same("Allow six stars: the limit and the score", [] { sixStarsTurned(true); }, [] { PLAYER::SET_MAX_WANTED_LEVEL(6), PLAYER::_SET_MAX_WANTED_LEVEL_2(20000); });
    g_wish.law.noStars = true;
    same("under Never wanted it stays at 0, the score is ready", [] { sixStarsTurned(true); }, [] { PLAYER::SET_MAX_WANTED_LEVEL(0), PLAYER::_SET_MAX_WANTED_LEVEL_2(20000); });
}

void together() {
    reset();
    g_wish.law.blindPolice = g_wish.law.blindPeople = true;
    same("both ignore: everybody is calmed once, by the wider one", [] { heldPlayer(kMe); },
         [] { tell("police blind for me on"), tell("everyone blind for me on"), tell("calm all"); });
    reset();
    g_wish.you.unseen = g_wish.law.noPatrols = true;
    same("what is about you and what is about the world go apart: you", [] { heldPlayer(kMe); }, [] { ENTITY::SET_ENTITY_VISIBLE(kMe, FALSE); });
    heldPlayer(kMe), game.other = true;
    same("the other character takes over: the one you leave is seen again", [] { heldPlayer(kFoe); }, [] { ENTITY::SET_ENTITY_VISIBLE(kMe, TRUE), ENTITY::SET_ENTITY_VISIBLE(kFoe, FALSE); });
    same("only once", [] { heldPlayer(kFoe); }, [] { ENTITY::SET_ENTITY_VISIBLE(kFoe, FALSE); });
    heldPlayer(kMe), game.other = false;
    same("the world", [] { heldWorld(kMe); }, [] { PED::SET_CREATE_RANDOM_COPS(FALSE); });
    reset();
    g_wish.nature.sky = 4;
    same("the held weather is the chosen one", [] { of("Weather stays like this").everyHalfSecond(kMe); }, [] { tell("weather 4"); });
    reset();
    g_wish.you.swiftness = 99;
    same("a run speed out of a damaged file is the last one", [] { of("Fast run").everyFrame(kMe); }, [] { TASK::_0x80F03F9F84F9BF26(2.f, FALSE); });
    g_wish.you.swiftness = -1;
    same("or the first", [] { of("Fast run").everyFrame(kMe); }, [] { TASK::_0x80F03F9F84F9BF26(1.25f, FALSE); });
    g_wish.you.swiftness = 2;
}

void elsewhere() {  // the way the parts of the menu and the mods switch
    reset();
    same("turnKept on", [] { turnKept(&g_wish.you.unseen, true); }, [] { ENTITY::SET_ENTITY_VISIBLE(kMe, FALSE); });
    check("its bool is on", g_wish.you.unseen);
    same("on again says nothing", [] { turnKept(&g_wish.you.unseen, true); }, nothing);
    same("turnKept off", [] { turnKept(&g_wish.you.unseen, false); }, [] { ENTITY::SET_ENTITY_VISIBLE(kMe, TRUE); });
    bool other = false;
    same("a bool that is not in the record is only set", [&] { turnKept(&other, true); }, nothing);
    check("and set it is", other);
}

void leaps() {
    reset();
    g_wish.you.leaps = true;
    const auto frame = [] { kept::frameStep(kKeptSwitches, kMe); };
    const auto push = [] { ENTITY::SET_ENTITY_VELOCITY(kMe, vec(0.f, 7.f, 15.f)); };
    same("on the ground: nothing", frame, nothing);
    game.jumping = true;
    same("a jump gets its push", frame, push);
    game.inAir = true;
    same("only one", frame, nothing);
    game.jumping = false;
    same("in the air: nothing", frame, nothing);
    game.jumping = true;
    same("no second push before you land", frame, nothing);
    game.jumping = game.inAir = false;
    frame();
    game.jumping = true;
    same("the next jump", frame, push);
    game.jumping = false;
    frame();

    reset();
    same("fling nobody: nothing", [] { fling({}, 1.f, 2.f); }, nothing);
    same("a push keeps the way the thing faces", [] { fling(kCar, 20.f, 9.f); }, [] { ENTITY::SET_ENTITY_VELOCITY(kCar, vec(0.f, 20.f, 9.f)); });
    game.nose = {0.6f, 0.f, 0.8f, 0.f};
    same("a car on a ramp keeps its way up as well", [] { fling(kCar, 20.f, 9.f); }, [] { ENTITY::SET_ENTITY_VELOCITY(kCar, vec(0.6f * 20.f, 0.f, 0.8f * 20.f + 9.f)); });
    same("straight up, whichever way it faces", [] { fling(kMe, 0.f, 24.f); }, [] { ENTITY::SET_ENTITY_VELOCITY(kMe, vec(0.f, 0.f, 24.f)); });
}

void shots() {
    reset();
    const auto kill = [] { ENTITY::SET_ENTITY_HEALTH(kFoe, 0, kMe, FALSE, FALSE); };
    const auto blast = [] { FIRE::ADD_EXPLOSION(vec(5.f, 6.f, 7.f), 0, 1.f, TRUE, FALSE, 0.4f); };
    game.aimed = kFoe;
    same("aiming alone kills nobody", [] { deadlyShot(kMe), blastShot(kMe); }, nothing);
    game.shooting = true;
    same("a deadly shot", [] { deadlyShot(kMe); }, kill);
    same("an exploding shot", [] { blastShot(kMe); }, blast);
    game.foeIsPed = false;
    same("a vehicle takes its usual damage", [] { deadlyShot(kMe); }, nothing);
    same("but it can explode", [] { blastShot(kMe); }, blast);
    game.aimed = {};
    same("a shot at nothing", [] { deadlyShot(kMe), blastShot(kMe); }, nothing);
    same("the explosion ahead", [] { blastAhead(); }, [] { FIRE::ADD_EXPLOSION(vec(5.f, 18.f, 7.f), 0, 1.f, TRUE, FALSE, 1.f); });
    game.me = {};
    same("nobody there: no explosion", [] { blastAhead(); }, nothing);
}

void healing() {
    const auto life = [] { ENTITY::SET_ENTITY_HEALTH(kMe, 250, Entity{}, FALSE, FALSE); };
    const auto value = [](int number, float full) { PED::VI_SET_PED_VITAL(kMe, full, number); };
    const auto heal = [] { makeWhole(); };
    reset();
    same("well again: life and every value with a limit, each once; no limit, no change", heal, [&] { life(), value(0, 100.f), value(1, 50.f), value(2, 30.f), value(5, 80.f); });
    game.life = 250, game.now = {{0, 100.f}, {1, 50.f}, {2, 30.f}, {5, 80.f}};
    same("you are well: nothing is said", heal, nothing);
    game.life = 300, game.now[1] = 60.f;
    same("more than full stays", heal, nothing);
    game.life = 249;
    same("only life is missing", heal, life);
    game.life = 250, game.now[1] = 49.5f;
    same("only the armour is missing", heal, [&] { value(1, 50.f); });
    game.vitals[1] = 0.f;
    same("the vest is off: the armour stays as it is", heal, nothing);
    game.vitals = {{0, -1.f}, {1, std::numeric_limits<float>::infinity()}, {2, std::numeric_limits<float>::max()}, {3, std::numeric_limits<float>::quiet_NaN()}}, game.now.clear();
    same("limits that cannot be one", heal, nothing);
    game = Game{};
    game.me = {};
    same("nobody there: nobody healed", heal, nothing);
}

void frame() {
    const auto always = [] { return Lines{"gravity", "falling", "rain", "spawns", "set down", "run me", "land", "crowds", "phone", "aim"}; };
    const auto usual = [&](std::size_t before, auto extra) {
        return [=] {
            const Lines l = always();
            for (std::size_t i = 0; i < l.size(); ++i) {
                if (i == before) extra();
                tell(l[i]);
            }
            if (before >= l.size()) extra();
        };
    };
    reset();
    same("a frame with everything off", [] { tickHeldFrame(kMe); }, usual(99, nothing));
    g_wish.clock.pace = 2;
    same("game speed is said every frame", [] { tickHeldFrame(kMe); }, usual(8, [] { MISC::SET_TIME_SCALE(0.5f); }));
    g_wish.clock.pace = 77;
    same("a game speed out of a damaged file is the last one", [] { tickHeldFrame(kMe); }, usual(8, [] { MISC::SET_TIME_SCALE(0.5f); }));
    reset();
    g_wish.car.push = 2;
    same("engine power without a vehicle: nothing", [] { tickHeldFrame(kMe); }, usual(99, nothing));
    game.car = kCar;
    same("engine power, with what Power control leaves of it", [] { tickHeldFrame(kMe); }, usual(99, [] { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(kCar, 2.5f); }));
    // The car may have values of its own (model_drive.inc): they count and the row does not, and without them it has the game's power again at once.
    g_wish.car.push = 0;
    vinco::modeldrive::g_now = {true, vinco::modeldrive::Values{{1, 1, 0, 0, 0}}};
    same("engine power kept for the model of this car", [] { tickHeldFrame(kMe); }, usual(99, [] { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(kCar, 1.f); }));
    vinco::modeldrive::g_now = {};
    same("... taken away while you sit in it", [] { tickHeldFrame(kMe); }, usual(99, [] { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(kCar, 1.f); }));
    same("... and said once", [] { tickHeldFrame(kMe); }, usual(99, nothing));
    g_wish.car.push = 2;
    same("the row once more", [] { tickHeldFrame(kMe); }, usual(99, [] { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(kCar, 2.5f); }));
    reset();
    // The power is switched off: the car it was on is looked for once, to give it its own power back (B25, 2026-12-26). In this game it
    // is not there any more, so nothing is set.
    same("engine power off: the car it was on is looked for once", [] { tickHeldFrame(kMe); }, usual(99, [] { ENTITY::DOES_ENTITY_EXIST(kCar); }));
    same("... and not again", [] { tickHeldFrame(kMe); }, usual(99, nothing));
    g_more.weaponMult = 1;
    same("the damage of a weapon", [] { tickHeldFrame(kMe); }, usual(99, [] { tell("damage"); }));
    g_labsEnabled = false;
    same("not while Labs is off", [] { tickHeldFrame(kMe); }, usual(99, nothing));
    g_labsEnabled = true, g_more.weaponMult = 0;
    reset();
    g_wish.you.throughWalls = true;
    const Lines flying = said([] { tickHeldFrame(kMe); });
    check("while you fly nothing puts you down", std::count(flying.begin(), flying.end(), "fly") == 1 && !std::count(flying.begin(), flying.end(), "land"), shown(flying));
}

// The pages: every keptRow("...") of the menu against the record, both ways.
void pages(const std::string& source) {
    std::ifstream in(source + "/menu/menu.cpp", std::ios::binary);
    std::stringstream all;
    all << in.rdbuf();
    const std::string text = all.str(), call = "keptRow(\"";
    check("menu/menu.cpp can be read", text.size() > 100000);
    std::map<std::string, int> rows;
    for (std::size_t at = 0; (at = text.find(call, at)) != std::string::npos;) {
        at += call.size();
        ++rows[text.substr(at, text.find('"', at) - at)];
    }
    for (const auto& [caption, times] : rows) check("the row " + caption + " is in the record, and has one page", kept::find(kKeptSwitches, std::string_view(caption)) && times == 1);
    for (const kept::Switch& s : kKeptSwitches) check(std::string("the switch ") + s.caption + " has a row", rows.count(s.caption));

    // the limit of the stars: worked out in one place, also when a part of the release test gives it back
    check("Allow six stars says what is tried here", text.find("onOff(\"Allow six stars\", &g_wish.law.sixStars, sixStarsTurned)") != std::string::npos);
    check("menu.cpp sets no limit of its own", text.find("SET_MAX_WANTED_LEVEL") == std::string::npos);
    int files = 0;
    std::string own;
    for (const auto& f : std::filesystem::directory_iterator(source + "/menu")) {
        if (f.path().extension() != ".inc") continue;
        std::ifstream part(f.path(), std::ios::binary);
        for (std::string line; std::getline(part, line);)
            if (const std::size_t at = line.find("SET_MAX_WANTED_LEVEL("); at != std::string::npos && line.substr(at, line.find(')', at) - at).find('?') != std::string::npos) own += f.path().filename().string() + " ";
        ++files;
    }
    check("no part works the limit out by itself", files > 50 && own.empty(), own + "(" + std::to_string(files) + " files)");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("usage: keptswitchestest <source folder>"), 2;
    VincoHook table = vtest::makeHook();
    table.callNative = native;
    vinco::hook = &table;
    learn("jumping", [] { PED::IS_PED_JUMPING(kMe); });
    learn("in air", [] { ENTITY::IS_ENTITY_IN_AIR(kMe); });
    learn("shooting", [] { PED::IS_PED_SHOOTING(kMe); });
    learn("is a person", [] { ENTITY::IS_ENTITY_A_PED(kMe); });
    learn("top stars", [] { PLAYER::GET_MAX_WANTED_LEVEL(); });
    learn("stars", [] { PLAYER::GET_PLAYER_WANTED_LEVEL(kMe); });
    learn("hours", [] { CLOCK::GET_CLOCK_HOURS(); });
    learn("minutes", [] { CLOCK::GET_CLOCK_MINUTES(); });
    g_learning = true, PLAYER::SET_MAX_WANTED_LEVEL(5), g_learning = false, g_limitsStars = g_lastId;
    g_learning = true, ENTITY::DOES_ENTITY_EXIST(kMe), g_learning = false, g_exists = g_lastId;
    learn("most life", [] { ENTITY::GET_ENTITY_MAX_HEALTH(kMe, FALSE); });
    learn("most of a value", [] { PED::VI_GET_PED_VITAL_MAX(kMe, 0); });
    learn("life", [] { ENTITY::GET_ENTITY_HEALTH(kMe); });
    learn("a value", [] { PED::VI_GET_PED_VITAL(kMe, 0); });
    learn("forward", [] { ENTITY::GET_ENTITY_FORWARD_VECTOR(kMe); });
    learn("place", [] { ENTITY::GET_ENTITY_COORDS(kMe, FALSE); });
    learn("ahead", [] { ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(kMe, vec(0.f, 0.f, 0.f)); });
    theRecord();
    eachOne();
    sameTime();
    nobody();
    stars();
    starLimits();
    together();
    elsewhere();
    leaps();
    shots();
    healing();
    frame();
    pages(argv[1]);
    return vtest::finish("keptswitchestest");
}
