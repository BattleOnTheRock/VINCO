// Release test, part "wholescene" (2026-12-26): a scene of a save, played without a save. Three of them: a busy pavement on foot, your car in
// traffic, and a chase with two stars. Each time you and everybody round you are read as the game reads them when it saves; then you go to the
// other end of the town until that place is empty, and come back on the way a load takes. Read is how long it stays dark, who is missing, who
// hangs, what they do three seconds later, and whether your health, your car's damage and its speed are those from before.
// Nothing is saved and nothing is loaded here: whether it also works after a REAL load is asked by hand (VINCO_SceneTest.txt, see scene.inc).
namespace vhrt {
struct Whole {
    bool on = false, stood = false, was = false, stars = false;
    int phase = 0, tries = 0;
    vhstart::Place you;
    vhwhole::Scene scene;
    std::string text;
    int postures = 0, named = 0, seen = 0, health = 0;
    double sum = 0.0;
} g_whole;
void wholeCopyGoes() {  // the copy of your car the way back made
    if (!vhback::g_along.valid() || vhback::g_along == g_car) return;
    Entity copy = std::exchange(vhback::g_along, Vehicle{});
    if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
    clearAway(copy);
}
void wholeEnd() {  // finish() calls it, too
    Whole& w = g_whole;
    if (!w.on) return;
    w.on = false;
    vhwhole::stop("the test ends");
    if (vhback::g_way.runs()) vhback::goBack("the test ends", {});
    vhback::g_wholeText.clear(), vhback::g_asLoad = false;
    vhwhole::g_thinTest = false, vhwhole::g_forced = w.was, vhwhole::g_stars = w.stars;
    dropStars();
    wholeCopyGoes();
}
void wholeTo(const char* say, Vector3 at, const char* name) {
    add(say, 60000, [at, name](ULONGLONG t) {
        if (t == 0) beginTeleport(at, name);
        if (t < 3000) return false;
        return g_tp.phase == 0;
    });
}
// Takes the scene, goes away, comes back. KIND names it in the log.
void addWholeRound(const std::string& kind, bool stars) {
    once("wholescene: " + kind + ": it is read", [kind, stars] {
        Whole& w = g_whole;
        const ULONGLONG from = clockNow();
        w.you = vhback::placeNow(true), w.scene = vhwhole::sceneNow();
        const int noName = vhwhole::g_report.missing;
        int poses = 0;
        for (const vhwhole::Person& p : w.scene.people) poses += p.does == vhwhole::POSES;
        w.text = vhwhole::write(w.scene), w.stood = w.scene.any && w.you.any;
        vhwhole::g_stars = stars;
        line("wholescene: " + kind + ": " + (w.scene.any ? vhwhole::words(w.scene) : std::string("nothing could be read: a mission or a scene of the game runs")) +
             fmt("; %d postures have a name, %d have none; %.0f ms, %zu letters", poses, noName, static_cast<double>(clockNow() - from), w.text.size()));
        w.postures += poses + noName, w.named += poses;
    });
    shot("wholescene-" + kind + "-then", [] { return g_whole.stood; });
    once("wholescene: away", [] {
        dropStars();
        if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        if (g_car.valid()) clearAway(g_car);
        g_whole.health = ENTITY::GET_ENTITY_HEALTH(me());
    });
    wholeTo("wholescene: the other end of the town", travelGoal<travelGoalAt("Ocean Beach")>(), "Ocean Beach");
    wait(6000, "wholescene: the place empties");
    add("wholescene: " + kind + ": back into it", 90000, [kind](ULONGLONG t) {
        Whole& w = g_whole;
        if (!w.stood) return true;
        if (t == 0) {
            w.scene.stamp = vhwhole::stampNow();  // the clock went on meanwhile, and no save was loaded
            vhback::g_wholeText = vhwhole::write(w.scene), vhback::g_asLoad = true, vhwhole::g_report = {};
            vhback::begin(w.you, 0, true);
            return false;
        }
        return !vhback::g_way.runs() && (vhwhole::g_report.shown || vhwhole::g_report.over);
    });
    wait(stars ? vhwhole::Build::kStarsAfter + 1500ull : 1200ull, "wholescene: the light");  // the stars come after the light
    shot("wholescene-" + kind + "-again", [] { return vhwhole::g_report.shown; });
    if (stars) {                                      // the patrol car is behind you: the camera looks at it, or nobody sees its lights
        add("wholescene: a look at the patrol car", 3000, [](ULONGLONG t) {
            if (!vhwhole::g_report.shown) return true;
            for (size_t i = 0; i < g_whole.scene.cars.size() && i < std::size(vhwhole::g_cars); ++i) {
                const Entity& v = vhwhole::g_cars[i];
                if (g_whole.scene.cars[i].worn.siren != 1 || !v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
                const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE), b = ENTITY::GET_ENTITY_COORDS(v, FALSE);
                const float to = std::atan2(-(b.x - a.x), b.y - a.y) - ENTITY::GET_ENTITY_HEADING(me());
                vh::invoke<void>(0x19A22EB794602C16ull, std::remainder(to, 6.2831853f), 0.f);  // the camera, at once: heading beside yours, pitch
                if (t >= 400) line(fmt("wholescene: the patrol car is %.1f m from you", static_cast<double>(std::hypot(b.x - a.x, b.y - a.y))));
                return t >= 400;
            }
            return line("wholescene: no patrol car of ours to look at"), true;
        });
        shot("wholescene-" + kind + "-patrol", [] { return vhwhole::g_report.shown; });
        once("wholescene: the camera back", [] { if (g_whole.stood) vh::invoke<void>(0x19A22EB794602C16ull, 0.f, 0.f); });
    }
    add("wholescene: " + kind + ": what became of it", 45000, [kind, stars](ULONGLONG t) {
        Whole& w = g_whole;
        // The stars are counted for ten seconds, then they go: after 28 s the game arrested you itself and took $15,000 (2026-12-27, 02:57).
        static int most = 0;
        static bool counted = false;
        if (t == 0) most = 0, counted = !stars || !w.stood;
        if (!counted) {
            const int now = static_cast<int>(PLAYER::GET_PLAYER_WANTED_LEVEL(me()));
            most = std::max(most, now);
            if (t >= 10000 || vhwhole::g_report.over) counted = true, line(fmt("wholescene: the stars: %d in the scene, %d now, %d at most in these %.0f seconds", w.scene.stars, now, most, static_cast<double>(t) / 1000.0)), dropStars();
        }
        const std::string name = "The whole scene, " + kind;
        if (!w.stood) return result(SKIP, name, "nothing could be read there"), true;
        const auto& r = vhwhole::g_report;
        if (!r.over && t < 42000) return false;
        vhback::g_wholeText.clear(), vhback::g_asLoad = false;
        const int came = r.cars + r.people + r.already;
        const bool good = r.shown && r.noted && r.ms <= 12000 && came * 10 >= r.noted * 7;
        line(fmt("measure: M%d %s %s: %d noted, %d vehicles and %d people made, %d there by themselves, %d missing, dark for %.1f s, %d of %d postures held", g_round.now,
                 !r.shown && !r.noted ? "open" : good ? "yes" : "no", kind.c_str(), r.noted, r.cars, r.people, r.already, r.missing, static_cast<double>(r.ms) / 1000.0, r.standing, r.postures));
        const vhstart::Place is = vhback::placeNow(false);
        line("wholescene: " + kind + ": you then: " + vhback::youWords(w.you) + "; now: " + vhback::youWords(is));
        if (w.you.car) line("wholescene: " + kind + ": your car then: " + vhback::wornWords(w.you.worn) + "; now: " + (is.car ? vhback::wornWords(is.worn) : std::string("you sit in none")));
        result(!r.noted ? SKIP : good ? LOOK : FAIL, name, r.why.empty() ? fmt("%d of %d are there after %.1f s", came, r.noted, static_cast<double>(r.ms) / 1000.0) : r.why);
        return true;
    });
}
// How many vehicles and people come new within 60 m in fifteen seconds, as it is and with the streets kept empty.
void addWholeRefill(bool thin) {
    add(thin ? "wholescene: who comes while the streets are kept empty" : "wholescene: who comes by himself", 20000, [thin](ULONGLONG t) {
        static std::vector<Entity> known;
        static int came[2];
        static ULONGLONG next = 0;
        if (t == 0) known.clear(), came[0] = came[1] = 0, next = 0, vhwhole::g_thinTest = thin;
        if (t < next) return false;
        const bool first = next == 0;
        next = t + 500;
        for (int people = 0; people < 2; ++people) {
            std::vector<Entity> now;
            if (people) g_luaGame.nearbyPeople(60.f, 64, &now); else g_luaGame.nearbyVehicles(60.f, 64, &now);
            for (const Entity& e : now) if (std::find(known.begin(), known.end(), e) == known.end()) known.push_back(e), came[people] += first ? 0 : 1;
        }
        if (t < 15000) return false;
        vhwhole::g_thinTest = false;
        line(fmt("wholescene: refill: %d vehicles and %d people came new within 60 m in 15 s, %s", came[0], came[1], thin ? "with the streets kept empty" : "as it is"));
        return true;
    });
}
void wholeOnRoad(const char* say) {  // the test car in the lane, you at its wheel
    add(say, 20000, [](ULONGLONG t) {
        static Vector3 road;
        if (t == 0) {
            alignas(16) float node[8] = {}, way[8] = {};
            if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(here(), reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(way[0])) return true;
            road = vec(node[0], node[1], node[2] + 0.5f);
            wholeCopyGoes();
            if (g_car.valid()) clearAway(g_car);
            g_car = Vehicle{};
            if (!spawnVehicle(0x1E4C5B339626C217ull, road, way[0], &g_car) || !g_car.valid()) return line("wholescene: no test car"), true;
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            PHYSICS::ACTIVATE_PHYSICS(g_car);
            PED::SET_PED_INTO_VEHICLE(me(), g_car, -1);
            VEHICLE::SET_VEHICLE_ENGINE_ON(g_car, TRUE, TRUE, FALSE);
            return false;
        }
        return t > 2500;
    });
}
void addWhole() {
    if (rehearsal()) return once("wholescene", [] { result(SKIP, "The whole scene of a save", "only in the game"); });
    once("wholescene: begin", [] {
        Whole& w = g_whole;
        w = {}, w.on = true, w.was = vhwhole::g_forced, w.stars = vhwhole::g_stars;
        vhwhole::g_forced = true;
        setMenuOpen(false);
        if (!g_allowLibrarySpawn) line("wholescene: experimental spawning is off: only you come back");
    });
    byDay();
    const Vector3 town = vec(kDowntown[0], kDowntown[1], 0.f);
    wholeTo("wholescene: a street in the town", town, "Downtown Metro Station");
    wait(9000, "wholescene: the street fills");
    for (int i = 0; i < 4; ++i) {  // how many of the postures round you have a name
        once("wholescene: the postures", [] {
            Whole& w = g_whole;
            const vhwhole::Scene s = vhwhole::sceneNow();
            const int noName = vhwhole::g_report.missing;
            for (const vhwhole::Person& p : s.people) w.named += p.does == vhwhole::POSES, w.postures += p.does == vhwhole::POSES, w.seen += p.does == vhwhole::STANDS;
            w.postures += noName;
        });
        wait(3000, "wholescene: others pass");
    }
    addWholeRefill(false), addWholeRefill(true);
    addWholeRound("on foot", false);
    wholeTo("wholescene: the street again", town, "Downtown Metro Station");
    wait(6000, "wholescene: the street fills");
    wholeOnRoad("wholescene: your car in traffic");
    once("wholescene: a used car, and it goes", [] {
        if (!g_car.valid()) return;
        VEHICLE::SET_VEHICLE_DIRT_LEVEL(g_car, 1.f);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_car, 12.f, FALSE);
    });
    wait(500, "wholescene: it goes");
    addWholeRound("the drive", false);
    wholeTo("wholescene: the street once more", town, "Downtown Metro Station");
    wait(6000, "wholescene: the street fills");
    wholeOnRoad("wholescene: your car for the chase");
    add("wholescene: two stars, and the police come", 40000, [](ULONGLONG t) {
        if (t == 0) g_lua.event("police_called", "{}"), PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2);  // no witness is asked
        if (t < 10000) return false;
        std::vector<Entity> near_;
        g_luaGame.nearbyPeople(vhwhole::kReach, 24, &near_);
        return t > 35000 || std::any_of(near_.begin(), near_.end(), [](const Entity& e) { return policePed(e); });
    });
    addWholeRound("the chase", true);
    once("wholescene: end", [] {
        const Whole& w = g_whole;
        line(fmt("wholescene: postures: %d of %d have a name, %d people just stood", w.named, w.postures, w.seen));
        wholeEnd();
    });
}
}  // namespace vhrt
