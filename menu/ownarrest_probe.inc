// Release test, part "ownarrest" (2026-12-22): you give yourself up and the patrol car of City services takes you to the police station of
// Hamlet (parts/city-services/ownarrest.lua). The mods do the work; here the reason for it is made (one star, a test officer who looks at
// you, empty hands, standing still), and four times a second it is looked at from outside what became of it, with the time and the place:
// an officer beside you, the cuffs (IS_PED_CUFFED), the back seat, the car's way, the hall, the cuffs off. Four courses:
//   whole    a short part of the ride, the hall, the question of the part Prison, a yes, the sentence, "Stop it": back where you gave up
//   off      City services is switched off while the car drives with you in cuffs
//   run      you are gone 14 m from the officer in cuffs: the star is back
//   taken    two stars, "Stand still to give up" is off and an officer arrests you the game's way: ours has to take over (user, 2026-12-26)
// After each: no cuffs, no car, no star, both rows of the menu as they were, the same money, the same hand, and the key W moves you.
// It costs nothing: no fine is paid, the sentence is stopped, and the game's own arrest (which costs) is not waited for: with an officer
// near it took longer than the five seconds the mod needs. Should it come all the same, the test says so. The mods log every step
// ("city: own arrest: ..."). Better Life runs with a copy of your settings meanwhile (partsOn). Included by release_test.inc after
// custody_probe.inc, whose helpers it uses.
namespace vhrt {
bool moneyBackRuns(), arrestKeep(), arrestKept();  // estate_probe.inc: what the game's own arrest takes goes back
int64_t arrestTook();
int arrestBackState(std::string* says);  // 0 on its way, 1 as before, -1 not all of it
void arrestBack(ULONGLONG afterMs);
enum { OWN_WHOLE, OWN_OFF, OWN_RUN, OWN_TAKEN };
struct OwnRun {
    bool ready = false, on = false, watching = false, ignoring = false, police = false, everyone = false;  // watching: from the star on
    int course = 0, seat = -9, answers[4] = {}, rows = 0;                                                  // rows: how many of the two were seen on
    Ped officer{};
    Vehicle car{};
    Vector3 home{}, last{}, stood{}, base{};
    float baseTurn = 0.f;
    float crept = -1.f, gap = -1.f, walked = 0.f, apart = 0.f;  // the car, from "led" until everybody sits; the officer while you walk; your own pace
    int halts = 0, looks = 0;                                  // how often you stood on the way
    bool going = false;
    float heading = 0.f, driven = 0.f, nearest = -1.f, top = 0.f, went = -1.f;
    uint32_t weapon = 0;
    int64_t money = 0;
    bool never = false, ignore = false, begun = false, key = false;
    ULONGLONG start = 0, next = 0;
    double held = -1, dark = -1, gave = -1, hands = -1, cuffed = -1, led = -1, seated = -1, both = -1, moves = -1, hall = -1, loose = -1, over = -1;  // seconds from the star on
    std::string says, why;
} g_ownRun;
// The officer of the patrol car: of the people Better Life made the one on foot who is nearest to you.
Ped lifeOnFoot(const Vehicle& car) {
    Ped best{};
    const size_t i = modNumber(kLife);
    if (i == SIZE_MAX || !car.valid()) return best;
    float least = 60.f;
    for (const Entity& e : g_lua.mods()[i]->spawned) {
        if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_PED(e) || !PED::IS_PED_ON_FOOT(e)) continue;
        if (const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), here()); d < least) least = d, best = e;
    }
    return best;
}
std::string ownSays() { return modSays("City services", "Your own arrest"); }
bool ownGoes(const std::string& s) {  // F.text() of ownarrest.lua while it runs
    for (const char* x : {"the patrol car is called", "an officer is coming", "in cuffs, the car is on its way", "you are led to the car", "the officer gets in", "on the way to the station", "you get out", "at the station"}) if (s == x) return true;
    return false;
}
double ownNow() { return static_cast<double>(clockNow() - g_ownRun.start) / 1000.0; }
bool ownFirst(double& mark, bool is, const char* what) {  // the first time something is so: a line with the time and the place
    if (!is || mark >= 0) return false;
    mark = ownNow();
    line(fmt("ownarrest: %s after %.1f s at ", what, mark) + custodyAt());
    return true;
}
void ownTick() {
    OwnRun& r = g_ownRun;
    if (!r.on || !r.watching || clockNow() < r.next) return;
    r.next = clockNow() + 250;
    const Ped p = me();
    if (!p.valid()) return;
    const std::string says = ownSays();
    if (says != r.says) line(fmt("ownarrest: %.1f s: ", ownNow()) + says + " | " + modSays("Prison", "Sentence")), r.says = says;
    const bool goes = ownGoes(says);
    if (r.course == OWN_TAKEN) {
        ownFirst(r.held, PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE || (r.gave < 0 && TASK::IS_PED_CUFFED(p) != FALSE), "the game arrests you");
        ownFirst(r.dark, r.cuffed < 0 && CAM::IS_SCREEN_FADED_OUT() != FALSE, "the picture is dark before our cuffs");
    }
    ownFirst(r.gave, goes || says.rfind("not as a scene", 0) == 0, "you gave yourself up");
    if (r.gave < 0) return;
    ownFirst(r.hands, says == "an officer is coming" || says == "in cuffs, the car is on its way", "hands up");  // beside you already he cuffs you at once
    if (r.cuffed < 0) for (const Ped& q : peopleNearby(15.f, 16, 8)) if (policePed(q) && PED::IS_PED_ON_FOOT(q)) { const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(q, FALSE), here()); if (r.nearest < 0.f || d < r.nearest) r.nearest = d; }
    const bool cuffs = TASK::IS_PED_CUFFED(p) != FALSE;
    ownFirst(r.cuffed, cuffs, "IS_PED_CUFFED");
    if (r.cuffed >= 0 && r.loose < 0) {  // does the game take our cuffs for an arrest of its own?
        const bool now[4] = {PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE, PLAYER::IS_PLAYER_BEING_ARRESTED_C7F3() != FALSE, vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0, CAM::IS_SCREEN_FADED_OUT() != FALSE};
        for (int i = 0; i < 4; ++i) r.answers[i] += now[i];
    }
    r.rows = std::max(r.rows, g_wish.law.noStars + g_wish.law.blindPolice);
    ownFirst(r.led, says == "you are led to the car", "led to the car");
    if (!r.car.valid() || !ENTITY::DOES_ENTITY_EXIST(r.car)) {
        r.car = Vehicle{};
        if (const size_t i = modNumber(kLife); i != SIZE_MAX)
            for (const Entity& e : g_lua.mods()[i]->spawned)
                if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_VEHICLE(e) && (ENTITY::GET_ENTITY_MODEL(e) == kPatrolCars[0] || ENTITY::GET_ENTITY_MODEL(e) == kPatrolCars[1])) r.car = e;
    }
    if (r.car.valid()) {
        int seat = -9;
        for (int s = 2; s >= 0; --s) if (const Ped q = VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.car, s); q.valid() && q == p) seat = s;
        if (seat >= 0) r.seat = seat;
        ownFirst(r.seated, seat >= 0, "you sit in the patrol car");
        const Ped wheel = VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.car, -1), beside = VEHICLE::GET_PED_IN_VEHICLE_SEAT(r.car, 0);
        ownFirst(r.both, seat > 0 && wheel.valid() && beside.valid(), "the driver and the officer sit in it as well");
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(r.car, FALSE);
        const float speed = ENTITY::GET_ENTITY_SPEED(r.car);
        if (r.led >= 0 && r.moves < 0) {  // the car waits (user, 2026-12-23: it jumped forward with only you in it), and the officer walks with you
            if (r.crept < 0.f) r.crept = 0.f, r.stood = at;
            if (r.both < 0) r.crept = std::max(r.crept, distanceBetween(at, r.stood));
            const float mine = ENTITY::GET_ENTITY_SPEED(p);
            if (mine > 0.8f) r.going = true;
            if (r.seated < 0 && r.going && distanceBetween(here(), at) > 4.8f) {  // on the way, not yet at the door: he stops there, 3.6 m from the car's middle (2026-12-23, 02:11)
                const Ped cop = lifeOnFoot(r.car);
                const float d = cop.valid() ? distanceBetween(ENTITY::GET_ENTITY_COORDS(cop, FALSE), here()) : 25.f;
                r.gap = std::max(r.gap, d), r.apart += d, ++r.looks, r.walked = std::max(r.walked, mine);
                if (mine < 0.3f) r.going = false, ++r.halts;
            }
        }
        if (r.both >= 0 && seat >= 0) {
            if (ownFirst(r.moves, speed > 1.f, "the car moves")) r.last = at;
            if (r.moves >= 0) {
                const float step = distanceBetween(at, r.last);
                if (step < 40.f) r.driven += step;
                r.last = at, r.top = std::max(r.top, speed);
            }
        }
    }
    ownFirst(r.hall, r.cuffed >= 0 && custodyOff(kStation) < 5.f && std::fabs(here().z - kStation[2]) < 1.5f && says == "at the station", "in the hall of the station");
    ownFirst(r.loose, r.cuffed >= 0 && !cuffs, "the cuffs are off");
    if (ownFirst(r.over, !goes, "the scene is over")) r.why = says, line("ownarrest: it says: " + says);
}
void ownKey(bool down) {
    if (g_ownRun.key == down) return;
    g_ownRun.key = down;
    sendKey('W', down);
}
void ownEnd() {
    OwnRun& r = g_ownRun;
    ownKey(false);
    if (!r.ready) return;
    if (r.on) g_lua.event("own_arrest_stop", "{}");
    topicCamOff();
    if (thereIs(r.officer) > 0.5) deletePerson(r.officer);
    if (arrestKept()) arrestBack(20000);  // stopped in the middle: the game takes its money some seconds after the cuffs
    if (!g_wish.law.noStars && PLAYER::GET_MAX_WANTED_LEVEL() == 1) capBack();
    dropStars();
    if (r.ignoring) g_wish.law.blindPolice = r.police, g_wish.law.blindPeople = r.everyone;  // the slow tick sets them again
    partsOff();  // ends what still runs, and with it whatever holds you
    skyBack();
    g_custody = CustodyRun{};
    g_ownRun = OwnRun{};
}
std::string ownMissing(const char* what) { return std::string(what) + (g_ownRun.why.empty() ? ", it says: " + g_ownRun.says : ", the scene ended before: " + g_ownRun.why); }
bool ownBroken() { return g_ownRun.over >= 0; }
Vector3 ownFront(float right) { return along(here(), ENTITY::GET_ENTITY_HEADING(me()), 3.4f, right, 0.7f); }

// ---- the steps
void ownBegin(int course) {
    add(fmt("ownarrest: ready for course %d", course + 1), 30000, [course](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        if (!r.ready) return true;
        if (t == 0) {
            ownKey(false), topicCamOff();
            if (custodyLeft() >= 0) custodyPress("Stop it: back to where I was");
            OwnRun fresh;
            fresh.ready = true, fresh.ignoring = r.ignoring, fresh.police = r.police, fresh.everyone = r.everyone, fresh.officer = r.officer, fresh.course = course, fresh.base = r.base, fresh.baseTurn = r.baseTurn;
            r = fresh;
            modToggle("Better Life", "City services", false), modToggle("Better Life", "City services", true);  // it says nothing of the last course
            g_wish.law.blindPolice = g_wish.law.blindPeople = false, setIgnore(kIgnorePolice, me(), false), setIgnore(kIgnoreEveryone, me(), false);
        }
        if (t < 3000 || (custodyLeft() >= 0 && t < 15000)) return false;
        if (!g_phase) {
            g_phase = 1;
            dropStars();
            if (thereIs(r.officer) > 0.5) deletePerson(r.officer);
            r.officer = Ped{};
        }
        if (g_phase == 1) {  // free ground beside the quiet road
            static ULONGLONG from = 0;
            if (!from || from > t) from = t;
            holdAt(r.base);  // the quiet road, not where the test as a whole began: on 2026-12-23 that was a petrol station at night
            if (t < from + 2500 || (t < from + 10000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            from = 0;
            letGo();
            ENTITY::SET_ENTITY_HEADING(me(), r.baseTurn);
            bareHands();
            g_phase = 2;
            return false;
        }
        if (g_phase == 2) {
            Spot spot;
            for (int step = 0; !spot.found && step < 24;) findSpot(&spot, 7.f, true, &step);
            const Vector3 at = aroundYou(7.f, spot.turn), mine = here();
            for (const auto& u : vinco::dresser::uniforms())
                if (u.job == vinco::dresser::Job::police && spawnPed(u.key, at, std::atan2(at.x - mine.x, mine.y - at.y), &r.officer) && r.officer.valid()) break;
            if (!r.officer.valid()) return result(SKIP, "Own arrest: a test officer", "the game gave none: is experimental spawning on?"), true;
            if (!policePed(r.officer)) PED::SET_PED_RELATIONSHIP_GROUP_HASH(r.officer, joaat("COP"));
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(r.officer, TRUE);  // he only looks
            Entity ref = r.officer;                                       // an officer of the street: City services takes nobody a script holds
            ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&ref));
            viewAhead(spot.turn);
            g_phase = 3;
            return false;
        }
        static ULONGLONG made = 0;
        if (g_phase == 3) made = t, g_phase = 4;
        if (t < made + 1500) return false;
        // The last course may still hold both rows for a moment. Noted now they would be "as before" (2026-12-28).
        if ((g_wish.law.noStars || g_wish.law.blindPolice) && t < made + 12000) return false;
        r.home = here(), r.heading = ENTITY::GET_ENTITY_HEADING(me()), r.weapon = handNow(), r.money = moneyNow(), r.never = g_wish.law.noStars, r.ignore = g_wish.law.blindPolice;
        r.on = thereIs(r.officer) > 0.5;
        line(fmt("ownarrest: course %d: at %s, the officer %.1f m away, held by a script %d, in the hand %08X, Never wanted %d, Police ignore you %d", course + 1, custodyAt().c_str(), metresTo(r.officer),
                 r.on && ENTITY::IS_ENTITY_A_MISSION_ENTITY(r.officer) ? 1 : 0, r.weapon, g_wish.law.noStars, g_wish.law.blindPolice));
        return true;
    });
    if (course == OWN_TAKEN) {
        add("ownarrest: two stars, and the game arrests you", 90000, [](ULONGLONG t) {
            OwnRun& r = g_ownRun;
            static ULONGLONG told = 0;
            if (!r.on) return true;
            if (t == 0) {
                if (moneyBackRuns() || !arrestKeep()) return result(SKIP, "Own arrest: the game arrests you, ours takes over", "not run: what the game's arrest costs could not be written down first"), r.on = false, true;
                told = 0, r.start = clockNow(), r.next = 0, r.watching = true;
                PLAYER::SET_MAX_WANTED_LEVEL(2);
                PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 2);
            }
            if (r.gave < 0 && r.dark < 0 && thereIs(r.officer) > 0.5 && r.held < 0 && (t == 0 || t >= told + 25000)) told = t, TASK::TASK_ARREST_PED(r.officer, me());
            // Told anew every 8 s he seems to have begun anew each time: on 2026-12-28 the cuffs came 0.2 s after the test had given up at 40 s, and $15,000 went.
            if (r.gave < 0 && r.dark < 0 && t < 80000) return false;
            if (!g_wish.law.noStars) capBack();
            const std::string what = "Own arrest: the game arrests you, ours takes over";
            const std::string seen = r.held >= 0 ? fmt("the game began after %.1f s", r.held) : std::string("the game's arrest was not seen from here");
            result(r.gave >= 0 ? PASS : r.held < 0 && r.dark < 0 ? SKIP : FAIL, what, seen + (r.gave >= 0 ? fmt(", ours after %.1f s, the officer %.1f m away", r.gave, metresTo(r.officer)) : r.dark >= 0 ? fmt(", dark after %.1f s", r.dark) : ", ours never came") + (r.gave >= 0 ? "" : "; the lines \"police:\" of the log say why"));
            if (r.gave >= 0) return true;
            if (thereIs(r.officer) > 0.5) deletePerson(r.officer);  // first: nobody goes on arresting you
            r.on = false, dropStars();
            return true;
        });
        return;
    }
    add("ownarrest: a star, and you stand still", 45000, [](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        static ULONGLONG said = 0;
        if (!r.on) return true;
        if (t == 0) {
            said = 0, r.start = clockNow(), r.next = 0, r.watching = true;
            PLAYER::SET_MAX_WANTED_LEVEL(1);  // with an officer in view one star became three (2026-12-22)
            PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 1);
        }
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (r.gave >= 0) {
            if (!g_wish.law.noStars) capBack();
            result(PASS, "Own arrest: you give yourself up", fmt("after %.1f s, the officer %.1f m away", r.gave, metresTo(r.officer)));
            return true;
        }
        if (t >= said + 5000) {
            said = t, line(fmt("ownarrest: %.0f s: %d stars, in the hand %08X, speed %.2f, the officer %.1f m away", static_cast<double>(t) / 1000.0, stars, handNow(), ENTITY::GET_ENTITY_SPEED(me()), metresTo(r.officer)));
            if (t > 9000 && !stars) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), 1);
        }
        if (t < 40000) return false;
        result(FAIL, "Own arrest: you give yourself up", fmt("not in 40 s: %d stars, in the hand %08X, the officer %.1f m away; the lines \"police:\" of the log say why", stars, handNow(), metresTo(r.officer)));
        r.on = false, capBack(), dropStars();
        return true;
    });
}
void ownUntil(const char* say, ULONGLONG most, double OwnRun::* mark) {
    add(say, most, [mark](ULONGLONG) { return !g_ownRun.on || g_ownRun.*mark >= 0 || ownBroken(); });
}
// Nothing of it may stay on you. place: back where you gave up.
void ownProof(const char* name, bool place) {
    const std::string what = std::string("Own arrest, ") + name + ": all of it is given back";
    add("ownarrest: is everything back?", 22000, [what, place](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        static std::string bad, seen;
        static Vector3 from;
        static ULONGLONG at = 0;
        if (!r.on) return true;
        if (t == 0) bad.clear(), seen.clear(), at = 0, dropStars();
        const Ped p = me();
        const auto off = [&] { return std::hypot(here().x - r.home.x, here().y - r.home.y); };
        if (!g_phase) {
            const bool still = TASK::IS_PED_CUFFED(p) || PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) || g_wish.law.noStars != r.never || g_wish.law.blindPolice != r.ignore || (place && off() > 3.f) || moneyNow() < r.money;  // the game's own price comes back within some seconds
            if (t < 2500 || (still && t < 14000)) return false;
            const auto check = [&](bool wrong, const std::string& text) { seen += (seen.empty() ? "" : ", ") + text; if (wrong) bad += (bad.empty() ? "" : ", ") + text; };
            const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
            const int64_t less = r.money - moneyNow();
            check(TASK::IS_PED_CUFFED(p) != FALSE, fmt("cuffed %d", TASK::IS_PED_CUFFED(p) ? 1 : 0));
            check(PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE, fmt("in a vehicle %d", PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) ? 1 : 0));
            check(stars != 0, fmt("%d stars", stars));
            check(g_wish.law.noStars != r.never || g_wish.law.blindPolice != r.ignore, fmt("Never wanted %d of %d, Police ignore you %d of %d", g_wish.law.noStars, r.never, g_wish.law.blindPolice, r.ignore));
            check(!ENTITY::IS_ENTITY_VISIBLE(p), fmt("visible %d", ENTITY::IS_ENTITY_VISIBLE(p) ? 1 : 0));
            check(CAM::IS_SCREEN_FADED_OUT() != FALSE, fmt("dark %d", CAM::IS_SCREEN_FADED_OUT() ? 1 : 0));
            check(handNow() != r.weapon, fmt("in the hand %08X of %08X", handNow(), r.weapon));
            check(place ? less < 0 || less > 250 : less != 0, fmt("money $%lld less", static_cast<long long>(less)));  // "Stop it" early asks for the rest of the fine, as the window says
            if (place) check(off() > 3.f, fmt("%.1f m from where you gave up", off()));
            from = here(), at = t, g_phase = 1;
            ownKey(true);
            return false;
        }
        const float moved = std::hypot(here().x - from.x, here().y - from.y);
        if (t < at + 1500) return false;
        ownKey(false);
        const bool front = gameInFront();
        result(!bad.empty() ? FAIL : moved > 0.5f ? PASS : front ? FAIL : LOOK, what, (bad.empty() ? "" : "WRONG: " + bad + ". All: ") + seen + fmt(", W for 1.5 s moves you %.1f m", moved) + (front ? "" : " (the game was not in front, the key did not reach it)"));
        return true;
    });
}
// What has to happen on the way in, the same for each course; told once, in the first.
void ownIn(bool tell) {
    const auto goes = [] { return g_ownRun.on && !ownBroken(); };
    ownUntil("ownarrest: hands up", 20000, &OwnRun::hands);
    if (tell) custodyShot("ownarrest-hands", goes, [] { topicCam(ownFront(1.5f), here(), 55.f); });
    ownUntil("ownarrest: an officer comes, cuffs", 100000, &OwnRun::cuffed);
    if (tell) {
        custodyShot("ownarrest-cuffs", goes, [] { topicCam(ownFront(-1.8f), here(), 55.f); });
        once("ownarrest: the cuffs, in numbers", [] {
            const OwnRun& r = g_ownRun;
            if (!r.on) return;
            result(r.cuffed >= 0 ? PASS : FAIL, "Own arrest: an officer comes and cuffs you", r.cuffed >= 0 ? fmt("hands up after %.1f s, cuffed after %.1f s, the nearest officer on foot was %.1f m away", r.hands, r.cuffed, r.nearest) : ownMissing("no cuffs"));
        });
    }
}
// Two pictures of the way: from the side while you walk, and at the back door.
void ownLed() {
    const auto walks = [] { return g_ownRun.on && !ownBroken() && g_ownRun.car.valid() && g_ownRun.seated < 0; };
    ownUntil("ownarrest: the officer leads you", 150000, &OwnRun::led);
    custodyShot("ownarrest-led", walks, [] {
        const Vector3 p = here(), c = ENTITY::GET_ENTITY_COORDS(g_ownRun.car, FALSE);
        const float d = std::max(0.1f, std::hypot(c.x - p.x, c.y - p.y)), x = (c.x - p.x) / d, y = (c.y - p.y) / d;
        topicCam({p.x + x * 6.5f - y * 2.2f, p.y + y * 6.5f + x * 2.2f, p.z + 0.7f}, {p.x + x * 3.f, p.y + y * 3.f, p.z}, 55.f);
    });
    add("ownarrest: to the back door", 30000, [walks](ULONGLONG) { return !walks() || distanceBetween(here(), ENTITY::GET_ENTITY_COORDS(g_ownRun.car, FALSE)) < 2.9f; });
    custodyShot("ownarrest-door", walks, [] {
        const Vector3 p = here();
        const float d1 = distanceBetween(p, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_ownRun.car, vec(1.9f, -1.1f, 0.f))), d2 = distanceBetween(p, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_ownRun.car, vec(-1.9f, -1.1f, 0.f))), side = d1 < d2 ? 1.f : -1.f;
        topicCam(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_ownRun.car, vec(side * 3.6f, -4.4f, 1.0f)), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_ownRun.car, vec(side * 1.4f, -0.9f, 0.2f)), 55.f);
    });
}
void ownRide() {
    ownUntil("ownarrest: into the car", 150000, &OwnRun::seated);
    ownUntil("ownarrest: the officer gets in", 45000, &OwnRun::both);
    ownUntil("ownarrest: the car drives", 30000, &OwnRun::moves);
}
void addOwnArrest() {
    if (rehearsal()) { once("ownarrest", [] { result(SKIP, "Own arrest as a scene", "only in the game"); }); return; }
    once("ownarrest: the parts", [] {
        g_ownRun = OwnRun{};
        g_custody = CustodyRun{};
        setMenuOpen(false);
        g_wish.law.noStars = false, capBack(), dropStars();
        OwnRun& r = g_ownRun;
        r.base = here(), r.baseTurn = ENTITY::GET_ENTITY_HEADING(me());
        skyKeep(), CLOCK::SET_CLOCK_TIME(17, 0, 0, FALSE), g_wish.nature.skyStays = true, g_wish.nature.sky = 1, setWeather(1);  // to be seen: on 2026-12-23 the pictures were black at night and white in a thunderstorm
        r.ready = r.ignoring = true, r.police = g_wish.law.blindPolice, r.everyone = g_wish.law.blindPeople;
        if (const std::string why = partsOn({"City services", "Prison", "Police Supremacy"}); !why.empty()) return ownEnd(), result(SKIP, "Own arrest as a scene", why);
        for (const char* part : {"Economy & money balancer", "Street life", "Injuries"}) modToggle("Better Life", part, false);  // nobody else books money or asks something
        g_custody.loose = true;  // whatever the game does with you, the test goes on and puts it right
    });
    add("ownarrest: the settings", 9000, [](ULONGLONG t) {
        if (!g_ownRun.ready) return true;
        if (t < 2500) return false;
        const char* const page = "Police Supremacy";
        const ModRow ride = modRow(page, "The ride to the station");
        const bool ok = modToggle(page, "Stand still to give up", true) && modToggle(page, "Arrest as a scene", true) && modToggle(page, "The officer talks", true) && ride.it && ride.it->value;
        if (ok && *ride.it->value != 1) *ride.it->value = 1, g_lua.select(g_lua.generation(), ride.mod, ride.page, ride.item);  // a short part: 40 seconds
        if (!ok && t < 8000) return false;
        if (!ok || ownSays()[0] == '(') result(SKIP, "Own arrest as a scene", "Police Supremacy or City services has no such rows"), ownEnd();
        return true;
    });
    const auto on = [] { return g_ownRun.on; };
    const auto goes = [] { return g_ownRun.on && !ownBroken(); };

    // 1: all of it, to the sentence and back
    ownBegin(OWN_WHOLE);
    ownIn(true);
    ownLed();
    ownRide();
    shot("ownarrest-seat", goes);
    wait(8000, "ownarrest: on the way");
    shot("ownarrest-ride", goes);
    // What only the driver needs stays away while somebody else drives (user, 2026-12-23).
    static int drawn = 0;
    once("ownarrest: displays for the driver", [] { drawn = g_wheelDrawn; });
    wait(1500, "ownarrest: looking at the displays");
    once("ownarrest: displays for the driver, counted", [goes] {
        const int on = (g_wish.screen.dial ? 1 : 0) + (vhgs::g_navWidget ? 1 : 0) + (vhgs::g_mirrorWidget ? 1 : 0) + (vhgs::g_tripWidget ? 1 : 0), seen = g_wheelDrawn - drawn;
        result(!goes() || !ridingAlong() || !on ? SKIP : seen ? FAIL : PASS, "Riding along: no displays for the driver",
               fmt("%d of speedometer, navigation, mirror and trip computer are switched on, drawn in %d pictures of 1.5 s, riding along %d", on, seen, ridingAlong() ? 1 : 0));
    });
    ownUntil("ownarrest: to the station", 120000, &OwnRun::hall);
    once("ownarrest: the ride, in numbers", [] {
        const OwnRun& r = g_ownRun;
        if (!r.on) return;
        result(r.seated >= 0 ? PASS : FAIL, "Own arrest: on the back seat", r.seated >= 0 ? fmt("seat %d, %.1f s after the cuffs (led there after %.1f s)", r.seat, r.seated - r.cuffed, r.led - r.cuffed) : ownMissing("never seated"));
        result(r.crept < 0.f ? SKIP : r.crept < 0.5f ? PASS : FAIL, "Own arrest: the car waits until everybody sits in it", fmt("%.2f m moved between \"led to the car\" and the last door", r.crept));
        result(r.looks < 1 ? SKIP : r.gap < 2.2f && r.walked < 3.f && !r.halts ? PASS : FAIL, "Own arrest: the officer walks you to the car", fmt("%.1f m behind you on average, %.1f m at most, in %d looks; you walked %.1f m/s at most and stopped %d times on the way; %.1f s to the seat", r.looks ? r.apart / r.looks : 0.f, r.gap, r.looks, r.walked, r.halts, r.seated - r.led));
        result(r.moves >= 0 && r.driven > 50.f ? PASS : FAIL, "Own arrest: the car drives you", r.moves >= 0 ? fmt("everybody in after %.1f s, moves after %.1f s, %.0f m driven, %.0f km/h at most", r.both, r.moves, r.driven, r.top * 3.6f) : ownMissing("it did not drive"));
        result(r.rows == 2 ? PASS : FAIL, "Own arrest: nobody shoots meanwhile", fmt("%d of the rows Never wanted and Police ignore you were on", r.rows));
        result(r.cuffed < 0 ? SKIP : LOOK, "Own arrest: does the game take our cuffs for an arrest?", fmt("looks with a yes: IS_PLAYER_BEING_ARRESTED %d, C7F3 %d, IS_PED_BEING_ARRESTED %d, dark %d", r.answers[0], r.answers[1], r.answers[2], r.answers[3]));
        result(r.hall >= 0 ? PASS : FAIL, "Own arrest: in the hall of the station", r.hall >= 0 ? fmt("after %.1f s, at ", r.hall) + custodyAt() : ownMissing("not there"));
    });
    add("ownarrest: the question, the cuffs off", 20000, [](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        if (!r.on) return true;
        const std::string asks = custodyAsks();
        const bool asked = !asks.empty();
        if ((!asked || r.loose < 0) && !ownBroken() && t < 19000) return false;
        result(r.loose >= 0 ? PASS : FAIL, "Own arrest: cuffs off at the station", r.loose >= 0 ? fmt("after %.1f s, %.1f s in cuffs", r.loose, r.loose - r.cuffed) : "IS_PED_CUFFED still says yes");
        result(asked ? PASS : FAIL, "Own arrest: Prison asks in the hall", asked ? asks : ownMissing("no question"));
        r.begun = asked;
        return true;
    });
    custodyShot("ownarrest-question", [] { return g_ownRun.on && g_ownRun.begun; }, custodyDesk);
    add("ownarrest: a yes", 20000, [](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        if (!r.on || !r.begun) return true;
        if (t == 0) custodySend("\"answer\",\"value\":\"go\"");
        if (t < 2500 || (custodyLeft() < 0 && t < 19000)) return false;
        r.begun = custodyLeft() >= 0;
        result(r.begun && custodyOff(kStation) < 12.f ? PASS : FAIL, "Own arrest: the sentence begins in the hall", custodyAt() + ", " + modSays("Prison", "Sentence"));
        return true;
    });
    shot("ownarrest-sentence", [] { return g_ownRun.on && g_ownRun.begun; });
    once("ownarrest: stop the sentence", [] { if (g_ownRun.on && custodyLeft() >= 0) custodyPress("Stop it: back to where I was"); });
    add("ownarrest: back", 15000, [](ULONGLONG t) { return !g_ownRun.on || (t > 4000 && custodyLeft() < 0); });
    ownProof("a sentence and Stop it", true);
    shot("ownarrest-after", on);

    // 2: switched off while the car drives with you
    ownBegin(OWN_OFF);
    ownIn(false);
    ownRide();
    wait(4000, "ownarrest: on the way");
    once("ownarrest: City services is switched off", [] {
        OwnRun& r = g_ownRun;
        if (!r.on) return;
        if (r.moves < 0 || ownBroken()) result(SKIP, "Own arrest: switched off on the way", ownMissing("the car did not drive"));
        else modToggle("Better Life", "City services", false), line("ownarrest: switched off after " + fmt("%.0f m, ", r.driven) + custodyAt());
    });
    ownProof("switched off on the way", false);
    shot("ownarrest-off", on);

    // 3: you run
    ownBegin(OWN_RUN);
    ownIn(false);
    add("ownarrest: you run", 12000, [](ULONGLONG t) {
        OwnRun& r = g_ownRun;
        static int stars = 0;
        if (!r.on) return true;
        if (t == 0) {
            stars = 0;
            if (r.cuffed < 0 || ownBroken()) return result(SKIP, "Own arrest: you run", ownMissing("no cuffs")), true;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), aroundYou(14.f, kHalfTurn), FALSE, FALSE, FALSE, 0.f);
        }
        stars = std::max(stars, PLAYER::GET_PLAYER_WANTED_LEVEL(me()));
        if ((!stars || !ownBroken()) && t < 11000) return false;
        result(ownBroken() && stars > 0 && stars < 3 ? PASS : FAIL, "Own arrest: you run, and the star is back", fmt("%d stars, it says: ", stars) + r.says);
        dropStars();
        return true;
    });
    ownProof("you ran", false);

    // 4: the game's own arrest, and ours in its place
    once("ownarrest: nobody gives up", [] { if (g_ownRun.ready) modToggle("Police Supremacy", "Stand still to give up", false); });
    ownBegin(OWN_TAKEN);
    shot("ownarrest-taken", on);
    ownIn(false);
    once("ownarrest: taken, in numbers", [] {
        const OwnRun& r = g_ownRun;
        if (r.on) result(r.cuffed >= 0 && r.dark < 0 ? PASS : FAIL, "Own arrest: our cuffs, not the game's arrest screen", r.cuffed >= 0 ? fmt("cuffed after %.1f s, dark before: %d", r.cuffed, r.dark >= 0 ? 1 : 0) : ownMissing("no cuffs"));
    });
    ownRide();
    shot("ownarrest-taken-ride", goes);
    once("ownarrest: call it off", [] { if (g_ownRun.on) modToggle("Better Life", "City services", false); });
    ownProof("the game had begun", false);
    add("ownarrest: what the game's arrest took", 150000, [](ULONGLONG t) {
        static ULONGLONG quiet = 0;
        static int64_t took = 0;
        if (t == 0) quiet = 0, took = 0;
        if (!g_phase) {
            if (!arrestKept()) return true;
            const Ped p = me();
            const bool goes = !p.valid() || !vhgs::playing() || CAM::IS_SCREEN_FADED_OUT() || PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) || TASK::IS_PED_CUFFED(p);
            if (goes && t < 70000) return quiet = t, false;
            if (t < quiet + 10000) return false;  // the money goes some seconds after the cuffs
            took = arrestTook(), g_phase = 1;
            line(fmt("ownarrest: the game's arrest took $%lld", static_cast<long long>(took)));
            return arrestBack(0), false;
        }
        std::string says;
        const int state = arrestBackState(&says);
        if (!state) return false;
        result(state > 0 ? PASS : FAIL, "Own arrest: the money the game's arrest took is back", (took ? fmt("$%lld were gone; ", static_cast<long long>(took)) : std::string("nothing was taken; ")) + says);
        return true;
    });
    once("ownarrest: giving up as before", [] { if (g_ownRun.ready) modToggle("Police Supremacy", "Stand still to give up", true); });
    once("ownarrest: over", ownEnd);
}
}  // namespace vhrt
