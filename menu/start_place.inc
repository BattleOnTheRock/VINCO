// "Where you start after loading" (SETTINGS > System): the menu's side of start_place_core.h. Pulled in by platform_pages.inc before
// save_pages.inc, which says when the game saves, keeps the text of the place with that save and brings it back after a load.
// Script thread only. Nothing here touches a save: you are moved, as with a teleport.

namespace vhsaves { extern bool g_statesOn; extern vhsave::Keeper g_keeper; void rebuildPage(); }
namespace vhesc { extern std::atomic<bool> g_covering; }  // esc_menu.inc: the loading page is up

namespace vhwhole { bool dark(), start(const std::string& text); bool on(); void readSwitch(), stop(const char* why); extern std::string g_text; }  // scene.inc: the vehicles and people round you

namespace vhback {
using namespace vhstart;

int g_mode = SAVED;                 // the row; kept in VINCO_Theme.ini (menu.cpp)
std::string g_text = "{}";          // the place that goes with the save the game goes on from
std::string g_event;                // start_place, waiting for the mods
std::string g_last = "Nothing loaded yet";  // for the page and the release test
int g_lastEnd = -1;                 // -1 nothing yet, 0 not done, 1 done, 2 the game had you there itself
float g_lastOff = -1.f;             // m from the place when it was over

Place g_calm;                       // the last place where you stood quietly
ULONGLONG g_calmAt = 0, g_screenAt = 0;  // the loading screen was up then, 0: never seen by this menu

Way g_way;
Place g_place;                      // where the way leads
Vector3 g_from{};                   // where the game had put you
Vehicle g_along{};                  // this car comes along, no copy is made: the one the game gave you back, or the copy of the first try
LentGuard g_hold;
bool g_byHand = false, g_darkened = false;
Rolling g_roll;                     // your car goes on once you see it
bool g_shifted = false;             // it could not be put at the very place
int g_pinned = 0;                   // the room that is kept loaded on the way
ULONGLONG g_heldAt = 0, g_checkAt = 0;
std::string g_wholeText;            // the release test gives a scene of its own
bool g_asLoad = false;              // the release test: by hand, but you and your car are given back as after a load
bool g_trial = false;               // the measuring round (scene.inc): also tries what nobody has seen work yet
constexpr ULONGLONG kRoomMost = 6000;  // ms for the room; then the ground alone decides

void logIt(const std::string& text) { logLine(("VINCO: start place: " + text).c_str()); }
std::string at(const Place& p) {
    char b[96];
    snprintf(b, sizeof(b), "%.1f %.1f %.1f", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
    return b;
}
Vector3 spotOf(const Place& p) { return vec(p.x, p.y, p.z); }
bool knows() { return vhsaves::g_statesOn && vhsaves::g_keeper.ready(); }  // without the states nobody knows which save this is
int modeNow() { return g_mode == SAVED && !knows() ? static_cast<int>(ASK) : g_mode; }
bool holdsPage() { return !g_byHand && (!g_way.arrived() || vhwhole::dark()); }  // the loading page stays (esc_menu.inc), at most a minute

// ---- a vehicle as it is, and as it was -------------------------------------------------------------------------------------------
Worn wornNow(const Vehicle& v) {
    Worn w;
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return w;
    static const bool knowsEngine = nativeExists(0xD33613CFE552CF8Aull) != FALSE;  // as the cruise control reads it (game_state.inc)
    const auto part = [](float read) { return std::isfinite(read) ? std::clamp(read, 0.f, 1.f) : -1.f; };
    w.engine = part(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v)), w.hull = part(VEHICLE::GET_VEHICLE_BODY_HEALTH(v));
    w.dirt = VEHICLE::_0x08DEC77710F86AAA(v);
    for (int i = 0; i < kDoors; ++i) {
        if (VEHICLE::_IS_VEHICLE_DOOR_BROKEN(v, i)) w.lost |= 1u << i;
        else if (VEHICLE::IS_VEHICLE_DOOR_FULLY_OPEN(v, i)) w.open |= 1u << i;
    }
    for (int i = 0; i < kTyres; ++i) if (VEHICLE::IS_VEHICLE_TYRE_BURST(v, i, FALSE)) w.flat |= 1u << i;
    for (int i = 0; i < kPanes; ++i) if (!VEHICLE::IS_VEHICLE_WINDOW_INTACT(v, i)) w.down |= 1u << i;  // also no when it is only rolled down
    if (knowsEngine) w.runs = vh::invoke<BOOL>(0xD33613CFE552CF8Aull, v) != FALSE ? 1 : 0;
    w.siren = VEHICLE::IS_VEHICLE_SIREN_ON(v) ? 1 : 0;
    return w;
}
// Only for the worse: nothing here mends a car.
void wear(const Vehicle& v, const Worn& w, bool engineToo = true) {
    const Worn has = wornNow(v);
    if (w.dirt >= 0.f) VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, w.dirt);
    for (int i = 0; i < kDoors; ++i) {
        const unsigned bit = 1u << i;
        if (w.lost & ~has.lost & bit) VEHICLE::SET_VEHICLE_DOOR_BROKEN(v, i, TRUE);
        else if (w.open & ~has.open & ~has.lost & bit) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, i, FALSE, FALSE);
    }
    for (int i = 0; i < kTyres; ++i) if (w.flat & ~has.flat & (1u << i)) VEHICLE::SET_VEHICLE_TYRE_BURST(v, i, TRUE, 1000.f);
    for (int i = 0; i < kPanes; ++i) if (w.down & ~has.down & (1u << i)) VEHICLE::ROLL_DOWN_WINDOW(v, i);  // rolled down and not smashed: nobody can say which it was
    if (w.hull >= 0.f && w.hull < has.hull - 0.02f) VEHICLE::SET_VEHICLE_BODY_HEALTH(v, hullFor(w.hull));
    if (w.engine >= 0.f && w.engine < has.engine - 0.02f) VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, engineFor(w.engine));
    if (engineToo && w.runs == 1) VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
    if (engineToo && w.runs == 0) VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, TRUE);
}
std::string wornWords(const Worn& w) {
    char b[200];
    snprintf(b, sizeof(b), "engine %.2f, body %.2f, dirt %.2f, doors open %X, gone %X, tyres flat %X, windows down %X, running %d, siren %d", static_cast<double>(w.engine), static_cast<double>(w.hull), static_cast<double>(w.dirt),
             w.open, w.lost, w.flat, w.down, w.runs, w.siren);
    std::string log;
    log += b;
    return log;
}

// ---- noted --------------------------------------------------------------------------------------------------------------------
Stand standNow() {
    Stand s;
    const Ped p = me();
    s.there = p.valid() && ENTITY::DOES_ENTITY_EXIST(p);
    if (!s.there) return s;
    s.dead = ENTITY::IS_ENTITY_DEAD(p) || vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0;  // IS_PED_BEING_ARRESTED
    s.mission = vhgs::missionRuns() == 1;
    s.dark = CAM::IS_SCREEN_FADED_OUT() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    const Vehicle v = myVehicle();
    const Ped driver = v.valid() ? Ped(VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1)) : Ped{};
    s.inCar = v.valid(), s.driving = s.inCar && driver == p, s.alone = s.inCar && !driver.valid();
    s.dives = !s.inCar && PED::IS_PED_SWIMMING_UNDER_WATER(p) != FALSE;
    const Entity body = mover();
    s.water = ENTITY::IS_ENTITY_IN_WATER(body) != FALSE;
    s.height = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(body, FALSE);
    s.falling = !s.inCar && ENTITY::IS_ENTITY_IN_AIR(p) && s.height > 1.6f;
    return s;
}
// How you are, beside where: read with every place, given back only after a load.
void youNow(Place& p) {
    const Ped you = me();
    p.health = ENTITY::GET_ENTITY_HEALTH(you), p.armour = PED::VI_GET_PED_VITAL(you, 1);
    if (p.gun) {
        p.ammoKind = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(you, p.gun);
        if (p.ammoKind) p.ammo = WEAPON::GET_PED_AMMO_BY_TYPE(you, p.ammoKind);
    }
    p.room = INTERIOR::GET_INTERIOR_FROM_ENTITY(you);
    const Vector3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(mover(), FALSE);
    p.vx = v.x, p.vy = v.y, p.vz = v.z;
    if (p.car) return;
    p.pose = PED::IS_PED_SWIMMING(you) ? Place::SWIMS : PED::IS_PED_DUCKING(you) ? Place::CROUCHES : Place::STANDS;
    if (p.pose == Place::STANDS && PED::IS_PED_USING_ANY_SCENARIO(you, FALSE))
        for (const Emote& e : kEmotes) if (PED::IS_PED_USING_SCENARIO_HASH(you, e.hash)) { p.pose = Place::POSES, p.scene = e.hash; break; }
}
Place placeNow(bool withParts) {
    Place p;
    const Entity body = mover();
    if (!body.valid()) return p;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(body, FALSE);
    p.any = true, p.x = at.x, p.y = at.y, p.z = at.z, p.h = ENTITY::GET_ENTITY_HEADING(body), p.who = host::bodyWho();
    p.side = CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING(), p.up = CAM::GET_GAMEPLAY_CAM_RELATIVE_PITCH(), p.gun = wsReadWeaponInHand();
    if (const Vehicle v = myVehicle(); v.valid()) {
        p.car = ENTITY::GET_ENTITY_MODEL(v), p.water = ENTITY::IS_ENTITY_IN_WATER(v) != FALSE;
        p.worn = wornNow(v);
        for (int seat = -1; seat < 7; ++seat) if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat) == me()) { p.seat = seat; break; }
        if (withParts) {
            p.parts.resize(kPartsMost);
            const int n = getVehicleParts(v, p.parts.data(), static_cast<int>(p.parts.size()));
            p.whole = n >= 0 && n <= static_cast<int>(kPartsMost);
            p.parts.resize(p.whole ? static_cast<size_t>(n) : 0);
        }
    }
    youNow(p);
    return p.any = sound(p), p;
}
std::string youWords(const Place& p) {
    char b[260];
    snprintf(b, sizeof(b), "health %d, armour %.0f, ammunition %d, posture %d (%08X), room %d, seat %d, %.1f m/s", p.health, static_cast<double>(p.armour), p.ammo, p.pose, static_cast<unsigned>(p.scene), p.room, p.seat,
             static_cast<double>(std::sqrt(p.vx * p.vx + p.vy * p.vy + p.vz * p.vz)));
    std::string log;
    log += b;
    return log;
}
// The game begins to save: the place of this very moment.
void gameSaves() {
    if (g_way.runs()) return logIt("the game saves while you are on the way: the place of before stays with it");
    const Stand s = standNow();
    const char* const no = unfit(s);
    Place p = forSave(s, no ? Place{} : placeNow(true), g_calm, g_calmAt ? GetTickCount64() - g_calmAt : ~0ull);
    if (p.any && p.late && s.there && !s.dead) p.health = ENTITY::GET_ENTITY_HEALTH(me()), p.armour = PED::VI_GET_PED_VITAL(me(), 1);  // these are of the save itself, wherever you are
    g_text = write(p);
    if (p.any) logIt("you there: " + youWords(p) + (p.car ? "; the vehicle: " + wornWords(p.worn) : std::string()));
    logIt("the game saves" + (p.any ? " at " + at(p) + (p.car ? ", in a vehicle with " + std::to_string(p.parts.size()) + " parts" : ", on foot") : std::string(": no place is kept")) +
          (no ? std::string(" (") + no + (p.any ? ", so it is the one of " + std::to_string(p.late) + " s before)" : ")") : ""));
}
void noteCalm(ULONGLONG now) {
    static ULONGLONG next = 0;
    if (now < next || g_way.runs()) return;
    next = now + 1000;
    if (unfit(standNow())) return;
    // The list of parts is long: read again only when it is another car, or once in half a minute.
    static ULONGLONG partsAt = 0;
    const bool again = now - partsAt > 30000;
    Place p = placeNow(false);
    if (!p.any) return;
    if (p.car && (again || p.car != g_calm.car || !g_calm.whole)) p = placeNow(true), partsAt = now;
    else if (p.car) p.whole = g_calm.whole, p.parts = std::move(g_calm.parts);
    g_calm = std::move(p), g_calmAt = now;
}

// ---- after a load ---------------------------------------------------------------------------------------------------------------
void report(bool done, const std::string& why) {
    if (g_byHand) return;
    char b[220];
    snprintf(b, sizeof(b), "{\"done\":%s,\"known\":%s,\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"car\":%s,\"why\":\"", done ? "true" : "false", g_place.any ? "true" : "false", static_cast<double>(g_place.x), static_cast<double>(g_place.y),
             static_cast<double>(g_place.z), g_place.car ? "true" : "false");
    g_event = b + why + "\"}";
}
void notDone(const std::string& why, const std::string& tell = {}) {
    g_last = "Not taken back: " + why, g_lastEnd = 0;
    logIt("you stay where the game put you: " + why);
    report(false, why);
    if (!tell.empty()) notify(tell);
}
void unpin() { if (const int room = std::exchange(g_pinned, 0)) INTERIOR::UNPIN_INTERIOR(room); }
bool begin(const Place& p, ULONGLONG loadedAt, bool byHand) {
    g_hold.giveBack(), unpin(), g_roll = {}, g_shifted = false, g_checkAt = 0;
    g_place = p, g_along = {}, g_byHand = byHand, g_darkened = false, g_lastOff = -1.f;
    g_from = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
    g_way.begin(GetTickCount64(), loadedAt);
    return true;
}
// MATCHED: it is certain which save was loaded, and g_text is the place that was kept with it.
void loaded(bool matched) {
    const ULONGLONG now = GetTickCount64();
    vhwhole::stop("another save was loaded"), vhwhole::readSwitch();
    g_way = {}, g_hold.giveBack(), unpin(), g_roll = {}, g_checkAt = 0, g_byHand = false, g_place = read(matched ? g_text : "{}");
    if (g_mode != SAVED) return logIt(g_mode == GAME ? "a load: the row leaves you where the game puts you" : "a load: the mod Come back here asks");
    // The menu itself was loaded again in the middle of the game: nobody loaded a save.
    if (!g_screenAt && vhsaves::g_keeper.loads() < 2) return logIt("the menu came into a running game: nothing was loaded, you stay");
    if (now - g_screenAt > 120000 && g_screenAt) return notDone("it became clear too late which save this is");
    if (!matched) return notDone("VINCO does not know this save", "Where you saved is not known for this save. From the next time the game saves it is");
    if (!g_place.any) return notDone("no place was kept with this save", "Where you saved is not known for this save. From the next time the game saves it is");
    if (const int who = host::bodyWho(); who >= 0 && g_place.who >= 0 && who != g_place.who) return notDone("the place belongs to the other character");
    begin(g_place, g_screenAt ? g_screenAt : now, false);
    logIt("a load: you saved at " + at(g_place) + (g_place.late ? " (" + std::to_string(g_place.late) + " s before the save)" : "") + ", the game has you " +
          std::to_string(static_cast<int>(distanceBetween(g_from, spotOf(g_place)))) + " m away");
}
// The row: to the place of the last save, now.
void goByHand() {
    const Place p = read(g_text);
    if (!p.any) return notify("No place yet: it is kept when the game saves");
    if (g_way.runs() || g_tp.phase != 0) return notify("You are on the way already");
    if (!me().valid() || !vhgs::playing()) return notify("Not now: you are not playing");
    if (distanceBetween(ENTITY::GET_ENTITY_COORDS(mover(), FALSE), spotOf(p)) < kThere) return notify("You stand there already");
    if (g_place = p; p.water && !g_allowLibrarySpawn) return notify("You saved on the water: that needs your boat, and so SETTINGS > Labs > experimental spawning");
    begin(p, 0, true);
}

// ---- on the way -------------------------------------------------------------------------------------------------------------------
void darken(ULONGLONG ms) { g_luaGame.dim(1.f, static_cast<uint32_t>(ms), "Back to where you saved ..."), g_darkened = true; }
void lighten() { if (std::exchange(g_darkened, false)) g_luaGame.dim(0.f, 900, ""); }
void put(const Entity& e, Vector3 to, float heading) {
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, to, FALSE, FALSE, FALSE, 0.f);  // SET_ENTITY_COORDS put a car 0.6 m too high (2026-12-24)
    ENTITY::SET_ENTITY_HEADING(e, heading);                                // radians
    ENTITY::SET_ENTITY_VELOCITY(e, vec(0.f, 0.f, 0.f));
}
// The car the game gave back with the save, when it is the one you were driving: near the spot where the game had put you.
Vehicle gamesOwn() {
    if (!g_place.car) return {};
    for (const Vehicle& v : {myVehicle(), Vehicle(PLAYER::GET_PLAYERS_LAST_VEHICLE())})
        if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v) && !ENTITY::IS_ENTITY_DEAD(v) && ENTITY::GET_ENTITY_MODEL(v) == g_place.car &&
            distanceBetween(ENTITY::GET_ENTITY_COORDS(v, FALSE), g_from) < 60.f)
            return v;
    return {};
}
void move() {
    const Ped p = me();
    if (g_way.tries > 1) vhwhole::stop("the game took you elsewhere");
    if (g_way.tries == 1) g_along = gamesOwn();
    darken(0);
    if (myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(p, FALSE, FALSE);
    g_hold.hold(p, true);
    STREAMING::REQUEST_COLLISION_AT_COORD(spotOf(g_place));
    if (g_place.room && !g_pinned && INTERIOR::IS_VALID_INTERIOR(g_place.room)) g_pinned = g_place.room, INTERIOR::PIN_INTERIOR_IN_MEMORY(g_pinned);
    g_heldAt = GetTickCount64();
    put(p, spotOf(g_place), g_place.h);
    logIt("you are put there" + (g_way.tries > 1 ? ", time no. " + std::to_string(g_way.tries) + ": the game had moved you" : std::string()) + (CAM::IS_SCREEN_FADED_OUT() ? ", in the game's own dark" : ", in a dark of ours"));
}
// Your car at its place, and you at its wheel. Empty: it is there, else why not.
std::string bringCar() {
    const Ped p = me();
    std::vector<Entity> around;
    std::vector<Spot> others;
    nearbyListOf(p, around, false);
    for (const Entity& e : around) {
        if (!e.valid() || e == g_along || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
        const Vector3 q = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        if (std::fabs(q.z - g_place.z) < 4.f) others.push_back({q.x, q.y});
    }
    Spot spot{g_place.x, g_place.y};
    if (!freeSpot(g_place, others, &spot)) return "other cars take all the room there";
    const Vector3 to = vec(spot.x, spot.y, g_place.z);
    Vehicle v = g_along;
    const bool own = v.valid() && ENTITY::DOES_ENTITY_EXIST(v);
    if (own) {
        put(v, to, g_place.h);
    } else {
        if (!g_allowLibrarySpawn) return "experimental spawning is off";
        v = {};
        if (!spawnVehicle(g_place.car, to, g_place.h, &v) || !v.valid()) return "the game refused it";
        rememberSpawn(v, "vehicle", g_place.car);
        if (g_place.whole) {
            std::vector<uint32_t> has(kPartsMost);
            const int n = std::min(getVehicleParts(v, has.data(), static_cast<int>(has.size())), static_cast<int>(kPartsMost));
            int off = 0, refused = 0;
            setBreadcrumb("start place: the parts of your car are changed");  // for a crash report
            for (int i = 0; i < n; ++i)
                if (std::find(g_place.parts.begin(), g_place.parts.end(), has[static_cast<size_t>(i)]) == g_place.parts.end()) off += removeVehiclePart(v, has[static_cast<size_t>(i)]) ? 1 : 0;
            for (const uint32_t id : g_place.parts) refused += addVehiclePart(v, id) ? 0 : 1;
            setBreadcrumb(g_crumb.c_str());
            logIt("your car as a copy: " + std::to_string(g_place.parts.size()) + " parts, " + std::to_string(off) + " of the model's own taken off, " + std::to_string(refused) + " refused");
        }
    }
    if (!g_place.water) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE);
    PHYSICS::ACTIVATE_PHYSICS(v);
    g_hold.giveBack();
    PED::SET_PED_INTO_VEHICLE(p, v, g_place.seat);  // alone on another seat the game puts you at the wheel (seen on 2026-12-25)
    wear(v, g_place.worn);
    g_along = v, g_shifted = std::hypot(spot.x - g_place.x, spot.y - g_place.y) > 1.f;
    logIt(std::string(own ? "the car that was there came along" : "your car is there") + (g_shifted ? ", a little further on: somebody parks there" : ""));
    return {};
}
void goBack(const std::string& why, const std::string& tell) {  // to where the game had put you
    if (g_way.moved && me().valid()) put(me(), g_from, ENTITY::GET_ENTITY_HEADING(me()));
    g_hold.giveBack(), unpin(), lighten();
    g_way = {}, g_roll = {}, g_checkAt = 0;
    notDone(why, tell);
}
// Health, armour and ammunition of the save, when the game gave you something else. Not by hand: the row would be a way to heal.
void giveYou() {
    const Ped p = me();
    std::string said;
    const auto log = [&](const char* what, double from, double to) { char b[80]; snprintf(b, sizeof(b), "%s%s %.0f -> %.0f", said.empty() ? "" : ", ", what, from, to), said += b; };
    if (const int has = ENTITY::GET_ENTITY_HEALTH(p), want = healthFor(g_place, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE)); want > 0 && has > 0 && want != has)
        ENTITY::SET_ENTITY_HEALTH(p, want, Entity{}, FALSE, FALSE), log("health", has, want);
    if (const float has = PED::VI_GET_PED_VITAL(p, 1), want = armourFor(g_place, PED::VI_GET_PED_VITAL_MAX(p, 1)); want >= 0.f && std::fabs(want - has) >= 1.f)
        PED::VI_SET_PED_VITAL(p, want, 1), log("armour", static_cast<double>(has), static_cast<double>(want));
    if (g_place.ammoKind && g_place.ammo >= 0 && WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, g_place.gun) == g_place.ammoKind)
        if (const int has = WEAPON::GET_PED_AMMO_BY_TYPE(p, g_place.ammoKind); has != g_place.ammo) WEAPON::SET_PED_AMMO_BY_TYPE(p, g_place.ammoKind, g_place.ammo, 0xBC9403C8u), log("ammunition", has, g_place.ammo);
    logIt("you: " + (said.empty() ? "health, armour and ammunition are those of the save" : said));
}
void takePosture() {
    const Ped p = me();
    if (g_place.car) return;
    if (g_place.pose == Place::POSES && g_place.scene) TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, g_place.scene, 0, TRUE, 0, -1.0f, FALSE);
    if (g_place.pose == Place::CROUCHES && g_trial) TASK::TASK_DUCK(p, 1500);  // nobody has seen yet what it does with you
}
void land() {
    const Ped p = me();
    put(p, spotOf(g_place), g_place.h);
    std::string without;
    if (g_place.car) without = bringCar();
    if (!without.empty() && g_place.water) return goBack("you saved on the water, and " + without, "You saved on the water, and your boat cannot be brought there: you stay where the game put you");
    g_hold.giveBack();
    if (g_place.gun && WEAPON::HAS_PED_GOT_WEAPON(p, g_place.gun, 0, FALSE)) WEAPON::SET_CURRENT_PED_WEAPON(p, g_place.gun, TRUE, 0, FALSE, FALSE, 0);  // only one you have
    const bool asLoad = !g_byHand || g_asLoad;
    if (asLoad) giveYou();
    takePosture();
    CAM::_CUT_GAMEPLAY_CAM_TO_RELATIVE_HEADING_AND_PITCH(g_place.side, g_place.up);
    g_checkAt = GetTickCount64() + 2500;
    if (without.empty() && asLoad && speedFor(g_place, g_shifted, 1000.f) != 0.f) g_roll.begin(GetTickCount64());
    if (darken(0); !vhwhole::start(g_wholeText.empty() ? vhwhole::g_text : g_wholeText)) lighten();  // in development and off: then it says no
    logIt("the ground is there" + (without.empty() ? std::string() : ", without your car: " + without));
    g_last = "Taken back to where you saved" + (without.empty() ? std::string() : ", without your car: " + without), g_lastEnd = 1;
    report(true, without);
    notify(without.empty() ? std::string("You are where you saved") : "You are where you saved, without your car: " + without);
}

float roomAhead(const Vehicle& v) {  // m of free road before it
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE);
    const float h = ENTITY::GET_ENTITY_HEADING(v), far_ = 70.f;
    const auto hit = vinco::viewing::ray(vec(at.x, at.y, at.z + 0.3f), vec(at.x - std::sin(h) * far_, at.y + std::cos(h) * far_, at.z + 0.6f), v);
    return hit.any ? hit.distance : 1000.f;
}
void goOn(ULONGLONG now, bool screen) {
    if (!g_roll.on) return;
    const Vehicle v = myVehicle();
    const bool wheel = v.valid() && v == g_along && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) == me();
    const bool clear = !screen && !vhesc::g_covering && !CAM::IS_SCREEN_FADED_OUT() && !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_SCREEN_FADING_IN() && vhgs::playing() && g_way.arrived() && !vhwhole::dark();
    switch (g_roll.step(now, clear, wheel, wheel ? ENTITY::GET_ENTITY_SPEED(v) : 0.f)) {
        case Rolling::WAIT: return;
        case Rolling::NEVER: return logIt("your car stays where it is: " + std::string(wheel ? "it moves already, or it took too long" : "you are not at its wheel"));
        case Rolling::GO: break;
    }
    const float room = roomAhead(v), speed = speedFor(g_place, g_shifted, room);
    char b[120];
    snprintf(b, sizeof(b), "your car goes on with %.1f m/s, %.0f m are free before it", static_cast<double>(speed), static_cast<double>(room));
    logIt(b);
    if (speed != 0.f) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, speed, FALSE);
    g_checkAt = now + 1500;
}
void lookAgain(ULONGLONG now) {  // for the log: what of it the game kept
    if (!g_checkAt || now < g_checkAt) return;
    g_checkAt = 0;
    if (!me().valid()) return;
    const Place is = placeNow(false);
    logIt("afterwards: " + youWords(is) + (is.car ? "; the vehicle: " + wornWords(is.worn) : std::string()));
}

void tick() {
    const ULONGLONG now = GetTickCount64();
    const bool screen = DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE;
    if (screen) g_screenAt = now;
    goOn(now, screen), lookAgain(now);
    if (!g_way.runs()) {
        if (!vhgs::releaseTestRuns()) noteCalm(now);
        return;
    }
    Signs s;
    const Ped p = me();
    s.now = now, s.loading = screen || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS(), s.black = CAM::IS_SCREEN_FADED_OUT() != FALSE;
    s.there = p.valid() && ENTITY::DOES_ENTITY_EXIST(p) && !ENTITY::IS_ENTITY_DEAD(p);
    // A talk is no reason to stay: the game begins a small one a few seconds after most loads (logs of 2026-12-24).
    s.story = vhgs::missionRuns() == 1;
    if (s.there) {
        const Vector3 here = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
        s.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0;
        s.off = distanceBetween(here, spotOf(g_place)), s.fromGame = g_byHand ? 1e9f : distanceBetween(here, g_from);
        if (g_way.phase == Way::HOLDS) STREAMING::REQUEST_COLLISION_AT_COORD(spotOf(g_place)), s.ground = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(p) != FALSE && (!g_pinned || INTERIOR::IS_INTERIOR_READY(g_pinned) || now - g_heldAt > kRoomMost);
        s.fell = !g_place.water && g_place.pose != Place::SWIMS && here.z < g_place.z - 3.f && std::hypot(here.x - g_place.x, here.y - g_place.y) < 12.f && ENTITY::IS_ENTITY_IN_AIR(mover());
        if (g_way.phase == Way::WAITS && !g_byHand) {
            // The game itself moves you during its second dark? Then that is the place it means, and the log has it for once and for all.
            if (s.fromGame > 5.f && s.black) logIt("the game moved you by " + std::to_string(static_cast<int>(s.fromGame)) + " m before we did"), g_from = here, s.fromGame = 0.f;
        }
    }
    switch (g_way.step(s)) {
        case Way::NOTHING: break;
        case Way::DIM: darken(kDim); break;
        case Way::MOVE: move(); break;
        case Way::LAND: land(); break;
        case Way::SELF:
            g_last = "The game had you there itself", g_lastEnd = 2, g_lastOff = s.off;
            logIt("the game had you there itself, " + std::to_string(s.off).substr(0, 4) + " m off"), report(true, "");
            if (!g_byHand) giveYou(), takePosture();
            if (vhwhole::on() && !g_byHand && s.black && (darken(0), !vhwhole::start(vhwhole::g_text))) lighten();  // in the light the others would appear before your eyes
            break;
        case Way::DONE:
            g_lastOff = s.off;
            logIt("over: you are " + std::to_string(s.off).substr(0, 5) + " m from where you saved, " + (g_way.tries > 1 ? std::to_string(g_way.tries) + " tries" : "at the first try") + ", the game's camera is " +
                  (CAM::IS_GAMEPLAY_CAM_RENDERING() ? "on you" : "not on you"));
            unpin();
            vhsaves::rebuildPage();
            break;
        case Way::STOP: {
            const std::string why = g_way.why;
            vhwhole::stop("your own way back ended");
            if (g_way.landed) g_hold.giveBack(), unpin(), lighten(), logIt("over: " + why);  // you had arrived already
            else goBack(why, g_way.moved ? "You could not be taken to where you saved: " + why : "");
            break;
        }
    }
}
void beforeFrame() {
    if (!g_event.empty()) g_lua.event("start_place", std::exchange(g_event, {}));
}
void changed() {  // the row
    saveTheme();
    if (g_mode == SAVED && !knows()) notify("This needs the row \"Mods follow your saves\": without it nobody knows which save was loaded");
    if (g_mode != ASK) return;
    if (const size_t i = modNumber("come-back"); i != SIZE_MAX && !g_lua.mods()[i]->on) switchLuaMod(i, true);
}
std::string words() {  // for the page Saves
    const Place p = read(g_text);
    return !p.any ? "No place yet: it is kept when the game saves" : "Kept with the last save: " + at(p) + (p.car ? ", with your car" : ", on foot");
}
// vh.save_state() and save_loaded say where you start as well.
std::string withStart(std::string json) {
    if (const size_t end = json.rfind('}'); end != std::string::npos && end > 1) json.insert(end, std::string(",\"start\":\"") + kModeWords[modeNow()] + "\"");
    return json;
}
}  // namespace vhback
