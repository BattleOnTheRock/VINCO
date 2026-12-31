// Release test, part "prison tour" (2026-12-22): one-off readings in the game for the next plan, a prison after an arrest.
// part of the release test, which stays for good (menu/release_test.h). Included by release_test.inc.
//
// "Prison tour" takes the player to every place on the list, reads what is there into the VINCOHook log (lines "prison-tour:")
// and brings the player back. It reads only: nothing is spawned, switched or saved, and it never starts by itself.
// "Watch my next arrest" writes down what the game does in an arrest ("arrest-watch:"); it changes nothing either.
namespace vhtour {
struct Stop {
    const char* name;
    float x, y, z;
    uint32_t interior;  // the name hash the place should have, 0 = outdoors or not known
    int more;           // further spots inside the same interior
    float reach;        // half the size of the interior: how far from its middle those spots may be
};
// The four with a room inside: reckoned by us from the map of the game (2026-12-25). A free place on the floor of the largest room, how far it is
// from there to the farthest corner, and the name the game itself gave for the room in our tour of 2026-12-24.
constexpr Stop kStops[] = {
    {"Hamlet, main gate", -2680.9f, -2938.9f, 11.f, 0, 0, 0.f},
    {"Hamlet, gate building", -2668.6f, -2816.8f, 11.f, 0, 0, 0.f},
    {"Hamlet, yard", -2900.f, -2860.f, 11.f, 0, 0, 0.f},
    {"Hamlet, main building", -2976.f, -2860.5f, 11.f, 0, 0, 0.f},
    {"Hamlet, Dept. of Corrections (22 rooms)", -2777.1f, -2923.8f, 11.4f, 0xD4F09BA8u, 10, 35.f},
    {"State Prison, yard", -5165.f, 1655.f, 26.f, 0, 0, 0.f},
    {"State Prison, main block", -5061.f, 1798.f, 27.f, 0, 0, 0.f},
    {"State Prison, the menu's goal", -5045.4f, 1822.2f, 29.f, 0, 0, 0.f},
    {"State Prison, room 2 (largest)", -5022.1f, 1745.7f, 29.1f, 0x9A5ACFA5u, 5, 23.f},
    {"State Prison, room 1", -4969.5f, 1741.8f, 25.9f, 0x88E21040u, 2, 12.f},
    {"State Prison, guard tower", -5039.6f, 1675.5f, 25.5f, 0x406B0FB6u, 0, 5.f},
};
struct Visit {
    std::string name;
    Vector3 at{};
    uint32_t interior = 0;
    int more = 0;
    float reach = 0.f;
    bool inside = false, extra = false;
};
enum Phase { OFF, GO, LOOK, STAND };
struct Tour {
    Phase phase = OFF;
    std::vector<Visit> list;
    std::size_t at = 0;
    Ped who;
    Vector3 home{}, spot{};
    ULONGLONG since = 0;
    int rooms = 0, solid = 0, visited = 0;
} g_tour;

void say(const char* tag, const std::string& text) { logLine(("VINCO: " + std::string(tag) + ": " + text).c_str()); }
template <typename... A> std::string put(const char* format, A... a) {
    char b[400];
    snprintf(b, sizeof(b), format, a...);
    return b;
}
void tourLine(const std::string& text) { say("prison-tour", text); }

std::string modelText(const Entity& e) {  // the name of a person, else of a thing in the prop list, else the key
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(e);
    const std::string hex = put("0x%016llX", static_cast<unsigned long long>(key));
    if (ENTITY::IS_ENTITY_A_PED(e)) return personName(Ped(e));
    for (const auto& r : g_objectRecords)
        if (_stricmp(r.model_hash.c_str(), hex.c_str()) == 0) return displayName(r) + " " + hex;
    return hex;
}
std::string counted(const std::vector<std::string>& names) {
    std::vector<std::pair<std::string, int>> sum;
    for (const std::string& n : names) {
        auto it = std::find_if(sum.begin(), sum.end(), [&](const auto& s) { return s.first == n; });
        if (it == sum.end()) sum.push_back({n, 1});
        else ++it->second;
    }
    std::string out;
    for (const auto& s : sum) out += (out.empty() ? "" : ", ") + s.first + (s.second > 1 ? " x" + std::to_string(s.second) : "");
    return out.empty() ? "none" : out;
}
#include "forward/K1.tour.inc"

void readInterior(const Visit& v, const Vector3& at) {
    const int here = INTERIOR::GET_INTERIOR_FROM_ENTITY(g_tour.who);
    const int there = INTERIOR::GET_INTERIOR_AT_COORDS(vec(at.x, at.y, at.z + 0.5f));
    const int id = here ? here : there;
    if (id == 0 || !INTERIOR::IS_VALID_INTERIOR(id))
        return tourLine(put("  interior: none (player %d, place %d)%s", here, there, v.interior ? ", EXPECTED ONE" : ""));
    alignas(16) Vector3 pos;
    alignas(16) uint64_t cell = 0;
    INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(&pos), reinterpret_cast<Any>(&cell));
    const uint32_t hash = static_cast<uint32_t>(cell);
    const int row = interiorTableRow(hash);
    const uint32_t room = static_cast<uint32_t>(INTERIOR::GET_ROOM_KEY_FROM_ENTITY(g_tour.who));
    if (here && room) ++g_tour.rooms;
    tourLine(put("  interior: id %d (player %d, place %d), name %08X %s%s at %.1f %.1f %.1f, ready %s, room %08X", id, here, there, hash,
                 row >= 0 ? vhinterior::kInteriors[row].name : "-",
                 v.interior ? (hash == v.interior ? " AS EXPECTED" : " NOT THE EXPECTED ONE") : "", pos.x, pos.y, pos.z,
                 INTERIOR::IS_INTERIOR_READY(id) ? "yes" : "no", room));
    if (row < 0 || v.extra) return;
    const auto& in = vhinterior::kInteriors[row];
    std::string sets;
    for (int k = 0; k < in.count; ++k) {
        const auto& set = vhinterior::kEntitySets[in.first + k];
        sets += " " + interiorSetName(set) + (INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(id, static_cast<int>(set.hash)) ? "=ON" : "=off");
    }
    if (!sets.empty()) tourLine("  entity sets:" + sets);
}
void readAround(const Vector3& at) {
    std::vector<Entity> things;
    for (const float height : {0.3f, 1.2f}) {
        std::string walls;
        for (int i = 0; i < 24; ++i) {
            const float a = 6.2831853f * static_cast<float>(i) / 24.f;
            const Vector3 from = vec(at.x, at.y, at.z + height);
            Entity e{};
            const float d = ray(from, vec(from.x + std::cos(a) * 60.f, from.y + std::sin(a) * 60.f, from.z), &e);
            walls += d < 0.f ? " -" : put(" %.0f", d);
            if (d >= 0.f && e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && !(e == g_tour.who) &&
                std::find(things.begin(), things.end(), e) == things.end())
                things.push_back(e);
        }
        tourLine(put("  free way at %.1f m, 24 directions from east, m:", height) + walls);
    }
    const Vector3 head = vec(at.x, at.y, at.z + 1.5f);
    const float up = ray(head, vec(at.x, at.y, at.z + 61.5f), nullptr), down = ray(head, vec(at.x, at.y, at.z - 20.f), nullptr);
    tourLine(put("  roof %.1f m above the head, floor %.1f m under it (-1 = none)", up, down));
    std::vector<std::string> names;
    for (const Entity& e : things) names.push_back(modelText(e) + put(" (%.0f m)", distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at)));
    tourLine("  things in the way: " + counted(names));
    names.clear();
    const std::vector<Ped> people = peopleNearby(120.f, 60, 8);
    for (const Ped& p : people) names.push_back(personName(p));
    tourLine(put("  people within 120 m: %d: ", static_cast<int>(people.size())) + counted(names) +
             (people.empty() ? "" : put(", nearest %.0f m", distanceBetween(ENTITY::GET_ENTITY_COORDS(people.front(), FALSE), at))));
    std::vector<Entity> cars;
    nearbyListOf(g_tour.who, cars, false);
    names.clear();
    for (const Entity& e : cars)
        if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) names.push_back(put("0x%016llX", static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(e))));
    tourLine(put("  vehicles near: %d: ", static_cast<int>(names.size())) + counted(names));
}
// More spots of a loaded interior: a 3 m grid is asked which points belong to it; those far from each other are kept.
void addSpots(const Visit& v) {
    const int id = INTERIOR::GET_INTERIOR_AT_COORDS(vec(v.at.x, v.at.y, v.at.z + 0.5f));
    if (v.more <= 0 || id == 0) return;
    std::vector<Vector3> in, kept{v.at};
    const int n = static_cast<int>(v.reach / 3.f);
    for (int i = -n; i <= n; ++i)
        for (int j = -n; j <= n; ++j) {
            const Vector3 p = vec(v.at.x + 3.f * static_cast<float>(i), v.at.y + 3.f * static_cast<float>(j), v.at.z);
            if (INTERIOR::GET_INTERIOR_AT_COORDS(vec(p.x, p.y, p.z + 0.5f)) == id) in.push_back(p);
        }
    tourLine(put("  grid of 3 m: %d of %d points are inside", static_cast<int>(in.size()), (2 * n + 1) * (2 * n + 1)));
    std::vector<Visit> extra;
    while (static_cast<int>(extra.size()) < v.more) {
        float best = 3.f;
        const Vector3* pick = nullptr;
        for (const Vector3& p : in) {
            float nearest = 1e9f;
            for (const Vector3& k : kept) nearest = std::min(nearest, distanceBetween(p, k));
            if (nearest > best) best = nearest, pick = &p;
        }
        if (!pick) break;
        kept.push_back(*pick);
        Visit e;
        e.name = v.name + ", spot " + std::to_string(extra.size() + 2);
        e.at = *pick;
        e.interior = v.interior;
        e.inside = e.extra = true;
        extra.push_back(std::move(e));
    }
    g_tour.list.insert(g_tour.list.begin() + static_cast<std::ptrdiff_t>(g_tour.at + 1), extra.begin(), extra.end());
}

// ---- the watch on an arrest
struct Watch {
    bool on = false;
    ULONGLONG next = 0, began = 0, wantedAt = 0, spotAt = 0;
    uint32_t flags = 0;
    bool known = false;
    int64_t cash = -1;
} g_watch;
const char* const kFlagNames[] = {"being arrested", "being arrested (second getter)", "ped being arrested", "cuffed", "dead",
                                  "screen fading out", "screen black", "loading screen", "in a mission", "not playing"};
void watchLine(const std::string& text) { say("arrest-watch", text); }
void setWatch(bool on) {
    g_watch = {};
    g_watch.on = on;
    watchLine(on ? "waiting for an arrest" : "off");
}
void watchTick(ULONGLONG now) {
    if (!g_watch.on || now < g_watch.next) return;
    g_watch.next = now + 100;
    const Ped p = me();
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return;
    uint32_t f = 0;
    int bit = 0;
    for (const bool b : {PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE, PLAYER::IS_PLAYER_BEING_ARRESTED_C7F3() != FALSE,
                         vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0, TASK::IS_PED_CUFFED(p) != FALSE, ENTITY::IS_ENTITY_DEAD(p) != FALSE,
                         CAM::IS_SCREEN_FADING_OUT() != FALSE, CAM::IS_SCREEN_FADED_OUT() != FALSE,
                         DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE, vhports::wfix::missionNow() == 1,
                         PLAYER::IS_PLAYER_PLAYING(PLAYER::GET_PLAYER_INDEX()) == FALSE})
        f |= (b ? 1u : 0u) << bit++;
    const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    if (stars > 0) g_watch.wantedAt = now;
    if (!g_watch.known) g_watch.flags = f, g_watch.known = true;
    const uint32_t risen = f & ~g_watch.flags, changed = f ^ g_watch.flags;
    // An arrest: one of the four getters rises, or the screen goes black soon after a wanted level (should no getter see it).
    if (!g_watch.began && ((risen & 0xFu) || ((risen & 0x60u) && g_watch.wantedAt && now - g_watch.wantedAt < 30000))) {
        g_watch.began = now;
        g_watch.cash = vinco::ledger::cash();
        watchLine(put("begins, %d stars, wallet $%lld, bank $%lld", stars, static_cast<long long>(g_watch.cash),
                      static_cast<long long>(vinco::ledger::accountAndSavings())));
    }
    g_watch.flags = f;
    if (!g_watch.began) return;
    const double t = static_cast<double>(now - g_watch.began) / 1000.0;
    for (int i = 0; i < static_cast<int>(std::size(kFlagNames)); ++i)
        if (changed >> i & 1u) watchLine(put("%.1f s: %s %s", t, kFlagNames[i], f >> i & 1u ? "YES" : "no"));
    if (now >= g_watch.spotAt) {
        g_watch.spotAt = now + 2000;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        watchLine(put("%.1f s: at %.1f %.1f %.1f, %d stars, wallet $%lld", t, at.x, at.y, at.z, stars, static_cast<long long>(vinco::ledger::cash())));
    }
    if (now - g_watch.began < 60000) return;
    watchLine(put("done: wallet $%lld before, $%lld after, bank $%lld", static_cast<long long>(g_watch.cash),
                  static_cast<long long>(vinco::ledger::cash()), static_cast<long long>(vinco::ledger::accountAndSavings())));
    g_watch = {};
    notify("Arrest recorded. That is all that was needed, thank you.");
}

// ---- the tour
LentGuard g_lent;  // guards may shoot, and the ground has to load: protected and at times held in place, all given back at the end
void endTour(const std::string& why, bool finished) {
    if (g_tour.phase == OFF) return;
    const Vector3 home = g_tour.home;
    const bool same = g_tour.who.valid() && me() == g_tour.who && !ENTITY::IS_ENTITY_DEAD(g_tour.who);
    tourLine(put("%s: %d of %d places, %d readings inside a room, %d with a solid floor", why.c_str(), g_tour.visited,
                 static_cast<int>(g_tour.list.size()), g_tour.rooms, g_tour.solid));
    g_lent.giveBack();
    g_tour.phase = OFF;
    if (same) beginTeleport(home, "where the tour began");  // waits for the ground there, like every held teleport
    if (finished) notify("Prison tour done, you are going back.");
    else notify("Prison tour stopped: " + why);
}
void go() {
    const Visit& v = g_tour.list[g_tour.at];
    g_tour.phase = GO;
    g_tour.since = GetTickCount64();
    g_tour.spot = v.at;
    notify(put("Prison tour %d of %d: ", static_cast<int>(g_tour.at + 1), static_cast<int>(g_tour.list.size())) + v.name);
    placeAt(g_tour.who, vec(v.at.x, v.at.y, v.at.z + 1.f));
}
void startTour() {
    if (g_tour.phase != OFF) return notify("The prison tour is running");
    const Ped p = me();
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) return notify("Prison tour: not in the game yet");
    if (vhports::wfix::missionNow() == 1) return notify("Prison tour: finish the mission or activity first");
    if (PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return notify("Prison tour: get out of the vehicle first");
    if (g_tp.phase != 0) return notify("Prison tour: a teleport is still running");
    if (g_wish.you.throughWalls) return notify("Prison tour: switch 'Fly through everything' off first");
    g_tour = {};
    g_tour.who = p;
    g_tour.home = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    g_undoSpot = g_tour.home;
    g_undoValid = true;
    for (const Stop& s : kStops) {
        Visit v;
        v.name = s.name;
        v.at = vec(s.x, s.y, s.z);
        v.interior = s.interior;
        v.more = s.more;
        v.reach = s.reach;
        v.inside = s.reach > 0.f;
        g_tour.list.push_back(std::move(v));
    }
    tourLine(put("begins at %.1f %.1f %.1f, game hour %d, mission %d", g_tour.home.x, g_tour.home.y, g_tour.home.z, CLOCK::GET_CLOCK_HOURS(),
                 vhports::wfix::missionNow()));
    setMenuOpen(false);
    go();
}
void tourTick(ULONGLONG now) {
    if (g_tour.phase == OFF) return;
    const Ped p = g_tour.who;
    if (!p.valid() || !(me() == p) || !ENTITY::DOES_ENTITY_EXIST(p)) return endTour("you became someone else, or a save was loaded", false);
    if (ENTITY::IS_ENTITY_DEAD(p)) return endTour("you died", false);
    if (vhports::wfix::missionNow() == 1) return endTour("a mission or activity began", false);
    if (g_tp.phase != 0 || g_wish.you.throughWalls) return endTour("another teleport or 'Fly through everything' took over", false);
    g_lent.protect(p);
    const Visit v = g_tour.list[g_tour.at];
    const ULONGLONG age = now - g_tour.since;
    if (g_tour.phase == GO) {
        g_lent.hold(p, true);
        STREAMING::REQUEST_COLLISION_AT_COORD(v.at);
        placeAt(p, vec(g_tour.spot.x, g_tour.spot.y, g_tour.spot.z + 1.f));
        const bool loaded = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p) != FALSE;
        if (age < (v.extra ? 1200u : 5000u) || (!loaded && age < 15000)) return;
        float z = 0.f;
        const bool ground = groundZ(v.at, &z);
        if (!v.inside && ground) g_tour.spot.z = z, placeAt(p, vec(v.at.x, v.at.y, z + 1.f));
        tourLine(put("[%s] %.1f %.1f %.1f: collision %s after %.1f s, highest ground %s%.1f, %d stars", v.name.c_str(), v.at.x, v.at.y, v.at.z,
                     loaded ? "loaded" : "NOT LOADED", static_cast<double>(age) / 1000.0, ground ? "" : "not found ", z,
                     PLAYER::GET_PLAYER_WANTED_LEVEL(p)));
        g_tour.phase = LOOK;
        g_tour.since = now;
        return;
    }
    if (g_tour.phase == LOOK) {
        if (age < 400) return;  // the move to the ground has to arrive first
        const Vector3 feet = vec(v.at.x, v.at.y, g_tour.spot.z);
        readInterior(v, feet);
        readAround(feet);
        addSpots(v);
        ++g_tour.visited;
        g_lent.hold(p, false);  // does the floor hold?
        g_tour.phase = STAND;
        g_tour.since = now;
        return;
    }
    if (age < 1500) return;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const float drop = g_tour.spot.z + 1.f - at.z;
    const bool holds = drop < 2.5f && !ENTITY::IS_ENTITY_IN_WATER(p);
    g_tour.solid += holds ? 1 : 0;
    const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    tourLine(put("  let go for 1.5 s: %s, %.1f m lower, now at %.1f %.1f %.1f, %d stars", holds ? "the floor holds" : "FALLS THROUGH", drop,
                 at.x, at.y, at.z, stars));
    if (stars > 0) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    if (++g_tour.at >= g_tour.list.size()) return endTour("complete", true);
    go();
}
void tick() {
    const ULONGLONG now = GetTickCount64();
    tourTick(now);
    watchTick(now);
}
void shutdown() {
    if (g_tour.phase != OFF) g_lent.giveBack();
}
}  // namespace vhtour
