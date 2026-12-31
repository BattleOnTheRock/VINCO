// Release test, words "snowmap", "snowmapsmall", "snowpatches", "snowtracks", "snowtrail", "snowtraffic" and "snowcars": does the game draw a snow map of ours, which piece of the world does it cover, which way round,
// and from which value on does snow lie (features/snow_map.h). The pictures are taken from straight above, north is up. Each line in the log says where the
// edge should be if what was read is right, as metres east and north of you: you stand in the middle of the picture.
// The first two let the game make a picture with points of ours. The second also writes into the grid of the game's snow cover. Both could end the game, so they
// are two words, and only run when asked for by name. Included after snow_probe.inc.
namespace vhrt {
struct SnowMapLook {
    const char* name;
    vinco::snowmap::Pattern pattern;
    float size = 0.f;          // of a square, or half of the ramp, in metres
    float edgeValue = 0.f;     // number 12 meanwhile, 0 the numbers our snow usually has
    int side = 32768;          // what the picture covers
    float east = 0.f;          // so far the middle of the area lies east of you; the pattern stays where it is
    bool squareStays = false;
    float height = 220.f;
    int points = 1024;
    vinco::snowmap::Frame frame = vinco::snowmap::Frame::grid;  // not grid: the square of the city goes over the area
};
void snowFromAbove(float height) {
    const Vector3 c = g_snowTest.from;
    topicCam(vec(c.x, c.y - height * 0.03f, c.z + height), vec(c.x, c.y, c.z), 60.f);  // a little from the south: north is up
}
void addSnowMapLook(const SnowMapLook& want) {
    add(std::string("snow map: ") + want.name, 14000, [want](ULONGLONG t) {
        using namespace vinco;
        static std::string where;
        if (!g_snowTest.on) return true;
        if (t == 0) {
            const int kPoints = want.points;
            const Vector3 c = g_snowTest.from;
            const snowmap::Area area = want.side == snowmap::kWorld.side ? snowmap::kWorld : want.side == snowmap::kCity.side ? snowmap::kCity : snowmap::around(c.x + want.east, c.y, want.side, kPoints);
            const snowmap::Spot edge = snowmap::cornerOf(area, kPoints, c.x, c.y);
            where = fmt("%d points over %d m, the corner should lie %.1f m east and %.1f m north of you", kPoints, area.side, edge.x - c.x, edge.y - c.y);
            if (want.pattern == snowmap::Pattern::ramp) where = fmt("%d points over %d m, black %.0f m west to white %.0f m east of you; at 0.7 it is %.1f m east, at 0.3 %.1f m", kPoints, area.side, want.size, want.size, snowmap::rampAt(want.size, 0.7f), snowmap::rampAt(want.size, 0.3f));
            where += fmt("; the picture is %.0f m high", 2.f * want.height * std::tan(0.5236f));  // for whoever measures in it
            snow::Look l;
            if (want.edgeValue > 0.f) l.barePair = false, l.number = snow::kLast, l.value = want.edgeValue;
            line(fmt("snow map: %s now: ", want.name) + where + "; before: " + snow::status());  // in the log before it happens
            snow::look(l);
            snow::map({snowmap::draw(want.pattern, area, kPoints, c.x, c.y, want.size), kPoints, area, want.squareStays, want.frame});
            press(kSnowGround, 2);
            snowFromAbove(want.height);
        }
        if (t < 5000 || (t < 11000 && snow::mapWaits())) return false;
        result(snow::mapLies() ? LOOK : FAIL, std::string("Snow map: ") + want.name, where + "; " + snow::status());
        return true;
    });
    shot(std::string("snowmap-") + want.name, [] { return g_snowTest.on; });
}
void addSnowMapRow(const char* title, const std::vector<SnowMapLook>& looks) {
    once("snow map: ready", [] {
        setMenuOpen(false);
        std::string why = vinco::snow::whyNot();
        if (why.empty()) why = vinco::ownpicture::whyNot();
        line("snow map: " + (why.empty() ? vinco::snow::status() : why));
        if (!why.empty()) return result(SKIP, "Snow map", why);
        snowShield();
        g_snowTest.on = true, g_snowTest.from = snowHere(), g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
        skyKeep(), CLOCK::SET_CLOCK_TIME(16, 0, 0, FALSE);  // at noon all of it is washed out
        g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3);
    });
    wait(5000, "snow map: the sky comes");
    once("snow map: from here", [] { if (g_snowTest.on) g_snowTest.from = snowHere(); });
    for (const SnowMapLook& l : looks) addSnowMapLook(l);
    once("snow map: end", [title] {
        const bool looked = g_snowTest.on;
        snowEnd();
        line(fmt("measure: M%d snow map, %s: %s; the pictures snowmap say what is seen", g_round.now, title, looked ? "shown and taken back" : "not touched"));
        g_menuHow = looked ? "answered" : "skipped";
    });
    wait(3000, "snow map: off again");
    once("snow map: what is left", [] { line("snow map: afterwards: " + vinco::snow::status()); });
}
void addSnowMap() {
    if (rehearsal()) return once("snow map", [] { result(SKIP, "Snow map", "only in the game"); });
    using P = vinco::snowmap::Pattern;
    addSnowMapRow("the whole world", {{"white", P::white},
                                      {"east", P::east},
                                      {"quarter", P::quarter},
                                      {"quarter-square-stays", P::quarter, 0.f, 0.f, 32768, 0.f, true},
                                      {"chequer-64", P::chequer, 64.f},
                                      {"chequer-512-high", P::chequer, 512.f, 0.f, 32768, 0.f, false, 900.f},
                                      {"ramp", P::ramp, 128.f},
                                      {"ramp-edge-70", P::ramp, 128.f, 0.7f},
                                      {"ramp-edge-30", P::ramp, 128.f, 0.3f},
                                      {"ramp-edge-05", P::ramp, 128.f, 0.05f}});
}
// Question 595 showed snow with all of ours white and none at all with any other pattern. So the game reads either one place of the picture only, or something like
// the middle of all of it. `hole` is white nearly everywhere: snow in the hole too means it is not looked at point by point. The sides and the stripes then say
// which place it is: snow with a stripe picture is a one, none a nought, and the ones and noughts together are the column and the row.
void addSnowMapWhere() {
    if (rehearsal()) return once("snow map", [] { result(SKIP, "Snow map", "only in the game"); });
    using P = vinco::snowmap::Pattern;
    addSnowMapRow("which place is read", {{"where-hole", P::hole, 128.f},
                                          {"where-west", P::west},
                                          {"where-north", P::north},
                                          {"where-south", P::south},
                                          {"where-columns-256", P::columns, 256.f},
                                          {"where-columns-128", P::columns, 128.f},
                                          {"where-columns-64", P::columns, 64.f},
                                          {"where-columns-16", P::columns, 16.f},
                                          {"where-columns-1", P::columns, 1.f},
                                          {"where-rows-256", P::rows, 256.f},
                                          {"where-rows-128", P::rows, 128.f},
                                          {"where-rows-64", P::rows, 64.f},
                                          {"where-rows-16", P::rows, 16.f},
                                          {"where-rows-1", P::rows, 1.f}});
}
// Question 619 found the one place: the south-western corner. So the picture seems to lie over the game's square for the city, which stood far out at sea
// (features/snow_map.h, Frame). Here the square goes over the area of the picture: as the game has it, and with its corners swapped.
void addSnowMapSquare(bool small) {
    if (rehearsal()) return once("snow map", [] { result(SKIP, "Snow map", "only in the game"); });
    using P = vinco::snowmap::Pattern;
    using F = vinco::snowmap::Frame;
    if (!small) return addSnowMapRow("over the city's square", {{"city-white", P::white, 0.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::square},
                                                                {"city-quarter", P::quarter, 0.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::square},
                                                                {"turned-white", P::white, 0.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::turned},
                                                                {"turned-quarter", P::quarter, 0.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::turned},
                                                                {"turned-hole", P::hole, 128.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::turned},
                                                                {"turned-chequer-64", P::chequer, 64.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::turned},
                                                                {"turned-chequer-512-high", P::chequer, 512.f, 0.f, 8192, 0.f, false, 900.f, 1024, F::turned},
                                                                {"turned-ramp", P::ramp, 128.f, 0.f, 8192, 0.f, false, 220.f, 1024, F::turned}});
    addSnowMapRow("the square round you", {{"round-1024-quarter", P::quarter, 0.f, 0.f, 1024, 0.f, false, 220.f, 1024, F::turned},
                                           {"round-1024-chequer-16", P::chequer, 16.f, 0.f, 1024, 0.f, false, 120.f, 1024, F::turned},
                                           {"round-256-chequer-4", P::chequer, 4.f, 0.f, 256, 0.f, false, 40.f, 1024, F::turned},
                                           {"round-256-moved-60", P::chequer, 4.f, 0.f, 256, 60.f, false, 40.f, 1024, F::turned},
                                           {"round-256-lines", P::chequer, 0.25f, 0.f, 256, 0.f, false, 6.f, 1024, F::turned},
                                           {"round-256-outside", P::chequer, 32.f, 0.f, 256, 0.f, false, 400.f, 1024, F::turned},  // beyond the rim: its outermost points, drawn on?
                                           {"round-256-ramp", P::ramp, 16.f, 0.f, 256, 0.f, false, 40.f, 1024, F::turned},
                                           {"round-256-as-the-game", P::quarter, 0.f, 0.f, 256, 0.f, false, 40.f, 1024, F::square},
                                           {"white-again", P::white}});
}
// Only when "snowmap" showed our picture.
void addSnowMapSmall() {
    if (rehearsal()) return once("snow map", [] { result(SKIP, "Snow map", "only in the game"); });
    using P = vinco::snowmap::Pattern;
    addSnowMapRow("a small area", {{"small-1024-quarter", P::quarter, 0.f, 0.f, 1024},
                                   {"small-1024-chequer-16", P::chequer, 16.f, 0.f, 1024, 0.f, false, 120.f},
                                   {"small-256-chequer-4", P::chequer, 4.f, 0.f, 256, 0.f, false, 40.f},
                                   {"small-256-moved-60", P::chequer, 4.f, 0.f, 256, 60.f, false, 40.f},  // looks the same as the one before if the area moves along
                                   {"small-256-lines", P::chequer, 0.25f, 0.f, 256, 0.f, false, 6.f},     // the finest there is: is it seen at all?
                                   {"small-256-2048-chequer-4", P::chequer, 4.f, 0.f, 256, 0.f, false, 40.f, 2048},   // twice as fine: only then there are prints of feet
                                   {"small-256-2048-lines", P::chequer, 0.125f, 0.f, 256, 0.f, false, 4.f, 2048},
                                   {"small-256-outside", P::chequer, 32.f, 0.f, 256, 0.f, false, 400.f},  // what lies beyond its rim
                                   {"small-256-ramp", P::ramp, 16.f, 0.f, 256, 0.f, false, 40.f},
                                   {"world-again", P::quarter}});
}
// Snow that grows in patches and melts again, eight times as fast as usual. Shut until the two above have brought their values (kMeasured). From the meadow
// the petrol station to the north-west is in the picture: it should stay bare.
void addSnowPatches() {
    if (rehearsal()) return once("snow patches", [] { result(SKIP, "Snow patches", "only in the game"); });
    once("snow patches: ready", [] {
        setMenuOpen(false);
        std::string why = vinco::snow::whyNot();
        if (why.empty()) why = vinco::ownpicture::whyNot();
        if (why.empty() && !vhx::g_snowCourse.open()) why = "nothing is measured yet: snowmap and snowmapsmall come first";
        if (!why.empty()) return result(SKIP, "Snow patches", why);
        snowShield();
        g_snowTest.on = true, g_snowTest.from = snowHere(), g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
        skyKeep(), CLOCK::SET_CLOCK_TIME(16, 0, 0, FALSE);
        g_wish.nature.skyStays = true, g_wish.nature.sky = 3, setWeather(3);
        vhx::g_snowPatches = true, vhx::g_snowSpeed = 8.f;
        snowFromAbove(220.f);
    });
    for (const auto& [name, ground, seconds] : {std::tuple{"grows-08", 2, 8}, std::tuple{"grows-16", 2, 8}, std::tuple{"grows-24", 2, 8}, std::tuple{"lies", 2, 12},
                                                std::tuple{"melts-15", 0, 15}, std::tuple{"melts-30", 0, 15}, std::tuple{"gone", 0, 22}}) {
        const bool lying = std::string(name) != "gone";
        add(std::string("snow patches: ") + name, seconds * 1000ull + 3000, [name = name, ground = ground, seconds = seconds, lying](ULONGLONG t) {
            if (!g_snowTest.on) return true;
            if (t == 0) press(kSnowGround, ground);
            if (t < seconds * 1000ull) return false;
            result((vinco::snow::mapLies() || vinco::snow::mapWaits()) == lying ? LOOK : FAIL, std::string("Snow patches: ") + name, fmt("%.2f of it lies; ", vhx::g_snowCourse.lying()) + vinco::snow::status());
            return true;
        });
        shot(std::string("snowpatches-") + name, [] { return g_snowTest.on; });
    }
    once("snow patches: end", [] {
        const bool looked = g_snowTest.on;
        snowEnd();
        line(fmt("measure: M%d snow patches: %s; the pictures snowpatches say what is seen", g_round.now, looked ? "grown and melted" : "not touched"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
// ---- Tracks: shut like the patches until the values are there ----------------------------------------------------------------------
double processMb();  // release_pixels.inc
struct { Vector3 from{}, to{}, out{}; float way = 0.f; int before = 0, feet = 0; Vehicle car{}; } g_snowTrail;  // the car of "snowtrail"
// What our own map has at a spot: 0 bare to 255, -1 none there.
int snowPointAt(float x, float y) {
    const auto& c = vhx::g_snowCourse;
    const vinco::snowmap::Spot s = vinco::snowmap::pointOf(c.plan().area, c.plan().points, x, y);
    const int n = c.plan().points, column = static_cast<int>(std::floor(s.x)), row = static_cast<int>(std::floor(s.y));
    return c.points().empty() || column < 0 || row < 0 || column >= n || row >= n ? -1 : c.points()[static_cast<size_t>(row) * static_cast<size_t>(n) + static_cast<size_t>(column)];
}
bool snowBareAt(float x, float y) {  // there, or right beside it: a point is a quarter of a metre
    const int edge = static_cast<int>(vinco::snowmap::kMeasured.threshold * 255.f);
    for (const float dx : {0.f, -0.15f, 0.15f})
        for (const float dy : {0.f, -0.15f, 0.15f})
            if (const int v = snowPointAt(x + dx, y + dy); v >= 0 && v < edge) return true;
    return false;
}
bool snowThickAt(float x, float y) {  // clearly snow. Not "quite white": beside a wheel it gets a little thinner with every car
    return snowPointAt(x, y) > static_cast<int>((vinco::snowmap::kMeasured.threshold * 0.8f + 0.2f) * 255.f);
}
int snowOwnStrokes(bool own, bool foot) {
    int n = 0;
    for (const auto& t : vhx::g_snowCourse.tracks().all()) n += t.own == own && t.foot == foot;
    return n;
}
std::string snowCourseSays() {
    const auto& c = vhx::g_snowCourse;
    return fmt("%d strokes, %d squares of road, %d pictures so far, the last made in %.1f ms, %d old ones wait, %.0f MB; ", static_cast<int>(vhx::g_snowCourse.tracks().count()), static_cast<int>(vhx::g_snowCourse.wear().count()), c.pictures(),
               vinco::ownpicture::lastMs(), static_cast<int>(vinco::ownpicture::waiting()), processMb());
}
void snowTracksReady(const char* title, int hour) {
    once(std::string(title) + ": ready", [title, hour] {
        setMenuOpen(false);
        std::string why = vinco::snow::whyNot();
        if (why.empty()) why = vinco::ownpicture::whyNot();
        if (why.empty() && !vhx::g_snowCourse.openForTracks()) why = "a small area is not measured yet: snowmap and snowmapsmall come first";
        if (!why.empty()) return result(SKIP, title, why);
        g_snowTrail = {};
        snowShield();
        g_snowTest.on = true, g_snowTest.from = snowHere(), g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
        skyKeep(), CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
        vhx::g_snowTracksAsked = true;
        press(kSnowGround, 2);
    });
    wait(9000, "snow tracks: the snow comes");
    once(std::string(title) + ": it lies", [title] {
        if (!g_snowTest.on) return;
        g_snowTest.from = snowHere();
        const bool good = vinco::snow::lies() && vinco::snow::mapLies() && vhx::g_snowCourse.ready();
        result(good ? PASS : FAIL, std::string(title) + ": the snow lies with our map", snowCourseSays() + vinco::snow::status());
        // In the open nothing may count as a roof, else there would be no tracks anywhere.
        float top = 0.f;
        const Vector3 at = here();
        const bool found = groundZ(at, &top);
        result(!found ? LOOK : top - at.z < vinco::snowtracks::kRoofOver ? PASS : FAIL, std::string(title) + ": no roof over the meadow", found ? fmt("the topmost ground lies %.1f m over you", top - at.z) : std::string("the game knows no ground here"));
    });
}
void snowTracksEnd(const char* title, const char* pictures) {
    once(std::string(title) + ": off", [] { if (g_snowTest.on) press(kSnowGround, 0), vhx::g_snowTracksAsked = false; });
    wait(4000, "snow tracks: everything back");
    once(std::string(title) + ": end", [title, pictures] {
        const bool looked = g_snowTest.on;
        if (looked) {
            const bool gone = !vinco::snow::lies() && !vinco::snow::mapLies() && !vhx::g_snowCourse.ready() && !vinco::ownpicture::waiting();
            result(gone ? PASS : FAIL, std::string(title) + ": off, and nothing is left of it", snowCourseSays() + vinco::snow::status());
        }
        if (there(g_snowTrail.car)) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE), removeEntity(g_snowTrail.car);
        g_snowTrail = {};
        snowEnd();
        line(fmt("measure: M%d %s: %s; the pictures %s say what is seen", g_round.now, title, looked ? "laid and taken back" : "not touched", pictures));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
// "snowtracks": the way of a made-up car past you and once round you, seen from above, right away and while it fills up sixty times as fast.
void addSnowTracks() {
    if (rehearsal()) return once("snow tracks", [] { result(SKIP, "Snow tracks", "only in the game"); });
    constexpr const char* kTitle = "Snow tracks";
    snowTracksReady(kTitle, 12);
    once("snow tracks: a car drives by", [] {
        if (!g_snowTest.on) return;
        vinco::snowtracks::Wheels wheels;
        vinco::snowtracks::Car car;
        const Vector3 c = g_snowTest.from;
        uint64_t now = 1000;
        for (int i = 0; i <= 120; ++i) car.x = c.x + 6.f, car.y = c.y - 30.f + static_cast<float>(i) * 0.5f, wheels.roll(car, now += 30, vhx::g_snowCourse.tracks());
        wheels.lift();
        for (int i = 0; i <= 126; ++i) {
            const float a = static_cast<float>(i) * 0.05f;
            car.x = c.x - 8.f + 9.f * std::cos(a), car.y = c.y + 9.f * std::sin(a), car.heading = a, wheels.roll(car, now += 30, vhx::g_snowCourse.tracks());
        }
        line(fmt("snow tracks: %d strokes: north 6 m east of you, and a circle of 9 m round a spot 8 m west of you", static_cast<int>(vhx::g_snowCourse.tracks().count())));
        snowFromAbove(45.f);
    });
    wait(5000);
    once("snow tracks: are they in the map", [] {
        if (!g_snowTest.on) return;
        const Vector3 c = g_snowTest.from;
        const bool wheel = snowBareAt(c.x + 5.2f, c.y + 10.f) && snowBareAt(c.x + 6.8f, c.y + 10.f), beside = snowThickAt(c.x + 6.f, c.y + 10.f) && snowThickAt(c.x + 9.f, c.y + 10.f);
        result(wheel && beside && vinco::snow::mapLies() ? PASS : FAIL, "Snow tracks: two lines 1.6 m apart in the map the game has", fmt("wheels %d %d, between them %d, beside %d; ", snowPointAt(c.x + 5.2f, c.y + 10.f), snowPointAt(c.x + 6.8f, c.y + 10.f), snowPointAt(c.x + 6.f, c.y + 10.f), snowPointAt(c.x + 9.f, c.y + 10.f)) + snowCourseSays());
    });
    shot("snowtracks-new", [] { return g_snowTest.on; });
    once("snow tracks: time goes by", [] { if (g_snowTest.on) vhx::g_snowSpeed = 60.f; });
    wait(7000);
    shot("snowtracks-closing", [] { return g_snowTest.on; });
    wait(11000);
    once("snow tracks: are they gone", [] {
        if (!g_snowTest.on) return;
        const Vector3 c = g_snowTest.from;
        result(!snowBareAt(c.x + 5.2f, c.y + 10.f) && !snowBareAt(c.x + 6.8f, c.y + 10.f) ? PASS : FAIL, "Snow tracks: filled up again", snowCourseSays());
        vhx::g_snowSpeed = 1.f;
    });
    shot("snowtracks-gone", [] { return g_snowTest.on; });
    once("snow tracks: the camera goes", topicCamOff);
    snowTracksEnd(kTitle, "snowtracks");
}
// "snowtrail": a real car, forwards and back again, then you get out and walk away. The camera is close to the ground behind the tracks, with the car and you in
// the picture, by day, with the sun low and at dusk.
void snowPushes(const char* say, float speed, int ms) {
    add(say, ms + 3000ull, [speed, ms](ULONGLONG t) {
        static ULONGLONG next = 0;
        if (t == 0) next = 0;
        if (!g_snowTest.on || !myVehicle().valid()) return true;
        if (t >= next) next = t + 60, VEHICLE::SET_VEHICLE_FORWARD_SPEED(myVehicle(), t < static_cast<ULONGLONG>(ms) ? speed : 0.f, FALSE);
        return t >= ms + 600ull;
    });
}
void addSnowTrail() {
    if (rehearsal()) return once("snow trail", [] { result(SKIP, "Snow trail", "only in the game"); });
    constexpr const char* kTitle = "Snow trail";
    snowTracksReady(kTitle, 12);
    add("snow trail: a car", 20000, [](ULONGLONG t) {
        static ULONGLONG next = 0;
        if (t == 0) next = 0;
        if (!g_snowTest.on) return true;
        if (t < next) return false;
        next = t + 1200;
        Vehicle& car = g_snowTrail.car;
        if (!there(car)) car = snowDarkCar(kProbeCar, along(g_snowTest.from, g_snowTest.way, 3.f, 3.f), g_snowTest.way);
        else if (!myVehicle().valid()) PED::SET_PED_INTO_VEHICLE(me(), car, -1);
        else return true;
        if (t > 17000) return result(SKIP, "Snow trail: a car", "no car, or you did not get into it"), true;
        return false;
    });
    wait(2500, "snow trail: it stands");
    once("snow trail: from here", [] {
        if (g_snowTest.on && myVehicle().valid()) g_snowTrail.from = whereIs(myVehicle()), g_snowTrail.way = ENTITY::GET_ENTITY_HEADING(myVehicle()), g_snowTrail.before = snowOwnStrokes(true, false);
    });
    snowPushes("snow trail: forwards", 6.f, 2600);
    wait(1800, "snow trail: the picture is made");
    once("snow trail: the wheels", [] {
        const Vehicle v = myVehicle();
        if (!g_snowTest.on || !v.valid()) return;
        g_snowTrail.to = whereIs(v);
        const float way = distanceBetween(g_snowTrail.from, g_snowTrail.to);
        const auto& shape = vhx::snowShapeOf(v);
        int left = 0, right = 0, beside = 0;
        for (int i = 1; i <= 8; ++i) {  // between the two places, where both axles have rolled
            const float part = static_cast<float>(i) / 9.f, x = g_snowTrail.from.x + (g_snowTrail.to.x - g_snowTrail.from.x) * part, y = g_snowTrail.from.y + (g_snowTrail.to.y - g_snowTrail.from.y) * part;
            const float h = headingTo(g_snowTrail.from, g_snowTrail.to), rx = std::cos(h), ry = std::sin(h), w = shape.car.halfWidth;
            left += snowBareAt(x - rx * w, y - ry * w), right += snowBareAt(x + rx * w, y + ry * w), beside += snowThickAt(x + rx * (w + 1.2f), y + ry * (w + 1.2f));
        }
        const int laid = snowOwnStrokes(true, false) - g_snowTrail.before;
        const bool good = way > 5.f && laid >= 4 && left >= 6 && right >= 6 && beside >= 6 && vinco::snow::mapLies();
        result(way <= 5.f ? SKIP : good ? PASS : FAIL, "Snow trail: the wheels of a real car", fmt("%.1f m, %d strokes, bare at %d and %d of 8 places under the wheels, snow at %d of 8 beside them, wheels %.2f m apart; ", way, laid, left, right, beside, shape.car.halfWidth * 2.f) + snowCourseSays());
        g_snowTrail.before = snowOwnStrokes(true, false);
    });
    snowPushes("snow trail: backwards", -3.f, 1500);
    once("snow trail: backwards", [] {
        if (!g_snowTest.on || !myVehicle().valid()) return;
        result(snowOwnStrokes(true, false) > g_snowTrail.before ? PASS : FAIL, "Snow trail: backwards", snowCourseSays());
        g_snowTrail.to = whereIs(myVehicle()), g_snowTrail.feet = snowOwnStrokes(true, true);
        TASK::TASK_LEAVE_ANY_VEHICLE(me(), 0, 0);
    });
    wait(4000, "snow trail: you get out");
    once("snow trail: you walk", [] { if (g_snowTest.on) g_snowTrail.out = here(), TASK::TASK_GO_TO_COORD_ANY_MEANS(me(), along(here(), g_snowTrail.way, 0.f, -10.f), 1.0f, Entity{}, FALSE, 0, -1.f); });  // away from the wheels: beside them no print was to be told
    wait(10000, "snow trail: you walk");
    once("snow trail: your feet", [] {
        if (!g_snowTest.on) return;
        TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE);
        const int feet = snowOwnStrokes(true, true) - g_snowTrail.feet;
        if (!vhx::g_snowCourse.openForFeet()) result(feet ? FAIL : SKIP, "Snow trail: prints of your feet", "the map is too coarse for them");
        else result(feet >= 5 ? PASS : FAIL, "Snow trail: prints of your feet", fmt("%d prints; ", feet) + snowCourseSays());
    });
    for (const auto& [name, hour] : {std::pair{"day", 12}, std::pair{"low-sun", 18}, std::pair{"dusk", 20}}) {
        once(std::string("snow trail: ") + name, [hour = hour] {
            if (!g_snowTest.on) return;
            CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
            TASK::TASK_TURN_PED_TO_FACE_COORD(me(), g_snowTrail.from, 1500);
        });
        wait(3500, "snow trail: the light");
        once("snow trail: the camera behind the tracks", [] {  // two metres before where the car began, as high as a knee
            if (!g_snowTest.on) return;
            const Vector3 eye = onGround(along(g_snowTrail.from, g_snowTrail.way, -5.f, -0.6f), 0.7f);
            topicCam(eye, vec(g_snowTrail.to.x, g_snowTrail.to.y, g_snowTrail.to.z), 50.f);
        });
        wait(kSnowLight, "snow trail: the light settles");
        shot(std::string("snowtrail-") + name + "-wheels", [] { return g_snowTest.on; });
        once("snow trail: the camera at your feet", [] { if (g_snowTest.on) lookFrom(here(), g_snowTrail.way + 2.4f, 4.2f, 0.7f, -0.6f, 50.f); });
        wait(kSnowLight, "snow trail: the light settles");
        shot(std::string("snowtrail-") + name + "-you", [] { return g_snowTest.on; });
        for (const bool above : {false, true}) {  // the way you walked: along it, and from above
            once("snow trail: the camera over your prints", [above] {
                if (!g_snowTest.on) return;
                const Vector3 a = onGround(g_snowTrail.out, 0.f), b = onGround(here(), 0.f);
                const float h = headingTo(a, b), far_ = distanceBetween(a, b);
                const Vector3 mid = along(a, h, far_ * 0.6f);
                topicCam(above ? along(mid, h, -0.6f, 0.f, 4.5f) : along(a, h, far_ * 0.3f, 0.9f, 1.5f), mid, 50.f);
            });
            wait(kSnowLight, "snow trail: the light settles");
            shot(std::string("snowtrail-") + name + (above ? "-prints-above" : "-prints"), [] { return g_snowTest.on; });
        }
        once("snow trail: the camera goes", topicCamOff);
    }
    snowTracksEnd(kTitle, "snowtrail");
}
// "snowtraffic": two minutes beside a road. Do the cars of the game leave tracks, does the road get thinner, and what does it cost?
struct { double memory = 0., ms = 0.; int pictures = 0, waits = 0; float worn = 0.f; } g_snowTraffic;
void addSnowTraffic() {
    if (rehearsal()) return once("snow traffic", [] { result(SKIP, "Snow traffic", "only in the game"); });
    constexpr const char* kTitle = "Snow traffic";
    snowTracksReady(kTitle, 12);
    once("snow traffic: the camera", [] {
        if (!g_snowTest.on) return;
        g_snowTraffic = {processMb(), 0., vhx::g_snowCourse.pictures()};
        alignas(16) float node[4] = {}, way[4] = {};
        if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(g_snowTest.from, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE)) g_snowTest.from = vec(node[0], node[1], node[2]), g_snowTest.way = way[0];
        lookFrom(g_snowTest.from, g_snowTest.way + 2.7f, 11.f, 2.6f, 0.2f, 55.f);
    });
    for (const int part : {1, 2, 3}) {
        add("snow traffic: cars go by", 44000, [](ULONGLONG t) {
            if (!g_snowTest.on) return true;
            auto& g = g_snowTraffic;
            g.ms = std::max(g.ms, vinco::ownpicture::lastMs()), g.waits = std::max(g.waits, static_cast<int>(vinco::ownpicture::waiting()));
            for (const auto& s : vhx::g_snowCourse.tracks().all()) if (!s.own) g.worn = std::max(g.worn, vhx::g_snowCourse.wear().at(s.bx, s.by));
            return t >= 40000;
        });
        shot(fmt("snowtraffic-%d", part), [] { return g_snowTest.on; });
    }
    once("snow traffic: what came of it", [] {
        if (!g_snowTest.on) return;
        const auto& g = g_snowTraffic;
        const int others = snowOwnStrokes(false, false), pictures = vhx::g_snowCourse.pictures() - g.pictures;
        const std::string cost = fmt("%d pictures in 120 s, the slowest took %.1f ms, at most %d old ones waited, memory %+.0f MB; ", pictures, g.ms, g.waits, processMb() - g.memory);
        result(others ? PASS : SKIP, "Snow traffic: tracks of others", others ? fmt("%d strokes of others, the road is worn by %.2f at most; ", others, g.worn) + snowCourseSays() : std::string("no car came by"));
        result(pictures <= 180 && g.ms < 8. && g.waits <= static_cast<int>(vinco::ownpicture::kMostWaiting) && processMb() - g.memory < 400. ? PASS : FAIL, "Snow traffic: what the pictures cost", cost + vinco::snow::status());
        topicCamOff();
    });
    snowTracksEnd(kTitle, "snowtraffic");
}
// Does the weather "hail" let snow grow on a car, as its numbers say (up to 0.5)? Changes nothing in memory but what the row "Falling snow" does. The question
// puts a car of its own there: on 2026-12-27 it looked for a parked one, and there was none in the picture.
void addSnowCars() {
    if (rehearsal()) return once("snow on cars", [] { result(SKIP, "Snow on cars", "only in the game"); });
    add("snow on cars: ready", 9000, [](ULONGLONG t) {
        SnowTest& s = g_snowTest;
        if (t == 0) {
            setMenuOpen(false);
            snowShield();
            s.on = true, s.from = snowHere(), s.way = ENTITY::GET_ENTITY_HEADING(me());
            skyKeep(), CLOCK::SET_CLOCK_TIME(16, 0, 0, FALSE);
            s.car = snowDarkCar(kProbeCar, along(s.from, s.way, 7.f), s.way + 1.5707963f);
        }
        if (there(s.car) && t < 5000) return false;
        if (!there(s.car)) return result(SKIP, "Snow on cars", "the game gave no car"), snowEnd(), true;
        const Vector3 at = whereIs(s.car);
        const auto roof = vinco::viewing::ray(vec(at.x, at.y, at.z + 2.5f), vec(at.x, at.y, at.z + 60.f), s.car);
        ENTITY::FREEZE_ENTITY_POSITION(s.car, TRUE);
        line(fmt("snow on cars: a car of ours %.1f m away, ", distanceBetween(at, s.from)) + (roof.any ? fmt("something %.1f m over it: the hail may not reach it", roof.distance + 2.5f) : std::string("open sky over it")));
        return true;
    });
    const auto look = [](const char* name) {
        once("snow on cars: the camera", [] {
            if (!g_snowTest.on || !there(g_snowTest.car)) return;
            lookFrom(whereIs(g_snowTest.car), ENTITY::GET_ENTITY_HEADING(g_snowTest.car) + 0.7f, 5.f, 2.4f, 0.5f, 50.f);
        });
        shot(std::string("snowcars-") + name, [] { return g_snowTest.on && there(g_snowTest.car); });
    };
    look("before");
    for (const auto& [name, seconds] : {std::pair{"after-45", 45}, std::pair{"after-120", 75}, std::pair{"after-200", 80}}) {
        add(std::string("snow on cars: hail, ") + name, seconds * 1000ull + 3000, [seconds = seconds](ULONGLONG t) {
            if (!g_snowTest.on) return true;
            static ULONGLONG next = 0;
            if (t == 0) next = 0, press(kSnowFalls, 3);
            if (t >= next) next = t + 5000, g_wish.nature.skyStays = false, vinco::weather::set(joaat("hail"), GetTickCount64());
            return t >= seconds * 1000ull;
        });
        look(name);
    }
    once("snow on cars: end", [] {
        const bool looked = g_snowTest.on, stayed = looked && there(g_snowTest.car);
        line("snow on cars: " + vinco::snow::status());
        if (looked) result(stayed ? LOOK : SKIP, "Snow on cars", stayed ? "the same car before the hail and after 45, 120 and 200 s" : "the car went away meanwhile");
        snowEnd();  // takes the car away as well
        line(fmt("measure: M%d snow on cars: %s; the pictures snowcars say what is seen", g_round.now, looked ? "hail for 200 s, taken back" : "no car"));
        g_menuHow = stayed ? "answered" : "skipped";
    });
}
}  // namespace vhrt
