// Release test, part "start by itself" (2026-12-22): for a run with nobody at the keyboard. See release_test.h.
// If VINCO_ReleaseTest.txt lies beside the menu when the game starts, the launch screen hands over to the game at once
// (launch_screen.inc) and the test begins once you have stood in the game for 25 s. The file is deleted as the run begins, so it
// happens once. "all" in the file: also the parts that change the save. Or only some parts, by name: rows police studios
// inspector pictures mods (or mods:rides,conversations for single ones) tour voices prison custody arrest island panels newest clothes cars mirror mirrorwide phone money widgets radio homes rides streets minimap interface markers backroom city rescue pickup ownarrest map gravity bridge launch setup escmenu peds scenes showcase topics studiopics. an outside starter writes the file.
// newest holds clothes, cars and mirror; clothes: only its steps that need clothes, the police uniform among them; cars: only the game's own
// lists, the parts of the car and the vehicle studio from the driver's seat; mirrorwide: of the mirrors only the interior one.
namespace vhauto {
bool g_wanted = false, g_looked = false, g_every = false, g_inspectorOnly = false;
ULONGLONG g_ready = 0, g_next = 0, g_first = 0;
int g_tries = 0;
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
        } else if (word != "run") parts.insert(word), said += " " + word;
        if (!parts.empty()) {
            const auto has = [&](const char* w) { return parts.count(w) != 0; };
            const vhrules::Newest newest = vhrules::newestOf(parts);
            for (int i = 0; i < 6; ++i) vhrt::g_rowsOn[i] = has(i == 5 ? "police" : "rows");
            vhrt::g_doStudios = has("studios"), vhrt::g_doInspector = g_inspectorOnly = has("inspector");
            vhrt::g_doPhone = has("phone"), vhrt::g_doCity = has("city"), vhrt::g_doRides = has("rides"), vhrt::g_doRescue = has("rescue"), vhrt::g_doPickup = has("pickup"), vhrt::g_doOwnArrest = has("ownarrest"), vhrt::g_doHomes = has("homes"), vhrt::g_doMoney = has("money"), vhrt::g_doWidgets = has("widgets"), vhrt::g_doRadio = has("radio"), vhrt::g_doTalk = has("talk"), vhrt::g_doStreets = has("streets"), vhrt::g_doMinimap = has("minimap"), vhrt::g_doInterface = has("interface"), vhrt::g_doMarkers = has("markers"), vhrt::g_doBackroom = has("backroom"), vhrt::g_doVoices = has("voices"), vhrt::g_doMods = has("mods"), vhrt::g_doScenes = has("scenes");
            vhrt::g_doPictures = has("pictures"), vhrt::g_doTour = has("tour"), vhrt::g_doProbe = has("prison"), vhrt::g_doIsland = has("island");
            vhrt::g_doPanels = has("panels"), vhrt::g_doNew = newest.all, vhrt::g_onlyMirror = newest.mirror;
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
            vhrt::g_doLaunch = has("launch");  // the launch screen's pages, drawn over the game
            vhrt::g_doSetup = has("setup");  // the setup's two pages about the interface, and what stands in the game afterwards
        }
        if (g_wanted) vhrt::line(std::string("AUTO the file VINCO_ReleaseTest.txt is there: the test begins by itself") + (g_every ? ", every part" : said.empty() ? "" : ", only:" + said));
        return;
    }
    const Ped p = me();
    static std::string told;
    const auto waits = [&](const char* why) {  // said once each: a run nobody watches must tell what holds it up
        if (told != why) vhrt::line(std::string("AUTO waits: ") + why), told = why;
    };
    // After a load the game keeps its own camera until somebody steers, and playing() waits for a step: with nobody at the
    // keyboard the run of 2026-12-22 11:39 never began. So the character walks for four seconds by itself.
    static ULONGLONG walkAt = 0, walkEnd = 0;
    static int walks = 0;
    if (walkEnd && now >= walkEnd) walkEnd = 0, TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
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
        vhrt::line(std::string("AUTO gave up: ") + why);
    };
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
    vhrt::start(g_every);
    if (vhrt::running()) {
        g_wanted = false;
        std::error_code ec;
        std::filesystem::remove(file, ec);
        vhrt::line(vhrt::fmt("AUTO begun, file %s", ec ? "NOT deleted" : "deleted"));
    } else if (++g_tries >= 5) return give("START refused five times, the notes above say why");
    g_next = now + 10000;
}
}  // namespace vhauto
