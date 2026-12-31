// Release test, words "snowsky", "snowafternoon", "snowdark", "snowstreets", "snowdrive", "snowback" and "snowyours": the rows "Snow on the ground" and "Falling snow" as a
// player has them, with the sky that comes along (snow.inc). Nothing but the rows is touched, so this is what he will see. Each word also says in numbers whether the
// weather was lent, that nothing but snow falls, and that everything is back afterwards. Included after snow_probe.inc.
namespace vhrt {
struct SnowRows { uint32_t before = 0; Vehicle car{}; bool failed = false; } g_snowRows;
constexpr uint32_t kSnowHeavyRain = 0xC989B7CA;
uint32_t snowWeather() { return static_cast<uint32_t>(MISC::GET_PREV_WEATHER_TYPE_HASH_NAME()); }
std::string snowSkySays() {
    return fmt("weather %08X, lent %d, held %d, rain %.2f, ", snowWeather(), vinco::weather::lent() ? 1 : 0, vinco::weather::owned() ? 1 : 0, MISC::GET_RAIN_LEVEL()) + vinco::snow::status();
}
// Off the road, for pictures that are compared: the nearest place of the meadow with no road for some metres all round, and no more than a step higher or lower.
void snowOffRoad() {
    add("snow rows: beside the road", 20000, [](ULONGLONG t) {
        static bool put = false;
        static Vector3 to{};
        if (!g_snowTest.on) return true;
        if (t == 0) {
            put = false;
            const Vector3 from = snowHere();
            for (float far_ = 14.f; far_ <= 70.f && !put; far_ += 7.f)
                for (int i = 0; i < 16 && !put; ++i) {
                    const float a = 0.3927f * static_cast<float>(i);
                    Vector3 p = vec(from.x + std::cos(a) * far_, from.y + std::sin(a) * far_, from.z);
                    float z = 0.f;
                    if (!groundUnder(vec(p.x, p.y, p.z + 4.f), &z) || std::fabs(z + 1.f - from.z) > 1.5f) continue;
                    p.z = z + 1.f;
                    bool road = false;
                    for (int k = 0; k < 9 && !road; ++k) {  // the place itself and eight points nine metres round it
                        const float b = 0.7854f * static_cast<float>(k), r = k ? 9.f : 0.f;
                        road = PATHFIND::IS_POINT_ON_ROAD(vec(p.x + std::cos(b) * r, p.y + std::sin(b) * r, z), Entity{}) != FALSE;
                    }
                    if (!road) put = true, to = p;
                }
            if (!put) return line("snow rows: no place off the road within 70 m, you stay"), true;
            line(fmt("snow rows: %.0f m aside, off the road, at %.1f %.1f %.1f", distanceBetween(from, to), to.x, to.y, to.z));
        }
        holdAt(to);
        if (t < 1500 || (t < 15000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        g_snowTest.from = to, g_snowTest.way = ENTITY::GET_ENTITY_HEADING(me());
        return true;
    });
    wait(1500, "snow rows: you stand there");
    once("snow rows: from here", [] { if (g_snowTest.on) g_snowTest.from = snowHere(); });
}
void snowRowsReady(int hour) {
    once("snow rows: ready", [hour] {
        setMenuOpen(false);
        g_snowRows = {};
        const std::string why = vinco::snow::whyNot();
        if (!why.empty()) return line("snow rows: " + why), result(SKIP, "Snow rows", why);
        SnowTest& s = g_snowTest;
        s.on = true, s.from = snowHere(), s.way = ENTITY::GET_ENTITY_HEADING(me()), s.walk = 2.f;
        snowShield();
        skyKeep(), CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
        weatherBack();                                               // the game chooses, as for somebody who never touched it
        MISC::SET_WEATHER_TYPE(joaat("am_clear"), TRUE, FALSE, FALSE, 0.f, FALSE, FALSE);  // a clear one that goes on by itself
    });
    wait(5000, "snow rows: a clear sky of the game's own");
    once("snow rows: before", [] {
        if (!g_snowTest.on) return;
        g_snowTest.from = snowHere();  // only now: right after the way here you still fall, and in 588 the camera hung ten metres up
        g_snowRows.before = snowWeather(), line("snow rows: before: " + snowSkySays());
    });
}
// The sky as it should be now. `lent`: ours is there. `none`: nothing may fall.
void snowRowsCheck(const char* what, bool lent, bool none = false) {
    once(std::string("snow rows: ") + what, [what, lent, none] {
        if (!g_snowTest.on) return;
        const bool sky = vinco::weather::lent() == lent && (!lent || snowWeather() == vhx::g_snowSky);
        const std::string says = snowSkySays();
        const bool dry = !none || says.find("falling now") == std::string::npos || says.find(" at 0.00 with") != std::string::npos;
        if (!sky || !dry) g_snowRows.failed = true;
        result(sky && dry ? PASS : FAIL, std::string("Snow rows: ") + what, says);
    });
}
void snowRowsOff() {
    once("snow rows: off", [] { if (g_snowTest.on) press(kSnowGround, 0), press(kSnowFalls, 0); });
    wait(4000, "snow rows: the weather from before");
    once("snow rows: is all of it back", [] {
        if (!g_snowTest.on) return;
        const bool good = !vinco::weather::lent() && !vinco::weather::owned() && snowWeather() == g_snowRows.before && !vinco::snow::lies();
        if (!good) g_snowRows.failed = true;
        result(good ? PASS : FAIL, "Snow rows: off, the weather from before", fmt("before %08X; ", g_snowRows.before) + snowSkySays());
    });
    shot("snowrows-off", [] { return g_snowTest.on; });
}
void snowRowsEnd(const char* title) {
    once("snow rows: end", [title] {
        const bool looked = g_snowTest.on, failed = g_snowRows.failed;
        if (there(g_snowRows.car)) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE), removeEntity(g_snowRows.car);
        g_snowRows = {};
        snowEnd();
        line(fmt("measure: M%d snow rows, %s: %s; the pictures snow3 and snowrows say how it looks", g_round.now, title, !looked ? "not touched" : failed ? "NOT as it should be" : "as it should be"));
        g_menuHow = looked ? "answered" : "skipped";
    });
}
// The car drives by itself through the snow; pictures from behind it.
void snowRowsDrive() {
    add("snow rows: a car on the road", 30000, [](ULONGLONG t) {
        static ULONGLONG next = 0;
        if (t == 0) next = 0;
        if (!g_snowTest.on) return true;
        if (t < next) return false;
        next = t + 1200;
        Vehicle& car = g_snowRows.car;
        if (!there(car)) {
            alignas(16) float node[4] = {}, way[4] = {};
            if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(g_snowTest.from, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE))
                car = topicCar(kProbeCar, vec(node[0], node[1], node[2]), way[0]);
        } else if (!myVehicle().valid()) {
            PED::SET_PED_INTO_VEHICLE(me(), car, -1);
        } else {
            VEHICLE::SET_VEHICLE_ENGINE_ON(car, TRUE, TRUE, FALSE);
            TASK::TASK_VEHICLE_DRIVE_WANDER(me(), car, 13.f, 786603, FALSE);
            return true;
        }
        if (t > 26000) return result(SKIP, "Snow rows: a drive", "no car, or you did not get into it"), true;
        return false;
    });
    const auto drives = [] { return g_snowTest.on && myVehicle().valid(); };
    for (const char* name : {"snowrows-drive-1", "snowrows-drive-2", "snowrows-drive-3"}) {
        wait(11000, "snow rows: it drives");
        once("snow rows: the camera", [drives] {
            if (!drives()) return;
            const Vehicle v = myVehicle();
            lookFrom(whereIs(v), ENTITY::GET_ENTITY_HEADING(v) + 2.9f, 8.f, 2.6f, 0.4f, 55.f);
            line(fmt("snow rows: %.0f kph", ENTITY::GET_ENTITY_SPEED(v) * 3.6f));
        });
        shot(name, drives);
    }
    once("snow rows: the camera goes", topicCamOff);
}
void addSnowRows(int what) {  // 0 noon, 1 afternoon, 2 night, 3 town, 4 a drive, 5 on and off, 6 the player's own weather
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    static const char* const kTitles[] = {"noon", "the afternoon", "the night", "in town", "a drive", "on and off", "your own weather comes first"};
    snowRowsReady(what == 1 ? 15 : what == 2 ? 22 : what == 6 ? 16 : 12);
    switch (what) {
    case 0: case 1: case 3:
        addSnowState("rows-ground", 2, 0, 0, 16), snowRowsCheck("the sky came along, and it does not rain", true, true);
        addSnowState("rows-few", 2, 1, 0, 9);
        addSnowState("rows-snowfall", 2, 2, 0, 9);
        addSnowState("rows-dense", 2, 3, 0, 9), snowRowsCheck("the sky stays while it snows", true);
        if (what == 0) addSnowState("rows-thin", 1, 2, 0, 9);
        break;
    case 2:
        addSnowState("rows-night", 2, 0, 0, 14), snowRowsCheck("the sky came along, and it does not rain", true, true);
        addSnowState("rows-night-snowfall", 2, 2, 0, 9);
        addSnowState("rows-night-dense", 2, 3, 0, 9);
        addSnowState("rows-night-flakes-alone", 0, 3, 0, 9), snowRowsCheck("flakes alone bring no sky", false);
        break;
    case 4:
        addSnowState("rows-drive", 2, 2, 0, 12), snowRowsCheck("the sky came along", true);
        snowRowsDrive();
        break;
    case 5:
        for (int i = 0; i < 3; ++i) {
            addSnowState(i ? i == 1 ? "rows-on-again" : "rows-on-third" : "rows-on", 2, i == 1 ? 2 : 0, 0, 10), snowRowsCheck("on: the sky is there", true);
            snowRowsOff();
        }
        break;
    default:
        addSnowState("rows-yours-before", 2, 0, 0, 10), snowRowsCheck("first the sky of the snow", true);
        once("snow rows: you choose a weather", [] { if (g_snowTest.on) g_wish.nature.sky = 3, setWeather(3); });  // mixed
        wait(7000, "snow rows: your weather");
        snowRowsCheck("your weather took its place, the snow stays", false);
        shot("snowrows-yours", [] { return g_snowTest.on; });
        once("snow rows: off", [] { if (g_snowTest.on) press(kSnowGround, 0); });
        wait(4000, "snow rows: your weather goes on");
        once("snow rows: your weather is left alone", [] {
            if (!g_snowTest.on) return;
            const bool good = vinco::weather::owned() && !vinco::weather::lent() && !vinco::snow::lies();
            if (!good) g_snowRows.failed = true;
            result(good ? PASS : FAIL, "Snow rows: your weather stays when the snow goes", snowSkySays());
        });
        return snowRowsEnd(kTitles[what]);
    }
    if (what != 5) snowRowsOff();
    snowRowsEnd(kTitles[what]);
}
// All 1409 numbers the game has worked out for its light, sky, clouds and fog (the temperature is number 1136, read there on 2026-12-27), once for each state, into
// snow-sky.tsv. In 588 the ground was blinding and in 592 it was not: same place, hour, sky and rows. Which of the numbers differ says why. Reads only.
void snowSkyNumbers(const std::string& name) {
    once("snow: the numbers of the sky", [name] {
        if (!g_snowTest.on) return;
        constexpr uint32_t kSkyNumbers = 0xAB48D40;
        static float all[1409];
        const uint64_t at = vinco::image::place(kSkyNumbers);
        if (!at || !vinco::image::copyOut(at, all, sizeof all)) return line("snow: the numbers of the sky cannot be read");
        std::ofstream rows(g_folder / L"snow-sky.tsv", std::ios::binary | std::ios::app);
        for (size_t i = 0; i < std::size(all); ++i) rows << fmt("%s\t%d\t%.6g\n", name.c_str(), static_cast<int>(i), all[i]);
        line("snow: the numbers of the sky: " + name + ", " + snowSkySays());
    });
}
void snowToneState(const char* name, uint32_t tint, uint32_t sky, int falling, int seconds, int hour = 0) {
    once("snow: the tone", [tint, sky, hour] {
        if (!g_snowTest.on) return;
        vinco::snow::Look l = vinco::snow::rowsLook();
        l.tint = tint, l.tintFourth = 0xFF, vhx::g_snowSky = sky, vinco::snow::look(l);
        if (hour) CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
    });
    addSnowState(name, 2, falling, 0, seconds);
    snowSkyNumbers(name);
}
// "snowtone": four tones and two skies beside each other, always from the same spot with you in the picture. White as it is gives back all of the light; real snow
// about eight tenths, and the sky of heavy rain makes ours greenish, so the tones have a little less green. "snowsteady": does the look change by itself while it lies?
void addSnowTone(bool steady) {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    constexpr uint32_t kThunder = 0x65579A43, kLight = 0xD2CADA, kMiddle = 0xB2A8B8, kDark = 0x928A98;  // blue, green, red
    snowRowsReady(12);
    if (steady) {
        for (const char* name : {"steady-start", "steady-1-min", "steady-2-min", "steady-3-min"}) snowToneState(name, 0, kSnowHeavyRain, 0, name[7] == 's' ? 14 : 55);
        snowToneState("steady-night", 0, kSnowHeavyRain, 0, 20, 22);
        snowToneState("steady-noon-again", 0, kSnowHeavyRain, 0, 20, 12);
    } else {
        snowToneState("tone-white", 0, kSnowHeavyRain, 2, 14);
        snowToneState("tone-light", kLight, kSnowHeavyRain, 2, 10);
        snowToneState("tone-middle", kMiddle, kSnowHeavyRain, 2, 10);
        snowToneState("tone-dark", kDark, kSnowHeavyRain, 2, 10);
        snowToneState("tone-middle-thunder", kMiddle, kThunder, 2, 14);
        snowToneState("tone-white-thunder", 0, kThunder, 2, 10);
        snowToneState("tone-white-again", 0, kSnowHeavyRain, 2, 14);
        snowToneState("tone-middle-afternoon", kMiddle, kSnowHeavyRain, 2, 12, 15);
        snowToneState("tone-middle-night", kMiddle, kSnowHeavyRain, 3, 12, 22);
    }
    once("snow: the tone goes", [] { vhx::g_snowSky = vhx::kSnowSky, vinco::snow::look(vinco::snow::rowsLook()); });
    snowRowsOff();
    snowRowsEnd(steady ? "does it stay as it is" : "four tones");
}
// "snowsun": is it the sun that makes the snow blinding after a while (613)? The same spot with all of the sun, less of it and none, at once and after a minute, under the
// lent cloud and under a sky of your own; then with the hours as a player has them. The game's number for the direct light is read back each time.
void snowSunState(const char* name, float gone, int falling, int seconds, int hour = 0) {
    once("snow: the sun", [gone, hour] {
        if (!g_snowTest.on) return;
        vhx::g_snowShadeAsked = gone;
        if (hour) CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE);
    });
    addSnowState(name, 2, falling, 0, seconds);
    once("snow: how much of the sun is left", [name = std::string(name), gone] {
        if (!g_snowTest.on) return;
        float left = -1.f;
        const uint64_t at = vinco::image::place(0xAB48D40 + 3 * 4);  // light_dir_mult, number 3 of the 1409
        if (!at || !vinco::image::read(at, left)) return line("snow: the number of the sun cannot be read");
        const std::string says = fmt("%.3f of the direct light left, filter slot %d", left, GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX());
        if (gone == 1.f) result(left < 0.02f ? PASS : FAIL, "Snow: " + name + ": the sun is gone", says);
        else line("snow: " + name + ": " + says);
    });
    snowSkyNumbers(name);
}
// "snowsoon": with the rows the ground was still blinding six seconds after the snow came and good only later. Either the lent cloud comes slowly, or the game's
// eye gets used to it slowly. First as a player has it, second with a tone a little darker than white, third with the cloud there a minute before the snow:
// is that one good at once, it was the cloud. The numbers of the sky go into the file each time.
void addSnowSoon() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    static const char* const kNames[3][5] = {{"soon-1", "soon-2", "soon-3", "soon-4", "soon-5"}, {"soon-tone-1", "soon-tone-2", "soon-tone-3", "soon-tone-4", "soon-tone-5"},
                                             {"soon-cloud-1", "soon-cloud-2", "soon-cloud-3", "soon-cloud-4", "soon-cloud-5"}};
    for (int way = 0; way < 3; ++way) {
        once("snow: soon after", [way] {
            if (!g_snowTest.on) return;
            vinco::snow::Look l = vinco::snow::rowsLook();
            l.tint = way == 1 ? 0xD2CADA : 0, l.tintFourth = 0xFF;
            vinco::snow::look(l), CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE);
            MISC::SET_WEATHER_TYPE(way == 2 ? kSnowHeavyRain : joaat("am_clear"), TRUE, FALSE, FALSE, 0.f, FALSE, FALSE);
        });
        wait(60000, way == 2 ? "snow: the cloud alone, a minute" : "snow: a clear sky, a minute");
        snowSkyNumbers(std::string(kNames[way][0]) + "-before");
        for (int i = 0; i < 5; ++i) snowSunState(kNames[way][i], -1.f, 0, i < 3 ? 3 : 15);
        once("snow: the row goes off", [] { if (g_snowTest.on) press(kSnowGround, 0); });
        wait(4000, "snow: off");
    }
    once("snow: the tone goes", [] { vinco::snow::look(vinco::snow::rowsLook()); });
    snowRowsEnd("the first minute");
}
// "snowtonesize": with a tone the ground right before the camera goes almost black (012 to 020 of question 702), with white it does not. Is it our small picture, whose
// four points the game reads differently close by, or the tone itself? The same view with pictures of 4, 64 and 1024 points, white beside them, and from straight above.
void addSnowToneSize() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    static constexpr struct { const char* name; uint32_t tint; int side; float up; } kSteps[] = {{"tonesize-white", 0, 4, 0.f}, {"tonesize-4", 0xD2CADA, 4, 0.f}, {"tonesize-64", 0xD2CADA, 64, 0.f},
        {"tonesize-1024", 0xD2CADA, 1024, 0.f}, {"tonesize-almost-white", 0xFCFCFC, 4, 0.f}, {"tonesize-4-above", 0xD2CADA, 4, 6.f}, {"tonesize-white-above", 0, 4, 6.f}};
    for (const auto& step : kSteps) {
        once("snow: a picture for the tone", [&step] {
            if (!g_snowTest.on) return;
            vinco::snow::Look l = vinco::snow::rowsLook();
            l.tint = step.tint, l.tintFourth = 0xFF, l.tintSide = step.side, vinco::snow::look(l);
            if (step.up > 0.f) snowFromAbove(step.up);
        });
        if (step.up <= 0.f) {
            addSnowState(step.name, 2, 0, 0, 8);
        } else {
            wait(4000, "snow: from above");
            shot(std::string("snow3-") + step.name, [] { return g_snowTest.on; });
        }
    }
    once("snow: the tone goes", [] { vinco::snow::look(vinco::snow::rowsLook()), topicCamOff(); });
    snowRowsOff();
    snowRowsEnd("how large the picture of the tone has to be");
}
// 704. The dark ground before the camera: does it go by itself when the camera stands still? One cut, then a picture after each of these times.
void addSnowSettle() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    addSnowState("settle", 2, 0, 0, 20);
    for (const bool plain : {false, true}) {  // the second time without the picture for the tone
        once("snow: the tone", [plain] {
            if (!g_snowTest.on) return;
            vinco::snow::Look l = vinco::snow::rowsLook();
            if (plain) l.tint = 0;
            vinco::snow::look(l);
        });
        wait(9000, "snow: the ground gets its colour");
        once("snow: one cut", [] { if (g_snowTest.on) lookFrom(g_snowTest.from, g_snowTest.way + 2.6f, 9.f, 2.6f, 0.5f, 60.f); });
        int after = 0;
        for (const int at : {0, 1, 3, 8, 20}) {
            if (at > after) wait(static_cast<ULONGLONG>(at - after) * 1000, "snow: the camera stands");
            after = at;
            shot(std::string("snowsettle-") + (plain ? "white-" : "tone-") + std::to_string(at) + "s", [] { return g_snowTest.on; });
        }
        once("snow: the camera goes", topicCamOff);
    }
    once("snow: the tone goes", [] { vinco::snow::look(vinco::snow::rowsLook()); });
    snowRowsOff();
    snowRowsEnd("how long the light takes after a cut");
}
// 705. Flakes at noon: dark dots in front of white ground. Which kind, how many and how near disturb the least?
void addSnowDayFlakes() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    static constexpr struct { const char* name; uint32_t kind; float drops, box; } kSteps[] = {{"dayflakes-rows", vinco::snow::kHeavySnow, 20.f, 5.5f}, {"dayflakes-fewer", vinco::snow::kHeavySnow, 8.f, 5.5f},
        {"dayflakes-light", vinco::snow::kLightSnow, 20.f, 5.5f}, {"dayflakes-further", vinco::snow::kHeavySnow, 20.f, 9.f}, {"dayflakes-light-further", vinco::snow::kLightSnow, 30.f, 9.f}};
    for (const auto& step : kSteps) {
        once("snow: other flakes", [&step] {
            if (!g_snowTest.on) return;
            vinco::snow::Look l = vinco::snow::rowsLook();
            l.flakes = step.kind, l.drops = step.drops, l.box = step.box, vinco::snow::look(l);
        });
        addSnowState(step.name, 2, 2, 0, 10);
    }
    once("snow: the flakes of the rows", [] { vinco::snow::look(vinco::snow::rowsLook()); });
    snowRowsOff();
    snowRowsEnd("which flakes disturb the least by day");
}
// 706. Close to the ground the lower half of the picture gets dark, bare road and white lines too (035, 060 of 2026-12-27). Is that the snow, our filter for the sun, or
// the game? The same cameras each time: low, a metre higher and about as you play. First with snow after a minute, then without the filter, then white instead of the
// tone, then with no snow at all, under the same cloud and under a clear sky.
void snowNearShots(const char* name) {
    static constexpr struct { const char* name; float back, up, down, fov; } kViews[] = {{"low", 2.6f, 0.4f, -0.8f, 50.f}, {"higher", 2.6f, 1.4f, -0.8f, 50.f}, {"play", 4.f, 1.9f, 0.6f, 55.f}};
    for (const auto& v : kViews) {
        once("snow near: the camera", [&v] { if (g_snowTest.on) lookFrom(g_snowTest.from, g_snowTest.way + 0.6f, v.back, v.up, v.down, v.fov); });
        wait(4000, "snow near: the light settles");
        shot(std::string("snownear-") + name + "-" + v.name, [] { return g_snowTest.on; });
    }
    once("snow near: the camera goes", topicCamOff);
    once("snow near: said", [name = std::string(name)] { if (g_snowTest.on) line(fmt("snow near: %s: filter slot %d, ", name.c_str(), GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX()) + snowSkySays()); });
}
void addSnowNear() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    once("snow near: with the tone", [] {  // what the rows had then
        if (!g_snowTest.on) return;
        vinco::snow::Look l = vinco::snow::rowsLook();
        l.tint = 0xD2CADA, l.tintFourth = 0xFF, vinco::snow::look(l);
    });
    addSnowState("near", 2, 0, 0, 55);
    snowNearShots("snow");
    once("snow near: without the filter", [] { if (g_snowTest.on) vhx::g_snowShadeAsked = 0.f; });
    wait(6000, "snow near: the sun comes back");
    snowNearShots("no-filter");
    once("snow near: white", [] {
        if (!g_snowTest.on) return;
        vhx::g_snowShadeAsked = -1.f;
        vinco::snow::Look l = vinco::snow::rowsLook();
        l.tint = 0, vinco::snow::look(l);
    });
    wait(9000, "snow near: the ground gets white");
    snowNearShots("white");
    once("snow near: the snow goes", [] { if (g_snowTest.on) vinco::snow::look(vinco::snow::rowsLook()), press(kSnowGround, 0); });
    wait(4000, "snow near: the weather from before");
    once("snow near: the same cloud", [] { if (g_snowTest.on) MISC::SET_WEATHER_TYPE(kSnowHeavyRain, TRUE, FALSE, FALSE, 0.f, FALSE, FALSE); });
    wait(20000, "snow near: the cloud comes");
    snowNearShots("bare-cloud");
    once("snow near: a clear sky", [] { if (g_snowTest.on) MISC::SET_WEATHER_TYPE(joaat("am_clear"), TRUE, FALSE, FALSE, 0.f, FALSE, FALSE); });
    wait(20000, "snow near: the sky clears");
    snowNearShots("bare-clear");
    snowRowsEnd("what makes the ground dark close by");
}
// 727. Which sky? Once the cloud of heavy rain has come all the way (two minutes), noon is as dark as dusk, and green: the ground 125 where it was 223 a minute after the
// start (616 and 706). The sun is taken away by the filter anyway, so a brighter cover of cloud may do. Heavy rain itself is known from 726.
void addSnowSky() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    static constexpr struct { const char *name, *falls; uint32_t sky; } kSteps[] = {{"overcast-bright", "overcast-bright-snowfall", 0xFFC32DA9}, {"overcast", "overcast-snowfall", 0x5EBC0DF0}};  // am_overcast_bright_w, am_overcast
    snowRowsReady(12);
    snowOffRoad();
    for (const auto& step : kSteps) {
        once("snow: another sky", [&step] { if (g_snowTest.on) vhx::g_snowSky = step.sky; });
        addSnowState(step.name, 2, 0, 0, 115);
        once("snow: said", [&step] { if (g_snowTest.on) line(std::string("snow sky: ") + step.name + ": " + snowSkySays()); });
        addSnowState(step.falls, 2, 2, 0, 8);
    }
    once("snow: the sky of the rows", [] { vhx::g_snowSky = vhx::kSnowSky; });
    snowRowsOff();
    snowRowsEnd("which sky");
}
// 726. The last choice for the colour. 706 said: a picture of our own makes the ground dark close by, the game's does not, but the game's is a little blue green (red 25
// below green). Is it the fourth number of our points? And does a filter that leaves some of the sun take the colour away? The game's own first and last, so that a
// sky that wanders is not taken for an answer.
void addSnowColour() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    // Asked first on 2026-12-27 with seven looks in one row: the game's own was 193 close by at the start and 82 four minutes later, under a cloud that still grew, and cars
    // stood in the pictures. So only the two that are left, in turn, off the road, and once the cloud is all there. A filter that leaves some of the sun is out: it shows the road's lines.
    static constexpr struct { const char* name; uint32_t tint; uint8_t fourth; float shade; } kSteps[] = {{"own-1", 0, 0xFF, -1.f}, {"tone-0-1", 0xD2CADA, 0, -1.f},
        {"own-2", 0, 0xFF, -1.f}, {"tone-0-2", 0xD2CADA, 0, -1.f}};
    snowRowsReady(12);
    snowOffRoad();
    addSnowState("end", 2, 0, 0, 200);  // the lent cloud takes its time to come
    for (const auto& step : kSteps) {
        once("snow near: another colour", [&step] {
            if (!g_snowTest.on) return;
            vinco::snow::Look l = vinco::snow::rowsLook();
            l.tint = step.tint, l.tintFourth = step.fourth, vinco::snow::look(l), vhx::g_snowShadeAsked = step.shade;
        });
        wait(7000, "snow near: it settles");
        snowNearShots(step.name);
    }
    once("snow near: as the rows have it", [] { vhx::g_snowShadeAsked = -1.f, vinco::snow::look(vinco::snow::rowsLook()); });
    snowRowsEnd("which colour stays");
}
void addSnowSun() {
    if (rehearsal()) return once("snow", [] { result(SKIP, "Snow", "only in the game"); });
    snowRowsReady(12);
    snowSunState("sun-all", 0.f, 0, 14);
    snowSunState("sun-all-1-min", 0.f, 0, 50);
    snowSunState("sun-half", 0.5f, 0, 6);
    snowSunState("sun-fifth", 0.8f, 0, 6);
    snowSunState("sun-none", 1.f, 0, 6);
    snowSunState("sun-none-1-min", 1.f, 0, 50);
    snowSunState("sun-none-snowfall", 1.f, 2, 8);
    snowSunState("sun-rows-16", -1.f, 0, 8, 16);
    snowSunState("sun-rows-19", -1.f, 0, 8, 19);
    snowSunState("sun-none-night", 1.f, 0, 8, 23);
    once("snow: a sky of your own", [] { if (g_snowTest.on) g_wish.nature.sky = 3, setWeather(3); });  // mixed: sun and clouds
    snowSunState("sun-own-sky-all", 0.f, 0, 12, 13);
    snowSunState("sun-own-sky-fifth", 0.8f, 0, 6);
    snowSunState("sun-own-sky-none", 1.f, 0, 6);
    once("snow: the row goes off", [] { if (g_snowTest.on) vhx::g_snowShadeAsked = -1.f, press(kSnowGround, 0); });
    wait(3000, "snow: the sun comes back");
    once("snow: is the filter back", [] {
        if (!g_snowTest.on) return;
        const int slot = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
        if (slot != -1) g_snowRows.failed = true;
        result(slot == -1 ? PASS : FAIL, "Snow: the filter is off again with the snow", fmt("slot %d", slot));
    });
    snowRowsEnd("the sun");
}
}  // namespace vhrt
