// Release test, part "start by itself" (2026-12-22): for a run with nobody at the keyboard. See release_test.h.
// If VINCO_ReleaseTest.txt lies beside the menu when the game starts, the launch screen hands over to the game at once
// (launch_screen.inc) and the test begins once you have stood in the game for 25 s. The file is deleted as the run begins, so it
// happens once. "all" in the file: also the parts that change the save. Or only some parts, by name: rows police studios
// inspector pictures mods (or mods:rides,conversations for single ones) tour voices prison custody arrest island panels newest clothes cars mirror mirrorwide phone money widgets radio homes rides streets minimap interface markers backroom city rescue pickup ownarrest map gravity bridge launch setup escmenu screens peds scenes showcase topics studiopics. an outside starter writes the file.
// newest holds clothes, cars and mirror; clothes: only its steps that need clothes, the police uniform among them; cars: only the game's own
// lists, the parts of the car and the vehicle studio from the driver's seat; mirrorwide: of the mirrors only the interior one.
// callcount: which natives the game's own scripts call in each frame, in front of a shop and a flat (release_callcount.inc).
// review: two rows that have to hold while Labs is OFF, silent footsteps and the screen filter (release_review.inc).
// nearest: the row "Get into the closest vehicle" with two cars of the test, one of them driven (release_nearest.inc).
// borrowed: a save in a borrowed body, with the pause menu in the place of the page for saving; nothing is saved by hand (release_borrowed.inc).
// wholescene: the vehicles and people round a save, staged again without a save, and you with them (release_wholescene.inc).
// mirrorcompare: the reflection of the real mirror against the game's own mirror picture, with a verdict (release_mirror_compare.inc).
// mirrorhold: the real mirror while driving, its place reckoned ahead against set in every picture, measured from the screen (release_mirror_hold.inc).
// standing: do things from the libraries stand on the ground, on level ground and on a slope (release_standing.inc).
// horn: does the horn of the menu sound, and does it end (release_horn.inc).
// radioheard: your own radio at the wheel, by measured values (release_radioheard.inc).
// hazards: do both sides of a car blink together, and does nothing stay lit (release_hazards.inc).
// faults: are the last steps and the situation of a fault report right; nothing is sent (release_faults.inc).
// sunset: does the clock run slower round sunset, without a jump, and does it get its own pace back (release_sunset.inc).
// carpictures: does each car get its own picture, also after a new paint, and what the copy costs (release_car_pictures.inc).
// carmirror: can a second camera of the mirror phase show a parked car; a measurement, only by its name (release_car_pictures.inc).
// fire: automatic, bursts and single shots, counted by the rounds in the magazine (release_fire.inc).
// crashsearch: the search for the mod that crashes the game, with a pretended one (release_crash_search.inc).
// dualsense: the light bar and the triggers of a DualSense, for somebody who holds it (release_dualsense.inc).
// head: do a hat, a mask and glasses stay on together, or does the game take one off (release_head.inc).
// hair: do hairstyles, beards and tattoos of the game go on, and does your own look come back; by its name alone (release_hair.inc).
// streetclothes: do single pieces of passers-by go on you, and do your own clothes come back; by its name alone (release_street_clothes.inc).
// drive: how a car drives with the ready sets, with what is kept for its model, and with the row off again (release_drive.inc).
// stickers: the stickers of the game's workshop on a car of the test, and off again (release_stickers.inc).
// ownpixels: an area with points of ours, drawn by the game out of the hook; it may close the game, so by its name alone (release_pixels.inc).
// builder: does the save builder read what it would change, does it change nothing, and can finds and statistics be read (release_builder.inc).
// Or one of the rounds, by itself: round-a, round-b, with ":again" from the start (release_rounds.inc), and round-c, which needs you.
namespace vhauto {
bool g_wanted = false, g_looked = false, g_every = false, g_inspectorOnly = false;
ULONGLONG g_ready = 0, g_next = 0, g_first = 0;
int g_tries = 0;
vhround::Word g_round{};  // "round-a" or "round-b" in the file: nothing else runs then
bool g_withYou = false;   // "round-c"
void tick() {
    const ULONGLONG now = GetTickCount64();
    if (g_looked && !g_wanted) return;
    if (now < g_next) return;
    g_next = now + 1000;
    const std::filesystem::path file = dataFolder() / L"VINCO_ReleaseTest.txt";
    if (!g_looked) {
        g_looked = true;
        std::ifstream in(file);
        std::string word, said;
        g_wanted = in.is_open();
        std::set<std::string> parts;
        while (in >> word) if (word == "all") g_every = true; else if (word.rfind("mods:", 0) == 0) {
            parts.insert("mods"), said += " " + word;
            std::istringstream names(word.substr(5));
            for (std::string one; std::getline(names, one, ',');) if (!one.empty()) vhrt::g_onlyMods.insert(one);
        } else if (const vhround::Word round = vhround::word(word); round.round) g_round = round, said = " " + word;
        else if (word == "round-c") g_withYou = true, said = " " + word;
        else if (word != "run") parts.insert(word), said += " " + word;
        if (g_round.round || g_withYou) parts.clear();
        if (!parts.empty()) {
            const auto has = [&](const char* w) { return parts.count(w) != 0; };
            const vhrules::Newest newest = vhrules::newestOf(parts);
            for (int i = 0; i < 6; ++i) vhrt::g_rowsOn[i] = has(i == 5 ? "police" : "rows");
            vhrt::g_doStudios = has("studios"), vhrt::g_doInspector = g_inspectorOnly = has("inspector");
            vhrt::g_doPhone = has("phone"), vhrt::g_doCity = has("city"), vhrt::g_doRides = has("rides"), vhrt::g_doRescue = has("rescue"), vhrt::g_doPickup = has("pickup"), vhrt::g_doOwnArrest = has("ownarrest"), vhrt::g_doHomes = has("homes"), vhrt::g_doMoney = has("money"), vhrt::g_doWidgets = has("widgets"), vhrt::g_doRadio = has("radio"), vhrt::g_doTalk = has("talk"), vhrt::g_doStreets = has("streets"), vhrt::g_doMinimap = has("minimap"), vhrt::g_doInterface = has("interface"), vhrt::g_doMarkers = has("markers"), vhrt::g_doBackroom = has("backroom"), vhrt::g_doVoices = has("voices"), vhrt::g_doMods = has("mods"), vhrt::g_doScenes = has("scenes");
            vhrt::g_doPictures = has("pictures"), vhrt::g_doTour = has("tour"), vhrt::g_doProbe = has("prison"), vhrt::g_doIsland = has("island");
            vhrt::g_doPanels = has("panels"), vhrt::g_doNew = newest.all, vhrt::g_onlyMirror = newest.mirror;
            vhrt::g_doCompare = has("mirrorcompare");  // the two pictures of the real mirror against each other
            vhrt::g_doSteady = has("mirrorhold");      // the real mirror while driving: reckoned ahead against set in every picture
            vhrt::g_doCalls = has("callcount");  // which calls of the game come in every frame
            vhrt::g_doReview = has("review");    // rows that have to hold while Labs is off
            vhrt::g_doStanding = has("standing");  // what you spawn stands on the ground
            vhrt::g_doNearest = has("nearest");  // into the closest vehicle
            vhrt::g_doWhole = has("wholescene");  // a save's whole scene, played without a save
            vhrt::g_doBorrowed = has("borrowed");  // a borrowed body and the save
            vhrt::g_doHorn = has("horn");
            vhrt::g_doHazards = has("hazards");
            vhrt::g_doFaults = has("faults");
            vhrt::g_doSunset = has("sunset");
            vhrt::g_doCarPictures = has("carpictures");
            vhrt::g_doCarMirror = has("carmirror");
            vhrt::g_doFire = has("fire");
            vhrt::g_doHead = has("head");
            vhrt::g_doHair = has("hair");  // changes your look: never with "all"
            vhrt::g_doStreet = has("streetclothes");  // the same
            vhrt::g_doDrive = has("drive");
            vhrt::g_doStickers = has("stickers");
            vhrt::g_doHeard = has("radioheard");
            vhrt::g_doPixels = has("ownpixels");  // may close the game: never with "all"
            vhrt::g_doBuilder = has("builder");
            vhrt::g_doCrashSearch = has("crashsearch");
            vhrt::g_doDualSense = has("dualsense");
            vhrt::g_doClothes = newest.clothes, vhrt::g_doCars = newest.cars;
            vhrt::g_onlyWide = newest.wideOnly;  // the interior mirror alone, under two minutes
            vhrt::g_doCustody = has("custody"), vhrt::g_doFalls = has("gravity");
            vhrt::g_doShow = has("showcase") || has("topics") || has("studiopics"), vhrt::g_onlyTopics = !has("showcase");  // the pictures; topics: only the second group
            vhrt::g_alsoStudios = has("studiopics"), vhrt::g_noTopics = !has("showcase") && !has("topics");
            vhrt::g_arrestOnce = vhrt::g_doArrest = has("arrest");  // a real one, and it costs money
            vhrt::g_doMap = has("map");  // the names on the world map: "map" in the file
            vhrt::g_doPeds = has("peds");  // raised hands, a fight, running: every way to tell a person
            vhrt::g_doHands = has("hands");  // the raised hands of it alone
            vhrt::g_doBridge = has("bridge");  // the game's own menu: idle camera, settings, map page
            vhrt::g_doEsc = has("escmenu");  // the page over the pause menu
            vhrt::g_doScreens = has("screens");  // the screens of the mods
            vhrt::g_doLaunch = has("launch");  // the launch screen's pages, drawn over the game
            vhrt::g_doSetup = has("setup");  // the setup's two pages about the interface, and what stands in the game afterwards
        }
        if (g_wanted) vhrt::line(std::string("AUTO the file VINCO_ReleaseTest.txt is there: the test begins by itself") + (g_every ? ", every part" : said.empty() ? "" : ", only:" + said));
        return;
    }
    const Ped p = me();
    static std::string told;
    const auto waits = [&](const char* why) {  // said once each: a run nobody watches must tell what holds it up
        if (told != why) vhrt::line((g_round.round ? vhround::head(g_round.round) : std::string("AUTO ")) + "waits: " + why), told = why;
    };
    // After a load the game keeps its own camera until somebody steers, and playing() waits for a step: with nobody at the
    // keyboard the run of 2026-12-22 11:39 never began. So the character walks for four seconds by itself.
    static ULONGLONG walkAt = 0, walkEnd = 0;
    static int walks = 0;
    if (walkEnd && now >= walkEnd) walkEnd = 0, TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    // The same when the save holds you in a car (2026-12-28 18:04: it waited until it gave up): out first, then the steps.
    static bool out = false;
    if (p.valid() && !vhrt::rehearsal() && !vhgs::playing() && vhgs::g_stage.waitSince && now - vhgs::g_stage.waitSince > 20000 && !out && !vhgs::screen() &&
        !ENTITY::IS_ENTITY_DEAD(p) && !PED::IS_PED_ON_FOOT(p)) {
        out = true;
        PED::_WARP_PED_OUT_OF_VEHICLE(p);
        vhrt::line("AUTO nobody steers and you sit in a vehicle: out of it");
    }
    if (p.valid() && !vhrt::rehearsal() && !vhgs::playing() && vhgs::g_stage.waitSince && now - vhgs::g_stage.waitSince > 30000 && walks < 4 && now >= walkAt &&
        !vhgs::screen() && !ENTITY::IS_ENTITY_DEAD(p) && PED::IS_PED_ON_FOOT(p)) {
        ++walks, walkAt = now + 40000, walkEnd = now + 4000;
        TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
        vhrt::line(vhrt::fmt("AUTO nobody steers: the character walks a few steps by itself (%d)", walks));
    }
    if (!p.valid() || (!vhgs::playing() && !vhrt::rehearsal()) || g_restorePending || ENTITY::IS_ENTITY_DEAD(p)) {
        waits(!p.valid() ? "no player yet" : !vhgs::playing() ? "the game is not being played (menu, loading, cutscene)" : g_restorePending ? "the saved settings are not back yet" : "you are dead");
        g_ready = 0;
        return;
    }
    if (!g_ready) g_ready = now;
    if (!g_first) g_first = now;
    if (now - g_ready < (vhrt::rehearsal() ? 2000u : 25000u)) return;
    const auto give = [&](const char* why) {
        g_wanted = false;
        std::error_code ec;
        std::filesystem::remove(file, ec);
        vhrt::line(g_round.round ? vhround::head(g_round.round) + "stopped: " + why : std::string("AUTO gave up: ") + why);
    };
    if (g_round.round && now - g_first > 180000) return give(told.empty() ? "it could not begin within three minutes" : told.c_str());
    if (now - g_first > 600000) return give("it could not begin within ten minutes (a mission?)");
    if (vinco::weather::missionNow() == 1) {
        const bool activity = vinco::weather::activityNow() == 1;
        if (!activity) return waits("a mission runs");
        if (now - g_ready < 60000) return waits("an activity runs: a minute's patience, then the test begins all the same");
    }
    if (g_tp.phase != 0) return waits("a teleport runs");
    if (PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) { TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE); g_next = now + 3000; return; }
    static bool moved = false;
    if (INTERIOR::GET_INTERIOR_FROM_ENTITY(p) && !moved) {  // a save usually wakes up in a house: the test needs room round you
        moved = true;
        vhrt::line("AUTO you are indoors: to the airport first");
        beginTeleport(travelGoal<travelGoalAt("Vice City International Airport")>(), "Vice City International Airport");
        g_next = now + 15000;
        return;
    }
    const Hash gun = WEAPON::GET_BEST_PED_WEAPON(p, FALSE, FALSE);
    if (gun) WEAPON::SET_CURRENT_PED_WEAPON(p, gun, TRUE, 0, FALSE, FALSE, 0);
    vhrt::line("AUTO starts");
    if (g_withYou) {
        if (!vhrt::withYou()) return give("the mod Game probe is not there");
        g_wanted = false;
        std::error_code ec;
        std::filesystem::remove(file, ec);
        return vhrt::line("AUTO round c begun: it is yours, follow the line at the top");
    }
    if (g_round.round) vhrt::roundGo(g_round.round, std::exchange(g_round.again, false));
    else vhrt::start(g_every);
    if (vhrt::running()) {
        g_wanted = false;
        std::error_code ec;
        std::filesystem::remove(file, ec);
        vhrt::line(vhrt::fmt("AUTO begun, file %s", ec ? "NOT deleted" : "deleted"));
    } else if (++g_tries >= 5) return give("START refused five times, the notes above say why");
    g_next = now + 10000;
}
}  // namespace vhauto
