// The record of the switches the game undoes (kept_switches.h): what each one says to the game, how often, and what it says when it goes off.
// A page takes its row from here with keptRow("caption"). Script fiber only. Pulled in by menu.cpp and by tests/keptswitchestest.cpp.
// What belongs to a vehicle (Indestructible, Invisible vehicle) also has to be taken back from a vehicle you leave: heldVehicle.

// Same time as your PC. The game's clock runs about thirty times as fast as a real one, so it has to be set back now and then, but only when
// somebody who looks at both would see it.
constexpr int kDayMinutes = 24 * 60, kMinutesOff = 1;
constexpr bool clocksDiffer(int inGame, int onPc) {  // minutes since midnight; 23:59 and 0:00 are one minute apart
    const int ahead = ((inGame - onPc) % kDayMinutes + kDayMinutes) % kDayMinutes;
    return ahead > kMinutesOff && ahead < kDayMinutes - kMinutesOff;
}
void clockLikeThePc() {
    SYSTEMTIME pc;
    GetLocalTime(&pc);
    if (clocksDiffer(CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES(), pc.wHour * 60 + pc.wMinute)) CLOCK::SET_CLOCK_TIME(pc.wHour, pc.wMinute, pc.wSecond, FALSE);
}

constexpr kept::About kOfYou = kept::About::you, kOfWorld = kept::About::world;
constexpr kept::Switch kKeptSwitches[] = {
    // ---- you ----
    kept::switchAbout(kOfYou, "God mode", &g_wish.you.unharmed, "Nothing hurts you and nothing can damage you while it is on.")
        .eachHalfSecond([](const Ped& p) { setWhole(p, true); })
        .andOff([](const Ped& p) { setWhole(p, false); }),
    kept::switchAbout(kOfYou, "No ragdoll", &g_wish.you.sureFooted, "You stay on your feet: nothing that hits you turns into a limp fall.")
        .eachHalfSecond([](const Ped& p) { PED::SET_PED_CAN_RAGDOLL(p, FALSE); })
        .andOff([](const Ped& p) { PED::SET_PED_CAN_RAGDOLL(p, TRUE); }),
    kept::switchAbout(kOfYou, "Unlimited stamina", &g_wish.you.tireless, "Your stamina is filled up twice a second, so you never run out of breath.")
        .eachHalfSecond([](const Ped& p) { PED::_RESTORE_PED_STAMINA(p, 100.f); })
        .andOff(kept::kLeavesNothing),
    kept::switchAbout(kOfYou, "Fast run", &g_wish.you.swift,
                      "You walk, run and sprint as many times faster as Run speed says. A force carries you the way you move, adjusted every frame until the speed fits: a "
                      "sprint is 7 m/s, with x2 it is 14. Only on the ground and not against walls; a jump keeps the speed you had. The log says what a "
                      "sprint reached. Confirmed in game 2026-12-17 (log: a sprint at x2 reached 20 m/s, x2.5 reached 25 m/s).")
        .eachFrame([](const Ped&) {
            static const bool known = nativeExists(0x80F03F9F84F9BF26ull) != FALSE;
            if (known) TASK::_0x80F03F9F84F9BF26(ofTable(kRates, g_wish.you.swiftness), FALSE);  // alone it was not felt (2026-12-16): tickRun pushes
        })
        .andOff([](const Ped&) { stopFastRun(); }),
    kept::switchAbout(kOfYou, "Super jump", &g_wish.you.leaps,
                      "Every jump gets one push, 15 m/s up and 7 m/s ahead: enough to clear a house. You come down as hard as from any other height, so think of God mode.")
        .eachFrame(tickLeap)
        .andOff(kept::kLeavesNothing),
    kept::switchAbout(kOfYou, "Invisible", &g_wish.you.unseen, "Your body is not drawn while it is on.")
        .eachHalfSecond([](const Ped& p) { ENTITY::SET_ENTITY_VISIBLE(p, FALSE); })
        .andOff([](const Ped& p) { ENTITY::SET_ENTITY_VISIBLE(p, TRUE); }),
    kept::switchAbout(kOfYou, "Hold your position", &g_wish.you.rooted, "Keeps you exactly where you are, in the air too, until you switch it off.")
        .eachHalfSecond([](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); })
        .andOff([](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); }),
    kept::switchAbout(kOfWorld, "Fly through everything", &g_wish.you.throughWalls,
                      "You fly, and walls do not stop you. W and S move you the way the camera looks, A and D to the sides, Space goes up and Ctrl down; Shift is four times "
                      "as fast. In a vehicle the vehicle flies.")
        .eachFrame([](const Ped&) { tickNoclip(); })
        .andOff([](const Ped&) { stopNoclip(); }),
    kept::switchAbout(kOfYou, "Always strapped in", &g_wish.car.strappedIn, "Nothing throws you off a bike or out of a vehicle.")
        .eachHalfSecond([](const Ped& p) { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 1); })  // 1: never
        .andOff([](const Ped& p) { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 0); }),
    // ---- the police and everybody else ----
    kept::switchAbout(kOfWorld, "Never wanted", &g_wish.law.noStars,
                      "No stars, whatever you do. The highest level the game allows goes down to 0 and comes back when you switch it off.")
        .atOnce([](const Ped& p) {
            // 0 can be ours from a moment ago, and with Allow six stars on the limit is that row's: neither is the game's own.
            // One or two is a mod that holds the stars down for the two seconds in which it gives you one: remembered, it would stay for good
            if (const int top = PLAYER::GET_MAX_WANTED_LEVEL(); top > 0) g_wish.law.topBefore = g_wish.law.sixStars || top < 3 ? -1 : top;
            limitStars();
            if (p.valid()) dropStars();
        })
        .eachFrame([](const Ped& p) {
            // only what is there: clearing nothing in every picture keeps the law busy with a search that is over
            if (PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0) dropStars();
            PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, TRUE);
        })
        .eachHalfSecond([](const Ped&) { limitStars(); })
        .andOff([](const Ped& p) {
            if (p.valid()) PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, FALSE);
            limitStars();
            g_wish.law.topBefore = -1;  // given back: it says nothing about the next time
        }),
    kept::switchAbout(kOfYou, "Police ignore you", &g_wish.law.blindPolice, "The police do not care about you, and officers who are after you let go."
                      " Forbidden grounds such as the air station still bring stars: only Never wanted keeps those off.")
        .eachHalfSecond([](const Ped& p) {
            setIgnore(kIgnorePolice, p, true);
            if (!g_wish.law.blindPeople) calmFighters(true);  // else the row below calms everybody
        })
        .andOff([](const Ped& p) { setIgnore(kIgnorePolice, p, false); }),
    kept::switchAbout(kOfYou, "Everyone ignores you", &g_wish.law.blindPeople, "Nobody cares about you, the police included, and whoever fights you lets go."
                      " Forbidden grounds such as the air station still bring stars: only Never wanted keeps those off.")
        .eachHalfSecond([](const Ped& p) {
            setIgnore(kIgnoreEveryone, p, true);
            calmFighters(false);
        })
        .andOff([](const Ped& p) { setIgnore(kIgnoreEveryone, p, false); }),
    // ---- shooting ----
    kept::switchAbout(kOfYou, "Never reload", &g_wish.gun.neverEmpty, "The magazine never empties, so you never have to reload.")
        .eachHalfSecond([](const Ped& p) { WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE); })
        .andOff([](const Ped& p) { WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, FALSE); }),
    kept::switchAbout(kOfYou, "Exploding shots", &g_wish.gun.blastHits,
                      "While you shoot, whatever the crosshair rests on goes up as if a grenade had hit it. Keep your distance, it hurts you as well.")
        .eachFrame(blastShot)
        .andOff(kept::kLeavesNothing),
    kept::switchAbout(kOfYou, "One shot is enough", &g_wish.gun.deadlyHits,
                      "Whoever you aim at while you shoot is dead at once, and it counts as your deed. Vehicles and things take their usual damage.")
        .eachFrame(deadlyShot)
        .andOff(kept::kLeavesNothing),
    // ---- the world: streets, rails and water ----
    kept::switchAbout(kOfWorld, "No police patrols", &g_wish.law.noPatrols,
                      "The game no longer puts police on the streets by chance. Police that are sent after you are another matter.")
        .eachHalfSecond([](const Ped&) { PED::SET_CREATE_RANDOM_COPS(FALSE); })
        .andOff([](const Ped&) { PED::SET_CREATE_RANDOM_COPS(TRUE); }),
    kept::switchAbout(kOfYou, "People run away", &g_wish.streets.panic, "The people the game puts on the streets run away from you while it is on.")
        .eachFrame([](const Ped& p) { PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(p); })
        .andOff(kept::kLeavesNothing),
    kept::switchAbout(kOfWorld, "Rails without trains", &g_wish.streets.emptyRails, "The game sends no trains by chance.")
        .eachHalfSecond([](const Ped&) { VEHICLE::SET_RANDOM_TRAINS(FALSE); })
        .andOff([](const Ped&) { VEHICLE::SET_RANDOM_TRAINS(TRUE); }),
    kept::switchAbout(kOfWorld, "Water without boats", &g_wish.streets.emptyWater, "The game puts no boats on the water by chance.")
        .eachHalfSecond([](const Ped&) { VEHICLE::SET_RANDOM_BOATS(FALSE); })
        .andOff([](const Ped&) { VEHICLE::SET_RANDOM_BOATS(TRUE); }),
    // ---- the world: sky ----
    kept::switchAbout(kOfWorld, "Weather stays like this", &g_wish.nature.skyStays, "Keeps the weather chosen above: when the game changes it, it is set again.")
        .eachHalfSecond([](const Ped&) { holdWeatherTick(g_wish.nature.sky); })
        .andOff([](const Ped&) { weatherGoesOn(); }),
    // ---- the world: time ----
    kept::switchAbout(kOfWorld, "Same time as your PC", &g_wish.clock.likeThePc,
                      "The game's clock shows the time of your PC: when it is evening where you are, it is evening in the game.")
        .eachHalfSecond([](const Ped&) { clockLikeThePc(); })
        .andOff(kept::kLeavesNothing),
    kept::switchAbout(kOfWorld, "Stop the clock", &g_wish.clock.stands, "The game's clock stands still. Sun, clouds and light can go on moving: the sky runs on its own.")
        .atOnce([](const Ped&) { CLOCK::PAUSE_CLOCK(TRUE, FALSE); })
        .andOff([](const Ped&) { CLOCK::PAUSE_CLOCK(FALSE, FALSE); }),
};
static_assert(kept::allWhole(kKeptSwitches), "a kept switch lacks its caption, its help, its bool, what it says or what it says when it goes off");

// Every frame: the switches that hold for one frame only, and the choices that do.
void tickHeldFrame(const Ped& p) {
    gravityChanged();
    tickGravity();
    tickRainLook();
    VH_PERF_CALL("held.librarySpawns", tickPendingLibrarySpawns());
    vhlua::tickAskedThings();                                // nothing unless a mod ended before its thing came
    VH_PERF_CALL("held.setDown", vhdown::tick());            // nothing while nothing was made
    kept::frameStep(kKeptSwitches, p);
    VH_PERF_CALL("held.tickRun", tickRun(p));                // the push behind Fast run and Run indoors
    if (!g_wish.you.throughWalls) stopNoclip();              // also when something else than its row switched it off
    tickCrowds();
    if (g_wish.clock.pace > 0 && !vinco::viewing::worldPaced()) MISC::SET_TIME_SCALE(ofTable(kScales, g_wish.clock.pace));
    VH_PERF_CALL("held.tickPhoneGuard", tickPhoneGuard());
    VH_PERF_CALL("held.tickAimMemory", tickAimMemory());
    if (g_labsEnabled && g_more.weaponMult > 0) moreTickAimedDamage(p);
    const int push = vinco::modeldrive::g_now.of(vinco::modeldrive::power, g_wish.car.push);  // the car you sit in may have its own (model_drive.inc)
    if (static vhheld::OnOne<Vehicle> pushOn; push > 0 || pushOn.on.valid()) {  // the car you leave has its own power again (B25)
        const Vehicle v = myVehicle();
        const bool want = push > 0, had = v.valid() && pushOn.on == v;
        const auto there = [](const Vehicle& e) { return ENTITY::DOES_ENTITY_EXIST(e) != FALSE; };
        if (pushOn.follow(v, want, there, [](const Vehicle& left) { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(left, 1.f); }, true) && (want || had))
            VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, want ? powerShaped(ofTable(kPower, push), v) : 1.f);
    }
}
// Twice a second: what stays until a script of the game sets it back, about you and about the world around you.
void heldPlayer(const Ped& p) {
    static Ped last;  // the other character took over: the one you leave does not stay frozen, unseen or unhurt
    if (last.valid() && p.valid() && last != p && ENTITY::DOES_ENTITY_EXIST(last)) kept::leave(kKeptSwitches, kOfYou, last);
    if (p.valid()) last = p;
    kept::halfSecondStep(kKeptSwitches, kOfYou, p);
}
void heldWorld(const Ped& p) { kept::halfSecondStep(kKeptSwitches, kOfWorld, p); }

// Switches one of them the way its row does, also from elsewhere.
void turnKept(bool* state, bool on) {
    if (*state == on) return;
    *state = on;
    if (const kept::Switch* s = kept::find(kKeptSwitches, state)) kept::turned(*s, on, me());
}
