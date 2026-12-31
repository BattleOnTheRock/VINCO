// The whole scene of a save: the menu's side of scene_core.h. Pulled in by platform_pages.inc behind start_place.inc, which calls it once you
// stand where you saved, and before save_pages.inc, which keeps its text with the save. Script thread only.
//
// IN DEVELOPMENT, AND OFF. No row and no setting switches it on; the setup page shows it greyed out. For the measuring round there is one way:
// the file VINCO_SceneTest.txt beside the menu (mods\VINCO). It is read when the game saves and when a save was loaded, so it works without a
// restart, and it stays there: it has to outlive the start of the game. Words in it, each on its own:
//   stars   a save made in a chase brings the stars and the police back; without it the police drive on
//   duck    you crouch again if you did (nobody has seen yet what the game does with that)
// And the word "wholescene" of VINCO_ReleaseTest.txt plays it without a load (release_wholescene.inc).
//
// What the game may have back it gets back: some seconds after the light everybody is an ordinary passer-by again and may leave. The game's own
// people and vehicles are never cleared away: whoever stands in a place keeps it.
#include "scene_core.h"

namespace vhsaves { int64_t gameMinute(); }  // save_pages.inc

namespace vhwhole {
bool g_file = false, g_forced = false;       // the file is there; the release test plays
bool g_thinTest = false;                     // the release test asks whether that helps at all
bool g_stars = false, g_duck = false;
std::string g_text = "{}";                   // the scene that goes with the save the game goes on from

Scene g_scene;                               // the one that is being staged
Build g_build;
Entity g_cars[kCars], g_people[kPeople];
int g_step[kCars + kPeople] = {};
struct Spot { float x = 0.f, y = 0.f; } g_spot[kCars];
LentGuard g_you, g_yours;                    // you are safe meanwhile; you or your vehicle stand still
ULONGLONG g_lookAt = 0, g_strokeWaits = 0, g_sirenAt = 0, g_poseAt = 0;
bool g_sirenWas[kCars] = {};
int g_sirenLooks = 0, g_poseLooks = 0, g_poseWas[kPeople] = {};
constexpr int kSirenLooks = 10, kPoseLooks = 10;      // one a second, while they are still ours
constexpr ULONGLONG kWaitsForYou = 4000;     // ms the others stand still in the light until your car goes, so that nobody runs into you
struct Report {                              // for the release test
    int cars = 0, people = 0, already = 0, missing = 0, noted = 0, postures = 0, standing = 0;
    uint64_t ms = 0;
    bool over = false, shown = false;
    std::string why;
} g_report;

bool on() { return g_file || g_forced; }
bool dark() { return g_build.dark(); }
bool thins() { return dark() || g_thinTest; }              // the streets do not fill up while it is built, or somebody new stands in every place
void logIt(const std::string& text) { logLine(("VINCO: scene: " + text).c_str()); }
void readSwitch() {
#if VINCO_RELEASE_TEST
    const bool was = g_file;
    std::ifstream in(dataFolder() / L"VINCO_SceneTest.txt");
    g_file = in.is_open();
    if (!g_forced) g_stars = g_duck = false;
    for (std::string word; in >> word;) g_stars = g_stars || word == "stars", g_duck = g_duck || word == "duck";
    vhback::g_trial = g_duck && on();
    if (was != g_file) logIt(g_file ? std::string("the measuring round is on: VINCO_SceneTest.txt is there") + (g_stars ? ", with stars" : "") : std::string("the measuring round is off"));
#endif
}

// ---- noted ------------------------------------------------------------------------------------------------------------------------
Stamp stampNow() {
    Stamp s;
    s.build = getGameVersion();
    s.at = {host::bodyWho(), vhsaves::gameMinute(), vinco::ledger::cash(), vinco::ledger::accountAndSavings()};
    return s;
}
bool storyTime() { return vhgs::missionRuns() == 1 || vinco::weather::missionNow() == 1 || vinco::weather::activityNow() == 1; }
bool ours(const Entity& e) {
    const auto is = [&](const Entity& own) { return own.valid() && own == e; };
    return std::any_of(std::begin(g_cars), std::end(g_cars), is) || std::any_of(std::begin(g_people), std::end(g_people), is);
}
bool spawnedByMenu(const Entity& e) { return std::any_of(g_spawned.begin(), g_spawned.end(), [&](const SpawnedEntity& s) { return s.e == e; }); }
float alongNose(const Entity& e, float h) {
    const Vector3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(e, FALSE);
    return -std::sin(h) * v.x + std::cos(h) * v.y;
}
// The postures of the street that can be asked for: a scenario has to be named to be recognised.
const uint32_t* postures(size_t* count) {
    static const std::vector<uint32_t> list = [] {
        std::vector<uint32_t> l;
        for (const Emote& e : kEmotes) l.push_back(e.hash);
        for (const char* name : {"stand_browse_window", "stand_browse_table", "stand_write_notebook", "stand_tablet", "stand_clipboard_inventory", "stand_camera_takephoto", "stand_eat_handheldfood", "stand_drink_drunk",
                                 "stand_ill", "stand_exhausted", "stand_stressed", "stand_police_guard", "stand_guard_rifle", "stand_construction_flagger", "stand_sweep_withpushbroom", "stand_shopkeeper",
                                 "stand_counter_shopkeeper", "rsp_sit_ground_backonwall_generic", "lying_ground_passedout", "vehicle_exterior_car_sit_onhood", "vehicle_interact_car_inspectengine"})
            l.push_back(joaat(name));
        return l;
    }();
    return *count = list.size(), list.data();
}
Person personOf(const Ped& p) {
    Person w;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    w.model = ENTITY::GET_ENTITY_MODEL(p), w.x = at.x, w.y = at.y, w.z = at.z, w.h = ENTITY::GET_ENTITY_HEADING(p), w.police = policePed(p);
    if (PED::IS_PED_IN_COMBAT(p, me())) w.does = FIGHTS;
    else if (PED::IS_PED_FLEEING(p)) w.does = FLEES;
    else if (vh::invoke<bool>(0xE890D75D3AD79003ull, p)) w.does = RUNS;   // IS_PED_RUNNING
    else if (vh::invoke<bool>(0xD464F8E521B3E7B4ull, p)) w.does = WALKS;  // IS_PED_WALKING
    else {  // asked by name first: the game answered no to "any posture" for three people whose posture ran by name (2026-12-27)
        size_t count = 0;
        const uint32_t* const list = postures(&count);
        for (size_t i = 0; i < count && !w.scene; ++i) if (PED::IS_PED_USING_SCENARIO_HASH(p, list[i])) w.scene = list[i], w.does = POSES;
        if (!w.scene && PED::IS_PED_USING_ANY_SCENARIO(p, FALSE)) ++g_report.missing;  // counted for the log: a posture nobody could name
    }
    return w;
}
Scene sceneNow() {
    Scene s;
    const Ped you = me();
    const Vehicle mine = myVehicle();
    if (!you.valid() || storyTime() || vhgs::sceneRuns()) return s;  // right after a load that last one means nothing
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(you, FALSE);
    s.any = true, s.stamp = stampNow(), s.stars = std::clamp(PLAYER::GET_PLAYER_WANTED_LEVEL(you), 0, 6);
    s.kind = s.stars ? CHASE : mine.valid() && ENTITY::GET_ENTITY_SPEED(mine) > kDrives ? DRIVE : CALM;
    const float reach = s.kind == CALM ? kReach : kReachDriving;
    g_report.missing = 0;

    std::vector<Entity> found;
    std::vector<Vehicle> handles;
    std::vector<SeenCar> cars;
    std::vector<SeenPerson> people;
    std::vector<Entity> seated;
    g_luaGame.nearbyVehicles(reach, 14, &found);
    const auto seen = [&](const Ped& p, int car, int seat) {
        SeenPerson w;
        w.yours = p == you, w.held = ::modOwns(p) || isGuard(p) || spawnedByMenu(p) || ours(p), w.dead = !alivePed(p), w.animal = !PED::IS_PED_HUMAN(p);
        w.story = p == otherCharacter() || PED::IS_PED_A_PLAYER(p) || vhgs::storyPerson(p);
        if (!w.yours && !w.story && !w.held && !w.dead && !w.animal) w.who = personOf(p);
        w.who.seat = seat, w.inCar = car, w.away = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), at);
        people.push_back(w);
    };
    for (const Entity& e : found) {
        SeenCar c;
        const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        c.away = distanceBetween(q, at), c.yours = mine.valid() && e == mine, c.dead = ENTITY::IS_ENTITY_DEAD(e) != FALSE;
        c.held = ::modOwns(e) || spawnedByMenu(e) || ours(e) || ENTITY::IS_ENTITY_A_MISSION_ENTITY(e);
        c.car.model = ENTITY::GET_ENTITY_MODEL(e), c.car.x = q.x, c.car.y = q.y, c.car.z = q.z, c.car.h = ENTITY::GET_ENTITY_HEADING(e), c.car.speed = alongNose(e, c.car.h);
        const int number = static_cast<int>(cars.size()), seats = std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(e), 0, 6);
        for (int seat = -1; seat < seats; ++seat) {
            const Ped in = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, seat);
            if (!in.valid()) continue;
            c.car.driven = c.car.driven || seat == -1;
            seated.push_back(in), seen(in, number, seat);
            c.car.police = c.car.police || (!people.back().story && policePed(in));
        }
        cars.push_back(std::move(c)), handles.push_back(e);
    }
    found.clear();
    g_luaGame.nearbyPeople(kReach, 24, &found);
    for (const Entity& p : found) {
        if (std::find(seated.begin(), seated.end(), p) != seated.end()) continue;
        seen(p, PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) ? -2 : -1, -1);
    }
    choose(cars, people, reach, s);
    for (const SeenCar& c : cars) {  // a chase without its police car is none: why was it left out
        if (!c.car.police || std::any_of(s.cars.begin(), s.cars.end(), [&](const Car& k) { return k.model == c.car.model && k.x == c.car.x && k.y == c.car.y; })) continue;
        logIt("a police car " + std::to_string(static_cast<int>(c.away)) + " m away is not noted: " +
              (c.held ? "the game's scripts, a mod or the menu has it" : c.dead ? "it is a wreck" : c.away > reach ? "too far" : s.cars.size() >= kCars ? "enough others are nearer" : "somebody in it is not of the street"));
    }
    for (Car& c : s.cars)  // the long part only for those that are kept
        for (size_t i = 0; i < cars.size(); ++i) {
            if (cars[i].car.model != c.model || cars[i].car.x != c.x || cars[i].car.y != c.y) continue;
            c.worn = vhback::wornNow(handles[i]);
            c.parts.resize(kPartsMost);
            const int n = getVehicleParts(handles[i], c.parts.data(), static_cast<int>(c.parts.size()));
            c.whole = n >= 0 && n <= static_cast<int>(kPartsMost);
            c.parts.resize(c.whole ? static_cast<size_t>(n) : 0);
            break;
        }
    return s;
}
std::string words(const Scene& s) {
    int does[DOINGS] = {};
    for (const Person& p : s.people) ++does[p.does];
    std::string text = std::string(kKindWords[s.kind]) + ", " + std::to_string(s.stars) + " stars, " + std::to_string(s.cars.size()) + " vehicles, " + std::to_string(s.people.size()) + " people";
    for (int i = 0; i < DOINGS; ++i) if (does[i]) text += std::string(", ") + std::to_string(does[i]) + " " + kDoesWords[i];
    return text;
}
void gameSaves() {  // in the moment the game begins to save, beside the place
    readSwitch();
    g_text = "{}";
    if (!on() || g_build.runs()) return;
    const ULONGLONG from = GetTickCount64();
    const Scene s = sceneNow();
    g_text = write(s);
    logIt(s.any ? "kept: " + words(s) + "; " + std::to_string(g_report.missing) + " in a posture that has no name here, " + std::to_string(GetTickCount64() - from) + " ms, " + std::to_string(g_text.size()) + " letters"
                : std::string("nothing is kept: a mission, an activity or a scene of the game runs"));
}

// What the building is at, for "Last action" of a crash report: on 2026-12-27 the game closed in the middle of it, and the report could not say
// at which vehicle, nor whether its parts were just being changed.
void at(const std::string& what) { setBreadcrumb(("scene: " + what).c_str()); }
std::string carName(size_t i) { char b[40]; std::snprintf(b, sizeof b, "vehicle %zu (%016llX)", i, static_cast<unsigned long long>(g_scene.cars[i].model)); return b; }
void atNothing() { setBreadcrumb(g_crumb.c_str()); }  // again what you did last
// ---- staged ---------------------------------------------------------------------------------------------------------------------------
// Not handed to rememberSpawn: it is a stranger's vehicle, locked or open as the game likes, and the game's own again seconds later.
uint32_t askForVehicle(const Car& c, const Spot& to) {
    return spawnVehicleSoon(c.model, vec(to.x, to.y, c.z + 0.3f), c.h);
}
struct InGame final : Side {
    static Entity& of(const Job& j) { return j.car ? g_cars[j.number] : g_people[j.number]; }
    static int& stepOf(const Job& j) { return g_step[j.number + (j.car ? 0 : static_cast<int>(kCars))]; }
    static const Car& car(const Job& j) { return g_scene.cars[static_cast<size_t>(j.number)]; }
    static const Person& person(const Job& j) { return g_scene.people[static_cast<size_t>(j.number)]; }
    static bool same(const Entity& e, uint64_t model, float x, float y, float metres) {
        const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        return std::hypot(q.x - x, q.y - y) < metres && ENTITY::GET_ENTITY_MODEL(e) == model;
    }
    Room room(const Job& j) override {
        std::vector<Entity> cars, people;
        g_luaGame.nearbyVehicles(kReachDriving, 48, &cars);
        g_luaGame.nearbyPeople(kReach, 48, &people);
        const Vehicle mine = myVehicle();
        const auto not_ = [&](const Entity& e) { return ours(e) || (e == mine && !vhback::g_shifted) || e == me() || !ENTITY::DOES_ENTITY_EXIST(e); };
        if (j.car) {
            const Car& c = car(j);
            vhstart::Place p;
            p.x = c.x, p.y = c.y, p.h = c.h;
            std::vector<vhstart::Spot> others;
            for (const Entity& e : cars) {
                if (not_(e)) continue;
                const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
                if (std::fabs(q.z - c.z) > 4.f) continue;
                if (same(e, c.model, c.x, c.y, 8.f)) return THERE;
                others.push_back({q.x, q.y});
            }
            for (const Entity& e : people)
                if (const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE); !not_(e) && std::hypot(q.x - c.x, q.y - c.y) < 2.f && std::fabs(q.z - c.z) < 3.f) return TAKEN;
            vhstart::Spot to{};
            if (!vhstart::freeSpot(p, others, &to)) return TAKEN;
            g_spot[j.number] = {to.x, to.y};
            return FREE;
        }
        const Person& w = person(j);
        if (w.car >= 0) return FREE;
        for (const Entity& e : people) if (!not_(e) && same(e, w.model, w.x, w.y, 5.f)) return THERE;
        for (const Entity& e : people) if (const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE); !not_(e) && std::hypot(q.x - w.x, q.y - w.y) < 0.8f && std::fabs(q.z - w.z) < 2.f) return TAKEN;
        for (const Entity& e : cars) if (const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE); !not_(e) && std::hypot(q.x - w.x, q.y - w.y) < 1.6f && std::fabs(q.z - w.z) < 2.f) return TAKEN;
        return FREE;
    }
    uint32_t order(const Job& j) override {
        of(j) = {}, stepOf(j) = 0;
        at((j.car ? carName(static_cast<size_t>(j.number)) : "person " + std::to_string(j.number)) + " is asked for");
        if (j.car) return askForVehicle(car(j), g_spot[j.number]);
        const Person& w = person(j);
        Vector3 to = vec(w.x, w.y, w.z + 0.1f);
        if (w.car >= 0) {  // beside its vehicle, and from there onto the seat
            const Car& c = g_scene.cars[static_cast<size_t>(w.car)];
            to = vec(g_spot[w.car].x - std::cos(c.h) * 2.6f, g_spot[w.car].y - std::sin(c.h) * 2.6f, c.z + 0.5f);
        }
        const Vector3 you = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        if (std::hypot(to.x - you.x, to.y - you.y) < 0.7f) to.x += 0.9f;  // never exactly where you are: there the game makes nobody (2026-12-25)
        return spawnPersonSoon(w.model, to, w.h);
    }
    int state(const Job& j) override {
        Entity e;
        const int is = spawnPersonState(j.ticket, &e);
        if (is == 2) of(j) = e;
        return is == 2 && !(e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) ? 3 : is;  // done, and nothing there
    }
    bool ready(const Job& j) override {
        const Entity e = of(j);
        int& step = stepOf(j);
        if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) return true;
        if (step++ == 0) {
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
            if (!ENTITY::IS_ENTITY_VISIBLE(e)) ENTITY::SET_ENTITY_VISIBLE(e, TRUE);
            if (!j.car) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, TRUE);
            if (!j.car && person(j).police && !policePed(e)) PED::SET_PED_RELATIONSHIP_GROUP_HASH(e, joaat("COP"));  // made by hand they are nobody's police (2026-12-27)
            return false;
        }
        const Vector3 you = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        if (!j.car) {
            const Person& w = person(j);
            if (w.car >= 0) {
                const Vehicle v = g_cars[w.car];
                at("person " + std::to_string(j.number) + " gets a seat");
                if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) PED::SET_PED_INTO_VEHICLE(e, v, w.seat);
                return true;
            }
            ENTITY::SET_ENTITY_HEADING(e, w.h);
            vhdown::setDown(e, "ped", w.model, you);
            return true;
        }
        const Car& c = car(j);
        if (step == 2) {  // its parts: first what the model brings and it did not have, for some of them exclude each other
            fits_.clear(), at_ = 0;
            if (!c.whole) return false;
            std::vector<uint32_t> has(vhstart::kPartsMost);
            const int n = std::clamp(getVehicleParts(e, has.data(), static_cast<int>(has.size())), 0, static_cast<int>(has.size()));
            has.resize(static_cast<size_t>(n));
            at(carName(static_cast<size_t>(j.number)) + ", parts are taken off");
            int off = 0;
            for (const uint32_t id : has) if (std::find(c.parts.begin(), c.parts.end(), id) == c.parts.end()) off += removeVehiclePart(e, id) ? 1 : 0;
            for (const uint32_t id : c.parts) if (std::find(has.begin(), has.end(), id) == has.end()) fits_.push_back(id);
            logIt(carName(static_cast<size_t>(j.number)) + ": has " + std::to_string(n) + " parts, " + std::to_string(off) + " are taken off, " + std::to_string(fits_.size()) + " go on; in the save " + vhback::wornWords(c.worn));
            return false;
        }
        if (at_ < fits_.size()) {  // forty in a picture
            at(carName(static_cast<size_t>(j.number)) + ", parts are put on");
            for (int k = 0; k < 40 && at_ < fits_.size(); ++k) addVehiclePart(e, fits_[at_++]);
            return false;
        }
        at(carName(static_cast<size_t>(j.number)) + " is set down and gets its dirt and damage");
        ENTITY::SET_ENTITY_HEADING(e, c.h);
        vhdown::setDown(e, "vehicle", c.model, you);
        vhback::wear(e, c.worn);
        return true;
    }
    void begin() override {
        if (vhback::g_roll.on) g_strokeWaits = GetTickCount64();
        else stroke();
    }
    // The calls of Police duty, with which the game said "on". Given once at the stroke it said "off" (2026-12-27): so it is looked at
    // again every second, and given again as long as it is off.
    static void siren(const Vehicle& v) {
        if (nativeExists(0x313396396BBC68B5ull)) vh::invoke<void>(0x313396396BBC68B5ull, v, TRUE);   // SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON
        if (nativeExists(0xBF8DB1700AE93DC1ull)) vh::invoke<void>(0xBF8DB1700AE93DC1ull, v, TRUE);   // the siren itself
        if (nativeExists(0x1B9107B9A2DDFF65ull)) vh::invoke<void>(0x1B9107B9A2DDFF65ull, v, TRUE);   // the light bar
        if (nativeExists(0xA8F21F3C1960BF50ull)) vh::invoke<void>(0xA8F21F3C1960BF50ull, v, FALSE);  // SET_VEHICLE_HAS_MUTED_SIRENS
    }
    // How far a vehicle is from where it stood in the save: a patrol car drives off as soon as the light is back, a picture later shows it elsewhere.
    static std::string fromPlace(size_t i, const Entity& v) {
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
        char text[64];
        std::snprintf(text, sizeof text, "%.1f m from its place in the save", static_cast<double>(std::hypot(at.x - g_scene.cars[i].x, at.y - g_scene.cars[i].y)));
        return text;
    }
    static void sirens(ULONGLONG now) {
        if (!g_sirenAt || now < g_sirenAt) return;
        g_sirenAt = ++g_sirenLooks < kSirenLooks ? now + 1000 : 0;
        for (size_t i = 0; i < g_scene.cars.size(); ++i) {
            const Vehicle v = g_cars[i];
            if (g_scene.cars[i].worn.siren != 1 || !v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
            const bool is = VEHICLE::IS_VEHICLE_SIREN_ON(v) != FALSE, last = !g_sirenAt;
            if (g_sirenLooks == 1 || is != g_sirenWas[i] || last)
                logIt("vehicle " + std::to_string(i) + ", siren as in the save, look " + std::to_string(g_sirenLooks) + ": the game says " + (is ? "on" : "off") + ", engine " + (!nativeExists(0xD33613CFE552CF8Aull) ? "not known" : vh::invoke<BOOL>(0xD33613CFE552CF8Aull, v) ? "on" : "off")
                      + (VEHICLE::IS_VEHICLE_SEAT_FREE(v, -1) ? ", nobody drives" : ", somebody drives") + ", " + fromPlace(i, v));
            g_sirenWas[i] = is;
            if (!is && !last) siren(v);
        }
    }
    // Whoever had a posture: does it run, and if not, once more. A posture may take three seconds and more to begin (measured on 2026-12-24),
    // so one look after three seconds said "stands" for people who may only have been late.
    static void poses(ULONGLONG now) {
        if (!g_poseAt || now < g_poseAt) return;
        g_poseAt = ++g_poseLooks < kPoseLooks ? now + 1000 : 0;
        int held = 0;
        for (size_t i = 0; i < g_scene.people.size(); ++i) {
            const Person& w = g_scene.people[i];
            const Ped p = g_people[i];
            if (doing(w, g_stars) != POSES || !alivePed(p)) continue;
            const int is = PED::IS_PED_USING_SCENARIO_HASH(p, w.scene) ? 2 : PED::IS_PED_USING_ANY_SCENARIO(p, FALSE) ? 1 : 0;
            held += is == 2;
            if (g_poseLooks == 1 || is != g_poseWas[i] || !g_poseAt) {
                char text[120];
                std::snprintf(text, sizeof text, "person %d, posture %08X, look %d: %s", static_cast<int>(i), static_cast<unsigned>(w.scene), g_poseLooks, is == 2 ? "it runs" : is ? "another one runs" : "none runs");
                logIt(text);
            }
            g_poseWas[i] = is;
            if (is == 2 || (g_poseLooks != 4 && g_poseLooks != 7)) continue;
            if (g_poseLooks == 7) TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
            TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, w.scene, 0, TRUE, 0, -1.0f, FALSE);
            logIt("person " + std::to_string(i) + ": asked for the posture once more" + (g_poseLooks == 7 ? ", all else taken away first" : ""));
        }
        g_report.standing = held;
    }
    void stroke() {
        at("everybody gets something to do");
        g_strokeWaits = 0, g_poseLooks = 0, g_poseAt = GetTickCount64() + 1000;
        for (size_t i = 0; i < g_scene.people.size(); ++i) {
            const Person& w = g_scene.people[i];
            const Ped p = g_people[i];
            if (!alivePed(p)) continue;
            const Vehicle v = w.car >= 0 ? Vehicle(g_cars[w.car]) : Vehicle{};
            PED::SET_PED_KEEP_TASK(p, TRUE);
            switch (doing(w, g_stars)) {
                case WALKS: case RUNS: TASK::TASK_WANDER_STANDARD(p, 10.f, 10); break;
                case POSES: TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, w.scene, 0, TRUE, 0, -1.0f, FALSE); break;
                case FLEES: TASK::TASK_FLEE_PED(p, me(), 0, 0); break;
                case FIGHTS: TASK::TASK_COMBAT_PED(p, me(), 0, 2, 0, 0); break;
                case DRIVES:
                    if (!v.valid()) break;
                    VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
                    if (g_scene.cars[static_cast<size_t>(w.car)].worn.siren == 1) logIt("vehicle " + std::to_string(w.car) + ", siren on, drives off: " + fromPlace(static_cast<size_t>(w.car), v)), siren(v), g_sirenLooks = 0, g_sirenAt = GetTickCount64() + 1000;
                    if (w.police && g_stars && g_scene.kind == CHASE) TASK::TASK_VEHICLE_CHASE(p, me(), 0);
                    else TASK::TASK_VEHICLE_DRIVE_WANDER(p, v, std::clamp(g_scene.cars[static_cast<size_t>(w.car)].speed, 10.f, 30.f), 786603, FALSE);  // the way of driving all mods use
                    VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, g_scene.cars[static_cast<size_t>(w.car)].speed, FALSE);
                    break;
                case RIDES: break;
                default: TASK::TASK_STAND_STILL(p, 20000); break;
            }
        }
    }
    void stars(int n) override {
        g_lua.event("police_called", "{}");  // nobody has to see it: Police Supremacy took them back after a third of a second (2026-12-26)
        PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), n);
        logIt(std::to_string(n) + " stars again, as in the save");
    }
    void giveBack(const Job& j) override {
        Entity& e = of(j);
        if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e)) {
            if (!j.car && alivePed(e)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(e, FALSE), PED::SET_PED_KEEP_TASK(e, FALSE);
            Entity ref = e;
            ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
        }
        e = {};
    }
    void takeAway(const Job& j) override {
        Entity e = of(j);
        if (e.valid()) removeEntity(e);
        of(j) = {};
    }
private:
    std::vector<uint32_t> fits_;  // of the vehicle that is being made ready: there is never more than one
    size_t at_ = 0;
} g_side;

// You stand where you saved, and it is dark. True: it stays dark until the others are there.
bool start(const std::string& text) {
    g_report = {};
    readSwitch();
    if (!on()) return false;
    if (g_build.runs() || g_build.waitsForLate()) return g_report.why = "somebody of the last scene is still on the way", g_report.over = true, logIt("only you: " + g_report.why), false;
    g_scene = read(text);
    const char* const no = storyTime() ? "the story goes on" : foreign(g_scene, stampNow());
    if (no) return g_report.why = no, g_report.over = true, logIt(std::string("only you: ") + no), false;
    if (!g_allowLibrarySpawn) return g_report.why = "experimental spawning is off", g_report.over = true, logIt("only you: experimental spawning is off"), false;
    for (Entity& e : g_cars) e = {};
    for (Entity& e : g_people) e = {};
    g_report.noted = static_cast<int>(g_scene.cars.size() + g_scene.people.size());
    g_sirenAt = g_poseAt = 0;
    g_build.begin(g_scene, g_stars, GetTickCount64());
    g_you.protect(me()), g_yours.hold(mover(), true);
    logIt("staged again: " + words(g_scene) + (g_stars ? ", with stars" : ""));
    return true;
}
void letGo() { g_yours.giveBack(), g_you.giveBack(); }
void stop(const char* why) {
    if (!g_build.runs()) return;
    const bool wasDark = g_build.dark();
    g_build.stop(g_side), letGo(), g_lookAt = g_strokeWaits = g_sirenAt = g_poseAt = 0, atNothing();
    g_report.why = why, g_report.over = true;
    if (wasDark) vhback::lighten();
    logIt(std::string("stopped: ") + why);
}
void tellHow() {  // for the log and the release test: is everybody where they were
    for (const Job& j : g_build.jobs) {
        const Entity e = InGame::of(j);
        const std::string name = (j.car ? "vehicle " : "person ") + std::to_string(j.number);
        if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e)) { logIt(name + ": " + (j.state == Job::ALREADY ? "the game brought it itself" : *j.why ? j.why : "gone")); continue; }
        const float x = j.car ? InGame::car(j).x : InGame::person(j).x, y = j.car ? InGame::car(j).y : InGame::person(j).y;
        const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        char b[200];
        snprintf(b, sizeof(b), "%s: %.1f m from its place, %.1f m/s, %.2f m over the ground", name.c_str(), static_cast<double>(std::hypot(q.x - x, q.y - y)), static_cast<double>(ENTITY::GET_ENTITY_SPEED(e)),
                 static_cast<double>(ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(e, FALSE)));
        std::string text = b;
        if (!j.car) {
            const Person& w = InGame::person(j);
            const Person is = personOf(e);
            text += std::string(", ") + kDoesWords[w.does] + " then, " + (w.car >= 0 ? PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE) ? "sits in the vehicle" : "sits in no vehicle" : kDoesWords[is.does]) + " now";
            if (w.does == POSES) ++g_report.postures;
        }
        else if (InGame::car(j).whole) {
            std::vector<uint32_t> has(vhstart::kPartsMost);
            has.resize(static_cast<size_t>(std::clamp(getVehicleParts(e, has.data(), static_cast<int>(has.size())), 0, static_cast<int>(has.size()))));
            const auto& want = InGame::car(j).parts;
            const auto on_ = std::count_if(want.begin(), want.end(), [&](uint32_t id) { return std::find(has.begin(), has.end(), id) != has.end(); });
            text += ", " + std::to_string(on_) + " of " + std::to_string(want.size()) + " parts are on, " + std::to_string(has.size()) + " in all";
        }
        logIt(text);
    }
}
void tick(bool loading) {
    const ULONGLONG now = GetTickCount64();
    if (!g_build.runs()) {
        if (g_build.waitsForLate()) g_build.orphans(now, g_side);
        return;
    }
    if (loading) return stop("the game loads");
    if (!me().valid() || ENTITY::IS_ENTITY_DEAD(me())) return stop("you are not in the game any more");
    if (storyTime()) return stop("the story goes on");
    if (g_build.dark()) g_you.protect(me());
    if (g_strokeWaits && (!vhback::g_roll.on || now - g_strokeWaits > kWaitsForYou)) g_side.stroke();
    InGame::sirens(now), InGame::poses(now);
    switch (g_build.step(now, g_side)) {
        case Build::NOTHING: break;
        case Build::SHOW: {
            letGo(), vhback::lighten();
            g_report.cars = g_report.people = 0;
            for (const Job& j : g_build.jobs) if (j.state == Job::STANDS_THERE) ++(j.car ? g_report.cars : g_report.people);
            g_report.already = g_build.count(Job::ALREADY), g_report.missing = g_build.count(Job::MISSING), g_report.ms = g_build.took, g_report.shown = true;
            logIt("it is there after " + std::to_string(g_build.took) + " ms: " + std::to_string(g_report.cars) + " vehicles, " + std::to_string(g_report.people) + " people, " + std::to_string(g_report.already) +
                  " brought by the game itself, " + std::to_string(g_report.missing) + " missing");
            g_lookAt = now + 3000;
            break;
        }
        case Build::OVER:
            g_report.over = true;
            logIt("over: everybody is the game's again");
            break;
    }
    if (g_lookAt && now >= g_lookAt) g_lookAt = 0, atNothing(), tellHow();
}
void heldBy(std::vector<vinco::Left>& all) {  // the menu goes: what nobody has seen yet, or the game does not have back yet
    if (!g_build.runs()) return;
    for (const auto* list : {g_cars, g_people})
        for (size_t i = 0; i < (list == g_cars ? kCars : kPeople); ++i) {
            vinco::Left l;
            l.who = list[i], l.away = true;
            if (l.who.valid()) all.push_back(l);
        }
}
}  // namespace vhwhole
