// Release test, part "minimap" (2026-12-24): our own minimap (menu/minimap_widget.inc) once in the game. What a question about the roads
// costs, how long the map takes to fill and whether it keeps to its share of a tick, whether the game tells water from land, what three
// natives nobody has tried answer (one of them could give many points of roads at once), the game's own map hidden and given back, whether
// the route is still read meanwhile, and a picture of every skin. TEMPORARY, goes before the release with the rest of it (release_test.h).
namespace vhrt {
struct MinimapRun {
    bool set = false;
    int design = 0;
    vhgs::Place place;
    std::vector<double> nodes, names;  // microseconds
    int found = 0, asked = 0, gameMap = -1;
    int wet[2] = {}, dry[2] = {};  // the native for water: yes, no
} g_mmRun;
#define VH_IN " \xE2\x80\xBA "
#define VH_MAP(row) "View" VH_IN row
constexpr const char* kMapOff[] = {VH_MAP("Minimap: zoom by speed"), VH_MAP("Minimap: next turn"), VH_MAP("Minimap: higher and lower"), VH_MAP("Minimap: street names"),  // off for the bare picture
                                   VH_MAP("Minimap: street and district below"), VH_MAP("Minimap: water"), VH_MAP("Minimap: closer before a turn")};
// However the run ends (finish() calls it). The rows too: this part presses them without rowsBegin(), so nothing else puts them back.
// Until 2026-12-26 only the last step did, and a stop before it left your minimap rows as the test had set them.
void minimapEnd() {
    if (!g_mmRun.set) return;
    vhports::wfix::g_missionTest = -2;
    for (const char* k : kMapOff) putBack(k);
    for (const char* k : {VH_MAP("Minimap: vehicles"), VH_MAP("Minimap: hide the game's own"), VH_MAP("Minimap: ground"), VH_MAP("Minimap")}) putBack(k);
    vhgs::designOf(vhgs::W_MINIMAP) = g_mmRun.design, vhgs::g_place[vhgs::W_MINIMAP] = g_mmRun.place, vhgs::standsAgain();
    vhgs::g_map.wideUntil = 0;
    g_mmRun = MinimapRun{};
}
struct Spread { double middle = 0, worst = 0, sum = 0; };
Spread spreadOf(std::vector<double> v) {
    if (v.empty()) return {};
    std::sort(v.begin(), v.end());
    Spread s;
    for (const double x : v) s.sum += x;
    s.middle = v[v.size() / 2], s.worst = v.back();
    return s;
}
// In the rehearsal nobody plays, so the widget does not run: the same work once by hand.
void minimapByHand() {
    const Vector3 at = here();
    vhgs::mapAsk({at.x, at.y}, at.z, 260.f), vhgs::g_map.roads.work(200);
}
void addMinimap() {
    once("minimap: ready", [] {
        g_mmRun = MinimapRun{};
        g_mmRun.set = true, g_mmRun.design = vhgs::designOf(vhgs::W_MINIMAP), g_mmRun.place = vhgs::g_place[vhgs::W_MINIMAP];
        vhgs::g_place[vhgs::W_MINIMAP] = {}, vhgs::standsAgain();
        setMenuOpen(false);
        for (const char* k : {VH_MAP("Minimap: hide the game's own"), VH_MAP("Minimap: vehicles")}) press(k, 0);
        if (!vhgs::mapCanAsk()) result(FAIL, "Minimap: the game's roads", "this game does not answer where the nearest road is: only the radar is left");
    });
    // Ten questions of each kind a tick, all round you up to 600 m away: what does one take.
    add("minimap: what a question costs", 15000, [](ULONGLONG) {
        MinimapRun& r = g_mmRun;
        if (!vhgs::mapCanAsk()) return true;
        const Vector3 at = here();
        for (int i = 0; i < 10; ++i, ++r.asked) {
            const float a = static_cast<float>(r.asked) * 2.39996f, far_ = 600.f * std::sqrt(static_cast<float>(r.asked % 400) / 400.f);
            vhminimap::Spot where{}, way{};
            float z = 0.f;
            double from = vhgs::mapMicros();
            const bool found = vhgs::mapNode({at.x + std::cos(a) * far_, at.y + std::sin(a) * far_}, at.z, &where, &z, &way);
            r.nodes.push_back(vhgs::mapMicros() - from);
            if (!found) continue;
            ++r.found;
            from = vhgs::mapMicros();
            vhgs::streetCodesAt(vec(where.x, where.y, z));
            r.names.push_back(vhgs::mapMicros() - from);
        }
        if (r.asked < 400) return false;
        const Spread n = spreadOf(r.nodes), s = spreadOf(r.names);
        result(n.middle <= 30.0 && s.middle <= 30.0 ? PASS : n.middle <= 120.0 ? LOOK : FAIL, "Minimap: what a question costs",
               fmt("nearest road: %.1f us in the middle, %.0f at worst, %.1f on average, %d of %d found; its street: %.1f in the middle, %.0f at worst. The map plans with 12", n.middle, n.worst,
                   n.sum / static_cast<double>(std::max(1, r.asked)), r.found, r.asked, s.middle, s.worst));
        return true;
    });
    // The map from nothing, where you stand.
    add("minimap: it fills up", 60000, [](ULONGLONG t) {
        auto& m = vhgs::g_map;
        if (t == 0) {
            press(VH_MAP("Minimap"), 1), press(VH_MAP("Minimap: ground"), 0);
            m.roads.clear(), m.budget.forgetNumbers(), m.slowest = 0.f;
        }
        if (rehearsal()) minimapByHand();
        const Vector3 at = here();
        const float known = m.roads.known({at.x, at.y}, rehearsal() ? 200.f : std::min(m.reach, 400.f));
        if ((known < 0.97f || t < 1000) && t < 55000) return false;
        const uint64_t ticks = std::max<uint64_t>(1, m.budget.ticks());
        const double each = m.budget.time() / static_cast<double>(ticks);
        size_t named = 0;
        for (const auto& n : m.roads.nodes()) named += n.used && n.street != 0;
        result(known < 0.97f || m.roads.roads().empty() ? FAIL : each <= vhgs::kMapEarly * 1.15 ? PASS : LOOK, "Minimap: it fills up",
               fmt("%.0f %% of the ground asked after %.1f s: %llu questions, %.0f us a tick (%.0f planned), %.0f at worst; %zu points, %zu with a street, %zu roads; our own work at worst %.0f us a tick; %d not taken",
                   known * 100.f, static_cast<double>(t) / 1000.0, static_cast<unsigned long long>(m.budget.asked()), each, vhgs::kMapEarly, m.budget.worst(), m.roads.live(), named, m.roads.roads().size(),
                   m.slowest, m.faults));
        m.budget.forgetNumbers(), m.slowest = 0.f;
        return true;
    });
    add("minimap: ten seconds of calm", 12000, [](ULONGLONG t) {
        const auto& m = vhgs::g_map;
        if (rehearsal()) minimapByHand();
        if (t < (rehearsal() ? 500u : 10000u)) return false;
        const double each = m.budget.ticks() ? m.budget.time() / static_cast<double>(m.budget.ticks()) : 0.0;
        result(each <= vhgs::kMapEach * 1.15 ? PASS : LOOK, "Minimap: when all is known",
               fmt("%llu more questions in ten seconds, %.0f us in a tick with some; all of the map's work at worst %.0f us a tick", static_cast<unsigned long long>(m.budget.asked()), each, m.slowest));
        return true;
    });
    // Does the table of heights tell sea from land; and the native that knows the water near you, does it know the far one too.
    add("minimap: water", 20000, [](ULONGLONG t) {
        MinimapRun& r = g_mmRun;
        static std::vector<std::pair<vhminimap::Spot, bool>> spots;
        static vhminimap::WaterRule rule;
        if (t == 0) spots.clear(), rule = vhminimap::WaterRule{}, vhgs::minimapWaters(&spots);
        const bool height = nativeExists(vhgs::kHeightNative) != FALSE, water = nativeExists(0x5D9D3FC0230C96F5ull) != FALSE;
        for (int i = 0; i < 4 && !spots.empty(); ++i, spots.pop_back()) {
            const auto [at, wet] = spots.back();
            if (height) {
                const float z = PATHFIND::GET_APPROX_HEIGHT_FOR_POINT(at.x, at.y), floor_ = PATHFIND::GET_APPROX_FLOOR_FOR_POINT(at.x, at.y);
                if (vinco::lastCall == VINCO_CALL_DONE) rule.told(wet, z);
                line(fmt("minimap: %s at %.0f %.0f: height %.2f, floor %.2f", wet ? "water" : "street", at.x, at.y, z, floor_));
            }
            Out<float> cell;
            if (water) ++(wet ? r.wet : r.dry)[WATER::GET_WATER_HEIGHT_NO_WAVES(vec(at.x, at.y, 3.f), cell.cell()) != FALSE ? 0 : 1];
        }
        if (!spots.empty()) return false;
        const int judged = rule.judge();
        result(judged == 1 ? PASS : judged ? LOOK : SKIP, "Minimap: water told from land",
               fmt("%zu answers of the table of heights, %s %.2f; the native for water says yes at %d of %d waters and at %d of %d streets", rule.answers(), judged == 1 ? "a height that parts them:" : "no height parts them,",
                   rule.level(), r.wet[0], r.wet[0] + r.wet[1], r.dry[0], r.dry[0] + r.dry[1]));
        return true;
    });
    // One native could give the first, second, third nearest point of a road: then fewer questions would do. Room for 64 bytes each.
    once("minimap: many points at once", [] {
        constexpr uint64_t kNth = 0x58088992BEEB1557ull, kWhere = 0xDB211E0471728D00ull;
        if (!nativeExists(kNth) || !nativeExists(kWhere)) return result(SKIP, "Minimap: the second nearest road", "the natives are not there");
        const Vector3 at = here();
        std::set<int> ids;
        int near_ = 0;
        for (int i = 1; i <= 8; ++i) {
            alignas(16) float a[16] = {}, b[16] = {}, p[16] = {};
            const int id = vh::invoke<int>(kNth, at, i, a, b, 1, 3.f, FALSE);
            const int state = vinco::lastCall;
            if (state != VINCO_CALL_DONE) return result(LOOK, "Minimap: the second nearest road", fmt("the game did not take the call (%d)", state));
            if (id) vh::invoke<void>(kWhere, id, p);
            const bool good = id && std::isfinite(p[0]) && std::isfinite(p[1]) && (p[0] != 0.f || p[1] != 0.f);
            if (good) ids.insert(id), near_ += distanceBetween(vec(p[0], p[1], p[2]), at) < 600.f;
            line(fmt("minimap: road point number %d: id %d at %.1f %.1f %.1f; first %.2f %.2f, second %.2f %.2f", i, id, p[0], p[1], p[2], a[0], a[1], b[0], b[1]));
        }
        result(ids.size() >= 6 && near_ >= 6 ? PASS : LOOK, "Minimap: the second nearest road", fmt("%zu different points for the numbers 1 to 8, %d of them near you%s", ids.size(), near_, ids.size() >= 6 && near_ >= 6 ? ": the map can ask for them in one go" : ""));
    });
    if (!rehearsal()) mapGoal("minimap: a destination on the game's map");
    wait(1500, "minimap: the map of the pause menu is gone");
    // The game's own map off, as if in its settings, and on again.
    add("minimap: the game's own away", 9000, [](ULONGLONG t) {
        double now = -1;
        const bool read = vhgame::get(vhgs::kSmallMap, &now);
        if (t == 0) {
            if (!read) return result(rehearsal() ? SKIP : FAIL, "Minimap: hide the game's own", "the game's setting Small map cannot be read"), true;
            g_mmRun.gameMap = static_cast<int>(now + 0.5);
            press(VH_MAP("Minimap: hide the game's own"), 1);
        }
        if (g_mmRun.gameMap < 0) return true;
        const bool off = static_cast<int>(now + 0.5) == vhminimap::Lent::kOff;
        if ((!off || t < 2500) && t < 7500) return false;
        std::error_code ec;
        const bool note = std::filesystem::exists(vhgs::mapNote(), ec);
        const bool yours = g_mmRun.gameMap == vhminimap::Lent::kOff;  // it was off before: nothing to hide, and no note
        result(off && note != yours ? PASS : FAIL, "Minimap: hide the game's own", fmt("the setting was %d, now %.0f; the note with the old one is %s", g_mmRun.gameMap, now, note ? "there" : "not there"));
        return true;
    });
    wait(1200, "minimap: is the game's own gone");
    shot("minimap-the-games-own-away");
    // A mission begins: only the game's map has its markers, so it has to come back by itself, and to go again afterwards.
    for (const bool runs : {true, false}) {
        const std::string name = runs ? "Minimap: the game's own is back in a mission" : "Minimap: and goes again after it";
        add(runs ? "minimap: as in a mission" : "minimap: the mission is over", 14000, [runs, name](ULONGLONG t) {
            if (g_mmRun.gameMap < 0) return true;
            if (t == 0) vhports::wfix::g_missionTest = runs ? 1 : -2;
            double now = -1;
            vhgame::get(vhgs::kSmallMap, &now);
            const bool good = static_cast<int>(now + 0.5) == (runs ? g_mmRun.gameMap : static_cast<int>(vhminimap::Lent::kOff));
            if (!good && t < 12000) return false;
            result(good ? PASS : FAIL, name, fmt("the setting is %.0f after %.1f s, it was %d before all this", now, static_cast<double>(t) / 1000.0, g_mmRun.gameMap));
            return true;
        });
        wait(1200, "minimap: the game draws it");
        if (runs) shot("minimap-in-a-mission");
    }
    // Asked at the wheel: on foot the game made no route in either of the two runs that looked (2026-12-24 and 25).
    if (!rehearsal()) takeCar("minimap: a car for the route", true);
    add("minimap: the route meanwhile", 12000, [](ULONGLONG t) {
        const char* const name = "Minimap: the route with the game's own map away";
        const auto& n = vhgs::g_nav;
        vhgs::g_routeWantedAt = GetTickCount64();  // it is read with the navigation widget off, too
        if (!n.haveRoute && t < 9000) return false;
        if (!n.on) result(rehearsal() ? SKIP : LOOK, name, "there is no waypoint: the test could not set one (\"map: a destination\" in the log)");
        else result(n.haveRoute ? PASS : LOOK, name, n.haveRoute ? fmt("%d points, %.0f m, %d turns after %.1f s", n.n, n.length, n.turnCount, static_cast<double>(t) / 1000.0) : std::string("no route, only the direction") + (myVehicle().valid() ? ", at the wheel" : ", on foot"));
        return true;
    });
    shot("minimap-with-a-route", [] { return vhgs::g_nav.on; });
    add("minimap: the game's own back", 14000, [](ULONGLONG t) {
        if (t == 0) press(VH_MAP("Minimap: hide the game's own"), 0);
        if (g_mmRun.gameMap < 0) return true;
        double now = -1;
        vhgame::get(vhgs::kSmallMap, &now);
        std::error_code ec;
        const bool back = static_cast<int>(now + 0.5) == g_mmRun.gameMap, note = std::filesystem::exists(vhgs::mapNote(), ec);
        if ((!back || note) && t < 12000) return false;
        result(back && !note ? PASS : FAIL, "Minimap: the game's own given back", fmt("the setting is %.0f, it was %d; the note is %s", now, g_mmRun.gameMap, note ? "still there" : "gone"));
        return true;
    });
    add("minimap: the route with the game's own map there", 12000, [](ULONGLONG t) {  // is it the hidden map that costs the route?
        const auto& n = vhgs::g_nav;
        vhgs::g_routeWantedAt = GetTickCount64();
        if (!n.on) return true;
        if (t < 2000 || (!n.haveRoute && t < 9000)) return false;
        result(n.haveRoute ? PASS : LOOK, "Minimap: the route with the game's own map there", (n.haveRoute ? fmt("%d points, %.0f m", n.n, n.length) : std::string("no route either")) + (myVehicle().valid() ? ", at the wheel" : ", on foot"));
        return true;
    });
    once("minimap: the destination goes", mapGoalAway);
    if (!rehearsal()) leaveCar(true);
    // At the wheel: new ground all the time. Does it keep up, and does it keep to its share of the time.
    if (!rehearsal()) {
        takeCar("minimap: a car", true);
        for (int part = 0; part < 2; ++part) {
            add(part ? "minimap: driving on" : "minimap: driving", 16000, [part](ULONGLONG t) {
                static float far_ = 0.f, least = 1.f, fast = 0.f;
                static Vector3 last{};
                auto& m = vhgs::g_map;
                if (const std::string why = needCar(); !why.empty()) return part ? true : (result(SKIP, "Minimap: at the wheel", why), true);
                const Vector3 at = here();
                if (t == 0 && !part) {
                    far_ = fast = 0.f, least = 1.f, last = at;
                    m.budget.forgetNumbers(), m.slowest = 0.f;
                    TASK::TASK_VEHICLE_DRIVE_WANDER(me(), myVehicle(), 16.f, 786603, FALSE);
                }
                far_ += distanceBetween(at, last), last = at, fast = std::max(fast, ENTITY::GET_ENTITY_SPEED(myVehicle()));
                if (t > 4000) least = std::min(least, m.roads.known({at.x, at.y}, 150.f));
                if (t < 13000) return false;
                if (!part) return true;
                const double each = m.budget.ticks() ? m.budget.time() / static_cast<double>(m.budget.ticks()) : 0.0;
                result(far_ < 60.f ? LOOK : least < 0.8f || each > vhgs::kMapEarly * 1.15 ? FAIL : PASS, "Minimap: at the wheel",
                       fmt("%.0f m driven, up to %.0f m/s; of the ground within 150 m at least %.0f %% was known; %.0f us a tick for questions, %.0f at worst; our own work at worst %.0f us a tick; %zu roads",
                           far_, fast, least * 100.f, each, m.budget.worst(), m.slowest, m.roads.roads().size()));
                TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), 0.f, FALSE);
                return true;
            });
            shot(part ? "minimap-driving-later" : "minimap-driving", [] { return myVehicle().valid(); });
        }
        leaveCar(true);
    }
    // How it looks.
    for (int d = 0; d < vhwlook::kLooks; ++d) {
        if (!vhwlook::offered(vhgs::W_MINIMAP, d)) continue;
        once(std::string("minimap: ") + vhwlook::kAll[d].name, [d] { vhgs::designOf(vhgs::W_MINIMAP) = d; });
        wait(700, "minimap: the skin");
        shot("minimap-skin-" + std::to_string(d));
    }
    once("minimap: your skin", [] {
        vhgs::designOf(vhgs::W_MINIMAP) = g_mmRun.design;
        result(LOOK, "Minimap: its skins", "a picture each: do the streets lie where the streets are, and do the names fit them");
    });
    for (const char* k : {VH_MAP("Minimap: shape"), VH_MAP("Minimap: turns with"), VH_MAP("Minimap: laid back"), VH_MAP("Minimap: ground")}) look(k, 1, -1, 900);
    look(VH_MAP("Minimap: zoom"), 0, -1, 2500);
    look(VH_MAP("Minimap: people"), 2, 2, 1500);
    for (const char* k : {VH_MAP("Minimap: vehicles"), VH_MAP("Minimap: markers of the mods")}) look(k, 1, 1, 1500);
    add("minimap: every row off", 4000, [](ULONGLONG t) {
        if (t == 0) {
            int there = 0;
            for (const char* k : kMapOff) there += press(k, 0);
            press(VH_MAP("Minimap: look around for 8 seconds"));
            result(there == static_cast<int>(std::size(kMapOff)) && vhgs::g_map.wideUntil > GetTickCount64() ? PASS : FAIL, "Minimap: the rows", fmt("%d of %zu switched off, and the wide look begun", there, std::size(kMapOff)));
        }
        return t >= 2000;
    });
    shot("minimap-bare-and-wide");
    once("minimap: as before", [] { minimapEnd(); });
}
#undef VH_MAP
#undef VH_IN
}  // namespace vhrt
