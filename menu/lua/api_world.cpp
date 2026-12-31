// People, things, places, money and the player's state (SPEC 1.9). The cells of the natives called here are in SPEC 3.7: Lua has no
// addresses, so these functions hand them over; every place the game writes to is zeroed first and lies on a 16-byte border.
#include "inside.h"

#include "../speech.h"
#include "../street_names.h"

#include <algorithm>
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
    const Tap* const tap = pretended(L);
    return giveMoney(L, tap ? tap->wallet : game.cash());
}
int vhBank(lua_State* L) {
    Game& game = gameFor(L);
    const Tap* const tap = pretended(L);
    return giveMoney(L, tap ? tap->bank : game.bank());
}
int giveOutcome(lua_State* L, bool ok, const std::string& why) { return giveValue(L, ok), giveValue(L, why), 2; }
// The amount, then what for: both go into the account book of all mods (account.cpp).
int vhCashAdd(lua_State* L) { return bookMoney(L, false, intArg(L, 1, 1, 5000)); }
int vhCashTake(lua_State* L) { return bookMoney(L, false, -intArg(L, 1, 1, 20000)); }     // a price paid from the wallet
int vhBankAdd(lua_State* L) { return bookMoney(L, true, intArg(L, 1, 1, 2000000)); }      // the account, through the game's own transaction
int vhBankTake(lua_State* L) { return bookMoney(L, true, -intArg(L, 1, 1, 2000000)); }
int itemMove(lua_State* L, int sign) {  // things in the player's bag
    const lua_Integer hash = intArg(L, 1);
    if (hash < 1 || hash > 0xFFFFFFFFll) return badArg(L, 1, "the hash of an item");
    const uint32_t item = static_cast<uint32_t>(hash);
    const int count = static_cast<int>(intOr(L, 2, 1, 1, 10));
    Game& game = gameFor(L);
    std::string why;
    bool ok = true;
    if (Tap* tap = pretended(L)) tap->bag[item] += sign * count, tap->line("bag", (sign < 0 ? "-" : "+") + std::to_string(count) + " of item " + std::to_string(item));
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

// ---- things the mod made, and people and things of the street it took over -----------------------------------------------------
bool listed(const std::vector<Entity>& list, const Entity& e) {
    return std::any_of(list.begin(), list.end(), [&e](const Entity& one) { return one.a == e.a && one.b == e.b; });
}
bool takeFrom(std::vector<Entity>& list, const Entity& e) {  // out of one of a mod's lists; false: it is not in it
    const auto it = std::find_if(list.begin(), list.end(), [&e](const Entity& one) { return one.a == e.a && one.b == e.b; });
    if (it == list.end()) return false;
    return list.erase(it), true;
}
void keepLast(std::vector<Entity>& list, const Entity& e) {  // the last of them: a thing that falls out of this list can only not be taken back any more
    if (list.size() >= kSpawnedKept) list.erase(list.begin());
    list.push_back(e);
}
int vhDelete(lua_State* L) {
    const Entity e = entityArg(L, 1);
    gameFor(L);
    if (!takeFrom(modIn(L).spawned, e)) return lua_pushboolean(L, 0), 1;
    alignas(16) Entity copy[2] = {e, {}};
    const uint64_t cells[1] = {reinterpret_cast<uintptr_t>(&copy[0])};
    uint64_t ret[4];
    return lua_pushboolean(L, callWith(L, 0x42E65B68B32C7387ull, cells, 1, ret)), 1;  // DELETE_ENTITY, as the menu calls it
}
// The mod is done with something. What it spawned: the menu deletes it once the player is away or does not see it, also after the mod
// was switched off; a car the player sits in is theirs from then on. What it adopted: the game's own again, and never deleted by us.
// A no comes with its reason: "not yours" (it neither made nor adopted it, or has released it already), "gone".
int vhRelease(lua_State* L) {
    const Entity e = entityArg(L, 1);
    Game& game = gameFor(L);
    Mod& mod = modIn(L);
    if (takeFrom(mod.adopted, e)) return game.giveBack(e, false) ? (lua_pushboolean(L, 1), 1) : refused(L, "gone");
    if (!takeFrom(mod.spawned, e)) return refused(L, "not yours");
    if (!game.release(e)) return refused(L, "gone");
    return keepLast(mod.released, e), lua_pushboolean(L, 1), 1;
}
// What this mod released and what still waits is its own again: vh.delete and vh.release take it once more. No mod takes back what
// another one released.
int vhTakeBack(lua_State* L) {
    const Entity e = entityArg(L, 1);
    Game& game = gameFor(L);
    Mod& mod = modIn(L);
    if (!takeFrom(mod.released, e)) return refused(L, "not yours");
    if (!game.takeBack(e)) return refused(L, "gone");
    return mod.spawned.push_back(e), lua_pushboolean(L, 1), 1;  // never forgotten: what the mod made is the host's to give back at its end
}
// Somebody or something of the street that no mod made is this mod's for a while: the game does not tidy it away. Never you, anybody of
// the story or of a mission, or what another mod holds. vh.release gives it back; the host does when the mod ends, in whatever way.
// It answers at once. A no comes with its reason: "gone", "you", "story", "mission", "taken" (another mod has it), "full".
int vhAdopt(lua_State* L) {
    const Entity e = entityArg(L, 1);
    const std::string why = adoptFor(L, e);
    return why.empty() ? (lua_pushboolean(L, 1), 1) : refused(L, why.c_str());
}
// A no comes with its reason when the game's side knows one: "gone", "yours", "story", "guard", "seated", "animal", "dead", "far"
// (they only run away), "busy".
int vhThrow(lua_State* L) {
    const Entity e = entityArg(L, 1);
    Vector3 v{};
    v.x = static_cast<float>(numArg(L, 2)), v.y = static_cast<float>(numArg(L, 3)), v.z = static_cast<float>(numArg(L, 4));
    if (!(std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z) <= 80.f)) return refuse(L, "at most 80 m/s");
    Game& game = gameFor(L);
    if (game.throwEntity(e, v)) return lua_pushboolean(L, 1), 1;
    const std::string why = game.notThrown(e);
    return why.empty() ? (lua_pushboolean(L, 0), 1) : refused(L, why.c_str());
}

// ---- people -------------------------------------------------------------------------------------------------------------------
int vhStoryPerson(lua_State* L) {  // somebody of the game's story, a mission or an event: leave their talk to the game
    const Entity e = entityArg(L, 1);
    Game& game = gameFor(L);
    const bool held = e.valid() && game.storyPerson(e);
    lua_pushboolean(L, held);
    if (!held) return 1;
    if (!game.byMod(e)) return game.gameWants(e) ? (lua_pushliteral(L, "now"), 2) : 1;  // let go of them without ending what they do (2026-12-28)
    return lua_pushliteral(L, "mod"), 2;  // the game holds a mod's people the same way: here a mod can tell them apart (2026-12-26)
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

int vhWearUniform(lua_State* L) {  // the player's own clothes: under test nobody is dressed
    const std::string job = lua_isnoneornil(L, 1) ? std::string("police") : textArg(L, 1);
    static constexpr const char* kJobs[] = {"police", "tactical", "military", "fire", "ranger", "guard"};
    if (std::none_of(std::begin(kJobs), std::end(kJobs), [&](const char* j) { return job == j; })) return badArg(L, 1, "police, tactical, military, fire, ranger or guard");
    Game& game = gameFor(L);
    std::string why;
    bool ok = true;
    if (Tap* tap = pretended(L)) tap->line("wear", job);
    else if ((ok = game.wearUniform(job, &why))) game.uniformFor(modIn(L).folder);
    return giveOutcome(L, ok, why);
}
int vhWearOwn(lua_State* L) {
    Game& game = gameFor(L);
    std::string why;
    bool ok = true;
    if (Tap* tap = pretended(L)) tap->line("wear", "own");
    else ok = game.wearOwn(&why);
    return giveOutcome(L, ok, why);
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
        lua_createtable(to, 0, 9);
        giveField(to, "id", d.id), giveField(to, "x", d.x), giveField(to, "y", d.y), giveField(to, "z", d.z);
        giveField(to, "far", d.away), giveField(to, "open", d.open), giveField(to, "locked", d.locked()), giveField(to, "lockable", d.lockable()), giveField(to, "fixed", d.fixed());
    });
}
int vhDoorLock(lua_State* L) {  // only a door vh.doors_near has told of; nil, false and nothing open it (SPEC 1.1)
    const uint64_t id = static_cast<uint64_t>(intArg(L, 1));
    std::string why;
    const bool ok = gameFor(L).doorLock(id, lua_toboolean(L, 2) != 0, lua_toboolean(L, 3) != 0, &why);
    return giveOutcome(L, ok, why);
}

int vhPlacesNear(lua_State* L) {  // shops, flats, halls: what the story says about them, from the game's own list
    Vector3 at{};
    at.x = static_cast<float>(numArg(L, 1)), at.y = static_cast<float>(numArg(L, 2)), at.z = static_cast<float>(numArg(L, 3));
    const double radius = numOr(L, 4, 60.0);
    if (!(radius > 0.0 && radius <= 300.0)) return badArg(L, 4, "a radius above 0, up to 300 m");
    std::vector<vhplaces::Place> found;
    if (!gameFor(L).placesNear(at, static_cast<float>(radius), &found)) return giveNil(L);
    return giveList(L, found, [](lua_State* to, const vhplaces::Place& p) {
        lua_createtable(to, 0, 8);
        giveField(to, "id", static_cast<uint64_t>(p.id)), giveField(to, "x", p.x), giveField(to, "y", p.y), giveField(to, "z", p.z);
        giveField(to, "far", p.away), giveField(to, "shut", p.shut()), giveField(to, "hidden", p.hidden()), giveField(to, "known", p.known());
    });
}
int vhPlaceOpen(lua_State* L) {  // only a place vh.places_near has told of
    const uint64_t id = static_cast<uint64_t>(intArg(L, 1));
    std::string why;
    const bool ok = id <= 0xFFFFFFFFull ? gameFor(L).placeOpen(static_cast<uint32_t>(id), lua_toboolean(L, 2) != 0, &why) : (why = "no place from the list", false);
    return giveOutcome(L, ok, why);
}

// ---- vehicles -----------------------------------------------------------------------------------------------------------------
int vhHazardLights(lua_State* L) {  // they go off when the mod is off; the answer says which way this car has them
    const Entity car = entityArg(L, 1);
    std::string why;
    const bool ok = gameFor(L).hazards(car, lua_isnoneornil(L, 2) || lua_toboolean(L, 2), modIn(L).folder, &why);
    return giveOutcome(L, ok, why);
}
int vhHorn(lua_State* L) {  // it ends by itself, two seconds later at most
    const Entity car = entityArg(L, 1);
    const std::string how = lua_isnoneornil(L, 2) ? std::string("short") : textArg(L, 2);
    const int way = how == "short" ? 0 : how == "twice" ? 1 : how == "long" ? 2 : -1;
    if (way < 0) return badArg(L, 2, "short, twice or long");
    std::string why;
    const bool ok = gameFor(L).horn(car, way, modIn(L).folder, &why);
    return giveOutcome(L, ok, why);
}
int vhCarMine(lua_State* L) {  // this vehicle is that car of the mod: for its picture
    const Entity car = entityArg(L, 1);
    const std::string id = textArg(L, 2);
    std::string why;
    const bool ok = gameFor(L).carMine(car, modIn(L).folder, id, &why);
    return giveOutcome(L, ok, why);
}
// vh.paint_colour(part) -> 0xRRGGBB; or nil: the colour behind the number of a paint, which stands in a place such as paint1_colour of any
// vehicle. Only reads; the menu's workshop asks the same way (wsPaintOf). The game writes three whole numbers.
int vhPaintColour(lua_State* L) {
    const lua_Integer part = intArg(L, 1);
    if (part < 1 || part > 0xFFFFFFFFll) return badArg(L, 1, "the number of a part");
    alignas(16) uint64_t out[3][2] = {};
    const uint64_t cells[4] = {static_cast<uint64_t>(part), reinterpret_cast<uintptr_t>(out[0]), reinterpret_cast<uintptr_t>(out[1]), reinterpret_cast<uintptr_t>(out[2])};
    uint64_t ret[4];
    if (!callWith(L, 0xCC9674C536710C5Cull, cells, 4, ret) || !(ret[0] & 0xFF)) return giveNil(L);  // no paint, or one without a colour
    return lua_pushinteger(L, static_cast<lua_Integer>((out[0][0] & 0xFF) << 16 | (out[1][0] & 0xFF) << 8 | (out[2][0] & 0xFF))), 1;
}
int vhCarPicture(lua_State* L) {
    const std::string word = gameFor(L).carPicture(modIn(L).folder, textArg(L, 1));
    if (word.empty()) return giveNil(L);
    return lua_pushlstring(L, word.data(), word.size()), 1;
}

// vh.face_picture(who [, "take" or "delete"]) -> "there", "none" or "busy"[, why]: the picture of Lucia or Jason for a card with a face. The
// mod sets the scene, the menu copies the piece round the head and keeps the file; the mod gets neither the picture nor its name.
int vhFacePicture(lua_State* L) {
    const std::string who = textArg(L, 1), what = lua_isnoneornil(L, 2) ? std::string() : textArg(L, 2);
    if (who != "lucia" && who != "jason") return badArg(L, 1, "lucia or jason");
    if (!what.empty() && what != "take" && what != "delete") return badArg(L, 2, "take or delete");
    std::string why;
    const std::string is = gameFor(L).facePicture(who, what == "take" ? Game::FaceDo::take : what == "delete" ? Game::FaceDo::remove : Game::FaceDo::look, &why);
    giveValue(L, is);
    if (why.empty()) return 1;
    return giveValue(L, why), 2;
}

// ---- what is in the way, and how large a thing is ---------------------------------------------------------------------------------
// vh.ray(from, to [, {ignore, what}]): "world", "things", "vehicles", some of them with a + between, or "all"
int vhRay(lua_State* L) {
    const Vector3 from = vectorArg(L, 1), to = vectorArg(L, 2);
    Entity ignore{};
    int what = -1;
    if (!lua_isnoneornil(L, 3)) {
        tableArg(L, 3);
        lua_getfield(L, 3, "ignore");
        ignore = entityArg(L, -1);
        lua_pop(L, 1);
        const std::string words = textField(L, 3, "what", 60, "all");
        if (words != "all") {
            what = 0;
            for (size_t at = 0; at <= words.size();) {
                const size_t end = std::min(words.find('+', at), words.size());
                const std::string word = words.substr(at, end - at);
                const int kind = word == "world" ? 1 : word == "vehicles" ? 2 : word == "things" ? 16 : 0;
                if (!kind) refuse(L, "what: \"all\", or \"world\", \"things\" and \"vehicles\" with a + between, not \"%s\"", words.c_str());
                what |= kind, at = end + 1;
            }
        }
    }
    Game::RayHit hit;
    for (const float f : {from.x, from.y, from.z, to.x, to.y, to.z}) if (!std::isfinite(f)) return giveNil(L);
    if (!gameFor(L).ray(from, to, ignore, what, &hit)) return giveNil(L);
    lua_createtable(L, 0, 8);
    giveField(L, "x", hit.at.x), giveField(L, "y", hit.at.y), giveField(L, "z", hit.at.z);
    giveField(L, "nx", hit.normal.x), giveField(L, "ny", hit.normal.y), giveField(L, "nz", hit.normal.z), giveField(L, "far", hit.distance);
    if (hit.thing.valid()) giveField(L, "entity", hit.thing);
    return 1;
}
int vhModelSize(lua_State* L) {  // vh.model_size(key) -> its lowest and its highest corner, from its own middle
    const auto key = static_cast<uint64_t>(intArg(L, 1));
    Vector3 low{}, high{};
    if (!key || !gameFor(L).modelSize(key, &low, &high)) return giveNil(L);
    return giveVector(L, low), giveVector(L, high), 2;
}
int vhWaterAt(lua_State* L) {  // vh.water_at(place) -> how high the water lies there
    const Vector3 at = vectorArg(L, 1);
    float height = 0.f;
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z) || !gameFor(L).waterAt(at, &height)) return giveNil(L);
    return lua_pushnumber(L, height), 1;
}

// ---- roads --------------------------------------------------------------------------------------------------------------------
bool roadAt(lua_State* L, const Vector3& at, Vector3& road, double& degrees) {  // what the game knows of roads close to this point
    alignas(16) float node[8] = {}, heading[8] = {};  // the game writes into both
    static_assert(sizeof(Vector3) == 16, "a vector is two cells");
    uint64_t cells[7] = {}, ret[4];
    memcpy(cells, &at, sizeof at);
    cells[2] = reinterpret_cast<uintptr_t>(node), cells[3] = reinterpret_cast<uintptr_t>(heading), cells[4] = 1;
    const float radius = 3.f;
    memcpy(&cells[5], &radius, sizeof radius);
    const bool found = callWith(L, 0x34DBCCABDC3002B3ull, cells, 7, ret) && (ret[0] & 0xFF);
    if (!found || !std::isfinite(node[0]) || !std::isfinite(node[1]) || !std::isfinite(node[2]) || (node[0] == 0.f && node[1] == 0.f)) return false;
    road.x = node[0], road.y = node[1], road.z = node[2];
    degrees = std::isfinite(heading[0]) ? std::fmod(heading[0] * 57.29577951308232, 360.0) : 0.0;  // the game counts in radians
    if (degrees < 0.0) degrees += 360.0;
    return true;
}
// The nearest point of a road and its direction in degrees, 0 to 360. The game itself only looks about 50 m far: from the middle of ten of
// twelve hospitals it found none, from 70 m beside them it did (measured on 2026-12-25). With a reach the menu looks round the point as well.
int vhRoadNear(lua_State* L) {
    const Vector3 at = vectorArg(L, 1);
    const double reach = std::min(luaL_optnumber(L, 2, 0.0), 200.0);
    gameFor(L);
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z) || (at.x == 0.f && at.y == 0.f)) return giveNil(L);  // no place at all
    Vector3 road{};
    double degrees = 0.0;
    const auto away = [&at](const Vector3& r) { return std::hypot(static_cast<double>(r.x) - at.x, static_cast<double>(r.y) - at.y); };
    bool found = roadAt(L, at, road, degrees);
    if (reach > 0.0 && found && away(road) > reach) found = false;
    for (const double ring : {60.0, 110.0}) {
        if (found || !(reach > 0.0) || ring > reach + 50.0) break;
        double best = reach;
        for (int i = 0; i < 8; ++i) {
            Vector3 from = at, one{};
            double way = 0.0;
            from.x += static_cast<float>(std::cos(i * 0.7853981633974483) * ring), from.y += static_cast<float>(std::sin(i * 0.7853981633974483) * ring);
            if (!roadAt(L, from, one, way) || away(one) > best) continue;
            best = away(one), road = one, degrees = way, found = true;
        }
    }
    if (!found) return giveNil(L);
    giveVector(L, road);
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
        lua_createtable(to, 0, 12);
        giveField(to, "x", p.x), giveField(to, "y", p.y), giveField(to, "z", p.z), giveField(to, "h", p.heading), giveField(to, "d", p.dist);
        if (p.turn >= 0) giveField(to, "turn", p.turn);
        giveField(to, "lx", p.laneX), giveField(to, "ly", p.laneY), giveField(to, "pitch", p.pitch), giveField(to, "id", p.id);
        if (p.toTurn >= 0.f) giveField(to, "to", p.toTurn);
        if (p.goal) giveField(to, "goal", true);
    });
}

// ---- voices -------------------------------------------------------------------------------------------------------------------
// A person says one of the game's own lines (speech.h): its short name, the game's name of a line ("generic_greet") or its number. A
// voice without that line says the nearest one in meaning, or nothing; vh.speaking tells. At most eight requests a second over all mods.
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
    for (int tries = 0; line && tries < 3; ++tries, line = vhspeech::instead(line)) {  // this voice may not have it: then the nearest line
        const uint64_t cells[3] = {e.a, e.b, reinterpret_cast<uintptr_t>(vhspeech::request(line, tries ? -1 : static_cast<int>(take)))};
        uint64_t ret[4];
        if (callWith(L, 0xD72BDB9D71FB0122ull, cells, 3, ret) && (ret[0] & 0xFF)) return lua_pushboolean(L, 1), 1;
    }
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
    {"release", vhRelease, "spawn", "entity", "true; or false, why"},
    {"take_back", vhTakeBack, "spawn", "entity", "true; or false, why"},
    {"adopt", vhAdopt, "natives", "entity", "true; or false, why"},
    {"throw", vhThrow, "natives", "entity, vx, vy, vz", "true; or false, why"},
    {"aimed_entity", vhAimedEntity, nullptr, "[within = 0]", "entity or nil"},
    {"nearby_people", vhNearbyPeople, nullptr, "[radius = 60], [max = 24]", "list of entities"},
    {"nearby_vehicles", vhNearbyVehicles, nullptr, "[radius = 60], [max = 16]", "list of entities"},
    {"ray", vhRay, "look", "from, to, [{ignore, what = \"all\"}]", "{x, y, z, nx, ny, nz, far, entity} or nil"},
    {"model_size", vhModelSize, "look", "key", "vector, vector; or nil"},
    {"water_at", vhWaterAt, "look", "vector", "height or nil"},
    {"road_near", vhRoadNear, "look", "vector, [reach]", "vector, heading; or nil"},
    {"street", vhStreet, nullptr, "vector", "road, crossing, area, region"},
    {"gps_route", vhGpsRoute, nullptr, "[ahead = 120], [step = 8]", "list or nil"},
    {"doors_near", vhDoorsNear, nullptr, "x, y, z, [radius = 45]", "list or nil"},
    {"door_lock", vhDoorLock, "natives", "id, bool, [any]", "ok, message"},
    {"places_near", vhPlacesNear, nullptr, "x, y, z, [radius = 60]", "list or nil"},
    {"place_open", vhPlaceOpen, "natives", "id, bool", "ok, message"},
    {"hazard_lights", vhHazardLights, "natives", "entity, [on = true]", "ok, message"},
    {"horn", vhHorn, "natives", "entity, [how = \"short\"]", "ok, message"},
    {"car_mine", vhCarMine, nullptr, "entity, text", "ok, message"},
    {"car_picture", vhCarPicture, nullptr, "text", "text or nil"},
    {"face_picture", vhFacePicture, "natives", "who, [what]", "text, why"},
    {"paint_colour", vhPaintColour, "look", "part id", "integer or nil"},
    {"weapon", vhWeapon, "look", "ped", "hash or nil"},
    {"hit_bone", vhHitBone, nullptr, "ped", "hash or nil"},
    {"wears", vhWears, "look", "ped", "list of hashes or nil"},
    {"outfit", vhOutfit, "look", "ped", "{pieces, known, warm, jacket, mask, uniform} or nil"},
    {"wear_uniform", vhWearUniform, "natives", "[job = \"police\"]", "ok, message"},
    {"wear_own", vhWearOwn, "natives", "", "ok, message"},
    {"story_person", vhStoryPerson, nullptr, "ped", "bool"},
    {"say", vhSay, "natives", "ped, line, [take = -1]", "true; or false, why"},
    {"speaking", vhSpeaking, "look", "ped", "false; or true, number, name or nil"},
    {"last_line", vhLastLine, "look", "ped", "number, name or nil; or nil"},
    {"hush", vhHush, "natives", "ped", "bool"},
    {"lines", vhLines, nullptr, "", "list of {say, name, number, heard}"},
    {"cash", vhCash, nullptr, "", "dollars or nil"},
    {"bank", vhBank, nullptr, "", "dollars or nil"},
    {"cash_add", vhCashAdd, "cash", "amount, [why]", "ok, message"},
    {"cash_take", vhCashTake, "cash", "amount, [why]", "ok, message"},
    {"bank_add", vhBankAdd, "cash", "amount, [why]", "ok, message"},
    {"bank_take", vhBankTake, "cash", "amount, [why]", "ok, message"},
    {"ledger", vhLedger, "cash", "[{since, to, from, pot, who, max}]", "list, sums"},
    {"ledger_note", vhLedgerNote, "cash", "\"tied\" or \"unexplained\", sum, [why]", "id or nil"},
    {"give_item", vhGiveItem, "bag", "hash, [count = 1]", "ok, message"},
    {"take_item", vhTakeItem, "bag", "hash, [count = 1]", "ok, message"},
    {"mission", vhMission, nullptr, "", "bool or nil"},
    {"units", vhUnits, nullptr, "", "\"imperial\" or \"metric\""},
    {"scene", vhScene, nullptr, "", "text, text; or nil"},
    {"speedometer_cruise", vhSpeedometerCruise, nullptr, "", "bool"},
};

}  // namespace

// "": the mod's own now, or already. Else why not, in a word.
std::string adoptFor(lua_State* L, const Entity& e) {
    Game& game = gameFor(L);
    Mod& mod = modIn(L);
    if (!e.valid()) return "gone";
    if (listed(mod.spawned, e) || listed(mod.adopted, e)) return "";
    for (const auto& other : stateOf(L).host.mods())
        if (other.get() != &mod && (listed(other->spawned, e) || listed(other->adopted, e))) return "taken";
    if (mod.adopted.size() >= kAdoptedMost) return "full";
    const std::string why = game.adopt(e);
    if (why.empty()) mod.adopted.push_back(e);
    return why;
}

ApiChapter worldApi() { return {"The world, people, money", entries, std::size(entries)}; }

}  // namespace lh
