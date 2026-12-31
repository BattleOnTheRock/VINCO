// =====================================================================================================================
// Release test (2026-12-22): SETTINGS > Release test, see release_test.h.
// One START row runs every part that is switched on, one after the other, without anything to press in between:
//   studios   opens each studio, looks whether its camera runs and frames you, changes one thing and undoes it
//   pictures  every widget design and every tab of the menu, one picture each
//   tour      teleports to the prisons and the island and notes ground, interiors, people, vehicles and props there
//   island    the height of the ground in a 20 m grid, and how many props the game carries
//   map       opens the map of the pause menu and looks whether the names lie on it
//   bridge    the game's own menu from ours: its idle camera, its settings, its map page
//   peds      raised hands, a fight, running: every way to tell a person, measured one after the other
//   rounds    the questions only the game can answer, in blocks of 25 minutes (release_rounds.inc)
//   arrest    one star and hands up, then what the game does with you (the watcher also works by itself)
// Every answer is a log line that starts with "release test:"; "release test: RESULT" lines are the verdicts. Pictures go to
// VINCO/logs/release-test-<date>_<time> as JPEG, only while the game is in front. Nothing is sent anywhere.
// Included by menu.cpp after everything else.
// =====================================================================================================================
#if VINCO_RELEASE_TEST
#include "release_close.h"
#include "release_rules.h"
#include "release_rounds.h"
#include "release_shot.h"
#include "map_check.h"
#include "map_fake.h"
#include "ride_watch.h"
#include "prison_tour.inc"

namespace vhauto { void tick(); extern bool g_inspectorOnly; }  // release_auto.inc: starts by itself when a file asks for it
namespace vhkeep { void tick(); }  // release_keep.inc: does it last? The words keep-1 and keep-2
namespace vhrt {
void stop(const char* why);
void addRows();
void rowsEnd();
bool rowPressed(const std::string& key);  // release_rows.inc: a button of the menu by its name, as docs/FEATURES.md writes it
void rowResult(int verdict, const std::string& key, const std::string& detail);
void addNewest(bool loud);  // release_new.inc
void newestEnd();
void addCallCount();                    // release_callcount.inc: the word "callcount"
void addMapList();                      // release_maplist.inc: the word "maplist"
void addBlipKinds();                    // release_blipkinds.inc: the word "blipkinds"
void addReview(), reviewEnd();          // release_review.inc: the word "review"
void addNearest(), nearestEnd();        // release_nearest.inc: the word "nearest"
bool borrowedLoose();                   // the part "borrowed" changes your body just now
void addBorrowed(), borrowedEnd();      // release_borrowed.inc: the word "borrowed", only when it is asked for by name
void carPartsEnd();                     // release_carparts.inc: "partsplain" and five more, each a question of a round
void addWhole(), wholeEnd();            // release_wholescene.inc: the word "wholescene", only when it is asked for by name
void addCompare(), mirrorCompareEnd();  // release_mirror_compare.inc: the word "mirrorcompare"
void addSteady(), mirrorSteadyEnd();   // release_mirror_hold.inc: the word "mirrorhold"
void addStanding(), standingEnd();      // release_standing.inc: the word "standing"
void addSnow(int what), addSnowTrail(), addSnowTraffic(), addSnowTone(bool steady), addSnowSun(), addSnowMapWhere(), addSnowMapSquare(bool small), addSnowSoon(), addSnowToneSize(), addSnowSettle(), addSnowDayFlakes(), addSnowNear(), addSnowColour(), addSnowSky(), addSnowLooks(), addSnowKinds(), addSnowSwitches(), addSnowNumbers(), addSnowFlakes(), addSnowColours(), addSnowFall(), addSnowGlow(), addSnowHours(), addSnowWet(), addSnowMap(), addSnowMapSmall(), addSnowPatches(), addSnowTracks(), addSnowCars(), addSnowRows(int what), snowEnd();      // snow_probe.inc: the words "snow", "snowfield", "snowcity", "snowfall", "snowtown", "snownight", "snowroom", "snowlook", "snowkinds", "snowswitch", "snownumbers", "snowflakes", "snowcolours", "snowfalling", "snowglow", only when asked for by name
bool g_doSteady = false;  // the word "mirrorhold"
bool g_doCompare = false, g_doCalls = false, g_doReview = false, g_doStanding = false, g_doNearest = false, g_doBorrowed = false, g_doWhole = false;
void addSnowRain(), addSnowRoof(), addSnowWhiteCar(), addSnowCarWord(), addSnowMirror(), addSnowUnder(), snowThingsEnd();  // snow_roof_probe.inc: the words "snowrain", "snowroof", "snowwhitecar", "snowcarword", "snowmirror" and "snowunder", only when asked for by name
void addAir(), airEnd();                // air_probe.inc: the word "airtemperature", only when asked for by name
void addOurWardrobe(), addOurWorkshop(), addOurBill(), addTheirWindows(), onsiteEnd();  // release_onsite.inc: "ourwardrobe", "ourworkshop", "ourbill", "theirwindows", only when asked for by name
void addHorn(), hornEnd();              // release_horn.inc: the word "horn"
void addGameTalkWatch(), addGameTalk(), gameTalkEnd();  // release_gametalk.inc: "gametalkwatch", "gametalk"
void addTalkReach(), talkReachEnd();  // release_talkreach.inc: "talkreach"
bool g_doHorn = false;
void addFire(), fireEnd();              // release_fire.inc: the word "fire"
bool g_doFire = false;
void addHead(), headEnd();              // release_head.inc: the word "head"
bool g_doHead = false;
void addHair(), hairEnd();              // release_hair.inc: the word "hair"
bool g_doHair = false;
void addStreet(), streetEnd();          // release_street_clothes.inc: the word "streetclothes"
bool g_doStreet = false;
void addDrive(), driveEnd();            // release_drive.inc: the word "drive"
void addSoftDrive(), softDriveEnd();    // release_softdrive.inc: the word "softdrive", only in the rounds
void addAutoDrive(), autodriveEnd();    // release_autodrive.inc: the word "autodrive", only in the rounds
bool g_doDrive = false;
void addStickers(), stickersEnd();      // release_stickers.inc: the word "stickers"
bool g_doStickers = false;
void addRadioHeard(), heardEnd();       // release_radioheard.inc: the word "radioheard"
bool g_doHeard = false;
void addOwnPixels(), pixelsEnd(), pixelsTick();  // release_pixels.inc: the word "ownpixels", only when it is asked for by name
bool g_doPixels = false;
void addBuilder(), builderEnd();        // release_builder.inc: the word "builder"
void addMenuLook(), menuLookEnd();      // release_menu_look.inc: the word "menulook"
bool g_doBuilder = false;
void addCrashSearch(), crashSearchEnd();  // release_crash_search.inc: the word "crashsearch"
bool g_doCrashSearch = false;
void addDualSense(), dualSenseEnd();    // release_dualsense.inc: the word "dualsense"
bool g_doDualSense = false;
void addSunset(), sunsetEnd();          // release_sunset.inc: the word "sunset"
bool g_doSunset = false;
void addCarPictures(), addPaintKinds(), addPaintOrders(), carPicEnd(), addCarMirror(), carMirrorEnd();  // release_car_pictures.inc: the words "carpictures" and "carmirror"
bool g_doCarPictures = false, g_doCarMirror = false;
void addHazards(), hazardsEnd();        // release_hazards.inc: the word "hazards"
bool g_doHazards = false;
void addFaults(), addLifeError(), faultsEnd();          // release_faults.inc: the word "faults"
bool g_doFaults = false;
void addShort();  // the words "clothes" and "cars"
extern bool g_doClothes, g_doCars;
void addGameLists(), addList(const char* say, bool (*read)(), const char* what);  // release_lists.inc: game-lists.tsv for the page renderer
bool listClothes(), listWeapon(), listVehicle();
void addShowcase();  // release_showcase.inc: the pictures for the gallery
void showcaseEnd();
bool g_doShow = true;
void lifeRecover();
double sizeOf(const Ped& p);
void addMods();  // release_mods.inc
void handHolds(int want), addRound(), roundTick(), roundBegan(), roundEnd(const char* why), roundHeard(const std::string& text), roundRows(std::vector<MenuRow>& items);  // release_rounds.inc
bool roundOn();
std::string roundSays();
void modsEnd();
void modsRecover();
void addCustody();  // custody_probe.inc
void addCustodyArrest();
void custodyEnd();
void custodySummary();
void addOwnArrest(), ownEnd(), ownTick();  // ownarrest_probe.inc
void addEstate(), estateEnd(), estateTick();  // estate_probe.inc
void addMoney(), moneyEnd(), moneyTick();  // release_money.inc
void notTrade(int64_t change);  // release_owes.inc: a booking of the test, which Economy must take neither for income nor for a purchase
void owesTick(), owesWatch(), owesStrike(int id), owesLeave(int id);  // release_owes.inc: what a run owes you when the game closes in the middle of a booking
int owesPurchase(const char* part, int64_t price, int64_t sale, int64_t wallet, int64_t bank);
int owesArrest(int64_t fee, int64_t most, int64_t wallet, int64_t bank);
void addSaves();                           // release_saves.inc
void addMoreWidgets(), moreWidgetsEnd();  // release_more_widgets.inc
extern bool g_doWidgets;
void addMinimap(), minimapEnd();  // release_minimap.inc
void addInterface(), interfaceEnd();  // release_interface.inc
bool g_doInterface = true;  // every set of displays: places, the middle, no value twice
void addRadio(), radioEnd(), radioRecover();  // release_radio.inc
void openPlace(bool unlessQuiet = false);  // release_topics.inc
void addPeds(bool handsOnly), pedsEnd();  // peds_probe.inc
void addChat(), chatEnd();  // talk_probe.inc
void addScenes(), scenesEnd();  // release_scene.inc
void addEsc(), escEnd(), escWorkerStop();  // esc_probe.inc
void addLaunchLook(), launchEnd(), launchRecover();  // release_launch.inc
void addScreens(), screensEnd();  // release_screens.inc
bool press(const std::string& key, int to);  // release_rows.inc: a row of the menu, as the player would; putBack: as they had it
void putBack(const std::string& key);
bool g_doScreens = true;    // the five looks of the screens of the mods, and what closes them
bool g_doLaunch = true;     // the launch screen's pages, drawn over the game: a picture of each
void addSetup();            // release_setup.inc
bool g_doSetup = true;      // the setup's two pages about the interface, played, and what stands in the game afterwards
bool custodyLoose();  // a death or an arrest is part of the test just now
extern bool g_modsRest;
bool g_doMods = true;
std::set<std::string> g_onlyMods;  // release_auto.inc: folders or parts, empty: every mod
enum Verdict { PASS, FAIL, LOOK, SKIP };
const char* const kVerdict[] = {"PASS", "FAIL", "LOOK", "SKIP"};  // LOOK: only an eye can say, a picture was taken
struct Result { int verdict; std::string name, detail; };
struct Step { std::string say; ULONGLONG most = 0; std::function<bool(ULONGLONG ms)> run; };  // true: done; called with 0 first

bool g_doStudios = true, g_doGun = false, g_doPictures = true, g_doPanels = true, g_doPhone = true, g_doCity = false, g_doStreets = true, g_doMinimap = true, g_doMarkers = true, g_doBackroom = true, g_doRides = true, g_doTour = true, g_doProbe = true, g_doIsland = true, g_doProps = true, g_doArrest = false, g_watch = false, g_doNew = true, g_onlyMirror = false, g_onlyWide = false;
bool g_rowsOn[6] = {true, true, true, true, true, true};
bool g_doInspector = true;  // with the studios; by itself through the file of release_auto.inc
bool g_doMap = true;        // the names on the world map
bool g_doFalls = false;     // gravity and vehicle weight alone, by the word "gravity" in the file; the rows of the world have both anyway
bool g_doBridge = true;     // the game's own menu from ours: idle camera, settings, map page
bool g_idleFree = false;    // the idle camera is being measured, or a row about it: keepAwake stands aside
bool g_doEsc = true;        // the page over the pause menu, and what the loading page did at the start
bool g_doRescue = false;    // the ambulance and the fire engine of City services; costs $220
bool g_doPickup = false;    // the patrol car of City services fetches somebody
bool g_doOwnArrest = false; // you give yourself up, and the patrol car of City services takes you to the station
bool g_doMoney = true;      // a dollar, a hundred on the account and an apple, each there and back
bool g_doRadio = true;      // your own radio: two tones nobody hears, its rows and its widget
bool g_doHomes = true;      // a real door opened and locked, a home viewed, bought and sold; the money goes back
bool g_doTalk = true;       // Better Life > Conversations: a talk with somebody of the street, what people can do, the police on the phone
bool g_doScenes = true;     // what is shown when: every situation the test can bring about, with a picture
bool g_doPeds = true;       // raised hands, a fight, running: every way to tell a person, one after the other
bool g_doHands = false;     // the raised hands of it alone
bool g_doCustody = true;    // Better Life > Prison: station, yard, bail, a death in custody
bool g_arrestOnce = false;  // the word "arrest" in the file of release_auto.inc: this one run only
int g_rows = 63;  // bits of g_rowsOn, set at START
bool g_all = false;  // this run does everything, whatever the switches say
bool g_on = false, g_rebuild = true, g_quiet = false, g_fresh = true;
std::deque<Step> g_steps;
std::vector<Result> g_results;
size_t g_total = 0;
int g_phase = 0;  // for the running step's own use, 0 when it begins
ULONGLONG g_since = 0, g_began = 0, g_stopHeld = 0;

// What is put back at the end, however the run ends.
struct Home { bool set = false; Vector3 at{}, undo{}; float heading = 0.f; bool god = false, never = false, spawn = false, undoValid = false, open = false, live = false; int panel = 0; Ped who{}; Vector3 start{}; float startHeading = 0.f; bool ground = false; int health = 0; bool everyone = false; } g_home;  // at: where the test happens, start: where you were
Vehicle g_car{};
std::vector<Object> g_props;
int g_design[8] = {}, g_designMore[std::size(vhgs::g_designMore)] = {};
bool g_designKept = false;

// The page renderer (tests) runs the whole test in a minute: VINCO_RT_SPEED=<factor> makes this file's clock run faster.
int rehearsal() {
    static const int speed = [] {
        wchar_t v[8] = {};
        return GetEnvironmentVariableW(L"VINCO_RT_SPEED", v, 8) ? std::clamp(_wtoi(v), 0, 50) : 0;
    }();
    return speed;
}
// For the rehearsal only, so that the ways back can be tried without the game: VINCO_RT_STOP=<text> ends the run as Backspace does when
// the step whose name holds that text is about to begin, VINCO_RT_THROW=<text> lets that step throw, VINCO_RT_MANY=<MB> is from where
// on the pictures of all runs count as many (2 GB in the game). Not read in the game (rehearsal() is 0 there).
struct RehearsalAsks { std::string stopAt, throwIn; int manyMb = 0; };
const RehearsalAsks& rehearsalAsks() {
    static const RehearsalAsks asks = [] {
        RehearsalAsks a;
        if (!rehearsal()) return a;
        char v[64] = {};
        if (GetEnvironmentVariableA("VINCO_RT_STOP", v, sizeof v)) a.stopAt = v;
        if (GetEnvironmentVariableA("VINCO_RT_THROW", v, sizeof v)) a.throwIn = v;
        if (GetEnvironmentVariableA("VINCO_RT_MANY", v, sizeof v)) a.manyMb = std::clamp(atoi(v), 0, 1 << 20);
        return a;
    }();
    return asks;
}
ULONGLONG clockNow() {
    static const ULONGLONG from = GetTickCount64();
    const ULONGLONG now = GetTickCount64();
    return rehearsal() ? from + (now - from) * static_cast<ULONGLONG>(rehearsal()) : now;
}
void line(const std::string& s) { logLine(("release test: " + s).c_str()); }
template <class... A> std::string fmt(const char* f, A... a) {
    char b[600];
    snprintf(b, sizeof(b), f, a...);
    return b;
}
void result(int verdict, const std::string& name, const std::string& detail) {
    g_results.push_back({verdict, name, detail});
    line(std::string("RESULT ") + kVerdict[verdict] + " " + name + " - " + detail);
    g_rebuild = true;
}
// What the run spent its time on and what it did not get to, for the last lines of the log (vhrules::partOf says which part a step is).
struct PartTime { std::string name; ULONGLONG ms = 0; int steps = 0, cut = 0; };
std::vector<PartTime> g_parts;  // in the order they began
// What ends a run from outside, looked at twice a second: a mission that begins, and the game loading (a save, from the pause menu).
struct Outside { ULONGLONG at = 0, loadSeen = 0; int mission = 0, loading = 0; } g_outside;
std::string g_partNow;
// Every switch and choice the menu would write to your settings, as it stood at START: compared at the end, so that the test says itself
// whether it left the menu as it found it (2026-12-26: seven parts did not, after a stop). Asks the game nothing.
std::string g_rowsAtStart;
// The files beside the menu that rows of the test write at once (release_close.h): copied at START, compared at the end, and put back
// at the next start of the game when it closed in the middle of a run.
bool g_filesKept = false;
std::string g_closedSaid;  // what vincoStart put back, for the first tick
vhclose::Kept keptFiles() { return {dataFolder()}; }
// From vincoStart, before the launch screen or anything else reads a file. One look at the disk at a usual start.
void closedInTheMiddle() {
    const vhclose::Kept kept = keptFiles();
    std::error_code ec;
    if (kept.home.empty() || !std::filesystem::exists(kept.to(), ec)) return;
    const bool closed = kept.there();
    std::string said;
    const bool all = kept.back(&said);
    if (!closed) return;
    g_closedSaid = said;
    logLine(("VINCO: release test: the game closed in the middle of the last run. Your files beside the menu as they stood at its START: " + said + (all ? "" : ". The copies stay in VINCO_ReleaseTestKept and are tried again at the next start")).c_str());
}
void closedTell() {  // once, when you play: said to the player as well
    if (g_closedSaid.empty() || !vhgs::playing()) return;
    line("the game closed in the middle of the last run: " + std::exchange(g_closedSaid, {}));
    notify("Release test: the game closed in the last run. Your settings and lists are as they stood before it");
}
PartTime& partTime(const std::string& name) {
    for (PartTime& p : g_parts) if (p.name == name) return p;
    g_parts.push_back({name});
    return g_parts.back();
}
void add(std::string say, ULONGLONG most, std::function<bool(ULONGLONG)> run) { g_steps.push_back({std::move(say), most, std::move(run)}); }
void wait(ULONGLONG ms, std::string say = "a moment") { add(std::move(say), ms + 1000, [ms](ULONGLONG t) { return t >= ms; }); }
void once(std::string say, std::function<void()> f) { add(std::move(say), 1000, [f = std::move(f)](ULONGLONG) { f(); return true; }); }

// ---------------------------------------------------------------------------------------------------- pictures
std::filesystem::path g_folder;
int g_shotNo = 0;
std::thread g_shotThread;
std::atomic<bool> g_shotBusy{false};
std::atomic<int> g_shotBad{0}, g_shotGood{0}, g_shotWay{0};

void reapShot() { if (!g_shotBusy && g_shotThread.joinable()) g_shotThread.join(); }
struct Station { std::string name, file; };
void writeReport(const std::string& summary);
// How much a folder holds. Walked once at the end of a run, never while it runs or while none is on.
struct FolderHolds { std::uintmax_t bytes = 0; int files = 0, runs = 0; };
void addFolder(const std::filesystem::path& folder, FolderHolds& sum) {
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(folder, std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code one;
        if (!it->is_regular_file(one)) continue;
        const std::uintmax_t size = it->file_size(one);
        if (!one) sum.bytes += size, ++sum.files;
    }
}
constexpr std::uintmax_t kManyPictures = 2ull << 30;  // 2 GB in all runs together: from there on the summary says so
FolderHolds allRuns() {  // every folder release-test-* of VINCO/logs
    FolderHolds all;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(logsFolder(), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code one;
        if (it->is_directory(one) && it->path().filename().u8string().rfind("release-test-", 0) == 0) addFolder(it->path(), all), ++all.runs;
    }
    return all;
}
std::vector<Station> g_stations;
int g_shotWide = 1600;
bool snap(const std::string& name, ULONGLONG t, int& step);
// Nobody touches mouse or keyboard during the test, so after a while the game puts its idle camera on: black bars, no HUD,
// no widgets. Most pictures of the mods showed only that (2026-12-22). A small look around every five seconds keeps it away;
// if it came all the same, the ways to end it are tried one after the other and the log says which one worked.
// The names of the database are one off here: what it calls IS_CINEMATIC_IDLE_CAM_RENDERING says whether the clock stands still (since
// 2026-12-26 VINCO_IS_CLOCK_STOPPED in our table, the part "bridge" goes on asking it by the old name), and the
// idle camera is asked by the native below (read in the game file 2026-12-22; the part "bridge" compares the two in the game).
bool idleFilm() { return !vhgs::ownCamera() && (CAM::IS_CINEMATIC_FIRST_PERSON_VEHICLE_INTERIOR_CAM_RENDERING() || CAM::IS_CINEMATIC_CAM_RENDERING()) && !vhtour::g_watch.began; }
void sendMove(int dx) {
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx = dx;
    SendInput(1, &in, sizeof(INPUT));
}
void sendKey(WORD vk, bool down) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk, in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &in, sizeof(INPUT));
}
void keepAwake(ULONGLONG now, bool over = false) {
    static ULONGLONG nudged = 0, filmAt = 0, keyAt = 0;
    static int back = 0, logs = 0;
    static const char* tried = "the mouse";
    if (keyAt && (over || now - keyAt > 120)) keyAt = 0, sendKey('W', false);  // never left pressed
    if (over) g_idleFree = false, vhgame::g_idleTest = -1;  // as the row has it
    if (over || rehearsal()) { filmAt = 0, back = 0; return; }
    if (!g_idleFree) vhgame::g_idleTest = vhgame::idleCamera() >= 0 ? 1 : -1;  // held off by the game's own switch (game_bridge.inc) while the test runs
    if (!gameInFront()) return;
    if (back && now - nudged > 200) sendMove(-back), back = 0;
    if (g_idleFree) { filmAt = 0, nudged = now; return; }
    const bool held = vhgame::idleCamera() == 0, film = idleFilm();
    if (!film) {
        if (filmAt && logs++ < 30) line(fmt("the game's idle camera is gone after %.1f s, last tried: ", static_cast<double>(now - filmAt) / 1000.0) + tried);
        filmAt = 0;
        if (!back && now - nudged > 5000) nudged = now, back = 6, sendMove(back);
        // the mouse alone did not keep it away (test run of 2026-12-22, every 50 s), a look by the game's own control ended it
        if (now - nudged < 320 && !g_quiet && !held) PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), now - nudged < 160 ? 0.25f : -0.25f);
        return;
    }
    if (!filmAt) filmAt = now, tried = "the mouse";
    const ULONGLONG on = now - filmAt;
    if (!back && now - nudged > 500) nudged = now, back = 60, sendMove(back);
    if (on > 300) tried = "a look by the game's own control", PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_LOOK_LR"), (on / 250) % 2 ? 0.4f : -0.4f);
    if (on > 4000 && !g_open && !keyAt && (on / 100) % 15 == 0) tried = "a step (W)", keyAt = now, sendKey('W', true);
}
void shot(const std::string& name, std::function<bool()> when = nullptr) {
    add("picture: " + name, 13000, [name, when](ULONGLONG t) {
        if (t == 0 && when && !when()) return true;
        if (!g_phase) g_phase = 1;
        return snap(name, t, g_phase);
    });
}
bool snap(const std::string& name, ULONGLONG t, int& step) {  // STEP 1 at the beginning; true: taken
        if (step == 1 && t < 9000 && idleFilm() && gameInFront() && !rehearsal()) return false;  // keepAwake ends it first
        g_quiet = true;  // our own banner is not in the picture
        if (t < 150) return false;
        if (step == 1) {
            if (g_shotBusy) return false;  // the last one is still being written
            reapShot();
            step = 2;
            RECT r{};
            const HWND w = GetForegroundWindow();
            if (rehearsal() || !gameInFront() || !w || !GetWindowRect(w, &r)) { ++g_shotBad; line("no picture of " + name + ": the game is not in front"); }
            else {
                std::string file = fmt("%03d-", ++g_shotNo) + name;
                std::string clean;
                for (char c : file) clean += isalnum(static_cast<unsigned char>(c)) || c == '-' ? c : clean.empty() || clean.back() == '_' ? '\0' : '_';
                clean.erase(std::remove(clean.begin(), clean.end(), '\0'), clean.end());
                clean = clean.substr(0, vhfolders::kPicture - 4) + ".jpg";
                line("PICTURE " + clean + " - " + name);
                g_stations.push_back({name, clean});
                if (g_stations.size() % 20 == 0) writeReport("still running, or the game ended in the middle");  // there even after a crash
                g_shotBusy = true, vhshot::taken = false;
                g_shotThread = std::thread([r, w, path = g_folder / clean, wide = g_shotWide]() mutable {
                    // real pixels: on a scaled display the window's size comes in points, and the picture was the top left corner
                    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
                    GetWindowRect(w, &r);
                    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                    const int way = vhshot::write(r, path, wide);
                    way ? ++g_shotGood : ++g_shotBad;
                    g_shotWay = way;
                    if (SUCCEEDED(co)) CoUninitialize();
                    g_shotBusy = false;
                });
            }
        }
        if (t < 380 || (g_shotBusy && !vhshot::taken && t < 3000)) return false;  // on a screen in HDR it takes a third of a second to ask for
        g_quiet = false;
        return true;
}
std::string html(const std::string& s) {
    std::string o;
    for (char c : s) o += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : std::string(1, c);
    return o;
}
// report.html beside the pictures: the verdicts, then every station with its picture.
void writeReport(const std::string& summary) {
    std::error_code ec;
    if (g_folder.empty() || !std::filesystem::exists(g_folder, ec)) return;
    static const char* const kColour[] = {"#3fb950", "#f85149", "#d29922", "#8b949e"};
    std::string s = "<!doctype html><meta charset=utf-8><title>VINCO release test</title><style>body{background:#0e1118;color:#e6e9ef;font:15px/1.5 Segoe UI,sans-serif;"
                    "max-width:1200px;margin:24px auto;padding:0 16px}td{padding:3px 10px;border-top:1px solid #252b36;vertical-align:top}b{white-space:nowrap}"
                    "figure{display:inline-block;width:370px;margin:8px 6px;vertical-align:top}img{width:100%}figcaption{font-size:13px}</style><h1>Release test</h1><p>" + html(summary) + "</p><table>";
    for (int v : {static_cast<int>(FAIL), static_cast<int>(LOOK), static_cast<int>(PASS), static_cast<int>(SKIP)})
        for (const Result& r : g_results)
            if (r.verdict == v) s += std::string("<tr><td><b style=color:") + kColour[v] + ">" + kVerdict[v] + "</b><td>" + html(r.name) + "<td>" + html(r.detail);
    s += "</table><h2>Parts</h2><table>";
    for (const PartTime& t : g_parts)
        if (t.ms >= 1000 || t.cut) s += "<tr><td>" + html(t.name) + fmt("<td>%.0f s<td>%d steps", static_cast<double>(t.ms) / 1000.0, t.steps) + (t.cut ? fmt("<td>%d cut off", t.cut) : std::string("<td>"));
    s += "</table><h2>Stations</h2>";
    for (const Station& p : g_stations) s += "<figure><a href=\"" + p.file + "\"><img loading=lazy src=\"" + p.file + "\"></a><figcaption>" + html(p.name) + "</figcaption></figure>";
    writeFileAtomic(g_folder / L"report.html", s);
}

// ---------------------------------------------------------------------------------------------------- reading a place
std::string tally(const std::map<std::string, int>& m, size_t most = 24) {
    std::vector<std::pair<int, std::string>> v;
    for (const auto& x : m) v.push_back({x.second, x.first});
    std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::string s;
    for (size_t i = 0; i < v.size() && i < most; ++i) s += (i ? ", " : "") + std::to_string(v[i].first) + "x " + v[i].second;
    if (v.size() > most) s += ", and " + std::to_string(v.size() - most) + " more kinds";
    return s.empty() ? "none" : s;
}
std::string propName(uint64_t key) {
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%016llX", static_cast<unsigned long long>(key));
    for (const auto& r : g_objectRecords) if (_stricmp(r.model_hash.c_str(), hex) == 0) return displayName(r);
    return hex;
}
struct Hit { bool any = false; float dist = 0.f; Entity what{}; };
Hit ray(Vector3 from, Vector3 to) {
    const vinco::viewing::Hit hit = vinco::viewing::ray(from, to, me());
    return {hit.any, hit.any ? hit.distance : 0.f, hit.any ? hit.thing : Entity{}};
}
std::string interiorText(int id) {
    if (!id || !INTERIOR::IS_VALID_INTERIOR(id)) return "none";
    alignas(16) Vector3 pos;
    alignas(16) uint64_t nameHash = 0;
    INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(&pos), reinterpret_cast<Any>(&nameHash));
    const uint32_t h = static_cast<uint32_t>(nameHash);
    const int row = interiorTableRow(h);
    std::string s = fmt("id %d hash %08X at %.1f %.1f %.1f %s", id, h, pos.x, pos.y, pos.z, INTERIOR::IS_INTERIOR_READY(id) ? "ready" : "not ready");
    if (row < 0) return s + ", not in our table";
    const auto& in = vhinterior::kInteriors[row];
    s += std::string(", ") + in.name + (in.display[0] ? std::string(" (") + in.display + ")" : "") + ", sets:";
    for (int k = 0; k < in.count; ++k) {
        const auto& set = vhinterior::kEntitySets[in.first + k];
        s += " " + interiorSetName(set) + (INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(id, static_cast<int>(set.hash)) ? "=ON" : "=off");
    }
    return s;
}
void readPlace(const std::string& where) {
    const Ped p = me();
    if (!p.valid()) return;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    // people, by what they are to the police
    std::map<std::string, int> folk, cars, things;
    int cops = 0, fighting = 0;
    float nearest = 999.f;
    const auto people = peopleNearby(120.f, 64, 8);
    for (const Ped& q : people) {
        const bool cop = policePed(q);
        cops += cop;
        fighting += PED::IS_PED_IN_COMBAT(q, p) != FALSE;
        ++folk[personName(q) + (cop ? " [police]" : "")];
        nearest = std::min(nearest, distanceBetween(ENTITY::GET_ENTITY_COORDS(q, FALSE), at));
    }
    line(where + ": people within 120 m: " + std::to_string(people.size()) + ", police " + std::to_string(cops) + ", fighting you " + std::to_string(fighting) +
         fmt(", nearest %.0f m: ", nearest) + tally(folk));
    std::vector<Entity> raw, seen;
    nearbyListOf(p, raw, false);
    for (size_t i = 0; i < people.size() && i < 3; ++i) nearbyListOf(people[i], raw, false);
    for (const Entity& e : raw) {
        if (!e.valid() || std::find(seen.begin(), seen.end(), e) != seen.end() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
        seen.push_back(e);
        ++cars[vehicleModelName(ENTITY::GET_ENTITY_MODEL(e))];
    }
    line(where + ": vehicles near: " + tally(cars));
    // free room and props: rays round you, level and slightly down
    seen.clear();
    std::string room;
    for (int i = 0; i < 48; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / 48.f, reach = 60.f;
        for (const float drop : {0.f, -3.f, -9.f}) {
            const Hit h = ray(vec(at.x, at.y, at.z + 0.6f), vec(at.x + std::cos(a) * reach, at.y + std::sin(a) * reach, at.z + 0.6f + drop));
            if (drop == 0.f && i % 4 == 0) room += h.any ? fmt(" %.0f", h.dist) : std::string(" 60+");
            if (!h.any || !h.what.valid() || h.what == p || std::find(seen.begin(), seen.end(), h.what) != seen.end()) continue;
            seen.push_back(h.what);
            if (ENTITY::DOES_ENTITY_EXIST(h.what) && ENTITY::IS_ENTITY_AN_OBJECT(h.what)) ++things[propName(ENTITY::GET_ENTITY_MODEL(h.what))];
        }
    }
    line(where + ": free room at chest height in 12 directions from east, counter-clockwise, metres:" + room);
    line(where + ": props the rays hit: " + tally(things));
    // interiors: here, and in a grid round you at your height and one floor up
    const int here = INTERIOR::GET_INTERIOR_FROM_ENTITY(p);
    line(where + ": interior you are in: " + interiorText(here) + fmt(", room key %08X", static_cast<uint32_t>(INTERIOR::GET_ROOM_KEY_FROM_ENTITY(p))));
    std::map<int, Vector3> round;
    for (int x = -8; x <= 8; ++x)
        for (int y = -8; y <= 8; ++y)
            for (const float up : {0.f, 4.f}) {
                const Vector3 q = vec(at.x + static_cast<float>(x) * 12.f, at.y + static_cast<float>(y) * 12.f, at.z + up);
                if (const int id = INTERIOR::GET_INTERIOR_AT_COORDS(q); id && !round.count(id) && round.size() < 24) round[id] = q;
            }
    line(where + ": " + std::to_string(round.size()) + " interiors found in a 12 m grid within 96 m");
    for (const auto& r : round) line(where + fmt(":   found at %.1f %.1f %.1f: ", r.second.x, r.second.y, r.second.z) + interiorText(r.first));
    line(where + ": " + readEntityPools());
}

// ---------------------------------------------------------------------------------------------------- the tour
struct Stop { const char* name; float x, y, z; bool exact; };  // exact: that height, not the topmost ground (inside, under a roof)
constexpr Stop kStops[] = {
    {"Crude Islands", -9389.f, 2480.f, 0.f, false},
    {"Crude Islands marker", -8389.9f, 2292.5f, 0.f, false},
};
float g_z0 = 0.f;

// The place for a test car: seven metres along the free way of the test ground, while you are there.
struct QuietSpot { bool set = false; Vector3 at{}; float turn = 0.f; };
QuietSpot g_quietSpot;  // where quietPlace() has put you: 551 and 552 went there, were 40 m from the ground of the round, and never asked for a car
bool groundForCar(Vector3* at, float* turn) {
    const Vector3 here = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const bool home = g_home.set && g_home.ground && distanceBetween(here, g_home.at) <= 40.f;
    if (!home && !(g_quietSpot.set && distanceBetween(here, g_quietSpot.at) <= 40.f)) return false;
    const Vector3 from = home ? g_home.at : g_quietSpot.at;
    *turn = home ? g_home.heading : g_quietSpot.turn;
    *at = vec(from.x - std::sin(*turn) * 7.f, from.y + std::cos(*turn) * 7.f, from.z);
    return true;
}
void setGod(bool on) {
    vinco::Guards g = guardsNow();
    g.god = on;
    setGuards(g);
}
bool g_held = false;  // you are held somewhere on the way
void holdAt(Vector3 at) {
    const Ped p = me();
    g_held = true;
    ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    STREAMING::REQUEST_COLLISION_AT_COORD(at);
    placeAt(p, at);
}
void letGo() {
    const Ped p = me();
    if (!p.valid()) return;
    g_held = false;
    const MenuGuards yours;
    yours.still(p, yours.wantsStill(p));
    ENTITY::SET_ENTITY_VELOCITY(p, vec(0.f, 0.f, 0.f));
}
void goExact(const std::string& name, Vector3 at, ULONGLONG most) {
    add("on the way: " + name, most + 1000, [at, most](ULONGLONG t) {
        holdAt(at);
        if (t < 2500 || (t < most && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        return true;
    });
}
void addStop(const Stop& s) {
    const std::string name = s.name;
    if (s.exact) goExact(name, vec(s.x, s.y, s.z + 1.f), 12000);
    else add("on the way: " + name, 16000, [s](ULONGLONG t) {
        if (t == 0) beginTeleport(vec(s.x, s.y, 0.f), s.name);
        return t > 0 && g_tp.phase == 0;
    });
    add(name + ": does the ground carry you?", 6000, [name](ULONGLONG t) {
        const Ped p = me();
        if (t == 0) g_z0 = ENTITY::GET_ENTITY_COORDS(p, FALSE).z;
        if (t < 3000) return false;
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        const bool air = ENTITY::IS_ENTITY_IN_AIR(p) != FALSE, wet = ENTITY::IS_ENTITY_IN_WATER(p) != FALSE;
        const bool firm = std::fabs(at.z - g_z0) < 1.6f && !air && !wet;
        float top = 0.f;
        const bool ground = groundZ(at, &top);
        result(firm ? PASS : FAIL, name + ": ground", fmt("at %.1f %.1f %.1f, moved %.1f m in 3 s%s%s, collision %s, topmost ground %s", at.x, at.y, at.z, at.z - g_z0,
               air ? ", falling" : "", wet ? ", in the water" : "", ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p) ? "loaded" : "not loaded",
               ground ? fmt("%.1f", top).c_str() : "not found"));
        if (air) holdAt(vec(at.x, at.y, g_z0));  // no fall while the place is read
        return true;
    });
    once(name + ": reading the place", [name] { readPlace(name); });
    shot(name);
    add(name + ": who comes?", 9000, [name](ULONGLONG t) {
        if (t < 7000) return false;
        const Ped p = me();
        int cops = 0, fighting = 0;
        const auto people = peopleNearby(120.f, 64, 8);
        for (const Ped& q : people) cops += policePed(q), fighting += PED::IS_PED_IN_COMBAT(q, p) != FALSE;
        const int stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
        line(name + fmt(": after 10 s: people %d, police %d, fighting you %d, wanted level %d", static_cast<int>(people.size()), cops, fighting, stars));
        if (stars > 0) dropStars();
        letGo();
        return true;
    });
}

void addPrisons() {  // prison_tour.inc: 11 places and up to 20 spots in their rooms
    add("the prisons of Hamlet and Leonida", 480000, [](ULONGLONG t) {
        if (t == 0) {
            vhtour::startTour();
            if (vhtour::g_tour.phase == vhtour::OFF) { result(SKIP, "Prison tour", "it did not start, see the note on the screen"); return true; }
        }
        if (vhtour::g_tour.phase != vhtour::OFF || g_tp.phase != 0) return false;
        const auto& r = vhtour::g_tour;
        result(r.visited == static_cast<int>(r.list.size()) ? PASS : FAIL, "Prison tour", fmt("%d of %d places, %d readings inside a room, %d with a solid floor", r.visited, static_cast<int>(r.list.size()), r.rooms, r.solid));
        return true;
    });
}

// The island: the ground's height every 20 m. The game only knows the ground near you, so you are moved along with it.
constexpr int kGridX = 21, kGridY = 43;
constexpr float kIslandX = -9389.f, kIslandY = 2480.f, kGridStep = 20.f;
float g_height[kGridY][kGridX];
bool g_wet[kGridY][kGridX];
Vector3 g_flat{};
bool g_flatOk = false;
float gridX(int c) { return kIslandX + static_cast<float>(c - kGridX / 2) * kGridStep; }
float gridY(int r) { return kIslandY + static_cast<float>(r - kGridY / 2) * kGridStep; }
void islandReport() {
    int found = 0, wet = 0;
    float low = 9999.f, high = -9999.f, best = 9999.f;
    for (int r = kGridY - 1; r >= 0; --r) {  // north first, as on the map
        std::string s = fmt("island heights y %.0f, x from %.0f in 20 m steps:", gridY(r), gridX(0));
        for (int c = 0; c < kGridX; ++c) {
            const float h = g_height[r][c];
            if (!std::isfinite(h)) { s += " --"; continue; }
            ++found, wet += g_wet[r][c];
            s += fmt(" %.1f%s", h, g_wet[r][c] ? "w" : "");
            if (!g_wet[r][c]) low = std::min(low, h), high = std::max(high, h);
        }
        line(s);
    }
    // the flattest dry 80 x 80 m
    for (int r = 0; r + 4 < kGridY; ++r)
        for (int c = 0; c + 4 < kGridX; ++c) {
            float lo = 9999.f, hi = -9999.f;
            bool ok = true;
            for (int i = 0; i < 25 && ok; ++i) {
                const float h = g_height[r + i / 5][c + i % 5];
                ok = std::isfinite(h) && !g_wet[r + i / 5][c + i % 5];
                lo = std::min(lo, h), hi = std::max(hi, h);
            }
            if (ok && hi - lo < best) best = hi - lo, g_flat = vec(gridX(c + 2), gridY(r + 2), g_height[r + 2][c + 2]), g_flatOk = true;
        }
    const int all = kGridX * kGridY;
    result(found > all / 2 ? PASS : FAIL, "Island: heights", fmt("%d of %d points, %d under water, dry land %.1f to %.1f m; ", found, all, wet, low, high) +
           (g_flatOk ? fmt("flattest 80 x 80 m round %.0f %.0f at %.1f m, %.1f m difference", g_flat.x, g_flat.y, g_flat.z, best) : std::string("no dry 80 x 80 m found")));
}
void addIsland() {
    once("the island's heights", [] {
        for (auto& r : g_height) for (float& h : r) h = NAN;
        memset(g_wet, 0, sizeof(g_wet));
        g_flatOk = false;
    });
    for (int j = -3; j <= 3; ++j)
        for (int i = -1; i <= 1; ++i) {
            const float x = kIslandX + static_cast<float>(j % 2 ? -i : i) * 140.f, y = kIslandY + static_cast<float>(j) * 130.f;
            add(fmt("the island's heights, spot %d of 21", (j + 3) * 3 + i + 2), 5000, [x, y](ULONGLONG t) {
                holdAt(vec(x, y, 60.f));
                STREAMING::REQUEST_COLLISION_AT_COORD(vec(x, y, 10.f));
                if (t < 1200 || (t < 3500 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
                for (int r = 0; r < kGridY; ++r)
                    for (int c = 0; c < kGridX; ++c) {
                        const float px = gridX(c), py = gridY(r);
                        if (std::isfinite(g_height[r][c]) || std::fabs(px - x) > 90.f || std::fabs(py - y) > 85.f) continue;
                        float z = 0.f, water = 0.f;
                        if (!groundZ(vec(px, py, 0.f), &z)) continue;
                        g_height[r][c] = z;
                        g_wet[r][c] = waterAbove(px, py, z, &water);
                    }
                return true;
            });
        }
    once("the island's heights: adding up", islandReport);
    if (!g_doProps) return;
    // how many props the game carries: one small model, four a frame, until 300 stand or five in a row are refused
    add("props: going to a flat place", 16000, [](ULONGLONG t) {
        if (t == 0) {
            const Vector3 at = g_flatOk ? g_flat : vec(kIslandX, kIslandY, 5.f);
            beginTeleport(vec(at.x, at.y, 0.f), "the flat place");
            line("props: before: " + readEntityPools());
        }
        return t > 0 && g_tp.phase == 0;
    });
    static int refused = 0, frames = 0;
    static uint64_t model = 0;
    add("props: how many does the game carry?", 45000, [](ULONGLONG t) {
        if (t == 0) {
            refused = frames = 0;
            model = 0;
            for (const char* want : {"cone", "crate", "box", "chair"})
                for (const auto& r : g_objectRecords) {
                    if (model) break;
                    std::string n = displayName(r);
                    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (n.find(want) != std::string::npos) model = std::strtoull(r.model_hash.c_str(), nullptr, 16);
                }
            if (!model) { result(SKIP, "Props: how many", "no small prop is in the library"); return true; }
            line("props: model " + propName(model));
        }
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        ++frames;
        for (int i = 0; i < 4 && g_props.size() < 300 && refused < 5; ++i) {
            const int n = static_cast<int>(g_props.size()) + refused;
            Object o{};
            if (spawnObject(model, vec(at.x + 4.f + static_cast<float>(n % 20) * 1.5f, at.y + static_cast<float>(n / 20) * 1.5f - 11.f, at.z), &o) && o.valid()) {
                ENTITY::FREEZE_ENTITY_POSITION(o, TRUE);
                g_props.push_back(o);
                refused = 0;
            } else ++refused;
        }
        return g_props.size() >= 300 || refused >= 5;
    });
    wait(3000, "props: do they stay?");
    shot("props");
    once("props: counting", [] {
        if (!model) return;
        size_t there = 0;
        for (const Object& o : g_props) there += ENTITY::DOES_ENTITY_EXIST(o) != FALSE;
        result(there == g_props.size() && there >= 300 ? PASS : LOOK, "Props: how many",
               fmt("%zu made, %zu still there after 3 s, last refused in a row %d; ", g_props.size(), there, refused) + readEntityPools());
    });
}
// A car of the test that had been deleted was back seconds later (2026-12-22, in every run): one of the same model stood at the
// place of the old one, sometimes in other colours, blocked cab and patrol car for the rest of the run and pushed people of the
// next scene aside. The handle was right and the deletion worked, and the test makes one car only; what brings the other one is
// not known, so the log says what it is. Until then: the game is told that the car is not yours any more, and for three minutes
// the test looks round that place and takes away what was not there before. Cars of the street, of mods and of the test stay.
struct GoneCar { uint64_t key = 0; Vector3 at{}; ULONGLONG when = 0; std::vector<Entity> known; int back = 0; };
std::vector<GoneCar> g_goneCars;
int g_carsGone = 0, g_carsBack = 0, g_carsLeft = 0;
bool carOfOurs(const Entity& e);  // below, after all the parts of the test
void carGoes(const Vehicle& v) {
    GoneCar g;
    g.key = ENTITY::GET_ENTITY_MODEL(v), g.at = ENTITY::GET_ENTITY_COORDS(v, FALSE), g.when = clockNow();
    std::vector<Entity> cars;
    g_luaGame.nearbyVehicles(60.f, 64, &cars);
    for (const Entity& e : cars) if (!(e == v) && ENTITY::GET_ENTITY_MODEL(e) == g.key) g.known.push_back(e);
    VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(v, FALSE);
    PED::RESET_PED_LAST_VEHICLE(me());
    ++g_carsGone;
    if (g_goneCars.size() >= 24) g_goneCars.erase(g_goneCars.begin());
    g_goneCars.push_back(std::move(g));
}
void carsBackTick() {
    static ULONGLONG next = 0;
    const ULONGLONG now = clockNow();
    if (g_goneCars.empty() || now < next) return;
    next = now + 1500;
    g_goneCars.erase(std::remove_if(g_goneCars.begin(), g_goneCars.end(), [now](const GoneCar& g) { return now - g.when > 180000; }), g_goneCars.end());
    if (g_goneCars.empty() || !me().valid()) return;
    if (const Vehicle mine = myVehicle(); mine.valid() && !carOfOurs(mine))  // what you sat in yourself is yours, also after you got out
        for (GoneCar& g : g_goneCars) if (std::find(g.known.begin(), g.known.end(), mine) == g.known.end()) g.known.push_back(mine);
    std::vector<Entity> cars;
    g_luaGame.nearbyVehicles(60.f, 64, &cars);
    for (const Entity& e : cars) {
        if (!ENTITY::DOES_ENTITY_EXIST(e) || e == myVehicle() || carOfOurs(e) || modOwns(e)) continue;
        const uint64_t key = ENTITY::GET_ENTITY_MODEL(e);
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        for (GoneCar& g : g_goneCars) {
            if (g.key != key || distanceBetween(g.at, at) > 25.f || std::find(g.known.begin(), g.known.end(), e) != g.known.end()) continue;
            if (!VEHICLE::IS_VEHICLE_SEAT_FREE(e, -1)) { g.known.push_back(e); break; }  // somebody drives it: a car of the street
            line(fmt("test cars: one of the same model is there %.1f s after the deletion, %.1f m from that place: your last car %d, a script's %d, population type %d, stolen %d, time no. %d; deleted",
                     static_cast<double>(now - g.when) / 1000.0, distanceBetween(g.at, at), PLAYER::GET_PLAYERS_LAST_VEHICLE() == e, ENTITY::IS_ENTITY_A_MISSION_ENTITY(e) != FALSE,
                     static_cast<int>(ENTITY::GET_ENTITY_POPULATION_TYPE(e)), VEHICLE::IS_VEHICLE_STOLEN(e) != FALSE, g.back + 1));
            VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(e, FALSE);
            removeEntity(e);
            ++g.back, ++g_carsBack;
            if (ENTITY::DOES_ENTITY_EXIST(e)) ++g_carsLeft, g.known.push_back(e), line("test cars: it cannot be deleted");
            break;
        }
    }
}
// Something the test put into the world goes for good, and E is empty afterwards, whatever came of it.
void clearAway(Entity& e) {
    const Entity what = std::exchange(e, Entity{});
    if (!what.valid() || !ENTITY::DOES_ENTITY_EXIST(what)) return;
    if (ENTITY::IS_ENTITY_A_VEHICLE(what)) carGoes(what);  // so that it is known when the game brings it back
    if (!removeEntity(what)) line("clearing away: the game keeps one of the test's things");
}
void clearProps() {
    for (Object& o : g_props) clearAway(o);
    g_props.clear();
}

// ---------------------------------------------------------------------------------------------------- the studios
bool framed(std::string* text) {  // are your head and feet on the screen, in the part that is free?
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const auto head = vhgs::screenPlace(vec(c.x, c.y, c.z + 0.75f)), feet = vhgs::screenPlace(vec(c.x, c.y, c.z - 0.95f));
    *text = fmt("head %s %.2f %.2f, feet %s %.2f %.2f", head ? "at" : "off screen", head.x, head.y, feet ? "at" : "off screen", feet.x, feet.y);
    return head && feet && head.x > 0.2f && head.x < 0.75f && head.y < feet.y;
}
void closeStudios() {
    if (cstudio::g_open) cstudio::close();
    if (wpstudio::g_open) wpstudio::close(), wpstudio::camStop();
    if (vstudio::g_open) vstudio::close();
}
void camera(const std::string& name, const bool* on) {
    add(name + ": camera", 5000, [name, on](ULONGLONG t) {
        if (!*on && t < 4000) return false;
        result(*on ? PASS : FAIL, name + ": camera", *on ? fmt("running after %.1f s", static_cast<double>(t) / 1000.0) : std::string("did not start in 4 s (the studio's own line says why)"));
        return true;
    });
    wait(1200, "the camera glides");
}
float g_fat = 0.f;
int g_bodyWas[cstudio::kBodyRows] = {};
uint32_t g_piece = 0;
size_t g_clothesWere = 0;
void addCharacter() {
    add("character editor: you stand still", 15000, [](ULONGLONG t) {  // after a fall you lie there for a while: a wardrobe with somebody on his knees
        static ULONGLONG since = 0;
        if (t == 0) since = 0;
        const Ped p = me();
        const bool lies = !p.valid() || PED::IS_PED_RAGDOLL(p) || TASK::IS_PED_GETTING_UP(p) || PED::IS_PED_FALLING(p) || ENTITY::GET_ENTITY_SPEED(p) > 0.3f;
        if (lies) since = t;
        if (t < since + 2500 && t < 14000) return false;
        if (since || lies) line(fmt("character editor: you stood still after %.1f s", static_cast<double>(since) / 1000.0) + (lies ? ", NOT really" : ""));
        return true;
    });
    once("character editor", [] {
        setMenuOpen(true);
        g_home.live = cstudio::g_live;
        cstudio::open(cstudio::T_BODY);
        cstudio::g_live = true;
        cstudio::setView(cstudio::V_WHOLE);
        for (int i = 0; i < cstudio::kBodyRows; ++i) g_bodyWas[i] = cstudio::body(i);
    });
    camera("Character editor", &cstudio::g_camOn);
    once("character editor: are you in the picture?", [] {
        std::string s;
        const bool ok = framed(&s);
        result(ok ? PASS : LOOK, "Character editor: framing", s);
    });
    shot("character-body-own");
    add("character editor: a heavier body", 6000, [](ULONGLONG t) {
        if (t == 0) cstudio::readBody(), g_fat = cstudio::g_read.all[0], cstudio::setBody(0, 6);
        if (t < 3000) return false;
        cstudio::readBody();
        const float now = cstudio::g_read.all[0];
        result(!cstudio::g_read.ok ? SKIP : now > g_fat + 0.02f ? PASS : FAIL, "Character editor: body fat", cstudio::g_read.ok ? fmt("%.3f before, %.3f with the highest step", g_fat, now) : std::string("the body cannot be read here"));
        return true;
    });
    shot("character-body-fat");
    add("character editor: your own body again", 6000, [](ULONGLONG t) {
        if (t == 0) for (int i = 0; i < cstudio::kBodyRows; ++i) cstudio::setBody(i, g_bodyWas[i]);
        if (t < 3000) return false;
        cstudio::readBody();
        const float now = cstudio::g_read.all[0];
        result(!cstudio::g_read.ok ? SKIP : std::fabs(now - g_fat) < 0.03f ? PASS : FAIL, "Character editor: body back", fmt("%.3f before, %.3f now", g_fat, now));
        return true;
    });
    once("character editor: looks", [] { cstudio::setTab(cstudio::T_LOOKS); cstudio::setView(cstudio::V_FOLLOW); });
    wait(1500);
    shot("character-looks-head");
    once("wardrobe", [] { cstudio::setTab(cstudio::T_WARDROBE); });
    wait(2500, "wardrobe: reading what is on");
    shot("wardrobe");
    add("wardrobe: trying a piece on", 12000, [](ULONGLONG t) {
        if (t == 0) {
            g_piece = 0;
            g_clothesWere = wstudio::g_on.size();
            for (size_t i = 0; i < wstudio::g_items.size() && !g_piece; ++i) {
                const uint32_t item = ::g_clothes[static_cast<size_t>(wstudio::g_items[i])].hash;
                if (item && !wstudio::isOn(item)) g_piece = item, wstudio::tryOn(static_cast<int>(i));
            }
            if (!g_piece) { result(SKIP, "Wardrobe: try on", "no piece in the open list that is not on already"); return true; }
        }
        if (t < 2500 || ((vhuni::g_job.kind || wstudio::g_pending.kind) && t < 10000)) return false;
        wstudio::refreshWorn();
        result(wstudio::isOn(g_piece) ? PASS : FAIL, "Wardrobe: try on", wstudio::g_status);
        return true;
    });
    shot("wardrobe-tried-on");
    add("wardrobe: your own clothes again", 16000, [](ULONGLONG t) {
        if (!g_piece) return true;
        if (t == 0) cstudio::everythingBack();
        if (t < 4000 || ((vhuni::g_job.kind || cstudio::g_undo.on) && t < 14000)) return false;
        wstudio::refreshWorn();
        const bool off = !wstudio::isOn(g_piece);
        result(off && wstudio::g_on.size() == g_clothesWere ? PASS : off ? LOOK : FAIL, "Wardrobe: back to own", fmt("%zu pieces before, %zu now, the tried piece is %s", g_clothesWere, wstudio::g_on.size(), off ? "off" : "still on"));
        return true;
    });
    shot("wardrobe-own-again");
    once("character editor: closing", [] { closeStudios(); cstudio::g_live = g_home.live; });
    wait(600);
}
#define VH_IN " \xE2\x80\xBA "  // between a tab and its row, as release_rows.inc has it
void addInspector() {
    static const char* const kinds[] = {"people", "animals"};
    for (int kind : {static_cast<int>(istudio::PEOPLE), static_cast<int>(istudio::ANIMALS), static_cast<int>(istudio::PROPS)}) {
        const std::string name = std::string("Inspector ") + (kind == istudio::PEOPLE ? kinds[0] : kind == istudio::ANIMALS ? kinds[1] : "props");
        once(name, [kind] {
            setMenuOpen(true);
            if (kind == istudio::PEOPLE) {  // the first one through the menu's own row, which opens the studio on people
                const std::string row = "Discovery" VH_IN "Open the model inspector";
                const bool pressed = rowPressed(row);
                rowResult(!pressed ? SKIP : vstudio::g_open && istudio::isOpen() ? PASS : FAIL, row, pressed ? std::string(vstudio::g_open && istudio::isOpen() ? "the studio and its inspector are open" : "the inspector is NOT open after the press")
                                                                                                              : std::string("not run: the row cannot be used now; opened without it"));
            }
            if (!vstudio::g_open) vstudio::open();
            vstudio::goTo(2);
            istudio::g_live = false;
            istudio::open(kind);
            istudio::g_live = true;
        });
        camera(name, &istudio::g_camOn);
        add(name + ": the model", 25000, [name](ULONGLONG t) {
            const bool there = istudio::g_ent.valid() && ENTITY::DOES_ENTITY_EXIST(istudio::g_ent);
            if (!there && !istudio::g_failedKey && t < 22000) return false;
            result(there ? PASS : LOOK, name + ": model", fmt("%s after %.1f s: ", there ? "on show" : "not on show", static_cast<double>(t) / 1000.0) + istudio::g_status);
            return true;
        });
        wait(900);
        shot(name);
        once(name + ": giving the camera back", [] { istudio::g_live = false; });
        wait(400);
    }
    for (int kind : {static_cast<int>(istudio::VEHICLES), static_cast<int>(istudio::WEAPONS)}) {
        const std::string name = kind == istudio::VEHICLES ? "Inspector vehicles" : "Inspector weapons";
        once(name, [kind] { istudio::open(kind); });
        wait(2500);
        shot(name);
    }
    once("inspector: closing", closeStudios);
    wait(600);
}
// Where the test car stands: the height of its middle over the ground (this model on its wheels: about 0.6 m), and whether
// the game says it stands on all of them.
void carGround(const char* when) {
    const Vehicle v = g_car;
    const std::string name = std::string("Vehicle workshop: the car stands on the ground ") + when;
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return result(SKIP, name, "no test car");
    const float high = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
    const bool wheels = VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v) != FALSE, air = ENTITY::IS_ENTITY_IN_AIR(v) != FALSE;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
    result(high < 1.f && !air ? PASS : FAIL, name, fmt("its middle %.2f m over it, on all wheels %s, in the air %s, at %.1f %.1f %.1f", high, wheels ? "yes" : "no", air ? "yes" : "no", at.x, at.y, at.z));
}
Vehicle g_carWas{};  // the test car after it was deleted: in the run of 2026-12-22 it was back 18 s later
void carGone(const char* when) {
    const bool there = g_carWas.valid() && ENTITY::DOES_ENTITY_EXIST(g_carWas);
    std::string text = there ? fmt("still there, visible %s, its middle %.2f m over the ground", ENTITY::IS_ENTITY_VISIBLE(g_carWas) ? "yes" : "no", ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(g_carWas, FALSE)) : std::string("gone");
    if (there) {
        Vehicle again = g_carWas;
        clearAway(again);
        text += std::string(", deleted once more: ") + (ENTITY::DOES_ENTITY_EXIST(g_carWas) ? "still there" : "gone");
    }
    result(!g_carWas.valid() ? SKIP : there ? FAIL : PASS, std::string("Vehicle workshop: the test car is gone ") + when, g_carWas.valid() ? text : std::string("there was none"));
}
void carsAway() {  // at the end of the run
    result(!g_carsGone ? SKIP : g_carsBack || g_carsLeft ? LOOK : PASS, "Test cars: nothing stays behind",
           !g_carsGone ? std::string("the run made no car") : fmt("%d deleted, %d times one of the same model was back at that place and taken away, %d were still there at once after that. The game brings a car you used back about every 30 s", g_carsGone, g_carsBack, g_carsLeft));
}
size_t g_partCount = 0;
std::unordered_set<uint32_t> g_partsWere;
void addVehicle() {
    static constexpr uint64_t kCar = 0x1E4C5B339626C217ull;
    add("vehicle workshop: a car for the test", 12000, [](ULONGLONG t) {
        const Ped p = me();
        // On a road, along it: six metres ahead there was a staircase once and the car lay on its side (2026-12-22).
        static int tries = 0;
        static ULONGLONG put = 0;
        if (t == 0) tries = 0, put = 0;
        if (t - put >= 800 && g_car.valid() && !myVehicle().valid() && tries < 5 && ENTITY::GET_ENTITY_UPRIGHT_VALUE(g_car) < 0.93f) clearAway(g_car), g_car = Vehicle{};
        if (t == 0 || (!g_car.valid() && tries < 5)) {
            static constexpr float kAhead[5][2] = {{0.f, 8.f}, {0.f, 30.f}, {30.f, 0.f}, {-30.f, 0.f}, {0.f, -30.f}};
            Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(kAhead[tries][0], kAhead[tries][1], 0.5f));
            float turn = ENTITY::GET_ENTITY_HEADING(p) + kQuarterTurn;
            alignas(16) float node[8] = {}, way[8] = {};
            if (tries == 0 && groundForCar(&at, &turn)) {}
            else if (PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(at, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) && std::isfinite(way[0]) &&
                distanceBetween(vec(node[0], node[1], node[2]), at) < 60.f)
                at = vec(node[0], node[1], node[2] + 0.5f), turn = std::fabs(way[0]) > 6.2932f ? way[0] * 0.0174532925f : way[0];  // radians: -1.08, -1.82, 0.48 on 2026-12-22
            ++tries, put = t;
            if (!spawnVehicle(kCar, at, turn, &g_car) || !g_car.valid()) { result(FAIL, "Vehicle workshop: test car", "the game gave no car (log)"); return true; }
            // The place is as high as the middle of a person: without this the car hung there for the whole visit (2026-12-22).
            VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(g_car, TRUE, 0, FALSE);
            return false;
        }
        if (t - put < 800) return false;
        if (!myVehicle().valid() && t < 8000) { if (g_car.valid()) PED::SET_PED_INTO_VEHICLE(p, g_car, -1); return false; }
        return true;
    });
    once("vehicle workshop: on the ground before", [] { carGround("on the way in"); });
    once("vehicle workshop", [] {
        setMenuOpen(true);
        vstudio::open();
        vstudio::g_live = true;
    });
    camera("Vehicle workshop", &vstudio::g_camOn);
    shot("vehicle-side");
    for (int g = 0; g < vstudio::kGroups; ++g) {
        once(std::string("vehicle workshop: ") + vstudio::kGroupName[g], [g] { vstudio::setGroup(g); });
        wait(1200);
        shot(std::string("vehicle-") + vstudio::kGroupName[g]);
    }
    add("vehicle workshop: fitting a part", 40000, [](ULONGLONG t) {
        if (!myVehicle().valid()) { result(SKIP, "Vehicle workshop: fit", "you are not in a vehicle"); return true; }
        static bool rims = false;
        // the rims cars stand on, not their sizes or finishes. One for another has to stay on, unlike the one of the next scene
        if (t == 0) rims = vstudio::openPlace(vinco::goods::joaat("rims")) || vstudio::openPlace(vinco::goods::joaat("wheels")), g_partsWere = vstudio::g_fitted;
        if (t < 1500) return false;
        if (!g_phase) {
            g_phase = 1;
            vstudio::partsOn(myVehicle(), g_partsWere);
            for (size_t i = 0; rims && i < vstudio::g_names.size(); ++i)
                if (!vstudio::isFitted(vstudio::g_names[i])) { vstudio::fitName(static_cast<int>(i)); break; }
            return false;
        }
        static ULONGLONG since = 0;
        static size_t at = 0;
        if (g_phase == 1) g_phase = 2, since = t, at = 0;
        if ((vstudio::g_try.active || vstudio::g_check.active || t - since < 2500) && t < 35000) return false;
        if (vstudio::g_visit.empty() && t < 30000) {  // the car's kit has no such part: the next rim, spread over the list
            const size_t n = rims ? vstudio::g_names.size() : 0;
            for (at += std::max<size_t>(1, n / 9); at < n; ++at)
                if (!vstudio::isFitted(vstudio::g_names[at])) { vstudio::fitName(static_cast<int>(at)), since = t; return false; }
            if (g_phase == 2) {  // none of the rims: a ride height, which most cars take, says whether fitting works at all
                g_phase = 3;
                for (const char* place : {"suspension_front", "suspension_rear"}) {
                    if (!vstudio::openPlace(vinco::goods::joaat(place))) continue;
                    for (size_t i = 0; i < vstudio::g_names.size(); ++i)
                        if (!vstudio::isFitted(vstudio::g_names[i])) { vstudio::fitName(static_cast<int>(i)), since = t; return false; }
                }
            }
        }
        if (g_phase == 3 && !vstudio::g_visit.empty()) result(LOOK, "Vehicle workshop: rims", rims ? "this car's kit took none of the nine rims that were tried" : "the workshop has no list of rims for this car");
        result(!vstudio::g_visit.empty() ? PASS : FAIL, "Vehicle workshop: fit", vstudio::g_status);
        return true;
    });
    shot("vehicle-part-fitted");
    add("vehicle workshop: taking it off again", 8000, [](ULONGLONG t) {
        if (vstudio::g_visit.empty() && t == 0) return true;
        if (t == 0) vstudio::undoAll();
        if (t < 2000) return false;
        std::unordered_set<uint32_t> now;
        const bool read = myVehicle().valid() && vstudio::partsOn(myVehicle(), now);
        size_t differ = 0;
        for (uint32_t i : now) differ += !g_partsWere.count(i);
        for (uint32_t i : g_partsWere) differ += !now.count(i);
        result(!read ? SKIP : differ ? FAIL : PASS, "Vehicle workshop: undo", read ? fmt("%zu parts, %zu differ from before", now.size(), differ) : std::string("the parts cannot be read"));
        return true;
    });
    addList("game lists: the vehicle", listVehicle, "with the vehicle");
    // seen in the game on 2026-12-22: this rim went into its place and threw all four wheels off. Now it must be put back.
    add("vehicle workshop: a rim that throws the wheels off", 14000, [](ULONGLONG t) {
        const char* const row = "Vehicle workshop: a part that throws the wheels off is put back";
        static std::unordered_set<uint32_t> was;
        static ULONGLONG done = 0;
        static std::string key;
        if (t == 0) done = 0, vstudio::openPlace(vinco::goods::joaat("wheels"));
        if (t < 900) return false;
        if (!g_phase) {
            g_phase = 1;
            if (!myVehicle().valid() || !vstudio::partsOn(myVehicle(), was)) return result(SKIP, row, "the parts of the car cannot be read"), true;
            for (size_t i = 0; i < vstudio::g_names.size(); ++i)
                if (const auto& items = vstudio::g_names[i].items; std::find(items.begin(), items.end(), 0x7AA9E314u) != items.end())
                    return key = vstudio::keyOf(vstudio::g_names[i]), vstudio::fitName(static_cast<int>(i)), false;
            return result(SKIP, row, "Wheel 38 is not in the list of this car"), true;
        }
        if ((vstudio::g_try.active || vstudio::g_check.active) && t < 11000) return false;
        if (!done) done = t;
        if (t - done < 800) return false;
        std::unordered_set<uint32_t> now;
        vstudio::partsOn(myVehicle(), now);
        size_t gone = 0;
        for (const uint32_t i : was) gone += !now.count(i);
        const bool refused = vstudio::g_refused.count(key) != 0;
        result(!gone && refused && vstudio::g_visit.empty() ? PASS : FAIL, row, fmt("%zu parts before, %zu after, %zu of the old ones missing, remembered as refused %d; ", was.size(), now.size(), gone, refused) + vstudio::g_status);
        return true;
    });
    shot("vehicle-does-not-fit");
    // lifted on purpose: leaving the screen has to put it back
    add("vehicle workshop: a car in the air", 5000, [](ULONGLONG t) {
        const Vehicle v = myVehicle();
        if (!v.valid() || v != g_car) return result(SKIP, "Vehicle workshop: puts a hanging car down", "you are not in the test car"), true;
        static float ground = 0.f, high = 0.f;
        static vstudio::Ground g;
        if (t == 0) {
            ground = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
            Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
            at.z += 1.f;
            ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);  // else it falls by itself before anything can put it down
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, at, FALSE, FALSE, FALSE, 0.f);
        }
        if (t < 300) return false;
        if (!g_phase) {
            g_phase = 1;
            high = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
            ENTITY::FREEZE_ENTITY_POSITION(v, FALSE);
            g = vstudio::putDown(v);
        }
        if (t < 2300) return false;  // the wheels take the last centimetres
        g.after = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
        const bool lifted = high - ground > 0.5f;
        result(!lifted ? LOOK : std::fabs(g.after - ground) < 0.35f ? PASS : FAIL, "Vehicle workshop: puts a hanging car down",
               fmt("its middle over the ground: %.2f m standing, %.2f m lifted, %.2f m after it was put down (%s)", ground, high, g.after, g.set ? "taken" : g.looked ? "not asked or refused" : "no car"));
        return true;
    });
    once("vehicle workshop: closing", closeStudios);
    wait(1200);
    once("vehicle workshop: on the ground after", [] { carGround("after leaving it"); });
    shot("vehicle-after-the-studio");
    add("vehicle workshop: the test car goes", 4000, [](ULONGLONG t) {
        if (t == 0 && myVehicle().valid() && myVehicle() == g_car) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        if (t < 700) return false;
        g_carWas = g_car;
        clearAway(g_car);
        if (distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), g_home.at) < 120.f) {  // not in the middle of the road
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me(), g_home.at, FALSE, FALSE, FALSE, 0.f);
            ENTITY::SET_ENTITY_HEADING(me(), g_home.heading);
        }
        return true;
    });
    wait(1000);
    once("vehicle workshop: is the test car gone?", [] { carGone("after a second"); });
}
uint32_t g_gunSlot = 0, g_gunWas = 0, g_gunPart = 0;
// The Klose K17, by its item key: WEAPON_PISTOL is no weapon of this build, so the workshop was never tested (2026-12-22).
constexpr uint32_t kTestPistol = 0x5875B5DC;
void testPistol() {
    if (!playerHasWeapon(me(), kTestPistol)) {
        const bool ok = giveWeaponTo(me(), kTestPistol);
        line(std::string("a Klose K17 pistol for the test: ") + (ok ? "given, it stays yours" : "the game refused it"));
    }
    WEAPON::SET_CURRENT_PED_WEAPON(me(), kTestPistol, TRUE, 0, FALSE, FALSE, 0);
}
// Another magazine for it and the first one back, by the job of the page "Customize Weapon" itself (menu/features/gunsmith.h). The job copies the saves first.
struct { std::vector<uint32_t> before; uint32_t slot = 0, was = 0, part = 0; int rounds = 0; } g_mag;
std::vector<uint32_t> partsOnPistol() {
    std::vector<uint32_t> on;
    if (const auto gun = vinco::gunsmith::read(kTestPistol, nullptr))
        for (const auto& p : gun->parts) if (p.worn) on.push_back(p.goods);
    std::sort(on.begin(), on.end());
    return on;
}
bool magazineJob(const char* what, uint32_t part, bool takeOff, ULONGLONG t) {  // true: over. A job that did not begin ends the test
    if (t == 0) {
        const vinco::Answer a = vinco::gunsmith::fit(part, g_mag.slot, "", takeOff);
        if (a.outcome != vinco::Outcome::waiting) return result(FAIL, what, a.text), g_mag.part = 0, true;
    }
    return !vinco::gunsmith::busy() && t > 1000;
}
void addGunPart() {
    add("weapon part: the pistol in the hand", 9000, [](ULONGLONG t) {
        if (t == 0) setMenuOpen(false);
        if (vinco::gunsmith::inHand() != kTestPistol && (t == 0 || t > 2500) && g_phase < 2) ++g_phase, testPistol();
        return vinco::gunsmith::inHand() == kTestPistol || t > 8000;
    });
    add("weapon part: another magazine", 25000, [](ULONGLONG t) {
        namespace smith = vinco::gunsmith;
        const auto roundsOf = [](uint32_t part) { return smith::roundsIn(vinco::goods::name(part)); };
        if (t == 0) {
            g_mag = {};
            g_mag.rounds = WEAPON::GET_MAX_AMMO_IN_CLIP(me(), kTestPistol);
            smith::probe(kTestPistol, "as given");
            std::string why;
            if (const auto gun = smith::read(kTestPistol, &why))
                for (const auto& place : smith::placesOn(*gun)) {
                    if (place.kind != vinco::goods::Kind::magazine) continue;
                    const auto* const on = smith::inPlace(*gun, place.slot);
                    const uint32_t other = smith::unlike(place, on ? on->goods : 0, g_mag.rounds);  // for another number of rounds, if there is one
                    if (!other || (g_mag.part && (roundsOf(g_mag.part) || !roundsOf(other)))) continue;
                    g_mag.slot = place.slot, g_mag.was = on && on->worn ? on->goods : 0, g_mag.part = other;
                }
            if (!g_mag.part) return result(SKIP, "Weapon part: fit", why.empty() ? "no second magazine in the game's list" : why), true;
            g_mag.before = partsOnPistol();
        }
        if (!magazineJob("Weapon part: fit", g_mag.part, false, t)) return false;
        smith::probe(kTestPistol, "after fitting another part");
        if (!g_mag.part) return true;
        const auto on = partsOnPistol();
        const int now = WEAPON::GET_MAX_AMMO_IN_CLIP(me(), kTestPistol), wanted = roundsOf(g_mag.part);
        const bool counted = std::count(on.begin(), on.end(), g_mag.part) != 0, takes = !wanted || now == wanted;  // the rounds are the proof that does not come from us
        result(counted && takes ? PASS : FAIL, "Weapon part: fit",
               fmt("%s (0x%08X): %zu parts on before, %zu now; %d rounds before, %d now, its name says %d", vinco::goods::name(g_mag.part).c_str(), g_mag.part, g_mag.before.size(), on.size(),
                   g_mag.rounds, now, wanted));
        return true;
    });
    shot("weapon-part-magazine");
    add("weapon part: off again", 25000, [](ULONGLONG t) {
        if (!g_mag.part) return true;
        if (!magazineJob("Weapon part: take off", g_mag.part, true, t)) return false;
        vinco::gunsmith::probe(kTestPistol, "after taking it off");
        const auto on = partsOnPistol();
        result(g_mag.part && !std::count(on.begin(), on.end(), g_mag.part) ? PASS : FAIL, "Weapon part: take off", fmt("%zu parts on", on.size()));
        return true;
    });
    add("weapon part: the first one back", 25000, [](ULONGLONG t) {
        if (!g_mag.slot || g_mag.before.empty()) return true;
        if (g_mag.was && !magazineJob("Weapon part: back", g_mag.was, false, t)) return false;
        const auto on = partsOnPistol();
        result(on == g_mag.before ? PASS : FAIL, "Weapon part: back", fmt("%zu parts on before the test, %zu now; %d rounds", g_mag.before.size(), on.size(), WEAPON::GET_MAX_AMMO_IN_CLIP(me(), kTestPistol)));
        return true;
    });
    once("weapon part: done", [] { setMenuOpen(true); });
}
// Each place of a weapon in the running game that ends under "More", once: a name that is new there may belong under a tab of its own.
void placesUnderMore() {
    namespace goods = vinco::goods;
    std::unordered_set<uint32_t> seen;
    std::string fresh;
    int under = 0;
    for (const uint32_t weapon : goods::weapons())
        for (const auto& place : goods::placesOf(weapon)) {
            if (place.ownSlot || !seen.insert(place.slot).second || wpstudio::kKind[std::min<size_t>(static_cast<size_t>(place.kind), std::size(wpstudio::kKind) - 1)].tab != wpstudio::T_MORE) continue;
            const std::string word = goods::placeWords(place.slot), name = goods::placeName(place.slot);
            if (place.kind == goods::Kind::more && wpstudio::tabOfRaw(place.slot, name) != wpstudio::T_MORE) continue;
            const bool isNew = vhslots::newUnderMore(textcore::lower(word.empty() ? name : word));
            ++under;
            line(fmt("weapon place under More: \"%s\" (%s, 0x%08X)%s", name.c_str(), word.empty() ? "no word known" : word.c_str(), place.slot, isNew ? ", NEW" : ""));
            if (isNew) fresh += (fresh.empty() ? "" : ", ") + (name.empty() ? fmt("0x%08X", place.slot) : name);
        }
    if (seen.empty()) return result(SKIP, "Weapon places under More", "the game's list of weapon parts is not read");
    result(fresh.empty() ? PASS : LOOK, "Weapon places under More", fmt("%d places, new: ", under) + (fresh.empty() ? "none" : fresh));
}
// Where the gun lies in the picture, by the game's own projection of the corners of its size: outside the free part of the stage, or behind the body,
// is a fault. On 2026-12-28 the pictures showed a leg and a road, and nobody was told.
void addGunInView(const char* gun, int view, std::function<bool()> when = nullptr) {
    const std::string name = std::string("Weapon workshop: ") + gun + ", " + wpstudio::kViewName[view];
    add("weapon workshop: is the gun in the picture", 3000, [name, when](ULONGLONG) {
        if (when && !when()) return true;  // there is no gun, and that was said already
        if (!wpstudio::inHand()) return result(SKIP, name, "no weapon in your hands"), true;
        if (!wpstudio::g_camOn) return result(FAIL, name, "the weapon camera does not run"), true;
        const gunview::Box box = wpstudio::gunBox();
        const gunview::Room own = gunview::around(box, wpstudio::g_eye, wpstudio::lensNow()), may = wpstudio::kFreeStage;
        gunview::Room is{9.f, 9.f, -9.f, -9.f};
        int seen = 0;
        for (const gunview::P& c : box.corners())
            if (const auto s = vhgs::screenPlace(vec(c.x, c.y, c.z)); s.seen) ++seen, is = {std::min(is.left, s.x), std::min(is.top, s.y), std::max(is.right, s.x), std::max(is.bottom, s.y)};
        const float hidden = gunview::hidden(box, wpstudio::g_eye, wpstudio::g_body);
        constexpr float kSlack = 0.02f;  // the hand moves between two ticks
        const bool inside = seen == 8 && is.left >= may.left - kSlack && is.top >= may.top - kSlack && is.right <= may.right + kSlack && is.bottom <= may.bottom + kSlack;
        result(inside && hidden <= 0.5f ? PASS : FAIL, name,
               fmt("%d of 8 corners on the screen, %.0f to %.0f %% across, %.0f to %.0f %% down (free: %.0f to %.0f, %.0f to %.0f; by our own reckoning %.0f to %.0f, %.0f to %.0f), %.0f %% behind the body, %.2f m away, turned %.0f, risen %.0f, %s, size %s",
                   seen, is.left * 100.f, is.right * 100.f, is.top * 100.f, is.bottom * 100.f, may.left * 100.f, may.right * 100.f, may.top * 100.f, may.bottom * 100.f, own.left * 100.f, own.right * 100.f, own.top * 100.f,
                   own.bottom * 100.f, hidden * 100.f, wpstudio::g_eye.dist, wpstudio::g_aside.turn, wpstudio::g_aside.rise, wpstudio::g_aside.free ? "free view" : "something of the world in the way", wpstudio::g_boxRead ? "read" : "guessed"));
        return true;
    });
}
void addRifleViews();  // release_studio_pics.inc
void addWeapon() {
    once("weapon places under More", placesUnderMore);
    // the test was left out on 2026-12-22 because the hands were empty: it takes a pistol by itself
    add("weapon workshop: a weapon in the hand", 9000, [](ULONGLONG t) {
        if (!wpstudio::inHand() && (t == 0 || t > 2500) && g_phase < 2) ++g_phase, testPistol();
        return wpstudio::inHand() || t > 8000;
    });
    once("weapon workshop", [] {
        setMenuOpen(true);
        const std::string row = "Workshop" VH_IN "Weapon studio";  // through the menu's own row
        const bool pressed = rowPressed(row);
        rowResult(!pressed ? SKIP : wpstudio::isOpen() ? PASS : FAIL, row, pressed ? std::string(wpstudio::isOpen() ? "the studio is open" : "the studio is NOT open after the press") : std::string("not run: the row cannot be used now; opened without it"));
        if (!wpstudio::isOpen()) wpstudio::open();
        wpstudio::g_view = wpstudio::LIVE;
        wpstudio::setCamView(wpstudio::V_LEFT);
        if (!wpstudio::inHand()) result(SKIP, "Weapon workshop", "no weapon in your hands, and the game did not draw the pistol");
    });
    add("weapon workshop: camera", 5000, [](ULONGLONG t) {
        if (!wpstudio::inHand()) return true;
        if (!wpstudio::g_camOn && t < 4000) return false;
        result(wpstudio::g_camOn ? PASS : FAIL, "Weapon workshop: camera", wpstudio::g_camOn ? "running" : "did not start in 4 s");
        result(wpstudio::g_gunOk ? PASS : FAIL, "Weapon workshop: parts read", wpstudio::g_name + fmt(", %zu tabs. ", wpstudio::g_game.size()) + wpstudio::g_gunWhy);
        return true;
    });
    addList("game lists: the weapon", listWeapon, "with the weapon");
    for (int v : {static_cast<int>(wpstudio::V_LEFT), static_cast<int>(wpstudio::V_RIGHT), static_cast<int>(wpstudio::V_MUZZLE), static_cast<int>(wpstudio::V_SIGHTS)}) {
        once("weapon workshop: next view", [v] { wpstudio::setCamView(v); });
        wait(1300);
        addGunInView("pistol", v);
        shot("weapon-view-" + std::to_string(v));
    }
    if (g_doGun) {
        add("weapon workshop: fitting a part", 25000, [](ULONGLONG t) {
            if (t == 0) {
                g_gunSlot = 0;
                if (!wpstudio::g_gunOk || wpstudio::g_way != wpstudio::GAME) return true;
                // A muzzle device first, one can see that. Never a standard part: it may count as fitted already.
                for (const bool muzzle : {true, false})
                    for (size_t s = 0; s < wpstudio::g_game.size() && !g_gunSlot; ++s) {
                        if ((wpstudio::g_game[s].tab == wpstudio::T_MUZZLE) != muzzle) continue;
                        for (size_t g = 0; g < wpstudio::g_game[s].groups.size() && !g_gunSlot; ++g) {
                            const auto& gr = wpstudio::g_game[s].groups[g];
                            if (gr.version) continue;
                            wpstudio::setTab(static_cast<int>(s)), wpstudio::setGroup(static_cast<int>(g));
                            for (int i = 0; i < wpstudio::tiles(gr) && !g_gunSlot; ++i)
                                if (const auto* e = wpstudio::entryAt(gr, i); e && e->item != gr.on && !e->standard && !e->needs)
                                    g_gunSlot = gr.slot, g_gunWas = gr.on, g_gunPart = e->item, wpstudio::fitTile(i);
                        }
                    }
                if (!wpstudio::g_ask.empty()) wpstudio::askYes();
                if (!g_gunSlot) { result(SKIP, "Weapon workshop: fit", "no slot with another part than the standard one"); return true; }
            }
            if (t < 1500 || (wpstudio::busy() && t < 22000)) return false;
            uint32_t now = 0;
            for (const auto& s : wpstudio::g_game) for (const auto& g : s.groups) if (g.slot == g_gunSlot) now = g.on;
            result(now == g_gunPart && wpstudio::changeCount() ? PASS : FAIL, "Weapon workshop: fit", fmt("slot had %08X, has %08X, wanted %08X. ", g_gunWas, now, g_gunPart) + wpstudio::g_status);
            return true;
        });
        shot("weapon-part-fitted");
        add("weapon workshop: taking it off again", 25000, [](ULONGLONG t) {
            if (!g_gunSlot) return true;
            if (t == 0) wpstudio::undoAll();
            if (t < 1500 || (wpstudio::busy() && t < 22000)) return false;
            uint32_t now = 0;
            for (const auto& s : wpstudio::g_game) for (const auto& g : s.groups) if (g.slot == g_gunSlot) now = g.on;
            result(now == g_gunWas && !wpstudio::changeCount() ? PASS : FAIL, "Weapon workshop: undo", fmt("slot had %08X, has %08X. ", g_gunWas, now) + wpstudio::g_status);
            return true;
        });
    }
    once("weapon workshop: closing", closeStudios);
    wait(600);
    addRifleViews();
    if (g_doGun) addGunPart();
}

// ---------------------------------------------------------------------------------------------------- pictures of the menu
void keepDesigns(bool put) {
    if (put && !g_designKept) return;
    for (int i = 0; i < 8; ++i) put ? vhgs::g_design[i] = g_design[i] : g_design[i] = vhgs::g_design[i];
    for (size_t i = 0; i < std::size(g_designMore); ++i) put ? vhgs::g_designMore[i] = g_designMore[i] : g_designMore[i] = vhgs::g_designMore[i];
    g_designKept = !put;
}
#undef VH_IN
void addPictures() {
    once("widgets", [] { setMenuOpen(false); keepDesigns(false); });
    wait(1500);
    for (int d = 0; d < vhgs::kDesigns; ++d) {
        once(std::string("widgets: ") + vhwlook::kAll[d].name, [d] {
            // Slate is not offered for seven of them: those stand beside it as VINCO
            for (int w = 0; w < vhgs::kWidgets; ++w) vhgs::designOf(w) = vhwlook::drawnAs(w, d);
        });
        wait(900);
        shot("widgets-design-" + std::to_string(d));
    }
    once("widgets: as they were", [] { keepDesigns(true); setMenuOpen(true); });
    for (const auto& group : g_groups.pages)
        for (int page : group) {
            if (page == RELEASE_TEST_P) continue;
            const std::string name = std::string(rdTabName(page));
            once("menu: " + name, [page] { selectMenuPage(page); });
            wait(700);
            shot("menu-" + std::to_string(page) + "-" + name);
        }
    once("menu: closing", [] { setMenuOpen(false); });
}


#include "release_parts.inc"
#include "release_lists.inc"
#include "prison_probe.inc"
#include "panels_probe.inc"
#include "phone_look.inc"
#include "phone_probe.inc"
#include "street_probe.inc"
#include "marker_probe.inc"
#include "map_probe.inc"
#include "bridge_probe.inc"
#include "tips_probe.inc"
#include "backroom_probe.inc"
#include "rides_probe.inc"
#include "voice_probe.inc"
#include "city_probe.inc"
#include "rescue_probe.inc"
#include "pickup_probe.inc"

// ---------------------------------------------------------------------------------------------------- the run
struct { bool gun = false, arrest = false, city = false, rescue = false; } g_own;
#include "release_record.inc"
void frameCostSay();
void finish(const char* why) {
    // What was not begun is said, part by part: a run that ends early must not look like one that tested everything.
    {
        std::vector<PartTime> left;
        std::string part = g_partNow;
        for (size_t i = g_fresh ? 0 : 1; i < g_steps.size(); ++i) {
            part = vhrules::partOf(g_steps[i].say, part);
            if (left.empty() || left.back().name != part) left.push_back({part});
            ++left.back().steps;
        }
        if (!g_fresh && !g_steps.empty()) partTime(g_partNow).ms += clockNow() - g_since, ++partTime(g_partNow).cut, result(SKIP, "Not run to its end: " + g_steps.front().say, std::string("the run ended in the middle of this step: ") + why);
        for (const PartTime& l : left) result(SKIP, "Not run: " + l.name, fmt("%d steps not begun, the run ended before: ", l.steps) + why);
    }
    vhtour::endTour(why, false);
    recEnd();
    showcaseEnd();
    mirrorSteadyEnd();
    mirrorCompareEnd();
    newestEnd();
    modsEnd();
    rowsEnd();
    g_steps.clear();
    g_on = false;
    g_quiet = false;
    closeStudios();
    istudio::g_live = false;
    keepDesigns(true);
    vhgs::backFromTest();
    keepAwake(clockNow(), true);
    handHolds(0);
    clearProps();
    probeEnd();
    panelsEnd();
    phoneEnd();
    streetsEnd();
    minimapEnd();
    interfaceEnd();
    markerEnd();
    mapEnd();
    bridgeEnd();
    tipsEnd();
    escEnd();
    screensEnd();
    backroomEnd();
    ridesEnd();
    voicesEnd();
    cityEnd();
    rescueEnd();
    pickupEnd();
    moneyEnd();
    moreWidgetsEnd();
    radioEnd();
    estateEnd();
    chatEnd();
    pedsEnd();
    scenesEnd();
    ownEnd();
    custodyEnd();
    reviewEnd();
    standingEnd();
    airEnd();
    snowThingsEnd();
    snowEnd();
    nearestEnd();
    borrowedEnd();
    hornEnd();
    gameTalkEnd();
    talkReachEnd();
    onsiteEnd();
    hazardsEnd();
    faultsEnd();
    sunsetEnd();
    carPicEnd();
    carMirrorEnd();
    fireEnd();
    headEnd();
    hairEnd();
    streetEnd();
    wholeEnd();
    carPartsEnd();
    driveEnd();
    autodriveEnd();
    softDriveEnd();
    stickersEnd();
    heardEnd();
    pixelsEnd();
    builderEnd();
    menuLookEnd();
    crashSearchEnd();
    dualSenseEnd();
    launchEnd();
    const Ped p = me();
    if (g_car.valid()) {
        if (p.valid() && myVehicle().valid() && myVehicle() == g_car) TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
        clearAway(g_car);
    }
    if (g_home.set) {
        vinco::moving::stopTeleport();
        if (p.valid()) letGo();
        g_undoSpot = g_home.undo, g_undoValid = g_home.undoValid;
        g_allowLibrarySpawn = g_home.spawn;
        // rows and parts lower your health to see it come back: never less than you had (a stop in the middle left 55 %)
        if (p.valid() && p == g_home.who && !ENTITY::IS_ENTITY_DEAD(p) && g_home.health > 0 && ENTITY::GET_ENTITY_HEALTH(p) < g_home.health) ENTITY::SET_ENTITY_HEALTH(p, g_home.health, Entity{}, FALSE, FALSE);
        g_peopleSelectAll = g_home.everyone;
        setGod(g_home.god);
        setPanelStyle(g_home.panel);
        g_wish.law.noStars = g_home.never, limitStars();  // always: many parts leave the limit at 5
        g_home.set = false;
    }
    if (!g_rowsAtStart.empty()) {  // after every way back: what still stands otherwise is the test's fault, whatever ended the run
        size_t rows = 0;
        const std::vector<std::string> left = vhrules::rowsLeftChanged(g_rowsAtStart, settingsText(rows));
        std::string said;
        for (size_t i = 0; i < left.size(); ++i) {
            line("LEFT CHANGED " + left[i]);
            if (i < 6) said += (i ? "; " : "") + left[i];
        }
        if (left.size() > 6) said += fmt("; and %d more, see the lines LEFT CHANGED", static_cast<int>(left.size() - 6));
        result(left.empty() ? PASS : FAIL, "The menu after the test: every switch and choice as before", left.empty() ? fmt("%d rows compared with START", static_cast<int>(rows)) : said);
        g_rowsAtStart.clear();
    }
    if (std::exchange(g_filesKept, false)) {  // the same for the rows that write a file of their own at once: the language, the look, the mods, the lists
        const vhclose::Kept kept = keptFiles();
        int files = 0, newer = 0;
        const std::vector<std::string> left = kept.changed(&files, &newer);
        std::string said;
        for (size_t i = 0; i < left.size(); ++i) {
            line("LEFT CHANGED " + left[i]);
            if (i < 4) said += (i ? "; " : "") + left[i];
        }
        if (left.size() > 4) said += fmt("; and %d more, see the lines LEFT CHANGED", static_cast<int>(left.size() - 4));
        result(left.empty() ? PASS : FAIL, "The files beside the menu after the test: as at START", left.empty() ? fmt("%d files compared line by line; %d keys are new in them, with what their rows wrote", files, newer) : said);
        kept.ended();  // the run ended by itself: nothing is put back at the next start
    }
    int n[4] = {};
    for (const Result& r : g_results) ++n[r.verdict];
    if (g_shotNo || g_shotBad) line(fmt("pictures: %d written, %d failed", g_shotGood.load(), g_shotBad.load()));
    if (g_all) g_all = false, g_doGun = g_own.gun, g_doArrest = g_own.arrest, g_doCity = g_own.city, g_doRescue = g_own.rescue;
    line(fmt("SUMMARY %s after %.0f s: %d pass, %d fail, %d to look at, %d skipped", why, static_cast<double>(clockNow() - g_began) / 1000.0, n[PASS], n[FAIL], n[LOOK], n[SKIP]));
    // Once more at the very end, to be copied: what failed, what was not run and why, and where the time went.
    for (const Result& r : g_results) if (r.verdict == FAIL) line("FAILED " + r.name + " - " + r.detail);
    for (const Result& r : g_results) if (r.verdict == SKIP) line("NOT RUN " + r.name + " - " + r.detail);
    for (const PartTime& t : g_parts)
        if (t.ms >= 1000 || t.cut) line(fmt("TIME %.0f s, %d steps", static_cast<double>(t.ms) / 1000.0, t.steps) + (t.cut ? fmt(", %d cut off", t.cut) : std::string()) + ": " + t.name);
    frameCostSay();
    notify(std::string("Release test ") + why + fmt(": %d pass, %d fail, %d to look at, %d skipped", n[PASS], n[FAIL], n[LOOK], n[SKIP]));
    reapShot();
    // The pictures of every run stay, for the gallery and to compare: nothing is ever removed by the test. So it says how much it is.
    const ULONGLONG walkFrom = GetTickCount64();
    const FolderHolds all = allRuns();
    const bool many = all.bytes > (rehearsalAsks().manyMb ? static_cast<std::uintmax_t>(rehearsalAsks().manyMb) << 20 : kManyPictures);
    const std::string much = many ? fmt("The pictures of all %d runs hold %.1f GB in VINCO/logs. Nothing is removed by itself: delete the folders release-test-... of old runs there by hand when you do not need them any more",
                                        all.runs, static_cast<double>(all.bytes) / 1073741824.0) : std::string();
    writeReport(std::string(why) + fmt(": %d pass, %d fail, %d to look at, %d skipped, %d pictures", n[PASS], n[FAIL], n[LOOK], n[SKIP], g_shotGood.load()) + (many ? ". " + much : std::string()));
    line("report: " + g_folder.filename().u8string() + "\\report.html in the folder VINCO/logs");
    custodySummary();
    if (g_arrestOnce) g_doArrest = g_arrestOnce = false;
    roundEnd(why);
    g_rebuild = true;
    if (many) line("SUMMARY " + much), notify("Release test: the pictures of all runs hold more than 2 GB. Delete the folders of old runs in VINCO/logs by hand when you do not need them any more");
    FolderHolds mine;  // last of all
    addFolder(g_folder, mine);
    line(fmt("FOLDER VINCO/logs/%s holds %d files, %.1f MB; all %d runs together %.1f MB (counted in %d ms)", g_folder.filename().u8string().c_str(), mine.files, static_cast<double>(mine.bytes) / 1048576.0, all.runs,
             static_cast<double>(std::max(all.bytes, mine.bytes)) / 1048576.0, static_cast<int>(GetTickCount64() - walkFrom)));
}
void addReturn() {  // to where START was pressed: the ground there has to load first
    add("back to where you were", 14000, [](ULONGLONG t) {
        holdAt(g_home.at);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), g_home.heading);
        return true;
    });
}
// The rows, the studios and the mods need a road near and free ground. On 2026-12-22 the test began under the roof of a snack
// bar: the car stood on a picnic table, no road was near, and a dozen checks failed for that alone. So a place is looked for:
// beside a road within 135 m, no roof, four metres free all round and fourteen metres free one way, level for a car.
// How far it is free all round a spot, FAR metres from ROAD towards ANGLE; 0: no place for the test. On 2026-12-22 (22:41) the rays went
// only up to 1.2 m, under the bed of a lorry: "16 m free all round" was a yard of a truck stop, and nobody could come up to you.
// Places the rays call free, but plants stand there: seen on the pictures.
constexpr struct { float x, y; } kPlanted[] = {{-3300.f, -6723.f}};  // mangroves near Key Lento, 2026-12-25
float besideRoad(const Vector3& road, float angle, float far_, Vector3& at, float& turn) {
    const float x = road.x + std::cos(angle) * far_, y = road.y + std::sin(angle) * far_;
    for (const auto& p : kPlanted) if (std::hypot(p.x - x, p.y - y) < 25.f) return 0.f;
    const Hit down = ray(vec(x, y, road.z + 2.5f), vec(x, y, road.z - 3.f));
    if (!down.any || down.what.valid()) return 0.f;
    const float z = road.z + 2.5f - down.dist;
    if (ray(vec(x, y, z + 1.f), vec(x, y, z + 25.f)).any) return 0.f;
    // Not on a lane of another road: on 2026-12-26 five blocks stood on the drive of the airport, with a jam behind them.
    for (int k = 0; k < 9; ++k) {
        const float h = 0.7853982f * static_cast<float>(k), r = k < 8 ? 3.f : 0.f;
        if (PATHFIND::IS_POINT_ON_ROAD(vec(x + std::cos(h) * r, y + std::sin(h) * r, z), Entity{})) return 0.f;
    }
    float least = 99.f, most = 0.f;
    for (int k = 0; k < 12 && least >= 4.f; ++k) {
        const float h = 0.5235988f * static_cast<float>(k), dx = -std::sin(h), dy = std::cos(h);  // a heading: 0 north, growing left
        float room = 16.f;
        for (const float up : {0.4f, 1.2f, 2.2f, 3.4f}) if (const Hit w = ray(vec(x, y, z + up), vec(x + dx * 16.f, y + dy * 16.f, z + up)); w.any) room = std::min(room, w.dist);
        least = std::min(least, room);
        if (room <= most) continue;
        const Hit g = ray(vec(x + dx * 7.f, y + dy * 7.f, z + 2.f), vec(x + dx * 7.f, y + dy * 7.f, z - 2.f));  // where the car will stand
        if (g.any && !g.what.valid() && std::fabs(g.dist - 2.f) < 0.5f) most = room, turn = h;
    }
    if (least < 4.f || most < 14.f) return 0.f;
    at = vec(x, y, z + 1.f);
    return least;
}
// Which kind of ray meets plants is not known: twelve rays of eight metres at the height of the chest, for each kind. One line in the log,
// to be compared with the pictures of the same place.
void measurePlants(const Vector3& at) {
    constexpr struct { int what, options; } kKinds[] = {{-1, 7}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 4}, {256, 0}, {256, 7}};
    std::string all;
    for (const auto& k : kKinds) {
        int met = 0;
        float least = 99.f;
        for (int i = 0; i < 12; ++i) {
            const float h = 0.5235988f * static_cast<float>(i);
            const auto hit = vinco::viewing::ray(vec(at.x, at.y, at.z + 0.3f), vec(at.x + std::cos(h) * 8.f, at.y + std::sin(h) * 8.f, at.z + 0.3f), me(), k.what, k.options);
            if (hit.any) ++met, least = std::min(least, hit.distance);
        }
        all += fmt("%s%d/%d: %d of 12, nearest %.1f", all.empty() ? "" : "; ", k.what, k.options, met, met ? least : 0.f);
    }
    line("rays and plants, kinds/options: " + all);
}
// A quiet road in the country, for scenes in which somebody has to come up to you: a patrol car, an officer, people who walk along or
// run away (asked for on 2026-12-22: in the towns cars, lorries and fences stood in their way). Street positions from mapnames/. Goes
// through them until a spot beside the road has eight metres free all round and hardly anybody is about. None: you stay.
struct QuietRoad { const char* name; float x, y; };
constexpr QuietRoad kQuiet[] = {{"Sweetbay Rd", -4526.8f, -2447.1f}, {"Old Fort Rd", -3782.4f, -5158.8f}, {"Terrapin Rd", -5451.2f, -54.8f}, {"Swamp Cabbage Rd", -4461.4f, 2780.3f}, {"Butternut Rd", -5547.1f, 3521.8f}};
bool g_quietFound = false;
void quietPlace() {
    struct Look { size_t place = 0, at = 0; int step = 0; ULONGLONG since = 0; std::vector<Vector3> roads; Vector3 best{}, home{}; float free = 0.f, turn = 0.f, homeTurn = 0.f; };
    const auto s = std::make_shared<Look>();
    add("a quiet road in the country", 100000, [s](ULONGLONG t) {
        if (rehearsal()) return true;
        static bool known = false;
        static Vector3 where;
        static float turned = 0.f;
        if (t == 0) {
            *s = {};
            s->home = ENTITY::GET_ENTITY_COORDS(me(), FALSE), s->homeTurn = ENTITY::GET_ENTITY_HEADING(me());
            if (known) s->best = where, s->turn = turned, s->free = 8.f, s->step = 3;  // the part before found it
            g_quietFound = false;
        }
        const auto next = [&] { ++s->place, s->step = 0, s->at = 0, s->since = t, s->roads.clear(), s->best = {}, s->free = 0.f; return false; };
        const ULONGLONG on = t - s->since;
        if (s->step < 3 && (s->place >= std::size(kQuiet) || t > 90000)) {
            holdAt(s->home);
            if (s->step != -1) s->step = -1, s->since = t;
            if (t - s->since < 2500) return false;
            letGo();
            ENTITY::SET_ENTITY_HEADING(me(), s->homeTurn);
            line("quiet place: none was free, the test stays where you were");
            return true;
        }
        if (s->step == 0) {  // its height is not known: from above, lower every two seconds, until the ground answers
            const QuietRoad& q = kQuiet[s->place];
            constexpr float kUp[] = {40.f, 90.f, 15.f, 160.f, 5.f};
            float z = 0.f;
            if (on > 900 && groundZ(vec(q.x, q.y, 0.f), &z) && z > -5.f) { s->best = vec(q.x, q.y, z + 1.f), s->step = 1, s->since = t; return false; }
            if (on > 10000) return line(fmt("quiet place: %s: no ground was found", q.name)), next();
            holdAt(vec(q.x, q.y, kUp[std::min<size_t>(on / 2000, 4)]));
            return false;
        }
        if (s->step == 1) {
            holdAt(s->best);
            if (on < 2500 || (on < 9000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
            const Vector3 mid = s->best;
            for (int i = 0; i < 17; ++i) {
                const float r = i ? 45.f * static_cast<float>(1 + (i - 1) / 8) : 0.f, a = 0.7853982f * static_cast<float>(i);
                alignas(16) float node[8] = {}, way[8] = {};
                if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(vec(mid.x + std::cos(a) * r, mid.y + std::sin(a) * r, mid.z), reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(node[0]) || (node[0] == 0.f && node[1] == 0.f)) continue;
                const Vector3 road = vec(node[0], node[1], node[2]);
                bool same = distanceBetween(road, mid) > 140.f;
                for (const Vector3& o : s->roads) same |= distanceBetween(o, road) < 20.f;
                if (!same && s->roads.size() < 4) s->roads.push_back(road);
            }
            if (s->roads.empty()) return line(fmt("quiet place: %s: no road for cars near", kQuiet[s->place].name)), next();
            s->step = 2, s->free = 0.f;
            return false;
        }
        if (s->step == 2) {
            constexpr float kFar[] = {9.f, 13.f, 18.f, 24.f};
            for (int n = 0; n < 4 && s->at < s->roads.size() * 48 && s->free < 15.f; ++n, ++s->at) {
                const size_t i = s->at % 48;
                Vector3 at{};
                float turn = 0.f;
                const float free = besideRoad(s->roads[s->at / 48], 0.5235988f * static_cast<float>(i % 12), kFar[i / 12], at, turn);
                if (free > s->free) s->free = free, s->best = at, s->turn = turn;
            }
            if (s->at < s->roads.size() * 48 && s->free < 15.f) return false;
            if (s->free < 8.f) return line(fmt("quiet place: %s: only %.0f m free", kQuiet[s->place].name, s->free)), next();
            s->step = 3, s->since = t;
            return false;
        }
        holdAt(s->best);
        if (on < 2500 || (on < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), s->turn);
        known = true, where = s->best, turned = s->turn, g_quietFound = true;
        g_quietSpot = {true, s->best, s->turn};
        line(fmt("quiet place: %s, at %.1f %.1f %.1f, %.0f m free all round, %zu people within 40 m", s->place < std::size(kQuiet) ? kQuiet[s->place].name : "again", s->best.x, s->best.y, s->best.z, s->free, peopleNearby(40.f, 24).size()));
        return true;
    });
}
void addGround() {
    struct Look { std::vector<Vector3> roads; size_t at = 0; Vector3 best{}; float free = 0.f, turn = 0.f; };
    const auto s = std::make_shared<Look>();
    add("a free place beside a road", 45000, [s](ULONGLONG t) {
        if (rehearsal()) return true;
        constexpr float kFar[] = {8.f, 12.f, 17.f, 23.f, 30.f};
        constexpr size_t kPlaces = 5 * 12;
        static ULONGLONG went = 0;
        // Right after a load the game knows no road yet (0 roads on 2026-12-26, and the whole block stood on a roof): ask again each second.
        static ULONGLONG asked = 0;
        if (t == 0) *s = {}, asked = 0, g_phase = 0;
        if (g_phase == 0) {
            if (t && t - asked < 1000) return false;
            asked = t;
            for (int i = 0; i < 25; ++i) {
                const float r = i ? 45.f * static_cast<float>(1 + (i - 1) / 8) : 0.f, a = 0.7853982f * static_cast<float>(i);
                const Vector3 q = vec(g_home.start.x + std::cos(a) * r, g_home.start.y + std::sin(a) * r, g_home.start.z);
                alignas(16) float node[8] = {}, way[8] = {};
                if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(q, reinterpret_cast<Any>(node), reinterpret_cast<Any>(way), 1, 3.0f, FALSE) || !std::isfinite(node[0]) || (node[0] == 0.f && node[1] == 0.f)) continue;
                const Vector3 road = vec(node[0], node[1], node[2]);
                bool known = distanceBetween(road, g_home.start) > 200.f;
                for (const Vector3& o : s->roads) known |= distanceBetween(o, road) < 15.f;
                if (!known && s->roads.size() < 5) s->roads.push_back(road);
            }
            if (s->roads.empty() && t < 20000) return false;
            g_phase = 1;
        }
        for (int n = 0; g_phase == 1 && n < 4; ++n, ++s->at) {
            if (s->at >= s->roads.size() * kPlaces) { g_phase = 2, went = t; break; }
            const size_t i = s->at % kPlaces;
            Vector3 at{};
            float turn = 0.f;
            const float free = besideRoad(s->roads[s->at / kPlaces], 0.5235988f * static_cast<float>(i % 12), kFar[i / 12], at, turn);
            if (free > s->free) s->free = free, s->best = at, s->turn = turn;
        }
        if (g_phase == 1) return false;
        if (s->free <= 0.f) {  // a roof, the open sea: to the roadside where the tests of 2026-12-26 stood, 16 m free all round
            line(fmt("no free place beside a road within 135 m (%zu roads): to the known one", s->roads.size()));
            s->best = vec(-3978.f, 5756.4f, 90.7f), s->turn = 0.f, s->free = 16.f, went = t;
        }
        holdAt(s->best);
        if (t - went < 2500 || (t - went < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), s->turn);
        g_home.at = s->best, g_home.heading = s->turn, g_home.ground = true;
        measurePlants(s->best);
        result(PASS, "Test ground", fmt("%.0f m from where you were, at %.1f %.1f %.1f, %.0f m free all round", distanceBetween(s->best, g_home.start), s->best.x, s->best.y, s->best.z, s->free));
        return true;
    });
}
void addStartAgain() {
    add("back to where you began", 14000, [](ULONGLONG t) {
        if (!g_home.ground) return true;
        holdAt(g_home.start);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        ENTITY::SET_ENTITY_HEADING(me(), g_home.startHeading);
        return true;
    });
}
void start(bool all = false) {
    if (g_on) return notify("Release test: already running");
    const Ped p = me();
    if (!p.valid() || (!vhgs::playing() && !rehearsal())) return notify("Release test: start it while you play");
    if (myVehicle().valid()) return notify("Release test: get out of the vehicle first");
    if (transformed()) return notify("Release test: go back to your own character first");
    if (vhfind::on()) return notify("Release test: end the search for the mod that crashes the game first");
    if (g_camMode != CAM_OFF || g_wish.you.throughWalls) return notify("Release test: switch Freecam and 'Fly through everything' off first");
    // Missions are never disturbed: the test teleports, makes cars and people and changes the clock. An activity is let through, as the
    // start by itself does (release_auto.inc), which waits a minute for it first.
    if (vhrules::missionStops(vinco::weather::missionNow(), vinco::weather::activityNow(), rehearsal() != 0)) return notify("Release test: finish the mission first");
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::error_code ec;
    g_folder = logsFolder() / fmt("release-test-%04u-%02u-%02u_%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::filesystem::create_directories(g_folder, ec);
    g_steps.clear();
    g_results.clear();
    g_stations.clear();
    g_parts.clear(), g_partNow.clear();
    g_outside = {};
    g_shotNo = 0, g_shotBad = 0, g_shotGood = 0, g_shotWay = 0;
    g_carsGone = g_carsBack = g_carsLeft = 0;
    // A mod may hold Never wanted on just now, as during an arrest: that is not yours, and given back as yours it stayed on for good (2026-12-31)
    g_home = {true, ENTITY::GET_ENTITY_COORDS(p, FALSE), g_undoSpot, ENTITY::GET_ENTITY_HEADING(p), g_wish.you.unharmed, g_wish.law.noStars && !hiddenByMod(&g_wish.law.noStars), g_allowLibrarySpawn, g_undoValid, false, cstudio::g_live, g_panelStyle, p, ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_HEADING(p), false};
    g_home.health = ENTITY::GET_ENTITY_HEALTH(p);
    {
        size_t rows = 0;
        g_rowsAtStart = settingsText(rows);
        std::string why;
        g_filesKept = keptFiles().take(&why);
        if (!g_filesKept) line("files: not copied for the case that the game closes in this run: " + why);
    }
    g_home.everyone = g_peopleSelectAll;  // takePerson() switches it off, in six parts; only the rows gave it back, and with the second person not yours
    g_wish.you.unharmed = true;                // the slow tick keeps it up
    g_allowLibrarySpawn = true;  // the inspector's live view puts one model into the world and takes it away
    if (all) g_all = true, g_own = {g_doGun, g_doArrest, g_doCity, g_doRescue}, g_doGun = g_doArrest = g_doCity = g_doRescue = true;
    g_rows = 0;
    for (int i = 0; i < 6; ++i) g_rows |= (all || g_rowsOn[i] ? 1 : 0) << i;
    const bool studios = all || g_doStudios, pictures = all || g_doPictures, tour = all || g_doTour, probe = all || g_doProbe, island = all || g_doIsland, newest = all || g_doNew || g_onlyMirror, clothes = g_doClothes, cars = g_doCars, brief = !all && !g_doNew && (clothes || cars);
    if (roundOn()) {  // its questions, one after the other; it adds them itself
        addRound();
        setMenuOpen(false);
        g_total = g_steps.size(), g_began = clockNow(), g_fresh = true, g_on = true;
        vhgs::keepForTest();
        recBegin();
        line("pictures go to VINCO/logs/" + g_folder.filename().u8string());
        return roundBegan();
    }
    shot("before");
    addGameLists();
    if (g_rows || g_doFalls || newest || brief || studios || all || g_doMods || g_doPickup || g_doOwnArrest || g_doCompare || g_doSteady || g_doCalls || g_doReview || g_doStanding || g_doNearest || g_doBorrowed || g_doWhole || g_doHorn || g_doHazards || g_doFaults || g_doSunset || g_doCarPictures || g_doCarMirror || g_doFire || g_doHead || g_doHair || g_doStreet || g_doDrive || g_doStickers || g_doHeard || g_doPixels || g_doBuilder || g_doCrashSearch || g_doDualSense) addGround();
    // the quiet rows first, the loud ones at the end: what goes wrong late costs the least
    if (!all && g_doFalls) g_rows |= 64;
    const int quiet = g_rows & (31 | 64), loud = g_rows & 32;
    if (quiet) g_rows = quiet, addRows(), addReturn();
    if (newest) addNewest(false), addReturn();
    if (brief) addShort(), addReturn();
    if (std::exchange(g_doCompare, false)) addCompare(), addReturn();
    if (std::exchange(g_doSteady, false)) addSteady(), addReturn();
    if (std::exchange(g_doCalls, false)) addCallCount(), addReturn();
    if (std::exchange(g_doReview, false)) addReview();
    if (std::exchange(g_doStanding, false) || all) addStanding(), addReturn();
    if (std::exchange(g_doNearest, false) || all) addNearest(), addReturn();
    if (std::exchange(g_doBorrowed, false)) addBorrowed(), addReturn();
    if (std::exchange(g_doHorn, false) || all) addHorn(), addReturn();
    if (std::exchange(g_doHazards, false) || all) addHazards(), addReturn();
    if (std::exchange(g_doFaults, false) || all) addFaults(), addReturn();
    if (std::exchange(g_doSunset, false) || all) addSunset(), addReturn();
    if (std::exchange(g_doCarPictures, false) || all) addCarPictures(), addReturn();
    if (std::exchange(g_doCarMirror, false)) addCarMirror(), addReturn();
    if (std::exchange(g_doFire, false) || all) addFire(), addReturn();
    if (std::exchange(g_doHead, false) || all) addHead(), addReturn();
    if (std::exchange(g_doHair, false)) addHair(), addReturn();  // not in "all": it changes your hair, and nobody has seen it yet
    if (std::exchange(g_doStreet, false)) addStreet(), addReturn();  // nor this one: it changes your clothes
    if (std::exchange(g_doWhole, false)) addWhole(), addReturn();
    if (std::exchange(g_doDrive, false) || all) addDrive(), addReturn();
    if (std::exchange(g_doStickers, false) || all) addStickers(), addReturn();
    if (std::exchange(g_doHeard, false) || all) addRadioHeard(), addReturn();
    if (std::exchange(g_doBuilder, false) || all) addBuilder(), addReturn();
    if (std::exchange(g_doCrashSearch, false) || all) addCrashSearch();
    if (std::exchange(g_doDualSense, false)) addDualSense(), addReturn();  // not in "all": it needs somebody with the pad in the hand
    g_doClothes = g_doCars = false;  // for the run they were asked for
    if (studios) addCharacter(), addWeapon(), addVehicle();
    if (all || g_doPanels) addPanels();
    if (studios) once("vehicle workshop: is the test car still gone?", [] { carGone("later on"); });
    if (all || g_doPhone) addPhone();
    if (all || g_doStreets) addStreets();
    if (all || g_doMinimap) addMinimap();
    if (all || g_doInterface) addInterface(), addReturn();
    if (all || g_doMarkers) addMarkers();
    if (all || g_doMap) addMap();
    if (all || g_doBridge) addBridge();
    if (all || g_doEsc) addEsc();
    if (all || g_doScreens) addScreens();
    if (all || g_doLaunch) addLaunchLook();
    if (all || g_doSetup) addSetup();
    if (all || g_doBackroom) addBackroom();
    if (all || g_doRides) addRides(), addReturn();
    if (all || g_doVoices) addVoices();
    if (g_doCity) addCity(), addReturn();
    if (g_doRescue) addRescue(), addReturn();
    if (all || g_doPickup) addPickup(), addReturn();
    if (all || g_doOwnArrest) quietPlace(), addOwnArrest(), addReturn();
    if (all || g_doMoney) addMoney(), addSaves();
    if (all || g_doWidgets) addMoreWidgets(), addReturn();
    if (all || g_doRadio) addRadio();
    if (all || g_doHomes) addEstate(), addReturn();
    if (all || g_doTalk) addChat(), addReturn();
    if (all || g_doPeds || g_doHands) addPeds(!all && !g_doPeds), addReturn();
    if (all || g_doScenes) quietPlace(), addScenes(), addReturn();
    if (all || g_doShow) addShowcase(), addReturn();
    if (pictures) addPictures();
    if (all || g_doMods) addMods(), addReturn();
    if (tour) {
        addPrisons();
        for (const Stop& s : kStops) addStop(s);
    }
    if (probe) addPrisonProbe();
    if (island) addIsland();
    if (tour || probe || island) {
        once("props go", clearProps);
        addReturn();
    }
    if (all || g_doCustody) addCustody(), addReturn();
    if (loud) g_rows = loud, addRows(), addReturn();
    if (newest) addNewest(true), addReturn();
    if (g_doInspector && (all || g_doStudios || vhauto::g_inspectorOnly)) addInspector();  // late: the game crashed in its props on 2026-12-22
    if (g_doArrest) addCustodyArrest();
    addStartAgain();
    add("the test cars", 30000, [](ULONGLONG) {  // the last one may come back, 18 s later once: wait for it
        if (!g_goneCars.empty() && clockNow() - g_goneCars.back().when < 22000) return false;
        carsAway();
        return true;
    });
    addList("game lists: at the end", listClothes, "the uniforms read meanwhile are in it, too");
    shot("after");
    if (std::exchange(g_doPixels, false)) addOwnPixels(), addReturn();  // last of all, behind every other part: it may close the game
    if (g_steps.empty()) { finish("has nothing to do"); return; }
    setMenuOpen(false);
    g_total = g_steps.size();
    g_began = clockNow();
    g_fresh = true;
    g_on = true;
    vhgs::keepForTest();
    recBegin();
    line(std::string("newest features ") + (newest ? "on" : "off") + fmt("; the short runs: clothes %d, cars %d", brief && clothes, brief && cars));
    line(fmt("START %zu steps at %.1f %.1f %.1f; studios %d (weapon parts %d), pictures %d, tour %d, prison probe %d, island %d (props %d), arrest %d, rows %d, everything %d; Labs %d", g_total,
             g_home.at.x, g_home.at.y, g_home.at.z, studios, g_doGun, pictures, tour, probe, island, g_doProps, g_doArrest, quiet | loud, all, g_labsEnabled));
    line("pictures go to VINCO/logs/" + g_folder.filename().u8string());
}
void stop(const char* why) {
    if (!g_on) return notify("Release test: not running");
    const Vector3 home = g_home.start;
    const float heading = g_home.startHeading;
    const Ped who = g_home.who;
    // No way back after the game loaded: you are where the save put you, perhaps in another save, and a teleport would be the test's
    // last act in a game it does not know.
    const bool loaded = g_outside.loadSeen && clockNow() - g_outside.loadSeen < 20000;
    const bool away = !loaded && me().valid() && me() == who && distanceBetween(ENTITY::GET_ENTITY_COORDS(me(), FALSE), home) > 30.f;
    finish(why);
    if (away) {
        beginTeleport(home, "where you were");
        ENTITY::SET_ENTITY_HEADING(me(), heading);
    }
}
void banner() {
    drawMarkerSheet();
    if (g_quiet || g_steps.empty()) return;
    const std::string s = roundOn() ? roundSays() : fmt("RELEASE TEST  %zu / %zu   ", g_total - g_steps.size() + 1, g_total) + g_steps.front().say;
    // Asked on 2026-12-22 during the talks: "again no feedback at all to be seen". So the last answer stands below, with the count.
    const bool any = !g_results.empty();
    vhtheme::rect(0.28f, 0.006f, 0.44f, any ? 0.072f : 0.050f, 0x0E1118E0);
    if (any) {
        int many[4] = {};
        for (const auto& r : g_results) if (r.verdict >= 0 && r.verdict < 4) ++many[r.verdict];
        const auto& last = g_results.back();
        const std::string told = std::string(kVerdict[last.verdict]) + "  " + last.name;
        const std::string counts = fmt("%d pass  %d fail", many[PASS], many[FAIL]);
        const float most = 0.713f - 0.287f - 0.010f - vhfont::width(vhlang::tr(counts), 0.0135f * vhhub::kRefH) / vhhub::kRefW;
        vhtheme::text(cutShare(told, 0.0135f, most), 0.287f, 0.054f, 0.0135f, last.verdict == PASS ? vhui::kGreen : last.verdict == FAIL ? vhui::kRed : vhui::kAmber, 0);
        vhtheme::text(counts.c_str(), 0.713f, 0.054f, 0.0135f, kText, 2);
    }
    vhtheme::rect(0.28f, 0.006f, 0.44f * static_cast<float>(g_total - g_steps.size()) / static_cast<float>(std::max<size_t>(1, g_total)), 0.003f, vhui::kAmber);
    vhtheme::text(s.c_str(), 0.50f, 0.013f, 0.017f, kText, 1);
    // Asked on 2026-12-22 during the check of Prison: "it should be the prison, but he stands at a petrol station".
    const bool inside = !roundOn() && g_steps.front().say.compare(0, 5, "mod: ") == 0;
    vhtheme::text(inside ? "This only checks the mod's rules with made-up places and people. You stay where you are, and its questions are not shown. Hold Backspace to stop."
                         : "Hands off, it runs by itself. Hold Backspace for one second to stop.", 0.50f, 0.034f, 0.012f, 0xAAB4C0FF, 1);
}

// ---------------------------------------------------------------------------------------------------- the tab
void buildPage() {
    std::vector<MenuRow> items;
    roundRows(items);
    items.push_back(headline("One command"));
    const char* const how = "Stand outside on foot with free room round you, a weapon in your hands, save the game first, then press and take your "
        "hands off. You cannot be hurt meanwhile and end where you began. At every station a picture is taken. It takes about 150 minutes. Hold Backspace for one second to "
        "stop. The answers are in the VINCOHook log and, with the pictures, in VINCO/logs, folder release-test and the time, report.html.";
    items.push_back(lab(buttonFor("Run all tests, one after the other", [] { start(); }).explain(""),
        std::string("Runs all parts switched on below by itself: presses the rows nobody has confirmed yet and reads from the game what came of it, opens the "
        "studios, visits the prisons and the island. ") + how));
    items.back().button.word = "START";
    items.push_back(confirmed(lab(buttonFor("Run every test, also those that change your save", [] { start(true); }).explain(""),
        std::string("The same, and also what is off at first: a part on your gun and an arrest at the end. ") + how),
        "This also fits a part on your weapon and lets the police arrest you. An arrest can cost money and weapons, and the game may save after it. Is your game saved in a place of its own?"));
    items.back().button.word = "ALL";
    items.push_back(buttonFor("Stop the test", [] { stop("stopped"); }).explain("Ends the run, removes what it made and brings you back."));
    items.back().button.word = "STOP";
    items.push_back(headline("What runs"));
    static const char* const kRows[6][2] = {
        {"Rows: you, clothes and the view", "Health, moves, body, uniforms, sets, camera, screen filters and all widgets. About 6 minutes."},
        {"Rows: vehicles", "A test car: tyres, locks, doors, lights, jump, parts, the reversing camera, my vehicles, saved cars, standouts. About 5 minutes."},
        {"Rows: people and bodyguards", "A test person gets every command, saved people, two bodyguards. About 3 minutes."},
        {"Rows: travel, weather, city and props", "Teleports, saved places, weather, gravity, number of people and cars, the prop editor. About 10 minutes."},
        {"Rows: menu and settings", "A settings profile, undo, languages, looks and skins. About 1 minute."},
        {"Rows: police, shockwave, explosions", "Wanted levels, dispatch, shockwave, an explosion, two fights of your bodyguards. Runs at the end; people near you can get hurt. About 6 minutes."}};
    for (int i = 0; i < 6; ++i) items.push_back(onOff(kRows[i][0], &g_rowsOn[i]).explain(kRows[i][1]));
    items.push_back(onOff("Newest features", &g_doNew).explain("Single body values, clothes, rain with and without a jacket, cold nights in light and warm clothes, another person's height and body, police sight near, far and behind a wall, a police uniform, the real mirror and the reversing camera's picture, and every other row still marked in testing: cars pushed and blown at, a home's rooms, half a minute of civil war. For the row Weapon damage you get a Klose pistol if you have none of that kind: it stays yours. About 25 minutes. Whatever is running, recording.tsv and mods.txt are written beside it."));
    items.push_back(onOff("Studios", &g_doStudios).explain("Character, wardrobe, weapon, inspector and vehicle: camera, framing, one change and back. For the weapon you get a Klose pistol if you have none of that kind: it stays yours. About 3 minutes."));
    items.push_back(onOff("Studios: weapon parts too", &g_doGun).explain("Fits one part on the gun in your hands and takes it off again. You get a Klose pistol for it if you have none of that kind: it stays yours. This goes through your save, so it is off at first."));
    items.push_back(onOff("Notifications and questions", &g_doPanels).explain("Every kind of panel once, beside a test person: a picture each, the answer keys, Esc, time running out, and whether the game has its keys back. About 1 minute."));
    items.push_back(onOff("Apps on the phone", &g_doPhone).explain("Takes the phone out with the game's key, looks for the handset in the hand, opens our apps, tries the keys, goes to every page of every app of the mods with a picture of each app, refuses the questions that come, and puts the phone away again. It calls nobody and buys nothing. About 5 minutes."));
    items.push_back(onOff("Street names", &g_doStreets).explain("Asks the game for the road at about 900 places without going there, lists codes we have no name for, and takes two pictures of the line at the top. About 1 minute."));
    items.push_back(onOff("Our own minimap", &g_doMinimap).explain("How long the game takes to say where a road is, how fast the map fills up and what it costs, whether water can be told from land, the game's own small map hidden and given back, and a picture of every skin and view. Set a waypoint before if the route is to be looked at too. About 2 minutes."));
    items.push_back(onOff("Interface: every set of displays", &g_doInterface).explain("Takes over each set of the setup one after the other, on foot, in a car and in Arrange widgets, with a picture of each: does none cover another, does the middle stand in the middle, does no value stand there twice, do your own places stay, does the magnet catch, and are the game's own HUD and minimap away when they should be. Everything goes back afterwards. About 2 minutes."));
    items.push_back(onOff("Map icons and symbols", &g_doMarkers).explain("The game's own icons for hospitals, police, fuel and more on the small map, six at a time with a picture, six kinds of marker near and far, and our own symbols on the screen and in the world. About 1 minute."));
    items.push_back(onOff("The game's own menu", &g_doBridge).explain("Does the idle camera come when nobody touches a key, and does the row No idle camera hold it off; reads the game's settings and compares them with its file, changes two of them for half a second and puts them back; counts the saves, opens the map and closes it. Nothing is saved. About 5 minutes."));
    items.push_back(onOff("World map names", &g_doMap).explain("Opens the map of the pause menu with the game's own key, or asks you to, reads how it is seen, zooms and moves it with the names on it, takes pictures with crosses at known places and closes it. Three markers with a street's name are put there and removed. Set a waypoint first if you can. About 1 minute."));
    items.push_back(onOff("Pause menu and loading page", &g_doEsc).explain("Opens the page over the pause menu with the game's own key, takes a picture of every page, changes one setting of ours and one of the game and puts them back, opens and closes the map through it, and checks that the world, the keys and the display are as before. It never saves or loads. The loading page can only be seen at a start: its times are taken from there. Hands off meanwhile. About 1 minute."));
    items.push_back(onOff("Setup: your interface", &g_doSetup).explain("Draws the setup's two pages about the interface over the game and plays them by itself: a set, one display more, one dragged to a free place and one to the middle, each with a picture. Then the menu takes that over, and each display is compared with its copy on the page. Also: do the pages begin with what you have now? Everything goes back afterwards. About 40 seconds."));
    items.push_back(onOff("Screens of the mods, tried out", &g_doScreens).explain("Opens a made-up shop in each of the five looks, uses it with its keys and takes pictures of it as a card, a strip and a full page; then tries what closes them: Esc, stars, the menu, their rows. While one is up W must not reach the game, afterwards it must. Stand in a shop of the game with its menu open to see as well whether leaving ours closes it. Nothing is bought. About 2 minutes."));
    items.push_back(onOff("Launch screen pages", &g_doLaunch).explain("Draws every page of the launch screen over the game, with your mods and in your language, and takes a picture of each; says what the window and the drawing layer are like, lets a page glide in and counts its frames. Nothing is clicked or saved. About 30 seconds."));
    items.push_back(buttonFor("Leave all map icons standing", leaveIcons).explain("Puts 35 icons in a wide circle round you for five minutes, to look at on the big map; the log lists them clockwise from north. The second is named Contacts, the third has a name the game does not know: what does the map say? Press again to take them away."));
    items.push_back(onOff("Backroom: parcel and car", &g_doBackroom).explain("Puts a case and a car beside the nearest road, reads how they stand, whether the car counts as stolen and locked, takes a picture and takes both away. It buys nothing. Start it within 90 m of a road. About 5 seconds."));
    items.push_back(onOff("A cab ride", &g_doRides).explain("Two cabs of Better Life > Rides, which is switched on for it and off again: one drives you all the way, the ride of the other is skipped. Once a second it is noted where the cab is, whether it stands, turns over or leaves the road (rides.tsv). It is free. About 5 minutes; stand near a street."));
    items.push_back(onOff("Voices of the street", &g_doVoices).explain("Two people near you and your own character try every line of the game's voices we have a name for, one after the other: which ones are said, when they begin and how long they take. Then 20 seconds of listening. Best in a busy street. About 4 minutes."));
    items.push_back(onOff("Voices: give me Jason's and Lucia's", &g_doMyVoice).explain("Only with the row above. Gives your character both main characters' voices by name for a few lines, then none again. Not tried in the game before, so it is off at first."));
    items.push_back(onOff("Ambulance and fire engine", &g_doRescue).explain("Needs Better Life > City services switched on. You are hurt a little, a real ambulance comes and the paramedics help; then a small fire burns in front of you and a fire engine puts it out. Costs $220, so it is off at first. Up to 8 minutes; stand in a street."));
    items.push_back(onOff("A patrol car fetches somebody", &g_doPickup).explain("Somebody of the test stands before you with their hands up. A patrol car of Better Life > City services comes, an officer puts them on the back seat and it drives off with them. Four pictures. The part is switched on for it and off again. It costs nothing. About 2 minutes, 6 at most."));
    items.push_back(onOff("My own arrest as a scene", &g_doOwnArrest).explain("You get one star beside an officer of the test, stand still and give up. The parts Police Supremacy, City services and Prison do the rest: cuffs, the patrol car, 40 seconds of the ride, the police station of Hamlet, a yes to the sentence, and out again. Then once more with the part switched off on the way, and once more running away. After each it is checked that cuffs, stars, controls, place and money are back. It costs nothing. Up to 12 minutes."));
    items.push_back(onOff("Talking to people", &g_doTalk).explain("Talks to somebody in the street through Better Life > Conversations, which is switched on for it and off again: the short right click, the time, the way to a meal, a compliment. Then each posture somebody can take, with a picture. They walk with you, are arrested and let go, ring the police, run and fight; a star comes and goes. It costs nothing. About 4 minutes; stand in a street."));
    items.push_back(onOff("People: hands up, fight, run", &g_doPeds).explain("One person on a quiet road is told to raise their hands, cower, fight and run, each in several ways one after the other: what the game says of it, how high the hands are, how fast they go, and a picture of each. You cannot be hurt and get no star. About 4 minutes."));
    items.push_back(onOff("People: hands up alone", &g_doHands).explain("Only the raised hands of the row above, in every way we know of, with a picture of each: the one where the hands stay up is the one the menu should use. Not needed when the row above is on. About a minute and a half."));
    items.push_back(onOff("What is shown when", &g_doScenes).explain("With every widget on: walking, armed, a fight, two stars, a question, a call, a black screen, the menu, driving, a chase, as a passenger and standing about. For each a picture and what stood on the screen. About 4 minutes."));
    items.push_back(onOff("Money and goods", &g_doMoney).explain("A dollar into the wallet and out again, a hundred dollars out of the account and in again, an apple into the bag and out again. After each the number of the game itself is compared, and at the end all is as before, also when you stop the test. The saves are copied first. About half a minute."));
    items.push_back(onOff("Clock, finds, weapons, water, flight, cabin", &g_doWidgets).explain("The six later widgets, each where it has something to show: an apple into the bag and out again, a car, a fall, 45 seconds under water, a boat and a helicopter off Ocean Beach. A picture of each, and what each of them read in the log. About 4 minutes."));
    items.push_back(onOff("Your own radio", &g_doRadio).explain("Two tones that are too soft to be heard are played from a folder of the test: how far the song is, next, pause and the end are read back, every row of the radio goes through its texts, and the widget is photographed in its six skins. It looks whether Windows says what plays on this PC, without pressing or changing anything there. Everything goes back afterwards."));
    items.push_back(onOff("Homes and real doors", &g_doHomes).explain("Goes to a house with a lock on its door: the door is unlocked, walked into and locked again, and the house is viewed. Then a cheap home is bought and sold through Better Life > Home and sleep. That part runs with a copy of your settings meanwhile, and wallet and account are brought back to the same dollar. About 3 minutes, 6 at most."));
    items.push_back(onOff("Documents and City services", &g_doCity).explain("Reads every document on the phone, takes the metro one stop from Downtown and calls an ambulance. Costs about $225 and the clock goes on, so it is off at first. The parts of Better Life it needs are switched on for it and off again. About 2 minutes."));
    items.push_back(onOff("Lua mods: every switch and what it does", &g_doMods).explain("Every built-in mod and every part of Better Life alone: each switch, choice and slider both ways and back, then its values step by step (hunger, thirst, alcohol, wounds, money) and what the mod does then. Uses money and a store of its own, yours stay as they are. All values: mod-values.tsv beside the report. About 40 minutes."));
    items.push_back(onOff("Pictures for the gallery", &g_doShow).explain("Without the test's banner. In a car park in Vice City: the five studios with a car, a gun, your character, clothes and models, then widgets, menu, mod library, evening, questions. Then the topics: clothing, police, companions, phone, chaos, driving, the world map and the prison. The gun is given for the pictures and taken away again. Everything is put back. About 20 minutes."));
    items.push_back(onOff("Pictures of widgets and menu", &g_doPictures).explain("Every widget design and every tab, one picture each. About 2 minutes."));
    items.push_back(onOff("Tour of the prisons and the island", &g_doTour).explain("The prisons of Hamlet and Leonida (11 places and the spots in their rooms) and Crude Islands: ground, interiors, people, police, vehicles, props, free room. About 5 minutes."));
    items.push_back(onOff("Prison: yard, guards and night", &g_doProbe).explain("A minute in each prison yard, guards, prisoners and a dog that walk there, a floodlight, a red light and a car alarm at night, the police station and a warehouse of Hamlet. About 5 minutes."));
    items.push_back(onOff("Prison: station and yard", &g_doCustody).explain("The part Prison of Better Life: 30 seconds in the police station, each thing to do, a minute in the prison yard and a second time, Stop it, bail answered with no and with yes, a sentence of one minute, the part switched off inside, and a death in custody with the infirmary. No arrest. The bail of two minutes is paid out of your account and given back right away. It costs what the game takes for a death, and the game may save by itself; your save points are not touched. About 9 minutes."));
    items.push_back(onOff("Island: heights of the ground", &g_doIsland).explain("A 20 m grid over Crude Islands, and the flattest place for a building. About 1 minute."));
    items.push_back(onOff("Island: how many props", &g_doProps).explain("Puts up to 300 small props on the flat place, counts them and removes them. Only with the heights."));
    items.push_back(onOff("Let the police arrest me", &g_doArrest).explain("At the very end, one real arrest: unarmed and hands up among the officers of Hamlet, which answer of the game tells it, then the question of the part Prison, a yes, the police station and out again. It costs what an arrest costs, about $15,000 in Hamlet, and the game saves by itself afterwards; your save points are not touched. Off at first. Up to 5 minutes."));
    items.push_back(onOff("Watch my next arrest", &g_watch, [](bool on) { vhtour::setWatch(on); }).explain("Get arrested once outside a mission while you play: when it is seen, when the screen goes black, where you come out and what it costs. It changes nothing."));
    if (!g_results.empty()) {
        int n[4] = {};
        for (const Result& r : g_results) ++n[r.verdict];
        items.push_back(headline(fmt("Results: %d pass, %d fail, %d to look at, %d skipped", n[PASS], n[FAIL], n[LOOK], n[SKIP])));
        for (int v : {static_cast<int>(FAIL), static_cast<int>(LOOK), static_cast<int>(PASS), static_cast<int>(SKIP)})
            for (const Result& r : g_results)
                if (r.verdict == v) {
                    MenuRow i = buttonFor(std::string(kVerdict[v]) + "  " + r.name, [] {}).explain(r.detail);
                    i.read.live = std::make_shared<std::string>(kVerdict[v]);
                    i.caption = r.name;
                    items.push_back(std::move(i));
                }
    }
    replacePageItems(RELEASE_TEST_P, std::move(items));
}
void showTab() {  // the tab is there while Labs is on, and as long as a test runs or somebody reads it
    const bool want = g_labsEnabled || g_on || (!g_book.way.empty() && g_book.way.back() == RELEASE_TEST_P);
    auto& tabs = g_groups.pages[9];
    const auto at = std::find(tabs.begin(), tabs.end(), RELEASE_TEST_P);
    if (want == (at != tabs.end())) return;
    if (want) tabs.push_back(RELEASE_TEST_P);
    else tabs.erase(at), g_groups.lastPage[9] = 0;
}
// What the run costs a frame beyond its steps (the banner, the recording, the looks at mission and keys): summed while a run is on, said
// in the summary. Two readings of the fine clock a frame, and none while no run is on.
struct FrameCost { long long all = 0, steps = 0; int frames = 0; } g_frameCost;
long long fineClock() { LARGE_INTEGER n; QueryPerformanceCounter(&n); return n.QuadPart; }
double fineMicros(long long ticks) { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return static_cast<double>(ticks) * 1e6 / static_cast<double>(f.QuadPart); }
void frameCostSay() {
    const FrameCost c = std::exchange(g_frameCost, {});
    if (c.frames) line(fmt("TIME the test's own frame: %d frames, %.0f microseconds a frame beyond its steps, %.0f in the steps", c.frames, fineMicros(c.all - c.steps) / c.frames, fineMicros(c.steps) / c.frames));
}
void tickInner();
void tick() {
    if (!g_on) return tickInner();  // without a run: measured 2026-12-26 in a rehearsal at 3 to 10 microseconds a frame
    const long long from = fineClock();
    tickInner();
    g_frameCost.all += fineClock() - from, ++g_frameCost.frames;
}
void tickInner() {
    showTab();
    const ULONGLONG now = clockNow();
    reapShot();
    static bool wasOpen = false, wasLabs = false;
    const bool open = g_open && !g_book.way.empty() && g_book.way.back() == RELEASE_TEST_P;
    if (open && (!wasOpen || g_rebuild || wasLabs != g_labsEnabled)) buildPage(), g_rebuild = false, wasLabs = g_labsEnabled;
    wasOpen = open;
    vhtour::tick();
    markerTick();
    vhkeep::tick();  // before the word file is looked at
    if (!g_on) vhauto::tick(), modsRecover(), lifeRecover(), launchRecover(), radioRecover(), owesTick(), closedTell();
    carsBackTick();  // also after the run: the last car may come back when it is over
    moneyTick();
    estateTick();
    owesWatch();
    ownTick();
    if (g_watch && !vhtour::g_watch.on) g_watch = false, g_rebuild = true;  // it has seen its arrest
    if (!g_on) return;
    const Ped p = me();
    if ((custodyLoose() || borrowedLoose()) && g_on) {  // the player goes away and comes back, perhaps with a new body
        if (!p.valid()) return;
        g_home.who = p;
    }
    const bool arrested = vhtour::g_watch.began != 0 || custodyLoose();
    // A mission that begins in the middle is left alone, and so is a game that loads: everything is put back and you stay where you are
    // (no way back, that would be the next disturbance). Looked at twice a second; a mission has to be read twice, a loading screen has
    // to stay four seconds: one odd reading ends nothing. A death in custody and an arrest go through dark screens of their own.
    Outside& out = g_outside;
    if (now >= out.at || now + 1000 < out.at) {
        out.at = now + 500;
        const bool loads = !rehearsal() && DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE;
        if (loads) out.loadSeen = now;
        out.loading = loads && !arrested ? out.loading + 1 : 0;
        out.mission = p.valid() && !arrested && vhrules::missionStops(vinco::weather::missionNow(), vinco::weather::activityNow(), rehearsal() != 0) ? out.mission + 1 : 0;
        if (out.loading >= 8) return finish("ended: the game loads");
        if (out.mission >= 2) return finish("ended: a mission began");
    }
    if (!p.valid() || (!arrested && ENTITY::IS_ENTITY_DEAD(p))) return stop("ended: you died or the game took your character away");
    if (!(p == g_home.who) && !arrested) return stop("ended: another character");
    if (keyDownRaw(VK_BACK) && gameInFront()) {
        if (!g_stopHeld) g_stopHeld = now;
        if (now - g_stopHeld > 1000) { g_stopHeld = 0; return stop("stopped with Backspace"); }
    } else g_stopHeld = 0;
    recTick();
    roundTick();
    pixelsTick();
    keepAwake(now);
    if (g_steps.empty()) return finish("done");
    if (const std::string& at = rehearsalAsks().stopAt; g_fresh && !at.empty() && g_steps.front().say.find(at) != std::string::npos) return stop("stopped by the rehearsal");
    banner();
    const bool first = g_fresh;
    if (first) g_since = now, g_fresh = false, g_phase = 0;
    const ULONGLONG t = first ? 0 : std::max<ULONGLONG>(1, now - g_since);  // 0 once only: the clock stands still for 16 ms
    Step& s = g_steps.front();
    if (first) g_partNow = vhrules::partOf(s.say, g_partNow), line("STEP " + s.say);  // the last one in the log is where a crash happened
    const bool late = t > s.most;
    bool over = late;
    if (late) {  // cut off: what it wanted to see is open, and the summary says so (until 2026-12-26 only a line in the log did)
        line("step \"" + s.say + "\" took too long: going on");
        result(SKIP, "Not run to its end: " + s.say, fmt("it took longer than the %.0f s it has and was cut off", static_cast<double>(s.most) / 1000.0));
    } else {
        std::string threw;
        bool thrown = false;
        try {
            if (const std::string& in = rehearsalAsks().throwIn; !in.empty() && s.say.find(in) != std::string::npos) throw std::runtime_error("the rehearsal asked for it");
            const long long from = fineClock();
            over = s.run(t);
            g_frameCost.steps += fineClock() - from;
        } catch (const std::exception& e) {
            thrown = true, threw = e.what();
        } catch (...) {
            thrown = true, threw = "something that is no std::exception";
        }
        if (!g_on) return;  // the step ended the run itself: nothing of it is left
        if (thrown) {  // one step may not take the run's way back with it: god mode, the camera and what is held are given back
            result(FAIL, "The test itself: " + s.say, "the step threw: " + threw);
            return stop("ended: a step of the test threw");
        }
    }
    if (!over) return;
    PartTime& part = partTime(g_partNow);
    part.ms += now - g_since, ++part.steps, part.cut += late;
    g_steps.pop_front(), g_quiet = false, g_fresh = true;
}
bool running() { return g_on; }
void shutdown() {  // the plugin goes: what holds you is let go
    vhtour::shutdown();
    mapWorkerStop();
    bridgeEnd();
    tipsEnd();
    escWorkerStop();
    radioEnd();
    if (g_shotThread.joinable()) g_shotThread.join();
}
}  // namespace vhrt
#include "release_rows.inc"
#include "release_mirror.inc"
#include "release_new.inc"
#include "release_people.inc"
#include "custody_probe.inc"
#include "ownarrest_probe.inc"
#include "release_radio.inc"
#include "release_money.inc"
#include "release_saves.inc"
#include "release_more_widgets.inc"
#include "release_minimap.inc"
#include "release_interface.inc"
#include "estate_probe.inc"
#include "release_owes.inc"
#include "peds_probe.inc"
#include "release_scene.inc"
#include "talk_probe.inc"
#include "esc_probe.inc"
#include "release_launch.inc"
#include "release_setup.inc"
#include "release_screens.inc"
#include "release_mods.inc"
#include "release_rounds.inc"
#include "release_mirror_compare.inc"
#include "release_mirror_hold.inc"
#include "release_callcount.inc"
#include "release_maplist.inc"
#include "release_blipkinds.inc"
#include "release_review.inc"
#include "release_nearest.inc"
#include "release_borrowed.inc"
#include "release_wholescene.inc"
#include "release_carparts.inc"
#include "release_scenes.inc"
#include "release_showcase.inc"
#include "release_standing.inc"
#include "snow_probe.inc"
#include "air_probe.inc"
#include "snow_map_probe.inc"
#include "snow_rows_probe.inc"
#include "snow_roof_probe.inc"
#include "release_horn.inc"
#include "release_onsite.inc"
#include "release_gametalk.inc"
#include "release_talkreach.inc"
#include "release_hazards.inc"
#include "release_faults.inc"
#include "release_sunset.inc"
#include "release_fire.inc"
#include "release_head.inc"
#include "release_hair.inc"
#include "release_street_clothes.inc"
#include "release_drive.inc"
#include "release_autodrive.inc"
#include "release_softdrive.inc"
#include "release_stickers.inc"
#include "release_radioheard.inc"
#include "release_pixels.inc"
#include "release_builder.inc"
#include "release_menu_look.inc"
#include "release_crash_search.inc"
#include "release_dualsense.inc"
#include "release_car_pictures.inc"
namespace vhrt {
bool carOfOurs(const Entity& e) {  // a car the test has out now
    for (const Entity& own : {Entity(g_car), Entity(g_proof), Entity(g_probeCar), Entity(g_nearest.cars[0]), Entity(g_nearest.cars[1]), Entity(g_backroomRun.car), Entity(g_topic.car), Entity(istudio::g_ent)}) if (own.valid() && own == e) return true;
    if (carPicCar(e) || carMirrorThing(e)) return true;
    for (const Entity& own : g_topic.made) if (own == e) return true;
    return std::any_of(g_spawned.begin(), g_spawned.end(), [&](const SpawnedEntity& s) { return s.e == e; });
}
}  // namespace vhrt
#include "release_auto.inc"
#include "release_keep.inc"
bool luaRests() { return vhrt::g_modsRest; }
namespace vhgs { bool releaseTestRuns() { return vhrt::running(); } }  // hud_scene.inc
namespace vhrt {
// What the test has in its hands when the menu goes: you, on the way or on show, and what it had put into the world.
void heldBy(std::vector<vinco::Left>& all, const Ped& you) {
    if (!g_on) return;
    vinco::Left l;
    l.who = you, l.whole = l.unseen = true;
    l.ignored = true;  // several of its scenes let the police or nobody notice you
    if (g_held) l.still = l.onward = true, l.goal = g_home.start;
    all.push_back(l);
    vinco::Left car;
    if (g_carHeld.valid()) car.who = g_carHeld, car.still = true, all.push_back(car);
    std::vector<Entity> own = {g_car, g_proof, g_probeCar, g_probeLight, g_officer, g_person, g_block, g_backroomRun.car};
    own.insert(own.end(), g_topic.made.begin(), g_topic.made.end());
    own.insert(own.end(), g_props.begin(), g_props.end());
    own.insert(own.end(), {Entity(g_carPic.cars[0]), Entity(g_carPic.cars[1]), Entity(g_carMir.car), Entity(g_carMir.glass)});
    for (const Entity& e : own) {
        vinco::Left helper;
        helper.who = e, helper.away = true;
        if (e.valid()) all.push_back(helper);
    }
}
}  // namespace vhrt
#else
#include "lua_tests.inc"  // the normal version: the tests of the mods alone, behind a switch
bool luaRests() { return false; }
namespace vhgs { bool releaseTestRuns() { return vhrt::running(); } }
#endif
