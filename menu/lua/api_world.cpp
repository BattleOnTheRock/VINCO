// People, things, places, money and the player's state (SPEC 1.9). The cells of the natives called here are in SPEC 3.7: Lua has no
// addresses, so these functions hand them over; every place the game writes to is zeroed first and lies on a 16-byte border.
#include "inside.h"

#include "../speech.h"
#include "../street_names.h"

#include <cmath>
#include <cstring>
#include <windows.h>

namespace lh {
namespace {

// ---- money and things ---------------------------------------------------------------------------------------------------------
// While a mod is under test its purse and bag stand in the place of the player's: no money moves.
int giveMoney(lua_State* L, int64_t dollars) { return dollars < 0 ? giveNil(L) : (lua_pushinteger(L, dollars), 1); }  // below 0: not known now
int vhCash(lua_State* L) {
    Game& game = gameFor(L);
    const Tap* const tap = purse(L);
    return giveMoney(L, tap ? tap->wallet : game.cash());
}
int vhBank(lua_State* L) {
    Game& game = gameFor(L);
    const Tap* const tap = purse(L);
    return giveMoney(L, tap ? tap->bank : game.bank());
}
int giveOutcome(lua_State* L, bool ok, const std::string& why) { return giveValue(L, ok), giveValue(L, why), 2; }
int vhCashAdd(lua_State* L) {
    const lua_Integer amount = intArg(L, 1, 1, 5000);
    Game& game = gameFor(L);
    Tap* const tap = purse(L);
    std::string why;
    const bool ok = tap ? tap->move(tap->wallet, amount, "wallet", &why) : game.cashAdd(amount, &why);
    return giveOutcome(L, ok, why);
}
int vhCashTake(lua_State* L) {  // a price paid from the wallet
    const lua_Integer amount = intArg(L, 1, 1, 20000);
    Game& game = gameFor(L);
    Tap* const tap = purse(L);
    std::string why;
    const bool ok = tap ? tap->move(tap->wallet, -amount, "wallet", &why) : game.cashTake(amount, &why);
    return giveOutcome(L, ok, why);
}
int bankMove(lua_State* L, int sign) {  // the account, through the game's own transaction
    const lua_Integer amount = sign * intArg(L, 1, 1, 2000000);
    Game& game = gameFor(L);
    Tap* const tap = purse(L);
    std::string why;
    const bool ok = tap ? tap->move(tap->bank, amount, "bank", &why) : game.bankMove(amount, &why);
    return giveOutcome(L, ok, why);
}
int vhBankAdd(lua_State* L) { return bankMove(L, 1); }
int vhBankTake(lua_State* L) { return bankMove(L, -1); }
int itemMove(lua_State* L, int sign) {  // things in the player's bag
    const lua_Integer hash = intArg(L, 1);
    if (hash < 1 || hash > 0xFFFFFFFFll) return badArg(L, 1, "the hash of an item");
    const uint32_t item = static_cast<uint32_t>(hash);
    const int count = static_cast<int>(intOr(L, 2, 1, 1, 10));
    Game& game = gameFor(L);
    std::string why;
    bool ok = true;
    if (Tap* tap = purse(L)) tap->bag[item] += sign * count, tap->line("bag", (sign < 0 ? "-" : "+") + std::to_string(count) + " of item " + std::to_string(item));
    else ok = game.itemMove(item, sign * count, &why);
    return giveOutcome(L, ok, why);
}
int vhGiveItem(lua_State* L) { return itemMove(L, 1); }
int vhTakeItem(lua_State* L) { return itemMove(L, -1); }

// ---- the player's state -------------------------------------------------------------------------------------------------------
int vhMission(lua_State* L) {
    const int runs = gameFor(L).mission();
    return runs < 0 ? giveNil(L) : (lua_pushboolean(L, runs), 1);
}
int vhScene(lua_State* L) {  // vh.scene() -> the situation in one word, how you move
    std::string way;
    const std::string word = gameFor(L).scene(&way);
    if (word.empty()) return giveNil(L);
    return giveValue(L, word), giveValue(L, way), 2;
}
int vhUnits(lua_State* L) {  // the units the menu shows (Widget units, by default like the game)
    return giveValue(L, gameFor(L).imperialUnits() ? "imperial" : "metric"), 1;
}
int vhSpeedometerCruise(lua_State* L) {  // the speedometer's cruise control owns NUM 9 / NUM + / NUM -
    return giveValue(L, gameFor(L).speedometerCruise()), 1;
}

// ---- things the mod made ------------------------------------------------------------------------------------------------------
bool takeSpawned(Mod& mod, const Entity& e) {  // out of the list of what it spawned; false: it is none of these
    const auto it = std::find_if(mod.spawned.begin(), mod.spawned.end(), [&e](const Entity& one) { return one.a == e.a && one.b == e.b; });
    if (it == mod.spawned.end()) return false;
    return mod.spawned.erase(it), true;
}
int vhDelete(lua_State* L) {
    const Entity e = entityArg(L, 1);
    gameFor(L);
    if (!takeSpawned(modIn(L), e)) return lua_pushboolean(L, 0), 1;
    alignas(16) Entity copy[2] = {e, {}};
    const uint64_t cells[1] = {reinterpret_cast<uintptr_t>(&copy[0])};
    uint64_t ret[4];
    return lua_pushboolean(L, callWith(L, 0x42E65B68B32C7387ull, cells, 1, ret)), 1;  // DELETE_ENTITY, as the menu calls it
}
// The mod is done with something it spawned. The menu deletes it once the player is away or does not see it, also after the mod was
// switched off; a car the player sits in is theirs from then on.
int vhRelease(lua_State* L) {
    const Entity e = entityArg(L, 1);
    Game& game = gameFor(L);
    return lua_pushboolean(L, takeSpawned(modIn(L), e) && game.release(e)), 1;
}
int vhThrow(lua_State* L) {
    const Entity e = entityArg(L, 1);
    Vector3 v{};
    v.x = static_cast<float>(numArg(L, 2)), v.y = static_cast<float>(numArg(L, 3)), v.z = static_cast<float>(numArg(L, 4));
    if (!(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) <= 80.f)) return refuse(L, "at most 80 m/s");
    return lua_pushboolean(L, gameFor(L).throwEntity(e, v)), 1;
}

// ---- people -------------------------------------------------------------------------------------------------------------------
int vhStoryPerson(lua_State* L) {  // somebody of the game's story, a mission or an event: leave their talk to the game
    const Entity e = entityArg(L, 1);
    Game& game = gameFor(L);
    return lua_pushboolean(L, e.valid() && game.storyPerson(e)), 1;
}
int giveHash(lua_State* L, uint32_t hash) { return hash ? (lua_pushinteger(L, hash), 1) : giveNil(L); }
int vhWeapon(lua_State* L) {
    const Entity e = entityArg(L, 1);
    alignas(16) uint64_t out[4] = {};
    const uint64_t cells[5] = {e.a, e.b, reinterpret_cast<uintptr_t>(out), 0, 1};
    uint64_t ret[4];
    const bool armed = callWith(L, 0x465FE2ABC5781BB4ull, cells, 5, ret) && (ret[0] & 0xFF);
    return giveHash(L, armed ? static_cast<uint32_t>(out[0]) : 0);
}
int vhHitBone(lua_State* L) {
    const Entity e = entityArg(L, 1);
    alignas(16) uint64_t out[4] = {};
    const uint64_t cells[3] = {e.a, e.b, reinterpret_cast<uintptr_t>(out)};
    uint64_t ret[4];
    const bool done = callWith(L, 0x42615B6328A69F09ull, cells, 3, ret);
    return giveHash(L, done ? static_cast<uint32_t>(out[0]) : 0);
}
int vhWears(lua_State* L) {
    const Entity who = entityArg(L, 1);
    std::vector<uint32_t> pieces;
    if (!gameFor(L).wears(who, &pieces)) return giveNil(L);
    return giveList(L, pieces, [](lua_State* to, uint32_t piece) { giveValue(to, piece); });
}
int vhOutfit(lua_State* L) {
    const Entity who = entityArg(L, 1);
    Game::Outfit worn;
    if (!gameFor(L).outfit(who, &worn)) return giveNil(L);
    lua_createtable(L, 0, 6);
    giveField(L, "pieces", worn.pieces), giveField(L, "known", worn.known), giveField(L, "warm", worn.warm);
    giveField(L, "jacket", worn.jacket), giveField(L, "mask", worn.mask);
    if (!worn.uniform.empty()) giveField(L, "uniform", worn.uniform);
    return 1;
}

// ---- who and what is near -----------------------------------------------------------------------------------------------------
int vhAimedEntity(lua_State* L) {
    const uint32_t within = static_cast<uint32_t>(intOr(L, 1, 0, 0, 60000));  // ms
    Entity e{};
    if (!gameFor(L).aimTarget(within, &e)) return giveNil(L);
    return giveEntity(L, e), 1;
}
using AskNear = bool (Game::*)(float, int, std::vector<Entity>*);
int nearby(lua_State* L, AskNear ask, int usual, int most) {
    const double radius = numOr(L, 1, 60.0);
    if (!(radius > 0.0 && radius <= 120.0)) return badArg(L, 1, "a radius above 0, up to 120 m");
    const int count = static_cast<int>(intOr(L, 2, usual, 1, most));
    std::vector<Entity> found;
    if (!(gameFor(L).*ask)(static_cast<float>(radius), count, &found)) found.clear();
    return giveList(L, found, giveEntity);
}
int vhNearbyPeople(lua_State* L) { return nearby(L, &Game::nearbyPeople, 24, 48); }
int vhNearbyVehicles(lua_State* L) { return nearby(L, &Game::nearbyVehicles, 16, 32); }

int vhDoorsNear(lua_State* L) {  // the doors that stand in the world now, from the game's own list
    Vector3 at{};
    at.x = static_cast<float>(numArg(L, 1)), at.y = static_cast<float>(numArg(L, 2)), at.z = static_cast<float>(numArg(L, 3));
    const double radius = numOr(L, 4, 45.0);
    if (!(radius > 0.0 && radius <= 100.0)) return badArg(L, 4, "a radius above 0, up to 100 m");
    std::vector<vhdoors::Door> found;
    if (!gameFor(L).doorsNear(at, static_cast<float>(radius), &found)) return giveNil(L);
    return giveList(L, found, [](lua_State* to, const vhdoors::Door& d) {
        lua_createtable(to, 0, 8);
        giveField(to, "id", d.id), giveField(to, "x", d.x), giveField(to, "y", d.y), giveField(to, "z", d.z);
        giveField(to, "far", d.away), giveField(to, "open", d.open), giveField(to, "locked", d.locked()), giveField(to, "lockable", d.lockable());
    });
}
int vhDoorLock(lua_State* L) {  // only a door vh.doors_near has told of; nil, false and nothing open it (SPEC 1.1)
    const uint64_t id = static_cast<uint64_t>(intArg(L, 1));
    std::string why;
    const bool ok = gameFor(L).doorLock(id, lua_toboolean(L, 2) != 0, &why);
    return giveOutcome(L, ok, why);
}

// ---- roads --------------------------------------------------------------------------------------------------------------------
int vhRoadNear(lua_State* L) {  // the nearest point of a road and its direction in degrees, 0 to 360
    const Vector3 at = vectorArg(L, 1);
    gameFor(L);
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z) || (at.x == 0.f && at.y == 0.f)) return giveNil(L);  // no place at all
    alignas(16) float node[8] = {}, heading[8] = {};  // the game writes into both
    static_assert(sizeof(Vector3) == 16, "a vector is two cells");
    uint64_t cells[7] = {}, ret[4];
    memcpy(cells, &at, sizeof at);
    cells[2] = reinterpret_cast<uintptr_t>(node), cells[3] = reinterpret_cast<uintptr_t>(heading), cells[4] = 1;
    const float radius = 3.f;
    memcpy(&cells[5], &radius, sizeof radius);
    const bool found = callWith(L, 0x34DBCCABDC3002B3ull, cells, 7, ret) && (ret[0] & 0xFF);
    if (!found || !std::isfinite(node[0]) || !std::isfinite(node[1]) || !std::isfinite(node[2]) || (node[0] == 0.f && node[1] == 0.f)) return giveNil(L);
    Vector3 road{};
    road.x = node[0], road.y = node[1], road.z = node[2];
    giveVector(L, road);
    double degrees = std::isfinite(heading[0]) ? std::fmod(heading[0] * 57.29577951308232, 360.0) : 0.0;  // the game counts in radians
    if (degrees < 0.0) degrees += 360.0;
    return giveValue(L, degrees), 2;
}
int vhStreet(lua_State* L) {  // the names of road, crossing, area and region, nil for what there is none of (street_names.h)
    const Vector3 at = vectorArg(L, 1);
    Game& game = gameFor(L);
    alignas(16) uint64_t road[4] = {}, crossing[4] = {};  // the game writes 32 bits into each
    uint64_t cells[4] = {}, ret[4];
    memcpy(cells, &at, sizeof at);
    cells[2] = reinterpret_cast<uintptr_t>(road), cells[3] = reinterpret_cast<uintptr_t>(crossing);
    const bool somewhere = std::isfinite(at.x) && std::isfinite(at.y) && std::isfinite(at.z);
    if (!somewhere || !callWith(L, vhstreet::kNative, cells, 4, ret)) road[0] = crossing[0] = 0;
    const vhstreet::Answer a = vhstreet::answer(static_cast<uint32_t>(road[0]), static_cast<uint32_t>(crossing[0]));
    const int place = vhstreet::placeAt(at.x, at.y);
    if (vhstreet::newUnknown(a.unknown)) {
        char b[140];
        snprintf(b, sizeof(b), "street names: no name for the code 0x%08X at %.1f %.1f %.1f", a.unknown, at.x, at.y, at.z);
        game.log(b);
    }
    for (const char* name : {a.street, a.crossing, vhstreet::placeName(place), vhstreet::regionName(place)}) giveValue(L, name);
    return 4;
}
int vhGpsRoute(lua_State* L) {  // the way to the player's waypoint, nearest point first; nil without one
    const double ahead = numOr(L, 1, 120.0), step = numOr(L, 2, 8.0);
    Game& game = gameFor(L);
    std::vector<RoutePoint> way;
    if (!(ahead > 0.0) || !(step >= 1.0)) return giveNil(L);
    if (!game.gpsRoute(static_cast<float>(std::min(ahead, 500.0)), static_cast<float>(std::min(step, 500.0)), &way)) return giveNil(L);
    return giveList(L, way, [](lua_State* to, const RoutePoint& p) {
        lua_createtable(to, 0, 6);
        giveField(to, "x", p.x), giveField(to, "y", p.y), giveField(to, "z", p.z), giveField(to, "h", p.heading), giveField(to, "d", p.dist);
        if (p.turn >= 0) giveField(to, "turn", p.turn);
    });
}

// ---- voices -------------------------------------------------------------------------------------------------------------------
// A person says one of the game's own lines (speech.h): its short name, the game's name of a line ("generic_greet") or its number. A
// voice without that line stays silent; vh.speaking tells. At most eight requests a second over all mods.
int refused(lua_State* L, const char* why) { return giveValue(L, false), giveValue(L, why), 2; }
int vhSay(lua_State* L) {
    const Entity e = entityArg(L, 1);
    uint32_t line = 0;
    if (lua_type(L, 2) == LUA_TNUMBER) {
        line = static_cast<uint32_t>(intArg(L, 2));
    } else {
        const std::string name = textArg(L, 2);
        line = vhspeech::find(name);
        if (!line) return refuse(L, "\"%s\" is not a line (vh.lines() lists them), nor the game's name of one, like generic_greet", cutText(name, 64).c_str());
    }
    const lua_Integer take = intOr(L, 3, -1);
    if (take != -1 && (take < 1 || take > 99)) return badArg(L, 3, "a take from 1 to 99, or -1 for any");
    gameFor(L);
    if (!e.valid() || !line) return refused(L, "nobody, or no line");
    static uint64_t asked[8] = {};
    static int slot = 0;
    const uint64_t now = GetTickCount64();
    if (asked[slot] && now - asked[slot] < 1000) return refused(L, "too many lines at once");
    asked[slot] = now, slot = (slot + 1) % 8;
    const uint64_t cells[3] = {e.a, e.b, reinterpret_cast<uintptr_t>(vhspeech::request(line, static_cast<int>(take)))};
    uint64_t ret[4];
    if (callWith(L, 0xD72BDB9D71FB0122ull, cells, 3, ret) && (ret[0] & 0xFF)) return lua_pushboolean(L, 1), 1;
    return refused(L, "the game refused it");
}
int giveLine(lua_State* L, uint32_t line) { return giveValue(L, line), giveValue(L, vhspeech::nameOf(line)), 2; }  // its number, and its name when we know it
int vhSpeaking(lua_State* L) {
    const Entity e = entityArg(L, 1);
    gameFor(L);
    if (!e.valid()) return lua_pushboolean(L, 0), 1;
    const uint64_t cells[2] = {e.a, e.b};
    uint64_t ret[4];
    if (callWith(L, 0x56C92433B5671DD7ull, cells, 2, ret)) {  // the line that plays now, 0: silent
        const uint32_t line = static_cast<uint32_t>(ret[0]);
        lua_pushboolean(L, line != 0);
        return line ? 1 + giveLine(L, line) : 1;
    }
    return lua_pushboolean(L, callWith(L, 0xA05C61368D6F8DCAull, cells, 2, ret) && (ret[0] & 0xFF)), 1;  // IS_ANY_SPEECH_PLAYING
}
int vhLastLine(lua_State* L) {
    const Entity e = entityArg(L, 1);
    gameFor(L);
    const uint64_t cells[2] = {e.a, e.b};
    uint64_t ret[4];
    if (!e.valid() || !callWith(L, 0x897996699400483Dull, cells, 2, ret) || !static_cast<uint32_t>(ret[0])) return giveNil(L);
    return giveLine(L, static_cast<uint32_t>(ret[0]));
}
int vhHush(lua_State* L) {  // ends the street line somebody says now; not a line of the story
    const Entity e = entityArg(L, 1);
    gameFor(L);
    const uint64_t cells[3] = {e.a, e.b, 0};
    uint64_t ret[4];
    return lua_pushboolean(L, e.valid() && callWith(L, 0x90F124F047413F35ull, cells, 3, ret) && (ret[0] & 0xFF)), 1;  // STOP_CURRENT_PLAYING_AMBIENT_SPEECH
}
int vhLines(lua_State* L) {  // the short names vh.say knows
    return giveList(L, vhspeech::kLines, [](lua_State* to, const vhspeech::Line& l) {
        lua_createtable(to, 0, 4);
        giveField(to, "say", l.say), giveField(to, "name", l.context), giveField(to, "number", vhspeech::half(l.context)), giveField(to, "heard", l.heard);
    });
}

const ApiEntry entries[] = {
    {"delete", vhDelete, "spawn", "entity", "bool"},
    {"release", vhRelease, "spawn", "entity", "bool"},
    {"throw", vhThrow, "natives", "entity, vx, vy, vz", "bool"},
    {"aimed_entity", vhAimedEntity, nullptr, "[within = 0]", "entity or nil"},
    {"nearby_people", vhNearbyPeople, nullptr, "[radius = 60], [max = 24]", "list of entities"},
    {"nearby_vehicles", vhNearbyVehicles, nullptr, "[radius = 60], [max = 16]", "list of entities"},
    {"road_near", vhRoadNear, "natives", "vector", "vector, heading; or nil"},
    {"street", vhStreet, nullptr, "vector", "road, crossing, area, region"},
    {"gps_route", vhGpsRoute, nullptr, "[ahead = 120], [step = 8]", "list or nil"},
    {"doors_near", vhDoorsNear, nullptr, "x, y, z, [radius = 45]", "list or nil"},
    {"door_lock", vhDoorLock, "natives", "id, bool", "ok, message"},
    {"weapon", vhWeapon, "natives", "ped", "hash or nil"},
    {"hit_bone", vhHitBone, nullptr, "ped", "hash or nil"},
    {"wears", vhWears, "natives", "ped", "list of hashes or nil"},
    {"outfit", vhOutfit, "natives", "ped", "{pieces, known, warm, jacket, mask, uniform} or nil"},
    {"story_person", vhStoryPerson, nullptr, "ped", "bool"},
    {"say", vhSay, "natives", "ped, line, [take = -1]", "true; or false, why"},
    {"speaking", vhSpeaking, "natives", "ped", "false; or true, number, name or nil"},
    {"last_line", vhLastLine, "natives", "ped", "number, name or nil; or nil"},
    {"hush", vhHush, "natives", "ped", "bool"},
    {"lines", vhLines, nullptr, "", "list of {say, name, number, heard}"},
    {"cash", vhCash, nullptr, "", "dollars or nil"},
    {"bank", vhBank, nullptr, "", "dollars or nil"},
    {"cash_add", vhCashAdd, "cash", "amount", "ok, message"},
    {"cash_take", vhCashTake, "cash", "amount", "ok, message"},
    {"bank_add", vhBankAdd, "cash", "amount", "ok, message"},
    {"bank_take", vhBankTake, "cash", "amount", "ok, message"},
    {"give_item", vhGiveItem, "cash", "hash, [count = 1]", "ok, message"},
    {"take_item", vhTakeItem, "cash", "hash, [count = 1]", "ok, message"},
    {"mission", vhMission, nullptr, "", "bool or nil"},
    {"units", vhUnits, nullptr, "", "\"imperial\" or \"metric\""},
    {"scene", vhScene, nullptr, "", "text, text; or nil"},
    {"speedometer_cruise", vhSpeedometerCruise, nullptr, "", "bool"},
};

}  // namespace

ApiChapter worldApi() { return {"The world, people, money", entries, std::size(entries)}; }

}  // namespace lh
