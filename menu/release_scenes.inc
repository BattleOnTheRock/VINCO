// Release test, the words "sceneoften", "scenecars" and "sceneseats" (2026-12-27): the crash of 11:43:24 once more, by the scene's own code. Changing
// the parts of cars again and again did not bring it (release_carparts.inc: 345 cars, 682 changes, two models). What those cars never had: they were
// not the street's own, of all its models; no dirt, doors or windows of the save were given to them; the next one was not asked for while the last one
// got its parts; the town was not still coming in round them after a jump; nobody was put into them, nobody drove off, and none was deleted with
// somebody in it. Here vhwhole::start() stages what was read in the street, exactly as after a load, and takes it away again, for minutes:
//   sceneoften   the whole way of the test "wholescene": you, your car and the scene, to and fro between two places of the town
//   scenecars    only the vehicles, at one quiet place, without a jump
//   sceneseats   the same with their people: they get seats, drive off, and the cars go with them inside
// Which of the three closes the game says where to look; the crash report's "Last action" names the vehicle and the step. Only when asked for by name.
namespace vhrt {
enum class ScenesWay { often, cars, seats };
const char* const kScenesWay[] = {"you, your car and all the others, to and fro in the town", "only its vehicles, at one place", "its vehicles with their people, at one place"};
constexpr ULONGLONG kScenesEnd = 280000, kScenesLeast = 60000, kScenesStays = 1500, kScenesWaits = 45000;
struct Scenes {
    struct Stop { vhstart::Place you; vhwhole::Scene scene; };
    std::vector<Stop> stops;
    std::vector<Entity> gone;     // deleted a moment ago: the game says only later that they are gone
    ULONGLONG from = 0, at = 0;
    int step = 0, staged = 0, cars = 0, people = 0, refused = 0, kept = 0;  // step: 0 the next one, 1 it is staged, 2 it is there, 3 it goes
    size_t next = 0;
    std::string why;
} g_scenes;
void scenesGo() {  // the vehicles first, with whoever sits in them
    for (auto* list : {vhwhole::g_cars, vhwhole::g_people})
        for (size_t i = 0; i < (list == vhwhole::g_cars ? vhwhole::kCars : vhwhole::kPeople); ++i) {
            const Entity e = std::exchange(list[i], Entity{});
            if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) continue;
            removeEntity(e), g_scenes.gone.push_back(e);
        }
    vhwhole::stop("the next one");
    wholeCopyGoes();
}
void scenesRead(const char* say, bool chase) {  // with you at the wheel of the test's car
    add(say, 32000, [chase](ULONGLONG t) {
        static ULONGLONG next = 0;
        if (t == 0) {
            next = 3000;
            if (chase) g_lua.event("police_called", "{}"), PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2);  // a patrol car belongs to it
        }
        if (t < next) return false;
        next = t + 1000;
        Scenes::Stop s{vhback::placeNow(true), vhwhole::sceneNow()};
        const bool police = std::any_of(s.scene.cars.begin(), s.scene.cars.end(), [](const vhwhole::Car& c) { return c.police; });
        if (!(s.scene.cars.size() >= 4 && (police || !chase)) && t < (chase ? 25000u : 10000u)) return false;
        dropStars();
        line("scenes: read: " + (s.scene.any && s.you.any ? vhwhole::words(s.scene) : std::string("nothing: a mission or a scene of the game runs")));
        if (s.scene.any && s.you.any && !s.scene.cars.empty()) g_scenes.stops.push_back(std::move(s));
        if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        if (g_car.valid()) clearAway(g_car);
        return true;
    });
}
void scenesHere(vhwhole::Scene& s, bool people) {  // what was read in the street, set round you: two rows of vehicles ahead, the others before them
    const Vector3 you = here();
    const float h = ENTITY::GET_ENTITY_HEADING(me());
    const auto to = [&](float aside, float ahead, float& x, float& y) { x = you.x + std::cos(h) * aside - std::sin(h) * ahead, y = you.y + std::sin(h) * aside + std::cos(h) * ahead; };
    if (!people) s.people.clear();
    for (size_t i = 0; i < s.cars.size(); ++i) {
        vhwhole::Car& c = s.cars[i];
        to(i % 2 ? 3.f : -3.f, 14.f + 9.f * static_cast<float>(i / 2), c.x, c.y);
        c.z = you.z, c.h = h, c.speed = std::min(c.speed, 5.f), c.driven = c.driven && people;
    }
    for (size_t i = 0; i < s.people.size(); ++i)
        if (vhwhole::Person& p = s.people[i]; p.car < 0) to((static_cast<float>(i) - 3.5f) * 1.5f, 6.f, p.x, p.y), p.z = you.z;
}
bool scenesNext(ScenesWay way) {  // true: it is on its way
    Scenes& g = g_scenes;
    Scenes::Stop& s = g.stops[g.next++ % g.stops.size()];
    line(fmt("scenes: no. %d", g.staged + g.refused + 1));  // the last one of these in the log is the one it closed at
    s.scene.stamp = vhwhole::stampNow();
    vhwhole::g_report = {};
    if (way != ScenesWay::often) return vhback::g_byHand = true, vhwhole::start(vhwhole::write(s.scene));
    vhback::g_wholeText = vhwhole::write(s.scene), vhback::g_asLoad = true;
    return vhback::begin(s.you, 0, true);
}
void addScenesAgain(ScenesWay way) {
    const std::string name = std::string("A scene again and again: ") + kScenesWay[static_cast<int>(way)];
    if (rehearsal()) return once(name, [name] { result(SKIP, name, "only in the game"), g_menuHow = "skipped"; });
    once("scenes: begin", [] {
        g_scenes = {}, g_scenes.from = clockNow();
        Whole& w = g_whole;  // wholeEnd() gives everything back, however the run ends
        w = {}, w.on = true, w.was = vhwhole::g_forced, w.stars = vhwhole::g_stars;
        vhwhole::g_forced = true, vhwhole::g_stars = false;  // the stars came after the crash: without them nobody arrests you
        setMenuOpen(false);
    });
    wholeTo("scenes: a street in the town", vec(kDowntown[0], kDowntown[1], 0.f), "Downtown Metro Station");
    wait(6000, "scenes: the street fills");
    wholeOnRoad("scenes: your car");
    scenesRead("scenes: a chase is read", true);
    if (way == ScenesWay::often) {
        wholeTo("scenes: the other end of the town", travelGoal<travelGoalAt("Ocean Beach")>(), "Ocean Beach");
        wait(6000, "scenes: the street fills");
        wholeOnRoad("scenes: your car there");
        scenesRead("scenes: a drive is read", false);
    } else {
        quietPlace();
        once("scenes: set round you", [way] { for (auto& s : g_scenes.stops) scenesHere(s.scene, way == ScenesWay::seats); });
    }
    add(name, kScenesEnd + kScenesWaits, [way, name](ULONGLONG t) {
        Scenes& g = g_scenes;
        const size_t need = way == ScenesWay::often ? 2 : 1;  // from one place to the same one is no jump
        if (g.stops.size() < need) {
            g_menuHow = "nothing could be read in the street";
            line(fmt("measure: M%d open ", g_round.now) + g_menuHow);
            return result(SKIP, name, g_menuHow), true;
        }
        const ULONGLONG now = clockNow();
        const auto on = [&](int step) { return g.step = step, g.at = now, false; };
        switch (g.step) {
            case 0:
                if (t >= kScenesLeast && now - g.from >= kScenesEnd) break;
                if (vhwhole::g_build.waitsForLate()) return false;  // tick() takes them away when they come
                if (scenesNext(way)) return on(1);
                ++g.refused, g.why = vhwhole::g_report.why;
                return on(2);
            case 1: {
                const auto& r = vhwhole::g_report;
                const bool travels = way == ScenesWay::often && vhback::g_way.runs();
                if (!travels && r.shown) return ++g.staged, g.cars += r.cars, g.people += r.people, on(2);
                const bool nothing = !travels && !vhwhole::g_build.runs() && now - g.at > 1000;
                if (!r.over && !nothing && now - g.at < kScenesWaits) return false;
                ++g.refused, g.why = r.why.empty() ? "it did not come to an end" : r.why;
                return on(2);
            }
            case 2:
                if (now - g.at < kScenesStays) return false;
                setBreadcrumb("scenes: they are taken away");
                scenesGo();
                return on(3);
            default:
                if (now - g.at < 700) return false;
                for (const Entity& e : g.gone) g.kept += ENTITY::DOES_ENTITY_EXIST(e) != FALSE;
                g.gone.clear();
                return on(0);
        }
        const std::string all = fmt("staged %d times, %d vehicles and %d people made, %d times not", g.staged, g.cars, g.people, g.refused) + (g.why.empty() ? std::string() : " (the last time: " + g.why + ")") +
                                fmt(", %d would not go; the game still runs", g.kept);
        const bool enough = g.staged >= 15 && g.cars >= 40;
        result(enough ? PASS : LOOK, name, enough ? all : all + "; too few to say anything");
        line(fmt("measure: M%d ", g_round.now) + (enough ? "yes " : "open ") + kScenesWay[static_cast<int>(way)] + ": " + all);
        g_menuHow = "answered";
        return true;
    });
    once("scenes: end", [] { scenesGo(), wholeEnd(), setBreadcrumb(g_crumb.c_str()), g_scenes = {}; });
}
}  // namespace vhrt
