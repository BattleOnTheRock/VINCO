// Release test, part "widgets" (2026-12-24): the six later widgets and the hit marker, each where it has something to show. Everything runs
// by itself; the values each of them read stand in the log ("widget values: ..."), and of each there is a picture.
//   on foot      clock and carried weapons, in three designs; an apple into the bag and out again: does the finds widget see both
//   in a car     the cabin: seats, you at the wheel, what the radio says
//   falling      from 45 m up, back to the ground before you land
//   water        off Ocean Beach: 45 seconds under water (the game's own number for the air against the clock), then swimming
//   boat         an Azure on the sea: heading, how it lies, the depth under it
//   aircraft     a Maverick 220 m up without lift: height, sinking, the warning; it is taken away before it comes down
//   hit marker   both looks. Whether a real shot sets it off only a shot can show: the lines "hit marker: ..." of a game with it switched on
// Coordinates: Ocean Beach of travel_goals.h; the water is looked for from there. Models: VINCO_ModelNames.tsv. Included by release_test.inc
// after release_money.inc.
namespace vhrt {
bool g_doWidgets = true;
#define VH_IN " \xE2\x80\xBA "
struct WidgetRun {
    bool on = false, sea = false;
    Vector3 water{}, home{};
    Vehicle craft{};
    std::string raw, seen;
    float first = NAN, last = NAN, least = 1.f;
    int under = 0, looks = 0, warned = 0;
    ULONGLONG next = 0;
} g_wr;
void craftAway() {
    if (g_wr.craft.valid() && ENTITY::DOES_ENTITY_EXIST(g_wr.craft)) {
        if (myVehicle().valid() && myVehicle() == g_wr.craft) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        clearAway(g_wr.craft);
    }
    g_wr.craft = Vehicle{};
}
void moreWidgetsEnd() {  // however the run ends
    if (!g_wr.on) return;
    g_wr.on = false;
    craftAway();
}
void values(const std::string& what) { line("widget values: " + what); }
// A craft of its own for one scene, with you at its controls.
bool inCraft(uint64_t model, const Vector3& at, const char* name, ULONGLONG t) {
    if (t == 0) {
        craftAway();
        if (!spawnVehicle(model, at, ENTITY::GET_ENTITY_HEADING(me()), &g_wr.craft) || !g_wr.craft.valid()) return result(SKIP, name, "the game gave no vehicle (log)"), false;
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_wr.craft, TRUE, TRUE);
        PED::SET_PED_INTO_VEHICLE(me(), g_wr.craft, -1);
        VEHICLE::SET_VEHICLE_ENGINE_ON(g_wr.craft, TRUE, TRUE, FALSE);
    }
    return g_wr.craft.valid();
}
std::string flightSays() {
    const vhgs::FlightState& f = vhgs::g_fl;
    return fmt("height %.1f, sea level %.1f, climb %.1f, heading %.0f, pitch %.0f, roll %.0f, depth %.1f, engine %.2f, hull %.2f, gear %d, in the water %d, in the air %d", f.height, f.sea, f.climb, f.bearing,
               f.tilt.pitch, f.tilt.roll, f.depth, f.engine, f.hull, f.gear, f.wet, f.air);
}
void addMoreWidgets() {
    if (rehearsal()) { once("later widgets", [] { result(SKIP, "Later widgets", "only in the game"); }); return; }
    once("widgets: begin", [] {
        rowsBegin();
        g_wr = {};
        g_wr.on = true, g_wr.home = here();
        g_modsRest = true;
        setMenuOpen(false);
        vhgs::g_widgetsHidden = false;
        for (const char* k : {"View" VH_IN "Speedometer", "View" VH_IN "Weapon widget", "View" VH_IN "Money widget"}) press(k, 0);  // no balance of yours in a picture
        std::string none;
        for (const auto& [row, to] : std::initializer_list<std::pair<const char*, int>>{{"View" VH_IN "Clock widget", 2}, {"View" VH_IN "Finds widget", 2}, {"View" VH_IN "Carried weapons widget", 2},
                 {"View" VH_IN "Swim, climb and fall widget", 1}, {"View" VH_IN "Flight and boat widget", 1}, {"View" VH_IN "Cabin widget", 2}, {"View" VH_IN "Hit marker", 2}})
            if (!press(row, to)) none += (none.empty() ? "" : ", ") + std::string(row);
        result(none.empty() ? PASS : FAIL, "Later widgets: their rows", none.empty() ? "all seven can be switched on" : "not there: " + none);
        keepDesigns(false);
    });
    wait(5000, "widgets: the first reading");  // the round through all weapons takes about two seconds
    for (int d : {static_cast<int>(vhgs::D_VINCO), static_cast<int>(vhgs::D_GAME_LIGHT), static_cast<int>(vhgs::D_PULSE), static_cast<int>(vhgs::D_SLATE), static_cast<int>(vhgs::D_MODERN)}) {
        once(std::string("widgets: ") + vhwlook::kAll[d].name, [d] { for (int w = 8; w < vhgs::kWidgets; ++w) vhgs::designOf(w) = vhwlook::drawnAs(w, d); });
        wait(700);
        shot("later-widgets-on-foot-" + std::to_string(d));
    }
    once("widgets: on foot", [] {
        keepDesigns(true), keepDesigns(false);
        const int hours = CLOCK::GET_CLOCK_HOURS(), day = CLOCK::GET_CLOCK_DAY_OF_WEEK();
        rowResult(vhgs::g_cl.hours == hours && day >= 0 && day < 7 ? PASS : FAIL, "View" VH_IN "Clock widget", fmt("shows %02d:%02d, day %d; the game says hour %d, day %d", vhgs::g_cl.hours, vhgs::g_cl.minutes, vhgs::g_cl.day, hours, day));
        std::string list;
        bool held = false;
        for (const vhmore::Arm& a : vhgs::g_arms) list += " " + a.name + fmt(" %d;", a.rounds), held = held || a.held;
        values("carried:" + list);
        const uint32_t hand = vhgs::g_wp.key;
        rowResult(vhgs::g_arms.empty() ? SKIP : held || !hand ? PASS : LOOK, "View" VH_IN "Carried weapons widget",
                  vhgs::g_arms.empty() ? std::string("you carry no weapon the game names") : fmt("%zu weapons, the one in your hand %s;", vhgs::g_arms.size(), held ? "is among them" : "is not among them") + list);
    });
    // The bag: an apple in and out, booked the way the part "money" does it. What is owed there goes back through moneyTick as well.
    for (int way : {1, -1})
        add(way > 0 ? "widgets: an apple comes" : "widgets: the apple goes", 24000, [way](ULONGLONG t) {
            static int64_t before = 0;
            static bool booked = false;
            const char* const name = way > 0 ? "Finds widget: what comes" : "Finds widget: what goes";
            const auto read = [] { return static_cast<int64_t>(vinco::ledger::count(0xF7680B7A)); };
            if (t == 0) {
                booked = false, before = read();
                if (before < 0 || vinco::ledger::busy() || moneyOwed() || (way < 0 && !g_money.owed[2])) return result(SKIP, name, "the bag cannot be used now"), true;
                g_money.on = true;  // else moneyTick would take the apple back at once
                booked = vinco::ledger::moveGoods(0xF7680B7A, way).ok();
                if (!booked) return result(SKIP, name, "the game did not take it (log)"), true;
            }
            if (read() == before + way && !g_phase) g_phase = 1, g_money.owed[2] = way > 0 ? -1 : 0;
            for (const vhmore::News& n : vhgs::g_news.all())
                if (n.goods == 0xF7680B7A && (way > 0) == (n.by > 0)) return result(PASS, name, fmt("seen after %.1f s", static_cast<double>(t) / 1000.0)), true;
            if (t < 20000) return false;
            return result(g_phase ? FAIL : SKIP, name, g_phase ? "the bag has it, the widget did not see it" : "the apple did not arrive"), true;
        });
    once("widgets: the bag", moneyEnd);  // what is still owed goes back by itself
    shot("later-widgets-finds", [] { return !vhgs::g_news.all().empty(); });
    once("widgets: finds", [] { rowResult(LOOK, "View" VH_IN "Finds widget", "in the picture later-widgets-finds; how long a reading takes: the log line \"finds widget: the bag holds\""); });
    // The hit marker, both looks
    for (const bool down : {false, true}) {
        add(down ? "widgets: hit marker, down" : "widgets: hit marker, a hit", 9000, [down](ULONGLONG t) { return vhgs::g_hitAt = GetTickCount64(), vhgs::g_hitDown = down, t > 200; });
        shot(down ? "later-widgets-hit-down" : "later-widgets-hit");
    }
    once("widgets: hit marker", [] { rowResult(LOOK, "View" VH_IN "Hit marker", fmt("both looks in pictures; real shots seen since the start: %d hits, %d down", vhgs::g_hitsSeen, vhgs::g_downsSeen)); });
    // The cabin
    takeCar("widgets: a car", true);
    wait(2500, "widgets: the cabin");
    shot("later-widgets-cabin", [] { return myVehicle().valid(); });
    once("widgets: the cabin", [] {
        const vhgs::CabinState& c = vhgs::g_ca;
        values(fmt("cabin: %d of %d seats, bits 0x%X, you on %d, radio ", c.taken, c.seats, c.full, c.mine) + "\"" + c.radio + "\", towing \"" + c.tow + "\"");
        rowResult(!myVehicle().valid() ? SKIP : c.in && c.mine == -1 && c.taken >= 1 && c.seats >= 2 ? PASS : FAIL, "View" VH_IN "Cabin widget",
                  fmt("%d of %d seats taken, you on seat %d (-1 is the wheel), radio: ", c.taken, c.seats, c.mine) + (c.radio.empty() ? "none" : c.radio));
    });
    leaveCar(true);
    // A fall, over before the ground
    add("widgets: a fall", 9000, [](ULONGLONG t) {
        static Vector3 stood{};
        static float most = 0.f;
        static bool said = false;
        if (t == 0) {
            stood = here(), most = 0.f, said = false;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(stood.x, stood.y, stood.z + 45.f), FALSE, FALSE, FALSE, 0.f);
        }
        const vhgs::ActionState& a = vhgs::g_ac;
        if (a.act == vhmore::Act::fall || a.act == vhmore::Act::freefall) said = true, most = std::max(most, a.height);
        if (t < 1900 && here().z > stood.z + 16.f) return false;
        values(fmt("falling: doing %d, height %.1f, sinking %.1f", static_cast<int>(a.act), a.height, a.sink));
        ENTITY::SET_ENTITY_VELOCITY(me(), vec(0.f, 0.f, 0.f));
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), stood, FALSE, FALSE, FALSE, 0.f);
        result(said && most > 15.f && most < 60.f ? PASS : said ? LOOK : FAIL, "Swim, climb and fall widget: falling", fmt("highest it showed: %.1f m, 45 m were given", most));
        return true;
    });
    // Water
    add("widgets: to the beach", 30000, [](ULONGLONG t) {
        if (t == 0) beginTeleport(travelGoal<travelGoalAt("Ocean Beach")>(), "the beach");
        return t > 900 && g_tp.phase == 0;
    });
    once("widgets: deep water", [] {
        const Vector3 at = here();
        for (int ring = 3; ring <= 16 && !g_wr.sea; ++ring)
            for (int i = 0; i < 16 && !g_wr.sea; ++i) {
                const float a = 6.2831853f * static_cast<float>(i) / 16.f, d = 30.f * static_cast<float>(ring), x = at.x + std::cos(a) * d, y = at.y + std::sin(a) * d;
                float h = 0.f, bottom = 0.f;
                if (waterAbove(x, y, -25.f, &h) && std::fabs(h) < 2.5f && (!groundUnder(vec(x, y, h), &bottom) || h - bottom > 5.f)) g_wr.water = vec(x, y, h), g_wr.sea = true;
            }
        line(g_wr.sea ? fmt("widgets: water at %.0f %.0f, its surface at %.2f", g_wr.water.x, g_wr.water.y, g_wr.water.z) : std::string("widgets: no deep water within 480 m of the beach"));
    });
    add("widgets: under water", 60000, [](ULONGLONG t) {
        if (!g_wr.sea) return result(SKIP, "Swim, climb and fall widget: the air", "no deep water found"), true;
        const Vector3 deep = vec(g_wr.water.x, g_wr.water.y, g_wr.water.z - 3.5f);
        if (t == 0) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), deep, FALSE, FALSE, FALSE, 0.f), g_wr.next = 0, g_wr.first = g_wr.last = NAN, g_wr.least = 1.f, g_wr.under = g_wr.looks = 0, g_wr.raw.clear();
        if (t >= g_wr.next) {  // once a second; whoever floats up is taken down again
            g_wr.next = t + 1000, ++g_wr.looks;
            const bool under = PED::IS_PED_SWIMMING_UNDER_WATER(me()) != FALSE;
            const float raw = PED::_0x25E96F6F9C85BA19(me());
            g_wr.under += under, g_wr.last = raw;
            if (!std::isfinite(g_wr.first) && t > 2000) g_wr.first = raw;
            if (vhgs::g_ac.act == vhmore::Act::dive) g_wr.least = std::min(g_wr.least, vhgs::g_ac.air);
            if (g_wr.looks % 5 == 1) g_wr.raw += fmt(" %.2f", raw);
            if (!under || here().z > g_wr.water.z - 1.5f) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), deep, FALSE, FALSE, FALSE, 0.f);
        }
        if (t > 14000 && !g_phase) g_phase = 1, values(fmt("under water after 14 s: doing %d, air %.2f, %d s left, depth %.1f, stamina %.2f", static_cast<int>(vhgs::g_ac.act), vhgs::g_ac.air, vhgs::g_ac.seconds, vhgs::g_ac.depth, vhgs::g_ac.stamina));
        if (t < 45000) return false;
        const bool moves = std::isfinite(g_wr.first) && std::isfinite(g_wr.last) && std::fabs(g_wr.first - g_wr.last) > 0.001f;
        result(g_wr.under < 5 ? SKIP : g_wr.least < 0.75f ? PASS : FAIL, "Swim, climb and fall widget: the air",
               fmt("under water in %d of %d looks, least air it showed %.2f, from %s; the game's own number every 5 s:", g_wr.under, g_wr.looks, g_wr.least, vhgs::g_breath.fromGame() ? "the game's number" : "the clock") + g_wr.raw +
                   (moves ? " (it moves)" : " (it stands still: the clock is used)") + (g_infiniteBreath ? "; endless air is on, so this proves nothing" : ""));
        return true;
    });
    shot("later-widgets-under-water", [] { return g_wr.sea; });
    add("widgets: swimming", 8000, [](ULONGLONG t) {
        if (!g_wr.sea) return true;
        if (t == 0) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), vec(g_wr.water.x, g_wr.water.y, g_wr.water.z - 0.4f), FALSE, FALSE, FALSE, 0.f);
        return t > 4500;
    });
    shot("later-widgets-swimming", [] { return g_wr.sea; });
    once("widgets: swimming, what it says", [] {
        if (g_wr.sea) rowResult(vhgs::g_ac.act == vhmore::Act::swim && vhgs::g_ac.stamina >= 0.f ? PASS : LOOK, "View" VH_IN "Swim, climb and fall widget", fmt("in the water: doing %d (1 is swimming), stamina %.2f", static_cast<int>(vhgs::g_ac.act), vhgs::g_ac.stamina));
        else rowResult(SKIP, "View" VH_IN "Swim, climb and fall widget", "no deep water found; the fall was tried");
    });
    // The boat: Azure (azure), class boat
    add("widgets: a boat", 9000, [](ULONGLONG t) {
        if (!g_wr.sea) return true;
        if (!inCraft(0x56A1339AB42CC155ull, vec(g_wr.water.x, g_wr.water.y, g_wr.water.z + 0.6f), "Flight and boat widget: a boat", t)) return true;
        if (t > 2500 && !g_phase) g_phase = 1, VEHICLE::SET_VEHICLE_FORWARD_SPEED(g_wr.craft, 9.f, FALSE);
        return t > 5000;
    });
    shot("later-widgets-boat", [] { return g_wr.craft.valid(); });
    once("widgets: a boat, what it says", [] {
        if (!g_wr.craft.valid()) return;
        const vhgs::FlightState& f = vhgs::g_fl;
        values("boat: " + flightSays());
        result(!myVehicle().valid() ? SKIP : f.craft == vhmore::Craft::boat && std::isfinite(f.depth) ? PASS : f.craft == vhmore::Craft::boat ? LOOK : FAIL, "Flight and boat widget: a boat", flightSays());
        craftAway();
    });
    // The aircraft: Maverick (maverick), class helicopter. It falls; 220 m are enough for five seconds, then you are at the beach again.
    add("widgets: an aircraft", 12000, [](ULONGLONG t) {
        if (t == 0) g_wr.warned = 0;
        const Vector3 at = here();
        if (!inCraft(0x7261F9EAA39B720Eull, vec(at.x, at.y, 220.f), "Flight and boat widget: an aircraft", t)) return true;
        const vhgs::FlightState& f = vhgs::g_fl;
        g_wr.warned = std::max(g_wr.warned, static_cast<int>(vhmore::dangerOf(f.craft, f.height, f.climb)));
        if (t > 700 && !g_phase) g_phase = 1, ENTITY::SET_ENTITY_VELOCITY(g_wr.craft, vec(0.f, 18.f, 2.f));
        return t > 2500 || (t > 700 && here().z < 90.f);
    });
    shot("later-widgets-aircraft", [] { return g_wr.craft.valid(); });
    once("widgets: an aircraft, what it says", [] {
        if (g_wr.craft.valid()) {
            const vhgs::FlightState& f = vhgs::g_fl;
            values("aircraft: " + flightSays());
            const float z = ENTITY::GET_ENTITY_COORDS(g_wr.craft, FALSE).z;
            rowResult(!myVehicle().valid() ? SKIP : f.craft == vhmore::Craft::helicopter && std::fabs(f.sea - z) < 25.f && f.height > 0.f ? PASS : FAIL, "View" VH_IN "Flight and boat widget", flightSays() + fmt("; its real height %.1f, warned %d", z, g_wr.warned));
        } else rowResult(SKIP, "View" VH_IN "Flight and boat widget", "the game gave no helicopter");
        craftAway();
        ENTITY::SET_ENTITY_VELOCITY(me(), vec(0.f, 0.f, 0.f));
        beginTeleport(travelGoal<travelGoalAt("Ocean Beach")>(), "the beach");
    });
    wait(9000, "widgets: back at the beach");
    once("widgets: end", [] {
        moreWidgetsEnd();
        keepDesigns(true);
        g_modsRest = false;
        rowsEnd();
    });
}
#undef VH_IN
}  // namespace vhrt
