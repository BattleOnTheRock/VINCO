// The menu's own minimap (2026-12-24, asked for): widget W_MINIMAP. It can stand in for the game's small map, which is a picture of the game's:
// ours is drawn from what the game answers, single points of roads (minimap_core.h), and looks as the widgets do (minimap_draw.h).
// Included by game_state.inc inside vhgs, after hud_widgets.inc. Off by default, and off it asks the game nothing.
//   where you are     every picture: place, heading, the camera's yaw
//   the ground        PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING and the name of the street there, as many a tick as fit into a share
//                     of a millisecond (kMapEarly, kMapEach); kept in memory, thrown away behind you
//   water             PATHFIND::GET_APPROX_HEIGHT_FOR_POINT, only once it was seen to tell water from land (WaterRule), else none
//   route, next turn  what the navigation widget has read (g_nav), also with the banner off; not while somebody else drives
//   people, cars      the scans the mods share, sorted out every 0.7 s, their places five times a second
//   markers           those of the mods and the menu, from our own lists (minimap_marks.inc)
// "Minimap: hide the game's own" switches the game's setting "Small map" (game_bridge.h). The game saves that by itself, so what it was is
// written into VINCO_GameMap.ini first, and given back when the row or the map goes off, when the menu goes, and at the next start after a crash.
namespace mm = vhminimap;
int g_minimap = 0;        // 0 off, 1 always, 2 only in a vehicle
bool g_mapHides = false;  // the game's own is switched off meanwhile
int g_mapGround = 0;      // 0 roads, 1 radar
int g_mapShape = 0;       // 0 round, 1 a square with round corners
int g_mapTurns = 0;       // with 0 where you look, 1 where you or your vehicle point, 2 not at all: north is up
int g_mapTilt = 1;        // 0 flat, 1 laid back while you drive, 2 always
int g_mapZoom = 2;        // 0 the nearest .. 4 the farthest
bool g_mapBySpeed = true, g_mapOnFoot = true, g_mapToTurn = true, g_mapInAir = true;  // what the zoom follows (minimap_follow.h)
int g_mapPeople = 1;      // 0 nobody, 1 who matters, 2 everybody near
bool g_mapCars = false, g_mapMarks = true, g_mapTurn = true, g_mapHeights = true, g_mapNames = true, g_mapLine = true, g_mapWater = true;
static_assert(static_cast<int>(mm::L_VINCO) == D_VINCO && static_cast<int>(mm::L_GAME_DARK) == D_GAME_DARK && static_cast<int>(mm::L_GAME_LIGHT) == D_GAME_LIGHT &&
              static_cast<int>(mm::L_CLEAR) == D_CLEAR && static_cast<int>(mm::L_GLASS) == D_GLASS && static_cast<int>(mm::L_PULSE) == D_PULSE &&
              static_cast<int>(mm::L_MODERN) == D_MODERN && static_cast<int>(mm::kLooks) == vhwlook::looksOf(W_MINIMAP) && !vhwlook::offered(W_MINIMAP, mm::L_SLATE));  // it keeps its look: Slate is not offered

// Microseconds a tick for questions about roads: until the streets next to you are known, and then. For water: a third of it.
constexpr float kMapEarly = 160.f, kMapEach = 80.f;
constexpr uint64_t kNodeNative = 0x34DBCCABDC3002B3ull, kHeightNative = 0x12754704D63DB404ull;

// A sign on its way: who or what it is, and where it goes.
struct MapThing {
    uint64_t key = 0;  // whose it is, from one reading to the next
    Entity on;         // it moves with this one
    mm::Sign sign;
    mm::Mover at;
    float z = 0.f;
    bool here = false;
};
void minimapThings(std::vector<MapThing>* out);                              // minimap_marks.inc: the markers of the mods
void minimapWaters(std::vector<std::pair<mm::Spot, bool>>* out);             // the same: places where we know whether there is water
void nearbyCarsShared(float radius, int max, std::vector<Entity>* out);      // the same: the scan the mods share
struct MapState {
    mm::Roads roads;
    mm::Water water;
    mm::WaterRule rule;
    std::vector<std::pair<mm::Spot, bool>> tries;  // still to be asked for the rule
    int judged = 0;                                // 1: there is a height that tells water from land, -1: there is none
    mm::Budget budget, waterBudget;
    mm::View view;
    mm::CalmSpot me;
    mm::Calm turn, look, body, metres;
    mm::Follow follow;
    mm::Crowd crowd;                      // which of the places have room
    std::vector<mm::CrowdMark> crowded;
    float tilt = 0.f, down = 0.f, reach = 0.f;
    std::vector<mm::Label> labels;
    std::vector<mm::NameOf> names;
    ULONGLONG at = 0, labelsAt = 0, listedAt = 0, readAt = 0, wideUntil = 0, lightAt = 0;
    uint32_t labelsOf = 0;
    float light = 1.f;
    std::vector<MapThing> things;
    int faults = 0;       // calls the game did not take
    uint64_t ticks = 0;   // in which the map was drawn
    float slowest = 0.f;  // microseconds, our own work of one tick
} g_map;
std::vector<Entity> g_sightOf;  // the officers who have you in view (wanted_widget.inc fills it)

double mapMicros() {
    static const double each = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1e6 / static_cast<double>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * each;
}
mm::Spot spotOf(const Vector3& v) { return {v.x, v.y}; }
mm::Spot wayOf(float degrees) {  // of a heading as the game counts them: 0 north, growing to the left
    const float h = degrees * 0.01745329f;
    return {-std::sin(h), std::cos(h)};
}

// ---- Asking the game ---------------------------------------------------------------------------------------------------------
// The nearest point of a road. False: none, or the game did not answer.
bool mapNode(mm::Spot at, float z, mm::Spot* where, float* height, mm::Spot* way) {
    alignas(16) float node[8] = {}, heading[8] = {};
    if (!vh::invoke<BOOL>(kNodeNative, Vector3{at.x, at.y, z}, node, heading, 1, 3.f, FALSE)) {
        if (vinco::lastCall != VINCO_CALL_DONE) ++g_map.faults;
        return false;
    }
    if (!std::isfinite(node[0]) || !std::isfinite(node[1]) || !std::isfinite(node[2]) || !std::isfinite(heading[0]) || (node[0] == 0.f && node[1] == 0.f)) return false;
    *where = {node[0], node[1]}, *height = node[2], *way = {-std::sin(heading[0]), std::cos(heading[0])};
    return true;
}
bool mapCanAsk() {
    static const bool there = nativeExists(kNodeNative) != FALSE;
    return there && g_map.faults < 6;
}
// As many questions as fit into this tick.
void mapAsk(mm::Spot focus, float z, float reach) {
    if (!mapCanAsk()) return;
    MapState& m = g_map;
    m.budget.tick(m.roads.known(focus, std::min(reach, 220.f)) < 0.95f ? kMapEarly : kMapEach);
    double spent = 0.0;
    int asked = 0;
    for (const int may = m.budget.may(); asked < may; ++asked) {
        const mm::Question q = m.roads.next(focus, z, reach);
        if (!q.what) break;
        const double from = mapMicros();
        if (q.what == mm::Question::NAME) {
            const uint32_t street = streetCodesAt(Vector3{q.at.x, q.at.y, q.z}).value_or(StreetCodes{}).road;
            spent += mapMicros() - from;
            m.roads.name(q, street, street ? mm::classOf(vhstreet::roadName(street)) : mm::LANE);
        } else {
            mm::Spot where, way;
            float height = 0.f;
            const bool found = mapNode(q.at, q.z, &where, &height, &way);
            spent += mapMicros() - from;
            m.roads.road(q, found, where, height, way);
        }
    }
    m.budget.told(asked, static_cast<float>(spent));
}
void mapAskWater(mm::Spot focus, float reach) {
    static const bool there = nativeExists(kHeightNative) != FALSE;
    MapState& m = g_map;
    if (!there || !g_mapWater || m.judged < 0) return;
    static bool listed = false;
    if (!listed) listed = true, minimapWaters(&m.tries);
    m.waterBudget.tick(kMapEach / 3.f);
    double spent = 0.0;
    int asked = 0;
    for (const int may = m.waterBudget.may(); asked < may; ++asked) {
        mm::Spot at;
        const bool trying = !m.judged && !m.tries.empty();
        if (trying) at = m.tries.back().first;
        else if (m.judged != 1 || !m.water.next(focus, reach, at)) break;
        const double from = mapMicros();
        const float height = PATHFIND::GET_APPROX_HEIGHT_FOR_POINT(at.x, at.y);
        spent += mapMicros() - from;
        if (vinco::lastCall != VINCO_CALL_DONE) return void(m.judged = -1), logLine("VINCO: minimap: the game does not answer how high the ground is: no water on it");
        if (!trying) {
            m.water.told(at, height);
            continue;
        }
        m.rule.told(m.tries.back().second, height), m.tries.pop_back();
        if (!m.tries.empty()) continue;
        m.judged = m.rule.judge() == 1 ? 1 : -1;
        char b[160];
        snprintf(b, sizeof(b), "VINCO: minimap: water: %zu known places asked, %s (height %.2f)", m.rule.answers(), m.judged == 1 ? "it is told from land, water is drawn" : "it cannot be told from land, none is drawn", m.rule.level());
        logLine(b);
    }
    m.waterBudget.told(asked, static_cast<float>(spent));
    static ULONGLONG built = 0;
    if (const ULONGLONG now = GetTickCount64(); m.judged == 1 && now - built > 500) built = now, m.water.build(focus, reach, m.rule.level());
}

// ---- Who and what is near ------------------------------------------------------------------------------------------------------
uint64_t mapKey(const Entity& e) { return (e.a * 0x9E3779B97F4A7C15ull ^ e.b) & 0x7FFFFFFFFFFFFFFFull; }
MapThing* mapThing(uint64_t key) {
    for (MapThing& t : g_map.things) if (t.key == key) return &t;
    return nullptr;
}
void mapAdd(MapThing now) {  // keeps the way of one that was there already
    now.here = true;
    if (MapThing* const was = mapThing(now.key)) {
        const mm::Mover at = was->at;
        const float shown = was->sign.shown, z = was->z;
        *was = std::move(now), was->at = at, was->sign.shown = shown;
        if (was->on.valid()) was->z = z;
        return;
    }
    now.sign.shown = g_motion ? 0.f : 1.f;
    g_map.things.push_back(std::move(now));
}
// Sorts out who is shown, and as what.
bool g_mapHunted = false;  // you are wanted, as the list last heard it (every 0.7 s): the blue of the map's rim asked the game in every frame
void mapList(float reach) {
    const Ped self = meNow(), other = otherCharacter();
    const Vehicle mine = carNow();
    const bool hunted = g_mapPeople && PLAYER::GET_PLAYER_WANTED_LEVEL(self) > 0, law = hunted || g_policeSight;
    g_mapHunted = hunted;
    for (MapThing& t : g_map.things) t.here = false;
    std::vector<Entity> found;
    if (g_mapPeople) nearbyPeopleShared(std::min(reach, 110.f), 40, &found);
    for (const Entity& e : found) {
        if (!e.valid() || e == self || !ENTITY::DOES_ENTITY_EXIST(e) || ENTITY::IS_ENTITY_DEAD(e)) continue;
        const bool rides = PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE) != FALSE;
        if (rides && mine.valid() && PED::GET_VEHICLE_PED_IS_USING(e, FALSE) == mine) continue;
        MapThing t;
        t.key = mapKey(e), t.on = e;
        if (isGuard(e) || e == other) t.sign.what = mm::FRIEND;
        else if (policePed(e)) {
            if (rides || (!law && g_mapPeople < 2)) continue;  // in a car: the car is shown
            t.sign.what = mm::OFFICER;
        } else if (PED::IS_PED_IN_COMBAT(e, self)) t.sign.what = mm::ENEMY;
        else if (g_mapPeople == 2 && !rides) t.sign.what = mm::PERSON;
        else continue;
        mapAdd(std::move(t));
    }
    found.clear();
    static const bool hasSiren = nativeExists(0x2BD8340A7E0612F6ull) != FALSE;
    if (g_mapCars || law) nearbyCarsShared(std::min(reach, 160.f), 32, &found);
    for (const Entity& e : found) {
        if (!e.valid() || e == mine || !ENTITY::DOES_ENTITY_EXIST(e)) continue;
        const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1);
        const bool police = driver.valid() ? policePed(driver) : hunted && hasSiren && VEHICLE::IS_VEHICLE_SIREN_ON(e) != FALSE;
        if (!g_mapCars && !(police && law)) continue;
        MapThing t;
        t.key = mapKey(e), t.on = e, t.sign.what = police && law ? mm::POLICE_CAR : mm::VEHICLE;
        mapAdd(std::move(t));
    }
    if (g_mapMarks) {
        std::vector<MapThing> marks;
        minimapThings(&marks);
        const mm::Spot here = g_map.view.me;
        for (MapThing& t : marks) t.at.read = t.on.valid() ? spotOf(ENTITY::GET_ENTITY_COORDS(t.on, FALSE)) : t.at.read;
        std::sort(marks.begin(), marks.end(), [&](const MapThing& a, const MapThing& b) { return mm::apart(a.at.read, here) < mm::apart(b.at.read, here); });
        // Only what you marked yourself waits at the edge, the nearest five of it; everything else is shown while it lies on the map.
        std::vector<mm::Waiting> yours;
        for (const MapThing& t : marks) {
            const MapThing* const was = t.sign.stays ? mapThing(t.key) : nullptr;
            if (t.sign.stays) yours.push_back({t.key, mm::apart(t.at.read, here), was && was->sign.stays});
        }
        mm::nearestWait(yours, 5);
        int others = 0;
        for (MapThing& t : marks) {
            if (t.sign.stays) t.sign.stays = std::any_of(yours.begin(), yours.end(), [&](const mm::Waiting& w) { return w.key == t.key && w.waits; });
            if (!t.sign.stays && ++others > 48) continue;
            if (g_nav.on && mm::apart(t.at.read, spotOf(g_nav.dest)) < 25.f) continue;  // the flag of your waypoint stands there
            mapAdd(std::move(t));
        }
    }
}
// Where they are now. Those that are no longer near fade away.
void mapRead(const Vector3& at, ULONGLONG now) {
    for (MapThing& t : g_map.things) {
        if (!t.here) continue;
        if (t.on.valid()) {
            if (!ENTITY::DOES_ENTITY_EXIST(t.on)) { t.here = false; continue; }
            const Vector3 p = ENTITY::GET_ENTITY_COORDS(t.on, FALSE);
            if (!vinco::finite(p)) continue;
            t.at.told(spotOf(p), now), t.z = p.z, t.sign.way = wayOf(headingDeg(t.on));
        } else t.at.told(t.at.read, now);
        const float above = t.z - at.z;
        t.sign.above = g_mapHeights && std::fabs(above) >= 3.5f && t.z != 0.f ? std::round(above) : 0.f;
        if (t.sign.what == mm::OFFICER) {
            t.sign.sees = g_policeSight && std::find(g_sightOf.begin(), g_sightOf.end(), t.on) != g_sightOf.end();
            t.sign.sight = g_policeSight ? kSightFar : 0.f;
        }
        t.sign.text = t.sign.what == mm::MARK && t.sign.stays ? navDistance(mm::apart(t.at.read, spotOf(at))) : std::string();
    }
}

// ---- Hiding the game's own --------------------------------------------------------------------------------------------------------
constexpr uint32_t kSmallMap = 0x75953D64;  // the game's setting "Small map": 0 on, 1 minimal, 2 off
mm::Lent g_mapLent;
int g_gameMap = -1;  // what it is now, -1 not known
std::filesystem::path mapNote() { return menuFile(L"VINCO_GameMap.ini"); }
void minimapHideTick() {
    static ULONGLONG next = 0;
    static bool looked = false;
    static int logs = 0;
    const ULONGLONG now = GetTickCount64();
    const bool hidden = g_hideGameHud || g_hideGameRadar;  // the picture of the map stands in the HUD's layer: a key prompt or a call brings it along unless it is off
    if (now < next || (looked && !g_minimap && !hidden && !g_mapLent.lent())) return;
    next = now + 500;
    double v = -1;
    g_gameMap = vhgame::get(kSmallMap, &v) ? static_cast<int>(v + 0.5) : -1;
    if (g_gameMap < 0) return;
    if (!looked) {
        looked = true;
        std::string text;
        const filecore::Read read = filecore::readWhole(mapNote(), text);
        const size_t at = text.find("small_map=");
        if (read == filecore::Read::done && at != std::string::npos) g_mapLent.found(text[at + 10] - '0');
        if (g_mapLent.lent()) ::vhfault::guard(::vhfault::Guard::gameMap), logLine("VINCO: minimap: the game's own map was still switched off by us from the last time");
    }
    const auto toLog = [](const char* what) {
        if (logs++ < 400) logLine((std::string("VINCO: gamehud: the small map: ") + what).c_str());
    };
    std::string why;
    const bool mission = missionMayRun();  // only the game's map has the markers of its missions
    switch (g_mapLent.step(((g_minimap && g_mapHides) || hidden) && !mission, g_gameMap)) {
        case mm::Lent::NOTE:
            if (!filecore::writeWhole(mapNote(), "; What the game's setting \"Small map\" was before VINCO hid it. VINCO gives it back and deletes this file.\nsmall_map=" + std::to_string(g_gameMap) + "\n"))
                return toLog("not hidden, because the note with its old setting cannot be written"), void(next = now + 60000);
            g_mapLent.before = g_gameMap, next = 0;
            break;
        case mm::Lent::HIDE:
            if (!vhgame::set(kSmallMap, mm::Lent::kOff, &why)) return toLog(("not hidden: " + why).c_str()), void(next = now + 3000);
            g_gameMap = mm::Lent::kOff;
            toLog("away, as if switched off in the game's settings");
            break;
        case mm::Lent::GIVE_BACK:
            if (!vhgame::set(kSmallMap, g_mapLent.before, &why)) return toLog(("not given back yet: " + why).c_str()), void(next = now + 1000);
            g_gameMap = g_mapLent.before;  // on the screen from now on, not only when it is read again in four seconds: the displays make room at once
            toLog(mission ? "back, a mission or the game does not say" : "back, no longer hidden"), next = now + 4000;  // the note stays until the game has saved it
            break;
        case mm::Lent::FORGET: {
            std::error_code ec;
            filecore::forget(mapNote()), std::filesystem::remove(mapNote(), ec);
            if (ec) return void(next = now + 5000);
            g_mapLent.found(-1);
            break;
        }
        case mm::Lent::NOTHING: break;
    }
}
// The menu goes (before vhgame::shutdown, which hands it to the game). The note stays: the next start sees that all is as it was, and deletes it.
void minimapStop() {
    if (g_mapLent.lent()) vhgame::set(kSmallMap, g_mapLent.before, nullptr);
}

// ---- The picture ---------------------------------------------------------------------------------------------------------------------
// The game's own is on the screen: neither the menu nor the game's settings hide it. It goes with the game's HUD.
bool gameMapShown() { return !(((g_hideGameRadar || g_hideGameHud) && !g_gameMapUp) || g_gameMap == mm::Lent::kOff); }
// The street and the next turn stand here only when no other widget has them.
bool mapLineShown() { return g_mapLine && homes().streetInMap; }
bool mapTurnShown() { return g_mapTurn && homes().turnInMap; }
float mapTall() { return mm::kTall + (mapLineShown() ? mm::kLineGap + mm::kLineTall : 0.f); }
void minimapBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_MINIMAP);
    w = mm::kTall * 9.f / 16.f * s, h = mapTall() * s;
    standAt(W_MINIMAP, w, h, x, y);
}
void mapRoute(mm::Scene& s) {
    if (!g_nav.on || ridingNow()) return;
    MapState& m = g_map;
    if (g_nav.haveRoute && g_nav.n >= 2) {
        if (!g_nav.offRoute) s.route.push_back(m.view.me);
        const float most = m.view.reach() * 1.2f;
        for (int i = g_nav.seg; i < g_nav.n; ++i) {
            if (g_nav.cum[i] <= g_nav.along + 2.f) continue;
            const mm::Spot p = spotOf(g_nav.pts[i]);
            if (!s.route.empty() && mm::apart(p, s.route.back()) < 2.f) continue;
            s.route.push_back(p);
            if (mm::apart(p, m.view.me) > most * 1.5f) break;
        }
        if (mapTurnShown() && !g_nav.offRoute && g_nav.turn >= 0 && g_nav.turnIn < 600.f) {
            const NavTurn& t = g_nav.turns[g_nav.turn];
            s.turnKind = t.kind, s.turnIn = navDistance(g_nav.turnIn);
            for (float a = std::max(t.along - 18.f, g_nav.along); a <= t.along + 28.f; a += 4.f) s.turn.push_back(spotOf(routeAt(a)));
        }
    }
}
// No place lies on another one: who gives way, and who stands for how many at the edge. The signs of S are those of g_map.things, then the goal.
void mapRoom(mm::Scene& s, float dt, bool jump) {
    MapState& m = g_map;
    const mm::Picture picture(s);
    m.crowded.clear();
    const auto keyOf = [&](size_t i) { return i < m.things.size() ? m.things[i].key : 1ull; };
    const auto place = [](const mm::Sign& g) { return g.what == mm::MARK || g.what == mm::PLACE || g.what == mm::GOAL; };
    for (size_t i = 0; i < s.signs.size(); ++i) {
        mm::CrowdMark one;
        if (!place(s.signs[i]) || s.signs[i].shown < 0.5f || !picture.spotOf(s.signs[i], one)) continue;
        one.key = keyOf(i), m.crowded.push_back(one);
    }
    m.crowd.settle(m.crowded, jump ? -1.f : dt);
    for (size_t i = 0; i < s.signs.size(); ++i) {
        if (!place(s.signs[i])) continue;
        const mm::Crowd::Room r = m.crowd.of(keyOf(i));
        s.signs[i].room = r.room, s.signs[i].more = r.more;
    }
}
// Everything that moves the picture, once a tick.
void mapTick(mm::Scene& s) {
    MapState& m = g_map;
    const ULONGLONG now = GetTickCount64();
    const bool back = !m.at || now - m.at > 1500;
    const float dt = back ? 0.f : static_cast<float>(now - m.at) / 1000.f;
    m.at = now, ++m.ticks;
    const Ped p = meNow();
    const Vehicle car = carNow();
    const Entity body = car.valid() ? Entity(car) : Entity(p);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(body, FALSE);
    if (!vinco::finite(at)) return;
    const float speed = ENTITY::GET_ENTITY_SPEED(body), kph = std::isfinite(speed) ? speed * 3.6f : 0.f;
    const float facing = headingDeg(body), yaw = CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f);
    static float ground = 0.f;  // the height of the road near you, for a flight
    const bool air = car.valid() && ENTITY::IS_ENTITY_IN_AIR(car) != FALSE;
    if (!air) ground = at.z;  // only while something touches it: it went up with the aircraft before, and the map never saw a flight
    const float height = at.z - ground;

    // The way it lies. A trembling hand does not make it tremble: less than a third of a pixel or of a degree is no movement.
    const bool northUp = g_mapTurns == 2, drives = car.valid() && !northUp;
    mm::FollowNow moment{kph, car.valid(), air, height, -1.f, now < m.wideUntil};
    if (g_nav.on && g_nav.haveRoute && !g_nav.offRoute && g_nav.turn >= 0 && !ridingNow()) moment.turnIn = g_nav.turnIn;
    const float zoom = m.follow.of(moment, {g_mapZoom, g_mapOnFoot, g_mapBySpeed, g_mapToTurn, g_mapInAir}, dt, back || !g_motion);
    const float tilt = northUp || g_mapTilt == 0 || (g_mapTilt == 1 && !car.valid()) ? 0.f : 1.f, down = drives ? 0.36f : 0.f;
    if (back || !g_motion) m.tilt = tilt, m.down = down;
    else m.tilt = mm::toward(m.tilt, tilt, 3.f, dt), m.down = mm::toward(m.down, down, 3.f, dt);
    if (std::fabs(m.tilt - tilt) < 0.01f) m.tilt = tilt;
    if (std::fabs(m.down - down) < 0.004f) m.down = down;
    m.view.metres = m.metres.of(zoom, zoom * 0.002f), m.view.tilt = m.tilt, m.view.down = m.down;
    m.view.me = m.me.of(spotOf(at), m.view.metres * 0.0022f);
    m.view.up = northUp ? mm::Spot{0.f, 1.f} : wayOf(m.turn.of(g_mapTurns == 1 ? facing : yaw, 0.3f));
    s.view = m.view, s.facing = wayOf(m.body.of(facing, 0.6f)), s.seeing = wayOf(m.look.of(yaw, 0.6f));

    // The ground: a little ahead of you first.
    const float reach = std::clamp(m.view.reach(), 160.f, 800.f);
    m.reach = reach;
    const mm::Spot focus = m.view.me + wayOf(facing) * std::min(std::max(0.f, kph / 3.6f) * 1.6f, reach * 0.35f);
    const double from = mapMicros();
    if (g_mapGround == 0) {
        VH_PERF_CALL("map.ask", mapAsk(focus, at.z, reach));
        VH_PERF_CALL("map.water", mapAskWater(focus, reach));
        VH_PERF_CALL("map.roads", m.roads.work(48));
    }
    s.radar = g_mapGround == 1 || !mapCanAsk();
    s.roads = &m.roads.roads(), s.water = g_mapWater && m.judged == 1 ? &m.water.shapes() : nullptr;

    // Who is there.
    {
        VH_PERF("map.people");
        if (back) m.things.clear(), m.listedAt = m.readAt = 0;
        if (now - m.listedAt >= 700) m.listedAt = now, m.readAt = 0, mapList(m.view.metres * 1.5f);
        if (now - m.readAt >= 200) m.readAt = now, mapRead(at, now);
        for (size_t i = 0; i < m.things.size();) {
            MapThing& t = m.things[i];
            t.sign.shown = !g_motion ? (t.here ? 1.f : 0.f) : std::clamp(t.sign.shown + (t.here ? dt / 0.25f : -dt / 0.35f), 0.f, 1.f);
            if (!t.here && t.sign.shown <= 0.f) {
                t = std::move(m.things.back()), m.things.pop_back();
                continue;
            }
            t.sign.at = g_motion ? t.at.now(now, dt) : t.at.read;
            s.signs.push_back(t.sign), ++i;
        }
    }
    if (g_nav.on) {
        mm::Sign goal;
        goal.what = mm::GOAL, goal.at = spotOf(g_nav.dest), goal.stays = true;
        goal.text = navDistance(g_nav.haveRoute ? g_nav.route : g_nav.straight);
        s.signs.push_back(goal);
    }
    mapRoom(s, dt, back || !g_motion);
    mapRoute(s);
    s.blue = (g_wa.stars > 0 || (g_mapPeople && g_mapHunted)) && (now / 380) % 2;

    // Names, four times a second.
    if (g_mapNames && !s.radar) {
        if (now - m.labelsAt >= 250) {
            m.labelsAt = now, m.labelsOf = m.roads.version();
            const auto wide = [](uint32_t c) {
                const char* const n = vhstreet::roadName(c);
                return n ? vhfont::width(n, mm::Picture::kNameTall) / (mm::kTall / 2.f) : 0.f;
            };
            m.labels = mm::labels(m.roads.roads(), m.view, s.square, m.labels, car.valid() ? 4 : 5, 0.10f, wide, mm::Picture(s).kept());
            m.names.clear();
            for (const mm::Label& l : m.labels) m.names.push_back({l.street, vhstreet::roadName(l.street)});
        }
        for (mm::Label& l : m.labels) mm::labelAngle(l, m.view);  // turns one over that would stand on its head
        s.labels = m.labels, s.names = m.names;
    }
    if (mapLineShown()) {
        streetRead();
        s.street = g_street.top(), s.area = g_street.below();
    }
    if (now - m.lightAt > 5000) {  // 1 by day, 0 at night, as the navigation widget has it
        const int hour = CLOCK::GET_CLOCK_HOURS();
        m.lightAt = now, m.light = hour >= 8 && hour < 18 ? 1.f : hour >= 20 || hour < 5 ? 0.f : 0.5f;
    }
    s.light = m.light;
    m.slowest = std::max(m.slowest, static_cast<float>(mapMicros() - from));
}
// The rings of the radar: two round numbers in your unit that fit.
void mapRings(mm::Scene& s) {
    const float unit = g_unit ? 0.9144f : 1.f;  // yards or metres
    static constexpr float kRound[] = {10.f, 20.f, 25.f, 50.f, 100.f, 200.f, 250.f, 500.f};
    float each = kRound[0];
    for (const float r : kRound) if (r * unit * 2.f <= s.view.metres * 1.05f) each = r;
    for (int i = 0; i < 2; ++i) s.ringAt[i] = each * unit * static_cast<float>(i + 1), s.ring[i] = navDistance(s.ringAt[i]);
}
void drawMinimap(bool preview) {
    if (!preview && (!g_minimap || g_open || screen() || g_widgetsHidden || !playing())) return;
    if (!preview) g_routeWantedAt = GetTickCount64();  // the navigation reads the route also with its banner off
    if (!appear(W_MINIMAP, preview || g_minimap == 1 || carNow().valid())) return;
    if (!preview) stir(W_MINIMAP);  // a map does not step back
    VH_PERF("map");
    float x, y, w, h;
    minimapBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_MINIMAP), W_MINIMAP);
    static mm::Scene s;  // its lists keep their room from one picture to the next
    s.route.clear(), s.turn.clear(), s.labels.clear(), s.names.clear(), s.signs.clear(), s.street.clear(), s.area.clear(), s.turnIn.clear(), s.turnKind = -1, s.blue = false, s.light = 1.f;
    s.look = g_style.design, s.square = g_mapShape == 1, s.radar = g_mapGround == 1;
    if (preview) {
        static const mm::Sample town;
        mm::sampleScene(s, town);
        s.turnIn = navDistance(130.f), s.signs.back().text = navDistance(640.f);  // in your unit; the last sign is the goal
        if (s.radar) s.labels.clear();
        if (!g_mapNames) s.labels.clear();
        if (!mapTurnShown()) s.turnKind = -1, s.turn.clear();
        if (mapLineShown()) s.street = "Shore Dr  /  5th St", s.area = "Ocean Beach, Vice Beach";
    } else mapTick(s);
    mapRings(s);
    s.x = xfX(x), s.y = xfY(y), s.tall = xfL(mm::kTall), s.op = g_style.op, s.textOp = g_style.text;
    mm::Picture(s).draw();
}

// ---- The rows ---------------------------------------------------------------------------------------------------------------------------
void minimapRows(std::vector<MenuRow>& add) {
    add.push_back(oneOf("Minimap", &g_minimap, {"Off", "Always", "Only in a vehicle"}).explain(
                            "A map of our own: the streets around you, your route with the next turn, your waypoint and the markers of the mods, "
                            "police, enemies and friends. It is drawn from what the game says about its roads while you play, no picture of the game "
                            "is used, so houses are missing. It fills up within seconds. Size, look and place: Arrange widgets. In testing."));
    add.push_back(onOff("Minimap: hide the game's own", &g_mapHides).explain(
                            "While our minimap is on, the game's setting Small map is Off. In a mission it comes back, because only the game's map has the mission's markers. What it was before is written down first and given back when you "
                            "switch this or our minimap off, when the menu goes, and at the next start should the game crash. On its own this row hides "
                            "nothing. In testing."));
    add.push_back(oneOf("Minimap: ground", &g_mapGround, {"Roads", "Radar"}).explain(
                            "Roads: streets, water where the game tells it from land, and street names. Radar: only rings with distances, the route and "
                            "who is near; it asks the game for no roads."));
    add.push_back(oneOf("Minimap: shape", &g_mapShape, {"Round", "Rounded square"}));
    add.push_back(oneOf("Minimap: turns with", &g_mapTurns, {"Where you look", "You or your vehicle", "North stays up"}).explain(
                            "What points up on the map. North stays up: it does not turn, and you turn on it."));
    add.push_back(oneOf("Minimap: laid back", &g_mapTilt, {"Never", "While driving", "Always"}).explain(
                            "The map leans away from you, so you see farther ahead. Not while north stays up."));
    add.push_back(oneOf("Minimap: zoom", &g_mapZoom, {"Closest", "Closer", "Normal", "Farther", "Farthest"}).explain(
                            "How much of the surroundings you see. Give this row a key in Settings to change it while you play."));
    add.push_back(onOff("Minimap: zoom by speed", &g_mapBySpeed).explain("The faster you are, the farther you see. It changes slowly, and a short stop does not change it."));
    add.push_back(onOff("Minimap: closer on foot", &g_mapOnFoot).explain("On foot the map comes closer: you see less far, but everything larger. OFF: as far as in a slow car."));
    add.push_back(onOff("Minimap: closer before a turn", &g_mapToTurn).explain("At the wheel, some seconds before the next turn of your route, the map comes closer, and goes back after it. In testing."));
    add.push_back(onOff("Minimap: wider in the air", &g_mapInAir).explain("In an aircraft: the higher you are, the farther you see. OFF: only by your speed."));
    add.push_back(buttonFor("Minimap: look around for 8 seconds", [] { g_map.wideUntil = GetTickCount64() + 8000; }).explain(
                            "Shows much more of the surroundings for a moment and then comes back by itself. Made for a key of its own."));
    add.push_back(oneOf("Minimap: people", &g_mapPeople, {"Nobody", "Who matters", "Everybody near"}).explain(
                            "Who matters: your guards and partner, whoever attacks you, and the police while they look for you. With Police sight on you also "
                            "see officers without a star, and where they look: red means that one sees you."));
    add.push_back(onOff("Minimap: vehicles", &g_mapCars).explain("Cars near you, lying as they stand. Police cars that are after you are shown without this row too."));
    add.push_back(onOff("Minimap: markers of the mods", &g_mapMarks).explain("Jobs, dates, shops and whatever else the mods mark, while they lie on the map. Only what you marked yourself waits at its edge: your waypoint and the nearest five of your own markers, with their distance."));
    add.push_back(onOff("Minimap: next turn", &g_mapTurn).explain("The next turn of your route with its distance, at the edge of the map. Not while somebody else drives, and not while the Navigation widget is on: that one has it."));
    add.push_back(onOff("Minimap: higher and lower", &g_mapHeights).explain("A small arrow beside people and markers that are a floor or more above or below you."));
    add.push_back(onOff("Minimap: street names", &g_mapNames).explain("Names along the streets on the map."));
    add.push_back(onOff("Minimap: street and district below", &g_mapLine).explain("The street you are on and the part of town, under the map. Not while Street names shows them at the compass."));
    add.push_back(onOff("Minimap: water", &g_mapWater).explain(
                            "Sea, lakes and canals. The game has a rough table of heights; the map first checks at places we know whether that table tells "
                            "water from land, and draws none if it does not. In testing."));
}
