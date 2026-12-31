// What the menu made for the player is put down on the ground (2026-12-26). It was made at the height of your middle, 4 to 6 m before you, and
// it sleeps there: it hung a metre in the air, on a slope more, or it stuck in the hill. The rules stand in set_down_core.h
// (tests/setdowntest.cpp); in here are the questions to the game and what is done. Script thread. Included by menu.cpp behind rememberSpawn.
//
// Every place that makes something for the player calls setDown() at once, before it puts the player at the wheel. Not for prop sets (they
// have their own exact places), the studios, the mods, and what the fleet makes (menu/features/fleet.cpp puts that down itself).
#include "set_down_core.h"
namespace vhdown {
struct Going {
    Entity e;
    Job job;
    std::string what;
    uint64_t key = 0;
    Spot you;                          // where you stood when it was asked for: from there the ground is followed to it
    float wide = 0.f, longer = 0.f;    // from its middle to its side and to its front
    bool heldAtFirst = false;          // things the game itself holds in their place say that they are held from the start
};
std::vector<Going> g_going;
constexpr size_t kMostGoing = 32;

struct Model { Size size; float wide = 0.f, longer = 0.f; };
Model modelSize(uint64_t key) {
    alignas(16) float lo[4] = {}, hi[4] = {};
    if (key) vh::invoke<void>(0x2FAB58182347222Aull, key, lo, hi);  // GET_MODEL_DIMENSIONS with the whole key, as phone.inc reads it
    Model m;
    m.size = {lo[2], hi[2]};
    const auto usable = [](float v, float most) { return std::isfinite(v) && v > 0.f ? std::min(v, most) : 0.f; };
    m.wide = usable(hi[0], 3.f), m.longer = usable(hi[1], 10.f);
    return m;
}
bool frozen(const Entity& e) { return nativeExists(0xA848BFF0F7C2B682ull) && vh::invoke<bool>(0xA848BFF0F7C2B682ull, e); }  // _IS_ENTITY_FROZEN
bool ask(float x, float y, float from, float* z) { return groundUnder(vec(x, y, from), z); }

// What stands at this very place, a vehicle or a thing: how high its top is. The ray leaves out houses, so a ceiling does not count.
float topAt(const Going& g, float x, float y, float floor) {
    float top = NAN;
    for (const Going& other : g_going) {  // one of ours that was put there a moment ago
        const float t = &other == &g ? NAN : topOf(other.job, x, y);
        if (std::isfinite(t) && !(t <= top)) top = t;
    }
    if (std::isfinite(top)) return top;
    const float feet = g.you.z - kHip, from = std::isfinite(floor) ? std::max(floor + 2.6f, feet + kHead) : feet + kHead;
    const float to = std::isfinite(floor) ? floor + 0.15f : feet - 8.f;
    const auto hit = vinco::viewing::ray(vec(x, y, from), vec(x, y, to), g.e, vinco::viewing::kVehicles | vinco::viewing::kThings);
    const bool stands = hit.any && hit.thing.valid() && (ENTITY::IS_ENTITY_A_VEHICLE(hit.thing) || ENTITY::IS_ENTITY_AN_OBJECT(hit.thing));
    return stands ? hit.at.z : NAN;
}
Look lookAt(const Going& g, uint64_t now) {
    Look l;
    if (!(l.there = g.e.valid() && ENTITY::DOES_ENTITY_EXIST(g.e))) return l;
    const Kind kind = g.job.kind;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(g.e, FALSE);
    l.x = at.x, l.y = at.y, l.z = at.z;
    l.height = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g.e, FALSE);
    l.wet = ENTITY::IS_ENTITY_IN_WATER(g.e) != FALSE;
    l.held = ENTITY::IS_ENTITY_ATTACHED(g.e) || (!g.heldAtFirst && frozen(g.e));
    if (vehicle(kind)) l.taken = VEHICLE::GET_PED_IN_VEHICLE_SEAT(g.e, -1).valid();
    else if (alive(kind)) l.taken = PED::IS_PED_RAGDOLL(g.e) || PED::IS_PED_IN_ANY_VEHICLE(g.e, FALSE, FALSE, FALSE);
    if (!g.job.asksFloor() || !std::isfinite(l.x + l.y + l.z)) return l;
    l.floor = floorOn(g.you, l.x, l.y, ask);
    const bool late = now - g.job.since >= kGroundWaits;
    if (float surface = 0.f; (std::isfinite(l.floor) || late) && waterAbove(l.x, l.y, std::isfinite(l.floor) ? l.floor : l.z - 4.f, &surface)) l.surface = surface;
    l.top = topAt(g, l.x, l.y, l.floor);
    if (vehicle(kind) && std::isfinite(l.floor)) {  // its two ends and its two sides, a little inside of them: about where the wheels are
        const float h = ENTITY::GET_ENTITY_HEADING(g.e), sx = -std::sin(h), sy = std::cos(h);
        const float ahead = g.longer * 0.7f, aside = g.wide * 0.8f;
        for (const float way : {1.f, -1.f}) {
            if (ahead > 0.2f) l.rise = std::max(l.rise, riseAt(l.floor, l.x + sx * ahead * way, l.y + sy * ahead * way, ahead, ask));
            if (aside > 0.2f) l.rise = std::max(l.rise, riseAt(l.floor, l.x + sy * aside * way, l.y - sx * aside * way, aside, ask));
        }
    }
    return l;
}
void wake(const Entity& e, Kind kind, bool push) {
    if (!alive(kind)) ENTITY::SET_ENTITY_DYNAMIC(e, TRUE);
    PHYSICS::ACTIVATE_PHYSICS(e);
    if (push) ENTITY::SET_ENTITY_VELOCITY(e, vec(0.f, 0.f, -0.5f));  // awake alone somebody just over the floor may stay there
}
void putAt(const Entity& e, const Look& l, float z) { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, vec(l.x, l.y, z), FALSE, FALSE, FALSE, 0.f); }  // its middle, exactly
void tell(const Going& g) {
    const Job& j = g.job;
    const auto metres = [](float v) { char b[24]; return std::isfinite(v) ? (snprintf(b, sizeof(b), "%.2f m", v), std::string(b)) : std::string("not known"); };
    char b[420];
    snprintf(b, sizeof(b), "VINCO: set down %s %016llX: %s%s; its middle over it: %s before, %s after, %d %s, %llu ms; it reaches %.2f m down (%s), slope %.2f m", g.what.c_str(),
             static_cast<unsigned long long>(g.key), said(j.end), j.stacked ? " on what was there already" : "", metres(j.before).c_str(), metres(j.after).c_str(), j.tries,
             j.tries == 1 ? "try" : "tries", static_cast<unsigned long long>(GetTickCount64() - j.since), j.reach.down, j.reach.known ? "its model" : "a usual one", j.rise);
    logLine(b);
}
void step(Going& g, uint64_t now) {
    const Look l = lookAt(g, now);
    const Order o = g.job.step(l, now);
    if (o.what == Do::put) {
        putAt(g.e, l, o.z);
        if (o.wheels) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g.e, TRUE, 0, FALSE);  // tilts a car that is down already; its yes proves nothing
        if (g.job.strayed(ENTITY::GET_ENTITY_COORDS(g.e, FALSE).z)) putAt(g.e, l, o.z);
    }
    if (o.what != Do::nothing) wake(g.e, g.job.kind, o.push);
    if (g.job.over()) tell(g);
}
Kind kindOf(const std::string& what, uint64_t key) {
    if (what == "vehicle") return g_catalogLogger && g_catalogLogger->Describe("vehicle", "spawn_key64", key).modelClass == "boat" ? Kind::craft : Kind::car;
    return what == "ped" ? Kind::person : what == "animal" ? Kind::animal : Kind::thing;
}
// WHAT as rememberSpawn has it. YOU: where you stood when it was asked for; it may arrive seconds later.
void setDown(const Entity& e, const char* what, uint64_t key, const Vector3& you) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || e == me()) return;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    const Model model = modelSize(key);
    const uint64_t now = GetTickCount64();
    Going g;
    g.e = e, g.what = what, g.key = key, g.you = {you.x, you.y, you.z}, g.wide = model.wide, g.longer = model.longer, g.heldAtFirst = frozen(e);
    g.job.begin(kindOf(g.what, key), model.size, {at.x, at.y, at.z}, now);
    step(g, now);  // at once: nobody sees it hang, and you are not at its wheel yet
    if (g.job.over()) return;
    if (g_going.size() >= kMostGoing) return tell(g);  // put down, but nobody looks again
    g_going.push_back(std::move(g));
}
void tick() {  // every frame, and nothing at all while nothing is on its way
    if (g_going.empty()) return;
    const uint64_t now = GetTickCount64();
    for (Going& g : g_going) if (g.job.due(now)) step(g, now);
    g_going.erase(std::remove_if(g_going.begin(), g_going.end(), [](const Going& g) { return g.job.over(); }), g_going.end());
}
}  // namespace vhdown
