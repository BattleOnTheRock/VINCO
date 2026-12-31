// Release test: the rounds (2026-12-25, asked for: "a short round with the most wanted answers, at most 25 minutes, without you doing
// anything; the rest in blocks of at most 25 minutes, and you can break off and go on later"). See release_rounds.h and docs/mod-tests.md.
//   round a   the most wanted answers            round b   everything else that runs by itself, and what round a left open
// Both ask the questions of probe/rounds.txt one after the other. VINCO_TestRounds.txt beside the menu keeps what became
// of each, written before a question begins: one that ends the game is asked once more and then left out. The part Game probe is switched
// on alone with a store of its own, yours lies beside meanwhile and comes back at the end or at the next start (release_mods.inc).
// Nothing here saves or loads a game. Included by release_test.inc after release_mods.inc.
namespace vhrt {
struct RoundRun {
    char which = 0;  // 0: no round runs
    vhround::Book book;
    std::vector<vhround::Asked> list;
    std::set<int> asked;
    int answered = 0, unclear = 0, skipped = 0, now = 0;
    size_t results = 0;  // how many there were when the question began
    ULONGLONG began = 0, nowAt = 0, saidAt = 0;
    std::string title;
} g_round;
struct { bool on = false; double longest = 0; int frames = 0; LARGE_INTEGER last{}; } g_hitch;  // the pauses between two pictures

std::filesystem::path roundFile() { return dataFolder() / L"VINCO_TestRounds.txt"; }
void roundKeep() { writeFileAtomic(roundFile(), g_round.book.text()), filecore::settle(roundFile()); }  // on the disk before the question begins
void roundLine(const std::string& s) { line(s), g_round.saidAt = clockNow(); }
double roundGone() { return static_cast<double>(clockNow() - g_round.began) / 1000.0; }
std::vector<vhround::Asked> roundList() { return vhround::readList(wholeFile(scriptsFolder() / L"probe" / L"rounds.txt")); }

std::string modMissing(const vhround::Asked& q) {  // "" when this package can ask it
    const vhround::ModAsk m = vhround::modAsk(q.who);
    if (m.id.empty()) return "";
    std::error_code ec;
    std::filesystem::path dir = scriptsFolder() / std::filesystem::u8path(m.id);
    if (!std::filesystem::exists(dir / L"main.lua", ec)) dir = scriptsFolder() / std::filesystem::u8path(kLife) / L"parts" / std::filesystem::u8path(m.id);
    return vhround::notThere(m, std::filesystem::exists(dir / L"main.lua", ec), wholeFile(dir / L"test.lua"));
}

// The real mouse for questions about shooting: the game reads a control set by a native as pressed and does not shoot (measured 2026-12-25).
// Only while a question runs and the game is in front, and let go when the part has not said it again for a second.
struct { int held = 0; ULONGLONG at = 0; } g_hand;
void handHolds(int want) {
    if (want && (!g_round.now || rehearsal() || !gameInFront())) want = 0;
    const int change = want ^ g_hand.held;
    for (const auto& [bit, down, up] : {std::tuple{2, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP}, std::tuple{1, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP}}) {
        if (!(change & bit)) continue;
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = want & bit ? down : up;
        SendInput(1, &in, sizeof(INPUT));
    }
    if (change & 4) {  // to run: W and Shift, as on the keyboard. A task lets the player only walk (measured on 2026-12-25)
        INPUT in[2]{};
        for (int i = 0; i < 2; ++i) in[i].type = INPUT_KEYBOARD, in[i].ki.wScan = i ? 0x2A : 0x11, in[i].ki.dwFlags = KEYEVENTF_SCANCODE | (want & 4 ? 0 : KEYEVENTF_KEYUP);
        SendInput(2, in, sizeof(INPUT));
    }
    g_hand = {want, clockNow()};
}
void handTick() { if (g_hand.held && (clockNow() - g_hand.at > 1000 || !gameInFront())) handHolds(0); }
// Only the real mouse turns the camera (measured on 2026-12-25); a question that shoots looks at its target with it.
void handLooks(int dx, int dy) {
    if (!g_round.now || rehearsal() || !gameInFront() || g_open) return;
    INPUT in{};
    in.type = INPUT_MOUSE, in.mi.dx = dx, in.mi.dy = dy, in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}
vhround::LevelCamera g_level;
void levelTick() {
    if (!g_round.now || g_hand.held || g_open || rehearsal() || !gameInFront() || g_rotUnits == 1) return;
    const int by = g_level.step(CAM::GET_GAMEPLAY_CAM_ROT(2).x);
    if (!by) return;
    INPUT in{};
    in.type = INPUT_MOUSE, in.mi.dy = by, in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(INPUT));
}

// Strangers walked into the tests and drivers came at you (seen by the user on 2026-12-26). A question marked "calm" gets empty streets: nobody new
// comes, and who is already there goes when it begins. What a test makes itself stays, so the police it calls comes alone.
void roundCalm(bool on) {
    if (on && !g_calmStreets && !rehearsal()) MISC::CLEAR_AREA(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 150.f, 0);
    g_calmStreets = on && !rehearsal();
}
// The debt collector's window stood in the pictures of the snow (question 502, 2026-12-26).
bool onlyPictures(const std::string& word) {
    if (rehearsal()) return false;
    for (const char* one : {"snow", "horn", "hazards", "sunset", "crowds", "carpictures", "paintkinds", "paintorder", "carmirror", "airtemperature"}) if (word.rfind(one, 0) == 0) return true;
    return false;
}
// Four minutes of standing still in question 613 on 2026-12-27: somebody picked a fight, a star, a black screen, and 15,000 dollars were gone from
// the account of the autosave. Where you only stand and look nobody can hurt you, and no star stays long enough for the game's own arrest.
LentGuard g_standsGuard;
bool g_standsSafe = false;
bool onlyStands(const std::string& word) {
    if (rehearsal()) return false;
    for (const char* one : {"mirror", "minimap", "radio", "markers", "escmenu", "tips"}) if (word.rfind(one, 0) == 0) return true;
    return onlyPictures(word);
}
void standsBack() { if (std::exchange(g_standsSafe, false)) g_standsGuard.giveBack(); }
void standsTick() {
    static ULONGLONG next = 0;
    if (!g_standsSafe || !g_round.now || clockNow() < next) return;
    next = clockNow() + 250;
    const Ped self = me();
    if (!self.valid()) return;
    g_standsGuard.protect(self);
    if (const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(self); stars > 0) line(fmt("round: %d stars while you only stand there, taken away", stars)), dropStars();
}
// The game's own numbers for the traffic do not keep a street empty: 15 s after it was cleared lorries stood at the crossing again (question 466,
// 2026-12-26). So whoever drives up is taken away while such a question runs. With stars nobody is: then the police is part of the test.
void calmTick() {
    static ULONGLONG next = 0;
    if (!g_calmStreets || !g_round.now || clockNow() < next) return;
    next = clockNow() + 1500;
    const Ped self = me();
    if (!self.valid() || PLAYER::GET_PLAYER_WANTED_LEVEL(self) > 0) return;
    std::vector<Entity> cars;
    nearbyListOf(self, cars, false);
    const Vehicle mine = myVehicle(), last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    for (const Entity& v : cars) {
        if (!v.valid() || v == mine || v == last || sparedFromClear(v) || !ENTITY::IS_ENTITY_A_VEHICLE(v)) continue;
        const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1);
        if (!driver.valid() || sparedFromClear(driver) || PED::IS_PED_A_PLAYER(driver)) continue;  // a parked car stays
        bool empty = true;
        for (int seat = -1; seat < 4; ++seat) {
            const Ped sitting = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
            if (sitting.valid()) empty = !sparedFromClear(sitting) && deletePerson(sitting) && empty;
        }
        if (empty) removeEntity(v);
    }
}
void roundDone(const std::string& how) {
    RoundRun& r = g_round;
    handHolds(0);
    g_calmStreets = false, g_streetsHeld = false, g_modsWait = false, standsBack();
    if (!r.now) return;
    r.book.done(r.now, how), roundKeep();
    ++(how == "answered" ? r.answered : how == "unclear" ? r.unclear : r.skipped);
    roundLine(vhround::answers(r.which, r.now, how, static_cast<int>((clockNow() - r.nowAt) / 1000)));
    r.now = 0;
}
void roundBegins(int nr) {
    RoundRun& r = g_round;
    if (r.now) roundDone(vhround::untold(false));  // the next one begins, so this one was measured
    r.book.begin(nr), r.asked.insert(nr), roundKeep();
    r.now = nr, r.nowAt = clockNow(), r.results = g_results.size(), r.title.clear();
    for (const auto& q : r.list) if (q.nr == nr) r.title = q.title, roundCalm(q.calm), g_modsWait = onlyPictures(q.who), standsBack(), g_standsSafe = onlyStands(q.who);
    roundLine(vhround::asks(r.which, nr));
}
void roundHeard(const std::string& text) {  // from the part Game probe, see takeTap
    if (!g_round.which) return;
    const vhround::Said s = vhround::heard(text);
    if (s.what == vhround::Said::hand) handHolds(s.nr);
    else if (s.what == vhround::Said::look) handLooks(s.dx, s.dy);
    else if (s.what == vhround::Said::begins) roundBegins(s.nr);
    else if (s.what == vhround::Said::ends && s.nr == g_round.now) roundDone(s.text);
    else if (s.what == vhround::Said::waits) roundLine(vhround::head(g_round.which) + "waits: " + s.text);
}
void roundTick() {  // a sign of life every ten seconds: the script outside takes a test that says nothing for one that hangs
    handTick(), levelTick(), calmTick(), standsTick();
    if (g_hitch.on) {
        LARGE_INTEGER now, per;
        QueryPerformanceCounter(&now), QueryPerformanceFrequency(&per);
        if (g_hitch.last.QuadPart) g_hitch.longest = std::max(g_hitch.longest, 1000.0 * static_cast<double>(now.QuadPart - g_hitch.last.QuadPart) / static_cast<double>(per.QuadPart)), ++g_hitch.frames;
        g_hitch.last = now;
    }
    if (g_round.which && g_round.now && clockNow() - g_round.saidAt > 10000) roundLine(vhround::head(g_round.which) + fmt("alive %d", g_round.now));
}

// ---------------------------------------------------------------------------------------------------- what the menu itself answers
// How long the picture stands still while our mods are switched on: all in one picture, and which one alone takes longest.
void addHitch() {
    add("mods: how long the picture stands still", 40000, [](ULONGLONG t) {
        static std::vector<std::pair<double, std::string>> each;
        static double quiet = 0, together = 0;
        static size_t at = 0;
        static ULONGLONG went = 0;
        const auto ms = [](auto what) {
            LARGE_INTEGER a, b, per;
            QueryPerformanceFrequency(&per), QueryPerformanceCounter(&a);
            what();
            QueryPerformanceCounter(&b);
            return 1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(per.QuadPart);
        };
        const auto ours = [](size_t i) { return !g_lua.mods()[i]->outside; };
        if (t == 0) return each.clear(), at = 0, went = 0, quiet = together = 0, modsBegin(), g_phase = 0, g_hitch = {true}, false;
        if (g_phase == 0) {  // three seconds without any mod: what the game alone does
            if (t < 3000) return false;
            quiet = g_hitch.longest, g_phase = 1;
        }
        if (g_phase == 1) {  // one after the other, one a picture
            while (at < g_lua.mods().size() && !ours(at)) ++at;
            if (at < g_lua.mods().size()) {
                const size_t i = at++;
                const double on = ms([&] { g_lua.setOn(i, true); });
                g_lua.setOn(i, false);
                return each.emplace_back(on, g_lua.mods()[i]->folder), false;
            }
            g_phase = 2, went = t, g_hitch.last = {}, g_hitch.longest = 0, g_hitch.frames = 0;
            together = ms([&] { for (size_t i = 0; i < g_lua.mods().size(); ++i) if (ours(i)) g_lua.setOn(i, true); });
            return false;
        }
        if (t - went < 5000) return false;  // and what they do in their first seconds
        g_hitch.on = false;
        int on = 0;
        for (const auto& m : g_lua.mods()) on += m->on;
        std::sort(each.rbegin(), each.rend());
        std::string slow;
        for (size_t i = 0; i < each.size() && i < 5; ++i) slow += fmt(" %s %.0f", each[i].second.c_str(), each[i].first);
        line(fmt("measure: M%d %s ", g_round.now ? g_round.now : 81, together < 250.0 ? "yes" : "no") +
             fmt("%d mods switched on in one picture: %.0f ms; the longest picture of the five seconds after it %.0f ms, without mods %.0f ms; the slowest alone in ms:", on, together, g_hitch.longest, quiet) + slow);
        result(LOOK, "Mods: how long the picture stands still when they are switched on", fmt("%.0f ms for %d mods", together, on));
        return modsEnd(), true;
    });
}
void addLoader() {
    addModLoader();
    once("mod loader: what came of it", [] {  // the steps before it say PASS or FAIL one by one
        int bad = 0, good = 0;
        for (size_t i = std::min(g_round.results, g_results.size()); i < g_results.size(); ++i) bad += g_results[i].verdict == FAIL, good += g_results[i].verdict == PASS;
        line(fmt("measure: M%d %s %d steps as expected, %d not; see the lines \"mod loader\", \"mod profile\" and \"mod order\"", g_round.now ? g_round.now : 80, bad ? "no" : good ? "yes" : "open", good, bad));
    });
}
std::string g_menuHow;  // what a part says of itself when its PASS and FAIL do not decide it: answered, unclear, skipped
void addMirrorAsk() {   // the part "mirror" of the release test, by day and under a clear sky; what it says is read here, nothing of it is changed
    g_onlyWide = false;
    once("newest: begin", rowsBegin);
    byDay();
    once("mirror: nothing said yet", [] { g_mirrorSaid.clear(), g_mirrorBad = false; });
    addMirrors();
    once("mirror: what came of it", [] {
        vhround::MirrorTold told;
        told.verdict = !g_mirrorSaid.empty(), told.faults = g_mirrorBad;
        for (size_t i = std::min(g_round.results, g_results.size()); i < g_results.size(); ++i) {
            const Result& r = g_results[i];
            const bool glass = r.name.rfind("Real mirror:", 0) == 0;
            if (!glass && r.name.rfind("Reversing camera:", 0) != 0 && r.name.rfind("Mirror:", 0) != 0) continue;
            if (r.verdict == SKIP) { told.skipped += (told.skipped.empty() ? "" : "; ") + r.name + " (" + r.detail + ")"; continue; }
            ++told.ran, told.fails += r.verdict == FAIL, told.showed += glass && r.verdict == PASS;
            float beside = 0.f, worst = 0.f, jump = 0.f;
            if (r.name.find("the camera turned while driving") != std::string::npos && g_mirrorSaid.find(r.name + " not measured") == std::string::npos &&
                sscanf_s(r.detail.c_str(), "beside its place %f of the screen's width on average, %f at worst; from picture to picture %f", &beside, &worst, &jump) == 3)
                told.turned = true, told.beside = beside, told.jump = jump;
        }
        const vhround::Verdict v = vhround::mirrorSays(told);
        g_menuHow = v.how;
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 82) + v.answer + " " + v.text);
    });
    once("newest: end", [] { newestEnd(), rowsEnd(); });
}
// Do the streets stay empty when the numbers under the game's own are 0? Downtown they did for people and parked cars (2 and 11, 4 and
// 23, on 2026-12-26), but too few drive there. So now a crossing in the country where the lorries queue: once at 0, once as usual, each time arriving anew.
void addCrowds() {
    static double folk[2] = {}, driving[2] = {}, standing[2] = {};
    if (rehearsal()) return once("crowds", [] { result(SKIP, "Empty streets", "only in the game"), g_menuHow = "skipped"; });
    once("crowds: ready", [] { setMenuOpen(false), line("crowds: the game's numbers: " + vhgs::streetNumbers()); });
    for (int k = 0; k < 2; ++k) {
        once("crowds: away first", [k] { g_streetsHeld = !k, beginTeleport(travelGoal<travelGoalAt("Key Lento")>(), "far away"); });
        wait(9000, "crowds: away first");
        once("crowds: the crossing", [k] {
            line(fmt("crowds: %s: ", k ? "as usual" : "held at 0") + vhgs::streetNumbers());
            beginTeleport(vec(-746.6f, 2883.5f, 17.f), "the crossing");
        });
        add(k ? "crowds: as usual" : "crowds: nobody", 46000, [k](ULONGLONG t) {
            if (t < 40000) return false;
            std::vector<Entity> cars;
            nearbyListOf(me(), cars, false);
            driving[k] = standing[k] = 0;
            for (const Entity& e : cars) if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_VEHICLE(e)) ++(VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1).valid() ? driving : standing)[k];
            folk[k] = static_cast<double>(peopleNearby(120.f, 64, 8).size());
            return true;
        });
        shot(k ? "crowds-as-usual" : "crowds-nobody");
    }
    once("crowds: end", [] {
        g_streetsHeld = false;
        const std::string all = fmt("40 s after arriving, at 0 and as usual: people %.0f and %.0f, cars with a driver %.0f and %.0f, without one %.0f and %.0f", folk[0], folk[1], driving[0], driving[1], standing[0], standing[1]);
        result(driving[1] < 3 ? SKIP : driving[0] <= driving[1] * 0.4 ? PASS : FAIL, "Empty streets", all);
        line(fmt("measure: M%d ", g_round.now ? g_round.now : 488) + all);
        g_menuHow = "answered";
    });
}
void addGunModel(), addCarModel();  // release_studio_pics.inc: the turning models of the studios
enum class PartsWay;
void addCarParts(PartsWay way);  // release_carparts.inc
enum class ScenesWay;
void addScenesAgain(ScenesWay way);  // release_scenes.inc
struct MenuPart { const char* word; void (*steps)(); };
const MenuPart kParts[] = {
    {"snowrain", addSnowRain}, {"snowroof", addSnowRoof}, {"snowwhitecar", addSnowWhiteCar}, {"snowcarword", addSnowCarWord}, {"snowmirror", addSnowMirror}, {"snowunder", addSnowUnder},
    {"loader", addLoader}, {"softdrive", addSoftDrive}, {"hitch", addHitch}, {"mirror", addMirrorAsk}, {"mirrorcompare", addCompare}, {"mirrorhold", addSteady}, {"callcount", addCallCount}, {"maplist", addMapList}, {"blipkinds", addBlipKinds}, {"crowds", addCrowds}, {"review", addReview}, {"standing", addStanding}, {"horn", addHorn}, {"faults", addFaults}, {"lifeerror", addLifeError}, {"snow", [] { quietPlace(), addSnow(0); }}, {"snowfield", [] { quietPlace(), addSnow(0); }}, {"snowcity", [] { addSnow(1); }}, {"snowfall", [] { quietPlace(), addSnow(2); }}, {"snowtown", [] { addSnow(3); }}, {"snownight", [] { addSnow(4); }}, {"snowroom", [] { addSnow(5); }}, {"snowlook", addSnowLooks}, {"snowkinds", [] { quietPlace(), addSnowKinds(); }}, {"snowswitch", addSnowSwitches}, {"snownumbers", addSnowNumbers}, {"snowflakes", addSnowFlakes}, {"snowcolours", addSnowColours}, {"snowfalling", addSnowFall}, {"snowglow", addSnowGlow}, {"snowhours", addSnowHours}, {"snowwet", addSnowWet}, {"snowmap", addSnowMap}, {"snowmapwhere", addSnowMapWhere}, {"snowmapsquare", [] { addSnowMapSquare(false); }}, {"snowmapround", [] { addSnowMapSquare(true); }}, {"snowsoon", addSnowSoon}, {"snowtonesize", addSnowToneSize}, {"snowsettle", addSnowSettle}, {"snowdayflakes", addSnowDayFlakes}, {"snownear", addSnowNear}, {"snowend", addSnowColour}, {"snowsky", addSnowSky}, {"snowsun", addSnowSun}, {"snowmapsmall", addSnowMapSmall}, {"snowpatches", addSnowPatches}, {"snowtracks", addSnowTracks}, {"snowcars", addSnowCars}, {"snowtone", [] { addSnowTone(false); }}, {"snowsteady", [] { addSnowTone(true); }}, {"snowsky", [] { addSnowRows(0); }}, {"snowafternoon", [] { addSnowRows(1); }}, {"snowdark", [] { addSnowRows(2); }}, {"snowstreets", [] { addSnowRows(3); }}, {"snowdrive", [] { addSnowRows(4); }}, {"snowback", [] { addSnowRows(5); }}, {"snowyours", [] { addSnowRows(6); }}, {"airtemperature", addAir}, {"nearest", addNearest}, {"wholescene", addWhole}, {"borrowed", addBorrowed}, {"hazards", addHazards}, {"sunset", addSunset}, {"fire", addFire}, {"head", addHead}, {"drive", addDrive}, {"stickers", addStickers}, {"map", addMap}, {"saves", addSaves}, {"money", addMoney}, {"backroom", addBackroom}, {"rides", addRides}, {"widgets", addMoreWidgets}, {"radio", addRadio}, {"radioheard", addRadioHeard}, {"ownpixels", addOwnPixels}, {"builder", addBuilder}, {"crashsearch", addCrashSearch}, {"snowtrail", addSnowTrail}, {"snowtraffic", addSnowTraffic}, {"carpictures", addCarPictures}, {"paintkinds", addPaintKinds}, {"paintorder", addPaintOrders}, {"carmirror", addCarMirror}, {"hair", addHair}, {"autodrive", addAutoDrive}, {"dualsense", addDualSense},
    {"launch", addLaunchLook}, {"setup", addSetup}, {"screens", addScreens}, {"interface", addInterface}, {"minimap", addMinimap}, {"markers", addMarkers}, {"panels", addPanels}, {"phone", addPhone}, {"phonehouses", addPhoneHouses}, {"menulook", addMenuLook},
    {"partsplain", [] { addCarParts(PartsWay(0)); }}, {"partson", [] { addCarParts(PartsWay(1)); }}, {"partsoff", [] { addCarParts(PartsWay(2)); }}, {"partsboth", [] { addCarParts(PartsWay(3)); }}, {"partslater", [] { addCarParts(PartsWay(4)); }}, {"partsonce", [] { addCarParts(PartsWay(5)); }},
    {"sceneoften", [] { addScenesAgain(ScenesWay(0)); }}, {"scenecars", [] { addScenesAgain(ScenesWay(1)); }}, {"sceneseats", [] { addScenesAgain(ScenesWay(2)); }},
    {"gunmodel", addGunModel}, {"streetclothes", addStreet}, {"carmodel", addCarModel},
    {"streets", addStreets}, {"voices", addVoices}, {"bridge", addBridge}, {"escmenu", addEsc}, {"homes", addEstate}, {"talk", addChat}, {"peds", [] { addPeds(false); }}, {"tips", addTips}, {"trainingwindow", addTrainingWindow},
    {"ourwardrobe", addOurWardrobe}, {"ourworkshop", addOurWorkshop}, {"ourbill", addOurBill}, {"theirwindows", addTheirWindows}, {"gametalkwatch", addGameTalkWatch}, {"gametalk", addGameTalk}, {"talkreach", addTalkReach},
    {"scenes", [] { quietPlace(), addScenes(); }}, {"pickup", addPickup}, {"prison", [] { addPrisonProbe(), once("props go", clearProps); }}};

// ---------------------------------------------------------------------------------------------------- one after the other
void addNextAsk();
void addMenuAsk(const vhround::Asked& q) {  // a part of the release test, or the test of a mod
    const int nr = q.nr;
    const vhround::ModAsk ask = vhround::modAsk(q.who);
    const bool mod = !ask.id.empty();
    const std::string missing = modMissing(q);
    if (!missing.empty()) return once(q.title, [nr, missing] {
        roundBegins(nr);
        line(fmt("rounds: M%d is skipped, ", nr) + missing + ". It is asked when a package brings it");
        roundDone("skipped"), g_round.book.absent(nr), roundKeep();
    });
    once(q.title, [nr, mod] { g_menuHow.clear(), mod ? modsBegin() : modsEnd(), roundBegins(nr); });  // cleared even when nothing runs: the answer before it counted for a question that was not known
    const auto goThere = [&ask] {
        if (!ask.placed) return;
        add("to the place of the test", 14000, [at = vec(ask.at[0], ask.at[1], ask.at[2] + 1.f)](ULONGLONG t) {
            holdAt(at);
            if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            return letGo(), true;
        });
    };
    bool known = false;
    if (mod) {
        g_onlyMods = {ask.id};
        const auto found = modsToTest();
        g_onlyMods.clear();
        if ((known = !found.empty())) {
            const double left = std::max(60.0, vhround::kMost + 90 - roundGone());
            goThere();
            once(q.title, [] { g_tapCount = {}; });
            addModTest(found.front(), "", static_cast<ULONGLONG>(std::min(left, std::max(q.secs * 2.0, q.secs + 60.0)) * 1000), vhround::only(ask));
            if (ask.placed) addReturn();
        }
    } else for (const MenuPart& p : kParts) if (ask.word == p.word) {
        known = true;
        // the question before may have ended far away: the cars of the pictures stand on the test ground
        if (!ask.placed && onlyPictures(ask.word)) addReturn();
        goThere(), p.steps(), addReturn();
    }
    if (mod && known) return once(q.title, [nr, id = ask.id] {  // a FAIL is an answer of the game too, and it is named
        const auto& c = g_tapCount;
        const bool ran = c.cases && c.pass + c.fail + c.look + c.values;
        line(fmt("measure: M%d %s mod ", nr, !ran ? "open" : c.fail ? "no" : "yes") + id +
             fmt(": %d cases, %d as expected, %d not, %d to look at, %d values", c.cases, c.pass, c.fail, c.look, c.values) + (c.names.empty() ? "" : ". Not: " + c.names));
        roundDone(ran ? "answered" : "unclear");
    });
    once(q.title, [known, who = q.who] {
        int said = 0;
        for (size_t i = std::min(g_round.results, g_results.size()); i < g_results.size(); ++i) said += g_results[i].verdict != SKIP;
        if (!known) line("rounds: nothing is called \"" + who + "\" here");
        roundDone(!g_menuHow.empty() ? g_menuHow : !known || g_results.size() == g_round.results ? "skipped" : said ? "answered" : "unclear");
    });
}
void addProbeAsk(const std::vector<vhround::Asked>& group) {  // Game probe measures them in one go: it tells which one it is at
    std::string list;
    for (const auto& q : group) list += (list.empty() ? "" : ",") + std::to_string(q.nr) + ":" + std::to_string(q.secs);
    once("mods: yours stand aside", modsBegin);
    const ULONGLONG most = static_cast<ULONGLONG>(std::max(60.0, vhround::kMost - roundGone())) * 1000;  // so long it may take, also when the times are too short
    addModTest({"probe", "", "Game probe"}, ",\"ask\":\"" + list + "\",\"most\":" + std::to_string(most), most + 90000);
    once("mods: yours are back", [] {
        if (!g_round.now) return;
        bool off = false;
        for (size_t i = std::min(g_round.results, g_results.size()); i < g_results.size(); ++i) off |= g_results[i].verdict == FAIL && g_results[i].name.find(": the test") != std::string::npos;
        line(fmt("rounds: nobody said what became of question %d%s", g_round.now, off ? ", its test broke off" : ""));
        roundDone(vhround::untold(off));
    });
}
void addNextAsk() {
    add("the next question", 2000, [](ULONGLONG) {
        g_luaReleased.hurry();  // what a mod left when it was switched off after its question
        RoundRun& r = g_round;
        const auto all = vhround::fits(r.book.todo(r.list, r.which), r.asked, roundGone());
        const size_t before = g_steps.size();
        if (all.empty()) {
            once("mods: yours are back", modsEnd);
            addReturn(), addStartAgain();
            add("the test cars", 30000, [](ULONGLONG) {
                if (!g_goneCars.empty() && clockNow() - g_goneCars.back().when < 22000) return false;
                return carsAway(), true;
            });
        } else {
            std::vector<vhround::Asked> group;
            for (const auto& q : all) { if (q.who != "probe") break; group.push_back(q); }
            if (group.empty()) addMenuAsk(all.front());
            else for (const auto& q : group) r.asked.insert(q.nr);  // one it had no time for stays open for the next block
            if (!group.empty()) addProbeAsk(group);
            addNextAsk();
        }
        g_total += g_steps.size() - before;
        return true;
    });
}
void addRound() {
    addGround();
    addNextAsk();
}
bool roundOn() { return g_round.which != 0; }
bool roundReady(char which, bool again) {  // before start(): the list, and what is known of it
    RoundRun& r = g_round;
    r = {};
    r.list = roundList(), r.book.read(wholeFile(roundFile()));
    if (r.list.empty()) return line(vhround::head(which) + "stopped: the list of the questions is not there (probe/rounds.txt)"), false;
    if (again) r.book.again(r.list, which);
    std::string anew;
    for (const int nr : r.book.changed(r.list)) anew += fmt(" %d", nr);
    if (!anew.empty()) line("rounds: measured in another way now, asked anew:" + anew);
    for (const auto& q : r.list) if (r.book.isAbsent(q.nr) && modMissing(q).empty()) r.book.ready(q.nr);  // a newer package brings it
    for (const int nr : r.book.broken())
        line(fmt("rounds: the game ended during question %d%s", nr, r.book.leftOut(nr) ? " for the second time: it is left out from now on" : ": it is asked once more, at the end"));
    std::string out;
    for (const auto& q : r.list) if (r.book.leftOut(q.nr)) out += fmt(" %d (%s)", q.nr, q.title.c_str());
    if (!out.empty()) line("rounds: left out, they ended the game twice:" + out);
    r.which = which;
    roundKeep();
    return true;
}
void roundBegan() {  // the end of start()
    RoundRun& r = g_round;
    if (rehearsal()) vhports::wfix::g_missionTest = 0;  // the page renderer cannot say whether a mission runs, and then nothing is asked
    r.began = clockNow();
    const auto now = vhround::fits(r.book.todo(r.list, r.which), {}, 0);
    roundLine(vhround::begun(r.which, now.size(), vhround::seconds(now)));
}
void roundEnd(const char* why) {  // after everything has been put back
    RoundRun& r = g_round;
    g_hitch = {};
    g_calmStreets = false, g_streetsHeld = false, g_modsWait = false, standsBack();
    if (!r.which) return;
    const std::string how = why;
    const bool yours = how.find("stopped") == 0, through = how == "done" || how == "has nothing to do";
    if (r.now && yours) r.book.neverMind(r.now), r.now = 0;
    else roundDone("skipped");
    roundKeep();
    if (through) line(vhround::over(r.which, r.answered, r.unclear, r.skipped, r.book.left(r.list, r.which)));
    else line(vhround::head(r.which) + "stopped: " + how);
    if (rehearsal()) vhports::wfix::g_missionTest = -2;
    r.which = 0;
}
std::string roundSays() {
    const RoundRun& r = g_round;
    const int secs = std::max(0, vhround::kMost - static_cast<int>(roundGone()));
    return fmt("RELEASE TEST  round %c   %zu asked, %d answered, at most %d min left   ", r.which == 'a' ? 'A' : 'B', r.asked.size(), r.answered, (secs + 59) / 60) + r.title;
}

// ---------------------------------------------------------------------------------------------------- the rows on the page
void roundGo(char which, bool again) {
    if (g_on) return notify("Release test: already running");
    if (!roundReady(which, again)) return notify("Release test: the list of the questions is not there");
    start();
    if (!g_on) g_round.which = 0;  // start() has said why
}
bool withYou() {  // round c: Game probe leads through it, the test itself does not run meanwhile
    const size_t i = modNumber("probe");
    if (i == SIZE_MAX) return false;
    if (!g_lua.mods()[i]->on) g_lua.setOn(i, true);
    rebuildLuaModsPage(), rebuildLuaPage();
    const ModRow r = modRow("Round with you", "Begin or go on");
    if (!r.it) return false;
    g_lua.select(g_lua.generation(), r.mod, r.page, r.item);
    return true;
}
void roundRows(std::vector<MenuRow>& items) {
    const auto list = roundList();
    vhround::Book book;
    book.read(wholeFile(roundFile()));
    book.changed(list);
    const auto say = [&](char which) {
        const auto open = book.todo(list, which);
        return open.empty() ? std::string(" Nothing is open any more.") : fmt(" Open: %zu questions, about %d minutes.", open.size(), (vhround::seconds(open) + 59) / 60);
    };
    items.push_back(headline("The rounds: what only the game can answer"));
    items.push_back(buttonFor("Round A: the most wanted answers", [] { roundGo('a', false); }).explain(
        "At most 25 minutes, hands off. It puts people, cars and planes before you, takes you to airfields, docks, doors and into the sea, and brings you back; you cannot be hurt, and what it changes is put back. "
        "It goes on where it stopped. Hold Backspace for one second to stop." + say('a')));
    items.back().button.word = "START";
    items.push_back(buttonFor("Round B: everything else that runs by itself", [] { roundGo('b', false); }).explain(
        "The rest, in blocks of at most 25 minutes: press it again for the next one, also after a restart. What the game ended with twice is left out. It also asks what round A left open." + say('b')));
    items.back().button.word = "START";
    items.push_back(buttonFor("Round C: the few things that need you", [] {
        if (withYou()) setMenuOpen(false);
        else notify("Release test: the mod Game probe is not there");
    }).explain("The line at the top says what to do, one thing after the other: answer with Y or N. Once you load a save of yours yourself, then it goes on by itself. About 25 minutes, in pieces as you like. It switches on Better Life and its part Game probe; switch them off afterwards if you do not want them."));
    items.back().button.word = "START";
    items.push_back(confirmed(buttonFor("Forget the answers of both rounds", [] {
        if (g_on) return notify("Release test: already running");
        writeFileAtomic(roundFile(), vhround::Book().text()), g_rebuild = true;
        notify("Release test: both rounds begin from the start");
    }).explain("Both rounds ask everything again. The answers in the logs stay."), "Ask every question again?"));
    items.back().button.word = "FORGET";
}
}  // namespace vhrt
