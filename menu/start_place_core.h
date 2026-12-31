// Where you start after a load: at the very place where the game was saved, not where the game puts you. Only what can be decided without a
// game: which place is noted with a save, its text, and the way back step by step. start_place.inc does it; tests/startplacetest.cpp plays it.
//
// The place is noted in the moment the game begins to save, and lies with that save among the stores of the mods (save_states.h). So each save
// has its own, and an older save brings an older place.
//
// When you are moved: 8.4 to 12.1 s after its loading screen the game goes dark once more, for 1.8 to 2.1 s (all 72 loads in the logs of
// 2026-12-23 to 26). In that dark nobody sees a jump, and the loading page is still up. If it does not come, the way begins 16 s after the
// loading screen, with a dark of ours.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "save_core.h"

namespace vhstart {
enum Mode { SAVED, GAME, ASK, MODES };  // at once where you saved; where the game puts you; the mod Come back here asks
inline constexpr const char* kModeWords[MODES] = {"saved", "game", "ask"};  // for the mods: vh.save_state().start
inline constexpr const char* kStoreName = ":start-place";  // among the stores of a state; no folder can be called that

// ---- a vehicle as it was ---------------------------------------------------------------------------------------------------------
// Not its parts: what happened to it. -1 and 0: not known, then it stays as the game made it. Also for the cars round you (scene_core.h).
struct Worn {
    float engine = -1.f, hull = -1.f, dirt = -1.f;  // 1 whole; dirt as the game counts it
    unsigned open = 0, lost = 0, flat = 0, down = 0;  // a bit for each door that is wide open or gone, each flat tyre, each side window that is not up
    int runs = -1, siren = -1;                        // the engine
    bool known() const { return engine >= 0.f || hull >= 0.f || dirt >= 0.f || open || lost || flat || down || runs >= 0 || siren >= 0; }
};
constexpr int kDoors = 6, kTyres = 8, kPanes = 4;
// The game reads back something else than what was set: the engine 1 - 5 * (1 - set), the body 0.2 + 0.8 * set (measured, messwerte.md). So this is
// what has to be set for READ. Below a tenth an engine burns: nobody is put into a car that is about to blow up.
constexpr float kEngineLeast = 0.15f;
inline float engineFor(float read) { return 0.8f + 0.2f * std::clamp(read, kEngineLeast, 1.f); }
inline float hullFor(float read) { return std::clamp(read * 1.25f - 0.25f, 0.f, 1.f); }

// ---- the place ----------------------------------------------------------------------------------------------------------------
struct Place {
    bool any = false;
    float x = 0.f, y = 0.f, z = 0.f, h = 0.f;  // of your vehicle when you sit at its wheel; h in radians
    float side = 0.f, up = 0.f;                // the camera against your direction, radians
    uint32_t gun = 0;                          // in your hand, 0 not known
    int who = -1;                              // 0 Jason, 1 Lucia, -1 not known
    int late = 0;                              // s: how long before the save it was; 0 the place of the save itself
    uint64_t car = 0;                          // the model you were driving, 0 none
    bool whole = false;                        // its list of parts could be read
    bool water = false;                        // it swims: without it you would, too
    std::vector<uint32_t> parts;
    // Since 2026-12-26, "you, almost exactly". A text of before has none of it.
    int health = -1;                           // 0 and less: not known
    float armour = -1.f;
    uint32_t ammoKind = 0;                     // of the weapon in your hand
    int ammo = -1;
    int pose = STANDS;
    uint32_t scene = 0;                        // the posture you had taken: a scenario of the game
    int room = 0;                              // the interior you were in, 0: outside
    int seat = -1;                             // -1 the wheel
    float vx = 0.f, vy = 0.f, vz = 0.f;        // m/s along the axes of the world
    Worn worn;
    enum Pose { STANDS, CROUCHES, SWIMS, POSES };
};
constexpr size_t kPartsMost = 4096;
constexpr float kEdge = 20000.f;
constexpr float kFastest = 90.f;  // m/s: more than any car on a road

inline bool sound(const Place& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && std::isfinite(p.h) && std::isfinite(p.side) && std::isfinite(p.up) && std::fabs(p.x) < kEdge && std::fabs(p.y) < kEdge && std::fabs(p.z) < 5000.f &&
           !(p.x == 0.f && p.y == 0.f);
}
inline float usual(float v, float most) { return std::isfinite(v) ? std::clamp(v, -most, most) : 0.f; }
inline std::string wornText(const Worn& w) {  // entries, each with its comma before it
    std::string text;
    char b[96];
    const auto one = [&](const char* key, float v) { if (v >= 0.f && std::isfinite(v)) std::snprintf(b, sizeof b, ",\"%s\":%.3f", key, static_cast<double>(v)), text += b; };
    const auto bits = [&](const char* key, unsigned v) { if (v) std::snprintf(b, sizeof b, ",\"%s\":%u", key, v), text += b; };
    const auto yes = [&](const char* key, int v) { if (v >= 0) std::snprintf(b, sizeof b, ",\"%s\":%d", key, v ? 1 : 0), text += b; };
    one("engine", w.engine), one("hull", w.hull), one("dirt", w.dirt);
    bits("open", w.open), bits("lost", w.lost), bits("flat", w.flat), bits("down", w.down);
    yes("runs", w.runs), yes("siren", w.siren);
    return text;
}
inline bool readWorn(const std::string& key, const std::string& v, Worn& w) {  // true: it was one of these
    const auto number = [&] { const float f = static_cast<float>(std::strtod(v.c_str(), nullptr)); return std::isfinite(f) ? f : -1.f; };
    const auto bits = [&](int most) { return static_cast<unsigned>(std::strtoul(v.c_str(), nullptr, 10)) & ((1u << most) - 1u); };
    if (key == "engine") w.engine = std::min(number(), 1.f);
    else if (key == "hull") w.hull = std::min(number(), 1.f);
    else if (key == "dirt") w.dirt = std::min(number(), 15.f);
    else if (key == "open") w.open = bits(kDoors);
    else if (key == "lost") w.lost = bits(kDoors);
    else if (key == "flat") w.flat = bits(kTyres);
    else if (key == "down") w.down = bits(kPanes);
    else if (key == "runs") w.runs = v == "1" ? 1 : 0;
    else if (key == "siren") w.siren = v == "1" ? 1 : 0;
    else return false;
    return true;
}
inline std::string exact(const Place& p) {  // what a menu of before does not know; it reads over it
    std::string text;
    char b[160];
    const auto add = [&](const char* form, auto... v) { std::snprintf(b, sizeof b, form, v...), text += b; };
    if (p.health > 0) add(",\"health\":%d", p.health);
    if (p.armour >= 0.f && std::isfinite(p.armour)) add(",\"armour\":%.1f", static_cast<double>(p.armour));
    if (p.ammoKind && p.ammo >= 0) add(",\"ammokind\":\"%08X\",\"ammo\":%d", static_cast<unsigned>(p.ammoKind), p.ammo);
    if (p.pose != Place::STANDS) add(",\"pose\":%d,\"scene\":\"%08X\"", p.pose, static_cast<unsigned>(p.scene));
    if (p.room) add(",\"room\":%d", p.room);
    if (p.seat != -1) add(",\"seat\":%d", p.seat);
    const float vx = usual(p.vx, kFastest), vy = usual(p.vy, kFastest), vz = usual(p.vz, kFastest);
    if (std::fabs(vx) + std::fabs(vy) + std::fabs(vz) > 0.2f) add(",\"vx\":%.2f,\"vy\":%.2f,\"vz\":%.2f", static_cast<double>(vx), static_cast<double>(vy), static_cast<double>(vz));
    return p.car ? text + wornText(p.worn) : text;
}
inline std::string write(const Place& p) {
    if (!p.any || !sound(p)) return "{}";
    char b[320];
    std::snprintf(b, sizeof b, "{\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"h\":%.4f,\"who\":%d,\"late\":%d", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z), static_cast<double>(p.h), p.who, p.late);
    std::string text = b;
    std::snprintf(b, sizeof b, ",\"side\":%.4f,\"up\":%.4f,\"gun\":\"%08X\"", static_cast<double>(p.side), static_cast<double>(p.up), static_cast<unsigned>(p.gun));
    text += b;
    if (p.car) {
        std::snprintf(b, sizeof b, ",\"car\":\"%016llX\",\"water\":%d", static_cast<unsigned long long>(p.car), p.water ? 1 : 0);
        text += b;
        if (p.whole) {
            text += ",\"parts\":\"";
            for (size_t i = 0; i < p.parts.size() && i < kPartsMost; ++i) std::snprintf(b, sizeof b, "%s%08X", i ? "," : "", static_cast<unsigned>(p.parts[i])), text += b;
            text += "\"";
        }
    }
    return text + exact(p) + "}";
}
inline Place read(const std::string& text) {  // anything it does not know is no place
    std::vector<vhsave::Part> list;
    Place p;
    if (!vhsave::partsOf(text, list)) return {};
    int have = 0;
    for (const vhsave::Part& one : list) {
        const std::string& v = one.value;
        const std::string bare = v.size() >= 2 && v.front() == '"' ? v.substr(1, v.size() - 2) : v;
        const auto number = [&] { return static_cast<float>(std::strtod(bare.c_str(), nullptr)); };
        if (one.key == "x") p.x = number(), have |= 1;
        else if (one.key == "y") p.y = number(), have |= 2;
        else if (one.key == "z") p.z = number(), have |= 4;
        else if (one.key == "h") p.h = number();
        else if (one.key == "side") p.side = number();
        else if (one.key == "up") p.up = number();
        else if (one.key == "gun") p.gun = static_cast<uint32_t>(std::strtoul(bare.c_str(), nullptr, 16));
        else if (one.key == "who") p.who = std::atoi(bare.c_str());
        else if (one.key == "late") p.late = std::atoi(bare.c_str());
        else if (one.key == "car") p.car = std::strtoull(bare.c_str(), nullptr, 16);
        else if (one.key == "water") p.water = bare == "1";
        else if (one.key == "parts") {
            p.whole = true;
            for (size_t at = 0; at < bare.size() && p.parts.size() < kPartsMost;) {
                const size_t end = std::min(bare.find(',', at), bare.size());
                p.parts.push_back(static_cast<uint32_t>(std::strtoul(bare.substr(at, end - at).c_str(), nullptr, 16)));
                at = end + 1;
            }
        }
        else if (one.key == "health") p.health = std::atoi(bare.c_str());
        else if (one.key == "armour") p.armour = number();
        else if (one.key == "ammokind") p.ammoKind = static_cast<uint32_t>(std::strtoul(bare.c_str(), nullptr, 16));
        else if (one.key == "ammo") p.ammo = std::atoi(bare.c_str());
        else if (one.key == "pose") p.pose = std::clamp(std::atoi(bare.c_str()), 0, static_cast<int>(Place::POSES));
        else if (one.key == "scene") p.scene = static_cast<uint32_t>(std::strtoul(bare.c_str(), nullptr, 16));
        else if (one.key == "room") p.room = std::atoi(bare.c_str());
        else if (one.key == "seat") p.seat = std::clamp(std::atoi(bare.c_str()), -1, 14);
        else if (one.key == "vx") p.vx = usual(number(), kFastest);
        else if (one.key == "vy") p.vy = usual(number(), kFastest);
        else if (one.key == "vz") p.vz = usual(number(), kFastest);
        else readWorn(one.key, bare, p.worn);
    }
    if (!std::isfinite(p.armour)) p.armour = -1.f;
    p.any = have == 7 && sound(p);
    return p.any ? p : Place{};
}

// ---- what is noted --------------------------------------------------------------------------------------------------------------
struct Stand {  // how you stand just now
    bool there = false, dead = false, mission = false, dark = false, falling = false;
    bool inCar = false, driving = false, water = false;
    bool dives = false;  // under the water: there you would run out of air behind the loading page
    bool alone = false;  // in a car, not at its wheel, and nobody else is
    float height = 0.f;  // over the ground
};
constexpr float kHigh = 4.f;
constexpr int kLateMost = 600;  // s: a calm place older than this says nothing about the save any more

inline const char* unfit(const Stand& s) {  // nullptr: one can be put here again
    if (!s.there) return "you are not in the game";
    if (s.mission) return "a mission runs";
    if (s.dead) return "you are dead or arrested";
    if (s.dark) return "the screen is dark";
    if (s.inCar && !s.driving && !s.alone) return "somebody else drives you";
    if (s.falling) return "you fall";
    if (!s.inCar && s.dives) return "you dive";
    if (!s.water && !(s.height <= kHigh)) return "you are in the air";
    return nullptr;
}
// What is kept with a save: the place of this moment, or the last calm one shortly before. In a mission nothing: the game goes on with it itself.
inline Place forSave(const Stand& s, const Place& now, const Place& calm, uint64_t calmAge) {
    if (!unfit(s)) return now;
    if (s.mission || !calm.any || calmAge > kLateMost * 1000ull) return {};
    Place p = calm;
    p.late = static_cast<int>(calmAge / 1000);
    p.vx = p.vy = p.vz = 0.f, p.health = p.ammo = -1, p.armour = -1.f;  // those were of that moment, not of the save
    return p;
}

// ---- what is given back to you ----------------------------------------------------------------------------------------------------
// The health of the save, never more than your body can have, never so little that you are dead.
inline int healthFor(const Place& p, int most) { return p.health <= 0 || most <= 0 ? -1 : std::clamp(p.health, 1, most); }
inline float armourFor(const Place& p, float most) { return p.armour < 0.f || !(most > 0.f) ? -1.f : std::min(p.armour, most); }  // no vest, no armour

// How fast your car goes on, along its nose; 0: it stands. SHIFTED: it could not be put at the very place. ROOM: m of free road before it.
constexpr float kSlowest = 2.f, kLook = 1.6f;  // m/s; s ahead that have to be free
inline float speedFor(const Place& p, bool shifted, float room) {
    if (!p.car || p.seat != -1 || p.late || shifted || (p.worn.runs == 0 && !p.water)) return 0.f;
    float along = -std::sin(p.h) * p.vx + std::cos(p.h) * p.vy;  // sideways is a skid: that does not come back
    along = std::clamp(along, -kFastest / 6.f, kFastest);
    if (along > 0.f) along = std::min(along, std::max(0.f, (room - 4.f) / kLook));
    return std::fabs(along) < kSlowest ? 0.f : along;
}
// The moment it goes on: the light is back, nobody covers the picture any more and you play. Not at all when you did something else first.
struct Rolling {
    enum Do { WAIT, GO, NEVER };
    static constexpr uint64_t kMost = 40000, kLit = 700;
    bool on = false;
    void begin(uint64_t now) { on = true, since = now, lit = 0; }
    Do step(uint64_t now, bool clear, bool atWheel, float speed) {
        if (!on) return WAIT;
        if (!atWheel || speed > 4.f || now - since > kMost) return on = false, NEVER;
        if (!clear) return lit = 0, WAIT;
        if (!lit) lit = now;
        if (now - lit < kLit) return WAIT;
        return on = false, GO;
    }
private:
    uint64_t since = 0, lit = 0;
};

// ---- the way back ---------------------------------------------------------------------------------------------------------------
constexpr uint64_t kSecond = 16000;  // ms after the loading screen: the game's own second dark has come by then, or it does not come
constexpr uint64_t kStood = 3000;    // ms the world was there: a dark after that is the second one
constexpr uint64_t kDim = 450, kHoldLeast = 700, kGroundMost = 12000, kCalm = 3000, kWaitMost = 60000;
constexpr float kThere = 3.f, kPushed = 6.f, kGameSpot = 25.f;
constexpr int kTries = 3;

struct Signs {
    uint64_t now = 0;
    bool loading = false;   // the game's loading screen, or it changes the character
    bool black = false;     // faded out
    bool there = false;     // you are in the game, and alive
    bool story = false;     // a mission or a conversation of the story
    bool wanted = false;
    bool ground = false;    // the ground round you is loaded, and the room you were in
    bool fell = false;      // you are falling, below the place: its floor was not there after all
    float off = 0.f;        // m from you to the place
    float fromGame = 1e9f;  // m from you to where the game had put you
};
struct Way {
    enum Do { NOTHING, DIM, MOVE, LAND, DONE, SELF, STOP };  // SELF: the game put you there itself. STOP: why says it; moved: you have to go back
    enum Phase { OFF, WAITS, DARKENS, HOLDS, WATCHES };
    Phase phase = OFF;
    const char* why = "";
    bool moved = false;   // you are not where the game had put you any more
    bool landed = false;  // you stand at the place, with your car if there is one
    int tries = 0;

    void begin(uint64_t now, uint64_t loadedAt) { *this = Way{}, phase = WAITS, began = now, world = loadedAt; }
    bool runs() const { return phase != OFF; }
    bool arrived() const { return phase == OFF || phase == WATCHES; }

    Do step(const Signs& s) {
        switch (phase) {
            case OFF: return NOTHING;
            case WAITS: {
                const bool gone = s.loading || s.black;
                if (gone && s.now - world < kStood) { world = s.now; return NOTHING; }  // still the load itself
                if (!s.there) return s.now - began > kWaitMost ? stop("you were not in the game for a minute") : NOTHING;
                if (s.story) return stop("the story goes on");
                if (s.wanted) return stop("the police are after you");
                if (!gone && s.now - world < kSecond) return NOTHING;
                if (s.off < kThere) return phase = OFF, SELF;
                if (s.black) return go(s.now);
                return phase = DARKENS, at = s.now, DIM;
            }
            case DARKENS:
                if (!s.there) return stop("you are not in the game any more");
                return s.now - at >= kDim ? go(s.now) : NOTHING;
            case HOLDS:
                if (!s.there) return stop("you are not in the game any more");
                if (s.now - at >= 300 && s.off > kPushed) return again(s.now);
                if (s.now - at < kHoldLeast) return NOTHING;
                if (!s.ground) return s.now - at > kGroundMost ? stop("the ground there did not load") : NOTHING;
                phase = WATCHES, at = calm = s.now, landed = true;
                return LAND;
            case WATCHES:
                if (!s.there) return stop("you are not in the game any more");
                if (s.fell) return landed = false, stop("the ground there gave way");
                // Only the game's own spot counts: if you go away yourself, or a mod takes you somewhere, that is right.
                if (s.fromGame < kGameSpot && s.off > kGameSpot) return again(s.now);
                if (s.black || s.loading) calm = s.now;
                if (s.now - calm < kCalm) return NOTHING;
                phase = OFF;
                return DONE;
        }
        return NOTHING;
    }

private:
    uint64_t began = 0, world = 0, at = 0, calm = 0;
    Do go(uint64_t now) { return phase = HOLDS, at = now, moved = true, landed = false, ++tries, MOVE; }
    Do again(uint64_t now) { return tries < kTries ? go(now) : stop("the game puts you elsewhere each time"); }
    Do stop(const char* reason) { return phase = OFF, why = reason, STOP; }
};

// ---- the car --------------------------------------------------------------------------------------------------------------------
// Somebody parks where yours stood: the next free spot along its direction, first ahead. OTHERS: the middles of the cars round there.
struct Spot { float x, y; };
constexpr float kRoom = 3.2f;
inline bool freeSpot(const Place& p, const std::vector<Spot>& others, Spot* out) {
    // GTA's directions: 0 is north, and it turns to the left.
    const float ax = -std::sin(p.h), ay = std::cos(p.h);
    for (const float way : {0.f, 7.f, -7.f, 14.f, -14.f}) {
        const Spot at{p.x + ax * way, p.y + ay * way};
        bool room = true;
        for (const Spot& o : others) room = room && std::hypot(o.x - at.x, o.y - at.y) >= kRoom;
        if (room) return *out = at, true;
    }
    return false;
}
}  // namespace vhstart
