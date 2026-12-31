// Our wardrobe and our workshop where the game has its own (2026-12-27). Beside the clothes shops' and the repair shops' own service stands
// a hint with a key of its own; it opens the studio at the place (vehicle_studio.inc, g_site). The game's service, its key and its hint stay
// as they are, so whoever does not press ours notices nothing.
//
// Where: the clothes shops and repair shops of Map markers' file of places, and no other. Wardrobes in flats have no known place yet.
// When: never in a mission, a scene or a load, never wanted or in a fight, and not over another screen; the same signs close what is open
// (onsite_core.h says which). Closing goes through setMenuOpen(), so the game has its input back as after the menu itself.
//
// "Instead of the game's" is made ready (onsite::Swap) and locked: nobody has measured yet what the game calls these windows and which key
// closes them cleanly. Both stand below as unknown; the questions 660 to 663 of the release test ask for them.
namespace vhonsite {
int g_wardrobe = onsite::BESIDE, g_workshop = onsite::BESIDE, g_key = 0;  // the rows
const std::vector<std::string> kKeys = {"U", "K", "B", "I"};
struct Theirs { uint32_t window = 0; void (*closes)() = nullptr; };  // the game's own window here, and its own way to close it
const Theirs kTheirs[3] = {};
bool proven(int place) { return kTheirs[place].window && kTheirs[place].closes; }
int wayOf(int place) { return onsite::wayNow(place == onsite::WARDROBE ? g_wardrobe : g_workshop, proven(place)); }

int g_prompt = 0, g_offered = onsite::NOWHERE, g_spot = -1, g_offerKey = -1;
onsite::Swap g_swap[3];

std::vector<onsite::Spot> g_others;  // the shops of other kinds, read with them
const std::vector<onsite::Spot>& spots() {
    static std::vector<onsite::Spot> all;
    static ULONGLONG next = 0;
    if (!all.empty() || GetTickCount64() < next) return all;
    next = GetTickCount64() + 30000;
    std::ifstream in(scriptsFolder() / L"better-life" / L"parts" / L"map-markers" / L"places.txt");
    onsite::Spot s;
    for (std::string line; std::getline(in, line);) {
        if (onsite::spotOf(line, &s)) all.push_back(s);
        else if (onsite::otherOf(line, &s)) g_others.push_back(s);
    }
    if (!all.empty()) logLine(("VINCO: our wardrobe and workshop: " + std::to_string(all.size()) + " shops known").c_str());
    return all;
}
onsite::World worldNow(bool open) {
    onsite::World w;
    const Ped p = me();
    w.there = p.valid() && ENTITY::DOES_ENTITY_EXIST(p);
    if (!w.there) return w;
    w.loading = DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT();
    w.dead = ENTITY::IS_ENTITY_DEAD(p) || vhgs::theEnd();
    w.mission = vhgs::missionMayRun();
    w.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0;
    static int health = 0;
    const int h = ENTITY::GET_ENTITY_HEALTH(p);
    w.fighting = PED::IS_PED_SHOOTING(p) || PED::IS_PED_IN_MELEE_COMBAT(p) || (open && h < health - 3);  // or you are hurt
    health = h;
    for (const uint32_t part : {vhstate::kHudPauseMenu, vhstate::partHash("map"), vhstate::partHash("settings_menu"), vhstate::partHash("saveload_menu")})
        w.paused = w.paused || vhgs::hudShown(part) == 1;
    if (!open) {  // under ours the camera is ours, and the game stands behind it
        w.scene = vhgs::sceneRuns() && !vhgs::onlyFilmed();
        w.screen = vhgs::readScreen() || vhscreens::up() || vhphoneui::onScreen().w > 0.f;
        w.menu = g_open || g_arrange;
    }
    if (const Vehicle v = myVehicle(); v.valid()) {
        w.car = true, w.moving = ENTITY::GET_ENTITY_SPEED(v) > 1.5f;
        w.stolen = VEHICLE::IS_VEHICLE_STOLEN(v) != FALSE, w.road = vhx::roadVehicle(ENTITY::GET_ENTITY_MODEL(v));
    }
    return w;
}
void offerGoes() {
    if (g_prompt) vhpanels::close(g_prompt);
    g_prompt = 0, g_offered = onsite::NOWHERE, g_spot = -1;
}
bool open(int place) {
    if (vstudio::atPlace() || vstudio::undoRuns()) return false;
    if (const char* const why = onsite::whyNot(place, worldNow(false), false); *why) {
        logLine((std::string("VINCO: our ") + (place == onsite::WARDROBE ? "wardrobe" : "workshop") + " stays shut: " + why).c_str());
        return false;
    }
    offerGoes();
    setMenuOpen(true);
    vstudio::open();
    if (!vstudio::atPlace()) vstudio::siteBegin(place);
    logLine(place == onsite::WARDROBE ? "VINCO: our wardrobe is open" : "VINCO: our workshop is open");
    return true;
}
// vh.open_wardrobe(): a room or a camper of a mod has a wardrobe. With the row on Off, or where ours may not open, the way it always was.
void openForMod() {
    if (g_wardrobe != onsite::OFF && open(onsite::WARDROBE)) return;
    setMenuOpen(true), vstudio::openWardrobe();
}
void offer(int place, int spot) {
    if (g_prompt && g_offered == place && g_spot == spot && g_offerKey == g_key) return;
    offerGoes();
    vhnote::Prompt p;
    p.text = place == onsite::WARDROBE ? "VINC\xC3\x98 wardrobe" : "VINC\xC3\x98 workshop";
    p.key = kKeys[static_cast<size_t>(std::clamp(g_key, 0, static_cast<int>(kKeys.size()) - 1))][0];
    p.use = [place] { open(place); };
    g_prompt = vhpanels::prompt(std::move(p), nullptr, {}, 1.f);  // beside you, at the wheel low in the middle: the shop has no exact place
    g_offered = place, g_spot = spot, g_offerKey = g_key;
}
// For the page renderer (tests): VINCO_HINT_DEMO=1 shows the wardrobe's hint, 2 the workshop's; a second figure is the panel text size.
bool demoHint() {
    static const std::string demo = [] {
        char v[8] = {};
        return GetEnvironmentVariableA("VINCO_TEST_RUN", v, sizeof(v)) && GetEnvironmentVariableA("VINCO_HINT_DEMO", v, sizeof(v)) ? std::string(v) : std::string();
    }();
    if (demo.empty()) return false;
    if (demo.size() > 1) vhpanels::g_textSize = std::clamp(demo[1] - '0', 0, 3);
    offer(demo[0] == '2' ? onsite::WORKSHOP : onsite::WARDROBE, 0);
    return true;
}
void tick() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 200;
    if (vstudio::atPlace()) {
        offerGoes();
        const int place = vstudio::g_site;
        const char* why = onsite::whyNot(place, worldNow(true), true);
        if (!*why && vhesc::emergency()) why = "everything of the menu is off";
        if (!*why) return;
        logLine((std::string("VINCO: at a place: closed, ") + why).c_str());
        vstudio::close();
        return notify(std::string(place == onsite::WARDROBE ? "The wardrobe was closed: " : "The workshop was closed: ") + why);
    }
    if (demoHint()) return;
    if (g_wardrobe == onsite::OFF && g_workshop == onsite::OFF) return offerGoes();
    const Ped p = me();
    if (!p.valid()) return offerGoes();
    const int place = myVehicle().valid() ? onsite::WORKSHOP : onsite::WARDROBE, way = wayOf(place);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    // The file has the door or the middle of the front; the wardrobes of the larger shops stand up to 26 m behind it (their rooms, 2026-12-25).
    const float inside = place == onsite::WARDROBE && INTERIOR::GET_INTERIOR_FROM_ENTITY(p) ? onsite::kIndoors : 0.f;
    const int spot = way == onsite::OFF ? -1 : onsite::spotAt(spots(), place, at.x, at.y, at.z, inside + (g_offered == place ? 3.f : 0.f));
    if (spot >= 0 && place == onsite::WARDROBE && onsite::closerOther(g_others, spots()[static_cast<size_t>(spot)], at.x, at.y, at.z)) return offerGoes();
    if (spot < 0 || vstudio::undoRuns() || vhesc::emergency()) return offerGoes();
    const onsite::World w = worldNow(false);
    if (way == onsite::INSTEAD && !g_swap[place].givenUp()) {  // locked until proven() is true
        onsite::World behind = w;
        behind.screen = false;  // the window it waits for
        switch (g_swap[place].look(vhgs::hudShown(kTheirs[place].window) == 1, !*onsite::whyNot(place, behind, false), now)) {
        case onsite::Swap::Do::closeTheirs: kTheirs[place].closes(); break;
        case onsite::Swap::Do::openOurs: open(place); break;
        default: break;
        }
        return offerGoes();
    }
    if (*onsite::whyNot(place, w, false)) return offerGoes();
    offer(place, spot);
}
void shutdown() { offerGoes(); }

// ---- the rows ---------------------------------------------------------------------------------------------------------------
void chosen(int place) {  // counts at once: what is open closes first
    int& way = place == onsite::WARDROBE ? g_wardrobe : g_workshop;
    if (vstudio::g_site == place) vstudio::close();
    offerGoes();
    if (way != onsite::INSTEAD || proven(place)) return;
    way = onsite::BESIDE;
    notify("Not proven on this version yet: it stays beside the game's.");
}
}  // namespace vhonsite
