// VINCO: the cheat menu bundled with VINCOHook.
//
// Keyboard and mouse only. F4 opens and closes it. The mouse clicks tabs, rows and
// buttons and the wheel scrolls lists; numpad 8/2 move, 4/6 change a value, 5
// selects, 0 or Esc go back (NumLock on: with it off the numpad sends the arrow
// keys, which the game uses). While it is open the game gets no keyboard, mouse
// buttons, mouse motion or wheel (no camera turning behind the menu); the next F4
// gives everything back. Toggles are re-applied while on, because the game's own
// scripts set the same state back.
#include <windows.h>
#include <intrin.h>  // _ReturnAddress (perf.inc)
#include <malloc.h>  // _resetstkoflw (character_height.inc)
#include <psapi.h>   // the memory of this process (release_pixels.inc)

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cctype>
#include <chrono>
#include <type_traits>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <limits>
#include <regex>
#include <set>
#include <functional>
#include <iterator>
#include <mutex>
#include <random>
#include <thread>
#include <new>
#include <optional>
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <tuple>
#include <utility>

#include "../hook/build_number.h"
#include "candidate_store.h"
#include "events_core.h"
#include "fault_notes.h"
#include "catalog_logger.h"
#include "luahost.h"
#include "mod_meters.h"
#include "marker_colours.h"
#include "mod_index.h"
#include "mod_split.h"
#include "mod_foreign.h"
#include "crash_search.h"
#include "last_run.h"
#include "cheats.h"
#include "foreign_host.h"
#include "foreign_mods.h"
#include "mod_profiles.h"
#include "notes_core.h"
#include "widget_base.h"
#include "widget_looks.h"
#include "widget_words.h"
#include "hud_scene.h"
#include "screens_small.h"
#include "bag_look.h"
#include "screens_sample.h"
#include "phone_core.h"
#include "phone_check.h"
#include "street_names.h"
#include "map_labels.h"
#include "features/radio_play.h"
#include "features/radio_apps.h"
#include "features/part_memory.h"
#include "features/studio_parts.h"
#include "radio_files.h"
#include "map_camera.h"
#include "world_signs.h"
#include "map_places_draw.h"
#include "place_icons.h"
#include "minimap_draw.h"
#include "speech.h"
#include "discovery_core.h"
#include "nearby_entity_buffer.h"
#include "clothes_live.h"
#include "travel_goals.h"
#include "forward/MD.weapons.h"
#include "forward/R6.weapons.h"
#include "hub_ui.h"
#include "vinco_ui.h"
#include "mod_shelf.h"
#include "mod_links_view.h"
#include "key_words.h"
#include "util/windows_help.h"
#include "game_lists.h"
#include "gear_sets.h"
#include "saved_sets.h"
#include "held_on_one.h"
#include "file_once.h"
#include "word_search.h"
#include "save_builder.h"
#include "save_guard.h"
#include "nearest_vehicle.h"
#include "game_write.h"
#include "save_states.h"
#include "start_place_core.h"
#include "person_name.h"
#include "widget_places.h"
#include "widget_file.h"
#include "widget_layout.h"
#include "interface_file.h"
#include "interface_now.h"
#include "mini_ui.h"
#include "input_layers.h"
#include "thumb_atlas.h"
#include "signal_recorder.h"
#include "wallet_inventory.h"
#include "text_core.h"
#include "file_core.h"
#include "files_check.h"
#include "mods_key.h"
#include "kept_file.h"
#include "settings_file.h"
#include "late_writer.h"
#include "keys_core.h"
#include "list_core.h"
#include "row_names.h"
#include "page_rows.h"
#include "hazards_core.h"
#include "air_core.h"
#include "pad_feel_core.h"
#include "soft_drive_core.h"
#include "firemode_core.h"
#include "horn_core.h"
#include "sunset_core.h"
#include "car_pictures_core.h"
#include "id_pictures_core.h"
#include "paint_kinds.h"
#include "release_car_stand.h"
#include "onsite_core.h"
#include "studio_clear.h"
#include "gun_view.h"
#include "features/game_answers.h"
#include "features/game_hints.h"
#include "features/hand_meal.h"
#include "features/key_game.h"
#include "features/snow.h"
#include "features/snow_cover.h"
#include "game/own_picture.h"
#include "model_drive_core.h"
#include "stickers_core.h"
#include "wishes.h"
#include "kept_switches.h"
#include "garage_lots.h"
#include "garage_moves.h"
#include "features/autodrive.h"
#include "features/body.h"
#include "features/dresser.h"
#include "features/salon.h"
#include "features/street.h"
#include "features/fleet.h"
#include "features/moving.h"
#include "features/small.h"
#include "util/own_loudness.h"
#include "features/training.h"
#include "features/viewing.h"
#include "game/bag.h"
#include "game/image.h"
#include "game/ledger.h"
#include "game/texts.h"
#include "guard_combat.h"
#include "ped_tasks_core.h"
#include "interior_sets_data.h"
#include "aim_memory.h"
#include "borrowed_guard.h"
#include "left_behind.h"
#include "saved_places.h"
#include "sky_kinds.h"
#include "slot_tabs.h"
#include "talk_reach.h"
#include "part_slots.h"
#include "world_math.h"

#include "../sdk/vinco/natives.h"
#include "compat.h"
#include "folders.h"
#include "layers.h"
#include "old_files.h"
#include "release_test.h"
#include "launch_sound_win.h"  // here, because Windows' headers may not stand inside our namespace

namespace vhcompat {  // the running game is one of the supported builds (compat.h)
inline bool known() { return find(getGameVersion()) != nullptr; }
}  // namespace vhcompat

namespace {

// The game's own hash of a name.
uint32_t joaat(const char* s) { return s ? textcore::nameHash(s) : 0; }

Vector3 vec(float x, float y, float z) { return {x, y, z, 0.f}; }

// Recent activity (dashboard): newest first, the last 40 results of actions and toggles.
struct ActivityEntry { std::string stamp, text; };
std::deque<ActivityEntry> g_activity;
std::mutex g_activityLock;

// Text a helper already wrote to the log and returns for the caller to notify(): logged once, not twice.
std::string g_loggedForNotify;

void logForNotify(const std::string& text) {
    logLine(("VINCO: " + text).c_str());
    g_loggedForNotify = text;
}

// 2026-12-20: clean recording mode - one key hides everything VINCO draws (widgets, Lua shapes, notifications); the
// menu still shows when it is opened. Notifications go on into the log and the activity list.
bool g_cleanMode = false;
// Headings are radians in this game: 0 north, growing to the left, 0 to 2 pi (measured 2026-12-22: the forward vector is
// (-sin h, cos h) of the raw value; our note of 2026-12-21 said degrees and was wrong). Setting one and spawning take
// radians too. Everything here that counts in degrees reads it through headingDeg.
constexpr float kQuarterTurn = 1.5707963f, kHalfTurn = 3.1415927f;
float headingDeg(const Entity& e) { return ENTITY::GET_ENTITY_HEADING(e) * 57.2957795f; }

#include "notes_queue.inc"  // 2026-12-22: the panels, or the cards as before
#include "phone_state.inc"  // 2026-12-22: our apps on the phone
#include "car_pictures_state.inc"  // 2026-12-27: pictures of your own cars
namespace vhface { void tick(); void shutdown(); std::string state(int who, std::string* why); void take(int who, std::string* why); void remove(int who); }  // id_pictures.inc
#include "screens_state.inc"  // 2026-12-24: the screens of the mods
void rememberActivity(const std::string& s) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "%02u:%02u:%02u", t.wHour, t.wMinute, t.wSecond);
    std::lock_guard<std::mutex> lock(g_activityLock);
    g_activity.push_front({stamp, s});
    if (g_activity.size() > 40) g_activity.pop_back();
}
// The only way to tell the player something: on the screen, in the log and in the list of recent activity.
// FROM: the folder of the mod that says it, so that the panels know what belongs together (notes_rules.h).
void notifyFrom(const std::string& from, const std::string& s) {
    if (s.empty()) return;
    vhpanels::tell(s, from);
    if (s != g_loggedForNotify) logLine(("VINCO: " + s).c_str());
    g_loggedForNotify.clear();
    rememberActivity(s);
}
void notify(const std::string& s) { notifyFrom(std::string(), s); }

Ped me() { return PLAYER::PLAYER_PED_ID(); }

bool g_gravityOn = false;
int g_gravityFor = 0;  // 0 everyone, 1 only you, 2 only the world
void gravityChanged();
Vehicle myVehicle() { return PED::GET_VEHICLE_PED_IS_USING(me(), FALSE); }
// In a cab, a patrol car or with a friend at the wheel: what only the driver needs stays away then (user, 2026-12-23): speedometer with
// limit and warning lights, trip computer, cruise control, navigation, rear-view mirror, reversing camera.
bool ridingAlong() {
    const Ped p = me();
    const Vehicle v = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);  // myVehicle(), without asking for the player a second time
    return v.valid() && PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) && VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != p;
}
Vehicle wheelVehicle() { return ridingAlong() ? Vehicle{} : myVehicle(); }  // the one you drive or are getting into
int g_wheelDrawn = 0;  // pictures with one of these displays, for the release test
#include "world_helpers.inc"

// What has to be moved to move you: your vehicle, or you.
Entity mover() {
    const Vehicle v = myVehicle();
    return v.valid() ? v : me();
}

Vector3 g_undoSpot{};
bool g_undoValid = false;
// Without a way back: for steps every frame and for the second half of a teleport.
void placeAt(Entity e, Vector3 p) {
    if (e.valid()) ENTITY::SET_ENTITY_COORDS(e, p, FALSE, FALSE, FALSE, FALSE, -1.f);
}
// Moving you keeps the place you leave for "Undo last teleport".
void teleport(Entity e, Vector3 p) {
    if (e.valid() && e == mover()) {
        ::vhfault::step("teleport");
        g_undoSpot = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        g_undoValid = true;
    }
    placeAt(e, p);
}

// The first ground below this very height: under a roof the floor. False, and z stays, where nothing is loaded.
bool groundUnder(Vector3 at, float* z) {
    Out<float> height;
    Out<Vector3> slope;
    if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(at, height.cell(), slope.cell()) || !std::isfinite(height.value())) return false;
    if (z) *z = height.value();
    return true;
}
// The topmost ground, also a roof.
bool groundZ(Vector3 at, float* z) {
    at.z = 1000.f;
    return groundUnder(at, z);
}

// Is a window of this process in front, the game's or our overlay's? Under Wine also when Windows names no window at all (issue #5).
// Any thread. Asked for each key and frame, so the answer counts until Windows' clock goes on, which is about one frame.
bool gameInFront() {
    static std::atomic<uint64_t> kept{0};  // the time, and in the lowest bit the answer
    const uint64_t now = GetTickCount64() << 1, before = kept.load(std::memory_order_relaxed);
    if ((before & ~1ull) == now) return before & 1;
    DWORD owner = 0;
    const HWND front = GetForegroundWindow();
    if (front) GetWindowThreadProcessId(front, &owner);
    const bool wine = vinco::hook && (vinco::hook->facts & VINCO_ON_WINE);
    const bool yes = front ? owner == GetCurrentProcessId() : wine;
    kept.store(now | (yes ? 1 : 0), std::memory_order_relaxed);
    return yes;
}

#include "pad_state.inc"
// Down, for a feature that shares the key with the game: "up" while the menu keeps the keys to itself.
bool keyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0 && gameInFront(); }
// Down, also when we keep the key from the game; the pad's buttons too.
bool keyHeld(int vk) { return vhpad::is(vk) ? vhpad::held(vk) : keyDownRaw(vk) && gameInFront(); }

PlayerWishes g_wish;  // every switch and choice of the first pages (wishes.h)
const float kRates[] = {1.25f, 1.5f, 2.f, 2.5f, 3.f, 4.f, 5.f};
const float kScales[] = {1.f, 0.75f, 0.5f, 0.25f};
const float kDensity[] = {0.f, 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};

namespace vhgs { extern bool g_densNative[2]; int scaleStreets(const std::array<float, 4>& times); std::string streetNumbers(); }  // game_state.inc: Parked cars / Scenario people set their native themselves
constexpr float kPower[] = {1.f, 2.f, 5.f, 10.f, 25.f, 50.f};
const char* const kGravity[] = {"Normal", "Low", "Very low", "None"};
const float kWind[] = {-1.f, 0.f, 3.f, 8.f, 12.f};  // m/s; below 0: as the weather has it
int g_rain = 0, g_wind = 0;                         // the rows Rain and Wind speed
// An entry of one of these tables. A number out of a damaged settings file means the nearest one.
template <std::size_t N>
float ofTable(const float (&table)[N], int entry) { return table[std::clamp(entry, 0, static_cast<int>(N) - 1)]; }

// The times of day the page Time offers, one button each.
struct DayTime { const char* caption; int hour; const char* help; };
constexpr DayTime kDayTimes[] = {
    {"Clock to morning", 7, "Sets the game's clock to 07:00."},
    {"Clock to midday", 12, "Sets the game's clock to 12:00."},
    {"Clock to evening", 19, "Sets the game's clock to 19:00."},
    {"Clock to midnight", 0, "Sets the game's clock to 00:00."}};

// The game's weathers and what the row calls them.
struct WeatherWord { const char* game; const char* shown; };
constexpr WeatherWord kWeatherWords[] = {
    {"sunny", "Sunny"},                      {"am_clear", "Clear"},
    {"highpressure", "High pressure"},       {"am_mixed", "Mixed"},
    {"fog", "Fog"},                          {"am_fog", "Heavy fog"},
    {"am_heavyrain", "Heavy rain"},          {"am_thunder_storm", "Thunderstorm"},
    {"am_thunder_lightning_au", "Lightning"}, {"am_tropical_storm", "Tropical storm"},
    {"hurricane", "Hurricane"}};
constexpr auto weatherColumn(const char* WeatherWord::*side) {
    std::array<const char*, std::size(kWeatherWords)> column{};
    for (std::size_t i = 0; i < column.size(); ++i) column[i] = kWeatherWords[i].*side;
    return column;
}
constexpr auto kWeathers = weatherColumn(&WeatherWord::game), kWeatherNames = weatherColumn(&WeatherWord::shown);

// Weapon sets. Which weapons a set has stands in forward/R6.weapons.h. The game has sets of its
// own for its cheat codes, but it gives none of them to the story's characters (tried 2026-12-13), and they are in none of its files
// (looked through 2026-12-16): so a set is given weapon by weapon.
const char* const kLoadoutNames[] = {"Basic", "Gunslinger", "Heavy", "Stealth"};
const char* const kLoadoutDescriptions[] = {
    "Pistols, SMGs and shotguns, given one by one the game's way (Give Weapon page).",
    "Every pistol and revolver, given one by one the game's way.",
    "Assault rifles, machine guns, launchers and thrown weapons, given one by one the game's way.",
    "Sniper rifles, tactical rifles, pistols and melee weapons, given one by one the game's way."};
int g_loadout = 0;

#include "feats.inc"

float distanceBetween(const Vector3& a, const Vector3& b);
namespace vhgs { void nearbyCarsShared(float radius, int max, std::vector<Entity>* out); }  // minimap_marks.inc: the scan the mods share
// The first free seat as vhnear counts them. False: this is nothing to sit in, or its seats cannot be read: a vehicle that is only half
// loaded, at which the call breaks off (the hook catches that and says so).
bool freeSeat(const Vehicle& v, int* seat) {
    *seat = vhnear::kNoSeat;
    const int others = std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v), 0, 32);
    if (vinco::lastCall != VINCO_CALL_DONE) return false;
    for (int i = vhnear::kWheel; i < others; ++i) {
        const bool free = VEHICLE::IS_VEHICLE_SEAT_FREE(v, i) != FALSE;
        if (vinco::lastCall != VINCO_CALL_DONE) return false;
        if (free) return *seat = i, true;
    }
    return others > 0 || VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, vhnear::kWheel).valid();  // a trailer has no seat at all
}
void enterNearestVehicle() {
    constexpr float kReach = 50.f;
    const Ped p = me();
    if (!p.valid()) return;
    std::vector<Entity> cars;
    vhgs::nearbyCarsShared(kReach, 64, &cars);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const Vehicle mine = myVehicle();
    std::vector<vhnear::Candidate> all(cars.size());
    for (std::size_t i = 0; i < cars.size(); ++i) {
        const Vehicle& v = cars[i];
        if (v == mine || !ENTITY::DOES_ENTITY_EXIST(v) || ENTITY::IS_ENTITY_DEAD(v)) continue;
        all[i].metres = distanceBetween(ENTITY::GET_ENTITY_COORDS(v, FALSE), at);
        all[i].usable = freeSeat(v, &all[i].seat);
    }
    const vhnear::Choice best = vhnear::choose(all, kReach);
    if (best.found == vhnear::Found::nothing) return notify("No vehicle you can use within 50 m");
    if (best.found == vhnear::Found::allFull) return notify("Every vehicle within 50 m is full");
    PED::SET_PED_INTO_VEHICLE(p, cars[best.at], all[best.at].seat);
}

void travelTo(Entity who, Vector3 at, float heading);  // platform_pages.inc: you are held until the ground there has loaded
Ped otherCharacter() { return PLAYER::VI_GET_SECONDARY_PLAYER_PED(); }
void bringOtherCharacter() {
    const Ped other = otherCharacter();
    if (!other.valid()) return notify("The other character is not in the world right now. Try again later");
    placeAt(other, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 2.5f, 0.f)));
    notify("The other character stands in front of you now");
}
void goToOtherCharacter() {
    const Ped other = otherCharacter();
    if (!other.valid()) return notify("The other character is not in the world right now. Try again later");
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(other, FALSE);
    const bool inAir = ENTITY::IS_ENTITY_IN_AIR(other) != FALSE;
    char b[128];
    snprintf(b, sizeof(b), "VINCO: the other character is at %.1f %.1f %.1f%s", at.x, at.y, at.z, inAir ? ", in the air" : "");
    logLine(b);
    // Outside of the story the game keeps them high above the map (seen 2026-12-22: the player came out above the clouds).
    if (at.z < -100.f || at.z > 700.f || inAir) return notify("The game keeps the other character off the map right now, so there is nowhere to go");
    const Entity who = mover();
    travelTo(who, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(other, vec(0.f, -2.5f, 0.f)), ENTITY::GET_ENTITY_HEADING(who));
}

// Your vehicle; without one it says so.
bool vehicleOrSay(Vehicle& v) {
    v = myVehicle();
    if (!v.valid()) notify("Not in a vehicle");
    return v.valid();
}
// The same for a button: without a vehicle it does nothing, and says so only when it should.
void withVehicle(bool say, void (*work)(Vehicle)) {
    if (const Vehicle v = myVehicle(); v.valid()) work(v);
    else if (say) notify("Not in a vehicle");
}
void vehicleDoors(bool open) {
    Vehicle v;
    if (!vehicleOrSay(v)) return;
    if (!open) return VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE);
    for (int door = 0; door < 6; ++door) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, door, FALSE, FALSE);
}
void fixTyres() {
    Vehicle v;
    if (!vehicleOrSay(v)) return;
    for (int tyre = 0; tyre < 8; ++tyre) VEHICLE::SET_VEHICLE_TYRE_FIXED(v, tyre);
}
void repairVehicle() {
    Vehicle v;
    if (!vehicleOrSay(v)) return;
    // 1.0 is whole in this game: its code books a damage as 1.0 minus the value (read 2026-12-22).
    VEHICLE::SET_VEHICLE_FIXED(v);
    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, 1.f);
    VEHICLE::SET_VEHICLE_BODY_HEALTH(v, 1.f);
    VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH(v, 1.f);
    VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f);
}

#include "forward/K8.repair.inc"

void flipVehicle() {
    Vehicle v;
    if (!vehicleOrSay(v)) return;
    ENTITY::SET_ENTITY_ROTATION(v, vec(0.f, 0.f, ENTITY::GET_ENTITY_ROTATION(v, 2).z), 2, TRUE);
}
void boost(float add) {  // m/s more; 0 stops the car
    Vehicle v;
    if (!vehicleOrSay(v)) return;
    VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, add == 0.f ? 0.f : ENTITY::GET_ENTITY_SPEED(v) + add, FALSE);
}
void step(float fwd, float up) {  // metres, on foot too
    const Entity e = mover();
    if (e.valid()) teleport(e, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e, vec(0.f, fwd, up)));
}

#include "forward/K9.inc"
#include "forward/K6.weather.inc"

void addHours(int h) {
    const int minutes = CLOCK::GET_CLOCK_MINUTES();
    const int hour = ((CLOCK::GET_CLOCK_HOURS() + h) % 24 + 24) % 24;
    ::vhfault::step("time-set");
    CLOCK::SET_CLOCK_TIME(hour, minutes, 0, FALSE);
    char b[32];
    snprintf(b, sizeof(b), "Time %02d:%02d", hour, minutes);
    notify(b);
}

Ped g_lastYou;               // you in the last tick: in a reload the game can no longer be asked
ULONGLONG g_lastSlow = 0;  // when tickHeld last did what is done every half second

// No-clip holds one thing: you, or the vehicle you use. Whatever it lets go of is solid again and free to move.
Entity g_noclipHeld;
void holdAsGhost(const Entity& e) {
    if (g_noclipHeld == e) return;
    if (g_noclipHeld.valid() && ENTITY::DOES_ENTITY_EXIST(g_noclipHeld)) {
        ENTITY::SET_ENTITY_COLLISION(g_noclipHeld, TRUE, TRUE, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(g_noclipHeld, FALSE);
    }
    g_noclipHeld = e;
}
void tickNoclip() {
    const Entity e = mover();
    if (!e.valid()) return;
    holdAsGhost(e);  // you got in or out: what you left is no ghost any more
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    ENTITY::SET_ENTITY_COLLISION(e, FALSE, FALSE, FALSE);
    const auto axis = [](int plus, int minus) { return (keyDown(plus) ? 1.f : 0.f) - (keyDown(minus) ? 1.f : 0.f); };
    const float along = axis('W', 'S'), sideways = axis('D', 'A'), up = axis(VK_SPACE, VK_CONTROL);
    if (along == 0.f && sideways == 0.f && up == 0.f) return;
    // Where the camera looks, not the line from the camera to you: that one is nothing in first person and points past you over the
    // shoulder.
    const Vector3 look = CAM::GET_GAMEPLAY_CAM_ROT(2);
    const Vector3 ahead = vinco::forwardOf(look), right = vinco::forwardOf(vec(0.f, 0.f, look.z - kQuarterTurn));
    const float way = (keyDown(VK_SHIFT) ? 60.f : 15.f) * std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    placeAt(e, vec(at.x + (ahead.x * along + right.x * sideways) * way, at.y + (ahead.y * along + right.y * sideways) * way,
                   at.z + (ahead.z * along + up) * way));
}
void stopNoclip() { holdAsGhost(Entity{}); }


// ---------------------------------------------------------------------------
// Labs (System > Labs): new features behind one master switch, OFF by default. The native of
// each is there in this build and takes these arguments, and its name fits what its code does; what it
// does in the game has not been seen yet. Nothing is applied while the master is OFF.
// ---------------------------------------------------------------------------
bool g_labsEnabled = false;
void myVehiclesAddCurrent(const char* source, bool quiet);
void myVehiclesTick();
bool g_infiniteBreath = false;  // confirmed in game 2026-12-11, was the Lab row "Infinite underwater breath"
// Infinite focus [Lab]: _SET_PLAYER_SPECIAL_ABILITY_METER 0x74C5D2DAF356C98E(ped, int slot, float fraction) fills the
// meter of that slot. Which slot is the focus meter is not known (slot 0 worked in game, 2026-12-11): the slot is a
// choice, and the read-back of VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT goes to the log.
bool g_infiniteFocus = false;
int g_focusSlot = 0;
ULONGLONG g_focusNextLog = 0;
#include "forward/K10.ignore.inc"
void calmFighters(bool policeOnly);  // guards.inc
void focusFill() {
    const Ped p = me();
    if (!p.valid()) return;
    const int slot = std::clamp(g_focusSlot, 0, 3);
    PLAYER::_0x74C5D2DAF356C98E(p, slot, 1.0f);
    const ULONGLONG now = GetTickCount64();
    static int loggedSlot = -1;
    if (now >= g_focusNextLog || slot != loggedSlot) {  // once per slot, then every 10 minutes (it filled the log before)
        g_focusNextLog = now + 600000;
        loggedSlot = slot;
        char b[160];
        snprintf(b, sizeof(b), "VINCO: infinite focus: meter(player, slot %d, 1.0); read back slot %d = %.3f", slot, slot,
                 PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, slot));
        logLine(b);
    }
}
struct LabsState {
    bool strong = false;     // VEHICLE::SET_VEHICLE_STRONG
    bool noExplode = false;  // VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, FALSE)
    bool noLockon = false;   // VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(v, FALSE)
    // Each of these is undone or put back when it is switched off:
    bool armour = false;       // refill every worn armour slot (VI_GET_PED_VITAL_MAX + 0xD4074D363491668F)
    bool fuel = false;         // 0x27AF2B2CB362AC7B(vehicle, 1.0): _SET_PETROL_LEVEL_FRACTION, refill
    bool nightVision = false;  // 0x2F40D851A5AE175E(TRUE/FALSE): the game's own night vision
    bool proofs = false;       // SET_ENTITY_PROOFS(ped, 0xFF, FALSE), the old mask is read first and put back
    bool nitro = false;        // 0xF8608BD96BB7A1E7(vehicle, 1.0): nitro refill (seen in game 2026-12-16; it is not the fuel)
} g_labs;
// First-person view: 0xF800DCFF50A3EC2B(TRUE/FALSE) once per change. Confirmed in game 2026-12-08,
// so it is a normal Display row now and no longer reset by the Labs switch.
bool g_firstPerson = false;
// Confirmed in game 2026-12-08, so normal rows now (not reset by the Labs switch):
bool g_freezeTimers = false;    // Freeze mission timers: VINCOHook stops the game scripts' GET_GAME_TIMER
bool g_animalsIgnore = false;   // hunting: animals near you stop reacting to you (2026-12-12)
void animalsIgnoreRelease();
bool g_calmBystanders = false;  // EVENT::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME every frame
bool g_reserveAmmo = false;     // WEAPON 0xB97496400434A90C(ped, TRUE): infinite reserve ammo, FALSE when OFF
// Proof mask saved before "Full damage proofs" changed it, per ped.
struct { bool valid = false; Ped ped; Hash mask = 0; } g_proofsSaved;
// "Survives heavy explosions": the vehicle's own proof mask before it was set to 0xFF (round 11). SET_ENTITY_PROOFS
// (entity, mask, p2) unpacks 8 proof bits (read in the game's code); which bit is the explosion proof is not known, so
// all eight are set - that also covers bullets, fire and collisions. The old mask is read first and put back.
struct { bool valid = false; Vehicle veh; Hash mask = 0; } g_vehProofsSaved;
int g_labsTeleportIndex = 1;
// Larp maps the left mouse button to the right trigger (fire / accelerate) itself, controls.ini cannot unbind it.
// ON: while the menu is closed and the player sits in a vehicle without aiming (right button up), the left button's
// press is kept from the game (VH_BLOCK_LEFT_CLICK). Aiming + left click
// (drive-by) still fires; W stays the accelerator (keyboard_driving = 1).
bool g_noLeftClickGas = true;  // round 12: ON by default at the user's request (LMB was never meant to accelerate)
const float kLabsTeleport[] = {10.f, 25.f, 50.f, 100.f};
const char* kLabsTeleportNames[] = {"10 m", "25 m", "50 m", "100 m"};
// Vehicle settings Labs has changed, per bit: 1 strong, 2 explode, 4 lock-on. Only those are
// put back (to the usual defaults: not strong, explodes, lock-on allowed) when a switch goes
// OFF, the master goes OFF, or the player leaves the vehicle for another one.
Vehicle g_labsVehicle;
int g_labsApplied = 0;
constexpr int kLabsStrong = 1, kLabsExplode = 2, kLabsLockon = 4;

// Round 14: "Indestructible" and "Invisible vehicle" remember the vehicle they changed; leaving it for another one
// (or on foot) or switching the row OFF undoes it there - before, a car you left stayed invincible/invisible for good.
Vehicle g_vehGodApplied, g_vehInvisApplied;
void restoreVehGod() {
    const Vehicle v = g_vehGodApplied.valid() ? g_vehGodApplied : myVehicle();
    g_vehGodApplied = {};
    if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) shieldVehicle(v, false);
}
void restoreVehInvisible() {
    const Vehicle v = g_vehInvisApplied.valid() ? g_vehInvisApplied : myVehicle();
    g_vehInvisApplied = Vehicle{};
    if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) ENTITY::SET_ENTITY_VISIBLE(v, TRUE);
}

void labsRestoreVehicle(int bits) {
    const Vehicle v = g_labsVehicle;
    bits &= g_labsApplied;
    if (v.valid() && bits && ENTITY::DOES_ENTITY_EXIST(v)) {
        if (bits & kLabsStrong) VEHICLE::SET_VEHICLE_STRONG(v, FALSE);
        if (bits & kLabsExplode) {
            VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, TRUE);
            VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(v, FALSE);
            VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(v, FALSE);
            if (g_vehProofsSaved.valid && g_vehProofsSaved.veh == v)
                ENTITY::SET_ENTITY_PROOFS(v, static_cast<int>(g_vehProofsSaved.mask), FALSE);
        }
        if (bits & kLabsLockon) VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(v, TRUE);
    }
    if (bits & kLabsExplode) g_vehProofsSaved.valid = false;
    g_labsApplied &= ~bits;
    if (!g_labsApplied) g_labsVehicle = Vehicle{};
}

void labsVehicleSurviveExplosions(const Vehicle& v) {
    if (!g_vehProofsSaved.valid || g_vehProofsSaved.veh != v) {
        g_vehProofsSaved = {true, v, ENTITY::GET_ENTITY_PROOFS(v)};
        char b[128];
        snprintf(b, sizeof(b), "VINCO: vehicle proofs before 'survives explosions': 0x%08X", g_vehProofsSaved.mask);
        logLine(b);
    }
    VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, FALSE);
    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(v, TRUE);
    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(v, TRUE);
    ENTITY::SET_ENTITY_PROOFS(v, 0xFF, FALSE);
}

// Map reveal: a grid of 305 x 305 cells of 128 m from (-16384, -16384), map hash 0x36548962; a cell is
// revealed only if 0x7F9AA9034D23A7FB says it is not yet. Spread over frames (200 cells per frame, about
// 8 s at 60 fps) so no frame stalls. Confirmed in game 2026-12-08.
constexpr uint32_t kFowCells = 0x16B59, kFowColumns = 0x131, kFowPerFrame = 200;  // 0x131 = 305
constexpr float kFowOrigin = -16384.f, kFowSpacing = 128.f;
constexpr Hash kFowMap = 0x36548962u;
bool g_fowActive = false;
uint32_t g_fowIndex = 0;

void labsStartMapReveal() {
    g_fowIndex = 0;
    g_fowActive = true;
    notify("Map: revealing the whole map (a few seconds)");
}

void tickMapReveal() {
    if (!g_fowActive) return;
    for (uint32_t n = 0; n < kFowPerFrame && g_fowIndex < kFowCells; ++n, ++g_fowIndex) {
        const Vector3 cell = vec(kFowOrigin + static_cast<float>(g_fowIndex % kFowColumns) * kFowSpacing,
                                 kFowOrigin + static_cast<float>(g_fowIndex / kFowColumns) * kFowSpacing, 0.f);
        if (!_UNNAMED::_0x7F9AA9034D23A7FB(cell, kFowMap)) HUD::SET_MINIMAP_FOW_REVEAL_COORDINATE(cell, kFowMap);
    }
    if (g_fowIndex >= kFowCells) {
        g_fowActive = false;
        notify("Labs: map reveal finished");
    }
}

// Every worn armour slot (0..5) with a maximum above 0 is set to that maximum.
void labsFillArmour(Ped p) {
    for (int slot = 0; slot < 6; ++slot) {
        const float maximum = PED::VI_GET_PED_VITAL_MAX(p, slot);
        if (maximum > 0.f) _UNNAMED::_0xD4074D363491668F(p, maximum, slot, FALSE);
    }
}

void labsRestoreProofs() {
    if (g_proofsSaved.valid && g_proofsSaved.ped.valid() && ENTITY::DOES_ENTITY_EXIST(g_proofsSaved.ped))
        ENTITY::SET_ENTITY_PROOFS(g_proofsSaved.ped, static_cast<int>(g_proofsSaved.mask), FALSE);
    g_proofsSaved.valid = false;
}

// All eight proof bits at once: their single meanings are unknown, so only "all" is offered.
void labsApplyProofs(Ped p) {
    if (g_proofsSaved.valid && g_proofsSaved.ped != p) labsRestoreProofs();
    if (!g_proofsSaved.valid) {
        g_proofsSaved.mask = ENTITY::GET_ENTITY_PROOFS(p);
        g_proofsSaved.ped = p;
        g_proofsSaved.valid = true;
    }
    ENTITY::SET_ENTITY_PROOFS(p, 0xFF, FALSE);
}

// 0x2F40D851A5AE175E is the game's SET_NIGHTVISION (2026-12-20, read from the game code: its handler starts or stops
// the screen effect 0xBA6F5E18 with priority 20, the same effect GET_USINGNIGHTVISION asks for). It was called every
// 0.5 s, and each start begins the effect's fade-in again, so nothing showed: now it is started once and only again
// when GET_USINGNIGHTVISION says it is off (a cutscene or a script stopped it).
int g_nightVisionChecks = 0;
// 2026-12-22: in the test run nothing showed. This build has no such effect in its data,
// so the row takes the game's own night vision look instead, the preset EquipmentNightVision.
int g_nightVisionLook = -1;
void labsSetNightVision(bool on) {
    if (on) {
        GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER(static_cast<int>(joaat("EquipmentNightVision")), 0.f);
        g_nightVisionLook = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
        g_nightVisionChecks = 3;
    } else {
        GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
        g_nightVisionLook = -1;
        g_nightVisionChecks = 0;
    }
    char b[96];
    snprintf(b, sizeof(b), "VINCO: night vision look %s, the game calls it %d", on ? "on" : "off", g_nightVisionLook);
    logLine(b);
}

void tickNightVision() {  // every 0.5 s while the row is ON: a cutscene or a script may have taken it off
    const int now = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
    if (now == g_nightVisionLook && now >= 0) return;
    // taken off altogether (a cutscene): on again, as long as it ever held; another look in its place: only the first tries
    if (g_nightVisionChecks <= 0 && !(now < 0 && g_nightVisionLook >= 0)) return;
    if (now < 0 && g_nightVisionLook >= 0) g_nightVisionChecks = std::max(g_nightVisionChecks, 1);
    --g_nightVisionChecks;
    const int left = g_nightVisionChecks;
    labsSetNightVision(true);
    g_nightVisionChecks = left;
}

void tickLabsFrame() {
    if (g_calmBystanders) EVENT::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME();  // confirmed: not a Lab row any more
    tickMapReveal();                                                      // confirmed: not a Lab row any more
}

// ---- More Lab features: one call each, with the arguments that stand beside it. Each is re-applied
// every 0.5 s while ON and undone when OFF. ----
struct {
    bool policeOff = false;    // MISC 0xBD98CF676638B3A1(TRUE)  - police dispatch off
    bool noReports = false;    // 0xD41C3E867A5D4652(TRUE)       - no crime reports
    bool silentSteps = false;  // SET_PED_CONFIG_FLAG(ped, 61, FALSE)
    bool zeroDamage = false;   // PED 0x3E81CFC1C0233E07(ped, type 0..18, 0.0); OFF 1.0
    int weaponMult = 0;        // PED 0x8260873322470EBB(ped, weapon, x); OFF 1.0
    int altDamage = 0;         // SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x); OFF 1.0
    int aiMelee = 0;           // SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(x); OFF RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER()
    bool killEngine = false;   // SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, TRUE); OFF (v, TRUE, TRUE, FALSE)
    int topSpeed = 0;          // MODIFY_VEHICLE_TOP_SPEED(v, %); OFF 0.0
    bool noGravity = false;    // SET_VEHICLE_GRAVITY(v, FALSE); OFF TRUE
    bool noContactBoom = false;  // SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, FALSE); OFF TRUE
} g_more;
int g_visionMode = 0, g_upgradeIndex = 0, g_presetIndex = 0;
const float kWeaponMults[] = {1.f, 2.f, 5.f, 10.f, 50.f, 100.f};
const float kAiMeleeMults[] = {1.f, 0.f, 0.25f, 0.5f, 2.f, 5.f};  // index 0 = Off (reset native)
constexpr float kTopSpeeds[] = {0.f, -50.f, 25.f, 50.f, 75.f, 100.f};
const float kTopSpeedPower[] = {1.f, 1.f, 2.f, 4.f, 6.f, 10.f};  // engine power to reach the raised limit
// Power control (2026-12-20): with a lot of engine power the wheels spin and the car hardly steers. The game has no
// named grip or handling native in this build, so the extra power is shaped instead, as a traction control does:
// less of it while you steer (A / D or the arrow keys) and while the car pulls away, eased in and out (0.25 s).
// 0 off (full power always), 1 gentle, 2 strong.
int g_powerControl = 1;
// The entries of these rows that count now: the car you sit in may have its own (model_drive.inc).
int powerControlNow() { return vinco::modeldrive::g_now.of(vinco::modeldrive::control, g_powerControl); }
int enginePowerNow() { return vinco::modeldrive::g_now.of(vinco::modeldrive::power, g_wish.car.push); }
int topSpeedNow() { return std::clamp(vinco::modeldrive::g_now.of(vinco::modeldrive::top, g_more.topSpeed), 0, 5); }
namespace vhx { bool softSteers(); }  // soft_drive.inc
float powerShaped(float full, const Vehicle& v) {
    static float factor = 1.f;
    static ULONGLONG at = 0;
    const int control = powerControlNow();
    if (full <= 1.f || control == 0) { factor = 1.f; return full; }
    const bool steering = keyDown('A') || keyDown('D') || keyDown(VK_LEFT) || keyDown(VK_RIGHT) || vhx::softSteers();
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    const float steerKeep = control == 2 ? 0.2f : 0.5f, launchKeep = control == 2 ? 0.25f : 0.5f;
    float want = steering ? steerKeep : 1.f;
    if (std::isfinite(speed) && speed < 10.f) want *= launchKeep + (1.f - launchKeep) * std::max(0.f, speed) / 10.f;
    const ULONGLONG now = GetTickCount64();
    const float dt = at ? std::clamp((now - at) / 1000.f, 0.f, 0.1f) : 0.f;
    at = now;
    factor += (want - factor) * std::min(1.f, dt * 4.f);
    return 1.f + (full - 1.f) * factor;
}
constexpr int kDamageTypes = 19;  // 0..18
Hash g_moreWeapon = 0;            // weapon the multiplier was set on
Vehicle g_moreVehicle;            // vehicle the vehicle rows were applied to
struct NamedHash { const char* name; Hash hash; };
const NamedHash kVisionModes[] = {{"Off", 0}, {"Tactical night vision", 0x8655EAC1u}, {"Night vision grade", 0x8074D52Bu},
                                  {"Full bright (+2 EV)", 0x44219129u}};
const NamedHash kUpgrades[] = {{"Nitro kit A", 0x1B6F6504u}, {"Nitro kit B", 0x587B20F4u},
                               {"Bulletproof windows", 0xB8F23806u}, {"Blackout tint", 0xA4BAA01Bu}};
// Round 14: per bit what moreTickVehicle set on g_moreVehicle; only those are put back (before, leaving any vehicle
// after Kill engine had ever been on started its engine and called the two [Lab] natives even with Labs OFF).
int g_moreApplied = 0;
constexpr int kMoreEngine = 1, kMoreTopSpeed = 2, kMoreGravity = 4, kMoreContact = 8;
void moreRestoreVehicle(int bits) {
    const Vehicle v = g_moreVehicle;
    bits &= g_moreApplied;
    g_moreApplied &= ~bits;
    if (!g_moreApplied) g_moreVehicle = Vehicle{};
    if (!bits || !v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    if (bits & kMoreEngine) VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
    if (bits & kMoreTopSpeed) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, 0.0f);
    if ((bits & kMoreTopSpeed) && !enginePowerNow()) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
    if (bits & kMoreGravity) VEHICLE::SET_VEHICLE_GRAVITY(v, TRUE);
    if (bits & kMoreContact) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, TRUE);
}

// Round 14: peds the multiplier was set on while aiming (moreTickAimedDamage), reset to 1.0 with the player.
struct AimedDamage { Entity ped; Hash weapon; };
std::vector<AimedDamage> g_moreAimedPeds;
constexpr size_t kMaxAimedPeds = 32;
Hash g_moreAimedWeapon = 0;
Ped g_moreWeaponOn;  // the body the multiplier was set on: it is taken back there, not on the one you are now
void moreResetWeapon() {
    if (g_moreWeapon && g_moreWeaponOn.valid() && ENTITY::DOES_ENTITY_EXIST(g_moreWeaponOn)) PED::_0x8260873322470EBB(g_moreWeaponOn, g_moreWeapon, 1.0f);
    g_moreWeapon = 0, g_moreWeaponOn = Ped{};
    for (const AimedDamage& a : g_moreAimedPeds)
        if (a.ped.valid() && ENTITY::DOES_ENTITY_EXIST(a.ped)) PED::_0x8260873322470EBB(a.ped, a.weapon, 1.0f);
    g_moreAimedPeds.clear();
    g_moreAimedWeapon = 0;
}

vhheld::OnOne<Ped> g_zeroDamageOn, g_reserveAmmoOn;  // the body each of them is on: the one you leave gets its own back (held_on_one.h)
bool stillThere(const Entity& e) { return ENTITY::DOES_ENTITY_EXIST(e) != FALSE; }
void moreSetZeroDamage(bool on) {
    const Ped p = me();
    const auto set = [](const Ped& who, float factor) {
        for (int type = 0; type < kDamageTypes; ++type) PED::_SET_PED_INDEXED_COMPONENT_FLOAT(who, type, factor);
    };
    if (g_zeroDamageOn.follow(p, on, stillThere, [&](const Ped& left) { set(left, 1.0f); })) set(p, on ? 0.0f : 1.0f);
}
void reserveAmmoSet(bool on) {
    const Ped p = me();
    if (g_reserveAmmoOn.follow(p, on, stillThere, [](const Ped& left) { WEAPON::_0xB97496400434A90C(left, FALSE); })) WEAPON::_0xB97496400434A90C(p, on ? TRUE : FALSE);
}

// One log line per change, so a test leaves proof in the VINCOHook log (2026-12-19).
void moreZeroDamageChanged(bool on) {
    if (!on) moreSetZeroDamage(false);
    logLine(on ? "VINCO: zero damage ON: 19 damage types x0.0 on the player, every 0.5 s"
               : "VINCO: zero damage OFF: 19 damage types back to x1.0");
}
void proofsChanged(bool on) {
    char b[128];
    if (!on) {
        snprintf(b, sizeof(b), "VINCO: full damage proofs OFF: mask 0x%08X put back", g_proofsSaved.valid ? static_cast<unsigned>(g_proofsSaved.mask) : 0u);
        labsRestoreProofs();
    } else {
        snprintf(b, sizeof(b), "VINCO: full damage proofs ON: mask before 0x%08X, now 0xFF", me().valid() ? static_cast<unsigned>(ENTITY::GET_ENTITY_PROOFS(me())) : 0u);
    }
    logLine(b);
}
#include "lent_guards.inc"
void aiMeleeChanged(int i) {
    if (i == 0) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();
    static const char* const names[] = {"off (game reset)", "x0 (none)", "x0.25", "x0.5", "x2", "x5"};
    logLine((std::string("VINCO: NPC melee damage ") + names[std::clamp(i, 0, 5)] + (i ? ", set every 0.5 s" : "")).c_str());
}

void moreSetVision(int mode) {
    mode = std::clamp(mode, 0, 3);
    _UNNAMED::_0x2F40D851A5AE175E(FALSE);
    if (mode == 0) return GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    GRAPHICS::_0xDF6B189FEBC2F881(static_cast<int>(kVisionModes[mode].hash));
    GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(1.0f);
}

void moreResetAltDamage();

void peopleLabsOff();
void round20LabsOff();
// Undo everything above (row OFF is handled per row; this is for Labs OFF).
void moreRestoreAll() {
    peopleLabsOff();
    round20LabsOff();
    const Ped p = me();
    if (g_more.policeOff) MISC::_0xBD98CF676638B3A1(FALSE);       // global, no ped needed (round 14)
    if (g_more.noReports) _UNNAMED::_0xD41C3E867A5D4652(FALSE);
    if (p.valid()) {
        if (g_more.altDamage) moreResetAltDamage();
    }
    moreResetWeapon();
    // Kill engine and No gravity are confirmed rows (not Lab): they stay as they are; only the Lab vehicle rows go back.
    moreRestoreVehicle(kMoreTopSpeed | kMoreContact);
    // Vision filter left Labs 2026-12-20 (confirmed in game): it stays.
    // Zero damage and NPC melee damage left Labs 2026-12-19 (confirmed on VODKA): they stay as well.
    // Silent footsteps is no Lab row: it stays too (tickLabsSlow keeps it up in front of the Labs switch).
    const bool killEngine = g_more.killEngine, noGravity = g_more.noGravity, zeroDamage = g_more.zeroDamage, silentSteps = g_more.silentSteps;
    const int aiMelee = g_more.aiMelee;
    g_more = {};
    g_more.silentSteps = silentSteps;
    g_more.killEngine = killEngine;
    g_more.noGravity = noGravity;
    g_more.zeroDamage = zeroDamage;
    g_more.aiMelee = aiMelee;
}

// In game 2026-12-08 the multiplier showed no effect. Its sibling 0x3E81CFC1C0233E07(ped, type, x) ("Zero damage")
// scales the damage the ped *takes*, so 0x8260873322470EBB(ped, weapon, x) on the player may scale what the player
// takes from that weapon, not what it deals. Test: the same call on the ped you aim at while shooting (the target then
// takes x from your weapon). Every change of weapon/target state is logged once to the VINCOHook log (VINCO/logs).
void moreLogWeaponDamage(bool read, Hash weapon) {
    static int lastState = -2;
    static Hash lastWeapon = 0;
    const int state = read ? (weapon ? 1 : 0) : -1;
    if (state == lastState && weapon == lastWeapon) return;
    lastState = state;
    lastWeapon = weapon;
    char b[160];
    snprintf(b, sizeof(b), "VINCO: weapon damage x%.0f: GET_CURRENT_PED_WEAPON %s, weapon 0x%08X%s",
             kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)], read ? "ok" : "returned FALSE", weapon,
             state == 1 ? " - set on the player; aimed targets get it while you shoot" : " - nothing set");
    logLine(b);
}

// The row sets the factor for you. What other people take from a weapon the game keeps for each person and weapon, so whoever you
// shoot at gets it as well. Only as many as moreResetWeapon can take back.
void moreTickAimedDamage(Ped p) {
    if (g_more.weaponMult <= 0 || !g_moreWeapon || !PED::IS_PED_SHOOTING(p)) return;
    const Entity target = aimedAt();
    if (!target.valid() || !ENTITY::IS_ENTITY_A_PED(target)) return;
    const bool known = std::any_of(g_moreAimedPeds.begin(), g_moreAimedPeds.end(),
                                   [&](const AimedDamage& a) { return a.ped == target && a.weapon == g_moreWeapon; });
    if (!known) {
        if (g_moreAimedPeds.size() >= kMaxAimedPeds) {
            // Whoever is gone or dead needs no way back: without this the 33rd person of a session, and everybody after, kept the game's own factor.
            g_moreAimedPeds.erase(std::remove_if(g_moreAimedPeds.begin(), g_moreAimedPeds.end(), [](const AimedDamage& a) {
                return !a.ped.valid() || !ENTITY::DOES_ENTITY_EXIST(a.ped) || ENTITY::IS_ENTITY_DEAD(a.ped);
            }), g_moreAimedPeds.end());
            if (g_moreAimedPeds.size() >= kMaxAimedPeds) {  // 32 living ones: the oldest gets the game's factor back and makes room
                const AimedDamage& oldest = g_moreAimedPeds.front();
                PED::_0x8260873322470EBB(oldest.ped, oldest.weapon, 1.0f);
                g_moreAimedPeds.erase(g_moreAimedPeds.begin());
            }
        }
        g_moreAimedPeds.push_back({target, g_moreWeapon});
    }
    const float factor = kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)];
    PED::_0x8260873322470EBB(target, g_moreWeapon, factor);
    if (g_moreAimedWeapon == g_moreWeapon) return;
    g_moreAimedWeapon = g_moreWeapon;
    char b[128];
    snprintf(b, sizeof(b), "VINCO: weapon damage x%.0f: also set on the person you shoot at, weapon 0x%08X", factor, g_moreWeapon);
    logLine(b);
}

// Second damage candidate (research round 3, 2026-12-08): SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER 0xEE484EF528851B79,
// 3 cells (ped = 2, float). The name is a guess that does not fit where the native stands in the game's code, so what it
// scales is unknown. Two getters that may belong to it (0x6FC6758E4241EB7C, 0xF51D11EB6C918352; their names are guesses
// too) are read back once per change; if one returns x, it reads the field the setter writes. Everything goes to the VINCOHook log (VINCO/logs).
int g_altDamageLogged = -1;  // last value logged; -1 after Off so the next On logs again
void moreTickAltDamage(Ped p) {
    int& lastLogged = g_altDamageLogged;
    const float x = kWeaponMults[std::clamp(g_more.altDamage, 0, 5)];
    PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(p, x);
    if (lastLogged == g_more.altDamage) return;
    lastLogged = g_more.altDamage;
    char b[200];
    snprintf(b, sizeof(b), "VINCO: weapon damage (alt) x%.0f: SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player); "
             "read back 0x6FC6=%.3f, 0xF51D=%.3f", x, PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(p),
             PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D(p));
    logLine(b);
}

void moreResetAltDamage() {
    g_altDamageLogged = -1;
    if (!me().valid()) return;
    PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me(), 1.0f);
    char b[160];
    snprintf(b, sizeof(b), "VINCO: weapon damage (alt) off: set 1.0; read back 0x6FC6=%.3f, 0xF51D=%.3f",
             PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me()), PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D(me()));
    logLine(b);
}

void moreTick(Ped p) {
    if (p.valid()) {
        if (g_more.altDamage > 0) moreTickAltDamage(p);
        if (g_more.policeOff) MISC::_0xBD98CF676638B3A1(TRUE);
        if (g_more.noReports) _UNNAMED::_0xD41C3E867A5D4652(TRUE);
        if (g_more.weaponMult > 0) {
            // GET_CURRENT_PED_WEAPON writes the hash through the pointer in its second cell.
            alignas(8) uint64_t weapon = 0;
            const BOOL read = WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(&weapon), 0, TRUE);
            const Hash hash = read ? static_cast<Hash>(weapon) : 0;
            if (read) {
                if (hash != g_moreWeapon || p != g_moreWeaponOn) moreResetWeapon();
                if (hash) {
                    PED::_0x8260873322470EBB(p, hash, kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)]);
                    g_moreWeapon = hash, g_moreWeaponOn = p;
                }
            }
            moreLogWeaponDamage(read != FALSE, hash);
        }
    }
}

void topSpeedPicked(int i) {
    i = std::clamp(i, 0, 5);
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify(i ? "Top speed: applied as soon as you sit in a vehicle" : "Top speed: normal");
    VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, kTopSpeeds[i]);
    if (!enginePowerNow() && kTopSpeedPower[i] <= 1.f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
    if (!i) return notify("Top speed: normal");
    char b[96];
    const float mph = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v) * 2.23694f;
    snprintf(b, sizeof(b), "Top speed: limit %.0f mph instead of %.0f mph", mph * (1.f + kTopSpeeds[i] / 100.f), mph);
    notify(b);
}

// Vehicle rows of the block above, every 0.5 s with or without Labs: Kill engine and No gravity are confirmed rows,
// top speed and no-contact-explosion are still Lab rows (only while Labs is ON).
void moreTickVehicle() {
    const Vehicle v = myVehicle();
    if (g_moreVehicle.valid() && v != g_moreVehicle) moreRestoreVehicle(~0);
    if (!v.valid()) return;
    const bool labTopSpeed = g_labsEnabled && topSpeedNow() > 0, labContact = g_labsEnabled && g_more.noContactBoom;
    const int want = (g_more.killEngine ? kMoreEngine : 0) | (labTopSpeed ? kMoreTopSpeed : 0) |
                     (g_more.noGravity ? kMoreGravity : 0) | (labContact ? kMoreContact : 0);
    if (g_moreApplied & ~want) moreRestoreVehicle(g_moreApplied & ~want);
    if (!want) return;
    if (want & kMoreEngine) VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, TRUE);
    if (want & kMoreTopSpeed) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, kTopSpeeds[topSpeedNow()]);
    if (want & kMoreGravity) VEHICLE::SET_VEHICLE_GRAVITY(v, FALSE);
    if (want & kMoreContact) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, FALSE);
    g_moreVehicle = v;
    g_moreApplied |= want;
}

// Top speed, every frame: the engine power that belongs to the raised limit (Engine power, when set, wins), and the proof:
// the fastest you went in this vehicle goes to the log beside its normal limit.
void tickTopSpeed() {
    static Vehicle s_car;
    static float s_best = 0.f, s_normal = 0.f;
    static int s_index = 0;
    const int index = g_labsEnabled ? topSpeedNow() : 0;
    const Vehicle v = index ? myVehicle() : Vehicle{};
    if (s_car.valid() && (!(v == s_car) || index != s_index)) {
        if (s_best > 5.f) {
            char b[160];
            snprintf(b, sizeof(b), "VINCO: top speed %+.0f%%: fastest %.0f mph, this vehicle's normal limit %.0f mph",
                     kTopSpeeds[s_index], s_best * 2.23694f, s_normal * 2.23694f);
            logLine(b);
        }
        s_car = Vehicle{};
    }
    if (!v.valid()) return;
    if (!s_car.valid()) {
        s_car = v;
        s_index = index;
        s_best = 0.f;
        s_normal = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v);
    }
    s_best = std::max(s_best, ENTITY::GET_ENTITY_SPEED(v));
    if (!enginePowerNow() && kTopSpeedPower[index] > 1.f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, powerShaped(kTopSpeedPower[index], v));
}

// Radio: station ids are 32-bit hashes; GET_RADIO_STATION_NAME(index) returns the hash in this build.
// No station can be chosen: the game refused 0xBB4785FF35F169D8(entity, station, TRUE, FALSE) on the vehicle in our test
// of 2026-12-09 (why: at radioPower below), and the natives older games had for it do not exist in this
// build (2026-12-08). What does exist is used for diagnosis: DOES_PLAYER_VEH_HAVE_RADIO,
// GET_PLAYER_RADIO_STATION_INDEX, IS_RADIO_RETUNING - logged before the call, right after it and 1.5 s later (a retune
// may take a moment) - and SKIP_RADIO_FORWARD as a second way to change the station.
int g_radioReadbackAt = 0;           // GET_GAME_TIMER time of the delayed read-back, 0 = none pending
const char* g_radioReadbackWhat = "";
std::string radioState() {
    char b[112];
    const bool on = nativeExists(0x5B3F2FC4B516FABCull) && _UNNAMED::_0x5B3F2FC4B516FABC();
    snprintf(b, sizeof(b), "has radio %s, on %s, station index %d, retuning %s", AUDIO::DOES_PLAYER_VEH_HAVE_RADIO() ? "yes" : "no",
             on ? "yes" : "no", AUDIO::GET_PLAYER_RADIO_STATION_INDEX(), AUDIO::IS_RADIO_RETUNING() ? "yes" : "no");
    return b;
}
void radioScheduleReadback(const char* what) {
    g_radioReadbackAt = MISC::GET_GAME_TIMER() + 1500;
    g_radioReadbackWhat = what;
}
void tickRadioReadback() {
    if (!g_radioReadbackAt || MISC::GET_GAME_TIMER() < g_radioReadbackAt) return;
    g_radioReadbackAt = 0;
    logLine((std::string("VINCO: Radio ") + g_radioReadbackWhat + " +1.5 s: " + radioState()).c_str());
}
// On and off (2026-12-22): both take one switch and hand a request to the player's own radio (read in the program: game+
// 0x4BFB050 and +0x4BFB0B0 on the radio's one object at +0xAB5CDF8). The same reading settled why no station could be
// chosen: 0xBB4785FF35F169D8 looks its number up as sound data of type 0x36, a list of stations with weights, while the
// stations of GET_RADIO_STATION_NAME are type 0x10.
void radioPower(bool on) {
    if (!nativeExists(0x5F757FE3CEA9DC72ull) || !nativeExists(0xCCF4C8D984F88D22ull)) return notify("Radio: not in this game build");
    if (!myVehicle().valid()) return notify("Get into a vehicle first");
    const std::string before = radioState();
    if (on) _UNNAMED::_0x5F757FE3CEA9DC72(FALSE);
    else _UNNAMED::_0xCCF4C8D984F88D22(FALSE);
    logLine((std::string("VINCO: Radio ") + (on ? "on" : "off") + " | before: " + before + " | after: " + radioState()).c_str());
    radioScheduleReadback(on ? "on" : "off");
    notify(on ? "Radio: switched on" : "Radio: switched off");
}
void moreRadioSkip(bool quiet = false) {  // quiet: the NUM * key (game_state.inc), no notification
    const Vehicle v = myVehicle();
    if (!v.valid()) return quiet ? void() : notify("Get into a vehicle first");
    const std::string before = radioState();
    AUDIO::SKIP_RADIO_FORWARD();
    logLine(("VINCO: Radio skip forward (SKIP_RADIO_FORWARD) | before: " + before + " | after: " + radioState()).c_str());
    radioScheduleReadback("skip forward");
    if (!quiet) notify("Radio: skip forward sent - result in the VINCOHook log (VINCO/logs)");
}

// ---- Research round 3 follow-ups (2026-12-08). All natives below are in this build and take the number of cells used.

// Focus meter, read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(ped, slot) -> float for slots 0..3 (what it returns
// is not certain), plus IS_SPECIAL_ABILITY_ENABLED / IS_SPECIAL_ABILITY_ACTIVE.
// Nothing is written; the values go to the log so a later "fill focus" row knows which slot is the meter.
void focusReadMeter() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    std::string line = "VINCO: focus meter (read only):";
    char b[96];
    for (int slot = 0; slot < 4; ++slot) {
        snprintf(b, sizeof(b), " slot %d amount %.3f enabled %s active %s;", slot,
                 PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, slot), PLAYER::IS_SPECIAL_ABILITY_ENABLED(p, slot) ? "yes" : "no",
                 PLAYER::IS_SPECIAL_ABILITY_ACTIVE(p, slot) ? "yes" : "no");
        line += b;
    }
    logLine(line.c_str());
    snprintf(b, sizeof(b), "Focus slot 0: %.3f (all slots in the VINCOHook log (VINCO/logs))", PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, 0));
    notify(b);
}

// Interior, read only: GET_INTERIOR_FROM_ENTITY(player) -> interior id (corroborated, 2 cells), IS_VALID_INTERIOR and
// IS_INTERIOR_READY. Groundwork for entity sets: without the game's set names nothing can be switched yet.
void interiorReadHere() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    const int id = INTERIOR::GET_INTERIOR_FROM_ENTITY(p);
    char b[160];
    if (id == 0) snprintf(b, sizeof(b), "Interior: none (outside)");
    else
        snprintf(b, sizeof(b), "Interior: id %d (0x%08X), valid %s, ready %s", id, static_cast<unsigned>(id),
                 INTERIOR::IS_VALID_INTERIOR(id) ? "yes" : "no", INTERIOR::IS_INTERIOR_READY(id) ? "yes" : "no");
    notify(b);
}

// Emotes (2026-12-08): scenarios started in place on the player. The names are the game's own, picked by us; every hash is
// joaat(lowercase name), checked by the contract test. Native TASK_START_SCENARIO_IN_PLACE_HASH 0xEDD6EAB0ADB4ABC9
// (ped, scenario hash, duration, playEnterAnim, conditional anim hash, heading, p6), 8 cells.
// Argument values follow the game's own scripts (1,116 call sites): duration 0 (x792), enter anim TRUE (x427),
// conditional anim 0 (always), heading -1.0 (x1070 = keep the current heading), p6 FALSE (x1078).
// Stop: CLEAR_PED_TASKS(ped, TRUE, FALSE) - scripts pass 1 (x2430 of 2465) and 0 (always) in those two slots.
#include "dances.inc"  // the dances with a style and a strength, made out of data/dances.tsv
const Dance* g_dance = nullptr;  // the one that was started from here, until it is over
struct Emote { const char* label; const char* scenario; uint32_t hash; };
const Emote kEmotes[] = {
    {"Arms crossed", "stand_armscrossed", 0x240964F6u},
    {"Wait", "stand_wait", 0xC6315488u},
    {"Phone", "stand_cellphone", 0xA98783F1u},
    {"Selfie", "stand_cellphone_camera_selfie", 0x966B6182u},
    {"Smoke", "stand_smoke", 0x53C5566Fu},
    {"Drink", "stand_drink", 0x68AA60CBu},
    {"Binoculars", "stand_binoculars", 0x9DFF1839u},
    {"Check map", "stand_checkmap", 0xE7FE060Bu},
    {"Cheer", "stand_cheer", 0x739EC644u},
    {"Guard", "stand_guard_unarmed", 0xAD5C9085u},
    {"Stretch", "stand_stretch", 0x65591ABBu},
    {"Squats", "stand_squats", 0x72CD03E6u},
    {"Burpees", "stand_burpee", 0x281E9F1Eu},
    {"Dance: latin", "stand_dance_latin_med", 0x562CB17Du},
    {"Dance: hip-hop", "stand_dance_hiphop_med", 0x2D4B22B4u},
    {"Dance: techno", "stand_dance_techno_med", 0x7785B0CEu},
    {"Dance: rock", "stand_dance_rock_med", 0x6BDDE801u},
    {"Fishing", "stand_fishing", 0x9BD450A8u},
    {"Sit on the ground", "sit_ground", 0x74A70E3Au},
    {"Meditate", "sit_ground_meditate", 0x49A7A885u},
    {"Sit and smoke", "sit_ground_smoke", 0x5ECF315Du},
    {"Kneel and inspect", "kneel_inspect_ground", 0x0E726ECFu},
    {"Squat", "squat_ground", 0x42ABB12Bu},
    {"Lie on the back", "lying_ground_onback", 0xC244946Du},
    {"Sunbathe", "lying_ground_sunbathe_faceup", 0xB8843E57u},
};
constexpr int kEmoteCount = static_cast<int>(sizeof(kEmotes) / sizeof(kEmotes[0]));
int g_emoteIndex = 0;
int g_emoteReadbackAt = 0;  // GET_GAME_TIMER time of the delayed IS_PED_USING_SCENARIO_HASH read-back, 0 = none
int g_emoteStarted = 0;     // the one that read-back is for: the row may show another one by then

std::vector<std::string> emoteNames() {
    std::vector<std::string> v;
    for (const Emote& e : kEmotes) v.push_back(e.label);
    return v;
}

void emotePlay() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    if (myVehicle().valid()) return notify("Emote: get out of the vehicle first");
    const Emote& e = kEmotes[std::clamp(g_emoteIndex, 0, kEmoteCount - 1)];
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, e.hash, 0, TRUE, 0, -1.0f, FALSE);
    char b[160];
    snprintf(b, sizeof(b), "VINCO: emote %s: TASK_START_SCENARIO_IN_PLACE_HASH(player, 0x%08X, 0, TRUE, 0, -1.0, FALSE)",
             e.scenario, e.hash);
    logLine(b);
    g_emoteReadbackAt = MISC::GET_GAME_TIMER() + 1500;
    g_emoteStarted = g_emoteIndex;
    notify(std::string("Emote: ") + e.label + " - 'Stop emote' or a move key ends it");
}

void emoteStop() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    g_emoteReadbackAt = 0;
    g_dance = nullptr;
    logLine("VINCO: emote stop: CLEAR_PED_TASKS(player, TRUE, FALSE)");
    notify("Emote stopped");
}

// 1.5 s after the start: is the player really in that scenario? (IS_PED_USING_SCENARIO_HASH, corroborated, 3 cells)
void tickEmoteReadback() {
    if (!g_emoteReadbackAt || MISC::GET_GAME_TIMER() < g_emoteReadbackAt) return;
    g_emoteReadbackAt = 0;
    const Ped p = me();
    if (!p.valid()) return;
    const Emote& e = kEmotes[std::clamp(g_emoteStarted, 0, kEmoteCount - 1)];
    const bool using_ = PED::IS_PED_USING_SCENARIO_HASH(p, e.hash);
    char b[160];
    snprintf(b, sizeof(b), "VINCO: emote %s read-back after 1.5 s: IS_PED_USING_SCENARIO_HASH = %s", e.scenario,
             using_ ? "yes" : "no");
    logLine(b);
    if (!using_) notify(std::string("Emote '") + e.label + "' did not start here (see the VINCOHook log (VINCO/logs))");
}

// Dances by style and strength (2026-12-27). Started as every emote is. Not each strength exists for each body: then the nearest one is taken.
int g_danceStyle = 0;
int g_danceStrength = 1;    // 0 low to 3 full
int g_danceAt = 0;          // GET_GAME_TIMER of its start
int g_danceHealth = 0;
bool g_danceTold = false;

const Dance* danceFor(int style, int strength, bool woman) {
    const Dance* best = nullptr;
    for (const Dance* d = kDances; d->scenario; ++d) {
        if (d->style != style || !(woman ? d->woman : d->man)) continue;
        const int off = std::abs(d->strength - strength), had = best ? std::abs(best->strength - strength) : 99;
        if (off < had || (off == had && d->strength < best->strength)) best = d;
    }
    return best;
}
const char* whyNoDance() {
    if (myVehicle().valid()) return "get out of the vehicle first";
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(me()) > 0) return "not with the police behind you";
    if (vinco::weather::missionNow() == 1) return "not during a mission";
    return nullptr;
}
void dancePlay() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    if (const char* const no = whyNoDance()) return notify(std::string("Dance: ") + no);
    const bool woman = !PED::IS_PED_MALE(p);
    const int style = std::clamp(g_danceStyle, 0, static_cast<int>(std::size(kDanceStyles)) - 1), strength = std::clamp(g_danceStrength, 0, 3) + 1;
    const Dance* const d = danceFor(style, strength, woman);
    if (!d) return notify(std::string("Dance: ") + kDanceStyles[style] + (danceFor(style, strength, !woman) ? woman ? " is there for Jason only" : " is there for Lucia only" : " is not there in this game"));
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, d->hash, 0, TRUE, 0, -1.0f, FALSE);
    g_dance = d, g_danceAt = MISC::GET_GAME_TIMER(), g_danceHealth = ENTITY::GET_ENTITY_HEALTH(p), g_danceTold = false;
    g_emoteReadbackAt = 0;
    logLine((std::string("VINCO: dance ") + d->scenario + " (style " + kDanceStyles[style] + ", strength " + std::to_string(d->strength) + ")").c_str());
    notify(std::string("Dance: ") + kDanceStyles[style] + " - 'Stop emote' or a move key ends it");
}
// Says once whether it runs, after the time it takes until one sees it; and ends it when something comes between.
void tickDance() {
    if (!g_dance) return;
    const Ped p = me();
    if (!p.valid()) { g_dance = nullptr; return; }
    const int since = MISC::GET_GAME_TIMER() - g_danceAt;
    if (since < 0) { g_dance = nullptr; return; }      // another save: its clock begins again
    const bool runs = PED::IS_PED_USING_SCENARIO_HASH(p, g_dance->hash) != FALSE;
    if (!g_danceTold && since >= (std::max)(1500, g_dance->after)) {
        g_danceTold = true;
        logLine((std::string("VINCO: dance ") + g_dance->scenario + " after " + std::to_string(since) + " ms: runs " + (runs ? "yes" : "no") + ", its base " +
                 (TASK::_PED_IS_IN_SCENARIO_BASE(p) ? "yes" : "no")).c_str());
        if (!runs) notify("The dance did not start here");
    }
    if (!runs) { if (g_danceTold) g_dance = nullptr; return; }
    if (ENTITY::GET_ENTITY_HEALTH(p) >= g_danceHealth && !whyNoDance()) return;
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    g_dance = nullptr;
    logLine("VINCO: dance ended: something came between");
}

// Tracker parts (category "tracker" 0x8C570222): six items, removed with the part remover
// 0xBAF45734DD937C4E(vehicle, item). Confirmed in game 2026-12-08.
constexpr Hash kTrackerItems[] = {0x8BC8BE8Du, 0xBCD8A25Fu, 0x2147F71Cu, 0x6CFDDD3Eu, 0x499DEBECu, 0x3A402C7Eu};
void moreCleanVehicle() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    VEHICLE::SET_VEHICLE_IS_STOLEN(v, FALSE);
    VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(v, TRUE);
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
    for (Hash item : kTrackerItems) _UNNAMED::_0xBAF45734DD937C4E(v, static_cast<int>(item));
    notify("Vehicle: not stolen, owned, unlocked, tracker parts removed");
}

// Round 11: registering no longer removes the tracker parts (that is "Clean the vehicle"); it only makes the vehicle
// not stolen and owned, sets the owner ped and registers it. The player index is the real one (GET_PLAYER_INDEX)
// instead of a literal 0. The result is read back where a getter exists and logged.
void moreRegisterVehicle() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    VEHICLE::SET_VEHICLE_IS_STOLEN(v, FALSE);
    VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(v, TRUE);
    VEHICLE::_0x5FC35E2C773B430B(v, me());     // SET_VEHICLE_OWNER_PED
    const int player = PLAYER::GET_PLAYER_INDEX();
    PLAYER::_0xB75562FC1AFDD722(player, v, TRUE);  // REGISTER_PLAYER_VEHICLE(player, vehicle, TRUE); the name is disputed, see the row
    char b[200];
    snprintf(b, sizeof(b), "VINCO: register vehicle %016llX:%016llX model %016llX, player index %d, stolen now %s",
             static_cast<unsigned long long>(v.a), static_cast<unsigned long long>(v.b),
             static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(v)), player,
             VEHICLE::IS_VEHICLE_STOLEN(v) ? "yes" : "no");
    logLine(b);
    notify("Vehicle: registered as personal vehicle (trackers untouched) - drive into a Pay 'n' Spray to make it stick");
    myVehiclesAddCurrent("registered", true);
}

#include "forward/K8.keys.inc"

void moreHotwire() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    VEHICLE::_0xE0EF4FFB6A7C23C7(v, FALSE);
    VEHICLE::_0xEF7185CF3B34C7C6(v, FALSE);
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
    notify("Vehicle: hotwire flags cleared, doors unlocked");
}

// Vehicles a boost crashes the game on, as players reported: the Pumper and the wheelchair have a boost slot but no
// engine to tune; fitted, the game crashes when the vehicle is called or spawned.
bool boostCrashModel(const Vehicle& v) {
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(v);
    return key == 0x9F174535F0776A5Bull /* firetruk2, Pumper */ || key == 0x7F6580222551992Eull /* wheelchair */;
}
bool boostItem(uint32_t item) { return item == 0x1B6F6504u /* KERS */ || item == 0x587B20F4u /* nitrous */; }
void moreInstallUpgrade() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    const NamedHash& u = kUpgrades[std::clamp(g_upgradeIndex, 0, 3)];
    if (boostItem(u.hash) && boostCrashModel(v)) return notify("Not on this vehicle: a boost here crashes the game when it is called");
    _UNNAMED::_0xF8D9720AB9633C40(v, static_cast<int>(u.hash));
    notify(std::string("Vehicle: ") + u.name + " requested");
}

void beginTeleport(Vector3 dest, const std::string& what);
void beginGoal(const TravelGoal& g);  // to one of these: never onto a roof when a street is near
constexpr int travelGoalAt(std::string_view name) {  // -1: none of that name
    for (size_t i = 0; i < std::size(kTravelGoals); ++i)
        if (name == kTravelGoals[i].name) return static_cast<int>(i);
    return -1;
}
template <int kGoal>
Vector3 travelGoal() {  // travelGoal<travelGoalAt("Downtown")>(): a wrong name does not compile
    static_assert(kGoal >= 0, "no goal of that name in travel_goals.h");
    return vec(kTravelGoals[kGoal].x, kTravelGoals[kGoal].y, kTravelGoals[kGoal].z);
}
void moreTeleportPreset() {
    beginGoal(kTravelGoals[std::clamp(g_presetIndex, 0, static_cast<int>(std::size(kTravelGoals)) - 1)]);
}

std::vector<std::string> presetNames() {
    std::vector<std::string> o;
    for (const TravelGoal& t : kTravelGoals) o.push_back(t.name);
    return o;
}

void armourKeep(Ped p);
void tickNoScreenEffects();  // with the screen filters below
extern bool g_noScreenEffects;
extern int g_noFxLastIndex;
void tickLabsSlow() {
    // Confirmed rows (no longer Lab): run with or without the Labs switch.
    moreTickVehicle();
    myVehiclesTick();
    tickRadioReadback();
    tickEmoteReadback();
    tickDance();
    if (g_reserveAmmo) reserveAmmoSet(true);
    // Confirmed in game 2026-12-11 (no longer Lab): infinite underwater breath, infinite focus test below.
    if (g_infiniteBreath && me().valid()) {
        PED::SET_PED_MAX_TIME_UNDERWATER(me(), 99999.f);
        PLAYER::_0x16CA1E254AE061BD(0, 100.f);
    }
    if (g_infiniteFocus && me().valid()) focusFill();  // confirmed in game 2026-12-11 (slot 0)
    // Confirmed in game 2026-12-19 on VODKA (no longer Lab): zero damage, full damage proofs, NPC melee damage.
    if (me().valid()) {
        if (g_labs.proofs) labsApplyProofs(me());
        if (g_more.zeroDamage) moreSetZeroDamage(true);
    }
    if (g_more.aiMelee > 0) PED::SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(kAiMeleeMults[std::clamp(g_more.aiMelee, 0, 5)]);
    const Vehicle v = myVehicle();
    if (g_labs.armour && me().valid()) armourKeep(me());  // confirmed in game 2026-12-17
    // Confirmed in game 2026-12-16 (no longer Lab): full tank and full nitrous.
    // Fuel: 0x27AF2B2CB362AC7B(vehicle, 1.0), it takes 0 to 1. Nitro: 0xF8608BD96BB7A1E7(vehicle, 1.0) is VEHICLE
    // _SET_NITROUS_LEVEL (natives.h still calls it TASK::SET_NEXT_DESIRED_MOVE_STATE, an older guess).
    if (v.valid() && g_labs.fuel) _UNNAMED::_0x27AF2B2CB362AC7B(v, 1.0f);
    if (v.valid() && g_labs.nitro) TASK::SET_NEXT_DESIRED_MOVE_STATE(v, 1.0f);
    // No longer Lab rows either: silent footsteps, and the screen effects that are cleared every 0.5 s. Behind the Labs switch they
    // did nothing while it was off.
    if (g_more.silentSteps && me().valid()) PED::SET_PED_CONFIG_FLAG(me(), 61, FALSE);
    tickNoScreenEffects();
    if (!g_labsEnabled) return;
    const Ped p = me();
    if (p.valid()) {
        if (g_labs.nightVision) tickNightVision();
    }
    moreTick(p);
    if (g_labsVehicle.valid() && v != g_labsVehicle) labsRestoreVehicle(kLabsStrong | kLabsExplode | kLabsLockon);
    if (!v.valid()) return;
    int bits = 0;
    if (g_labs.strong) { VEHICLE::SET_VEHICLE_STRONG(v, TRUE); bits |= kLabsStrong; }
    if (g_labs.noExplode) { labsVehicleSurviveExplosions(v); bits |= kLabsExplode; }
    if (g_labs.noLockon) { VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(v, FALSE); bits |= kLabsLockon; }
    if (bits) {
        g_labsVehicle = v;
        g_labsApplied |= bits;
    }
}

void labsRevive() {
    const Ped p = me();
    if (!p.valid()) return;
    if (!ENTITY::IS_ENTITY_DEAD(p)) return notify("Labs: the player is not dead - nothing to revive");
    PED::RESURRECT_PED(p);
    PED::REVIVE_INJURED_PED(p);
    makeWhole();
    notify("Labs: revive requested");
}

void labsCleanPlayer() {
    const Ped p = me();
    if (!p.valid()) return;
    PED::CLEAR_PED_BLOOD_DAMAGE(p);
    PED::CLEAR_PED_ENV_DIRT(p);
    PED::CLEAR_PED_WETNESS(p);
    PED::SET_PED_SWEAT(p, 0.0f);
    notify("Labs: blood, dirt, wetness and sweat cleared");
}

// Forward teleport that lands on the ground: the probe must find ground within 40 m of the
// target height (so a roof or bridge far above or below is not picked), else the height stays.
void labsTeleportForward() {
    const Entity e = mover();
    if (!e.valid()) return;
    const float distance = kLabsTeleport[std::clamp(g_labsTeleportIndex, 0, 3)];
    Vector3 target = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e, vec(0.f, distance, 0.f));
    STREAMING::REQUEST_COLLISION_AT_COORD(target);
    float z = 0.f;
    const bool ground = groundZ(target, &z) && std::fabs(z - target.z) < 40.f;
    if (ground) target.z = z + 1.0f;
    teleport(e, target);
    notify(std::string("Teleport: forward ") + kLabsTeleportNames[std::clamp(g_labsTeleportIndex, 0, 3)] +
           (ground ? " (on the ground)" : " (ground not loaded: same height)"));
}

// ---------------------------------------------------------------------------
// Signal recorder (System > Signals). Master switch OFF at every start: no trace hook, no file.
// Events come from this fiber (menu, scans) and from VINCOHook's native tracer (polled lines);
// the file is written by the recorder's own worker thread only.
// ---------------------------------------------------------------------------
vhsignals::Recorder* g_signals = nullptr;
bool g_signalsEnabled = false;
bool g_sigNatives = false, g_sigDiscovery = true, g_sigEntities = true, g_sigMenu = true, g_sigFaults = true;
int g_sigPresetIndex = 1;
const char* kSigPresets[] = {"Custom pattern", "SET_PED_*", "SET_ENTITY_*", "SET_VEHICLE_*", "TASK_*"};
int g_sigCountIndex = 1;
const int kSigCountSeconds[] = {5, 10, 30, 60};
const char* kSigCountNames[] = {"5 s", "10 s", "30 s", "60 s"};
bool g_sigTraceOurs = false;   // a trace/count started from this page is running
uint64_t g_sigTraceSeq = 0;    // last tracer line taken over
std::vector<Entity> g_sigPrevSeen;
// Custom trace pattern, typed in onKey and read by the script.
std::mutex g_sigPatternLock;
std::string g_sigPattern = "SET_PED_*", g_sigPatternBefore;
std::atomic<bool> g_sigPatternEdit{false};  // set by the row, cleared by Enter/Esc in onKey

bool sigWants(uint32_t source) { return g_signals && g_signals->Wants(source); }
void sig(uint32_t source, const std::string& text) {
    if (sigWants(source)) g_signals->Record(source, text);
}

uint32_t sigSourceMask() {
    return (g_sigNatives ? vhsignals::kNatives : 0u) | (g_sigDiscovery ? vhsignals::kDiscovery : 0u) |
           (g_sigEntities ? vhsignals::kEntities : 0u) | (g_sigMenu ? vhsignals::kMenu : 0u) |
           (g_sigFaults ? vhsignals::kFaults : 0u);
}

std::string sigTraceText(void (*fn)(char*, int)) {
    char b[256] = {};
    fn(b, sizeof(b));
    return b;
}

// Stops a trace or count this page started, never one of another plugin.
void sigStopOurTrace(const char* why) {
    if (!g_sigTraceOurs) return;
    g_sigTraceOurs = false;
    if (!vhTraceActive()) return;
    const std::string r = sigTraceText(vhTraceStop);
    logLine(("VINCO: signals: " + std::string(why) + ": " + r).c_str());
}

// Every frame: take over new tracer lines (at most 64 per frame).
void tickSignals() {
    if (!g_signals) return;
    if (g_sigTraceOurs && (!g_signalsEnabled || !g_sigNatives)) sigStopOurTrace("source off");
    if (g_sigTraceOurs && !vhTraceActive()) g_sigTraceOurs = false;  // a count ended by itself
    if (!sigWants(vhsignals::kNatives)) return;
    char line[512];
    for (int i = 0; i < 64; ++i) {
        const uint64_t seq = vhTraceNext(g_sigTraceSeq, line, sizeof(line));
        if (!seq) break;
        g_sigTraceSeq = seq;
        g_signals->Record(vhsignals::kNatives, line);
    }
}

// Lines written before the source was switched on are not taken over.
void sigSkipOldTraceLines() {
    char line[8];
    for (int i = 0; i < 300; ++i) {
        const uint64_t seq = vhTraceNext(g_sigTraceSeq, line, sizeof(line));
        if (!seq) break;
        g_sigTraceSeq = seq;
    }
}

void tickPhoneGuard();
void tickAimMemory();
void tickWardrobeCheck();
void tickPlatform();
void arrivalOver();
extern bool g_saveWarn;
void quitGame();
int giveWeaponSetGame(int set);  // platform_pages.inc: the set's weapon groups through giveWeapon
void giveWeaponSet() {
    if (!me().valid()) return;
    const int set = std::clamp(g_loadout, 0, 3);
    const int n = giveWeaponSetGame(set);
    if (n < 0) return;
    char b[160];
    snprintf(b, sizeof(b), "VINCO: weapon set %s: %d weapons given (giveWeapon)", kLoadoutNames[set], n);
    logLine(b);
    notify(std::string(kLoadoutNames[set]) + " set: " + std::to_string(n) + " weapons given - look in your weapon wheel");
}
bool g_runIndoors = false;
extern bool g_war, g_riot;
extern int g_riotCrowd;
extern const float kRiotCrowd[];
// Fast run OFF: reset the multiplier and clear the old move rate override (an ini of an older build may have set it).
void stopFastRun() {
    if (nativeExists(0x4670BDA1B8A2937Bull)) _UNNAMED::_0x4670BDA1B8A2937B();
    if (me().valid() && nativeExists(0xA61F8F084BE6748Aull)) PED::_0xA61F8F084BE6748A(me());
}
void tickArmour();
void tickGarageExperiment();
void tickStory();
namespace vhgaragegame { void guardLotsForLoads(); }
void liftLuaDim();  // platform_pages.inc: our own dark of a mod ends
void drawLuaDim();  // platform_pages.inc
void drawLuaShapes();  // platform_pages.inc: vh.draw_* of the Lua mods, this frame
namespace svc {  // service_vehicles.inc
extern int g_standout; std::vector<std::string> standoutNames(); void spawnStandout();
extern int g_index;
std::vector<std::string> names();
void spawnSelected();
void policeLookOnMyCar();
void policeToKeeper();
int trackerCount(const Vehicle& v);
void prepareForWorkshop();
void tick();
}
namespace vhguide {  // guide_card.inc
void drawCard();
void play(const std::string& title, const std::vector<std::string>& lines, const std::string& folder = {});  // FOLDER: the mod it is about, whose keys stand in it
}
namespace vhother {  // other_people.inc
extern int g_who, g_height, g_fat, g_muscle;
std::vector<std::string> heights();
void change();
void allBack(bool tell);
void tick();
}
namespace vhheight {  // character_height.inc
extern int g_pick;
std::vector<std::string> names();
void picked(int);
void tick();
}
void tellAnswer(const vinco::Answer& a);  // forward/K1.inc
namespace vhuni {  // uniforms.inc
extern int g_donor, g_look, g_group, g_piece, g_way;
extern bool g_keep;
std::vector<std::string> donorNames();
std::vector<std::string> lookNames();
void refreshPieces();
void wearChosenLook();
void ownLook();
void wearChosenPiece();
void takeOffAll();
void toWardrobe();
void tick();
}
#include "perf.inc"
#include "run.inc"
#include "foot_gravity.inc"

namespace vhdown { void tick(); }  // set_down.inc
void tickPendingLibrarySpawns();  // below spawnLibraryRecord: people and animals asked for from a library
namespace vhlua { void tickAskedThings(); }  // lua/game_side.inc
// Change gravity (2026-12-21). The game's level (SET_GRAVITY_LEVEL) reaches neither a person on foot nor a car: a fall of 6 m
// in a car took 1.12 s with and 1.28 s without it, held up by the menu 2.09 s (test run of 2026-12-22, 23:19). It is still
// set, for loose things nobody has measured. What the menu does itself: your own fall gets the difference as speed each frame
// (Only you), and vehicles that fall within 80 m of you are held up the same way (Everyone, Only the world). The levels' share
// of normal gravity as in earlier titles (9.8, 2.4, 0.1, 0).
int g_gravityLevel = 0;  // what the game was last given
void gravityChanged() {
    const int level = g_gravityOn && g_gravityFor != 1 ? std::clamp(g_wish.nature.pull, 0, 3) : 0;
    if (level == g_gravityLevel) return;
    g_gravityLevel = level;
    MISC::SET_GRAVITY_LEVEL(level);
    logLine(("VINCO: gravity: the game's level is " + std::to_string(level)).c_str());
}
void gravityCars(std::vector<Entity>* out);  // the vehicles near you, below g_luaGame
int g_gravityListed = 0, g_gravityHeld = 0;  // vehicles in the list and held up in this frame, for the release test
// Only what falls is held up: no name in the build tells an aircraft from a car, and a helicopter in level flight must not climb.
void holdFalling(Entity e, float share, float dt) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_IN_AIR(e)) return;
    Vector3 v = vh::invoke<Vector3>(0x95BE623A0D24F67Eull, e, FALSE);  // GET_ENTITY_SPEED_VECTOR, world axes
    if (!std::isfinite(v.z) || v.z > -1.f) return;
    v.z = std::min(v.z + 9.8f * (1.f - share) * dt, -0.5f);  // it always comes down
    ENTITY::SET_ENTITY_VELOCITY(e, v);
    ++g_gravityHeld;
}
// Seconds on a clock that is fine enough for one frame. GetTickCount64 goes in steps of 15.6 ms: a frame of 25 ms read as 15.6 or 31.2,
// and "Only you" divides a way by that time and gives the game the result as the new speed, so the fault grew from frame to frame.
double gravityClock() {
    static const double each = [] { LARGE_INTEGER second; return QueryPerformanceFrequency(&second), 1.0 / static_cast<double>(second.QuadPart); }();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) * each;
}
void tickWorldGravity(float share) {
    static ULONGLONG listAt = 0;
    static double last = 0;
    static std::vector<Entity> cars;
    const ULONGLONG now = GetTickCount64();
    const double clock = gravityClock();
    const float dt = static_cast<float>(clock - last);
    last = clock;
    if (dt <= 0.f || dt > 0.2f) return;
    if (now - listAt > 500) listAt = now, cars.clear(), gravityCars(&cars);
    g_gravityListed = static_cast<int>(cars.size()), g_gravityHeld = 0;
    const Entity mine = PED::IS_PED_SITTING_IN_ANY_VEHICLE(me()) ? mover() : Entity{};
    for (const Entity& e : cars) if (!(e == mine)) holdFalling(e, share, dt);
    if (g_gravityFor == 0 && mine.valid() && !ENTITY::IS_ENTITY_DEAD(me())) holdFalling(mine, share, dt);
}
void tickGravity() {
    if (!g_gravityOn || !g_wish.nature.pull || g_wish.you.throughWalls) return;
    static const float kShare[4] = {1.f, 0.25f, 0.01f, 0.f};
    if (g_gravityFor != 1) tickWorldGravity(kShare[std::clamp(g_wish.nature.pull, 0, 3)]);
    if (gravityOnFoot(kShare[std::clamp(g_wish.nature.pull, 0, 3)], g_gravityFor != 2)) return;  // the game's level does not reach a person on foot
    if (g_gravityFor != 1) return;
    static Vector3 before{};
    static ULONGLONG logAt = 0;
    static double beforeAt = 0;
    static Entity last;
    const Entity e = mover();
    const ULONGLONG now = GetTickCount64();
    const double clock = gravityClock();
    if (!e.valid() || ENTITY::IS_ENTITY_DEAD(me()) || !ENTITY::IS_ENTITY_IN_AIR(e)) { beforeAt = 0; return; }
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    if (beforeAt > 0 && clock - beforeAt < 0.002) return;  // twice in one frame
    const float dt = static_cast<float>(clock - beforeAt);
    Vector3 v{};
    if (beforeAt > 0) v = vec((at.x - before.x) / dt, (at.y - before.y) / dt, (at.z - before.z) / dt);
    const bool usable = beforeAt > 0 && e == last && dt < 0.2f && v.x * v.x + v.y * v.y + v.z * v.z < 120.f * 120.f;  // no teleport
    before = at, beforeAt = clock, last = e;
    if (!usable) return;
    const float was = v.z;
    v.z = std::clamp(v.z + 9.8f * (1.f - kShare[std::clamp(g_wish.nature.pull, 0, 3)]) * dt, -60.f, 40.f);
    ENTITY::SET_ENTITY_VELOCITY(e, v);
    if (now - logAt > 5000) {
        logAt = now;
        char b[120];
        snprintf(b, sizeof(b), "VINCO: gravity: only you, up/down speed %.2f -> %.2f m/s", was, v.z);
        logLine(b);
    }
}
// How full the streets are. Of several rows that want something the last call of the frame counts, so the fights come last.
bool g_modsWait = false;    // questions that only take pictures: the mods hear of a mission, so nobody comes to collect a debt meanwhile
bool g_calmStreets = false;  // a question of the test rounds that needs no strangers (release_rounds.inc): the streets stay empty while it runs
namespace vhwhole { bool thins(); }  // scene.inc: a scene is being staged
bool g_streetsHeld = false;  // the same for a question that wants no parked cars either
void tickCrowds() {
    if (vhwhole::thins()) {  // nobody new while the places are given out; in development, off
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f), VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f), VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f), PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f), PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.f);
        return;
    }
    const bool nobody = g_calmStreets || g_streetsHeld, war = g_war && g_labsEnabled;
    const float traffic = nobody ? 0.f : kDensity[std::clamp(g_wish.streets.cars, 0, 6)], people = nobody ? 0.f : kDensity[std::clamp(g_wish.streets.walkers, 0, 6)];
    // The game's lasting numbers first; those of the picture only where they are not to be had, or both would count. A war brings its own people.
    const int held = vhgs::scaleStreets({war && !nobody ? 1.f : people, people, traffic, g_calmStreets && !g_streetsHeld ? 1.f : traffic});  // a calm question keeps its parked cars
    if ((nobody || g_wish.streets.cars != 4) && !(held & 4)) {
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(traffic);
        VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(traffic);
        // The row Parked cars sets these itself, with this factor in it.
        if (!vhgs::g_densNative[1]) VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(traffic);
    }
    if ((nobody || g_wish.streets.walkers != 4) && !(held & 1)) {
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(people);
        PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(people);  // those who walk by
        if (!vhgs::g_densNative[0]) PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(people);
    }
    if (war) PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(3.f);
    if ((!war && !g_riot) || g_riotCrowd <= 0) return;
    const float crowd = kRiotCrowd[std::clamp(g_riotCrowd, 0, 4)] * (war ? 2.f : 1.f) * (held & 1 ? 1.f : people);
    PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(crowd);
    PED::_SET_AMBIENT_PED_DENSITY_MULTIPLIER_THIS_FRAME(crowd);
    PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(crowd);
    if (g_riotCrowd < 4) return;
    VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(1.5f * (held & 4 ? 1.f : traffic));
    VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(1.5f * (held & 4 ? 1.f : traffic));
}
#include "kept_switches.inc"
// The parts of the menu that work on their own. The names are those of the performance log: they are compared between versions.
void tickHeldParts() {
    VH_PERF_CALL("held.tickTopSpeed", tickTopSpeed());
    VH_PERF_CALL("held.tickWaypointTeleport", tickWaypointTeleport());
    VH_PERF_CALL("held.tickLabsFrame", tickLabsFrame());
    VH_PERF_CALL("held.tickSignals", tickSignals());
    VH_PERF_CALL("held.tickWardrobeCheck", tickWardrobeCheck());
    VH_PERF_CALL("held.tickPlatform", tickPlatform());
    VH_PERF_CALL("held.tickArmour", tickArmour());
    VH_PERF_CALL("held.tickStory", tickStory());
    VH_PERF_CALL("held.tickGarageExperiment", tickGarageExperiment());
    VH_PERF_CALL("held.svc.tick", svc::tick());
    VH_PERF_CALL("held.vhuni.tick", vhuni::tick());
    VH_PERF_CALL("held.vhtrain.tick", vinco::training::tick(GetTickCount64()));  // its name in the logs of older versions
    VH_PERF_CALL("held.vhheight.tick", vhheight::tick());
    VH_PERF_CALL("held.vhother.tick", vhother::tick());
    VH_PERF_CALL("held.noKeyTick", noKeyTick());
}
void heldVehicle() {
    const Vehicle v = myVehicle();
    // First the one you left, so that it does not stay indestructible or invisible for good.
    if (g_vehGodApplied.valid() && (!g_wish.car.unbreakable || g_vehGodApplied != v)) restoreVehGod();
    if (g_vehInvisApplied.valid() && (!g_wish.car.unseen || g_vehInvisApplied != v)) restoreVehInvisible();
    if (!v.valid()) return;
    if (g_wish.car.unbreakable) {
        g_vehGodApplied = v;
        shieldVehicle(v, true);
    }
    if (g_wish.car.unseen) {
        g_vehInvisApplied = v;
        ENTITY::SET_ENTITY_VISIBLE(v, FALSE);
    }
}
void tickAutoRepair() {  // each tick: it has a clock of its own for every vehicle
    if (!g_wish.car.mendsItself) return;
    if (const Vehicle v = myVehicle(); v.valid() && vehicleNeedsRepair(v)) repairVehicle();
}
// Once a tick: the game's scripts set back what a switch did, so every switch that is on is said again. No waiting in here.
void tickHeld() {
    // Also without a player, that is while a save loads: a load must never meet our own garage lists (three crashes came from that).
    VH_PERF_CALL("held.guardLotsForLoads", vhgaragegame::guardLotsForLoads());
    const Ped p = me();
    if (!p.valid()) return;
    g_lastYou = p;
    tickHeldFrame(p);
    tickHeldParts();
    VH_PERF_CALL("held.tickAutoRepair", tickAutoRepair());
    const ULONGLONG now = GetTickCount64();
    if (now - g_lastSlow < 500) return;
    g_lastSlow = now;
    VH_PERF("held.every500ms");
    heldPlayer(p);
    heldVehicle();
    heldWorld(p);
    VH_PERF_CALL("held.tickLabsSlow", tickLabsSlow());
}

// ---------------------------------------------------------------------------
// Menu model
// ---------------------------------------------------------------------------
// Runs a row's callback from a copy with a copied value: the callback may build the page again, which frees the row
// (and the callback) while it still runs (2026-12-21: a Lua mod switched on closed the menu for the rest of the session).
template <class Fn, class Value> void callRow(Fn fn, Value value) { if (fn) fn(value); }

// The rows, their makers and the pages stand in page_rows.h.
MenuBook g_book;
std::atomic<bool> g_open{false};  // is the menu open? Threads of our own ask it too; everything else here belongs to the script and onKey

// Mouse-driven overlay interactions. Hit regions are rebuilt by draw() and
// consumed on the next script tick; all feature actions still run on the game fiber.
struct HitRegion { float x, y, w, h; int kind, arg; };
enum HitKind { HIT_NAV = 1, HIT_OPTION, HIT_LIBRARY_CARD, HIT_LIBRARY_SEARCH, HIT_LIBRARY_FILTER,
               HIT_LIBRARY_ACTION, HIT_WEAPON_CARD, HIT_WEAPON_SEARCH, HIT_WEAPON_EQUIP,
               HIT_LOGGER_SWITCH, HIT_LIBRARY_REFRESH, HIT_CAND_ROW, HIT_CAND_FILTER, HIT_CAND_ACTION,
               HIT_GROUP, HIT_PAGE_TAB, HIT_HOME_TILE, HIT_NAME_DIALOG, HIT_OPTION_SELECT, HIT_WEAPON_GIVE,
               HIT_LAUNCHER, HIT_GLOBAL_SEARCH, HIT_SEARCH_ROW, HIT_SEARCH_OPTION, HIT_WORKSPACE_OPEN,
               HIT_WORKSPACE_CLOSE, HIT_HUB_TILE, HIT_CATEGORY, HIT_CONFIRM, HIT_LABS_BLOCK, HIT_BACKDROP,
               HIT_SCROLLBAR, HIT_VEHICLE_FINDER, HIT_VEHICLE_CLASS, HIT_PROP_IMPORT, HIT_PROP_CATEGORY,
               HIT_CLOTH_CARD, HIT_CLOTH_CATEGORY, HIT_CLOTH_SEARCH, HIT_CLOTH_ACTION,
               HIT_CLOTH_ADD, HIT_MINI_TAB, HIT_MINI_ROW, HIT_MINI_FULL, HIT_MINI_CLOSE, HIT_MINI_SWITCH,
               HIT_PART, HIT_ACTIVE_CHIP, HIT_LIVE, HIT_PIN, HIT_CAT_FAMILY, HIT_CAT_CHIP, HIT_CAT_SORT, HIT_CAT_FOLD,
               HIT_GARAGE_CARD, HIT_GARAGE_ACT, HIT_GARAGE_PICK, HIT_GARAGE_SPOT,
               HIT_STUDIO, HIT_STUDIO_OPEN };  // 2026-12-21: the vehicle workshop studio (vehicle_studio.inc)  // menu redesign 2026-12-19 (redesign_view.inc)
constexpr int HIT_DESIGN = HIT_STUDIO_OPEN + 2;  // SETTINGS > Designs: a design, or behind the last one "show a message" (designs_page.inc)
constexpr int HIT_MODLIB = HIT_STUDIO_OPEN + 1;  // MODS > Library (mod_library.inc, 2026-12-22): one kind, its own codes in the argument
std::vector<HitRegion> g_hitRegions;
// Scroll bar drag: pressed on a list's scroll bar, the list follows the mouse until the button is released.
enum ScrollList { SCROLL_NONE = -1, SCROLL_PAGE = 0, SCROLL_SEARCH = 1 };
struct { int list = SCROLL_NONE; int page = -1; } g_scrollDrag;
bool g_searchActive = false;
// Control Center redesign: a workspace window over the control center, the workspace launcher (NUM *),
// the global search in the header (NUM /), the confirm dialog.
bool g_workspaceOpen = false;
bool g_hubOpen = false;
int g_hubFocus = 0;
int g_modelDbPage = 0;  // page the Model Database workspace reopens on (0 = NPC library)
bool g_globalSearchActive = false;
std::string g_globalSearchText;  // typed in onKey, guarded by g_globalSearchLock
std::mutex g_globalSearchLock;
std::string g_searchBuiltFor;
std::vector<std::pair<int, int>> g_searchResults;  // page, item
int g_searchCursor = 0;
int g_weaponCategory = 0;  // 0 all, else index + 1 into weaponCategories()
struct ConfirmState { bool open = false; int page = 0, item = 0, direction = 0, focus = 0; bool stays = false; } g_confirm;  // stays: the save protection asks as well; page -1: only it asks (save_pages.inc)
volatile LONG g_confirmEnter = 0;
std::string g_librarySearchText;
std::string g_weaponSearchText;
std::string g_clothSearchText;
int g_clothCategory = 0, g_clothSelection = 0;  // category: 0 all, else index + 1 into g_clothCategories
int g_libraryFilter = 0; // 0 all, 1 resolved names, 2 unresolved
// Class filter of the Vehicle Hangar. tokens: classes of a model, parted by "|": the words of VINCO_ModelNames.tsv, and the older ones players may
// have given their vehicles. The first group shows all, the last one takes what has no class.
struct VehicleClassGroup { const char *label, *tokens; };
constexpr VehicleClassGroup kVehicleClassGroups[] = {
    {"All classes", ""},
    {"Super", "super"},
    {"Sports", "sports"},
    {"Sports classics", "sportsclassic"},
    {"Muscle", "muscle"},
    {"Coupes & sedans", "sedan|coupe|compact"},
    {"SUVs & pickups", "suv|pickup"},
    {"Off-road", "offroad"},
    {"Vans & buses", "van|bus"},
    {"Motorcycles & bicycles", "motorcycle|bicycle"},
    {"Boats", "boat"},
    {"Helicopters", "helicopter"},
    {"Planes", "plane"},
    {"Emergency & military", "emergency|military"},
    {"Industrial & utility", "industrial|utility|service|commercial|truck"},
    {"Trailers & trains", "trailer|train"},
    {"Other / no class", ""},
};
constexpr int kVehicleClassGroupCount = static_cast<int>(std::size(kVehicleClassGroups));
int g_vehicleClassFilter = 0;
// Group of a class token; empty, "other", "aircraft" (old user class) and unknown tokens -> the last group.
int vehicleClassGroup(const std::string& cls) {
    if (cls.empty()) return kVehicleClassGroupCount - 1;
    for (int g = 1; g < kVehicleClassGroupCount - 1; ++g) {
        const std::string tokens = kVehicleClassGroups[g].tokens;
        size_t start = 0;
        while (start <= tokens.size()) {
            const size_t end = tokens.find('|', start);
            if (tokens.compare(start, end == std::string::npos ? std::string::npos : end - start, cls) == 0) return g;
            if (end == std::string::npos) break;
            start = end + 1;
        }
    }
    return kVehicleClassGroupCount - 1;
}
// Prop Library category filter: the first part of the dictionary class ("roadside-bins" -> "roadside"), which is the
// game's own prop group (tools/model_groups.tsv). Group 0 = all; the last
// group takes props without a class (the older dictionary props) and unknown categories.
struct PropCategory { const char* label; const char* token; };
const PropCategory kPropCategories[] = {
    {"All categories", ""}, {"Shops & commercial", "commercial"}, {"Mission props", "leveldesign"},
    {"Roadside", "roadside"}, {"Furniture", "furniture"}, {"Interior fittings", "interiors"}, {"Signs", "signs"},
    {"Building parts", "building"}, {"Storage & boxes", "storage"}, {"Lighting", "lighting"},
    {"Recreation", "recreational"}, {"Doors", "doors"}, {"Industrial", "industrial"}, {"Electronics", "electronics"},
    {"Garden", "garden"}, {"Plants", "nature"}, {"Tools", "tools"}, {"Static vehicles", "vehiclesstatic"}, {"Motorsport", "motorsport"},
    {"Rural", "rural"}, {"Statues", "statues"}, {"Vendors", "vendor"}, {"Minigame", "minigame"},
    {"Other / no category", ""}};
constexpr int kPropCategoryCount = static_cast<int>(std::size(kPropCategories));
int g_propCategoryFilter = 0;
int propCategory(const std::string& cls) {
    const std::string top = cls.substr(0, cls.find('-'));
    for (int g = 1; g < kPropCategoryCount - 1; ++g)
        if (!top.empty() && top == kPropCategories[g].token) return g;
    return kPropCategoryCount - 1;
}
int g_libraryScroll = 0;
int g_weaponScroll = 0;
bool g_allowLibrarySpawn = false; // must be deliberately enabled; existing spawn path remains experimental
bool g_spawnSaid = false;         // you, or the values you have saved, say how that switch stands: VINCO_Unlock.ini read late does not turn it on
bool g_unlockPersist = false;      // Settings: Labs + spawning switched on at every start (VINCO_Unlock.ini)
void setUnlockPersist(bool on);
void saveSettings();
void loadSettingsNow();
void forgetSettings();
int g_profile = 0;        // SETTINGS > System: the profile SAVE / LOAD acts on (0.8.3)
bool g_padMenu = false;   // SETTINGS > Menu: the game pad drives the menu (0.8.3, off by default)
void saveProfile();
void loadProfile();
void importSettings();
void undoSettings();     // 0.9.0 rollback: the newest settings snapshot back
namespace vhreports { bool offeredHere(); }  // test_reports.inc
namespace vhfiles { extern std::atomic<bool> g_goes; void again(); }  // files_check.inc
namespace vhfaults {  // faults.inc: the steps, the situation and the faults for a report. A step itself: vhfault::step (fault_notes.h)
void tick();
void noteRow(int page, const std::string& caption);  // before the row does anything: it may be the one that ends the game
std::string pageStep(int page);
void looked(const vhevents::Seen& seen);             // what tickLuaEvents saw of the player
void modsLoaded();
void scriptError(const std::string& folder, const std::string& why);
void luaSaid(const std::string& line);               // the log of the mods: a bundle tells the errors of its parts there only
void scriptEnded();                                  // the menu's own script stopped with an error
}
namespace vhupdate { extern bool g_atStart, g_beta; void ask(bool quiet); }  // 0.9.0, platform_pages.inc
bool asksForUpdates(const MenuRow& row) { return row.onOff.at == &vhupdate::g_atStart || row.onOff.at == &vhupdate::g_beta || row.caption.rfind("Check for updates now", 0) == 0; }  // no mod presses these
void resetAllValues();
// Panel colours, changelog, workshops and the round-18 rows (implemented after the settings code).
namespace vhsaves {  // save_pages.inc
extern int g_level;
extern bool g_statesOn;
extern std::string g_wants;
extern vhsave::Guard g_guard;
const char* staysOf(int page, const MenuRow& row);
const char* backOf(const MenuRow& row);
vhsave::Guard::Say sayNow();
void answered(bool yes, bool session);
void levelChanged();
void statesChanged();
bool may(const char* what, std::string* why);
}
namespace vhback { extern int g_mode; void changed(); }  // start_place.inc
void saveTheme();
void applyPanelStyle();
// Settings > Panel: 0 = full-screen Control Center (default), 1 = mini bar at the left edge (mini_bar.inc).
int g_panelStyle = 0;
bool g_miniPlay = true;  // mini bar: the game keeps its input, the bar is used with the menu keys only
void loadThemeAtStart();
void appendChangelogRows(std::vector<MenuRow>& rows);
void buildCreditsPage();
void buildThanksPage();
void buildWorkshopPages();
void tickWorkshop(int activePage);
// 2026-12-21 [Lab]: the game's HUD (render phase 30) and radar (phase 2) left out by the hook.
// The game draws its pause menu and map in the HUD phase as well, so the hiding is lifted while one of them is open.
bool g_hideGameHud = false, g_hideGameRadar = false;
vinco::partmemory::Refused& wsMemory();                          // the parts a model did not take, and one more or less of them
void wsNoteRefused(uint64_t model, uint32_t item, bool refused);
bool luaRests();                       // release_test.inc: the mods stand still, so none of them brings anything back
bool hiddenByMod(const bool* flag);  // redesign_view.inc: a mod switched it on, not the player
void byYou(const bool* flag);         // the same place: now the player did
void putMeRight();                   // before cheatsOfLastTime
void notWritten(const char* file) {  // once for each file: what you change now is gone after the next start
    static std::set<std::string> told;
    if (told.insert(file).second) notify(std::string("Not saved: ") + file + " in mods\\VINCO cannot be written. Is the folder write protected, or does another program hold the file?");
}
int g_skinAll = vhwlook::kModern;  // "Skin for all widgets": the look last given to all of them
// Without its HUD layer (30) the game draws no small map either (seen on 2026-12-24), so that layer (2) goes along. Else the map would flash up
// with every prompt and every talk for which the HUD comes back.
bool rideHidesGame() { const auto s = vinco::viewing::rideShows(); return s == vinco::film::Shows::nothing || s == vinco::film::Shows::displays; }  // a take without the game's own display
bool hideMapPhase() { return setRenderPhaseHidden(2, g_hideGameRadar || g_hideGameHud || rideHidesGame() ? TRUE : FALSE) != FALSE; }
void hideGamePhase(int phase, bool on, bool* flag, const char* what) {
    const bool ok = phase == 2 ? hideMapPhase() : setRenderPhaseHidden(phase, on ? TRUE : FALSE) != FALSE;
    if (on && !ok) *flag = false;
    if (phase != 2) hideMapPhase();
    logLine((std::string("VINCO: gamehud: ") + what + (on ? " away, switched on" : " back, switched off") + (ok ? "" : " - refused (see the VINCOHook log)")).c_str());
    if (ok && !g_open) return;  // a mod switched it while you play (Better Life): no message each time
    notify(!ok ? std::string("The game's ") + what + " cannot be hidden here (see the log)" : std::string("Game ") + what + (on ? " hidden" : " shown again"));
}
namespace vstudio { extern bool g_open; void open(); void openAt(uint32_t place); void close(); void click(int arg); void input(); void openWardrobe(); void openInspect(int kind); void openLast(); }  // vehicle_studio.inc
namespace wstudio { bool searchKey(DWORD vk, BYTE scanCode); }  // wardrobe_studio.inc (2026-12-22): typing into its search field
namespace cstudio { extern bool g_open; extern const int kBase; void open(int tab); void close(); void click(int arg); void input(); }  // character_studio.inc
namespace wpstudio { extern bool g_open; extern const int kBase; void open(), close(), click(int arg), input(), tick(), draw(); }  // weapon_studio.inc
// Round 41: Give Items, Customize Weapon, Fix game weather, map fog (menu/items_weather_map.inc).
void buildPortPages();
void tickPorts(int activePage);
bool g_hideFog = false;
bool g_fastRegen = false;  // Player & Vitals: health that comes back by itself (menu/features/moving)
namespace siren { void toggleOnMyVehicle(); }
namespace vhports::wfix { extern bool g_on, g_letGo, g_timedFix; extern int g_seasonPick, g_missionTest; void changed(); std::string statusText(); int missionNow(); }
// game_state.inc (2026-12-19): weather widget, density getters, field of view, teleport on map click.
void arrangeStart();  // Arrange widgets, below handleInput
// 2026-12-21, extra_rows.inc and row_keys.inc (at the end of this file).
namespace vhonsite { extern int g_wardrobe, g_workshop, g_key; extern const std::vector<std::string> kKeys; void chosen(int place), tick(), shutdown(), openForMod(); }  // studio_place.inc
namespace vhx {
extern int g_gripPick, g_waves, g_waterLevel, g_wetRoads, g_tyreSet, g_tyreKind, g_stance, g_stanceWhere, g_setPick;
extern int g_hornWay; void hornRow(); bool horn(const Vehicle& v, int way, const std::string& mod, std::string* why);
extern int g_sunsetPick, g_snowGround, g_snowFalling; extern bool g_sunriseToo, g_snowTracks; bool rowOffered(std::string_view caption);  // snow.inc
extern bool g_modelDrive; extern int g_readySet, g_keptModel; void readySetUse(), keepForModel(), forgetModel();  // model_drive.inc
extern int g_stickerPlace; extern const char* const kStickerPlaceHelp; void stickerStep(int way), stickerTake(), stickersBefore(), stickersLook();  // stickers.inc
extern bool g_fireModes, g_fireInMissions; void fireNext();
extern int g_softDrive; extern bool g_softInMissions; void softForget();  // soft_drive.inc
extern bool g_padLight, g_padTriggers, g_padWanted, g_padHurt, g_padEmpty; extern int g_padColour, g_padBright, g_padPedals, g_padGun; std::vector<std::string> padColourNames(); MenuRow padSaysRow();
bool hazards(const Vehicle& v, bool on, const std::string& mod, std::string* why);
void teleportLook(); void blinkers(int which); void waves(int i); void waterLevel(int i); void wetRoads(int i); void waterBack();
std::vector<std::string> tyreNames(), tyreKindNames(); void fitTyres(); void fitTyreKind(int i); void stanceStep(int direction); void stanceBack();
bool roadVehicle(uint64_t model); void setShow(int i); void setSave(); void setWear(); void topUpFood(); void spawnTyped(); void clearRecord(); void tick();
}
namespace vhkeys { bool onKeyDown(int vk, bool repeat, bool menuOpen); void forget(); void tick(); void ask(int page, int index); }
namespace vhgame { extern bool g_noIdle; void idleRow(bool on); void bridgeTick(); void shutdown(); bool get(uint32_t key, double* value); bool set(uint32_t key, double value, std::string* why); }  // game_bridge.inc
namespace vhstats { void tick(); float drawHomeCard(float x, float y, float w); void resetAll(); }  // session_stats.inc
namespace vhgs { extern bool g_widgetsHidden, g_onceOnly; extern int g_sceneMode, g_widget, g_widgetPos, g_unit, g_fovPick, g_densPick[2]; extern bool g_mapClickTp, g_densNative[2]; void densityChanged(int i); void fovPicked(int i); void mapClickRemember(); void labsOff(); float drawMenuCard(float x, float y, float w); extern bool g_radioKey; extern int g_unitPick; extern int g_navWidget, g_navLook, g_tripWidget; extern bool g_tripOn; void standsAgain(); void drawNav(bool speedoShown, bool preview); int widgetAt(float mx, float my); void moveWidget(int i, float x, float y); void widgetBox(int i, float& x, float& y, float& w, float& h); void savePlaces(); void designAll(int design); std::string widgetsOverlapping(); void drawArrange(int hot, int held, int editHot); extern int g_editWidget; int editAt(float mx, float my); void editPlace(); bool editIsSlider(int part); void editSlide(int part, float mx); void editClick(int part); extern int g_sizePick[8]; extern int g_weaponWidget, g_crosshair, g_crosshairLook, g_crosshairSize; extern bool g_gameHudUp; void drawWeapon(bool preview); void drawCrosshair(); extern int g_wantedWidget, g_policeSight; void designsBack(), designsHeld(); void drawWanted(bool preview); extern int g_meters; extern bool g_modMeters; extern bool g_status; extern int g_statusLayout; extern bool g_statusHideFull; extern int g_design[8]; void drawModMeters(bool preview); extern int g_weightPick; void weightRelease(); void drawMeters(bool preview); void resizeWidget(int i, int step); void arrangeBegin(); void arrangeCancel(); void resetPlace(int i); void resetPlaces(); void orderPlaces(); bool orderAt(float mx, float my); extern int g_speedoLook, g_speedoPos; extern bool g_cruiseKeys; void drawSpeedo(bool shown, bool preview); void cruiseToggle(); }
void buildPeoplePages();
void tickPeople(int activePage);
void backToLastPlace();
void tickImpact();
void lightningStrike();
int g_impactMode = 0;
// Round 20 rows (implemented after the people block): camera, auto-drive, story hold, body and powers, map blips.
bool g_freecam = false, g_ghost = false, g_crimHold = false, g_stompLanding = false, g_markSelected = false, g_markGuards = false;
bool g_driveIndicators = true, g_drivePark = true;
int g_wideFov = 0, g_driveStyle = 1, g_driveSpeed = 2, g_shockRadius = 1;
int g_bodyFat = 2, g_bodyMuscle = 2, g_bodyGroup[6] = {2, 2, 2, 2, 2, 2};
const char* kDriveStyleNames[] = {"Careful", "Normal", "Rushed", "Ignore lights"};
const int kDriveMph[] = {25, 35, 50, 60, 80};  // 2026-12-13: mph (the game shows mph)
const float kShockRadii[] = {6.f, 12.f, 20.f, 35.f, 50.f, 80.f, 120.f};
const float kShockStrengths[] = {1.f, 1.5f, 2.f, 3.f};
int g_shockStrength = 0;
const char* kBodyGroups[] = {"Chest", "Belly and waist", "Hips and butt", "Legs", "Arms and shoulders", "Back and neck"};
const char* kBodySteps[] = {"-50%", "-25%", "Own", "+25%", "+50%", "+75%", "+100%"};
constexpr uint64_t kKyleMonsterKey = 0x4C602B0FD4B9212Bull;  // spawn key (MurmurHash3 x64 low64) of "cs_kyle_monster"
void freecamStart();
void freecamStop(const char* why);
void ghostSet(bool on);
void fovRelease();
void driveStart(int mode);
void driveRetune();
void driveStop(const char* why);
void forceMissionFail();
void criminalHoldRelease();
void shockwaveNow();
void becomeModel(uint64_t key, const char* what);
extern bool g_bodyAutoReturn;
extern bool g_bodyGameFlags;
extern bool g_phoneGuard;
extern int g_replaceWith[2];
std::vector<std::string> replaceNames();
void becomeAimed();
void backToStoryCharacter(bool quiet);
void bodyShapeReset();
std::string bodyShapeState();
void tickRound20();
void round20LabsOff();
void tickRoundVehicle();
void showFuelLevel();
bool g_fuelFloor = false, g_explosiveCheat = false, g_fireCheat = false;
bool g_lockWanted = false;
void clearAreaNow();
bool modOwns(const Entity& e);
int g_lockedWanted = 0;
ULONGLONG g_nextWantedLock = 0;
int g_nitroCapacity = 0, g_interiorColour = 0;
const float kNitroCapacities[] = {0.f, 1.f, 2.f, 5.f, 10.f};
struct InteriorColour { const char* name; int r, g, b; };
const InteriorColour kInteriorColours[] = {{"Unchanged", -1, -1, -1}, {"Black", 10, 10, 10}, {"White", 235, 235, 235},
                                            {"Red", 170, 20, 25}, {"Tan", 190, 150, 100}, {"Blue", 25, 60, 150}};
// Preview thumbnails: VINCO_Thumbs.tsv + thumbs/<type>_<page>.png beside the catalog. Only the
// index and the page cache exist so far; without entries every card shows an empty preview slot.
vhthumbs::AtlasIndex g_thumbIndex;
vhthumbs::PageCache g_thumbPages{createTexture, unloadTexture};
std::filesystem::path g_thumbDirectory;
std::vector<vhcatalog::ModelRecord> g_vehicleRecords, g_pedRecords, g_animalRecords, g_objectRecords;
std::vector<int> g_visibleVehicles, g_visiblePeds, g_visibleAnimals, g_visibleProps, g_visibleWeapons;
uint64_t g_scanPassCount = 0;
int g_weaponSelection = 0;
struct StatusCache {
    ULONGLONG updatedAt = 0;
    uint64_t vehicles = 0, peds = 0, animals = 0, objects = 0, named = 0;
    uint64_t candidatesValidated = 0, candidatesPending = 0;
    uint64_t vehicleCandidatesValidated = 0, vehicleCandidatesPending = 0;  // Vehicle finder (Hangar)
    bool inVehicle = false;
    uint64_t vehicleKey = 0;
    std::string vehicleName;
} g_statusCache;

// The logger starts OFF intentionally. Its worker performs disk I/O only; all
// game-native discovery stays on this plugin's game-script fiber.
vhcatalog::CatalogLogger* g_catalogLogger = nullptr;
bool g_loggerToggle = false;
bool g_loggerReady = false;
HMODULE g_module = nullptr;
int g_scanIntervalIndex = 2; // 5 seconds by default
ULONGLONG g_nextDiscoveryScan = 0;
const DWORD kScanIntervals[] = {1000, 2000, 5000, 10000, 30000};
const char* kScanIntervalNames[] = {"1 sec", "2 sec", "5 sec", "10 sec", "30 sec"};
int g_cashAmountIndex = 2;
// Cash amounts. "Add cash to wallet" goes through the game's inventory (wallet_inventory.h);
// SET_PED_MONEY only sets a ped field the wallet does not show (in-game
// test 2026-12-08: read-back matched, wallet unchanged).
// The wallet holds at most $20,000 (the ledger adds only what still fits).
const int kCashAmounts[] = {1000, 2500, 5000, 10000, 20000};
const char* kCashAmountNames[] = {"$1,000", "$2,500", "$5,000", "$10,000", "up to $20,000"};
// Bank deposits have their own amounts (2026-12-16); the last one is a number you type.
int g_bankAmountIndex = 2;
int64_t g_bankOwnAmount = 0;
const int kBankAmounts[] = {1000, 5000, 10000, 25000, 50000, 100000, 250000, 500000, 1000000, 1500000, 2000000};
const char* kBankAmountNames[] = {"$1,000", "$5,000", "$10,000", "$25,000", "$50,000", "$100,000", "$250,000", "$500,000",
                                  "$1,000,000", "$1,500,000", "$2,000,000", "My own amount"};
int64_t bankAmount() { return g_bankAmountIndex >= 11 ? g_bankOwnAmount : kBankAmounts[std::clamp(g_bankAmountIndex, 0, 10)]; }
void askBankAmount();
void startTextEdit(int page, const std::string& rowLabel, std::function<void(std::string)> then, std::function<void()> onCancel);
std::string bagTake(uint32_t item, int count);
bool playerHasWeapon(Ped player, Hash weapon);
void armourStart(bool quiet);
void armourAuto(bool on);
void bankDepositConfirmed(int64_t amount);
std::string readEntityPools();
void spawnCopyOfMyVehicle();
// My vehicles (2026-12-11): the menu's own list of the player's vehicles, VINCO_MyVehicles.tsv beside the menu.
int g_myVehIndex = 0;
bool g_garageTen = false;  // every garage you drive into has 10 spots, kept by the menu (VINCO_Garage.ini)
int g_garageCarIndex = 0, g_garageIndex = 0;  // "Garage: car" and "Garage: garage", 0 = Automatic
bool g_myVehAuto = false;
void myVehiclesLoad();
void myVehiclesRefreshRow();
void myVehiclesAddCurrent(const char* source, bool quiet);
void myVehiclesSpawnSelected();
bool g_seatInSpawn = false;  // Spawn and get in: set for one spawn (seatIfAsked below)
// 2026-12-20: "Spawn the last one again" - the last library spawn (page, record, got in or not); -1 = none yet.
int g_lastSpawnPage = -1, g_lastSpawnRecord = -1;
bool g_lastSpawnGotIn = false;
void spawnLastAgain();
// 2026-12-20: car extras on DRIVING_P (tickCarExtras below): alarms off, vehicle jump key.
bool g_noCarAlarm = false;
int g_vehJumpKey = 0;  // 0 Off, 1 NUM /, 2 Page Up, 3 Page Down
void tickCarExtras();
int g_cleanKey = 0;  // Clean recording mode key: 0 Off, 1 Pause, 2 Scroll Lock, 3 End (g_cleanMode: top of the file)
void tickCleanMode();
void spawnLibraryRecord(int page, int recordIndex);
// 2026-12-20: saved people (VINCO_People.txt: name|0xMODEL), on PEOPLE_P; implemented below tickPendingLibrarySpawns.
int g_savedPersonIndex = 0;
std::vector<std::string> savedPeopleNames();
void savedPersonSaveSelected();
void savedPersonSpawn();
void savedPersonBecome();
void savedPersonForget();
template <typename Fn>
void spawnAndGetIn(Fn&& spawn) {
    g_seatInSpawn = true;
    spawn();
    g_seatInSpawn = false;  // the spawn failed or was refused: never seat on a later spawn
}

void myVehiclesRemoveSelected();
void garageList();
void garageCopyToFreeSpot();
void garageRemoveChosen();
void garageTenChanged(bool on);
void loadGarageTenAtStart();
void tickGarageExperiment();
void myVehiclesTick();
void deleteMySpawns();
std::string mySpawnsText();
bool giveWeaponTo(const Ped& p, uint32_t key);  // platform_pages.inc
std::string readGameWeatherList();
std::string readWeatherProbe();
void buildStoryPage();
constexpr int kPedMoneyFieldMax = 0xFFFF;  // more than that, and a person's money starts at 0 again (read back in the game, 2026-12-08)

// The row of a switch the game undoes: it stands in the record (kept_switches.inc) with all it says, the page only calls its name.
MenuRow keptRow(const char* caption) {
    const kept::Switch* const s = kept::find(kKeptSwitches, std::string_view(caption));
    if (!s) return outOfReach(caption);  // tests/keptswitchestest.cpp: there is none like that
    return onOff(s->caption, s->on, [s](bool on) { kept::turned(*s, on, me()); }).explain(s->help);
}

// Experimental row on its topic page: marked, explained and locked until the Labs master is ON.
MenuRow lab(MenuRow i, std::string d) {
    i.held.lab = true;
    i.caption += "  [Lab]";
    i.held.locked = !g_labsEnabled;
    i.help = std::move(d) + " Experimental: locked until SETTINGS > Labs > Experimental features is ON.";
    return i;
}
// Row that changes the save or deletes something: the confirm dialog asks first (mouse and keyboard).
MenuRow confirmed(MenuRow i, std::string question, bool destructive = false) {
    i.held.question = std::move(question);
    i.held.red = destructive;
    return i;
}

// Row whose effect can reach into the rest of the game (story state, save, progress): red sub line in the list,
// red warning box in the inspector, and a destructive confirm dialog that repeats the risk. Wraps a finished row
// (after lab() or explain()), so the description keeps its own text behind the warning.
MenuRow risky(MenuRow i, std::string risk, std::string question = "") {
    i.held.reach = std::move(risk);
    if (!question.empty()) i.held.question = std::move(question);
    else if (i.held.question.empty()) i.held.question = "Run \"" + vhui::stripLab(i.caption) + "\" now? Back up the save first.";
    i.held.red = true;
    i.help = "WARNING - can change the rest of the game: " + i.held.reach + " " + i.help;
    return i;
}

std::string utf8Path(const std::filesystem::path& path) { return textcore::utf8Path(path); }

// Reads VINCO_Thumbs.tsv. A missing file is normal (no previews yet). Returns a status line.
std::string loadThumbIndex() {
    if (g_thumbDirectory.empty()) return "Thumbnail index: no directory";
    std::ifstream in(g_thumbDirectory / "VINCO_Thumbs.tsv", std::ios::binary);
    if (!in) {
        g_thumbIndex.Parse({});
        g_thumbPages.ReleaseAll();
        g_thumbPages.ForgetMissing();
        return "Thumbnail index: no VINCO_Thumbs.tsv - previews stay empty";
    }
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const auto report = g_thumbIndex.Parse(text);
    g_thumbPages.ReleaseAll();
    g_thumbPages.ForgetMissing();
    char line[200];
    snprintf(line, sizeof(line), "Thumbnail index: %zu entries on %zu pages, %zu rejected, %zu duplicate, %zu tile conflicts%s%s",
             report.entries, g_thumbIndex.PageCount(), report.rejected, report.duplicates, report.conflicts,
             report.problems.empty() ? "" : " - first: ", report.problems.empty() ? "" : report.problems.front().c_str());
    return line;
}

void scanDiscovery(bool force);
void refreshCatalogPages(int onlyPage = -1);
void importDictionaryProps();
void rebuildLibraryFilter(int page);
void rebuildAllLibraryFilters();
std::string displayName(const vhcatalog::ModelRecord& record);
void rebuildWeaponFilter();
void rebuildSearchFilter(int page);

enum {
    MAIN, PLAYER_P, WEAPONS_P, VEHICLE_P, TELEPORT_P, TIME_P, WEATHER_P, WORLD_P, MISC_P,
    VEHICLE_HANGAR_P, NPC_LIBRARY_P, PROP_LIBRARY_P, LOGGER_P, CASH_P, WEAPON_LIBRARY_P, SETTINGS_P,
    ANIMAL_LIBRARY_P, CANDIDATES_P, LABS_P, SIGNALS_P, WANTED_P, DRIVING_P, EXPLORER_P, STORY_P,
    VEHICLE_WORKSHOP_P, WEAPON_WORKSHOP_P, PEOPLE_P, SQUAD_P, CREDITS_P, THANKS_P, CLOTHING_LIBRARY_P,
    POSITIONS_P, LANDMARKS_P, PROP_EDITOR_P, SAVED_CARS_P, WEAPON_GIVE_P, KEYS_P, ABOUT_P, MODS_P, LUA_P,
    WEAPON_CUSTOM_P, ITEMS_P,
    ME_VITALS_P, ME_MOVES_P, ME_WANTED_P, ME_LOOK_P, ME_VIEW_P, INV_WEAPONS_P, INV_WORKSHOP_P, INV_ITEMS_P,
    VEH_THIS_P, VEH_HANDLING_P, VEH_GARAGE_P, VEH_WORKSHOP_P, GO_TO_P, PLACES_P, NEARBY_P, CROWD_P, GUARDS_P,
    TIME_WEATHER_P, CITY_P, BUILD_P, STORY_TAB_P, MODS_BUILTIN_P, RES_DISCOVERY_P, RES_LIBRARIES_P, RES_EXPLORER_P,
    RES_SIGNALS_P, RES_GAPS_P, SET_MENU_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P, CHANGELOG_P,
    DIAG_P, TEST_P, MODS_LIBRARY_P, RELEASE_TEST_P, RADIO_P, SAVES_P, REPORTS_P, BUILDER_P, CRASH_FIND_P, SET_DESIGNS_P
};  // SET_DESIGNS_P: SETTINGS > Designs (menu/designs_page.inc)  // CRASH_FIND_P: SETTINGS > About > Which mod crashes the game? (menu/crash_search.inc)  // BUILDER_P: SETTINGS > System > Save builder (menu/save_builder.inc)  // REPORTS_P: SETTINGS > System > Test reports (menu/test_reports_page.inc)  // SAVES_P: SETTINGS > System > Saves (menu/save_pages.inc)  // RADIO_P (2026-12-24): VEHICLE > This vehicle > Your own radio (menu/radio.inc)  // TEST_P (2026-12-20): SETTINGS > About > Test list (menu/tester_tools.inc)  // DIAG_P (0.9.0): SETTINGS > About > Diagnostic centre and rollback (platform_pages.inc)  // WEAPON_CUSTOM_P, ITEMS_P: round 41 (2026-12-18)
// Menu redesign (2026-12-19): ME_VITALS_P .. CHANGELOG_P are the tabs of the new structure (menu/redesign_layout.inc).
// Their rows point at the rows of the 17 storage pages (PLAYER_P, DRIVING_P, ...), which are no longer shown.
constexpr size_t kPageCount = 84;  // release-test: 82 without RELEASE_TEST_P (menu/release_test.h)  // MODS_LIBRARY_P (2026-12-22): MODS > Library (menu/mod_library.inc)
constexpr int kFirstViewPage = ME_VITALS_P;
// In menu/platform_pages.inc, included at the end of this file.
std::atomic<bool> g_textEdit{false};   // a row is taking a typed name (onKey -> textEditKey)
unsigned g_textEditBegun = 0;          // counts them
bool textEditKey(DWORD vk, BYTE scanCode);
void buildPlatformPages();
void tickPlatform();
void luaQueueKey(DWORD vk);
void luaForgetKeys();
std::atomic<bool> g_luaKeyAsk{false};  // a KEY row of a mod panel waits for its key (onKey -> tickLuaKeyCapture)
std::atomic<int> g_luaKeyGot{0};
std::atomic<int> g_keyCaptureFor{-1}, g_keyCaptureGot{-1};  // Menu Keys page: the next key pressed

// Hub navigation: groups (click, PageUp/PageDown) own pages (click, NUM 7/9).
// Each group reopens on the page last used in it. Every page belongs to exactly one group.
// Sorted by topic: everything about the character (incl. wanted level and money) is PLAYER,
// everything about the current vehicle is GARAGE, places/time/weather are WORLD, model
// libraries and the scanner are DISCOVERY, and SYSTEM only holds display, settings and tools.
// Menu redesign (2026-12-19, approved draft 2): 10 groups with 35 tabs. PLAY (HOME .. WORLD), EXTEND (MODS),
// BACKSTAGE (RESEARCH, SETTINGS). Every other page is a sub-page of one tab (rdParentTab) or a storage page whose
// rows the tabs show (rdStorageTab).
vhhub::Groups g_groups{
    {"HOME", "ME", "INVENTORY", "VEHICLE", "TRAVEL", "PEOPLE", "WORLD", "MODS", "RESEARCH", "SETTINGS"},
    {{MAIN},
     {ME_VITALS_P, ME_MOVES_P, ME_WANTED_P, ME_LOOK_P, ME_VIEW_P},
     {INV_WEAPONS_P, INV_WORKSHOP_P, INV_ITEMS_P},
     {VEH_THIS_P, VEH_HANDLING_P, VEH_GARAGE_P, VEHICLE_HANGAR_P, VEH_WORKSHOP_P},
     {GO_TO_P, PLACES_P},
     {NEARBY_P, CROWD_P, GUARDS_P, NPC_LIBRARY_P},
     {TIME_WEATHER_P, CITY_P, BUILD_P, STORY_TAB_P},
     {MODS_BUILTIN_P, MODS_P},  // SETTINGS > Menu > Mod library on New: the library's own tab instead (vhmodlib::applyTabs)
     {RES_DISCOVERY_P, RES_LIBRARIES_P, RES_EXPLORER_P, RES_SIGNALS_P, RES_GAPS_P},
     {SET_MENU_P, SET_DESIGNS_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}},  // and the release test tab while Labs is on (vhrt::showTab)
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
// Sidebar captions above the first group of each part.
const char* const kGroupCaptions[] = {"Play", "", "", "", "", "", "", "Extend", "Backstage", ""};
const char* rdTabName(int page);
const char* rdTabSubtitle(int page);
int rdNavTab(int page);
// Menu redesign (menu/redesign_view.inc, included before draw()).
void buildRedesignPages();
int rdParentTab(int page);
int rdStorageTab(int page);
bool rdIsStorage(int page);
void rdActivate(int page, int index, int direction, bool confirmed);
void rdNoteUse(int page, int index);
void rdRebuildHome();
namespace vhrt { void tick(); void shutdown(); void buildPage(); bool running(); void closedInTheMiddle(); }  // release-test (menu/release_test.inc), or the mod tests (menu/lua_tests.inc)
bool rdUsesView(int page);
void rdListInput(int page);
void rdPartClick(int arg, float clickX, float boxX, float boxW);
void rdChipClick(int arg);
void rdLiveClick(int arg);
void rdPinToggle(int page, int index);
void rdRightClick();
void rdSearch(const std::string& query);
void rdDrawPage(int page);
void rdCheckLayout();
void rdGarageClick(int kind, int arg);
void rdDrawDesignBand();  // designs_page.inc
void rdDesignClick(int arg);
void rdDrawDesignSample(const MenuRow& leaf, float x, float y, float w, float h);
const MenuRow* rdLeaf(const MenuRow& it);
extern std::vector<std::string> g_searchPaths;
int textEditPage();              // platform_pages.inc: page of the row taking a typed name (-1: none)
size_t savedCarCount();          // platform_pages.inc: VINCO_Cars.txt, for the garage cards
std::string savedCarName(size_t i);
uint64_t savedCarModel(size_t i);
vinco::carpics::Owner savedCarOwner(size_t i);
size_t savedCarParts(size_t i);
void spawnSavedCar(size_t i);
struct LuaOpenMod { bool any = false, builtIn = false, on = false; std::string name, version; };
LuaOpenMod luaOpenMod();         // platform_pages.inc: the mod whose panel (LUA_P) is open
void rebuildBuiltinModsPage();   // platform_pages.inc: MODS > Built-in from the Lua host's mods
namespace vstudio { bool searchKey(DWORD vk, BYTE scanCode); }  // vehicle_studio.inc: "Find a part" (in onKey)
namespace vhmodlib {  // menu/mod_library.inc: MODS > Library (2026-12-22)
int g_mode = 0;       // SETTINGS > Menu > Mod library: 0 new (the library), 1 classic (Built-in and Lua scripts as tabs)
bool shown(int page);
void buildPage();
void everyFrame(int page);
void drawLibrary();
bool shelfOn();                                   // the mod manager (mod_shelf.h), or the page as it was
void drawShelfFrame(const std::string& closeKey);  // its frame
void libraryInput();
void libraryClick(int arg, float x, float y);
bool stepBack();
bool orderKey(DWORD vk, bool again);
bool searchKey(DWORD vk, BYTE scanCode);
void startSearch();
std::vector<std::pair<std::string, std::string>> footerHints();
std::string pathNow(std::string text);  // "MODS > Built-in" in a text, as the menu shows the mods now
}  // namespace vhmodlib
namespace istudio { bool searchKey(DWORD vk, BYTE scanCode); }  // inspect_studio.inc: the inspector's search field (in onKey)
std::string textEditShown();     // that row as shown ("Name: ..._")
bool takesName(const std::string& caption) { return !caption.empty() && caption == textEditShown(); }  // of the row a name is typed into

const char* pageTabLabel(int page) {
    switch (page) {
        case MAIN: return "Now";
        case PLAYER_P: return "Player & Vitals";
        case WANTED_P: return "Wanted & Police";
        case CASH_P: return "Cash & Banking";
        case WEAPONS_P: return "Weapons & Loadouts";
        case WEAPON_LIBRARY_P: return "Weapon Library";
        case VEHICLE_P: return "Vehicle Condition";
        case DRIVING_P: return "Driving";
        case VEHICLE_WORKSHOP_P: return "Vehicle Workshop";
        case PEOPLE_P: return "People Nearby";
        case SQUAD_P: return "Bodyguards";
        case CLOTHING_LIBRARY_P: return "Clothing Library";
        case POSITIONS_P: return "Saved Positions";
        case LANDMARKS_P: return "Landmarks";
        case PROP_EDITOR_P: return "Prop Editor";
        case SAVED_CARS_P: return "Saved Cars";
        case WEAPON_GIVE_P: return "Give Weapon";
        case KEYS_P: return "Menu Keys";
        case ABOUT_P: return "About";
        case DIAG_P: return "Diagnostic centre";
        case TEST_P: return "Test list";
        case RADIO_P: return "Your own radio";
        case SAVES_P: return "Saves";
        case REPORTS_P: return "Test reports";
        case BUILDER_P: return "Save builder";
        case CRASH_FIND_P: return "Which mod crashes the game?";
        case MODS_P: return "Lua scripts";
        case LUA_P: return "Mod Page";
        case WEAPON_WORKSHOP_P: return "Weapon Workshop";
        case WEAPON_CUSTOM_P: return "Customize Weapon";
        case ITEMS_P: return "Give Items";
        case VEHICLE_HANGAR_P: return "Hangar";
        case NPC_LIBRARY_P: return "Spawn";
        case ANIMAL_LIBRARY_P: return "Animals";
        case PROP_LIBRARY_P: return "Props";
        case CANDIDATES_P: return "Candidates";
        case LOGGER_P: return "Logger";
        case TELEPORT_P: return "Teleport & Places";
        case TIME_P: return "Time";
        case WEATHER_P: return "Weather";
        case WORLD_P: return "World & Traffic";
        case STORY_P: return "Story";
        case MISC_P: return "Display";
        case SETTINGS_P: return "Settings";
        case LABS_P: return "Labs";
        case SIGNALS_P: return "Signal Recorder";
        case EXPLORER_P: return "Explorer";
        case CREDITS_P: return "Credits & Legal";
        case THANKS_P: return "Special Thanks";
        default: return rdTabName(page);
    }
}

const char* pageSubtitle(int page) {
    switch (page) {
        case MAIN: return "What is on now, your pinned rows and what you used last.";
        case PLAYER_P: return "Health, movement, player state and defensive options.";
        case WANTED_P: return "Wanted level, police response and bystander behavior.";
        case CASH_P: return "Wallet and account read-outs, plus guarded banking actions.";
        case WEAPONS_P: return "Weapon damage, ammunition and weapon sets.";
        case WEAPON_LIBRARY_P: return "Weapon catalogue with categories, inspection and equip.";
        case VEHICLE_P: return "Repair, protect and inspect the vehicle you are using.";
        case DRIVING_P: return "Driving assists, vehicle controls, tuning and radio.";
        case VEHICLE_WORKSHOP_P: return "Fit any mod part to the vehicle you sit in: paint, rims, body parts, nitrous.";
        case PEOPLE_P: return "Pick a person near you and command them; crowd actions like riot and hands up.";
        case SQUAD_P: return "Recruit people near you as armed bodyguards that follow and fight for you.";
        case CLOTHING_LIBRARY_P: return "Clothing catalogue by category: glasses, tops, shoes, jewellery and more.";
        case POSITIONS_P: return "As many saved positions as you like, each with a name you type.";
        case LANDMARKS_P: return "Sights, stadiums, airfields, public buildings and the story's mission starts, A to Z.";
        case PROP_EDITOR_P: return "Move, turn and delete spawned props; save and load prop sets.";
        case SAVED_CARS_P: return "Save the car you sit in with every part; spawn it again exactly so.";
        case WEAPON_GIVE_P: return "117 weapons given the game's own way, one, a group or all.";
        case KEYS_P: return "A second key for every menu key: no numpad needed.";
        case SAVES_P: return "What stays in your save, the copies of it, and the mods' data that goes with it.";
        case BUILDER_P: return "Puts money, weapons, clothes and more into the save you are playing. You save it yourself.";
        case REPORTS_P: return "Whether the menu tells us about a fault, what is in such a report, and what was sent.";
        case CRASH_FIND_P: return "Switches half of our mods off, step by step, until the one is left that makes the game crash.";
        case RADIO_P: return "Songs from a folder of yours, or the program that plays on this PC.";
        case ABOUT_P: return "Versions, game build, layer and log path; copy them for a bug report.";
        case MODS_P: return "Lua mods from mods\\scripts: list, open, reload.";
        case LUA_P: return "The panel of this mod: its state, actions, settings and keys. Changes are saved at once.";
        case WEAPON_WORKSHOP_P: return "Attachments and finishes for the weapon in your hand, also from other weapons.";
        case WEAPON_CUSTOM_P: return "Parts, finishes and camos of the gun in your hands, booked the game's own way.";
        case ITEMS_P: return "Any item a story character keeps: cards, treasures, magazines, food, tools.";
        case VEHICLE_HANGAR_P: return "Every vehicle model by category, with pictures, search and spawning.";
        case NPC_LIBRARY_P:
        case ANIMAL_LIBRARY_P: return "People and animals by category, with pictures. The player is never one of them.";
        case PROP_LIBRARY_P: return "Props by category, with pictures: spawn them and move them in the prop editor.";
        case CANDIDATES_P: return "Discovery Centre: review candidates before they enter a library.";
        case LOGGER_P: return "Scanner switches, intervals and the diagnostics of the last scan.";
        case TELEPORT_P: return "Waypoint, saved places and preset locations.";
        case TIME_P: return "Clock, time of day and time scale.";
        case WEATHER_P: return "Weather type, transitions, rain and wind.";
        case WORLD_P: return "Traffic, police presence, trains, boats and the map.";
        case STORY_P: return "Relationship and criminal status read-outs, one-time setters.";
        case MISC_P: return "On-screen read-outs and display options.";
        case SETTINGS_P: return "Library spawning, spawned entities, dictionaries and searches.";
        case LABS_P: return "Experimental master switch: every [Lab] row on the other pages.";
        case EXPLORER_P: return "Read-only look into game tables and entity pools.";
        case SIGNALS_P: return "Record native calls, scans and menu events into a log.";
        case THANKS_P: return "A thank-you to everyone who made this possible.";
        case CREDITS_P: return "Who showed VINC\xC3\x98 the way, its licence, libraries and data of others, rights of Rockstar Games.";
        default: return rdTabSubtitle(page);
    }
}
int g_homeFocus = 0;  // focused tile on the Home grid
// Game weather list (RESEARCH > Explorer), read from the game's own table.
std::vector<Hash> g_gameWeathers;
int g_gameWeatherIndex = 0;
void applyGameWeather();
std::string loadNameGuesses();

// Discovery settings (all changed only from the menu; read on the script fiber).
int g_layoutIndex = 0;            // nearby buffer layout: 0 = H2/S2 (0.3.4), 1 = H1/S2; never switched automatically
bool g_rawDiagnostics = false;    // raw buffer cells in the Logger page and the Discovery log (VINCO/logs)
bool g_propSweep = true;          // prop sweep: rays around the player find props without aiming (2026-12-14)
int g_propSweepTurn = 0;          // rotates the fan a little each scan so the gaps between rays get covered
bool g_separateAnimals = true;    // IS_PED_HUMAN splits animals from NPCs (corroborated native only)
bool g_readTraits = true;         // entity traits once per model and session (IS_PED_MALE, seat count; corroborated)
int g_maxDistanceIndex = 2;
const float kMaxDistances[] = {50.f, 100.f, 250.f, 500.f};
const char* kMaxDistanceNames[] = {"50 m", "100 m", "250 m", "500 m"};
int g_repeatedIndex = 1, g_validatedIndex = 1;
const uint32_t kRepeatedPasses[] = {2, 3, 4, 5};
const char* kRepeatedNames[] = {"2 passes", "3 passes", "4 passes", "5 passes"};
const uint32_t kValidatedPasses[] = {3, 5, 8, 12};
const char* kValidatedNames[] = {"3 passes", "5 passes", "8 passes", "12 passes"};
int g_distinctIndex = 0;
const uint32_t kDistinctEntities[] = {1, 2, 3};
const char* kDistinctNames[] = {"1 individual", "2 individuals", "3 individuals"};
void applyCandidateThresholds();
void runLayoutProbe();
void refreshCandidateView(bool force);
int refreshCandidateNames();
void acceptVisibleValidated();

// Experimental rows ([Lab]) live on their topic pages; this master switch (System > Labs) unlocks
// them. OFF at every start; turning it OFF locks them again and puts back what they changed.
void setLabsEnabled(bool on) {
    if (!on) {
        labsRestoreVehicle(kLabsStrong | kLabsExplode | kLabsLockon);
        if (g_labs.nightVision) labsSetNightVision(false);
        moreRestoreAll();  // player proofs left Labs 2026-12-19: they stay
        vhgs::labsOff();   // field of view and density getters
        const bool fuel = g_labs.fuel, nitro = g_labs.nitro, armour = g_labs.armour, proofs = g_labs.proofs;  // confirmed rows, not Lab any more: they stay
        g_labs = LabsState{};
        g_labs.fuel = fuel;
        g_labs.nitro = nitro;
        g_labs.armour = armour;
        g_labs.proofs = proofs;
    }
    size_t rows = 0;
    for (MenuSheet& page : g_book.sheets)
        for (MenuRow& item : page.rows)
            if (item.held.lab) { item.held.locked = !on; ++rows; }
    notify(std::string(on ? "Labs: experimental features ON - " : "Labs: experimental features OFF - ") +
           std::to_string(rows) + (on ? " [Lab] rows unlocked (not verified in game)" : " [Lab] rows locked, settings put back"));
}

void buildLabsPage() {
    g_book.sheets[LABS_P] = {"Labs", {
        onOff("Experimental features", &g_labsEnabled, [](bool on) { setLabsEnabled(on); }).explain(
                  "Master switch, OFF at every start. It unlocks the rows marked [Lab] on the topic pages. While OFF no [Lab] "
                  "native is called. Turning it OFF puts back what they changed: vehicle flags and proofs, night vision, weapon "
                  "damage, police and vehicle Lab rows. What a [Lab] native does is known from its name or from the values it is "
                  "called with elsewhere; none is verified in game yet."),
        outOfReach("Research: friendly factions, damage proofs, police dispatch").explain(
                  "Not built: it would take relationship groups and damage multipliers, set through game functions and natives "
                  "whose argument values are not all known; SET_ENTITY_PROOFS takes a flag word whose bits are unknown. Not "
                  "guessed."),
        outOfReach("Research: unlimited focus (now Player > Infinite focus [Lab])").explain(
                  "Not built: the special-ability natives (VI_*SPECIAL_ABILITY*) are only inferred; 'Focus meter: read' "
                  "(Player) logs the slots first. Built since: freecam (Display), bodyguards (People), tuning (Garage > "
                  "Vehicle Workshop)."),
        outOfReach("Blocked: cutscene skip, clothing, bank balance").explain(
                  "Cutscene skip: no native in build 1794606036 - the game's anim-scene manager would have to be changed "
                  "directly; not built. Clothing and the bank had no known interface when this row was written; both are built "
                  "since through the game's own routines (ME > Look > Wardrobe, INVENTORY > Items & money > Bank). The research "
                  "database in the wiki keeps the state of every topic."),
    }};
}

void setSignalsEnabled(bool on) {
    if (!g_signals) {
        g_signalsEnabled = false;
        return notify("Signal recorder unavailable (no catalogue folder)");
    }
    g_signals->SetSources(sigSourceMask());
    if (on) sigSkipOldTraceLines();
    else sigStopOurTrace("recording OFF");
    g_signals->SetEnabled(on);
    notify(on ? "Signals: recording ON -> VINCO/logs folder" : "Signals: recording OFF - log flushed");
}

std::string sigCurrentPattern() {
    if (g_sigPresetIndex > 0) return kSigPresets[std::clamp(g_sigPresetIndex, 1, 4)];
    std::lock_guard<std::mutex> lock(g_sigPatternLock);
    return g_sigPattern;
}

// Round 11: tracing needed three switches in the right order (Recording, native tracer source, target); a press on
// "Start" now switches the first two on itself and says so.
void sigEnsureNativeRecording() {
    if (!g_sigNatives) {
        g_sigNatives = true;
        if (g_signals) g_signals->SetSources(sigSourceMask());
    }
    if (!g_signalsEnabled) {
        g_signalsEnabled = true;
        setSignalsEnabled(true);
    }
}

void sigStartTrace() {
    sigEnsureNativeRecording();
    if (!g_signalsEnabled) return;  // recorder unavailable (setSignalsEnabled told why)
    const std::string pattern = sigCurrentPattern();
    if (pattern.empty()) return notify("Signals: the custom pattern is empty - pick a 'Trace target' or type a pattern");
    char b[256] = {};
    vhTraceNatives(pattern.c_str(), b, sizeof(b));
    logLine((std::string("VINCO: native trace ") + pattern + ": " + b).c_str());
    g_sigTraceOurs = vhTraceActive() != 0;
    g_signals->Record(vhsignals::kNatives, "trace " + pattern + ": " + b);
    notify(std::string("Trace: ") + b);
}

void sigStartCount() {
    sigEnsureNativeRecording();
    if (!g_signalsEnabled) return;
    char b[256] = {};
    vhTraceCount(kSigCountSeconds[std::clamp(g_sigCountIndex, 0, 3)], b, sizeof(b));
    g_sigTraceOurs = vhTraceActive() != 0;
    g_signals->Record(vhsignals::kNatives, std::string("count: ") + b);
    notify(std::string("Count: ") + b);
}

// Interior entity sets (2026-12-08). The table (menu/interior_sets_data.h, made by tools/gen_interior_sets.py; its
// head and NOTICE.md say from what): name hash of the interior -> hashes of its entity sets. The interior is identified by GET_INTERIOR_LOCATION_AND_NAMEHASH 0xC3D4FD797BAE1782 (int, Any*, Any*;
// read in the game's code: it writes a Vec3V to the first pointer - our 16-byte Vector3 - and the uint32 m_nameHash to
// the second - an 8-byte cell here). Switching: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) and
// DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE) with the values the game's scripts pass (p2 0 in all 312 calls, p3 1
// in 308; bImmediate 1 in 368 of 372), state read with IS_INTERIOR_ENTITY_SET_ACTIVE. No
// REFRESH_INTERIOR is known in this build, so a change may only show after the interior reloads (leave and come back).
struct InteriorScan { int id = 0; int row = -1; };
InteriorScan g_intScan;
int g_intSetIndex = 0;

int interiorTableRow(uint32_t nameHash) {
    const auto* b = vhinterior::kInteriors;
    const auto* e = b + vhinterior::kInteriorCount;
    const auto* it = std::lower_bound(b, e, nameHash, [](const vhinterior::InteriorSetRow& r, uint32_t h) { return r.nameHash < h; });
    return (it != e && it->nameHash == nameHash) ? static_cast<int>(it - b) : -1;
}

MenuRow* pageRow(int page, const std::string& label) {
    for (MenuRow& i : g_book.sheets[page].rows)
        if (vhui::stripLab(i.caption) == label) return &i;
    return nullptr;
}

std::string interiorSetName(const vhinterior::EntitySetRow& set) {
    char b[24];
    snprintf(b, sizeof(b), "hash_%08X", set.hash);
    return set.name ? std::string(set.name) : std::string(b);
}

// Rebuilds the options of the "Interior set" row from the scanned interior (state read live).
void interiorSetOptions() {
    MenuRow* row = pageRow(TELEPORT_P, "Interior set");
    if (!row) return;
    row->oneOf.texts.clear();
    if (g_intScan.row < 0) {
        row->oneOf.texts.push_back("scan an interior first");
        g_intSetIndex = 0;
        return;
    }
    const auto& in = vhinterior::kInteriors[g_intScan.row];
    for (int k = 0; k < in.count; ++k) {
        const auto& set = vhinterior::kEntitySets[in.first + k];
        const bool on = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(g_intScan.id, static_cast<int>(set.hash));
        row->oneOf.texts.push_back(std::to_string(k + 1) + "/" + std::to_string(in.count) + "  " + interiorSetName(set) +
                               (on ? "  ON" : "  off"));
    }
    g_intSetIndex = row->oneOf.texts.empty() ? 0 : std::clamp(g_intSetIndex, 0, static_cast<int>(row->oneOf.texts.size()) - 1);
}

void interiorSetsScan() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    const int id = INTERIOR::GET_INTERIOR_FROM_ENTITY(p);
    if (id == 0 || !INTERIOR::IS_VALID_INTERIOR(id)) {
        g_intScan = {};
        interiorSetOptions();
        return notify("Interior sets: you are not inside an interior");
    }
    alignas(16) Vector3 pos;  // the native writes a whole 16-byte vector
    alignas(16) uint64_t nameHash = 0;
    INTERIOR::GET_INTERIOR_LOCATION_AND_NAMEHASH(id, reinterpret_cast<Any>(&pos), reinterpret_cast<Any>(&nameHash));
    const uint32_t h = static_cast<uint32_t>(nameHash);
    const int row = interiorTableRow(h);
    g_intScan = {id, row};
    g_intSetIndex = 0;
    interiorSetOptions();
    char b[220];
    if (row < 0) {
        snprintf(b, sizeof(b), "Interior id %d, name hash %08X at %.1f %.1f %.1f: no entity sets in the local list", id, h,
                 pos.x, pos.y, pos.z);
        return notify(b);
    }
    const auto& in = vhinterior::kInteriors[row];
    std::string line;
    int active = 0;
    for (int k = 0; k < in.count; ++k) {
        const auto& set = vhinterior::kEntitySets[in.first + k];
        const bool on = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(id, static_cast<int>(set.hash));
        active += on ? 1 : 0;
        line += " " + interiorSetName(set) + (on ? "=ON" : "=off");
    }
    snprintf(b, sizeof(b), "VINCO: interior %s (%s) id %d name hash %08X at %.1f %.1f %.1f, %d sets, %d active:", in.name,
             in.display[0] ? in.display : "-", id, h, pos.x, pos.y, pos.z, in.count, active);
    logLine((b + line).c_str());
    snprintf(b, sizeof(b), "Interior %s: %d entity sets, %d active (list in the VINCOHook log (VINCO/logs))", in.display[0] ? in.display : in.name,
             in.count, active);
    notify(b);
}

void interiorSetToggle() {
    if (g_intScan.row < 0) return notify("Interior sets: scan an interior with entity sets first");
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    const int now = INTERIOR::GET_INTERIOR_FROM_ENTITY(p);
    if (now != g_intScan.id || !INTERIOR::IS_VALID_INTERIOR(now)) {
        g_intScan = {};
        interiorSetOptions();
        return notify("Interior sets: you left the scanned interior - scan again");
    }
    const auto& in = vhinterior::kInteriors[g_intScan.row];
    const MenuRow* list = pageRow(TELEPORT_P, "Interior set");
    if (!list || static_cast<int>(list->oneOf.texts.size()) != in.count) {  // pages were rebuilt since the scan
        g_intScan = {};
        interiorSetOptions();
        return notify("Interior sets: the list was reset - scan again");
    }
    const int k = std::clamp(g_intSetIndex, 0, in.count - 1);
    const auto& set = vhinterior::kEntitySets[in.first + k];
    const int sh = static_cast<int>(set.hash);
    const bool before = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(now, sh);
    if (before) INTERIOR::DEACTIVATE_INTERIOR_ENTITY_SET(now, sh, TRUE);
    else INTERIOR::ACTIVATE_INTERIOR_ENTITY_SET(now, sh, 0, TRUE);
    const bool after = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(now, sh);
    char b[220];
    snprintf(b, sizeof(b), "VINCO: interior %s id %d set %s (%08X): %s -> %s via %s", in.name, now,
             interiorSetName(set).c_str(), set.hash, before ? "ON" : "off", after ? "ON" : "off",
             before ? "DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE)" : "ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE)");
    logLine(b);
    interiorSetOptions();
    notify(interiorSetName(set) + (after ? " is ON" : " is off") +
           (after == before ? " - unchanged (see the VINCOHook log (VINCO/logs))" : " - leave and re-enter if nothing changes"));
}

void buildSignalsPage() {
    auto sources = [](bool) {
        if (g_signals) g_signals->SetSources(sigSourceMask());
        if (g_sigNatives && g_signalsEnabled) sigSkipOldTraceLines();
    };
    g_book.sheets[SIGNALS_P] = {"Signal Recorder", {
        onOff("Recording", &g_signalsEnabled, [](bool on) { setSignalsEnabled(on); }).explain(
                  "Records the chosen sources into a Signals file in the VINCO/logs folder. Confirmed in game 2026-12-08 "
                  "(log: recording ON, the Signals files were written)."),
        onOff("Source: native tracer", &g_sigNatives, sources),
        onOff("Source: discovery scans", &g_sigDiscovery, sources),
        onOff("Source: entity events", &g_sigEntities, sources),
        onOff("Source: menu actions", &g_sigMenu, sources),
        onOff("Source: faults and rejects", &g_sigFaults, sources),
        oneOf("Trace target", &g_sigPresetIndex, textsOf(kSigPresets)),
        buttonFor("Type custom pattern", [] {
            std::lock_guard<std::mutex> lock(g_sigPatternLock);
            g_sigPatternBefore = g_sigPattern;
            g_sigPatternEdit = true;
            g_sigPresetIndex = 0;
        }),
        buttonFor("Start native trace", [] { sigStartTrace(); }),
        oneOf("Count duration", &g_sigCountIndex, textsOf(kSigCountNames)),
        buttonFor("Count every native", [] { sigStartCount(); }),
        buttonFor("Stop trace / count", [] {
            if (!vhTraceActive()) return notify("Nothing is traced");
            g_sigTraceOurs = false;
            const std::string r = sigTraceText(vhTraceStop);
            if (g_signals) g_signals->Record(vhsignals::kNatives, "stop: " + r);
            notify(r);
        }),
        buttonFor("Clear live view", [] { if (g_signals) g_signals->ClearHistory(); }),
        buttonFor("Write log now", [] {
            if (!g_signals) return;
            g_signals->Flush();
            notify("Signals: log flush requested");
        }),
    }};
    auto& items = g_book.sheets[SIGNALS_P].rows;
    items[0].help = "Master switch, OFF at every start. OFF: nothing is recorded, no native is hooked for the recorder, "
                           "nothing is written. ON: events go to the live view below and to VINCO/logs/VINCO_Signals_<date>_<time>.log, "
                           "one file per game start (written by a worker thread; past 32 MB it continues in a .1.log).";
    items[1].help = "Lines of VINCOHook's native tracer (the game's own calls to the traced natives, with arguments and "
                           "results; also written to VINCO/logs/VINCO_Trace_<date>_<time>.log). OFF by default: tracing hooks natives. Turning it OFF stops "
                           "a trace started here.";
    items[2].help = "One line per discovery scan pass: duration, decoded entities and verdicts. Needs the Discovery "
                           "Logger ON (no scans otherwise).";
    items[3].help = "Entity references entering/leaving the scan range between passes, new model keys, library spawns.";
    items[4].help = "Menu opened/closed, page changes and every activated option with its new state.";
    items[5].help = "Faults (SEH) of the nearby natives and scan results rejected by validation.";
    items[6].help = "What 'Start native trace' traces: a name prefix (PREFIX*), or the custom pattern: a NAME, a PREFIX* "
                           "or the 0x<id> of a native. At most 40 distinct calls per native are logged.";
    items[7].help = "Type the custom pattern (letters, digits, _ and *). ENTER keeps it, ESC restores the old one.";
    items[8].help = "Hooks the matching natives in VINCOHook's tracer. Calls by VINCOHook and plugins are not traced.";
    items[9].help = "How long 'Count every native' runs.";
    items[10].help = "Counts the game's calls to every native for the chosen time; the ranked list comes in as tracer "
                            "lines when it ends. Hooks every bound native while it runs.";
    items[11].help = "Stops any running trace or count.";
    items[12].help = "Empties the live view; the log file is not touched.";
    items[13].help = "Asks the worker to write pending events now (it also writes every 0.5 s).";
}

void build() {
    g_book.sheets.resize(kPageCount);
    // Every page in the order of the sidebar groups, named as the page itself (round 20: was out of date).
    g_book.sheets[MAIN] = {"Control Centre", {opensPage("Player & Vitals", PLAYER_P), opensPage("Wanted & Police", WANTED_P),
                                    opensPage("Cash & Banking", CASH_P), opensPage("Weapons & Loadouts", WEAPONS_P),
                                    opensPage("Weapon Library", WEAPON_LIBRARY_P), opensPage("Vehicle Condition", VEHICLE_P),
                                    opensPage("Driving", DRIVING_P), opensPage("Vehicle Hangar", VEHICLE_HANGAR_P),
                                    opensPage("Vehicle Workshop", VEHICLE_WORKSHOP_P), opensPage("Weapon Workshop", WEAPON_WORKSHOP_P),
                                    opensPage("Teleport & Places", TELEPORT_P), opensPage("Time", TIME_P), opensPage("Weather", WEATHER_P),
                                    opensPage("World & Traffic", WORLD_P), opensPage("Story & Relationships", STORY_P),
                                    opensPage("People Nearby", PEOPLE_P), opensPage("Bodyguards", SQUAD_P),
                                    opensPage("NPC Library", NPC_LIBRARY_P), opensPage("Animal Library", ANIMAL_LIBRARY_P),
                                    opensPage("Prop Library", PROP_LIBRARY_P), opensPage("Discovery Logger", LOGGER_P),
                                    opensPage("Display", MISC_P), opensPage("Settings", SETTINGS_P),
                                    opensPage("Credits & Legal", CREDITS_P), opensPage("Special Thanks", THANKS_P)}};
    g_book.sheets[PLAYER_P] = {"Player & Vitals", {
        headline("Health and protection"),
        keptRow("God mode"),
        buttonFor("Heal completely", [] {
            if (!me().valid()) return;
            makeWhole();
            notify("Healed");
        }).explain("Fills your health and the six other values the game keeps about your body, each up to its own maximum."),
        buttonFor("Put me right", [] { putMeRight(); }).explain(
            "For when something has left you stuck: takes off handcuffs, lets go of you when you are held in place, makes you visible, lets the police and "
            "everybody else see you and give you stars again, and lifts a dark screen of a mod. Rows of this menu that are ON stay on. Not in a mission. In testing."),
        onOff("Fast health regeneration", &g_fastRegen).explain(
            "Your health refills on its own: 1.5 s after the last hit, 4% of your maximum every 0.5 s (empty to full in "
            "about 13 s), never while dead. Works at once."),
        lab(buttonFor("Revive from downed", [] {
                if (me().valid()) _UNNAMED::_0x604D19A4CFF22B27(me());
                notify("Revive from downed requested");
            }),
            "0x604D19A4CFF22B27(player): the game revives only a 'downed' ped (death state 4) and clears the state."),
        lab(buttonFor("Revive player (only when dead)", [] { labsRevive(); }),
            "Only if IS_ENTITY_DEAD reports the player dead: RESURRECT_PED + REVIVE_INJURED_PED, then a normal heal. "
            "The game's own death/respawn script may still take over."),
        buttonFor("Fill body armour now", [] { armourStart(false); }).explain(
            "The game gives armour only while a vest is worn. Vest on: the armour is filled. No vest: the menu puts the "
            "black armour vest on you (first only on the body; if that gives no armour, through your wardrobe, where it "
            "then stays), waits for the game and fills it. Shows the armour as value / maximum; every step is in the log. Confirmed in game 2026-12-17."),
        onOff("Infinite body armour", &g_labs.armour, [](bool on) { armourAuto(on); }).explain(
            "Keeps the armour full, checked every 0.5 s. No vest on: one is put on first, as 'Fill body armour now' does. "
            "Confirmed in game 2026-12-17."),
        onOff("Zero damage (all 19 damage types)", &g_more.zeroDamage, [](bool on) { moreZeroDamageChanged(on); }).explain(
            "PED 0x3E81CFC1C0233E07(player, type, 0.0) for type 0..18, every 0.5 s, 1.0 when OFF. That is the damage factor of "
            "each type: 0.0 leaves nothing of a hit. Confirmed in game 2026-12-19 (VODKA)."),
        onOff("Full damage proofs", &g_labs.proofs, [](bool on) { proofsChanged(on); }).explain(
            "Reads the player's proof mask (GET_ENTITY_PROOFS), then SET_ENTITY_PROOFS(player, 0xFF, FALSE) every 0.5 s; OFF "
            "puts the saved mask back. All eight bits at once: what each single bit protects against is not known, so no single "
            "proofs are offered. Confirmed in game 2026-12-19 (VODKA)."),
        keptRow("No ragdoll"),
        keptRow("Unlimited stamina"),
        onOff("Infinite underwater breath", &g_infiniteBreath).explain(
            "Every 0.5 s: SET_PED_MAX_TIME_UNDERWATER(player, 99999) and 0x16CA1E254AE061BD(0, 100). OFF leaves the last values "
            "(the game resets them on its own). Confirmed in game 2026-12-11."),
        buttonFor("Clean player (blood, dirt, wet, sweat)", [] { labsCleanPlayer(); }).explain(
            "CLEAR_PED_BLOOD_DAMAGE, CLEAR_PED_ENV_DIRT, CLEAR_PED_WETNESS and SET_PED_SWEAT (0) on the player. "
            "Confirmed in game 2026-12-11."),
        headline("Movement and powers"),
        keptRow("Fast run"),
        oneOf("Run speed", &g_wish.you.swiftness, numbersAs("x%.2f", kRates))
            .explain("How many times faster you are with Fast run. At x4 and x5 streets are hard to steer through."),
        onOff("Run indoors (apartments)", &g_runIndoors, [](bool on) { if (!on) runIndoorsRelease(); }).explain(
            "Hold Shift and a direction (on a pad: A and the left stick) inside an interior to run. The walking "
            "limit is lifted every frame and you are told to go no slower than a sprint; if the game still makes you walk "
            "after 0.6 s, you are pushed to running speed. "
            "Lifting the limit alone was not enough. The log says which of the two it was. Confirmed in game 2026-12-17."),
        keptRow("Super jump"),
        buttonFor("Catapult into the air", [] { fling(me(), 0.f, kCatapultUp); })
            .explain("Throws you straight up at 24 m/s, about 30 metres high. You come down just as fast, so think of God mode."),
        buttonFor("Shockwave now", [] { shockwaveNow(); }).explain(
            "Everyone and every car within the radius is thrown out and up, harder the closer it is: a person is knocked "
            "out first (TASK_KNOCKED_OUT), then gets its speed (SET_ENTITY_VELOCITY); a car is made dynamic and woken. "
            "Never you, your car, the other story character, players, bodyguards or animals. Confirmed in game 2026-12-11."),
        onOff("Stomp on landing", &g_stompLanding).explain(
            "After 0.6 s or more in the air (Super jump, a fall), the landing sends a shockwave. Confirmed in game 2026-12-16."),
        oneOf("Shockwave radius", &g_shockRadius, numbersAs("%.0f m", kShockRadii)).explain(
            "For Shockwave now and Stomp on landing. From 35 m on, the people and cars around others are looked up too, "
            "because the game's own list only holds what is close to you."),
        oneOf("Shockwave strength", &g_shockStrength, numbersAs("x%.1f", kShockStrengths)).explain(
            "How fast everyone and everything is thrown."),
        onOff("Silent footsteps", &g_more.silentSteps, [](bool on) { if (!on) PED::SET_PED_CONFIG_FLAG(me(), 61, TRUE); }).explain(
            "SET_PED_CONFIG_FLAG(player, 61, FALSE), TRUE when OFF. Confirmed in game 2026-12-21."),
        keptRow("Invisible"),
        keptRow("Hold your position"),
        headline("Characters"),
        buttonFor("Fetch the other character", [] { bringOtherCharacter(); })
            .explain("Puts the other character of the story 2.5 metres in front of you."),
        risky(buttonFor("Become the person you aim at", [] { becomeAimed(); }).explain(
            "HOW TO USE: aim at the person (right mouse button), then open the menu with F4 and pick this row - you do "
            "not need to keep aiming: the menu remembers the last person you aimed at for 30 s. "
            "A ped of the aimed person's model is created next to you and control moves to it. It is permanent: it lasts "
            "until 'Back to my character' or until you load a save (it is never saved). With 'Return on arrest or death' "
            "ON you are put back after an arrest or a death. Your story character is kept hidden 25 m below you. The menu "
            "remembers the last person you aimed at for 30 s, so aim, open the menu and pick this row - no need to keep "
            "aiming. The phone crashed the game while borrowed (2026-12-11): 'Block the phone while borrowed' below keeps "
            "the phone key from the game."),
            "Missions, the save and the phone expect Jason or Lucia: never open the phone, go back before you save or "
            "start a mission.",
            "Play as the aimed person's model now? Go back before you save."),
        risky(lab(buttonFor("Hulk form (Kyle's monster)", [] { becomeModel(kKyleMonsterKey, "hulk form"); }),
            "The big body of a story mission. He moves with his own move set; pair it with Super jump, Stomp on landing "
            "and Shockwave below. Works in game 2026-12-11; undo with the row below."),
            "Missions, the save and the phone expect Jason or Lucia: go back before you save or start a mission.",
            "Turn into Kyle's monster now? Go back before you save."),
        buttonFor("Hulk form: undo", [] { backToStoryCharacter(false); }).explain(
            "Back to Jason or Lucia - the same as 'Back to my character' below: control moves back, the monster ped is "
            "deleted."),
        onOff("Block the phone while borrowed", &g_phoneGuard).explain(
            "While you play a borrowed ped (Become the person, Hulk form, Character replacer) the keys bound to the "
            "pad's d-pad up (DpadUp in VODKA's bindings.ini, default Up; on Larp in controls.ini, default Up and 1) and a "
            "real pad's d-pad up are kept from "
            "the game every frame, so the phone cannot open - the game crashed with a null read in its own code when "
            "the phone opened on a borrowed ped (crashes.log 2026-12-11 19:27). Assumes the phone is on d-pad up "
            "(as in the Standard scheme); the blocked keys are in the VINCOHook log."),
        onOff("Return on arrest or death", &g_bodyAutoReturn).explain(
            "For 'Become the person you aim at': ON (default) puts you back into Jason or Lucia 2 s after an arrest "
            "(TASK IS_PED_BEING_ARRESTED 0xBA0129776F5F60C5, corroborated) or 2.5 s after the borrowed ped died. OFF keeps "
            "the borrowed body through both - the game's own busted/wasted handling then runs on a ped that is not "
            "Jason or Lucia, which is the same untested ground as the phone."),
        lab(onOff("Use the game's own switch flags", &g_bodyGameFlags),
            "Test (2026-12-13): body changes call CHANGE_PLAYER_PED with (FALSE, TRUE, FALSE), the values the game's own "
            "lead switch passes. OFF keeps ours, (TRUE, FALSE, "
            "FALSE). The last flags decide how the game treats the ped you leave; the phone crash on a borrowed ped "
            "may behave differently - report what you see."),
        buttonFor("Back to my character", [] { backToStoryCharacter(false); }).explain(
            "Control moves back to your story character (shown again where you stand), the borrowed ped is deleted. "
            "Labs OFF and Reset all values do this too. With a Character replacer below set, the replacement comes "
            "back after 5 s - set it to Off first."),
        risky(lab(oneOf("Character replacer: Jason", &g_replaceWith[0], replaceNames()),
            "Plays Jason as the chosen person, kept permanently: there is no native that swaps a story character's "
            "model, so the body change above is used and re-applied whenever you are Jason again (after a save load, "
            "cutscene, arrest or death) and 5 s of calm play pass (on foot, alive, no loading screen, fade or switch). "
            "'Last borrowed body' = the person you last took over with 'Become the person you aim at' (this session). "
            "Spawn keys from the model names (MurmurHash3, same rule as the Hulk form key). Off ends it; 'Back to my "
            "character' alone does not. Works in game 2026-12-11 (Jason as Mandy), but not tested enough yet: it stays a "
            "Lab row."),
            "Same limits as Become the person: never open the phone (crash 2026-12-11), missions and the save expect "
            "Jason or Lucia.",
            "Replace Jason permanently? Keep 'Block the phone while borrowed' ON."),
        risky(lab(oneOf("Character replacer: Lucia", &g_replaceWith[1], replaceNames()),
            "As the Jason row, for Lucia - for example Lucia as Mandy. Works in game 2026-12-11 (Jason as Mandy), but "
            "not tested enough yet: it stays a Lab row."),
            "Same limits as Become the person: never open the phone (crash 2026-12-11), missions and the save expect "
            "Jason or Lucia.",
            "Replace Lucia permanently? Keep 'Block the phone while borrowed' ON."),
        lab(oneOf("Character height", &vhheight::g_pick, vhheight::names(), vhheight::picked),
            "Makes the character you play smaller or taller, 80 to 130 % of their own height. No native does this: the row "
            "calls the function the game's own animations use for it (only for game build 1794606036, its code is checked "
            "first). It is given again after a load or a switch, and left alone while you drive. The log names the height "
            "in metres before and after. In testing: what it looks like is not seen yet; clothes, doors and seats are made "
            "for the normal height."),
        headline("Other people's bodies"),
        lab(oneOf("Other person: who", &vhother::g_who, {"The person you aim at", "Selected on People", "My bodyguards"}),
            "Whom 'Change them now' is for. The person you aim at: also up to 30 seconds after you aimed, so you can open the "
            "menu first."),
        lab(oneOf("Other person: height", &vhother::g_height, vhother::heights()),
            "90 to 130 % of their own height, through the same function as your own height."),
        lab(oneOf("Other person: fat", &vhother::g_fat, textsOf(kBodySteps)),
            "The fat controls of their whole body. Some people's models have none: the message says so."),
        lab(oneOf("Other person: muscle", &vhother::g_muscle, textsOf(kBodySteps)),
            "The muscle controls of their whole body. Some people's models have none: the message says so."),
        lab(buttonFor("Other person: change them now", [] { vhother::change(); }),
            "Gives them the three values above. Up to eight people at a time; it holds until they are gone, you give it back or "
            "Labs goes off. Nothing is saved. In testing: what it looks like is not seen yet."),
        lab(buttonFor("Other people: back to their own", [] { vhother::allBack(true); }),
            "Everybody you changed gets their own height and body again."),
        onOff("Infinite focus", &g_infiniteFocus).explain(
            "Every 0.5 s: _SET_PLAYER_SPECIAL_ABILITY_METER 0x74C5D2DAF356C98E(player, slot, 1.0) - full meter. Which slot is "
            "the focus meter is not known yet, so pick it below. Every 10 s the slot is read back "
            "(VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT) into the VINCOHook log. Confirmed in game 2026-12-11 with slot 0."),
        oneOf("Focus slot", &g_focusSlot, {"0", "1", "2", "3"}).explain(
            "Ability slot for Infinite focus (0 is the usual main slot). 'Focus meter: read' logs all four."),
        lab(buttonFor("Focus meter: read", [] { focusReadMeter(); }),
            "Read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(player, slot) for slots 0..3 plus IS_SPECIAL_ABILITY_ENABLED/"
            "ACTIVE; all values to the VINCOHook log (VINCO/logs). Nothing is changed. Names are inferred, so this only finds out which "
            "slot is the focus meter."),
        headline("Emotes"),
        oneOf("Emote", &g_emoteIndex, emoteNames()).explain(
            "Scenario to play in place (names from the game's scenario list; the hash is joaat of the name)."),
        buttonFor("Play emote", [] { emotePlay(); }).explain(
            "TASK_START_SCENARIO_IN_PLACE_HASH(player, scenario, 0, TRUE, 0, -1.0, FALSE) - the values the game's own "
            "scripts pass. On foot only. After 1.5 s IS_PED_USING_SCENARIO_HASH is read back and logged; some scenarios "
            "need a prop or spot and may not start everywhere. Confirmed in game 2026-12-11."),
        buttonFor("Stop emote", [] { emoteStop(); }).explain(
            "CLEAR_PED_TASKS(player, TRUE, FALSE), as the game's scripts call it (also clears other player tasks)."),
        lab(oneOf("Dance style", &g_danceStyle, std::vector<std::string>(std::begin(kDanceStyles), std::end(kDanceStyles))),
            "The game's own dances. Awkward is there for Jason only, Tipsy and Latin with a drink for Lucia only."),
        lab(oneOf("Dance strength", &g_danceStrength, {"Low", "Medium", "High", "Full"}),
            "Not every style has all four: then the nearest one is taken."),
        lab(buttonFor("Dance", [] { dancePlay(); }),
            "TASK_START_SCENARIO_IN_PLACE_HASH(player, scenario, 0, TRUE, 0, -1.0, FALSE), as Play emote does. On foot only. Stop emote or a "
            "move key ends it, and so do damage, the police, a car and a mission. Whether one sees each of them has not been proven yet."),
        headline("Body shape"),
        buttonFor("Body shape: check", [] { notify(bodyShapeState()); }).explain(
            "Says whether the body rows work here: game build 1.0.2.1 (the first bytes of three game routines are "
            "compared before anything is called), Jason or Lucia played."),
        oneOf("Body fat", &g_bodyFat, textsOf(kBodySteps)).explain(
            "Every fat control of the body at once, on top of the character's own value (read once). Written again every "
            "frame, because the game resets them; a control the game's animation keeps setting back is left to it. "
            "Confirmed in game 2026-12-17."),
        oneOf("Body muscle", &g_bodyMuscle, textsOf(kBodySteps)).explain("Every muscle control of the body at once. Confirmed in game 2026-12-17."),
        oneOf("Shape: Chest", &g_bodyGroup[0], textsOf(kBodySteps)).explain(
            "Everything of the chest: how much fat and muscle, and for women size, height, distance and form of the "
            "breasts."),
        oneOf("Shape: Belly and waist", &g_bodyGroup[1], textsOf(kBodySteps)).explain(
            "Everything of the belly and the waist."),
        oneOf("Shape: Hips and butt", &g_bodyGroup[2], textsOf(kBodySteps)).explain(
            "Everything of the hips and the bottom: fat, muscle, width and size."),
        oneOf("Shape: Legs", &g_bodyGroup[3], textsOf(kBodySteps)).explain(
            "Everything of the legs."),
        oneOf("Shape: Arms and shoulders", &g_bodyGroup[4], textsOf(kBodySteps)).explain(
            "Everything of the shoulders and arms."),
        oneOf("Shape: Back and neck", &g_bodyGroup[5], textsOf(kBodySteps)).explain("Back and neck fat and muscle."),
        buttonFor("Body shape: back to own", [] { bodyShapeReset(); notify("Body shape: back to the character's own"); }).explain(
            "Every slider to Own: the next frame writes the character's own values back once, then the game has them. "
            "Game build 1.0.2.1 only; a fault switches it off for the session."),
        headline("Training (strength, cardio, focus)"),
        oneOf("Training of", &vinco::training::rows().who, vinco::training::names(), [](int) { vinco::training::refresh(GetTickCount64()); }).explain(
            "Jason or Lucia: the values the phone's Fitness app shows. Starts on whoever you play; the other lead works too."),
        oneOf("Skill", &vinco::training::rows().skill, {"All three", "Strength", "Cardio", "Focus"}, [](int) { vinco::training::refresh(GetTickCount64()); }).explain(
            "What the rows below change: strength (max health, body), cardio (max stamina), focus, or all three."),
        buttonFor("Set max (level 4)", [] { tellAnswer(vinco::training::setLevel(vinco::training::kTopLevel, GetTickCount64())); }).explain(
            "The highest level workouts give, its progress at zero. Each strength level adds 10 max health and each cardio "
            "level 10 max stamina, as the game's own workouts do. Lucia's special strength level 5 is left as it is."),
        asks(buttonFor("Set low (level 1)", [] { tellAnswer(vinco::training::setLevel(0, GetTickCount64(), true)); }).explain(
            "Back to the first level, progress at zero. Max health and stamina drop by 10 per level, as the game's own "
            "settlement takes them back."), vinco::training::lowQuestion),
        oneOf("Level", &vinco::training::rows().level, {"1", "2", "3", "4"}).explain("The level 'Set this level' writes."),
        buttonFor("Set this level", [] { tellAnswer(vinco::training::setLevel(vinco::training::rows().level, GetTickCount64())); }).explain(
            "The chosen level, progress at zero. Lucia's special strength level 5 is left as it is."),
        onOff("Freeze training (never drops)", &vinco::training::rows().frozen, [](bool on) { tellAnswer(vinco::training::freeze(on, GetTickCount64())); }).explain(
            "Keeps the chosen values exactly as they are now: when the game lowers them because you did not train, they are "
            "put back within a second. Kept in VINCO_Training.ini, so it holds after loads and restarts. Set max first, "
            "then freeze, to keep the top level for good."),
        buttonFor("Show the current values", [] {
            const int w = vinco::training::who();
            tellAnswer(vinco::training::whenFound(w, [w] { notify(vinco::training::text(w)); }, GetTickCount64()));
        }).explain(
            "Levels as the Fitness app counts them (1 to 4), and which are frozen."),
        buttonFor("How training works", [] {
            vhguide::play("Training", {
                "Strength, cardio and focus each have 4 levels (the phone's Fitness app). Workouts raise them; not training lowers them again.",
                "ME > Vitals > Train: choose Jason or Lucia and a skill (or all three), then Set max, Set low or a level of your own.",
                "Freeze keeps the values as they are now, after loads too. Strength adds max health and cardio max stamina, 10 per level.",
                "A new strength level changes the body after you save and load once."});
        }).explain("Four short steps in the game's own hint box. Game build 1.0.2.1 only. After changing strength, save and load "
            "once to see the new body."),
    }};
    g_book.sheets[WANTED_P] = {"Wanted & Police", {
        headline("Wanted level"),
        keptRow("Never wanted"),
        buttonFor("Clear wanted level", [] {
            dropStars();
            notify("Wanted level cleared");
        }).explain("Takes away the stars you have now. What you do next can bring new ones."),
        oneOf("Number of stars", &g_wish.law.starsToGive, {"0", "1", "2", "3", "4", "5", "6"})
            .explain("How many stars SET gives you. Six of them need Allow six stars."),
        buttonFor("Get that many stars", [] {
            const int stars = std::clamp(g_wish.law.starsToGive, 0, 6);
            if (stars == 6 && !g_wish.law.sixStars) return notify("6 stars need 'Allow six stars' ON");
            if (stars > 0 && g_wish.law.noStars) return notify("Never wanted is ON: switch it off to get stars");
            giveStars(stars);
            if (g_lockWanted) g_lockedWanted = stars;
            notify("Wanted level " + std::to_string(stars));  // the one asked for: the game shows it a moment later
        }).explain("Gives you the chosen number of stars, more or fewer than you have. The game shows them a moment later. With Lock wanted level on, this number is held."),
        onOff("Allow six stars", &g_wish.law.sixStars, sixStarsTurned).explain(
            "The game caps both the stars and the wanted score; with both raised a chase reaches six stars. OFF sets the "
            "star cap back to 5. Confirmed in game 2026-12-16."),
        lab(onOff("Lock wanted level", &g_lockWanted, [](bool on) {
                if (on) g_lockedWanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
                notify(on ? "Wanted level locked at " + std::to_string(g_lockedWanted) : std::string("Wanted level unlocked"));
            }),
            "Keeps the wanted level you have when switching ON: once a second it is set back (CLEAR + "
            "VI_RAISE_PLAYER_WANTED_LEVEL) if it moved. Never wanted wins over it."),
        headline("Police"),
        keptRow("Police ignore you"),
        keptRow("No police patrols"),
        lab(onOff("Police dispatch off", &g_more.policeOff, [](bool on) { if (!on) MISC::_0xBD98CF676638B3A1(FALSE); }),
            "While this is on the game gives you no stars, whatever you do. Officers who are in the street already stay "
            "there. MISC 0xBD98CF676638B3A1(TRUE) every 0.5 s, FALSE when OFF."),
        lab(onOff("No crime reports", &g_more.noReports, [](bool on) { if (!on) _UNNAMED::_0xD41C3E867A5D4652(FALSE); }),
            "0xD41C3E867A5D4652(TRUE) every 0.5 s, FALSE when OFF."),
        headline("People around you"),
        keptRow("Everyone ignores you"),
        lab(onOff("Animals ignore me (hunting)", &g_animalsIgnore, [](bool on) { if (!on) animalsIgnoreRelease(); }),
            "Every 0.5 s each animal within 60 m (IS_PED_HUMAN false, never your bodyguards) gets "
            "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS and SET_PED_FLEE_ATTRIBUTES(0): it should not flee from you, not even "
            "after a shot, and predators should not attack you. OFF gives every animal its reactions back. People are "
            "not touched. The flee number is the GTA V one: check in game."),
        onOff("Calm bystanders (no shocking events)", &g_calmBystanders).explain(
            "SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME every frame while ON: bystanders should not react to gunfire, crashes "
            "and the like. Nothing to put back when OFF. Confirmed in game 2026-12-08."),
        headline("Uniforms (police, SWAT, navy, coast guard)"),
        oneOf("Uniform look", &vhuni::g_donor, vhuni::donorNames()).explain(
            "Whose look to wear: police, special units, armed forces, fire and rescue service, guards and other people in "
            "uniform. (man) and (woman) say which body it is made for. You stay Jason or Lucia (missions, phone and money as "
            "usual)."),
        oneOf("Look number", &vhuni::g_look, vhuni::lookNames()).explain(
            "Most uniforms come in several looks (with or without cap, vest, long sleeves...)."),
        oneOf("Set", &vhx::g_setPick, {"1", "2", "3", "4", "5"}, [](int i) { vhx::setShow(i); }).explain(
            "Five places for what you wear and the weapons you own; choosing one says what is in it."),
        buttonFor("Save clothes and weapons as this set", [] { vhx::setSave(); }).explain(
            "Notes the clothes on your character now and every weapon you own, over what was in this place. Only a list in "
            "VINCO_Sets.ini, nothing in the game changes. In testing."),
        buttonFor("Put this set on", [] { vhx::setWear(); }).explain(
            "Clothes: only on the character they were saved for, other clothes come off; up to 10 s to load. Weapons of the set "
            "you do not own now are given (without ammunition or attachments of their own); none is taken away. A set saved with an older "
            "version of the menu takes longer the first time. In testing."),
        lab(confirmed(buttonFor("Clear my crime record", [] { vhx::clearRecord(); }), "Ask the game to clear the crime record of the character you play?"),
            "The record the police recognise you by. The native 0xDE5E897C76041647 is only known by this name, which nobody has "
            "confirmed; the game shows no value to read back. In testing."),
        oneOf("Uniform goes on as", &vhuni::g_way, {"Clothes only", "Whole look"}).explain(
            "Clothes only (normal, since 2026-12-21): your face, hair and body stay, only the officer's clothes and gear go on. "
            "A hidden stand-in of the officer wears the look for a second or two, its pieces are read and put on you; pieces "
            "made for the other body are left out and counted. Whole look: the way before, the officer's head and body come "
            "along. In testing."),
        buttonFor("Wear this uniform look", [] { vhuni::wearChosenLook(); }).explain(
            "Puts the chosen look on as the row above says. The whole look goes on at once, the way the game changes "
            "clothes (build 1.0.2.1 only). Its files load first (up to 10 s). Nothing is saved: after a load the game puts "
            "your outfit back - unless 'Keep after loads' is ON."),
        oneOf("Uniform pieces", &vhuni::g_group, {"All of them", "Upper body", "Legs", "Feet", "Head", "Belt, bags and gear"},
            [](int) { vhuni::refreshPieces(); }).explain(
            "The pieces of the uniform chosen above, one by one; only those made for your body."),
        oneOf("Uniform piece", &vhuni::g_piece, {"(open the group row first)"}).explain(
            "Category and name of the piece. Pieces from an officer's kit load that officer's kit first."),
        buttonFor("Put this piece on", [] { vhuni::wearChosenPiece(); }).explain(
            "Over what you wear now, in its slot. Up to 6 s to load; the log says what the game answered."),
        risky(confirmed(buttonFor("Unlock the uniform pieces in your wardrobe", [] { vhuni::toWardrobe(); }).explain(
            "Those pieces of the uniform chosen above that the game knows as clothes one can own go into your wardrobe, on "
            "top of what you have: wear them at any wardrobe like bought ones, and saving keeps them. Only pieces for your "
            "character, never twice (build 1.0.2.1). What only the people in uniform have stays out: the game would take it "
            "out of the wardrobe again, so it stays on the rows above."),
            "Add the uniform pieces to your wardrobe? Saving keeps them."),
            "Changes the save: the pieces are owned for good."),
        buttonFor("Open the wardrobe studio", [] { vstudio::openWardrobe(); }).explain(
            "One screen to dress your character: what you wear on the left, seven body places, the pieces as pictures. Also "
            "behind STUDIO at the top of the menu. In testing."),
        oneOf("Wardrobe at clothes shops", &vhonsite::g_wardrobe, {"Off", "Beside the game's", "Instead of the game's"}, [](int) { vhonsite::chosen(onsite::WARDROBE); }).explain(
            "In a clothes shop a key opens the wardrobe studio right there: your own clothes or the whole catalogue, on your character. What you "
            "wear when you leave stays on, and one button puts on what you came in with. The game's own wardrobe stays as it is. Instead of the "
            "game's is not proven on this version yet and stays locked. Never in a mission. In testing."),
        oneOf("Key for our wardrobe and workshop", &vhonsite::g_key, vhonsite::kKeys).explain(
            "Opens the wardrobe in a clothes shop and the workshop at a repair shop, while its hint is on the screen. The key is the game's "
            "again as soon as the hint is gone. In testing."),
        buttonFor("Open the character editor", [] { cstudio::open(1); }).explain(
            "One screen for everything about the character you play: the wardrobe, fat, muscle and six body parts, saved looks "
            "(body and clothes together) and playing as someone else. One button puts everything back to your own. In testing."),
        buttonFor("Take off the pieces put on here", [] { vhuni::takeOffAll(); }).explain(
            "Takes off every single piece that was put on here or in the wardrobe studio."),
        buttonFor("Back to your own look", [] { vhuni::ownLook(); }).explain(
            "The clothes you had on before the first uniform (after a whole look: your character's own default look); your saved outfits are at any wardrobe. Ends 'Keep after loads' for the look."),
        onOff("Keep after loads", &vhuni::g_keep).explain(
            "After a load, a new game or a character switch the uniform look and the pieces from this page go on "
            "again 5 s later (the game drops clothes it does not sell when it loads). OFF: nothing is put on again."),
    }};
    g_book.sheets[WEAPONS_P] = {"Weapons & Loadouts", {
        buttonFor("Open the weapon studio", [] { wpstudio::open(); }).explain(
            "The weapon in your hands on a full screen: its slots as tabs, the parts and finishes as tiles, every change with "
            "its undo and three saved builds a weapon. Uses the two workshop pages below; nothing is fitted by opening it."),
        headline("Give weapons"),
        oneOf("Weapon set", &g_loadout, textsOf(kLoadoutNames))
            .explain("Choose one of four sets. The details panel says which groups of weapons are in it."),
        buttonFor("Give selected weapon set", [] { giveWeaponSet(); }).explain(
            "Gives every weapon of the set one by one, the game's way (VI_GIVE_ITEM_TO_PED_ASYNC, as GIVE in the "
            "weapon library does). The game's own cheat collections are ignored for your character (in game 2026-12-13)."),
        opensPage("Open single Weapon Library", WEAPON_LIBRARY_P),
        opensPage("Give a single weapon: Weapon Library > GIVE [LAB]", WEAPON_LIBRARY_P),
        headline("Ammo"),
        keptRow("Never reload"),
        onOff("Infinite reserve ammo", &g_reserveAmmo, [](bool on) {
                if (!on) reserveAmmoSet(false);
            }).explain("WEAPON 0xB97496400434A90C(player, TRUE) every 0.5 s, FALSE when OFF: a second infinite-ammo switch of the game (the "
            "clip switch above is a different native). Confirmed in game 2026-12-08."),
        keptRow("Exploding shots"),
        onOff("Explosive ammo cheat (game's own)", &g_explosiveCheat, [](bool on) {
                vh::invoke<void>(0xFC2FB742A0E6A6F3ull, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
            }).explain(
            "PLAYER _SET_EXPLOSIVE_AMMO_CHEAT 0xFC2FB742A0E6A6F3(player, on) sets the game's persistent cheat bit 0x01 at "
            "CPlayerInfo+0x10A, the classic explosive-ammo cheat. OFF clears it. Confirmed in game 2026-12-11."),
        onOff("Fire ammo cheat (game's own)", &g_fireCheat, [](bool on) {
                vh::invoke<void>(0x080FFE81EDA3499Eull, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
            }).explain(
            "PLAYER _SET_FORCE_PLAYER_CHEAT_FLAG 0x080FFE81EDA3499E(player, on): the fire-ammo bit 0x02 at CPlayerInfo+0x10A. "
            "OFF clears it. Confirmed in game 2026-12-11."),
        oneOf("Impact effect", &g_impactMode, {"Off", "Explosive", "Incendiary", "Teleport gun", "Delete gun", "Force gun"}).explain(
            "When you shoot, a line probe from the gameplay camera along its aim finds the hit (SHAPETEST "
            "START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE + GET_SHAPE_TEST_RESULT, status 2 = done) and there: "
            "ADD_EXPLOSION / START_SCRIPT_FIRE / teleports you / deletes the entity hit / pushes it with "
            "APPLY_FORCE_TO_ENTITY. Explosions and fire never go off within 3 m of you. Never deletes you or the vehicle "
            "you sit in. Confirmed in game 2026-12-11 (explosive, incendiary, teleport, delete and force gun)."),
        onOff("Fire modes", &vhx::g_fireModes)
            .explain("A gun that fires as long as you hold the trigger can also fire bursts of three or single shots. Each gun remembers its own. "
                     "With the mouse hold the button until the burst is through; a pad finishes it when you let go early. Only on foot, with the left mouse button or the pad's right trigger; with another "
                     "key, in a vehicle and with every other weapon all is as always. In testing."),
        buttonFor("Next fire mode", [] { vhx::fireNext(); })
            .explain("For the gun in your hand: automatic, burst of three, single shots, and round again. Give this row a key or a pad button of your "
                     "own (NUM - on it), then you switch while you play. A gun that fires once a pull has nothing to switch and says so. In testing."),
        onOff("Fire modes in missions too", &vhx::g_fireInMissions)
            .explain("Without it every gun fires as the game has it while a mission runs, and when it is not known whether one does. In testing."),
        headline("Damage"),
        keptRow("One shot is enough"),
        lab(oneOf("Weapon damage", &g_more.weaponMult, {"Off", "x2", "x5", "x10", "x50", "x100"},
                   [](int i) { if (i == 0) moreResetWeapon(); }),
            "Your weapon in hand hurts more. Measured in game 2026-12-22: the same pistol bullet took 9 health, and 42 with x5, with this "
            "row alone. PED 0x8260873322470EBB(player, current weapon, x) every 0.5 s, also for the person you aim at while "
            "shooting; the previous weapon goes back to 1.0 on a switch and when Off. The log says what was set."),
        lab(oneOf("Weapon damage (alt native)", &g_more.altDamage, {"Off", "x2", "x5", "x10", "x50", "x100"},
                   [](int i) { if (i == 0) moreResetAltDamage(); }),
            "SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x) every 0.5 s, 1.0 when Off (0xEE484EF528851B79, "
            "ped + float). Its name is a third-party guess the code layout contradicts, so the effect is unknown - "
            "it may scale the damage others deal to you. The two getters are read back and logged on every change. 2026-12-19: x2 read back as 2.000 (the value is stored). "
            "For more damage use INVENTORY > Weapons > Weapon damage, which was measured alone; the release test now measures this one alone too."),
        oneOf("NPC melee damage", &g_more.aiMelee, {"Off", "x0 (none)", "x0.25", "x0.5", "x2", "x5"},
                   [](int i) { aiMeleeChanged(i); }).explain(
            "SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(x) every 0.5 s (0x22BE8DAB99B9F212, one float; the name is certain: its GTA V "
            "hash converts to exactly this one). Off calls the game's own RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER. Applies to all "
            "NPC punches/melee, not only against you. Confirmed in game 2026-12-19 (VODKA)."),
    }};
    g_book.sheets[VEHICLE_P] = {"Vehicle Condition", {
        headline("Repair"),
        buttonFor("Repair and clean", [] {
            repairVehicle();
            if (myVehicle().valid()) notify("Vehicle repaired");
        }).explain("Body, engine and tank of your vehicle are as new, and the dirt is gone."),
        buttonFor("Fix tyres", [] { fixTyres(); }).explain("Makes every tyre of your vehicle whole again and leaves the rest as it is."),
        buttonFor("Back on its wheels", [] { flipVehicle(); }).explain("Turns your vehicle upright where it lies. It still points the same way."),
        onOff("Auto repair", &g_wish.car.mendsItself)
            .explain("As soon as the vehicle you are in takes real damage or a tyre bursts, it is repaired. A tiny scrape while you stand still waits until you drive on."),
        headline("Protection"),
        onOff("Indestructible", &g_wish.car.unbreakable, [](bool on) { if (!on) restoreVehGod(); })
            .explain("Nothing damages the vehicle you are in, and its tyres cannot burst. One you leave is an ordinary vehicle again."),
        keptRow("Always strapped in"),
        lab(onOff("No explosion on contact", &g_more.noContactBoom, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(myVehicle(), TRUE);
            }),
            "SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(vehicle, FALSE), TRUE when OFF - so it does not blow up when it hits "
            "something."),
        lab(onOff("Reinforced vehicle", &g_labs.strong, [](bool on) { if (!on) labsRestoreVehicle(kLabsStrong); }),
            "SET_VEHICLE_STRONG(TRUE) on the current vehicle every 0.5 s. OFF, or leaving the vehicle for another one, "
            "sets it back to FALSE (assumed default)."),
        lab(onOff("Survives heavy explosions", &g_labs.noExplode, [](bool on) { if (!on) labsRestoreVehicle(kLabsExplode); }),
            "The explode flag alone had no effect in game. Now also SET_ENTITY_PROOFS(vehicle, 0xFF, FALSE) - all eight "
            "proof bits, because which one is the explosion bit is unknown, so bullets, fire and crashes are covered too - "
            "and the petrol tank takes no damage and catches no fire. OFF puts the vehicle's old proof mask (read first, "
            "logged) and the defaults back."),
        lab(onOff("No homing-missile lock-on", &g_labs.noLockon, [](bool on) { if (!on) labsRestoreVehicle(kLabsLockon); }),
            "SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(FALSE) on the current vehicle (native name spelled as in the game). "
            "OFF sets TRUE again (assumed default)."),
        headline("Other"),
        onOff("Invisible vehicle", &g_wish.car.unseen, [](bool on) { if (!on) restoreVehInvisible(); })
            .explain("The vehicle you are in is not drawn. One you leave can be seen again."),
        buttonFor("Show current vehicle model ID", [] {
            withVehicle(true, [](Vehicle v) {
                char b[64];
                snprintf(b, sizeof(b), "Vehicle model key: 0x%016llX", static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(v)));
                notify(b);
            });
        }),
        buttonFor("Explode", [] {
            withVehicle(true, [](Vehicle v) { VEHICLE::EXPLODE_VEHICLE(v, TRUE, FALSE, Entity{}); });
        }).explain("Blows up the vehicle you sit in, with you in it."),
    }};
    g_book.sheets[DRIVING_P] = {"Driving", {
        headline("Controls"),
        onOff("Left click does not accelerate", &g_noLeftClickGas).explain(
            "ON by default. Larp itself puts the left mouse button on the right trigger (fire / accelerate); controls.ini cannot unbind "
            "it. ON: while you sit in a vehicle, the menu is closed and the right button is up, the left button's press "
            "does not reach the game (W stays the accelerator). Aiming with the right button + left click still fires."),
        oneOf("Engine power", &g_wish.car.push, numbersAs("x%.0f", kPower), [](int i) {
            if (i == 0) withVehicle(false, [](Vehicle v) { VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.f); });
        }).explain("How many times stronger the engine of the vehicle you sit in is; x1 is its own power. With a lot of it the wheels spin: see Power control."),
        oneOf("Power control", &g_powerControl, {"Off (full power always)", "Gentle", "Strong"}).explain(
            "With a lot of Engine power (or Top speed) the wheels spin and the car hardly steers. The game has no grip or "
            "handling native in this build, so this works like a traction control: while you steer (A / D or the arrow "
            "keys) the extra power drops to half (Gentle) or a fifth (Strong), and it comes in gradually while the car "
            "pulls away (below 36 kph / 22 mph); eased in and out. Off: full power always, as before. In testing."),
        lab(oneOf("Vehicle weight", &vhgs::g_weightPick, {"Normal", "x1.25", "x1.5", "x2"}, [](int i) { if (i == 0) vhgs::weightRelease(); }),
            "Writes another mass into the car you drive, every frame. Measured on 2026-12-23: a car of 1945 kg weighed "
            "2918 kg with x1.5 and 1945 kg again afterwards. How much its driving changes is not measured yet. Meant to spin the wheels less and to be pushed "
            "around less. Normal and leaving the car put the car's own weight back; the log says what was written and read. "
            "Checked against this game build before use."),
        oneOf("Grip", &vhx::g_gripPick, {"Normal", "x1.5", "x2", "x3 (recommended)", "x4", "x5"}).explain(
            "Presses the car you drive onto the road, stronger the faster it goes (full from 45 mph / 72 kph), so it holds the "
            "road in fast corners. Nothing in the air, in water, on its roof, on boats, aircraft and trailers. Normal ends it at "
            "once. In testing."),
        oneOf("Tyre set", &vhx::g_tyreSet, vhx::tyreNames()).explain(
            "The game's named tyre sets: drift, drag, race, rally, mud, sand, lowrider and more, read out of your game. Choose, then FIT."),
        buttonFor("Fit these tyres", [] { vhx::fitTyres(); }).explain(
            "Fits the chosen set on the vehicle you sit in and reads it back. A vehicle whose kit has no such part does not take "
            "it: then its old tyres stay. In testing."),
        oneOf("Kind of tyre", &vhx::g_tyreKind, vhx::tyreKindNames(), [](int i) { vhx::fitTyreKind(i); }).explain(
            "What the tyres are made for: road, sport, slick, drift, off-road and more, for cars also in front or at the rear alone. "
            "Motorbikes and bicycles have their own kinds. Fitted at once; the first entry gives the vehicle its own ones back. In testing."),
        oneOf("Stance", &vhx::g_stance, {"Ride height", "Camber", "Wheel width", "Track width", "Wheel size", "Rim size"}).explain(
            "What the - and + buttons change on the vehicle you sit in."),
        oneOf("Stance: where", &vhx::g_stanceWhere, {"Both ends, all wheels", "Front", "Rear (ride height)"}).explain(
            "Ride height: both ends, or the front or the rear alone. The other choices: all wheels, or the front wheels alone where "
            "the game has parts for that. In testing."),
        buttonFor("Stance: one step down", [] { vhx::stanceStep(-1); }).explain(
            "One step lower, narrower or smaller, fitted at once with the game's own parts. 0 is the car's standard, the wheel size "
            "counts in inches. The message says where you are; the row ends at the last step the game has. In testing."),
        buttonFor("Stance: one step up", [] { vhx::stanceStep(1); }).explain("One step higher, wider or larger, fitted at once. In testing."),
        buttonFor("Stance and tyres: as before", [] { vhx::stanceBack(); }).explain(
            "Puts back every tyre and stance part changed here on this vehicle, as it was before the first change."),
        oneOf("Stickers: place", &vhx::g_stickerPlace, {"(get into a vehicle)"}).explain(std::string(vhx::kStickerPlaceHelp) + " In testing."),
        buttonFor("Stickers: the one before", [] { vhx::stickerStep(-1); }).explain(
            "Puts the previous sticker of this place on your vehicle, at once, so you see it behind the menu. In testing."),
        buttonFor("Stickers: the next one", [] { vhx::stickerStep(1); }).explain(
            "Puts the next sticker of this place on your vehicle, at once; after the last one comes none. One that does not fit is taken off again and not "
            "offered any more. A car you own keeps its stickers as it keeps every part: the game saves them with it, and they are there again after a load. "
            "For any other car use VEHICLE > Garage > Save this car with its parts. In testing."),
        buttonFor("Stickers: take it off", [] { vhx::stickerTake(); }).explain("Takes the sticker of this place off your vehicle. In testing."),
        buttonFor("Stickers: as before", [] { vhx::stickersBefore(); }).explain(
            "Every place has again what it had before your first change on this vehicle. In testing."),
        buttonFor("Stickers: live picture", [] { vhx::stickersLook(); }).explain(
            "Opens the workshop studio with the list of this place. With Labs on you see your own car and can turn it; without, its catalogue picture. In testing."),
        buttonFor("Speed boost", [] { boost(15.f); }).explain("Your vehicle goes 15 m/s faster at once, that is 54 kph or 34 mph."),
        lab(oneOf("Top speed", &g_more.topSpeed, {"Off", "-50%", "+25%", "+50%", "+75%", "+100%"},
                   [](int i) { topSpeedPicked(i); }),
            "Moves the vehicle's speed limit (MODIFY_VEHICLE_TOP_SPEED) and gives the engine the power to reach it (x2 to x10; "
            "Engine power above wins when it is set). Before 2026-12-16 only the limit was raised, which is not felt when "
            "the engine never gets there. Needs a long straight road; the log says how fast you went."),
        buttonFor("Jump", [] {
            withVehicle(true, [](Vehicle v) { fling(v, ENTITY::GET_ENTITY_SPEED(v), kVehicleLeapUp); });
        }).explain("Your vehicle leaps about four metres high and keeps its speed ahead."),
        buttonFor("Stop", [] { boost(0.f); }).explain("Your vehicle stands still at once, however fast it was."),
        buttonFor("Engine on", [] {
            withVehicle(true, [](Vehicle v) { VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE); });
        }).explain("Starts the engine of the vehicle you sit in."),
        onOff("Kill engine (stays off)", &g_more.killEngine, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_VEHICLE_ENGINE_ON(myVehicle(), TRUE, TRUE, FALSE);
            }).explain("SET_VEHICLE_ENGINE_ON(vehicle, FALSE, TRUE, TRUE); OFF (vehicle, TRUE, TRUE, FALSE). Confirmed in game 2026-12-08."),
        onOff("No gravity", &g_more.noGravity, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_VEHICLE_GRAVITY(myVehicle(), TRUE);
            }).explain(
            "SET_VEHICLE_GRAVITY(vehicle, FALSE), TRUE when OFF. Confirmed in game 2026-12-08."),
        headline("For each model"),
        lab(onOff("Each model drives its own way", &vhx::g_modelDrive),
            "What you keep for a model with the rows below comes back whenever you take the wheel of one, also after a restart. While you sit in it, that "
            "counts in the place of Engine power, Power control, Grip, Vehicle weight and Top speed; these rows go on saying what holds for every other "
            "car. A row you change in such a car counts for it until you get out. Only the car you drive, never the others of its model in the "
            "street: it has its own values again when you get out, when this is switched off, after a load and when the menu goes. Rests in a "
            "mission and in a race of the game, and when it is not known whether one runs."),
        lab(oneOf("Ready set", &vhx::g_readySet, {"Grip", "Drift", "Heavy", "As the maker built it"}),
            "Grip: the engine x2 with strong Power control, pressed onto the road x3. Drift: the engine x5, all of it at once, and less weight on the wheels "
            "(x0.7) the faster you go; tyres of the kind Drift are in the Workshop. Heavy: weight and grip x1.5, engine x2. As the maker built it: none of "
            "that, whatever the rows say. How each of them feels has not been tried in the game yet."),
        lab(buttonFor("Use the ready set", [] { vhx::readySetUse(); }),
            "Puts the chosen set on the car you drive until you get out. It switches 'Each model drives its own way' on."),
        lab(buttonFor("Keep for this model", [] { vhx::keepForModel(); }),
            "Keeps how the car you drive is set now for its model, in VINCO_Driving.ini beside the menu: a ready set you have put on, else the five rows "
            "as they stand. The car, its garage and the save are not changed. It switches 'Each model drives its own way' on."),
        lab(oneOf("Kept models", &vhx::g_keptModel, {"(nothing kept yet)"}), "The models that have something kept, 200 at most, and what it is. The row below takes the shown one off."),
        lab(buttonFor("Take this model off the list", [] { vhx::forgetModel(); }), "Cars of this model drive by the rows again, at once when you sit in one."),
        headline("Keyboard"),
        oneOf("Smooth driving with the keyboard", &vhx::g_softDrive, {"Off", "Light", "Medium", "Strong"}, [](int) { vhx::softForget(); }).explain(
            "W, S, A and D push the pedals down and turn the wheel in a moment instead of all at once: the accelerator in 0.3, 0.6 or 1 second, the wheel "
            "faster than that and softer the faster you go. A full brake is never late: S while you roll ahead is the whole brake at once. Letting go of the "
            "wheel and steering the other way are direct, the handbrake stays as it is. Only cars and motorbikes, never with a pad or a steering wheel, not "
            "while cruise control or auto-drive drives. The first press of each key is as always: with it the menu sees what the key does in the game. If the "
            "game does not take it, or the menu misses too many of its frames, the keys work as always. In testing."),
        onOff("Smooth driving in missions too", &vhx::g_softInMissions).explain(
            "Without it the keys are as the game has them while a mission runs, and when it is not known whether one does. In testing."),
        headline("Fuel and nitrous"),
        buttonFor("Show fuel and nitrous", [] { showFuelLevel(); }).explain(
            "Reads VEHICLE _GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL 0x9D3825FF88C2ACF0(vehicle, &capacity, &level), _HAS_NITROUS "
            "0xCAC43A3DF62352DD and IS_NITROUS_ACTIVE 0x6A3A984C13B3B0E7. Nothing is changed."),
        onOff("Infinite fuel (tank never drops)", &g_fuelFloor, [](bool on) {
                const Vehicle v = myVehicle();
                if (!on && v.valid()) vh::invoke<void>(0x6B5AE56CDDA2D72Aull, v, 0.f);
            }).explain(
            "VEHICLE _SET_MIN_PETROL_LEVEL_FRACTION 0x6B5AE56CDDA2D72A(vehicle, 1.0) every 0.5 s: the level cannot drop "
            "below a full tank; OFF sets 0.0 (scripts pass 0.05, 1.0 and 0). Confirmed in game 2026-12-20."),
        onOff("Keep the tank full (refill)", &g_labs.fuel).explain(
            "Every 0.5 s: _SET_PETROL_LEVEL_FRACTION 0x27AF2B2CB362AC7B(current vehicle, 1.0) refills the tank. 'Infinite "
            "fuel (tank never drops)' instead holds a minimum level; one of the two is enough. Confirmed in game "
            "2026-12-16."),
        oneOf("Nitrous capacity", &g_nitroCapacity, {"Unchanged", "x1", "x2", "x5", "x10"}, [](int i) {
                const Vehicle v = myVehicle();
                if (!v.valid()) return notify("Get into a vehicle first");
                if (i > 0 && boostCrashModel(v)) return notify("Not on this vehicle: a boost here crashes the game when it is called");
                vh::invoke<void>(0x20040CD6E8318D64ull, v, i > 0 ? kNitroCapacities[i] : 1.f);
                notify(std::string("Nitrous capacity ") + (i > 0 ? "set" : "back to x1"));
            }).explain("VEHICLE _OVERRIDE_NITROUS_CAPACITY 0x20040CD6E8318D64(vehicle, float) once on the vehicle you sit in (writes the "
            "engine component's nitrous capacity; the game's scripts pass 1.0). Needs a nitrous kit (VEHICLE > Workshop). "
            "Confirmed in game 2026-12-16."),
        onOff("Infinite nitro (needs a nitro kit)", &g_labs.nitro).explain(
            "Every 0.5 s: VEHICLE _SET_NITROUS_LEVEL 0xF8608BD96BB7A1E7(current vehicle, 1.0) refills the nitrous. "
            "Confirmed in game 2026-12-16."),
        headline("Auto-drive"),
        buttonFor("Auto-drive to the waypoint", [] { driveStart(1); }).explain(
            "Follows the line that the map draws to your waypoint, turns included; in the last block, or when the line does "
            "not bring you nearer, it drives to the road by the waypoint. It slows down in time and tries again when the car "
            "gets stuck. You must sit in the driver's seat. Ends at the waypoint, when it is removed, when you leave the "
            "wheel, or when you press W or S. A moved waypoint is followed. The way by road confirmed in game 2026-12-17; the "
            "line on the map and the slowing down in testing."),
        buttonFor("Auto-drive: cruise around", [] { driveStart(2); }).explain(
            "TASK_VEHICLE_DRIVE_WANDER(you, car, speed, style, FALSE): drives anywhere until you press W or S. "
            "Confirmed in game 2026-12-20."),
        oneOf("Auto-drive style", &g_driveStyle, textsOf(kDriveStyleNames), [](int) { driveRetune(); }).explain(
            "How the car drives. Careful: stops for everybody and at red lights, overtakes nobody. Normal: goes round slow "
            "cars as well. Rushed: also overtakes on the other side and does not wait at red lights. Ignore lights: like "
            "Normal, but does not wait at red lights. Works at once, also while the car is driving. Changing it under way "
            "confirmed in game 2026-12-17; what each style does in testing."),
        oneOf("Auto-drive speed", &g_driveSpeed, {"25 mph", "35 mph", "50 mph", "60 mph", "80 mph"}, [](int) { driveRetune(); }).explain(
            "Cruise speed. Works at once, also while the car is driving. Confirmed in game 2026-12-17."),
        onOff("Auto-drive: indicators", &g_driveIndicators, [](bool) { driveRetune(); }).explain(
            "Left or right blinks while the car turns, and goes out when it drives straight on. What you have switched on "
            "yourself stays on. In testing."),
        onOff("Auto-drive: park at the goal", &g_drivePark, [](bool) { driveRetune(); }).explain(
            "At the waypoint the car pulls over to the right side of the road, slowly, where nobody stands. Without a free "
            "place or a straight road it stops where it is. W or S takes over. The engine stays on. In testing."),
        buttonFor("Stop auto-drive", [] { driveStop("stopped"); }).explain("CLEAR_PED_TASKS(you): you have the wheel again."),
        headline("This vehicle"),
        buttonFor("Police siren on / off", [] { siren::toggleOnMyVehicle(); }).explain(
            "Puts the four parts every police car shares on the car or motorbike you sit in (or takes them off again): "
            "then the horn switches a police siren with lights on and off, and the look stays as it is. Changes the "
            "vehicle; the same row takes it off. The result is in the log."),
        oneOf("Police & service version", &svc::g_index, svc::names()).explain(
            "Police, rescue, military and taxi versions the game itself has ready for a plain model, read out of your game. Each "
            "spawn of the same row takes the next one."),
        buttonFor("Spawn this version (no tracker)", [] { svc::spawnSelected(); }).explain(
            "Spawns it 7 m in front of you, puts back what the version takes off the body, then takes the trackers off so a "
            "workshop can take it. A version that has no body in the game goes away again. A real police "
            "version stays a police vehicle to the game (no fuel, no mod shop): for a car to keep, use the police look "
            "below. Needs experimental spawning."),
        buttonFor("Spawn by name or key", [] { vhx::spawnTyped(); }).explain(
            "Type a vehicle's model name (banshee) or its 64-bit key (0x and 16 digits), then Enter: for vehicles you do not find "
            "in the lists. Needs SETTINGS > Labs > experimental spawning. In testing."),
        lab(oneOf("Standout vehicle", &svc::g_standout, svc::standoutNames()),
            "Versions the game itself has ready for a normal model, with their own paint and parts, read out of your game: those "
            "with a name first, then all others by model."),
        lab(buttonFor("Spawn this standout", [] { svc::spawnStandout(); }),
            "Spawns the normal model 7 m in front of you and asks the game for this version of it. The message says whether "
            "the parts changed. Needs experimental spawning."),
        risky(buttonFor("Police look on this car (stays a normal car)", [] { svc::policeLookOnMyCar(); }).explain(
            "The patrol car's parts of your model (light bar, markings, push bar...) go onto the car you sit in, but its "
            "mod kit stays the normal one: to the game it stays a normal car you can register, fuel and tune (a real "
            "police version gets no fuel and no mod shop). A hidden copy of your model gets the police preset for a "
            "second, its parts are read and the copy is deleted. Needs experimental spawning. Changes the vehicle."),
            "The parts stay on the car; the mod shop can take them off again."),
        risky(buttonFor("Police car to keep (the one you sit in)", [] { svc::policeToKeeper(); }).explain(
            "A police car the game made stays a police vehicle to it (no fuel, no mod shop, the garage does not take it), "
            "and the Garage rows below only copy cars that already stand in one of your garages. This row spawns a normal "
            "car of the same model, puts all parts of the police car on it except the six trackers (light bar, markings, "
            "push bar...), places it where the police car stands, seats you in it and deletes the police car. Then it is "
            "cleaned and registered: drive into a Pay 'n' Spray or mod shop, then into your garage. Needs experimental "
            "spawning."),
            "replaces the police car with a new car of yours; the police car is deleted.",
            "Turn this police car into a normal car of yours with the same look? The police car is deleted."),
        buttonFor("Prepare for the workshop (no tracker, registered)", [] { svc::prepareForWorkshop(); }).explain(
            "Clean this vehicle and Register as personal vehicle in one go, then the parts are read back and the log says "
            "whether a tracker part stayed on (the workshop refuses a car with one). Then drive into a Pay 'n' Spray or "
            "mod shop. Changes the save."),
        buttonFor("Clean this vehicle", [] { moreCleanVehicle(); }).explain(
            "Not stolen, owned by you, unlocked, and the six tracker parts removed with 0xBAF45734DD937C4E (their hashes were "
            "checked in the running game). Changes the vehicle. Confirmed in game 2026-12-08."),
        risky(confirmed(buttonFor("Register as personal vehicle", [] { moreRegisterVehicle(); }).explain(
            "Not stolen, owned by you, SET_VEHICLE_OWNER_PED 0x5FC35E2C773B430B(vehicle, player) and REGISTER_PLAYER_VEHICLE "
            "0xB75562FC1AFDD722(player index, vehicle, TRUE); then drive into a Pay 'n' Spray. The tracker parts are left alone "
            "(use 'Clean the vehicle' for that); the result goes to the log. Changes the save. Note (2026-12-11): the lists of "
            "native names call 0xB75562FC1AFDD722 _SET_BLOCK_ENTITY_FOR_PLAYER_INTERACTION, not REGISTER_PLAYER_VEHICLE - check "
            "in game whether the car really stays yours (park it far away, come back later)."),
            "Register the vehicle you sit in as your personal vehicle? This changes the save."),
            "The vehicle becomes a saved personal vehicle for good; the game may treat it like a bought one in missions "
            "and garages."),
        headline("My vehicles"),
        risky(buttonFor("Make this police car mine (siren and look)", [] { svc::policeToKeeper(); }).explain(
            "The same as 'Police car to keep' above: sit in the police car, use this row and confirm. You get a normal "
            "car of the same model with all its police parts (light bar, siren, markings) except the trackers, at the "
            "wheel and registered; the police car is deleted. Then drive it into a Pay 'n' Spray or mod shop and into "
            "your garage, so the game keeps it. The list below only remembers models: a police car spawned from it "
            "comes back plain."),
            "replaces the police car with a new car of yours; the police car is deleted.",
            "Turn this police car into a normal car of yours with the same look? The police car is deleted."),
        oneOf("My vehicle", &g_myVehIndex, {"(list is empty)"}).explain(
            "The menu's own list of your vehicles (VINCO_MyVehicles.tsv beside the menu, one row per model). The game "
            "has no known native that lists owned or garaged vehicles, so the list fills itself: 'Register as personal "
            "vehicle' adds the car, 'Add the vehicle I sit in' adds it by hand, and the optional auto-add below checks "
            "each vehicle you get into once. Model only: paint, upgrades and police parts are not stored, and the game "
            "does not know the list (it is not your garage)."),
        buttonFor("Spawn selected vehicle", [] { myVehiclesSpawnSelected(); }).explain(
            "Spawns the selected model 6 m ahead on the experimental library spawn path (needs SETTINGS > Labs > Enable "
            "experimental library spawning), then marks it as not stolen and owned by you (SET_VEHICLE_IS_STOLEN FALSE, "
            "SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER TRUE, as Register does). Remembered for 'Delete my spawned entities'."),
        buttonFor("Spawn selected vehicle and get in", [] { spawnAndGetIn([] { myVehiclesSpawnSelected(); }); }).explain(
            "As 'Spawn selected vehicle', then puts you at the wheel - for vehicles that are hard to get into on foot "
            "(boats, aircraft, big trucks)."),
        buttonFor("Add the vehicle I sit in", [] { myVehiclesAddCurrent("added by hand", false); }).explain(
            "Puts the model of your current vehicle on the list (once per model)."),
        confirmed(buttonFor("Remove selected from the list", [] { myVehiclesRemoveSelected(); }).explain(
            "Only the list entry: the game's vehicle and the save are not touched."),
            "Remove the selected vehicle from the My vehicles list?"),
        lab(onOff("Pictures of your cars", &vhcarpics::g_want),
            "Your own cars with a picture of their own: in the lists of this page, in the garages and in the Forecourt app. When you get "
            "out of one and walk away, the menu waits until it stands whole and uncovered in the picture and copies that piece of the "
            "screen. The camera is not touched. It has to be a car the menu can tell from others: one of your garages, one you put into "
            "My vehicles or saved. In doubt there is no picture. For a better one use 'Take its picture' in the vehicle workshop. The "
            "pictures lie beside the menu in the folder car-pictures, 200 at most, and nothing goes into your save. In testing."),
        confirmed(buttonFor("Delete the pictures of your cars", [] { vhcarpics::deleteAll(); }).explain(
            "Takes every picture out of the folder car-pictures. The cars and the lists stay."),
            "Delete all pictures of your cars?", true),
        lab(onOff("Auto-add my vehicles", &g_myVehAuto),
            "Each time you get into another vehicle, one check: when the game does not call it stolen "
            "(IS_VEHICLE_STOLEN 0x14E9193CDDCCA2CF, inferred) it goes on the list. No scans: one native call per vehicle "
            "change. Mission vehicles you were given count as not stolen too, so remove what does not belong."),
        risky(lab(onOff("All garages: 10 spots", &g_garageTen, [](bool on) { garageTenChanged(on); }),
            "One switch, remembered: every garage you own becomes the game's own 10-spot garage (garage_10), with its cars left where "
            "they are, and the game's count of spots grows with it, so you can register more cars. Done again by itself after "
            "each load and for a garage you buy later. Within 250 m of a garage its own count is the original one, so no car is "
            "placed in a wall: inside you see what you saw before, the other cars come by phone. The parking of a safehouse "
            "stays as it is. OFF: the original count is back at once; garages already changed keep their 10 spots in the save. "
            "The game may allow about 40 cars in all. Not yet tested in game."),
            "changes the type of every garage in your save (the save folder is copied first) and a list of the game in memory.",
            "Give every garage 10 spots and keep it that way? This changes the save (a backup is made first)."),
        oneOf("Garage: car", &g_garageCarIndex, {"Automatic"}).explain(
            "The saved car that the two rows below copy or remove, with the number of its garage. The list is read from your "
            "save when this page opens. Automatic takes the first car of the game's own list, not the one you sit in."),
        oneOf("Garage: garage", &g_garageIndex, {"Automatic"}).explain(
            "Where the copy goes: number, cars / spots, first car. Automatic takes the first garage with a free spot."),
        risky(buttonFor("Garage: copy the car into a free spot", [] { garageCopyToFreeSpot(); }).explain(
            "Copies the car chosen in 'Garage: car' with its parts into a free spot of the garage chosen in 'Garage: garage'. "
            "Only cars that already stand in one of your garages can be copied, not the car you sit in (for a police car: "
            "'Police car to keep' first, then drive it into the garage). "
            "The copy stays as a normal car of yours, also after saving and loading (Confirmed in game 2026-12-17). Way back: "
            "'remove the copy', or the save backup made first."),
            "writes a new car into your inventory and so into the save (backup made automatically).",
            "Copy the chosen car into a free spot of the chosen garage? This changes the save (a backup is made first)."),
        risky(lab(buttonFor("Garage: remove the copy", [] { garageRemoveChosen(); }),
            "Takes the car chosen in 'Garage: car' out of its garage, with its parts. Only while an exact copy (same car, same "
            "parts) is parked in another spot, so the last one always stays. The save folder is copied first. Not yet tested "
            "in game."),
            "removes a car from your inventory and so from the save (backup made automatically).",
            "Remove the chosen copy from its garage? This changes the save (a backup is made first)."),
        buttonFor("Garage: list garages and cars", [] { garageList(); }).explain(
            "Read only. Writes every garage with its spots and the cars in it to the VINCOHook log, also saved cars that stand "
            "in no garage, and shows the sums. Confirmed in game 2026-12-17."),
        onOff("Car alarms off", &g_noCarAlarm).explain(
            "The alarm of the car you are in or getting into is switched off the moment it sounds (IS_VEHICLE_ALARM_ACTIVATED, "
            "then SET_VEHICLE_ALARM FALSE; checked four times a second, the log says when). In testing."),
        oneOf("Vehicle jump key", &g_vehJumpKey, {"Off", "NUM /", "Page Up", "Page Down"}).explain(
            "With the menu closed this key makes the vehicle you drive hop up, keeping its speed (the same push as Jump "
            "above). Only the driver, not in the air or in water, once a second at most. Off by default. In testing."),
        onOff("No key needed for spawned vehicles", &g_noKeySpawned).explain(
            "Every vehicle the menu spawns (libraries, My vehicles, police and service versions) starts without the Key "
            "Cloner: it is unlocked and its immobilizer cleared at once, and several times more in its first seconds, because "
            "the game may lock it again. ON by default."),
        buttonFor("Hotwire and unlock this vehicle", [] { moreHotwire(); }).explain(
            "VEHICLE 0xE0EF4FFB6A7C23C7(v, FALSE), 0xEF7185CF3B34C7C6(v, FALSE), SET_VEHICLE_DOORS_LOCKED(v, 1), once. "
            "Confirmed in game 2026-12-08."),
        oneOf("Upgrade", &g_upgradeIndex, {"Nitro kit A", "Nitro kit B", "Bulletproof windows", "Blackout tint"}).explain(
            "Recipe for the row below; the nitro kit is what 'Infinite nitro' needs. Confirmed in game 2026-12-08."),
        buttonFor("Install upgrade", [] { moreInstallUpgrade(); }).explain(
            "0xF8D9720AB9633C40(vehicle, recipe hash) with the recipe of the upgrade picked above. Changes the vehicle "
            "permanently. Confirmed in game 2026-12-08."),
        oneOf("Workshop at repair shops", &vhonsite::g_workshop, {"Off", "Beside the game's", "Instead of the game's"}, [](int) { vhonsite::chosen(onsite::WORKSHOP); }).explain(
            "At a repair shop, in a car that stands still and is not stolen, a key opens the workshop studio right there: fit parts, see them on your "
            "car and pay at the end. The prices are estimates of this menu. Leaving without paying puts everything back, and a part that does "
            "not stay on is paid back. The game's own workshop stays as it is. Instead of the game's is not proven on this version yet and "
            "stays locked. Never in a mission. In testing."),
        buttonFor("Open the vehicle studio", [] { vstudio::open(); }).explain(
            "Your car on a stage, all parts on a shelf below it. Undo brings the part of before back. Also behind STUDIO at the "
            "top of the menu. In testing."),
        lab(oneOf("Interior colour", &g_interiorColour, {"Unchanged", "Black", "White", "Red", "Tan", "Blue"}, [](int i) {
                const Vehicle v = myVehicle();
                if (!v.valid() || i <= 0) return;
                const InteriorColour& c = kInteriorColours[i];
                vh::invoke<void>(0xF572D40E6E37C972ull, v, c.r, c.g, c.b);
                notify(std::string("Interior colour: ") + c.name);
            }),
            "VEHICLE _SET_INTERIOR_DIRT_COLOUR 0xF572D40E6E37C972(vehicle, r, g, b) (values up to 255; they go into the "
            "vehicle's shader). Not undone by choosing Unchanged."),
        buttonFor("Open all doors", [] { vehicleDoors(true); }).explain("Every door of your vehicle, with bonnet and boot."),
        buttonFor("Close all doors", [] { vehicleDoors(false); }).explain("Shuts whatever stands open on your vehicle."),
        buttonFor("Lock doors", [] {
            withVehicle(true, [](Vehicle v) {
                VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 2);
                notify("Doors locked");
            });
        }).explain("Locks the vehicle you use."),
        buttonFor("Unlock doors", [] {
            withVehicle(true, [](Vehicle v) {
                VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
                notify("Doors unlocked");
            });
        }).explain("Unlocks the vehicle you use."),
        buttonFor("Lights on", [] {
            withVehicle(true, [](Vehicle v) { VEHICLE::SET_VEHICLE_LIGHTS(v, 3); });
        }).explain("The lights of your vehicle stay on, by day as well."),
        oneOf("Horn: how", &vhx::g_hornWay, {"Short", "Twice", "Long"}).explain("How the row Horn sounds it. Long is a second and a half."),
        buttonFor("Horn", [] { vhx::hornRow(); }).explain(
            "Sounds the horn of your vehicle, on foot that of the nearest one within 30 m, and ends by itself. The game may keep an empty car "
            "silent. A police siren stays as it is. Handy with a key of its own: cursor on the row, NUM -. In testing."),
        buttonFor("Blinkers: left", [] { vhx::blinkers(1); }).explain(
            "SET_VEHICLE_INDICATOR_LIGHTS: the car's own blinkers, on until you press it again or choose another. Handy with a "
            "key of its own: cursor on the row, NUM -. In testing."),
        buttonFor("Blinkers: right", [] { vhx::blinkers(2); }).explain("As the left one. In testing."),
        buttonFor("Blinkers: hazards", [] { vhx::blinkers(3); }).explain(
            "Both sides at once, by the car's own hazard light. A car without one lets left and right take turns; the log says which it is. They "
            "stay on when you get out, until you press the row again in the same car. In testing."),
        buttonFor("Lights by the game", [] {
            withVehicle(true, [](Vehicle v) { VEHICLE::SET_VEHICLE_LIGHTS(v, 0); });
        }).explain("The game switches the lights of your vehicle on and off again as it sees fit."),
        headline("Radio"),
        outOfReach("Radio: choose station / off").explain(
            "Not possible yet. The call that was tried (0xBB4785FF35F169D8) does tune a car's radio, but it wants the name "
            "of a weighted list of stations, not of one station: that is why the game refused every station. The calls "
            "that take one station want a whole block of settings, which is too risky to try. On and off is below."),
        lab(buttonFor("Radio: turn on", [] { radioPower(true); }),
            "Asks the game to switch the radio on for you (0x5F757FE3CEA9DC72). The log names the state before, after and "
            "1.5 s later. In testing."),
        lab(buttonFor("Radio: turn off", [] { radioPower(false); }),
            "Asks the game to switch the radio off for you (0xCCF4C8D984F88D22). The log names the state before, after and "
            "1.5 s later. In testing."),
        lab(onOff("Radio: next track on NUM *", &vhgs::g_radioKey),
            "In a vehicle with the menu closed, NUM * jumps five minutes ahead on the station that plays (SKIP_RADIO_FORWARD, the "
            "row below), without a notification; the station index goes into the log. Lab until the log shows it works."),
        lab(buttonFor("Radio: skip forward", [] { moreRadioSkip(); }),
            "AUDIO SKIP_RADIO_FORWARD() (0x71D163DA92244226, no arguments): the game moves the station that plays 300 "
            "seconds ahead, so another track comes; it does not change the station. Logs DOES_PLAYER_VEH_HAVE_RADIO, the station index and IS_RADIO_RETUNING "
            "before, right after and 1.5 s later."),
    }};
    g_book.sheets[TELEPORT_P] = {"Teleport & Places", {
        headline("Places"),
        buttonFor("Undo last teleport", [] { backToLastPlace(); }).explain(
                  "Back to where you stood before the last teleport of this menu (you, or the vehicle you drive). "
                  "Used twice it leads there again."),
        oneOf("Place", &g_presetIndex, presetNames()).explain(
                  "35 places of the map, from the city outwards."),
        buttonFor("Go to place", [] { moreTeleportPreset(); }).explain(
                  "Teleports to the place above. The heights of the places are rounded: the ground is looked for there before it lets go."),
        buttonFor("Go to your waypoint", [] { startWaypointTeleport(); })
            .explain("Puts you at the waypoint you set on the map, and lets go of you only when the ground there has loaded. Confirmed in game "
                     "2026-12-16 (the log records the arrival at the waypoint on 5 days up to 2026-12-20)."),
        onOff("Teleport on map click", &vhgs::g_mapClickTp, [](bool on) { if (on) vhgs::mapClickRemember(); }).explain(
            "Set a waypoint on the map: as soon as the map is closed and the game runs again, you are teleported there "
            "(the same teleport as 'Go to your waypoint'). A waypoint that was already set when you switched it on is left alone. "
            "Confirmed in game 2026-12-19 (log: the map click was seen and the teleport followed)."),
        buttonFor("Get into the closest vehicle", [] { enterNearestVehicle(); })
            .explain("The closest one within 50 metres with nobody at the wheel. When every wheel is taken: the first free seat of the closest one that has any."),
        buttonFor("Visit the other character", [] { goToOtherCharacter(); })
            .explain("Takes you, with your vehicle, to a place 2.5 metres behind the other character. Not while the game keeps them off the map."),
        headline("Short moves"),
        buttonFor("Five metres ahead", [] { step(5.f, 0.f); })
            .explain("Five metres the way you face, also through a wall. On foot or with your vehicle; Undo last teleport brings you back."),
        buttonFor("Five metres up", [] { step(0.f, 5.f); }).explain("Five metres higher, also through a ceiling. If there is no floor, you fall."),
        buttonFor("Five metres down", [] { step(0.f, -5.f); })
            .explain("Five metres lower, also through a floor. Under the ground you fall out of the world: Undo last teleport brings you back."),
        oneOf("Ground teleport distance", &g_labsTeleportIndex, textsOf(kLabsTeleportNames)).explain(
            "Distance for the ground teleport below. Confirmed in game 2026-12-08."),
        buttonFor("Teleport forward onto the ground", [] { labsTeleportForward(); }).explain(
            "Moves you (or your vehicle) forward by the distance, then onto the ground if it is loaded within 40 m of "
            "that height; otherwise the height is kept. Confirmed in game 2026-12-08."),
        keptRow("Fly through everything"),
        buttonFor("Teleport to where I look", [] { vhx::teleportLook(); }).explain(
            "To the spot in the middle of your view, up to 1,000 m away, a step in front of walls and onto the ground or roof "
            "there. Undo last teleport brings you back. With a key of its own (NUM - on this row) it works with the menu closed. "
            "In testing."),
        headline("Interiors"),
        lab(buttonFor("Interior here: read id", [] { interiorReadHere(); }),
            "Read only: GET_INTERIOR_FROM_ENTITY(player), IS_VALID_INTERIOR, IS_INTERIOR_READY."),
        lab(buttonFor("Interior sets: scan here", [] { interiorSetsScan(); }),
            "Finds the interior you stand in (GET_INTERIOR_LOCATION_AND_NAMEHASH) in the local list of 687 interiors "
            "with entity sets and reads every set's state (IS_INTERIOR_ENTITY_SET_ACTIVE) into the row below and the log."),
        lab(oneOf("Interior set", &g_intSetIndex, {"scan an interior first"}),
            "Entity sets of the scanned interior with their state. Most are known only by hash."),
        risky(lab(buttonFor("Interior set: switch on/off", [] { interiorSetToggle(); }),
                  "Switches the selected set: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) or "
                  "DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE), with the game scripts' values; the state is read back "
                  "and logged. There is no refresh native, so leave and re-enter the interior if nothing changes."),
              "Story and mission scripts switch these sets themselves (furniture, damage, mission props). A switched "
              "set can hide or show a mission object, and the game may keep it until the interior reloads.",
              "Switch the selected interior entity set? Mission props can depend on it - back up the save first."),
    }};
    // 2026-12-13: the three unnamed position slots left for TRAVEL > Saved Positions (named, unlimited, kept on disk).
    g_book.sheets[TELEPORT_P].rows.push_back(headline("Saved positions"));
    g_book.sheets[TELEPORT_P].rows.push_back(opensPage("Saved Positions (named, kept on disk)", POSITIONS_P));
    g_book.sheets[TIME_P] = {"Time", {
        buttonFor("One hour later", [] { addHours(1); }).explain("Puts the game's clock forward. The minutes stay."),
        buttonFor("One hour earlier", [] { addHours(-1); }).explain("Puts the game's clock back. The minutes stay."),
        keptRow("Stop the clock"),
        keptRow("Same time as your PC"),
        oneOf("Game speed", &g_wish.clock.pace, numbersAs("x%.2f", kScales), [](int i) { if (i == 0) MISC::SET_TIME_SCALE(1.f); })
            .explain("The whole game slows down, you as well. x1.00 is normal, at x0.25 everything takes four times as long."),
        oneOf("Longer sunsets", &vhx::g_sunsetPick, {"Off", "x2", "x3", "x5"})
            .explain("From an hour before sunset until the sky is dark the game's clock runs slower, you and everybody else do not. Then it takes up "
                     "its own pace again, without a jump. A day of the game gets that much longer: rent, taxes, hunger and whatever else counts "
                     "its hours come later. Rests in a mission, while the clock stands or shows the time of your PC, and when a mod sets the pace. "
                     "In testing."),
        onOff("Longer sunrises too", &vhx::g_sunriseToo)
            .explain("The same in the morning, from shortly before sunrise until an hour after it. Needs Longer sunsets. In testing."),
    }};
    for (const DayTime& time : kDayTimes)
        g_book.sheets[TIME_P].rows.push_back(buttonFor(time.caption, [hour = time.hour] { ::vhfault::step("time-set"), CLOCK::SET_CLOCK_TIME(hour, 0, 0, FALSE); }).explain(time.help));
    g_book.sheets[WEATHER_P] = {"Weather", {
        oneOf("Weather", &g_wish.nature.sky, textsOf(kWeatherNames)).explain("The kind of weather that APPLY sets and that Weather stays like this keeps."),
        buttonFor("Set this weather", [] {
            const int sky = std::clamp(g_wish.nature.sky, 0, static_cast<int>(kWeatherNames.size()) - 1);
            weatherByButton(sky);
            notify(std::string("Weather: ") + kWeatherNames[static_cast<std::size_t>(sky)]);
        }).explain("Changes to the chosen weather at once. Later the game goes on to another one, unless Weather stays like this is on."),
        keptRow("Weather stays like this"),
        buttonFor("Let the game choose the weather", [] { weatherBack(); })
            .explain("Everything you changed here is given back: the weather, the rain and the wind."),
        oneOf("Weather widget", &vhgs::g_widget, {"Off", "In game", "In the menu", "Both"}).explain(
            "A small weather card: symbol, temperature, the weather now, what it turns into and how far (%), time and wind. In "
            "game: over the game in the corner you pick below, hidden while the menu, the pause menu or a shop is open. In the "
            "menu: on Home, in the right column. Read from the game's weather state once a second (build 1.0.2.1). "
            "The game has no temperature: it is an estimate from the in-game month, hour and sky (Miami-like values)."),
        oneOf("Widget position", &vhgs::g_widgetPos, {"Top right", "Top left", "Bottom right", "Bottom left", "By itself"}).explain(
            "Where the weather widget sits over the game (In game or Both). By itself: top left, or wherever it goes well with the other widgets."),
        oneOf("Widget units", &vhgs::g_unitPick, {"Like the game", "\xC2\xB0" "C, kph, km", "\xC2\xB0" "F, mph, miles"}).explain(
            "Units of the weather widget, the speedometer, the trip computer, the navigation widget, the session stats and "
            "the built-in Lua mods. Like the game: the game's own setting (Vice City is in the US, so it says miles)."),
        headline("Fix game weather"),
        lab(onOff("Fix game weather", &vhports::wfix::g_on, [](bool) { vhports::wfix::changed(); }),
            "Mends three faults of the game's weather, which is stuck: always early winter, and weather a mission sets "
            "stays for hours. On: the season follows your story (forward only), weather a mission left forced goes back to "
            "the cycle in free roam (20 s after a mission, 30 s after loading, 3 min otherwise), timed weather ends as the "
            "script asked (3 bytes of game code, put back when off) and weather holds more than a day ahead are cleared. "
            "Never during a mission, an activity or a loading screen; weather you set here is left alone."),
        lab(oneOf("Season", &vhports::wfix::g_seasonPick, {"Follow the story", "Early winter", "Late winter", "Early spring",
                   "Late spring", "Early summer", "Late summer", "Early autumn", "Late autumn"}),
            "Follow the story moves the season to where your story is (saves start in early winter). Or pick one and keep it. "
            "Summer and autumn bring the most rain."),
        lab(onOff("Let go of stuck weather", &vhports::wfix::g_letGo),
            "Weather a mission left forced goes back to the normal cycle in free roam."),
        lab(onOff("Timed weather ends properly", &vhports::wfix::g_timedFix),
            "A 3-byte fix in SET_WEATHER_TYPE (mov r8b,1 -> mov r8b,bl at 0x03E95141), undone when off."),
        lab(buttonFor("Weather fix: show status", [] { notify("Weather fix: " + vhports::wfix::statusText()); }),
            "Season now, the story's season, whether a script holds the weather, and what the fix did."),
        oneOf("Rain", &g_rain, textsOf(kRainNames), [](int i) { setRainLook(i); })
            .explain("Rain of its own, whatever the weather is. It shares its place with Vision filter and Night vision: one of them at a time."),
        oneOf("Wind speed", &g_wind, {"By the weather", "0 m/s", "3 m/s", "8 m/s", "12 m/s"}, [](int i) { MISC::SET_WIND_SPEED(ofTable(kWind, i)); })
            .explain("By the weather, or always the same: from no wind at all to 12 m/s, a strong breeze."),
        oneOf("Ocean waves", &vhx::g_waves, {"The game's own", "Flat", "Light (2)", "Moderate (4)", "Rough (6)", "Gale (8)", "Storm (10)", "Hurricane (12)"},
                         [](int i) { vhx::waves(i); }).explain(
            "The sea's strength on the Beaufort scale (native 0x077EC09603F21411). In testing."),
        oneOf("Water level", &vhx::g_waterLevel, {"Normal", "-5 m", "-2 m", "+1 m", "+2 m", "+3 m", "+5 m", "+10 m", "+20 m"},
                         [](int i) { vhx::waterLevel(i); }).explain(
            "Meant to raise or lower all water. Not seen working yet: on 2026-12-22 the height the game reports for the sea "
            "stayed at 2.95 m with +1 m. Normal puts it back (native 0x0E6AB09603F21411). In testing."),
        lab(oneOf("Wet roads", &vhx::g_wetRoads, {"By the weather", "Dry", "Damp", "Wet", "Soaked"}, [](int i) { vhx::wetRoads(i); }),
            "Wet or dry streets whatever the weather, until By the weather gives them back (native 0xA0A82DD5D52BBF6E)."),
        buttonFor("Water and roads: back to normal", [] { vhx::waterBack(); }).explain("The game's own waves, water level and roads."),
        lab(oneOf("Snow on the ground", &vhx::g_snowGround, {"Off", "Thin", "Thick"}),
            "The game has a snow cover of its own that it never shows. Thin lets the grass look through, Thick covers it. Far away the woods stay "
            "green. It brings a sky full of dark clouds along, without rain, and the roads stay dry. A weather that you choose yourself comes first. "
            "Never in a mission. Switch it off, and the snow is gone and the weather from before goes on."),
        lab(oneOf("Falling snow", &vhx::g_snowFalling, {"By the weather", "A few flakes", "Snowfall", "Dense snow"}),
            "Snowflakes instead of rain, whatever the weather is. Best at night, in the morning and under dark clouds. By day they are small and "
            "a little grey in front of bright snow. By the weather gives the sky back."),
        lab(onOff("Tracks in the snow", &vhx::g_snowTracks),
            "While snow lies on the ground, wheels leave tracks in it down to the bare ground: yours, those of a trailer and of the cars around "
            "you. A road that is driven on a lot gets thinner and is bare in the end. All of it fills up again, three times as fast while snow "
            "falls. No tracks under bridges, in tunnels or in a mission."),
        oneOf("Game weather list", &g_gameWeatherIndex, {"(read on the Explorer page)"}).explain(
                  "Weather types the game has loaded, read from its own table (RESEARCH > Explorer > Read the game's "
                  "weather list). Names come from matching hashes; unknown ones show as 0x..."),
        buttonFor("Apply listed weather", [] { applyGameWeather(); }).explain(
                  "SET_WEATHER_TYPE with the hash chosen above, like 'Set this weather'. Only types in the game's list are offered."),
        buttonFor("Lightning flash", [] { MISC::FORCE_LIGHTNING_FLASH(); }).explain(
            "FORCE_LIGHTNING_FLASH: the sky lights up for a moment and it thunders. By day you mostly hear it; there is no "
            "bolt. For a bolt use the row below."),
        buttonFor("Lightning strike (where I look)", [] { lightningStrike(); }).explain(
            "A real bolt (_FORCE_LIGHTNING_FLASH_AT_COORDS) on the spot in the middle of your view, at least 15 m away from "
            "you; looking at the sky puts it 30 m ahead. It can blow things up and set them on fire. Confirmed in game "
            "2026-12-17."),
    }};
    auto& skyRows = g_book.sheets[WEATHER_P].rows;  // a row whose values are not measured yet is not there at all
    skyRows.erase(std::remove_if(skyRows.begin(), skyRows.end(), [](const MenuRow& r) { return !vhx::rowOffered(vhui::stripLabView(r.caption)); }), skyRows.end());
    g_book.sheets[WORLD_P] = {"World & Traffic", {
        oneOf("Traffic", &g_wish.streets.cars, numbersAs("x%.2f", kDensity))
            .explain("How many vehicles the game puts on the streets: x1.00 is its own number, x0.00 none, x2.00 twice as many."),
        oneOf("Pedestrians", &g_wish.streets.walkers, numbersAs("x%.2f", kDensity))
            .explain("How many people the game sends on foot: x1.00 is its own number, x0.00 none, x2.00 twice as many."),
        lab(oneOf("Parked cars", &vhgs::g_densPick[1], {"Game's own", "x0 (none)", "x0.25", "x0.5", "x0.75", "x1.25", "x1.5"}, [](int) { vhgs::densityChanged(1); }),
            "Scales the game's parked-car density live, on top of Traffic: the game's density getter (0x04F566A0) reads a value "
            "the menu keeps at the game's own value times this factor, so missions that clear the streets still do. 'Game's own' "
            "puts the getter back. Lower values can help the frame rate in dense areas. On VODKA the getter is VODKA's own (its "
            "traffic density slider), so the factor goes through the game's per-frame native instead, as Traffic does."),
        lab(oneOf("Scenario people", &vhgs::g_densPick[0], {"Game's own", "x0 (none)", "x0.25", "x0.5", "x0.75", "x1.25", "x1.5"}, [](int) { vhgs::densityChanged(0); }),
            "Scales the people the game places in scenes (sitting, working, chatting; getter 0x000E9F40), as Parked cars "
            "does. Pedestrians above scales walking people."),
        keptRow("Rails without trains"),
        keptRow("Water without boats"),
        keptRow("People run away"),
        onOff("Change gravity", &g_gravityOn, [](bool on) {
                if (on && !g_wish.nature.pull) g_wish.nature.pull = 1;
                gravityChanged();
            }).explain(
            "ON uses the value and the target of the next two rows, OFF is the game's own gravity. Confirmed in game 2026-12-23."),
        oneOf("Gravity", &g_wish.nature.pull, textsOf(kGravity), [](int) { gravityChanged(); })
            .explain("How strongly things fall while Change gravity is ON. These are the game's four levels (SET_GRAVITY_LEVEL 0 to 3). The level alone changed neither your own "
                     "fall nor that of a car (measured on 2026-12-22), so the menu holds you and falling vehicles up. With None a little weight is left, so that "
                     "everything comes down again."),
        oneOf("Gravity for", &g_gravityFor, {"Everyone", "Only you", "Only the world"}, [](int) { gravityChanged(); }).explain(
            "Everyone: you and the vehicles within 80 m fall more slowly. Only you: the world stays normal, you (or the vehicle you drive) "
            "are held up while in the air. Only the world: the vehicles around you, but not yours. Other people on foot fall "
            "as always. Confirmed in game 2026-12-23."),
        buttonFor("Clear the area (50 m)", [] { clearAreaNow(); })
            .explain("Takes the people and vehicles around you away, once. What stays: your own vehicle and the last one you drove, your bodyguards, the other character, what a mod "
                     "brought and the characters of a story mission. The street fills again by itself. Until 2026-12-22 it did nothing, because the game's own call "
                     "spares its people. In testing."),
        buttonFor("Explosion ahead", [] { blastAhead(); }).explain("A grenade's explosion 12 metres in front of you, with its noise and its shake."),
        onOff("Show the whole map (fog hidden)", &g_hideFog, [](bool on) {
                if (!on) vh::invoke<void>(0x1B95E258670B3C14ull, FALSE);
            }).explain("MAP SET_MINIMAP_HIDE_FOW 0x1B95E258670B3C14(TRUE) every 2 s: the pause map and the minimap show everything without "
            "revealing it in the save. Off gives the fog back."),
        risky(confirmed(buttonFor("Reveal the whole map", [] { labsStartMapReveal(); }).explain(
            "Clears the map's fog of war cell by cell: SET_MINIMAP_FOW_REVEAL_COORDINATE with map hash 0x36548962 on a 128 m "
            "grid, skipping cells 0x7F9AA9034D23A7FB reports as revealed. Spread over several seconds (200 cells per frame). "
            "Probably permanent in the save. Confirmed in game 2026-12-08."),
            "Reveal the whole map? This is probably permanent in the save."),
            "Map discovery is saved; places the story would reveal step by step are open from now on."),
    }};
    g_book.sheets[MISC_P] = {"Display", {
        headline("On screen"),
        onOff("Coordinates on screen", &g_wish.screen.place).explain("Shows where you or your vehicle are: the three numbers of the game's map."),
        onOff("Speedometer", &g_wish.screen.dial)
            .explain("A round gauge at the bottom while you drive. The ring fills with your speed up to the top speed of this car (the game has no known native for engine revs or "
                     "the gear), the speed itself stands in the middle. Two small arcs show fuel (left) and repair (right), a NOS badge nitrous (blue while it "
                     "burns), and cruise control stands right above it. Units as in WORLD > Time & weather > Widget units. It is hidden while the menu, the pause menu or a shop "
                     "is open. When somebody else drives you it stays away, and so do navigation, rear view and reversing camera."),
        oneOf("Speedometer look", &vhgs::g_speedoLook, {"Gauge (in a vehicle)", "Simple line (always)"}).explain(
            "Gauge: the round dial, only in a vehicle. Simple line: the old one-line speed, on foot too."),
        oneOf("Speedometer position", &vhgs::g_speedoPos, {"Bottom right", "Bottom centre", "Right, middle"}).explain(
            "Where the gauge sits."),
        onOff("Cruise control keys", &vhgs::g_cruiseKeys).explain(
            "With the menu closed, in a vehicle: NUM 9 holds the speed you drive at (from 20 kph / 15 mph on), NUM + and "
            "NUM - change it by 10 while it holds. Braking (S or Space), leaving the car, a crash, a stopped engine or an empty "
            "tank turn it off; W lets you go faster, letting go returns to the set speed. Shown inside the speedometer, never as a "
            "notification. Better Life's own cruise control stands aside while these keys are on."),
        buttonFor("Cruise control on / off", [] { vhgs::cruiseToggle(); }).explain(
            "The same as NUM 9. What it says stands on the screen when the menu is closed."),
        onOff("Trip computer (NUM 3)", &vhgs::g_tripOn).explain(
            "Inside the speedometer, in the pill under the speed while the cruise control is off: NUM 3 steps through trip "
            "distance, average speed, driving time and range; NUM 3 held for a second starts a new trip. Counted from the "
            "vehicle's speed five times a second, only while it moves. Range is an estimate (distance per fuel used since "
            "the fuel was last higher); the game has no consumption value."),
        oneOf("Trip computer widget", &vhgs::g_tripWidget, {"Off", "Small", "Large"}, [](int) { vhgs::standsAgain(); }).explain(
            "The trip computer beside the speedometer, straight on the game without a card. Small: one value, NUM 3 steps through them. Large: distance, average "
            "speed, driving time and range at once. NUM 3 held for a second starts a new trip. While it is on, the speedometer leaves its own trip line out. Only "
            "while you drive yourself. Looks, size, opacity and place in Arrange widgets. In testing."),
        oneOf("Navigation widget", &vhgs::g_navWidget, {"Off", "On"}).explain(
            "A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing badge, the "
            "distance to it, the instruction and the distance left, a small arrow that points where the road takes you (in "
            "a vehicle from the car's nose) and a bar that fills as the turn comes closer; the time to the waypoint or the "
            "turn after it on the right. The route is the game's own, read from its GPS data (a fixed read path, a few "
            "times a second, at most 256 points); it is there within moments of setting the waypoint. Without a route: "
            "the direct distance. In testing. Dark glass a little denser by day, white text with a soft rim. The arrow "
            "moves every frame, worked out from the copied route; nothing without a waypoint."),
        oneOf("Navigation look", &vhgs::g_navLook, {"Banner", "Bar", "Card"}, [](int) { vhgs::standsAgain(); }).explain(
            "Banner: as before, on a card of its own. Bar: a quiet line at the top, under the compass. Card: small, at the bottom in the middle. Bar and card stand straight on "
            "the game with a soft shadow and show everything at once: the next turn and how close it is, the one after it, the distance left and the time. A "
            "navigation you have put somewhere yourself stays there; R in Arrange widgets puts it back. In testing."),
        oneOf("Story meters widget", &vhgs::g_meters, {"Off", "When a value changes", "Always"}).explain(
            "Three bars: Jason & Lucia's relationship (0 to 100) and the criminal profile of each (Psycho, Violent, Hardened, "
            "Professional; the score runs from -100 to +10). When a value changes: shown for 6 s, the moved bar's name green "
            "(up) or red (down). The game's own story values, read once a second, nothing written; the log has each change. In "
            "testing."),
        onOff("Mod meters widget", &vhgs::g_modMeters).explain(
            "Bars that Lua mods set, up to six, in a box of their own: hunger, thirst and rest of Better Life's Needs. Only for whoever has the Status "
            "widget off: while that is on it shows the same bars and this box stays away. Under 25 % a bar turns amber, under 10 % red. Looks, size, opacity and place in Arrange "
            "widgets. In testing."),
        onOff("Status widget", &vhgs::g_status).explain(
            "Your character's state in one place: health, stamina and focus from the game, then the bars of the mods "
            "(hunger, thirst and rest from Needs), and small marks for what is bad or good right now. Made to stand in for "
            "the game's own HUD when you hide that. Armour while you wear a vest (in testing). Looks, size, opacity and place in "
            "Arrange widgets. In testing."),
        oneOf("Wanted widget", &vhgs::g_wantedWidget, {"Off", "While wanted", "Always"}).explain(
            "The police stars, a bar that fills on the way to the next star (the game's own wanted score) and what the police "
            "know: red and breathing while officers are after you, amber while they only look for you, an eye when someone "
            "saw you. Made to stand in for the game's own stars when you hide its HUD. With Police Supremacy also four symbols, with or "
            "without stars: whether they know your face, your clothes, your car, and whether a camera filmed you. Faint: no; amber: yes; "
            "red: and it fits you right now. Its row Show what they know hides them. Looks, size, opacity and place in "
            "Arrange widgets. In testing."),
        lab(oneOf("Police sight", &vhgs::g_policeSight, {"Off", "On"}),
            "The card of the Wanted widget also shows, with no star yet, whether an officer near you sees you: grey eye, somebody is near but "
            "does not look; coloured eye with a bar that fills, you are in view. Without a star it is reckoned from a clear line and "
            "where they face; with a star the game itself says it."),
        oneOf("Weapon widget", &vhgs::g_weaponWidget, {"Off", "While a gun is in hand", "Always"}).explain(
            "The gun in your hand: name, class, calibre and fire mode, the rounds in the magazine, the spare ones and a bar for "
            "the magazine (amber from a quarter down, red when it is empty). Stands in for the game's own ammunition display when "
            "you hide its HUD. Looks, size, opacity and place in Arrange widgets. In testing."),
        oneOf("Crosshair", &vhgs::g_crosshair, {"Off", "While the game's HUD is hidden", "Always"}).explain(
            "The game draws its crosshair in the same layer as the rest of its HUD: hide that and the crosshair is gone as well. "
            "This one stands in for it while you aim, and turns red over someone who fights you. Hide all widgets does not "
            "touch it. In testing."),
        oneOf("Crosshair look", &vhgs::g_crosshairLook, {"Dot", "Cross", "Cross and dot", "Circle and dot"}).explain(
            "What the menu's own crosshair looks like."),
        oneOf("Crosshair size", &vhgs::g_crosshairSize, {"Small", "Medium", "Large"}).explain(
            "How big the menu's own crosshair is."),
        oneOf("Status widget layout", &vhgs::g_statusLayout, {"Rows", "Compact", "Rings", "Icon row", "Slim bars"}).explain(
            "Rows: symbol, name, number and bar. Compact: symbol and bar in two columns. Rings: one ring per value. Icon row: "
            "small round symbols side by side without a card, each with a ring as full as its value, the way roleplay servers show needs. "
            "Slim bars: the same without a card as short bars, one under the other."),
        onOff("Status widget: hide full values", &vhgs::g_statusHideFull).explain(
            "Leaves out every value that is full. The screen stays empty while all is well, and a symbol appears when something drops."),
        oneOf("Skin for all widgets", &g_skinAll, vhwlook::lookNames(), [](int i) { vhgs::designAll(i); }).explain(
            "Gives every widget the same look in one step. Modern: night blue with cyan, a fine rim, larger numbers and signs for the values; new players start with it. Glass: thin see-through cards that hide little of the game. Pulse: deep "
            "glass with a fine rim, pink to orange blends and large narrow figures. Slate: as the shop windows and conversations, in the menu's colours, on a "
            "thin ground; weather, speedometer, status, wanted level, weapon, compass and minimap keep the look they have (Slate since 2026-12-26, in testing). Each widget "
            "can still get its own look, size and opacity in Arrange widgets; the older looks all stay."),
        buttonFor("Back to the designs I had", [] { vhgs::designsBack(); }).explain(
            "Takes back every look that was changed since you opened SETTINGS > Designs: those of the single widgets, of the menu, the "
            "messages and the pause page. Where the widgets stand, their size and their opacity stay as they are."),
        buttonFor("Arrange widgets on the screen", [] { arrangeStart(); }).explain(
            "Shows every widget that is on with a frame instead of the menu (all of them when none is on). Drag one with the mouse to move it. Click one and a panel "
            "opens at its edge: opacity (20 to 100 %), size (60 to 160 %) and the designs: VINCO, Game dark (like the "
            "game's turn banner), Game light (like its minimap and message cards), No background, Glass, Pulse, Modern and, for most, Slate. A widget "
            "snaps to the edges, the middle and other widgets; hold ALT to place it freely. + / - also change the "
            "size, R puts the one under the mouse back, ENTER or F4 keeps, ESC cancels. Kept in VINCO_Widgets.ini beside "
            "the menu (keep it when you update). Designs and opacity since 2026-12-21, in testing."),
        onOff("Clean recording mode", &g_cleanMode, [](bool on) {
                logLine(on ? "VINCO: clean recording mode ON" : "VINCO: clean recording mode OFF");
            }).explain(
            "For screenshots and videos: with the menu closed nothing VINCO draws is on screen - no widgets, no position, "
            "no Lua mod shapes or arrows, no notifications (they still go into the log). Opening the menu shows the menu "
            "as usual. The key below switches it without opening the menu. Not kept after a restart on purpose. In testing."),
        onOff("Hide the game's HUD", &g_hideGameHud, [](bool on) { hideGamePhase(30, on, &g_hideGameHud, "HUD"); }).explain(
            "The game's own HUD phase is not drawn while this is ON (render phase 30 is left out; the game is "
            "only changed while a phase is hidden). The pause menu, the map, shops, the weapon wheel and scenes are drawn in the "
            "same phase: it comes back by itself while one of them is open. Game build 1.0.2.1 only. Subtitles: while the "
            "game plays a conversation the HUD is drawn, so they are seen. The game's minimap goes with it: the game draws that only together with its HUD. Both are back in missions, and when you die. Never kept after a restart. If the picture breaks, switch it OFF. In testing."),
        onOff("No value twice", &vhgs::g_onceOnly).explain(
            "Health, stamina, focus, armour, the stars and the gun stand on the screen once only: while the game's own HUD is up, ours leave them out, and the Status widget shows only what the game does not have, such as food, drink and sleep. Hide the game's HUD, and ours are there. OFF: both. In testing."),
        onOff("Hide the game's minimap", &g_hideGameRadar, [](bool on) { hideGamePhase(2, on, &g_hideGameRadar, "minimap"); }).explain(
            "The game's radar phase (render phase 2) is not drawn while this is ON. Same method and limits as the row "
            "above. It may leave an empty frame where the minimap was. It is back in missions and when you die. Never kept after a restart. In testing."),
        oneOf("Clean recording key", &g_cleanKey, {"Off", "Pause", "Scroll Lock", "End"}).explain(
            "Switches Clean recording mode on and off, also with the menu closed. Off by default; the choice is kept."),
        onOff("Hide all widgets", &vhgs::g_widgetsHidden).explain(
            "Takes every widget off the screen at once - weather, speedometer (and cruise control), navigation banner and "
            "story meters - for screenshots, videos or a clean screen. Their own settings stay as they are; OFF brings "
            "them all back. Route arrows belong to the Lua mod Better Life: switch them off there."),
        buttonFor("Put all in order", [] { vhgs::orderPlaces(), vhgs::savePlaces(), notify("Widgets: all in order"); }).explain(
            "Every widget goes to the place it has by itself: compass, rear view and stars at the top in the middle, money, weapon and finds on the right, "
            "weather and clock on the left, the map and the status at the bottom left, the next turn at the bottom in the middle, the speedometer on the "
            "right. Nothing covers anything, and what is switched off leaves no hole. Sizes, opacity and looks stay as they are. In testing."),
        buttonFor("Put all widgets back", [] { vhgs::resetPlaces(); notify("Widgets: all back at their default places and sizes"); }).explain(
            "Every widget back at its default place, at 100 % size and opacity and in the VINCO design (corner and "
            "position choices count again)."),
        buttonFor("Note your position", [] {
            const Entity e = mover();
            if (!e.valid()) return;
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE);
            char text[96];
            snprintf(text, sizeof(text), "Position %.2f %.2f %.2f", at.x, at.y, at.z);
            notify(text);
        }).explain("Tells you where you or your vehicle are, in metres with two decimals, and writes it into the log."),
        headline("Camera"),
        onOff("First-person view", &g_firstPerson, [](bool on) { _UNNAMED::_0xF800DCFF50A3EC2B(on ? TRUE : FALSE); }).explain(
            "0xF800DCFF50A3EC2B(TRUE) once when switched ON, (FALSE) when OFF. Confirmed in game."),
        onOff("Freecam", &g_freecam, [](bool on) {
                if (on) freecamStart();
                else if (g_ghost) ghostSet(false);
                else freecamStop("off");
            }).explain(
            "A script camera you fly (CREATE_CAMERA DEFAULT_SCRIPTED_CAMERA, then _FLY_CAMERA; RENDER_SCRIPT_CAMS). With the "
            "menu closed: W/A/S/D, Space or E up, Ctrl or Q down, Shift x4, Alt x0.25, Z/X zoom; the mouse turns it. Your "
            "character stays frozen where it was. If the camera does not render within 0.4 s, it flies with your "
            "character instead (no-clip) and puts it back on exit. Confirmed in game 2026-12-19 (VODKA)."),
        onOff("Ghost observer", &g_ghost, [](bool on) { ghostSet(on); }).explain(
            "Freeze, invisible, everyone and the police ignore you, freecam on - one switch. OFF gives each row back the "
            "state it had before. Confirmed in game 2026-12-19 (VODKA)."),
        oneOf("Field of view (game camera)", &vhgs::g_fovPick, {"Normal", "+10%", "+20%", "+30%", "+40%", "+60%"},
                   [](int i) { vhgs::fovPicked(i); }).explain(
            "Widens the game's own camera lens, on foot and in vehicles, eased in and out. One instruction of the game (the "
            "camera's view-angle store at 0x053AFAC5) jumps to a small stub of the menu that widens only the final frame. "
            "Cutscenes are widened as well. Normal lets the values pass unchanged. It switches the script-camera row below off. "
            "Confirmed in game 2026-12-20."),
        oneOf("Wide field of view", &g_wideFov, {"Off", "+10%", "+25%", "+40%", "+60%"}, [](int i) { if (!i) fovRelease(); }).explain(
            "The game has no native for the gameplay camera's FOV, so a script camera takes its place every frame: where "
            "the gameplay camera is, turned the same way, with a wider lens (the view's width x1.1 to x1.6). It steps "
            "aside while the freecam runs. Cutscenes may take the camera back: switch it OFF and ON again then. Confirmed in game 2026-12-22."),
        onOff("No idle camera", &vhgame::g_noIdle, [](bool on) { vhgame::idleRow(on); }).explain(
            "After about 50 seconds without a key the game films you from outside, with black bars and without its display. On: the view "
            "stays with you, and an idle camera that runs already ends at once. Off: as the game has it. Cutscenes and the cinema camera "
            "you call yourself in a car are not touched. Confirmed in game 2026-12-22."),
        buttonFor("Stop camera shake", [] { CAM::STOP_GAMEPLAY_CAM_SHAKING(TRUE); }).explain("Ends a shaking of the game's camera at once."),
        headline("Screen filters"),
        oneOf("Vision filter", &g_visionMode, {"Off", "Tactical night vision", "Night vision grade", "Full bright (+2 EV)"},
                   [](int i) { moreSetVision(i); }).explain(
            "GRAPHICS 0xDF6B189FEBC2F881(timecycle hash) + SET_TIMECYCLE_MODIFIER_STRENGTH(1.0), vision modes 1-3; Off clears "
            "the timecycle modifier. Confirmed in game 2026-12-20."),
        lab(onOff("Night vision", &g_labs.nightVision, [](bool on) { labsSetNightVision(on); }),
            "The green picture of the game's night vision goggles (its screen look EquipmentNightVision). Seen in game in the test run of "
            "2026-12-22, by day: bright green, dark at the edges. This build has no working night vision effect of its own, so nothing "
            "else changes. It shares its place with Vision filter and Rain: one of them at a time. OFF clears the "
            "screen filter."),
        buttonFor("Remove the screen filter", [] { GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(); })
            .explain("Takes the colours away that a scene of the game or a row of this page has laid over the picture."),
        onOff("Vignette and screen effects off", &g_noScreenEffects, [](bool on) { g_noFxLastIndex = -2; if (on) tickNoScreenEffects(); }).explain(
            "Every 0.5 s clears the timecycle modifier the game's scripts set (darker or tinted screen, CLEAR_TIMECYCLE_"
            "MODIFIER) and stops the animated screen effects (ANIMPOSTFX_STOP_ALL: blur, flashes, the wasted and "
            "drunk looks). Waits while Vision or Night vision is on. The weather's own dark screen "
            "edges are no modifier: VODKA's F10 menu has Vignette and Dark screen edges for those. The log says "
            "which modifier was cleared. Confirmed in game 2026-12-22."),
    }};

    g_book.sheets[VEHICLE_HANGAR_P] = {"Vehicle Hangar", {buttonFor("Open the vehicle model catalogue", [] {})}};
    g_book.sheets[NPC_LIBRARY_P] = {"NPC Library", {buttonFor("Open the NPC model catalogue", [] {})}};
    g_book.sheets[ANIMAL_LIBRARY_P] = {"Animal Library", {buttonFor("Open the animal model catalogue", [] {})}};
    g_book.sheets[CANDIDATES_P] = {"Discovery Candidates", {buttonFor("Review discovered models before library import", [] {})}};
    g_book.sheets[PROP_LIBRARY_P] = {"Prop Library", {buttonFor("Open the prop model catalogue", [] {})}};
    g_book.sheets[WEAPON_LIBRARY_P] = {"Weapon Library", {buttonFor("Select a weapon to inspect or equip if already owned", [] {})}};
    g_book.sheets[CLOTHING_LIBRARY_P] = {"Clothing Library", {buttonFor("Select a clothing item to inspect it", [] {})}};
    g_book.sheets[LOGGER_P] = {"Discovery Logger", {
        buttonFor("Open the model inspector", [] { vstudio::openInspect(0); }).explain(
                  "One screen for the people, animals and props of the libraries: the list on the left (NO NAME ONLY keeps "
                  "the models that still show a key), the model in the middle, what is known about it and NAME IT on the "
                  "right. With Labs and spawning on, LIVE puts the chosen model into the world in front of you, frozen, and a "
                  "camera circles it (arrow keys, Z / X); it is removed when you pick another one or leave."),
        onOff("Background Discovery Logger", &g_loggerToggle, [](bool on) {
            if (!g_loggerReady) {
                g_loggerToggle = false;
                return notify("Discovery Logger is unavailable; see the VINCOHook log (VINCO/logs)");
            }
            g_catalogLogger->SetEnabled(on);
            g_nextDiscoveryScan = 0;
            notify(on ? "Discovery Logger ON" : "Discovery Logger OFF - data flushed; scanner idle");
        }),
        oneOf("Scan interval", &g_scanIntervalIndex, textsOf(kScanIntervalNames), [](int) {
            g_nextDiscoveryScan = 0;
        }),
        buttonFor("Scan now (requires logger ON)", [] {
            if (!g_loggerReady || !g_catalogLogger || !g_loggerToggle || !g_catalogLogger->IsEnabled())
                return notify("Turn the Discovery Logger ON before a manual scan");
            scanDiscovery(true);
            refreshCatalogPages();
            notify("Manual discovery scan complete - see diagnostics below");
        }),
        opensPage("Review discovery candidates", CANDIDATES_P),
        onOff("Raw native diagnostics", &g_rawDiagnostics),
        buttonFor("Run nearby-native layout probe", [] { runLayoutProbe(); }),
        oneOf("Nearby buffer layout", &g_layoutIndex, {"H2/S2 (0.3.4)", "H1/S2 (GTA V)"}, [](int) {
            g_nextDiscoveryScan = 0;
            notify(std::string("Nearby buffer layout: ") + vhdiscovery::layoutByIndex(g_layoutIndex).name);
        }),
        onOff("Separate animals (IS_PED_HUMAN)", &g_separateAnimals),
        onOff("Read model traits (sex, seats)", &g_readTraits),
        oneOf("Max. plausible distance", &g_maxDistanceIndex, textsOf(kMaxDistanceNames)),
        oneOf("Repeated after", &g_repeatedIndex, textsOf(kRepeatedNames), [](int) { applyCandidateThresholds(); }),
        oneOf("Validated after", &g_validatedIndex, textsOf(kValidatedNames), [](int) { applyCandidateThresholds(); }),
        oneOf("Validated needs", &g_distinctIndex, textsOf(kDistinctNames), [](int) { applyCandidateThresholds(); }),
        lab(onOff("Prop sweep (find props without aiming)", &g_propSweep),
            "Every scan casts 24 line probes around you (up to 40 m, the fan turns a little each scan) and records every "
            "object they hit, so props are found while you walk or drive, not only when you aim at them. Same probe as "
            "Impact effect (confirmed in game). The scan line in the Discovery log counts rays, hits and props. "
            "Not yet tested in game."),
        outOfReach("Full object-pool scan unavailable: no verified object iterator (the sweep above covers what the rays hit)"),
        buttonFor("Refresh model libraries", [] { refreshCatalogPages(); notify("Model libraries refreshed"); }),
        buttonFor("Reload model-name dictionary", [] {
            if (!g_catalogLogger || !g_catalogLogger->ReloadNameMap()) return notify("Model-name dictionary could not be loaded");
            refreshCatalogPages();
            const int named = refreshCandidateNames();
            notify("Model-name dictionary reloaded; old records upgraded, " + std::to_string(named) + " candidates named");
        }),
        buttonFor("Reload thumbnail index", [] { notify(loadThumbIndex()); }),
        buttonFor("Flush catalogue to disk", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            g_catalogLogger->RequestFlush(); notify("Catalogue flush requested");
        }),
        buttonFor("Show discovery statistics", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            char b[160];
            snprintf(b, sizeof(b), "Models %llu | Vehicles %llu | NPCs %llu | Props %llu",
                     static_cast<unsigned long long>(g_catalogLogger->Count()),
                     static_cast<unsigned long long>(g_catalogLogger->Count("vehicle")),
                     static_cast<unsigned long long>(g_catalogLogger->Count("ped")),
                     static_cast<unsigned long long>(g_catalogLogger->Count("object")));
            notify(b);
        }),
        buttonFor("Show catalogue folder", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            const std::filesystem::path folder = g_catalogLogger->Directory();
            if (folder.empty()) return notify("Logger path not ready");
            const std::string text = utf8Path(folder);
            notify(text.empty() ? "Could not convert catalogue folder path" : "Catalogue folder: " + text);
        }),
        buttonFor("Prop Library: add the dictionary's props", [] { importDictionaryProps(); }).explain(
            "The scan reads only the ped and vehicle lists, so props never turn up as candidates. This adds the named props "
            "of the model-name dictionary (VINCO_ModelNames.tsv, 64-bit spawn keys) to the Prop Library. Existing "
            "entries stay unchanged; nothing is spawned."),
    }};
    for (MenuRow& item : g_book.sheets[LOGGER_P].rows) {
        if (item.caption == "Raw native diagnostics")
            item.help = "Shows the first raw buffer cells of each nearby native call and writes them to VINCO/logs/VINCO_Discovery_<date>_<time>.log (rate limited).";
        else if (item.caption == "Run nearby-native layout probe")
            item.help = "Calls each nearby native 3x (zero / canary / canary header) in a guard-page buffer and validates both layouts. Diagnostic only.";
        else if (item.caption == "Nearby buffer layout")
            item.help = "Switch ONLY after the probe showed valid entities for the other layout. Nothing is switched automatically.";
        else if (item.caption == "Separate animals (IS_PED_HUMAN)")
            item.help = "Non-human peds go to the Animal category. IS_PED_HUMAN is only corroborated: check the counts below.";
        else if (item.caption == "Read model traits (sex, seats)")
            item.help = "Once per model and session the scan reads traits from the live entity: IS_PED_MALE for peds, "
                                "GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS + 1 for vehicles (both only corroborated). Model-hash natives "
                                "such as IS_THIS_MODEL_A_BOAT are not called: their argument width is unverified on this build.";
        else if (item.caption == "Reload thumbnail index")
            item.help = "Reads VINCO_Thumbs.tsv (entity_type, model_id_kind, model_hash, page, tile) beside the catalog. "
                               "Pages are thumbs/<type>_<page>.png, 1024 px, 4 x 7 tiles of 240 x 135. Without an entry the "
                               "preview slot stays empty; at most 3 pages stay decoded.";
        else if (item.caption == "Max. plausible distance")
            item.help = "Nearby results farther from the player than this are rejected as implausible (wrong layout guard).";
        else if (item.caption == "Repeated after" || item.caption == "Validated after" || item.caption == "Validated needs")
            item.help = "Candidate thresholds: distinct scan passes (and individuals) a model needs before it counts as stable.";
    }
    g_book.sheets[CASH_P] = {"Cash & Banking", {
        oneOf("Cash amount", &g_cashAmountIndex, textsOf(kCashAmountNames)),
        risky(confirmed(buttonFor("Add cash to wallet (game inventory)", [] {
            notify(vinco::ledger::wallet(kCashAmounts[std::clamp(g_cashAmountIndex, 0, 4)]).text);
        }), "Add the selected cash amount to your wallet? This changes the save."),
            "The money stays in the save; prices, rewards and story balance are not adjusted for it."),
        buttonFor("Read cash, bank and stash", [] { notify(vinco::ledger::balancesText()); }).explain(
                  "Calls the game's own read-only getters for cash, bank, stash and total (no arguments; each one's code "
                  "bytes are checked first, and that it reads the local player). Nothing is changed."),
        buttonFor("Read wallet balance", [] { notify(vinco::ledger::walletText()); }).explain(
                  "Reads the cash balance with the game's own balance function (RVA 0x00B1EF00; its prologue bytes are checked "
                  "first). Read only."),
        buttonFor("Set ped money field (max $65,535, not the wallet)", [] {
            Ped player = me();
            if (!player.valid() || !ENTITY::DOES_ENTITY_EXIST(player))
                return notify("Player ped unavailable");

            // The field holds 16 bits: in game $100,000 read back as $34,464 (100000 - 65536).
            const int requested = std::min(kCashAmounts[std::clamp(g_cashAmountIndex, 0, 4)], kPedMoneyFieldMax);
            PED::SET_PED_MONEY(player, requested);

            // Full read-back for the log (the setter is void); bank balance is not touched.
            const unsigned actual = static_cast<unsigned>(PED::GET_PED_MONEY(player));
            notify("Ped money field set to $" + std::to_string(requested) + " (read-back $" + std::to_string(actual) +
                   "; wallet and bank unchanged)");
        }),
        headline("Bank account"),
        oneOf("Bank amount", &g_bankAmountIndex, textsOf(kBankAmountNames), [](int i) { if (i == 11) askBankAmount(); }).explain(
            "What the row below pays in. \"My own amount\" asks for a number; the account holds $2,000,000 at most."),
        risky(confirmed(buttonFor("Deposit to bank", [] { bankDepositConfirmed(bankAmount()); }).explain(
            "Pays the amount into the bank account (BuckMe) as a real transaction of the game, so it can be spent, withdrawn "
            "and transferred. The wallet is not charged. Only what still fits into the account is paid in; its limit grows "
            "with the story. Before the first deposit of a session your saves are copied (SETTINGS > System > Saves). "
            "The balance is read back for up to 5 s and the result shown. Save the game to keep it. "
            "Confirmed in game 2026-12-17."),
            "Deposit the chosen bank amount into the account? This changes the save and cannot be undone from the menu.", true),
            "Bank money stays in the save for good. The menu has no function that takes it out again."),
    }};
    g_book.sheets[SETTINGS_P] = {"Settings", {
        headline("Panel"),
        oneOf("Panel colours", &vhtheme::mode(), {"Dark", "Light colours", "High contrast"}, [](int) { saveTheme(); }).explain(
                  "Colour mode of this panel. Saved at once (VINCO_Theme.ini beside the menu) and used at every start."),
        oneOf("Menu look", &vhtheme::look(), {"Classic", "Studio", "Modern"}, [](int) { saveTheme(); }).explain(
                  "Switches at once, changes no row and no saved setting. Modern looks like the mod manager: the groups as tabs at the top, "
                  "the pages on the left, the game shines through. Studio has a calm column of groups on the left and the pages as a strip. "
                  "Both have bigger rows and text and catalogues that open at once. Classic is the first look. In testing."),
        oneOf("Menu skin", &vhtheme::skin(), {"Standard", "Slate"}, [](int) { saveTheme(); }).explain(
                  "The colours of the menu, on top of the look. Slate is a calm grey-green with a soft mint accent. Switches at "
                  "once and changes no row and no saved setting; it shows in the Dark colour mode. In testing."),
        oneOf("Mod library", &vhmodlib::g_mode, {"New", "Classic"}, [](int) { saveTheme(); }).explain(
                  "New: MODS shows the library, one list of every mod with search, categories, favourites and each mod's "
                  "settings in one place. Classic: MODS shows the two pages so far, Built-in and Lua scripts. Switches at once; "
                  "the same mods, switches and settings either way. In testing."),
        oneOf("Panel style", &g_panelStyle, {"Full screen", "Mini bar (left)"}, [](int) { applyPanelStyle(); }).explain(
                  "Switches at once. Full screen: this menu. Mini bar: a small bar at the left edge with the most used "
                  "functions in seven tabs, the rest of the screen stays free. Back: FULL SCREEN on the bar or NUM *; MINI "
                  "BAR at the top of this menu does the same as this row. F4 opens the design you used last."),
        onOff("Game pad drives the menu", &g_padMenu).explain(
                  "OFF by default (the menu is made for mouse and keyboard). ON: RB + d-pad left opens and closes the "
                  "menu; d-pad up and down pick a row, left and right change a value, A runs, B goes back, LB and RB "
                  "switch the page, Y pins the row to Home. While the menu is open the d-pad, A, B, X, Y and the "
                  "shoulders do not reach the game. Works with Xbox pads and with the pads the layer reads through SDL "
                  "(VODKA). In testing."),
        onOff("Mini bar: keep playing while it is open", &g_miniPlay, [](bool) { applyPanelStyle(); }).explain(
                  "ON (normal): you walk, drive and look around while the bar is open, and use it with the menu keys: NUM 8/2 "
                  "row, 4/6 value, 5 run, 7/9 tab, 0 close; there is no mouse pointer. The numpad does not reach the game "
                  "meanwhile. OFF: the mouse works on the bar and the game waits for your input, as in the full menu. Works "
                  "at once, also while the bar is open, and is saved."),
        headline("Saved settings"),
        onOff("Keep Labs and spawning unlocked", &g_unlockPersist, [](bool on) { setUnlockPersist(on); }).explain(
                  "Stays ON across game restarts until you switch it OFF here (VINCO_Unlock.ini beside the menu), "
                  "independent of saved settings: at every start Labs > Experimental features and library spawning are "
                  "switched on. Switching it OFF only forgets that; Labs and spawning stay as they are for this session."),
        buttonFor("Save current settings", [] { saveSettings(); }).explain(
                  "Writes every switch and choice of the topic pages to VINCO_Settings.ini beside the menu. At every "
                  "start they are put back once the player is in the world (a few seconds after loading), or at once with "
                  "'Load saved settings now'. Not saved: "
                  "teleport, cash, story, explorer and signal pages, and rows that can change the save (red warning). "
                  "[Lab] rows come back only while Labs is on. Confirmed in game 2026-12-12 (log: the settings were written on 4 days)."),
        buttonFor("Load saved settings now", [] { loadSettingsNow(); }).explain(
                  "Puts the saved switches and choices back at once, without a restart: after 'Reset all values', after "
                  "trying things out, or when the file was copied over while the game runs. Confirmed in game 2026-12-12 (log: "
                  "the saved values were put back on 9 days up to 2026-12-20)."),
        buttonFor("Forget saved settings", [] { forgetSettings(); }).explain(
                  "Stops the restore at start: VINCO_Settings.ini is renamed to VINCO_Settings.ini.old (kept)."),
        oneOf("Settings profile", &g_profile, {"Profile 1", "Profile 2", "Profile 3"}).explain(
                  "Three more sets of switches and choices besides the saved settings, e.g. one for driving, one for "
                  "chaos, one for screenshots. Pick one here, then SAVE or LOAD on the row below. Each is a file beside "
                  "the menu (VINCO_Profile_1.ini to _3.ini) that you can copy to another PC or give to a friend."),
        buttonFor("Save to the profile", [] { saveProfile(); }).explain(
                  "Writes every switch and choice (the same rows as Save current settings) into the profile picked above. "
                  "The saved settings at start are not changed."),
        buttonFor("Load the profile", [] { loadProfile(); }).explain(
                  "Puts the profile's switches and choices back at once. Rows that can change the save are never in a "
                  "profile; [Lab] rows come back only while Labs is on."),
        buttonFor("Undo the last settings change", [] { undoSettings(); }).explain(
                  "Before Load saved settings now, a profile, an import or a reset, the menu keeps a snapshot of every switch "
                  "and choice (VINCO_Backups, the newest 10). This puts the newest one back; press again to go one "
                  "further back. SETTINGS > About > Diagnostic centre lists them all."),
        onOff("Check for updates at start", &vhupdate::g_atStart).explain(
                  "OFF by default. ON: 30 s after you are in the game, the menu asks GitHub's public release list of VINCO "
                  "once (api.github.com) and says when a newer version is out. This check sends nothing about you or your PC - a "
                  "plain request with a generic name - and it never downloads or installs anything: you update by hand."),
        onOff("Beta channel (pre-releases)", &vhupdate::g_beta).explain(
                  "OFF by default. ON: the update check also tells you about pre-releases for testers (see BETA.md on "
                  "GitHub). Pre-releases are not finished; keep a backup of your mods folder."),
        buttonFor("Check for updates now", [] { vhupdate::ask(false); }).explain(
                  "Asks GitHub's public release list once now (the same request as at start, also with the switch off) and "
                  "says whether a newer VINCO is out. Nothing is downloaded."),
        buttonFor("Check the files again", [] { vhfiles::again(); }).explain(
                  "Compares the files of VINCO with the list that came with this version and says what is changed, missing or "
                  "added. It reads for some seconds in the background; nothing is sent, deleted or repaired. It finds damaged and "
                  "swapped files and changed mods, but not a menu that was forged as a whole: for that, compare the checksum of "
                  "the zip file with our GitHub page. The result stands in SETTINGS > About > Diagnostic centre and in the log."),
        buttonFor("Import settings (VINCO_Import.ini)", [] { importSettings(); }).explain(
                  "Reads VINCO_Import.ini beside the menu - a settings or profile file from another PC, a friend or a "
                  "guide, renamed to that name - and puts its values back at once. Rows it names that do not exist in "
                  "this version are skipped and counted. Nothing else is read."),
        buttonFor("Performance: the last minute", [] {
            const std::string& t = vhperf::g_last;
            notify(t.substr(0, t.find('\n')));
        }).explain("What the menu cost the game in the last full minute: menu ticks a second, how long the game ran between "
            "two ticks (its frame) and how often it stood over 100 ms, and what the menu took per tick. The log has a "
            "line every minute, the parts that cost most, and a line for each stall with what the menu did just before."),
        confirmed(buttonFor("Reset the session stats", [] { vhstats::resetAll(); }).explain(
            "Sets the all-time totals of the Session stats card on Home back to zero (VINCO_Stats.ini beside the menu). "
            "Keep that file when you update: without it the totals start again."), "Reset the all-time session stats?"),
        confirmed(buttonFor("Reset all values", [] { resetAllValues(); }).explain(
                            "Puts every switch and choice back to its value at game start and undoes what it changed (same "
                            "as switching each one off). Labs goes OFF unless 'Keep Labs and spawning unlocked' is ON. "
                            "Saved settings are not touched, and frozen training stays frozen."),
                  "Reset every switch and choice to its start value?", true),
        headline("Game"),
        onOff("Warn when the game saves with mods on", &g_saveWarn).explain(
                  "ON (normal): when the game starts saving (its own save-in-progress native, polled twice a second) "
                  "while Lua mods are on, a short notice says how many (since 2026-12-21 once per session, and again only "
                  "when you turned other mods on) - a save made with mods may need them to "
                  "load as it was. Each save is logged either way. "
                  "Confirmed in game 2026-12-20 (log: 9 game saves seen while Lua mods ran)."),
        oneOf("Save protection", &vhsaves::g_level, {"Off", "Ask", "Locked"}, [](int) { vhsaves::levelChanged(); }).explain(
                  "For everything that stays in your save: money, items, weapons, clothes, training, garage, map and story values. It holds for "
                  "mods too. Off (normal): nothing asks. Ask: one question before the first such change after a load. Locked: such changes are "
                  "refused and the row says why. Saved at once. In testing."),
        onOff("Mods follow your saves", &vhsaves::g_statesOn, [](bool) { vhsaves::statesChanged(); }).explain(
                  "ON (normal): VINCO keeps the data of the mods for each save of the game. After you load an older save, the mods have "
                  "their data of that save again. When it is not certain which data belongs to it, you are asked once. Saved at once. In testing."),
        oneOf("Where you start after loading", &vhback::g_mode, {"Where you saved, at once", "Where the game puts you", "Ask me (Come back here)"}, [](int) { vhback::changed(); }).explain(
                  "Where you saved (normal): VINCO keeps your place whenever the game saves. After a load, also at the start of the game, you stand there again, behind the "
                  "loading page and without a key, with the health, armour and ammunition of then. If you were driving, your car is there with its damage, dirt and open "
                  "doors and goes on as fast as it was once you see it; it is a copy when the game did not give it back, and the copy needs experimental spawning. "
                  "Where the game puts you: nothing is changed. Ask me: the mod Come back here asks for its key, as before. A save from before this version has no place yet. "
                  "Never in a mission. Needs Mods follow your saves. Saved at once. In testing."),
        opensPage("Saves", SAVES_P).explain("Shows the copies of your saves, what stays in a save, and the mods' data kept for each save."),
        opensPage("Save builder", BUILDER_P).explain("Puts money, training, weapons, garages, clothes and more into the save you are playing, from a template or part by part. "
                  "Shows first what would change and how sure it is that it stays, and copies all saves before it begins. You save it yourself in the game's menu. In testing."),
        confirmed(buttonFor("Quit game", [] { quitGame(); }).explain(
                  "Closes the game to the desktop: the game window is asked to close, and if the game still runs 10 s later it "
                  "is ended. Never while the game is saving. Unsaved progress is lost - save first."),
                  "Quit the game now? Unsaved progress is lost.", true),
        headline("DualSense"),
        lab(onOff("DualSense: light bar", &vhx::g_padLight),
            "The light of a PlayStation 5 pad says what goes on: red and blue in turn while you are wanted, red when you are badly hurt, else your colour. It goes to the pad "
            "through the game's layer, together with the vibration, and never touches what you press. As before when you switch it off, while the menu is open and when you leave the game. "
            "Nobody has tried it on a pad yet. Other pads get nothing."),
        lab(oneOf("DualSense: your colour", &vhx::g_padColour, vhx::padColourNames()), "The colour of the light bar while nothing else goes on."),
        lab(oneOf("DualSense: brightness", &vhx::g_padBright, {"Low", "Medium", "Full"}), "How bright the light bar shines, for all its colours."),
        lab(onOff("DualSense: red and blue while wanted", &vhx::g_padWanted), "Half a second each, never faster. Switch it off when flashing lights do you harm."),
        lab(onOff("DualSense: red when badly hurt", &vhx::g_padHurt), "Below a third of your health. It does not flash."),
        lab(onOff("DualSense: triggers", &vhx::g_padTriggers),
            "The triggers of a PlayStation 5 pad push back: brake and accelerator at the wheel, a click at the shot of a gun. A vibration of the game always goes first, so a change "
            "waits until it is over. Free again when you switch it off, while the menu is open and when you leave the game; should the game be killed, switch the pad off and on. "
            "Nobody has tried it on a pad yet. Other pads get nothing."),
        lab(oneOf("DualSense: brake and accelerator", &vhx::g_padPedals, {"Off", "Weak", "Medium", "Strong"}), "How much they push back while you drive. The brake is the harder one."),
        lab(oneOf("DualSense: click of a gun", &vhx::g_padGun, {"Off", "Weak", "Medium", "Strong"}), "The right trigger gives way in the middle, where the shot falls. For guns with a magazine, on foot."),
        lab(onOff("DualSense: soft when empty", &vhx::g_padEmpty), "Without a round in the magazine the click is gone and the trigger is soft."),
        vhx::padSaysRow().explain("Which pad is there and whether light and triggers work on it. Only a DualSense or a DualSense Edge has them, by cable or by Bluetooth, when the layer reads it as one. "
                                  "It is filled in while one of the two switches is on."),
        headline("Spawning"),
        onOff("Enable experimental library spawning", &g_allowLibrarySpawn, [](bool) { g_spawnSaid = true; }),
        buttonFor("Spawn a copy of my vehicle", [] { spawnCopyOfMyVehicle(); }).explain(
                  "Same experimental spawn path as the libraries (needs the switch above), with the model of the vehicle "
                  "you sit in, 6 m ahead. The new entity is remembered for the delete row below."),
        buttonFor("Spawn the last one again", [] { spawnLastAgain(); }).explain(
                  "Spawns the last vehicle, person, animal or prop you spawned from a catalogue once more, the same way "
                  "(with Spawn and get in you are seated again). Needs the experimental spawning switch above. In testing."),
        buttonFor("List my spawned entities", [] { notify(mySpawnsText()); }).explain(
                  "Entities this menu spawned in this session, and whether they still exist."),
        confirmed(lab(buttonFor("Delete my spawned entities", [] { deleteMySpawns(); }),
            "DELETE_ENTITY (1 cell) with a pointer to each remembered entity, the convention of earlier GTA titles - "
            "not confirmed for VI; DOES_ENTITY_EXIST is read back and logged. Only entities this menu spawned."),
            "Delete every entity this menu spawned in this session?", true),
        headline("Libraries"),
        buttonFor("Reload model-name dictionary", [] {
            if (!g_catalogLogger || !g_catalogLogger->ReloadNameMap()) return notify("Model-name dictionary could not be loaded");
            refreshCatalogPages();
            const int named = refreshCandidateNames();
            notify("Model-name dictionary reloaded; " + std::to_string(named) + " candidates named");
        }),
        buttonFor("Refresh all libraries", [] { refreshCatalogPages(); notify("Libraries refreshed"); }),
        buttonFor("Reset library search", [] { g_librarySearchText.clear(); g_weaponSearchText.clear(); g_clothSearchText.clear(); g_searchActive = false; g_libraryScroll = 0; g_weaponScroll = 0; notify("Search cleared"); }),
    }};
    buildLabsPage();
    buildSignalsPage();
    buildStoryPage();
    buildWorkshopPages();
    buildPeoplePages();
    appendChangelogRows(g_book.sheets[SETTINGS_P].rows);
    buildCreditsPage();
    buildThanksPage();
    buildPlatformPages();
    myVehiclesLoad();
    g_book.sheets[EXPLORER_P] = {"Explorer", {
        buttonFor("Read the game's weather list", [] { notify(readGameWeatherList()); }).explain(
                  "Copies the game's loaded weather table (count at RVA 0x0AB45E80, table at 0x0AB45EB8, 0x38 bytes per entry) "
                  "with VirtualQuery + ReadProcessMemory, nothing is called. Each hash is matched against known names and "
                  "VINCO_NameGuesses.txt; all lines go to the VINCOHook log (VINCO/logs), and the list fills WORLD > Time & "
                  "weather > Game weather list. Unknown hashes (e.g. snow, if the game has it) show as 0x... Runs by itself once "
                  "per game start, 10 s after you are in the world; this row reads it again."),
        buttonFor("Read entity pools", [] { notify(readEntityPools()); }).explain(
                  "Read only: live slots of the ped, vehicle and object pools (the game's own code that loads these lists is "
                  "checked to point at them). Use it before/after a spawn."),
        buttonFor("Read weather & world state", [] { notify(readWeatherProbe()); }).explain(
                  "Read only: current/next weather (named via the name list), snow, rain and wind level, game date, "
                  "clock speed and four unnamed getters next to the weather code. Line goes to the VINCOHook log (VINCO/logs)."),
        buttonFor("Reload VINCO_NameGuesses.txt", [] { notify(loadNameGuesses()); }).explain(
                  "One name per line, in the folder mods\\VINCO (e.g. snow, xmas, blizzard). Every name is hashed (joaat) and "
                  "matched against the lists read here, so a guess is only shown when its hash really is in the game."),
        outOfReach("Trace what the game calls: System > Signals").explain(
                  "The Signal Recorder traces the game's own calls to a native (prefix, name or 0x<id>) with arguments "
                  "and results. That is how argument values are found before a feature is built."),
    }};
    buildRedesignPages();  // the new tabs (menu/redesign_view.inc): rows that point at the pages above
    g_book.chosen.assign(g_book.sheets.size(), 0);
}

// ---------------------------------------------------------------------------
// Discovery logger bridge (natives are called only from this script fiber)
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Saved settings, persistent unlock and reset (Settings page). Values are keyed by page title + row label; a row that got another
// name is found through the table of old names (row_names.h).
// ---------------------------------------------------------------------------
vhsettings::Values g_startValues;  // every switch/choice right after build(): the reset target
vhsettings::Values g_pendingRestore;
bool g_restorePending = false;
vhsettings::File g_settingsFile;     // VINCO_Settings.ini
std::set<const void*> g_yourRows;    // rows you set before the values of the file were put back (rowAt): they stay as you set them
vhsettings::Values g_labsWaiting;    // values of [Lab] rows that could not be put back, because the Labs are off: they come back with the Labs
vhsettings::KeepClock g_keepClock;   // when they are written by themselves (tickKeep in launch_screen.inc)
namespace vhlaunch {  // launch_screen.inc
extern bool g_keepRow;               // ... and whether you want that
bool ownRow(const MenuRow& item);    // the language and its neighbours
int setupLook();                     // the look its assistant wrote, -1 none
}
ULONGLONG g_restoreAt = 0;

std::string settingKey(const MenuSheet& page, const MenuRow& item) { return page.heading + '\x1f' + item.caption; }

bool savablePage(size_t index) {
    return index != TELEPORT_P && index != CASH_P && index != STORY_P && index != EXPLORER_P && index != SIGNALS_P &&
           index != CANDIDATES_P && index != LOGGER_P && index != VEHICLE_WORKSHOP_P && index != WEAPON_WORKSHOP_P &&
           index != WEAPON_CUSTOM_P && index != ITEMS_P &&
           index != PEOPLE_P && index != SQUAD_P && index != CREDITS_P && index != THANKS_P &&
           index != RELEASE_TEST_P && index != TEST_P &&  // the test list keeps its results in VINCO_TestResults.ini
           index != BUILDER_P &&  // what is put into a save is chosen each time
           index != REPORTS_P &&  // the answer is in VINCO_TestReports.txt only
           index != LUA_P;  // a mod keeps its own values (vh.store); its page is built at run time
}
// Rows that are never saved or restored: the unlock switch itself, the Labs master (the unlock switch owns it) and
// rows that can change the rest of the game.
bool luaModRow(const MenuRow& item);  // platform_pages.inc: a Lua mod's switch, or a pick from the list of mods
namespace vhmap { extern int g_pack; }  // map_names.inc
namespace vhradio { extern int g_station, g_program; }  // radio.inc
bool savableItem(const MenuRow& item) {
    if (luaModRow(item)) return false;  // kept in VINCO_LuaMods.ini only (2026-12-21: two places switched mods back on)
    if (vhlaunch::ownRow(item)) return false;  // kept in VINCO_Launch.ini only: the launch screen changes it too, and an older value from here undid that
    if (!item.held.reach.empty() || (item.held.locked && !item.held.lab)) return false;
    if (item.onOff.at == &g_unlockPersist || item.onOff.at == &g_labsEnabled) return false;
    // Kept in VINCO_Theme.ini only: from here, a profile or an import an older value changed the save protection without a question.
    if (item.oneOf.at == &vhsaves::g_level || item.onOff.at == &vhsaves::g_statesOn || item.oneOf.at == &vhback::g_mode) return false;
    if (item.oneOf.at == &vhtheme::look()) return false;  // VINCO_Theme.ini too: from here the first look came back over the one the menu starts with now
    if (item.oneOf.at == &g_skinAll) return false;  // put back at start it gave every widget that look again, over the looks kept in VINCO_Widgets.ini (loadPlaces sets the row)
    if (item.onOff.at == &g_freecam || item.onOff.at == &g_ghost) return false;  // live camera states, never at start
    if (item.onOff.at == &g_hideGameHud || item.onOff.at == &g_hideGameRadar) return false;  // never hidden at start
    if (item.onOff.at == &g_cleanMode) return false;  // clean recording mode: never hidden at start
    if (item.oneOf.at == &g_bankAmountIndex) return false;  // an amount of money is chosen afresh every session
    if (item.onOff.at == &g_lockWanted) return false;  // the number it holds is of this session: back at the start it held 0 stars for good
    if (item.oneOf.at == &g_nitroCapacity || item.oneOf.at == &g_interiorColour) return false;  // for the car you sit in: at the start there is none
    if (item.oneOf.at == &g_myVehIndex) return false;  // options come from VINCO_MyVehicles.tsv
    if (item.oneOf.at == &g_savedPersonIndex) return false;  // options come from VINCO_People.txt
    if (item.oneOf.at == &vhx::g_keptModel) return false;  // options come from VINCO_Driving.ini
    if (item.oneOf.at == &g_garageCarIndex || item.oneOf.at == &g_garageIndex) return false;  // options come from the loaded save
    if (item.oneOf.at == &vhmap::g_pack) return false;  // options are the files in mapnames
    if (item.oneOf.at == &vhradio::g_station || item.oneOf.at == &vhradio::g_program) return false;  // options are your folders and what plays; kept by name in VINCO_Radio.ini
    if (item.oneOf.at == &svc::g_index || item.oneOf.at == &svc::g_standout || item.oneOf.at == &vhx::g_tyreKind || item.oneOf.at == &vhx::g_stickerPlace) return false;  // options are read from the running game
    if (item.oneOf.at == &vhx::g_tyreSet || item.oneOf.at == &vhuni::g_donor || item.oneOf.at == &vhuni::g_look || item.oneOf.at == &vhuni::g_group || item.oneOf.at == &vhuni::g_piece)
        return false;  // so are these
    if (item.onOff.at == &vinco::training::rows().frozen) return false;  // kept in VINCO_Training.ini; put back from here it froze or freed the wrong values
    if (item.oneOf.at == &vinco::training::rows().who) return false;  // it starts on whoever you play; a saved one changed the other lead's values
    if (item.onOff.at == &g_freezeTimers) return false;  // never frozen again by a restore at start
    if (item.opens < 0 && item.oneOf.at && item.oneOf.then == nullptr && item.caption.rfind("Position to forget", 0) == 0) return false;
    return item.onOff.at || item.oneOf.at;
}
// A switch as the player set it. The ghost observer turns four of them on for as long as it runs: saved like that, they would hold and
// hide you after the next start. The same for the protection a mod borrows while somebody leads you away or you sit in a cell
// (vh.row): saved in that moment, no star ever came again (2026-12-31, seen in the game). It holds for every row a mod switched on.
bool yourSwitch(const bool* at) {
    if (hiddenByMod(at)) return false;  // only ever one that was off before: a row you switched on yourself is not among them
    if (!vinco::viewing::ghostRuns()) return *at;
    const host::OwnRows yours = vinco::viewing::rowsWithoutGhost();
    return at == &g_wish.you.rooted ? yours.still : at == &g_wish.you.unseen ? yours.unseen : at == &g_wish.law.blindPolice ? yours.police
         : at == &g_wish.law.blindPeople ? yours.everyone : *at;
}
int rowValue(const MenuRow& item) { return item.onOff.at ? (yourSwitch(item.onOff.at) ? 1 : 0) : *item.oneOf.at; }
const void* rowAt(const MenuRow& item) { return item.onOff.at ? static_cast<const void*>(item.onOff.at) : item.oneOf.at; }
template <class Take> void eachSavedRow(Take take) {  // TAKE: the page and the row
    for (size_t pi = 0; pi < g_book.sheets.size(); ++pi) {
        if (!savablePage(pi)) continue;
        for (const MenuRow& item : g_book.sheets[pi].rows)
            if ((item.onOff.at || item.oneOf.at) && savableItem(item)) take(g_book.sheets[pi], item);
    }
}

// Around everything you do yourself with the rows. Until the values of the file are in them, and until the clock that writes by itself has
// looked for the first time, nobody else would know which rows you have set: they stay as you set them, and they are written.
class ByYourHand {
public:
    explicit ByYourHand(bool possible = true) : early_(possible && (waiting() || (vhlaunch::g_keepRow && !g_keepClock.begun()))) { if (early_) before_ = stands(); }
    ByYourHand(const ByYourHand&) = delete;
    ByYourHand& operator=(const ByYourHand&) = delete;
    ~ByYourHand() {
        if (!early_) return;
        const std::vector<const void*> set = vhsettings::changed(before_, stands());
        if (set.empty()) return;
        if (waiting()) g_yourRows.insert(set.begin(), set.end());
        g_keepClock.owe();
    }

private:
    static bool waiting() { return g_restorePending || g_settingsFile.unread(); }
    static vhsettings::Stands stands() {
        vhsettings::Stands out;
        eachSavedRow([&out](const MenuSheet&, const MenuRow& item) { out.emplace_back(rowAt(item), rowValue(item)); });
        return out;
    }
    const bool early_;
    vhsettings::Stands before_;
};

vhsettings::Values rowsNow() {
    vhsettings::Values out;
    for (const MenuSheet& page : g_book.sheets)
        for (const MenuRow& item : page.rows) {
            if (item.onOff.at) out[settingKey(page, item)] = {0, *item.onOff.at ? 1 : 0};
            else if (item.oneOf.at) out[settingKey(page, item)] = {1, *item.oneOf.at};
        }
    return out;
}
void captureStartValues() { g_startValues = rowsNow(); }
// Rows that hudRows and moreRows put in once the script runs: without this their start value was not known. They then stood under "Active now" though
// they are on from the start, "Turn all off" took the phone apps and the shop windows with it, and a reset left them out (2026-12-29).
// Called in the tick that puts them in, before a kept value reaches them. One that is known stays as it is.
void captureLateStartValues() {
    for (const auto& row : rowsNow()) g_startValues.emplace(row.first, row.second);
}

// Sets one row to a value the way a click would: only when it differs, then its callback.
bool applyValue(MenuRow& item, int value) {
    if (item.onOff.at) {
        const bool on = value != 0;
        if (*item.onOff.at == on) return false;
        *item.onOff.at = on;
        callRow(item.onOff.then, on);
        return true;
    }
    if (item.oneOf.at && !item.oneOf.texts.empty()) {
        const int v = std::clamp(value, 0, static_cast<int>(item.oneOf.texts.size()) - 1);
        if (*item.oneOf.at == v) return false;
        *item.oneOf.at = v;
        callRow(item.oneOf.then, v);
        return true;
    }
    return false;
}

std::filesystem::path menuFile(const wchar_t* name) {
    const auto dir = dataFolder();
    return dir.empty() ? std::filesystem::path{} : dir / name;
}

bool writeUnlockFile(bool on) {  // false: it cannot be written, or taken away, just now
    const auto path = menuFile(L"VINCO_Unlock.ini");
    if (path.empty()) return false;
    std::error_code ec;
    if (!on) return filecore::forget(path), std::filesystem::remove(path, ec), !ec;
    return filecore::writeSoon(path, "# VINCO: Labs and library spawning are switched on at every start until SETTINGS > Labs > 'Keep Labs and "
                                     "spawning unlocked' is switched OFF.\nunlock=1\n");
}

void applyUnlock() {
    if (!g_labsEnabled) { g_labsEnabled = true; setLabsEnabled(true); }
    g_allowLibrarySpawn = true;
}

bool g_unlockHeld = false;  // another program holds VINCO_Unlock.ini, so nobody knows yet whether the Labs open
void setUnlockPersist(bool on) {
    const bool kept = writeUnlockFile(on);
    if (kept) g_unlockHeld = false;
    else g_unlockPersist = !on;  // the switch says what the file says
    if (on) applyUnlock();
    notify(on ? kept ? "Labs and spawning unlocked - also after a restart, until this switch is OFF"
                     : "Labs and spawning unlocked, but only until the game ends: VINCO_Unlock.ini cannot be written just now"
              : kept ? "Unlock no longer kept: Labs and spawning stay as they are until the game restarts"
                     : "Labs and spawning open at the next start as well: VINCO_Unlock.ini cannot be taken away just now. Close what holds it and try again");
}

void readUnlock() {
    textcore::Lines lines(menuFile(L"VINCO_Unlock.ini"));
    const bool held = !lines.opened() && lines.state() != filecore::Read::notThere;
    if (held && !std::exchange(g_unlockHeld, true)) logLine("VINCO: another program holds VINCO_Unlock.ini: it is read as soon as it is free");
    if (held) return;
    g_unlockHeld = false;
    for (std::string_view line; lines.next(line);)
        if (line.rfind("unlock=1", 0) == 0) {
            const bool spawn = g_allowLibrarySpawn;
            g_unlockPersist = true;
            applyUnlock();
            if (g_spawnSaid) g_allowLibrarySpawn = spawn;  // as with a file that was free at the start: this one first, then what you say
            logLine("VINCO: VINCO_Unlock.ini - Labs and library spawning unlocked at start");
            return;
        }
}
void loadUnlockAtStart() { readUnlock(); }
uint64_t settingsNumber();
void tickUnlock() {  // every two seconds: only for a file that was held at the start
    static int held = 0;
    if (!g_unlockHeld) return;
    const uint64_t before = settingsNumber();
    readUnlock();
    g_keepClock.menuSet(before, settingsNumber());
    if (g_unlockHeld && ++held == 2) notify("Labs: another program holds VINCO_Unlock.ini. It is read as soon as it is free");  // a virus scanner is through by then
}

// What the file says about a row: how it stands. A [Lab] row whose saved value waits for the Labs keeps that value.
int savedValue(const MenuSheet& page, const MenuRow& item) {
    if (item.held.lab && !g_labsWaiting.empty())
        if (const auto it = g_labsWaiting.find(settingKey(page, item)); it != g_labsWaiting.end()) return it->second.value;
    return rowValue(item);
}
// 0.8.3: the settings file, a profile or an import - the same format (kind<TAB>page<TAB>row<TAB>value).
std::string settingsText(size_t& rows) {
    std::string text = "# VINCO saved settings: kind<TAB>page<TAB>row<TAB>value (toggle 0/1, choice index). Put back at start.\n";
    rows = 0;
    eachSavedRow([&](const MenuSheet& page, const MenuRow& item) {
        if (item.caption.find('\t') != std::string::npos || item.caption.find('\n') != std::string::npos) return;
        if (item.onOff.at == &g_allowLibrarySpawn && g_unlockHeld && !g_spawnSaid) return;  // not known yet: an OFF in the file would count more than the unlock
        text += (item.onOff.at ? "toggle\t" : "choice\t") + page.heading + '\t' + item.caption + '\t' + std::to_string(savedValue(page, item)) + '\n';
        ++rows;
    });
    return text;
}
uint64_t settingsNumber() {  // another one as soon as the text would be another
    uint64_t h = 1469598103934665603ull, row = 0;
    eachSavedRow([&](const MenuSheet& page, const MenuRow& item) { h = (h ^ (static_cast<uint32_t>(savedValue(page, item)) + 0x9E37u + row++)) * 1099511628211ull; });
    return h;
}
// The whole file or the old one: a crash in between costs no settings. False also while something is in it that has not been read yet.
bool writeSettings(size_t& rows) { return g_settingsFile.write(menuFile(L"VINCO_Settings.ini"), settingsText(rows)); }
bool settingsInRows();
void saveSettings() {
    if (menuFile(L"VINCO_Settings.ini").empty()) return notify("Settings: menu folder not found");
    if (!settingsInRows()) return;
    size_t rows = 0;
    if (!writeSettings(rows)) return notify("Settings: writing VINCO_Settings.ini failed");
    notify("Settings saved: " + std::to_string(rows) + " switches and choices (put back at every start, or with Load saved settings now)");
}

void forgetSettings() {
    const auto path = menuFile(L"VINCO_Settings.ini");
    std::error_code ec;
    filecore::settle(path);
    const bool there = !path.empty() && std::filesystem::exists(path, ec);
    auto old = path;
    old += L".old";
    if (there) std::filesystem::rename(path, old, ec);
    if (!there || !ec) {  // it stays away until you change a row again
        filecore::forget(path), g_restorePending = false, g_pendingRestore.clear(), g_yourRows.clear(), g_labsWaiting.clear();
        g_keepClock.settled(settingsNumber());
    }
    notify(!there ? "No saved settings" : ec ? "Settings: could not rename VINCO_Settings.ini" : "Saved settings forgotten (kept as VINCO_Settings.ini.old)");
}

// Only collects. The values are put back once the player has been in the world for 5 s (tickRestoreSettings), and only there it is
// looked whether a row still exists and what it allows. False: another program holds VINCO_Settings.ini. Nothing is written over it then,
// tickSettingsWatch reads it as soon as it is free, and what you set until then stays (ByYourHand).
void settingsOdd(size_t values) {  // a file nobody here can read (saved as UTF-16, say) is never written over without a copy
    static std::string told;
    std::filesystem::path copy;
    const auto odd = g_settingsFile.odd(menuFile(L"VINCO_Settings.ini"), values, &copy);
    const std::string what = odd == vhsettings::File::Odd::no ? "" : odd == vhsettings::File::Odd::aside ? utf8Path(copy.filename()) : "alone";
    if (what.empty() || std::exchange(told, what) == what) return;
    notify(odd == vhsettings::File::Odd::aside ? "Settings: VINCO_Settings.ini cannot be read (not saved as plain text?). A copy is kept as " + what
                                               : std::string("Settings: VINCO_Settings.ini cannot be read and no copy could be made, so nothing is written over it"));
}
bool readSettingsFile() {
    static bool held = false;
    textcore::Lines lines = g_settingsFile.read(menuFile(L"VINCO_Settings.ini"));
    if (g_settingsFile.unread()) {
        if (!std::exchange(held, true)) logLine("VINCO: another program holds VINCO_Settings.ini: it is read as soon as it is free, and nothing is written over it until then");
        return false;
    }
    if (std::exchange(held, false)) logLine("VINCO: VINCO_Settings.ini is free again and was read");
    g_pendingRestore = vhsettings::valuesIn(lines);
    settingsOdd(g_pendingRestore.size());
    g_restorePending = !g_pendingRestore.empty();
    if (!g_restorePending) g_yourRows.clear();
    // Who has settings from before the row keeps the screen as it was; whoever starts anew gets the calm one.
    static bool first = true;
    if (std::exchange(first, false) && g_restorePending && !g_pendingRestore.count(settingKey(g_book.sheets[MISC_P], MenuRow{"What is shown when"}))) vhgs::g_sceneMode = vhscene::AS_BEFORE;
    return true;
}
void loadSettingsAtStart() { readSettingsFile(); }
// Before all rows are written or set at once: something in the file that is not known here yet is read now. AGAIN: in any case.
bool settingsKnown(bool again = false) {
    if ((!again && !g_settingsFile.behind(menuFile(L"VINCO_Settings.ini"))) || readSettingsFile()) return true;
    notify("Settings: another program holds VINCO_Settings.ini. Close it and try again");
    return false;
}
void tickRestoreSettings();
// Before the rows are written somewhere: they have to say what the file says. Values that still wait for their moment are put back now.
bool settingsInRows() {
    if (!settingsKnown()) return false;
    if (!g_restorePending) return true;
    if (!me().valid()) return notify("Settings: load a save first"), false;
    g_restoreAt = GetTickCount64();
    tickRestoreSettings();
    return true;
}

// Are they open for you? While the release test runs they are open for the test, which closes them again.
bool labsOpen() {
#if VINCO_RELEASE_TEST
    if (vhrt::running()) return false;
#endif
    return g_labsEnabled;
}
// Called every tick: once the player has been in the world for 5 s, the saved values are put back (on this fiber). Those of the [Lab] rows
// as soon as the Labs are on, whenever that is.
namespace vhlaunch { extern std::atomic<bool> g_cheatsOff, g_cheatsAsked; }  // the answer on the launch screen
// What a mod that broke off, or a menu that ended badly, can leave on you. Every kept switch that is off says once more what it says when it goes off.
void putMeRight() {
    const Ped p = me();
    if (!p.valid()) return notify("Put me right: you are not in the game yet");
    if (vinco::weather::missionNow() == 1) return notify("Put me right: not in a mission, it may be the mission that holds you");
    for (const kept::Switch& s : kKeptSwitches) if (!*s.on && s.off) s.off(p);
    PED::SET_ENABLE_HANDCUFFS(p, FALSE, FALSE);
    if (!g_wish.you.rooted && mover().valid()) ENTITY::FREEZE_ENTITY_POSITION(mover(), FALSE);
    liftLuaDim();
    logLine("VINCO: put me right: done");
    notify(g_wish.law.noStars ? "You are free again. Never wanted is ON, so you still get no stars" : "You are free again");
}
// Once after a start: with a highest wanted level of 0 nobody ever gets a star. That is no value of the free game, so somebody left it behind.
void starsAgain() {
    if (g_wish.law.noStars || vinco::weather::missionNow() != 0 || PLAYER::GET_MAX_WANTED_LEVEL() > 0) return;
    limitStars();
    logLine("VINCO: the highest wanted level stood at 0 although Never wanted is OFF: put back");
}
// "No, all of them off" there: they are left out of what is put back, so none is on for even a moment, and the file hears of it.
void cheatsOfLastTime() {
    static bool told = false;
    const auto isOn = [](const auto& one) { return one.second.value != 0 && vhcheats::isCheatKey(one.first); };
    size_t on = 0;
    if (!vhlaunch::g_cheatsOff.exchange(false)) {
        for (const auto& one : g_pendingRestore) on += isOn(one);
        if (on && !std::exchange(told, true) && !vhlaunch::g_cheatsAsked) notify("Cheats are still on from last time: " + std::to_string(on) + ". The first page of the menu (F4) lists them, with TURN ALL OFF");
        return;
    }
    for (vhsettings::Values* values : {&g_pendingRestore, &g_labsWaiting})
        for (auto it = values->begin(); it != values->end();) isOn(*it) ? (++on, it = values->erase(it)) : ++it;
    g_keepClock.owe();
    notify("Cheats switched off: " + std::to_string(on));
}
void tickRestoreSettings() {
    if (!g_restorePending && !g_labsWaiting.empty() && labsOpen()) g_restorePending = true;
    if (!g_restorePending) return;
    if (!me().valid()) { g_restoreAt = 0; return; }
    const ULONGLONG now = GetTickCount64();
    if (!g_restoreAt) { g_restoreAt = now + 5000; return; }
    if (now < g_restoreAt) return;
    g_restorePending = false;
    cheatsOfLastTime();
    const bool labs = labsOpen();
    if (labs) g_pendingRestore.insert(g_labsWaiting.begin(), g_labsWaiting.end()), g_labsWaiting.clear();  // what the file says now counts more
    size_t applied = 0, kept = 0, skipped = 0, yours = 0;
    for (size_t pi = 0; pi < g_book.sheets.size(); ++pi) {
        if (!savablePage(pi)) continue;
        for (size_t i = 0; i < g_book.sheets[pi].rows.size(); ++i) {  // by index: a callback may build the page again
            MenuRow& item = g_book.sheets[pi].rows[i];
            const auto it = g_pendingRestore.find(settingKey(g_book.sheets[pi], item));
            if (it == g_pendingRestore.end()) continue;
            if (!savableItem(item) || it->second.kind != (item.onOff.at ? 0 : 1)) { ++skipped; continue; }
            if (item.held.lab && !labs) { g_labsWaiting[it->first] = it->second, ++skipped; continue; }
            if (item.onOff.at == &g_allowLibrarySpawn) g_spawnSaid = true;
            if (g_yourRows.count(rowAt(item))) { ++yours; continue; }
            (applyValue(item, it->second.value) ? applied : kept)++;
        }
    }
    g_pendingRestore.clear();
    g_yourRows.clear();
    starsAgain();
    char b[160];
    if (yours) {  // these rows go into the file
        g_keepClock.owe();
        snprintf(b, sizeof(b), "Saved settings put back: %zu changed, %zu already so, %zu skipped, %zu stay as you set them just now", applied, kept, skipped, yours);
    } else {
        snprintf(b, sizeof(b), "Saved settings put back: %zu changed, %zu already so, %zu skipped", applied, kept, skipped);
    }
    notify(b);  // notify() also writes the line to the log
}

// The same restore as at start, right now (round 31).
// Rollback (0.9.0, ROADMAP.md P2): a snapshot of every switch and choice before the menu changes many at once.
std::filesystem::path g_lastSnapshot;  // may still be on its way to the disk
std::filesystem::path backupDir() { return menuFile(L"VINCO_Backups"); }
void snapshotSettings(const char* reason) {
    std::error_code ec;
    const auto dir = backupDir();
    if (dir.empty()) return;
    std::filesystem::create_directories(dir, ec);
    SYSTEMTIME t;
    GetLocalTime(&t);
    char name[96];
    snprintf(name, sizeof(name), "Settings_%04u%02u%02u-%02u%02u%02u_%s.ini", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, reason);
    size_t rows = 0;
    std::vector<std::filesystem::path> all;  // with this one the newest 10 stay (names sort by time)
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))  // a range-for throws when a step fails
        if (const std::string n = it->path().filename().u8string(); n.rfind("Settings_", 0) == 0 && n != name) all.push_back(it->path());
    if (!filecore::writeSoon(dir / name, settingsText(rows))) return logLine("VINCO: settings: the snapshot in VINCO_Backups could not be written");
    g_lastSnapshot = dir / name;
    std::sort(all.begin(), all.end());
    for (size_t i = 0; i + 9 < all.size(); ++i) std::filesystem::remove(all[i], ec);
}
std::vector<std::filesystem::path> settingsSnapshots() {  // newest first, without the ones already undone
    std::vector<std::filesystem::path> all;
    std::error_code ec;
    if (!g_lastSnapshot.empty()) filecore::settle(g_lastSnapshot);  // only this one: the page is built while you play
    for (std::filesystem::directory_iterator it(backupDir(), ec), end; !ec && it != end; it.increment(ec)) {
        const std::string n = it->path().filename().u8string();
        if (n.rfind("Settings_", 0) == 0 && it->path().extension() == ".ini") all.push_back(it->path());
    }
    std::sort(all.rbegin(), all.rend());
    return all;
}
// A file of settings into the rows: put back, nothing in it (or no such file), or not now: no save is loaded, or another program holds it.
enum class PutBack { done, empty, notNow };
PutBack restoreFrom(const std::filesystem::path& path, const std::string& what, const char* snapshot = nullptr);
void restoreSnapshot(const std::filesystem::path& p) {
    if (restoreFrom(p, "Snapshot " + p.stem().u8string().substr(9)) == PutBack::notNow) return;  // it stays the one to put back
    std::error_code ec;
    std::filesystem::rename(p, std::filesystem::path(p).concat(L".undone"), ec);  // the next undo goes one further back
}
void undoSettings() {
    const auto list = settingsSnapshots();
    if (list.empty()) return notify("Nothing to undo - no settings snapshot in VINCO_Backups yet");
    restoreSnapshot(list.front());
}

void loadSettingsNow() {
    if (!me().valid()) return notify("Settings: load a save first");
    if (!settingsKnown(true)) return;
    if (!g_restorePending) return notify("No saved settings");
    snapshotSettings("before-load");
    g_yourRows.clear();  // every row, also one you set just now
    g_restoreAt = GetTickCount64();
    tickRestoreSettings();
}

// Profiles and import (0.8.3, ROADMAP.md P1): the same restore as Load saved settings now, from another file.
std::filesystem::path profileFile() {
    return menuFile((L"VINCO_Profile_" + std::to_wstring(std::clamp(g_profile, 0, 2) + 1) + L".ini").c_str());
}
void saveProfile() {
    if (!settingsInRows()) return;
    const auto path = profileFile();
    const std::string name = path.filename().u8string();
    size_t rows = 0;
    if (path.empty()) return notify("Settings: menu folder not found");
    if (!filecore::writeSoon(path, settingsText(rows))) return notify("Settings: writing " + name + " failed");
    notify(name + ": " + std::to_string(rows) + " switches and choices saved");
}
// SNAPSHOT: the name of the copy that is kept of all rows just before.
PutBack restoreFrom(const std::filesystem::path& path, const std::string& what, const char* snapshot) {
    const std::string name = path.filename().u8string();
    if (!me().valid()) return notify("Settings: load a save first"), PutBack::notNow;
    if (!settingsInRows()) return PutBack::notNow;  // your own values first: else they came later and changed the rows again, or were lost
    textcore::Lines lines(path);
    if (lines.state() == filecore::Read::notThere) return notify(what + ": " + name + " not found beside the menu"), PutBack::empty;
    if (!lines.opened()) return notify(what + ": another program holds " + name + ". Close it and try again"), PutBack::notNow;
    vhsettings::Values values = vhsettings::valuesIn(lines);
    if (values.empty()) return notify(what + ": no switches or choices in " + name), PutBack::empty;
    if (snapshot) snapshotSettings(snapshot);
    g_pendingRestore = std::move(values);
    g_restorePending = true;
    g_yourRows.clear();
    g_restoreAt = GetTickCount64();
    tickRestoreSettings();
    logLine(("VINCO: " + what + " read from " + name).c_str());
    return PutBack::done;
}
void loadProfile() { restoreFrom(profileFile(), "Profile " + std::to_string(std::clamp(g_profile, 0, 2) + 1), "before-profile"); }
void importSettings() { restoreFrom(menuFile(L"VINCO_Import.ini"), "Import", "before-import"); }

void resetAllValues() {
    if (!settingsInRows()) return;  // your own values first: else they came later and undid the reset, and the snapshot had none of them
    snapshotSettings("before-reset");
    g_labsWaiting.clear();
    size_t changed = 0;
    for (MenuSheet& page : g_book.sheets)
        for (size_t i = 0; i < page.rows.size(); ++i) {  // by index: a callback may build the page again
            MenuRow& item = page.rows[i];
            if (luaModRow(item)) continue;  // which mods run is not a setting of the menu
            if (item.onOff.at == &g_labsEnabled || item.onOff.at == &g_unlockPersist || item.onOff.at == &g_allowLibrarySpawn) continue;
            // Frozen training is kept in a file of its own, for both leads: this row shows only the chosen part of it, and no snapshot has it.
            if (item.onOff.at == &vinco::training::rows().frozen || item.oneOf.at == &vinco::training::rows().who) continue;
            const auto it = g_startValues.find(settingKey(page, item));
            if (it != g_startValues.end() && applyValue(item, it->second.value)) ++changed;
        }
    if (!g_unlockPersist) {
        if (g_labsEnabled) { g_labsEnabled = false; setLabsEnabled(false); }
        g_allowLibrarySpawn = false;
    }
    vinco::training::followYou();
    notify("All values reset: " + std::to_string(changed) + " rows back to their start value" +
           (g_unlockPersist ? " (Labs and spawning stay unlocked)" : ""));
    if (const auto frozen = vinco::training::frozenNow(); frozen.any(0) || frozen.any(1)) notify("Reset all values: frozen training stays frozen, ME > Vitals > Freeze training switches it off");
}

// ===================================================================== Panel colours (Settings > Panel colours)
// The mode lives in VINCO_Theme.ini beside the menu ("theme=0|1|2") and is written at once on every change, so it
// survives a restart without "Save current settings". vhtheme (theme.h) maps every colour the menu draws.
KeptFile g_themeFile;
void saveTheme() {
    if (dataFolder().empty()) return;
    const bool kept = g_themeFile.write(menuFile(L"VINCO_Theme.ini"), "theme=" + std::to_string(vhtheme::mode()) + "\nstyle=" + std::to_string(g_panelStyle) + "\nbarplay=" +
                                   (g_miniPlay ? "1" : "0") + "\nlook=" + std::to_string(vhtheme::look()) + "\nskin=" +
                                   std::to_string(vhtheme::skin()) + "\nmodlib=" + std::to_string(vhmodlib::g_mode) + "\nsavelock=" + std::to_string(vhsaves::g_level) + "\nsavestates=" +
                                   (vhsaves::g_statesOn ? "1" : "0") + "\nstart=" + std::to_string(vhback::g_mode) + "\nlooks=3\n");
    if (!kept) notify("VINCO_Theme.ini cannot be written over just now, so this is only kept until the game ends");
}
void loadThemeAtStart() {
    textcore::Lines lines = g_themeFile.read(menuFile(L"VINCO_Theme.ini"));
    int look = -1;
    bool threeLooks = false;  // the file was written since there is Modern
    if (g_themeFile.unread()) logLine("VINCO: another program holds VINCO_Theme.ini: the menu starts with its own look, and yours stays in the file");
    for (std::string_view text; lines.next(text);) {
        const std::string line(text);
        if (line.rfind("theme=", 0) == 0 && line.size() > 6 && line[6] >= '0' && line[6] < '0' + vhtheme::kModeCount)
            vhtheme::mode() = line[6] - '0';
        if (line.rfind("style=", 0) == 0) g_panelStyle = line == "style=1" ? 1 : 0;
        if (line.rfind("look=", 0) == 0 && line.size() == 6) look = line[5] - '0';
        if (line == "looks=3") threeLooks = true;
        if (line.rfind("skin=", 0) == 0) vhtheme::skin() = line == "skin=1" ? vhtheme::SLATE : vhtheme::STANDARD;
        if (line.rfind("modlib=", 0) == 0) vhmodlib::g_mode = line == "modlib=1" ? 1 : 0;  // MODS: 0 the library, 1 the two older pages
        if (line.rfind("protection=", 0) == 0 && line.size() == 12 && line[11] >= '0' && line[11] <= '2') vhsaves::g_level = line[11] == '2' ? 2 : 0;  // until 2026-12-29: "ask" was the normal, and nobody is asked any more
        if (line.rfind("savelock=", 0) == 0 && line.size() == 10 && line[9] >= '0' && line[9] <= '2') vhsaves::g_level = line[9] - '0';
        if (line.rfind("savestates=", 0) == 0) vhsaves::g_statesOn = line != "savestates=0";
        if (line.rfind("start=", 0) == 0 && line.size() == 7 && line[6] >= '0' && line[6] <= '2') vhback::g_mode = line[6] - '0';
        if (line.rfind("barplay=", 0) == 0) g_miniPlay = line == "barplay=1";  // "miniplay" had OFF as its default: not read any more
    }
    vhtheme::look() = vhtheme::lookFromFile(look, threeLooks, vhlaunch::setupLook());
    logLine((std::string("VINCO: panel colours ") + vhtheme::modeName(vhtheme::mode()) + ", look " + vhtheme::lookName(vhtheme::look())).c_str());
}

// ===================================================================== Changelog and goals (Settings, bottom)
// ---------------------------------------------------------------------------
// Brand and Credits & Legal (2026-12-11): VINCØ, mod menu and mod loader.
// ---------------------------------------------------------------------------
// Header logo: VINCO_Logo.png in the data folder (createTexture resolves relative paths there). -1 = not there,
// then the header shows the mint "V" chip. Asked once per session.
int brandLogoTexture() {
    static int texture = -2;
    if (texture == -2) {
        texture = createTexture("VINCO_Logo.png");
        logLine(texture >= 0 ? "VINCO: brand logo VINCO_Logo.png loaded" : "VINCO: VINCO_Logo.png not found - header shows the V chip");
    }
    return texture;
}

void buildCreditsPage() {
    auto note = [](std::string label, std::string d) {
        MenuRow i;
        i.caption = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.help = std::move(d);
        return i;
    };
    std::vector<MenuRow> rows;
    // CREDITS.md, NOTICE.md and docs/LEGAL.md in short. Who is new there gets a row here.
    rows.push_back(headline("VINC\xC3\x98"));
    rows.push_back(note("VINC\xC3\x98 - mod menu and mod loader",
        "VINC\xC3\x98 began in December 2026 as a menu on ViceHook by Ethan Aldrich. For 1.0.0 every part that came from another project was "
        "written anew. The code was written with the help of an AI coding assistant (Claude Code), by the plans, decisions and tests of "
        "VINC\xC3\x98's author; the logo was made with an AI picture program."));
    rows.push_back(note("Free of charge - no sale, no paid access",
        "PolyForm Noncommercial License 1.0.0: use it, change it, fork it, share it, free of charge, but not to earn money. That holds for all "
        "of it and for parts, for the mods, and for servers that sell anything. The files LICENSE.md and LICENSE-EXPLAINED.md lie beside the "
        "menu. If you paid for VINC\xC3\x98 you were deceived: report the seller. Bugs and wishes: github.com/BattleOnTheRock/VINCO/issues."));
    rows.push_back(headline("Inspired by"));
    rows.push_back(note("ViceHook - Ethan Aldrich and contributors",
        "How to reach the game's script machine, how to load plugins and draw over the game, a console and a tracer, and what a Lua interface "
        "for mods can look like."));
    rows.push_back(note("Kerosene - ACDevkit and the Kerosene contributors",
        "Money as a transaction of the game, body armour, items, weapon parts, looks, training, weather, driving along the route, sirens, "
        "stance, six stars, running indoors, and the rules behind the mod Bounty."));
    rows.push_back(note("VISE - letilav0",
        "Many findings about how the game works inside: people, saves, doors, phone, voices, explosions, damage of vehicles; the ideas behind "
        "Courier jobs, Taxi fares, Cruise control, Speed records and Quit game."));
    rows.push_back(note("Riptide - Dev-gu",
        "The big punch of Superhuman, giving weapons to other people, lightning; the ideas behind Sandbox guns and Threat arrows."));
    rows.push_back(note("Cookie Trainer - sn7d",
        "Commands for people and bodyguards, the numbers of the game's controls and a good layout for them."));
    rows.push_back(note("MangoMenu - Lorkydey",
        "How models can be read from the player's own copy of the game and shown in 3D."));
    rows.push_back(note("DeepPockets - tv7 and contributors",
        "Where the camera should stand for each part of the body when you try on clothes."));
    rows.push_back(note("gta6master - oakboat; gta6-mod-sdk - KillianG; LeonidaX - a0yark",
        "Wallet, bank and stash, who owns a vehicle, story calls, the waypoint of the map, vehicle trackers."));
    rows.push_back(note("VI-FirstPerson - erfet; gta6-fov-wheel - ChuangHoward902",
        "How the field of view of the game's camera can be widened. With the first_person_native contributors."));
    rows.push_back(note("Vice Living - pictoe; ViceTweaks - DaRealHansForSure",
        "Reading the real doors of the game and ideas for Home and sleep; how people flee, and how to tell that the phone is out."));
    rows.push_back(note("Leonida Map Tracker, leonida-live-map, phone-kit, street-names",
        "LeonidaInteractiveMap contributors and Dimouch-Mod, hpz937, dazacode, DarthPotato: the camera and the symbols of the map, the idea of "
        "Collector, the glass of the phone, how the game names a road. gta6-load-where-saved: the idea of Come back here."));
    rows.push_back(note("VODKA, ScriptHook VI, worldsmith, save-garage and others under the GPL",
        "None of their code is in VINC\xC3\x98 1.0.0; what it uses are facts. Thanks to skuza, modpapi, worldsmithh and Raxu14 "
        "(palmline), NotHGM, NeonTideVI, ghstace, keiranross, LPDFRMOD, LarpCity, the author of Protagonist Swap Mod, and their contributors."));
    rows.push_back(note("Research and lists",
        "ragetools, NotHGM and the makers of the hash database, DurtyFree, hexm.net, the FearLess table, SixStarMods, KLVS and Z-ROX (Modmee), "
        "lowbit, VI-Patch, sov87, maxdoorman, bizkut, Lechefdev, mikakod, Alexander Blade."));
    rows.push_back(note("Ideas for mods",
        "Homestead, The Savehouse Mod, Sleep In Car, RealBank, GunShot Wound 2, Los Santos RED, HUD Meters, Flash to pass and many more. Every "
        "name, with links: CREDITS.md."));
    rows.push_back(headline("Libraries and data"));
    rows.push_back(note("MinHook - Tsuda Kageyu; Lua - Lua.org, PUC-Rio; miniz - Rich Geldreich",
        "Included unchanged. MinHook: BSD 2-Clause, with the disassembler of Vyacheslav Patkov. Lua: MIT. miniz (3D preview): MIT, with RAD Game "
        "Tools, Valve Software and Tenacious Software. The licence texts are in NOTICE.md beside the menu."));
    rows.push_back(note("GTA VI NativeDB - modpapi and contributors (CC BY 4.0)",
        "Names and arguments of the game's functions, from ScriptHook VI. Changed: other forms, some types corrected."));
    rows.push_back(note("Open lists and map data",
        "gtadb.org and fbritoferreira (CC BY 4.0): places, regions, positions. MIT: street names (DarthPotato and the Street Names authors), names "
        "of models, clothes and parts (NotHGM), names and groups of models (Kerosene), mission starts and marker colours (Ethan Aldrich, ViceHook)."));
    rows.push_back(note("Clothing pictures - viced.gg and GTA Fits",
        "The product pictures in the Clothing Library come from viced.gg (WAN Interactive Network) and gtafits.com "
        "(Akrew). Free use with this mention. Thank you!"));
    rows.push_back(note("Model pictures - six.mics.dev, gta6.house, gta6.gg, LeonidaPedia, VicePreviews",
        "Vehicle, ped, animal, prop and weapon pictures; 184 of the props by afkarxyz (VicePreviews). All pictures of the libraries, and two lists "
        "of ragetools, belong to their makers and are excluded from the licence of VINC\xC3\x98. Thank you!"));
    rows.push_back(headline("Rights"));
    rows.push_back(note("All rights to the game belong to Rockstar Games",
        "Grand Theft Auto, GTA VI, Vice City, Leonida and all game code, data, models, names, images and trademarks "
        "are the property of Rockstar Games and Take-Two Interactive. All rights reserved by them. VINC\xC3\x98 is a "
        "non-commercial fan project, not affiliated with or endorsed by Rockstar Games or Take-Two Interactive, and "
        "contains no game code or game files. The picture and name library shows and names the game's models and "
        "items; all rights to them stay with Rockstar Games and Take-Two."));
    rows.push_back(note("If somebody breaks the licence",
        "After a notice in writing there are 32 days to put it right; otherwise all permissions end at once. The versions 0.3.4 to 0.10.0 stay "
        "under the MIT licence they came with."));
    rows.push_back(note("Legal note (Germany)",
        "Selling or commercially distributing works without the rights holder's consent (VINC\xC3\x98's own code, the "
        "game's content, the pictures of others) is copyright infringement. "
        "Section 106 UrhG: up to 3 years imprisonment or a fine. Section 108a UrhG (commercial, gewerbsmaessig): up "
        "to 5 years. Section 97 UrhG: injunction and damages. Use of protected trademarks in trade: section 143 "
        "MarkenG."));
    rows.push_back(note("Legal note (European Union)",
        "Directive 2004/48/EC obliges every EU member state to provide injunctions, damages, recall and destruction "
        "of infringing goods against infringers. Criminal penalties are set by each member state's national law "
        "(e.g. Germany sections 106/108a UrhG, Austria section 91 UrhG). Commercial distribution can be prosecuted "
        "in every member state."));
    rows.push_back(note("No warranty",
        "Provided as is, without warranty of any kind. Use at your own risk; modifying the game can break saves or "
        "violate the game's terms of service. This notice is not legal advice."));
    g_book.sheets[CREDITS_P] = {"Credits & Legal", std::move(rows)};
}

void buildThanksPage() {
    auto note = [](std::string label, std::string d) {
        MenuRow i;
        i.caption = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.help = std::move(d);
        return i;
    };
    std::vector<MenuRow> rows;
    rows.push_back(headline("Special Thanks"));
    rows.push_back(note("To cyberleak",
        "None of this would exist without you. Thank you for opening the door."));
    rows.push_back(note("To every GitHub creator and contributor",
        "The reverse engineers, native hunters, tool builders, testers and everyone who shared research, dumps, "
        "scripts and fixes in the open. Every menu row in VINC\xC3\x98 stands on work you published for free."));
    rows.push_back(note("To all the keyboard pirates out there",
        "Everyone who helped, tested, reported bugs and kept digging when things broke. Together we pushed back "
        "against exclusive deals between big companies and showed what a community can do when it works together."));
    rows.push_back(note("No paywalls, no gatekeepers, no exclusives",
        "Just people sharing what they know. Pirate arrrr. \xE2\x98\xA0"));
    g_book.sheets[THANKS_P] = {"Special Thanks", std::move(rows)};
}

void appendChangelogRows(std::vector<MenuRow>& rows) {
    auto note = [](std::string label, std::string d) {
        MenuRow i;
        i.caption = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.help = std::move(d);
        return i;
    };
    rows.push_back(headline("Changelog"));
    rows.push_back(note("2026-12-28  Release 1.1.0",
        "Everyday life and the law: record, permits, court, steady jobs and five careers, cars, boats and planes that stay where you left "
        "them, and mods that follow your saves. Also your keys on a picture, smooth driving with the keyboard, snow, camera rides for clips "
        "and one look for all windows. Partly stable: the base has been through our tests in the game, some of what is new is untested and "
        "some tests are still open. Back up your saves."));
    rows.push_back(note("2026-12-24  Release 1.0.0",
        "The largest release so far. VINC\xC3\x98 is a menu, a mod loader and a platform for Lua mods now. It is a preview "
        "alpha: the newest version and the one to use, but not finished. Back up your saves. All versions before it are outdated, please do not use them any more. In it: Better Life, the mod library, five studios, a real rear-view mirror, new widgets, apps on the phone, a map with names, a "
        "loading page and a pause menu of its own, German and Spanish, and the fixes from three long test runs in the game. Hook, loader, drawing, Lua host, 3D "
        "module and much of the menu were written anew after those runs; the new program ran through all tests in the game on 2026-12-24. New licence: free to use, change and "
        "share, not for sale (PolyForm Noncommercial 1.0.0). Everything lies in mods\\VINCO now; plugins made for the old hook do not run any more."));
    rows.push_back(note("2026-12-22  Automatic tests and fixes",
        "SETTINGS > Release test stays for good while Labs is on, and now tries every Lua mod: each switch, then what it "
        "promises, step by step, with a table of all values. Fixed after the first runs: directions (reversing camera, studios, "
        "navigation arrow, mods), rain, wind, gravity, crowds, own clothes, bookings that got lost, and about sixty mod bugs. "
        "What was changed after them was tried again in short runs."));
    rows.push_back(note("2026-12-22  Widgets with motion",
        "Untested: a sixth look for all widgets (Pulse), values that glide instead of jumping, the road's speed limit and "
        "warning lights at the speedometer, a clearer compass, a third rear view, new notifications and sharp drawing only for "
        "the widgets. The rows are on ME > View, below Skin for all widgets."));
    rows.push_back(note("2026-12-22  Mod library",
        "Untested: MODS > Library is one list of every Lua mod, with search, categories, favourites, sets and a check. A mod "
        "opens with all its settings, keys and its log in one place; a bundle opens as areas with its parts. The pages so far "
        "stay: SETTINGS > Menu > Mod library > Classic. New skin for the whole menu: SETTINGS > Menu > Menu skin > Slate."));
    rows.push_back(note("2026-12-21  Better Life",
        "Untested: a bundle of small mods, each with its own switch: displays for status, wanted level and weapon, crosshair, "
        "enemy health bars, threat arrows, status effects, cruise control, route arrows, needs and hardcore. Widgets redrawn. "
        "The single mods of the same names are gone; delete their old folders in scripts."));
    rows.push_back(note("2026-12-21  Mod panels and new guides",
        "Untested: every built-in mod has a panel with live status, settings and keys you can change, and a guide on a card "
        "that waits until you did each step. New: car chases, courier tours, special taxi passengers, a partner who drives "
        "you, drag runs, an earthquake, a self-timer, rent and more."));
    rows.push_back(note("2026-12-21  Built-in mods reworked",
        "Untested: Courier jobs (four kinds of parcel), Taxi fares (moods, stars, shifts), Police duty (backup, ranks), "
        "Partner (choose the look), Sleep (until 07:00 or 20:00), Bounty (pays for time and runs), Speed records (quarter "
        "mile, braking). Every mod tidies up when it is switched off. [Lab] 132 more vehicle versions."));
    rows.push_back(note("2026-12-21  Seven mods, row keys, sets",
        "New, untested: the mods Needs (hunger, thirst and rest as a widget), Crew, Come back here, Flash to pass, Collector, "
        "City jobs and Chaos; rivals in Street race. A key for any row (NUM - on it), sets of clothes and weapons, tyre sets "
        "and stance, blinkers, grip, teleport to where you look, ocean waves and water level."));
    rows.push_back(note("2026-12-21  Menu look and workshop studio",
        "New, untested: Menu look Classic / Studio (SETTINGS > Menu), the design planned for 1.0, switches at once. Vehicle "
        "workshop studio: part groups, the car, one row per part name; LIVE [Lab] shows your own car through the menu."));
    rows.push_back(note("2026-12-21  First test reports",
        "92 rows confirmed in game. Fixed after the reports (fixes untested): threat arrows, route arrows, sandbox guns, "
        "road rage, uniforms (clothes only), the save warning, story meters, give items, auto repair."));
    rows.push_back(note("2026-12-21  New, untested",
        "Widget looks, size and opacity in Arrange widgets (click a widget); gravity for everyone, only you or only the "
        "world; 130 unique weapon versions; standout vehicles [Lab]."));
    rows.push_back(note("2026-12-20  Release 0.10.0",
        "The first pre-release for testers; 0.9.0 stays the stable release. Everything new is untested in game: five "
        "built-in mods, World events with eight events (mugger, hitchhiker, car thief, lost wallet are new), the tester "
        "tools. A daily update from now on: content, mods, planning (ROADMAP.md, docs/MOD-PLANS.md)."));
    rows.push_back(note("2026-12-20  Five new built-in mods",
        "Photo mode (one key: the world stops, the free camera starts, everything VINCO draws goes; again: all back), "
        "Train driver (speed, stations, whistle), Street race (your own tracks, 3D-arrow checkpoints, best times), World "
        "events (small events in the street, small rewards) and Hardcore (the realism wishes in one mod, each part its "
        "own switch). New for mods: vh.row, vh.row_state and vh.nearby_vehicles. All in testing."));
    rows.push_back(note("2026-12-20  Tester tools and new rows",
        "SETTINGS > About > Test list: every row not confirmed yet with what to check, Works / Does not work / Skipped, "
        "rows with log proof first, and a test report in the folder of the logs (also on the clipboard, nothing is sent). Clean "
        "recording mode, Car alarms off, Vehicle jump key, Spawn the last one again, saved people, saved car: spawn and "
        "get in / update. New built-in mod: Sandbox guns; Threat arrows are a part of Better Life. All in testing."));
    rows.push_back(note("2026-12-20  Quality data from the logs",
        "Eight rows the logs prove working are marked Confirmed in game: Go to your waypoint, Teleport on map click, Fast "
        "run, Recruit as bodyguard, Warn when the game saves, Recording, Save and Load saved settings (tools/log_evidence.py); "
        "Freeze world AI confirmed by an in-game test."));
    rows.push_back(note("2026-12-20  Release 0.9.0",
        "The roadmap's P0, P1 and P2 are done. Released after 0.8.0: the steps 0.8.1 to 0.8.5 were never released on "
        "their own, all their changes are in 0.9.0 (listed below). New hook: update both files."));
    rows.push_back(note("2026-12-20  0.9.0 Product",
        "Update check (off by default; the menu's only network access, it never downloads), beta channel, settings "
        "snapshots with undo, install script with backup and rollback, Diagnostic centre (SETTINGS > About), the wiki "
        "published from the source, a beta programme."));
    rows.push_back(note("2026-12-20  0.8.5 (not released alone)",
        "P0 and P1 of the roadmap: crash reports, hook register, build and native checks (new hook: update both "
        "files); settings profiles and import, game pad (opt-in), search by feature id, history kept; widgets in one place; "
        "research database; Lua permissions, script manager and live reload. Steps 0.8.2 to 0.8.4 below."));
    rows.push_back(note("2026-12-20  0.8.5 Lua mods",
        "Script manager in MODS > Lua scripts: state, version, permissions, memory, reload one mod, copy its error with "
        "the Lua stack trace or its log. Live reload (off by default) reloads a mod you save. Mods can list their "
        "permissions in manifest.ini (natives, spawn, cash, files); without the line everything stays allowed."));
    rows.push_back(note("2026-12-20  0.8.4 Features",
        "ME > View has every widget in one place and 'Hide all widgets'. Route arrows in five colours. Garage copy, remove "
        "and 10 spots have specifications with save criteria. A research database (wiki) keeps every open topic."));
    rows.push_back(note("2026-12-20  0.8.3 Menu",
        "Three settings profiles and an import file (SETTINGS > System). Optional game pad control (SETTINGS > Menu, off "
        "by default: RB + d-pad left opens). Search finds feature ids and choice values; Recent keeps 8 rows across "
        "starts; the context panel shows maturity and the spec's needs."));
    rows.push_back(note("2026-12-20  0.8.2 Stability",
        "The hook writes a crash report (where, which native, the last menu row) into the folder of the logs; About shows it and the "
        "hooks and native counts. Hooks come off cleanly on unload. Bug report forms on GitHub."));
    rows.push_back(note("2026-12-20  0.8.1 (not released alone)",
        "First step to 1.0 (see the roadmap): mod pages with real switches, sections and sliders; route arrows bigger, "
        "taller and steadier; a wiki with feature specs; builds checked on GitHub and a release gate."));
    rows.push_back(note("2026-12-20  Mod pages, route arrows",
        "A Lua mod's page shows real switches and values with arrows, like the menu's own pages, plus sections and sliders "
        "(page:section, page:slider). Route arrows: size and height as sliders, 20 % bigger and 2.5x taller by default, "
        "a calmer projection check and an optional camera lead against jitter (in testing)."));
    rows.push_back(note("2026-12-20  Release 0.8.0",
        "3D route arrows on the road (new built-in mod), story meters widget, vehicle weight, quit game and save warning, "
        "guides skip with NUM ., mixed weather fixed, stutter fixes (new hook). Details below."));
    rows.push_back(note("2026-12-20  3D route arrows",
        "Route arrows are solid 3D bodies on the road now (chevrons or arrows, floating or flat, three sizes), with a glow "
        "and a shadow; arrows behind your car are left out. New hook (filled polygons): update both files."));
    rows.push_back(note("2026-12-20  Route arrows",
        "New built-in Lua mod Route arrows (MODS > Built-in, off by default): with a waypoint set, glowing arrows show "
        "the GPS route on the road ahead, the next turn brighter. New Lua functions vh.gps_route, vh.world_to_screen "
        "and vh.draw_arrow / draw_rect / draw_text. In testing. Guides: NUM . shows the next step at once."));
    rows.push_back(note("2026-12-20  Quit game, story meters, vehicle weight",
        "Quit game and a save warning (SETTINGS > System), Story meters widget and Vehicle weight (VEHICLE > Handling), "
        "auto-drive along the GPS route, run indoors with the game's own movement. Weather widget: symbol and words "
        "agree in mixed weather. All in testing."));
    rows.push_back(note("2026-12-20  Stutter fixes",
        "No more 50 ms hitches while the navigation banner has no road route, and no 0.9 s hold when the weather list "
        "is read at start (guarded copies instead of slow memory queries). Night vision: the game's effect does not "
        "start in this build; Vision filter gives the look."));
    rows.push_back(note("2026-12-20  Mouse while arranging, navigation arrival",
        "Arrange widgets: the mouse pointer no longer vanishes (a faint veil keeps the mouse on the menu's layer). "
        "Minimap tests removed: the override had no visible effect and the minimap's own layouts only change its zoom. "
        "The navigation banner hides once you arrive and comes back with the next waypoint."));
    rows.push_back(note("2026-12-20  Release 0.7.1",
        "Cruise control that accelerates normally, Power control, five rows out of Labs, night vision fixed, snow "
        "removed, the Linux / Wine menu fix (issue #5; new hook). Details below."));
    rows.push_back(note("2026-12-20  Cruise control, power control, Labs, Linux",
        "The cruise control (speedometer and built-in mod) accelerates at a normal rate and never above the car's top "
        "speed. New Power control (VEHICLE > Driving): less extra engine power while you steer and pull away. Out of "
        "Labs: Infinite fuel, Auto-drive: cruise around, Freeze world AI, Field of view, Vision filter. Night vision "
        "fixed (it was restarted every 0.5 s). Snow removed. Linux / Wine: the menu no longer closes when the mouse "
        "mode starts (issue #5; the hook changed too). [Lab] Minimap override (test)."));
    rows.push_back(note("2026-12-20  Release 0.7.0",
        "Navigation banner with the next turn from the game's own route, trip computer, arranging and resizing the "
        "widgets, session stats on Home, day of the week and sun showers in the weather widget, units like the game. "
        "Details below."));
    rows.push_back(note("2026-12-20  Widget sizes",
        "Weather widget, speedometer and navigation banner each 60 to 160 % (rows under Speedometer, trip and "
        "navigation, or + / - while arranging), kept in a file beside the menu. The banner sits under the game's compass."));
    rows.push_back(note("2026-12-20  Navigation banner with turns",
        "The navigation widget is a banner at the top now: the next turn, the distance to it, the distance left and a "
        "bar, from the game's own route (read from its GPS data) right after you set the waypoint; the arrow follows "
        "the road smoothly. In testing."));
    rows.push_back(note("2026-12-20  Units like the game, navigation arrow",
        "Widget units: like the game by default (miles in Vice City), also for the built-in Lua mods. The navigation "
        "arrow turns each frame and points from the car's nose."));
    rows.push_back(note("2026-12-19  Trip computer, navigation widget, arranging widgets",
        "Trip computer in the speedometer (NUM 3). Navigation widget while a waypoint is set, nearly see-through. Arrange "
        "widgets on the screen: drag them with the mouse, kept in a file beside the menu (keep it when you update). Sun "
        "shower in the weather widget."));
    rows.push_back(note("2026-12-19  Session stats, day of the week, radio key",
        "Home: Session stats (play time, distance driven and on foot, top speed, money earned and spent, wanted levels "
        "shaken off, deaths; this session and all time, kept in a file beside the menu - keep it when you update). Weather "
        "widget with the day of the week. [Lab] Radio: next track on NUM *. [Lab] Vignette and screen effects off."));
    rows.push_back(note("2026-12-19  Weather widget, round and consistent",
        "Round corners (the glass panel had another aspect than the widget), the weather that dominates names the card "
        "and picks the symbol (no more \"Sunny\" beside a rain cloud), Steady from 97 %, a cleaner layout."));
    rows.push_back(note("2026-12-19  Release 0.6.0",
        "Two widgets: the weather widget and the speedometer with cruise control, in rounded glass; field of view, "
        "density, map-click teleport, spawn and get in, real explosions, more chaos in riots and civil war, the pause "
        "menu fix (new hook). Details below."));
    rows.push_back(note("2026-12-19  Speedometer gauge and cruise control",
        "VEHICLE > Handling: Speedometer is a round glass gauge while you drive (ring up to the car's top speed, kph or mph, "
        "fuel and repair arcs, NOS badge), cruise control inside it under the speed (NUM 9, NUM + / NUM -), its messages "
        "in the gauge only. The built-in Lua mod Cruise control stands aside while the speedometer's cruise keys are on "
        "(vh.speedometer_cruise). The weather widget uses the same rounded, more see-through glass (VINCO_Speedo.png)."));
    rows.push_back(note("2026-12-19  Weather widget, field of view, density, map click, pause menu",
        "Weather widget (WORLD > Time & weather): symbol, estimated temperature, the weather now, what it turns into and "
        "how far, time and wind; once a second, hidden in pause menus. [Lab] Field of view (game camera), [Lab] Parked "
        "cars and Scenario people density, Teleport on map click. Fixed: F4 could do nothing in the pause menu when the "
        "game's script that carried the menu ended there (the hook changed too). Out of Labs (confirmed on VODKA): "
        "Zero damage, Full damage proofs, NPC melee damage, Freecam, Ghost observer."));
    rows.push_back(note("2026-12-19  Release 0.5.2",
        "B opens and closes the menu too (for keyboards without F keys; confirmed in game). F4 keeps working; the second "
        "key can be changed or set to none in SETTINGS > Menu > Second key of each menu key."));
    rows.push_back(note("2026-12-19  Release 0.5.1",
        "The mouse pointer shows in the open menu on VODKA again (confirmed in game), VODKA as the test layer, Linux "
        "through Wine / Proton."));
    rows.push_back(note("2026-12-19  VODKA as the test layer, Linux",
        "VINCØ is tested and developed on VODKA from now on (CNF-Larp up to 0.5.0). Linux works through Wine / Proton "
        "with a layer that runs on Linux, such as VODKA. The phone guard reads VODKA's bindings.ini; Fix game weather "
        "stays and says when VODKA's own weather or rain fix acts on the weather too. Fixed: the mouse pointer was "
        "invisible in the open menu on VODKA (new hook; confirmed in game)."));
    rows.push_back(note("2026-12-19  Release 0.5.0",
        "The new menu layout, eleven built-in Lua mods with guides, police cars to keep, uniforms, training values, the "
        "performance log and the fixes below."));
    rows.push_back(note("2026-12-19  Lua mods in testing",
        "Every Lua mod shows 'in testing' on its card and row: the interfaces the mods use are not confirmed in game yet. "
        "SETTINGS > About opens the version page again (versions, layer, log path)."));
    rows.push_back(note("2026-12-19  Pet dog, spawning people without a freeze",
        "Pet dog found no dog: the model list names animals 'Dog (crm_dog_...)', so a mod asking for the model name now "
        "finds them too. People and animals from the libraries are spawned without waiting: a model the game did not load "
        "held the menu for 15 s; now a note says so after 20 s."));
    rows.push_back(note("2026-12-19  New menu layout",
        "Ten groups (ME, INVENTORY, VEHICLE, TRAVEL, PEOPLE, WORLD, MODS, RESEARCH, SETTINGS and Home) with short tabs; "
        "related rows share one line; two columns of section cards and a panel that says where a row used to be. Home "
        "shows what is on, your pinned rows (NUM + pins a row) and the last ones used. Catalogues with a category list, "
        "VEHICLE > Garage with car cards and a 10-spot grid per garage, MODS > Built-in with a card per mod. Saved "
        "settings, the mini bar and the keys stay as they were."));
    rows.push_back(note("2026-12-19  Built-in mods reviewed",
        "Buy a home: the guarded Pegassi penthouse is no longer for sale (full refund on the page), any spot can be your "
        "home, homes are the spot at the door. Courier: the customer stands on the ground. Pet: no endless retries."));
    rows.push_back(note("2026-12-19  Police car: easier to find",
        "VEHICLE > Garage > Make this police car mine: the same as Police car to keep. Adding a police car to My "
        "vehicles says that the list keeps only the model."));
    rows.push_back(note("2026-12-19  Stutter fix",
        "With All garages: 10 spots on, opening or closing the pause menu stalled the game for up to 0.1 s (found with the "
        "new performance log). Writes into the game no longer ask Windows each time."));
    rows.push_back(note("2026-12-19  Police car to keep",
        "VEHICLE > Garage > Police car to keep: the police car you sit in becomes a normal car of yours with the same look, without "
        "trackers, registered; then a workshop and your garage take it. The garage copy rows only copy cars already in "
        "a garage."));
    rows.push_back(note("2026-12-19  Performance log",
        "The log has a line a minute on what the menu costs the game and which parts cost most, and a line for each "
        "stall with what the menu did before it. SETTINGS > System > Performance: the last minute."));
    rows.push_back(note("2026-12-19  In-game guides, training values",
        "Each built-in mod explains itself in the game's own hint box the first time you switch it on; GUIDE on MODS "
        "> Built-in replays it. Lua: vh.hud.hint / tip / toast, vh.guide and guide.txt. ME > Vitals > Train: set "
        "max, set low or any level for strength, cardio and focus, and Freeze so they never drop."));
    rows.push_back(note("2026-12-19  Police vehicles, uniforms, three more built-in mods",
        "Police, coast guard, military and taxi versions without trackers; a police look that keeps your car a normal "
        "one; workshop prep. ME > Look > Uniforms: 50 officer looks, 756 uniform pieces, 109 of them unlocked in "
        "your wardrobe, kept after loads. No key needed for spawned vehicles. Lua: marker icons and colours. Built-in "
        "mods Police duty, Taxi fares, Speed records."));
    rows.push_back(note("2026-12-19  Six more built-in mods",
        "Sleep, Pet dog, Courier jobs, Bounty, Buy a home and Cruise control: off until you switch them on in MODS > "
        "Built-in. Lua mods can pay into the wallet, take a price from it, darken the screen and read held keys."));
    rows.push_back(note("2026-12-19  Garage spot lists after a load",
        "The load guard notices a load also while it holds the lists back, so the longer lists come back after every load."));
    rows.push_back(note("2026-12-18  Crash when loading a save fixed",
        "With All garages: 10 spots on, loading a save could crash the game. The game's own spot lists are now back "
        "while the pause menu, a loading screen or a fade is up, and the longer ones return 15 s after the game runs."));
    rows.push_back(note("2026-12-18  Built-in Lua mods, Lua API, regeneration, police siren",
        "MODS > Lua scripts switches each mod on or off at once, and the choice is kept. Two built-in mods, off "
        "until switched on: Partner (companion, emergency call, self-defence, saved vehicle spots) and Map markers. "
        "Lua mods get timers, events, JSON, storage and map markers. Player > Fast health "
        "regeneration and GARAGE > Driving > Police siren on / off. In-game check open."));
    rows.push_back(note("2026-12-18  Release 0.4.1",
        "The second key to open the menu (asked for by a user) and VODKA partly confirmed as a layer."));
    rows.push_back(note("2026-12-18  Second key to open the menu",
        "SYSTEM > Menu Keys > Open / close menu: any free key opens and closes the menu too, also while it is closed; "
        "F4 keeps working. They are kept and work at once."));
    rows.push_back(note("2026-12-18  Release 0.4.0",
        "Second release: everything since 0.3.4 below, as source and as a prebuilt download on GitHub Releases."));
    rows.push_back(note("2026-12-18  Give items, customize weapons, weather fix",
        "New pages Arsenal > Give Items (1,627 items of the game's catalogue, with a count) and Customize Weapon (parts, "
        "finishes and camos of the gun in your hands, booked the game's own way); World > Weather > Fix game weather [Lab] "
        "(season follows the story, stuck mission weather is let go). In-game check open."));
    rows.push_back(note("2026-12-18  Teleport, map, nitro, auto-drive",
        "A teleport into water now lands on the nearest dry ground within 150 m (not with a boat). New switch "
        "Show the whole map (fog hidden, nothing saved). No boost on the Pumper and the wheelchair: it crashes the game when "
        "they are called. Auto-drive heads for the road nearest the waypoint, slows down at the end and gets going again when "
        "stuck. The hook looks for late native handlers for up to 30 s. In-game check open."));
    rows.push_back(note("2026-12-17  All garages: 10 spots [Lab, risky]",
        "One switch instead of five test rows. The game has a 10-spot garage of its own (garage_10) that it does not use; every "
        "garage you own becomes one, with its cars left in place, and the count of spots follows. Remembered and done again "
        "after each load. Removed: read limits, the copy beyond the limit and its undo, enlarge to 3 spots, and the separate "
        "count switch. Choosing, copying and listing cars left Labs."));
    rows.push_back(note("2026-12-17  Garages: the new spots come back by themselves [Lab]",
        "'13/17' and registering more cars are confirmed in game. The switch is now remembered, and the spots are added again "
        "after each start and each load."));
    rows.push_back(note("2026-12-17  Garages: the game counts the new spots [Lab, risky]",
        "Enlarged garages did not raise the '13' in '13/13 vehicles stored': the game has a fixed list of spots per property. "
        "The new row adds the missing spots to that list, live and only in memory. OFF puts the game's list back."));
    rows.push_back(note("2026-12-17  Garages: choose car and garage [Lab]",
        "Two new rows, 'Garage: car' and 'Garage: garage', list your saved cars by name and your garages. Copying and enlarging "
        "use them. 'Remove the chosen copy' takes a spare copy out again. Enlarging is confirmed: the spots stay after "
        "saving and loading. The list row shows the sums to compare with the game's count."));
    rows.push_back(note("2026-12-17  Enlarge a garage to 3 spots [Lab, risky]",
        "The test in game was clear: a car copied into a free spot stays, one beyond the limit does not. So the new row changes "
        "the garage itself: an empty one becomes the 3-spot garage the penthouse uses, and goes back when the game refuses."));
    rows.push_back(note("2026-12-17  Garage experiment without the stutter [Lab]",
        "After copying a car, the search for it held the game for 2.4 s at a time, for over a minute. It reads the "
        "inventory in blocks now and stops after 2 s. The log and a message say whether the game kept the car. New row: copy "
        "a car into a free spot, the control for the limit."));
    rows.push_back(note("2026-12-17  Mini bar: drive on while it is open",
        "The game keeps your controls while the mini bar is open, now from the start (before, a setting had to be switched "
        "ON). NUM 7 and 9 change the tab, NUM 5 runs the row. The numpad works with NumLock off or Shift held too (in the "
        "full menu NUM 9 and 3 change the group then); NUM 0 then no longer reloads the plugins."));
    rows.push_back(note("2026-12-17  Riot and Civil war fight properly",
        "Everybody keeps an opponent close by instead of getting a new random one every second, joins one after the other, and "
        "waits for the gun. Intensity now works for both. Civil war: squads out of your view for the weaker side, clear sides, "
        "new size All-out war (48). Arming and creating people no longer holds up the menu (new hook)."));
    rows.push_back(note("2026-12-17  Out of Labs: bank, armour, body shape and more",
        "Confirmed in game: Deposit to bank, body armour, Run indoors, Body shape, Auto-drive to the waypoint, Lightning. "
        "They work without Labs and stay on when Labs goes OFF. Fast run no longer overshoots the chosen speed."));
    rows.push_back(note("2026-12-16  Civil war, riot levels, 20 bodyguards",
        "People Nearby: Riot has four levels (fists to total chaos). New [Lab]: Civil war, where police and tactical units "
        "fight armed rebels around you, with size and shelling. Bodyguards: up to 20 instead of 7."));
    rows.push_back(note("2026-12-16  Running, top speed, lightning, body shape",
        "Fast run now pushes you to the chosen speed (up to x5). Run indoors [Lab] reworked: hold Shift. Top speed [Lab] "
        "also gives the engine the power to reach the new limit. New [Lab]: Lightning strike where you look. Body shape no "
        "longer slows the game down."));
    rows.push_back(note("2026-12-16  Out of Labs, shockwave, bank amounts",
        "Out of Labs (confirmed in game): Stomp on landing, Allow six stars, Keep the tank full, Nitrous capacity, Infinite "
        "nitro. Shockwave radius up to 120 m, with a strength row. Bank deposit [Lab]: any amount, also typed."));
    rows.push_back(note("2026-12-16  Both panel designs switch at once",
        "Mini bar and full screen change places while the menu is open, in both directions: Settings > Panel "
        "style, the MINI BAR button in the header, FULL SCREEN or NUM * on the bar. F4 opens the design used "
        "last. Nothing in the menu waits for a restart: auto-drive style and speed change a running drive, "
        "and Load saved settings now puts saved settings back at once."));
    rows.push_back(note("2026-12-16  Body armour reworked [Lab]",
        "The game gives armour only while a vest is worn, so Fill body armour reported success and changed "
        "nothing. It now puts the vest on, waits for the game, fills the armour and shows value / maximum "
        "In-game check open."));
    rows.push_back(note("2026-12-16  Bank deposit is a real transaction [Lab]",
        "The menu used to write the account's number, which only changed what is shown: the game then refused "
        "to pay from the account. The money now goes through the game's own transaction, "
        "the saves are copied first, and success is reported only after the balance was read back. New row: "
        "Deposit cash amount to bank. In-game check open."));
    rows.push_back(note("2026-12-16  Mini bar: an optional second panel",
        "Settings > Panel style > Mini bar (left): a small bar at the left edge with 48 of the most used "
        "functions in six tabs instead of the full screen. FULL SCREEN on it opens this menu. Optional, the "
        "full screen stays the default. With \"keep playing\" ON you walk and drive while the bar is open."));
    rows.push_back(note("2026-12-16  Bodyguards stay and fight, weapons arrive",
        "Guards fled from the police because the GTA V behaviour numbers mean other things in VI; they now "
        "get the real ones again after every order. Weapons are given with the game's item call "
        "and checked in their hands. New rows: How many, Hire security guards, Recruit the nearest people, "
        "Weapon set, Guard health."));
    rows.push_back(note("2026-12-16  Teleport and Weapon Library",
        "Teleport steps down from above until the ground is loaded, instead of waiting at 800 m. GIVE and "
        "EQUIP use the weapon's item key, so knuckle duster, machete, stun gun and others arrive."));
    rows.push_back(note("2026-12-16  Names and pictures",
        "2,437 more model names (1,082 of 1,190 unknown models in the logs resolved by an exact 64-bit "
        "match), pictures for 734 more people and 215 more props, and 366 clothing pieces that were refused "
        "their shared picture."));
    rows.push_back(note("2026-12-16  Spawned people, pads, weapons",
        "Spawned people are made visible; no short hitch every 2 s without an Xbox pad; Give every weapon "
        "leaves out tools and sports items, which kept switching weapons when you picked unarmed."));
    rows.push_back(note("2026-12-14  First public release (0.3.4)",
        "Source, picture and name library, and a prebuilt download on GitHub Releases with SHA-256 checksums: "
        "github.com/BattleOnTheRock/VINCO/releases. The main page shows a gallery of every menu page."));
    rows.push_back(note("2026-12-14  Garage experiment [Lab, risky]",
        "Driving > My vehicles: list garages and cars, copy a car into a spot beyond the garage's limit, and undo. "
        "Uses the game's inventory transaction; the save is backed up first."));
    rows.push_back(note("2026-12-14  More names of functions, 32 new pictures",
        "224 more natives have a name; the old _0x names stay as aliases for mods. "
        "The picture library has 32 new pictures (props, clothing, peds, an animal and a vehicle)."));
    rows.push_back(note("2026-12-14  Prop sweep [Lab]: props without aiming",
        "The Discovery Logger only found props you aimed at (about 1 prop per 100 cars and people). Now 24 rays around "
        "you record every object they hit on each scan."));
    rows.push_back(note("2026-12-14  Fast run uses the game's speed multiplier; Run indoors [Lab]",
        "Fast run only bent the animation in game. It now uses the game's own player move-speed multiplier. New Lab "
        "row Run indoors lifts the walking limit in apartments."));
    rows.push_back(note("2026-12-13  Weapon sets, add all clothes, UK English",
        "Weapon sets are now given the game's way, weapon by weapon (the game ignored its cheat collections for your "
        "character). Clothing Library: ADD ALL SHOWN adds every shown item that is for you. Teleport: the three "
        "unnamed position slots made way for Saved Positions. Speeds in mph; menu text in UK English."));
    rows.push_back(note("2026-12-13  Saved places, landmarks, props, saved cars",
        "New pages: Saved Positions (named, unlimited), Landmarks (149 mission starts), Prop Editor (move, turn, sets), "
        "Saved Cars (whole part list, exact copy), Give Weapon (117, the game's own way), Menu Keys (second keys: "
        "arrows, Enter, Backspace), About (copy for bug report). Sidebar: new ARSENAL, TRAVEL and TOOLS groups. "
        "The hook: native fault cutoff, giveWeapon, vehicle parts. Presses during a long action no longer run it "
        "again; the settings file is read again when changed on disk. Needs the new hook."));
    rows.push_back(note("2026-12-12  Freeze mission timers [Lab]",
        "Story & Relationships: the hook stops the clock the game's scripts read, so mission countdowns stand still. "
        "Needs the new hook."));
    rows.push_back(note("2026-12-12  Fast run really runs faster",
        "Run speed had no effect in game: the move rate override alone does not change the speed. Fast run now sets the "
        "velocity while you run or sprint on foot."));
    rows.push_back(note("2026-12-12  Animals ignore me (hunting) [Lab]",
        "Wanted & Police > People around you: animals within 60 m stop fleeing from you and do not attack you."));
    rows.push_back(note("2026-12-12  CREDITS in the sidebar, menu in the pause menu",
        "Credits & Legal and Special Thanks moved to their own sidebar entry (CREDITS). The hook keeps ticking when the "
        "game's frame counter stops in the pause menu, so the menu should open and work there too (check in game)."));
    rows.push_back(note("2026-12-12  Clothing Library: add to wardrobe [Lab]",
        "The inspector has ADD TO WARDROBE [Lab]: the game's own add-items call that Wallet cash uses, with the clothing "
        "item id. Only for the character the item is for, two clicks, never twice; the owned count is checked after 1.5 s."));
    rows.push_back(note("2026-12-12  People Nearby and Bodyguards out of Labs, clothing pictures",
        "Confirmed in game: every People Nearby and Bodyguards row works without Labs now (Freeze world AI stays a Lab "
        "row). The Clothing Library shows the first real product pictures (see Credits)."));
    rows.push_back(note("2026-12-12  Home tabs, guards stand their ground, select everyone",
        "Home now shows its tabs, so Credits & Legal and Special Thanks can be opened. Bodyguards get a Stand your ground "
        "row against running from the police. People Nearby: Select everyone nearby sends every person command to the "
        "whole crowd in the scan radius."));
    rows.push_back(note("2026-12-11  Garage slots: read limits [Lab]",
        "Driving > My vehicles: a read-only Lab row asks the item database how many vehicles fit in the garage items "
        "garage_01/02/03 (docs/GARAGE-RESEARCH.md). First step towards a garage-slot expander; nothing is "
        "changed. The Register row now says that its native's name is disputed."));
    rows.push_back(note("2026-12-11  Clothing Library",
        "New tab People > Clothing Library: 4,831 clothing items of the game in 33 categories (glasses, crop tops, tank "
        "tops, shoes, hats, jewellery, swimwear and more) with search, cards and an inspector (colour, price, Jason/Lucia). "
        "The list lies in a file beside the menu. Cards show the item's colour until atlas pictures (type 'clothing') exist. Catalogue only."));
    rows.push_back(note("2026-12-11  Phone guard, aim memory, My vehicles",
        "Become the person: the menu remembers the last person you aimed at for 30 s (aim, open the menu, pick the row). "
        "New 'Block the phone while borrowed' (default ON): the d-pad-up keys from controls.ini and the pad's d-pad up "
        "are kept from the game while you play a borrowed ped - the phone crashed the game there (new hook "
        "export blockGameKey). Hulk form: undo row. Out of Labs (confirmed): Shockwave now and radius, Infinite focus "
        "(slot 0), emotes. Driving > My vehicles: the menu's own list of your vehicles with spawn, add, remove and an "
        "optional auto-add [Lab]. Character replacer stays Lab: works, not tested enough."));
    rows.push_back(note("2026-12-11  Test list: out of Labs, fixes, new rows",
        "Out of Labs (confirmed in game): infinite underwater breath, Clean player, Become the person you aim at, Back to "
        "my character, criminal status hold, explosive and fire ammo cheats, Impact effect (teleport/delete/force gun). "
        "Become the person: new option 'Return on arrest or death'; never open the phone while borrowed. Weapon set: "
        "the inventory is checked 2 s later and the message names the new weapons (or none). Shockwave: the message "
        "says how many people and vehicles the scan found. New [Lab]: Infinite focus (+ slot), Character replacer for "
        "Jason and Lucia (e.g. Lucia as Mandy, re-applied after load/cutscene/arrest). Character height: no native "
        "known, shown as unavailable."));
    rows.push_back(note("2026-12-11  Special Thanks",
        "New page Home > Special Thanks: a thank-you to everybody who opened the door, to the GitHub creators and contributors and the "
        "community that tested and dug along."));
    rows.push_back(note("2026-12-11  Rebrand: VINC\xC3\x98",
        "The menu is now VINC\xC3\x98, with its own logo in the header (VINCO_Logo.png). New page Home > Credits & Legal: the projects VINC\xC3\x98 draws on, "
        "the rights of Rockstar Games / Take-Two, and the free-software notice (no sale, legal references). File "
        "names stay unchanged so saved settings and logs keep working."));
    rows.push_back(note("2026-12-11  Freeze world AI",
        "People Nearby has a Freeze world AI switch (Lab, risky): people around you stand still and stop reacting, cars "
        "with a driver (race opponents too) are frozen; OFF releases them. There is no mission timer stop: the timers "
        "live inside each mission script."));
    rows.push_back(note("2026-12-11  Softer panel look",
        "Rounded corners on rows, buttons, chips, cards and windows; the selected row has a soft outline and an accent "
        "bar; 8 px between rows; the inspector shows state, LAB, RISKY and confirm as chips. Key hints use one style "
        "(keys in capitals, separated by a dot) and all texts use US spelling; saved settings of renamed rows still load."));
    rows.push_back(note("2026-12-11  Freecam, auto-drive, body shape, sections",
        "Lab rows from other trainers: Freecam, Ghost observer and Wide field of view (Display), Auto-drive (Driving), "
        "Shockwave, Stomp on landing, playing as another ped and Hulk form, Body shape (Player), criminal status hold and "
        "Force mission fail (Story), map blips (People). Lists now have section headings and sorted rows; the dashboard "
        "has People Nearby; the two 'Infinite fuel' rows have distinct names."));
    rows.push_back(note("2026-12-11  People Nearby, Bodyguards, impact effects",
        "New group PEOPLE: pick a person near you (scan, next, aimed) and freeze, bring, arm, make them flee, attack, "
        "put their hands up or delete them; riot and crowd actions; recruit people as bodyguards that follow, ride and "
        "defend you [Lab]. Weapons: impact effect (explosive, incendiary, teleport, delete, force gun) [Lab]. Teleport: "
        "undo last teleport."));
    rows.push_back(note("2026-12-11  Weapon and Vehicle Workshop",
        "New tabs under GARAGE. Vehicle Workshop: 11,462 mod items in 127 categories, fitted "
        "with the confirmed install native; optional force fit without the kit check [Lab]. Weapon Workshop: 1,710 "
        "attachments for 42 weapons from the weapons' own part slots, plus 501 finishes [Lab]."));
    rows.push_back(note("2026-12-11  Panel colours, cursor fix, settings",
        "Dark / Light / High contrast panel. Fixed: the mouse cursor could stay on the game image after closing the "
        "panel (until Alt+Tab). New: save settings, keep Labs and spawning unlocked across restarts, reset all values."));
    rows.push_back(note("2026-12-11  Smoother lists, bigger catalogues",
        "Panel repaints up to 60 per second (30 on slow machines), 12 picture pages kept in memory. 19,202 model names "
        "(17k props with categories and a category filter), more pictures incl. the taser. New rows [Lab]: "
        "fuel and nitrous, interior colour, ammo cheats, six stars, wanted lock."));
    rows.push_back(note("2026-12-09  Full review, Hangar classes, props",
        "Every function re-checked; Hangar grouped by class; props addable from the dictionary; story read-outs and "
        "duplicate log lines fixed; bank deposit [Lab]."));
    rows.push_back(note("2026-12-08  Control Centre redesign, confirmed rows",
        "New hub layout; confirmed in game and taken out of Labs: calm bystanders, infinite reserve ammo, kill engine, "
        "no gravity, clean / register / hotwire vehicle, install upgrade, ground teleport. Logs per run in a folder of their own, "
        "left-click guard, spawned NPCs/animals made visible, radio rows that called a weapon native switched off."));
    rows.push_back(note("0.3.4  Unified menu",
        "Mouse and keyboard menu (F4), Discovery Logger, Weapon Library, hotfix for mouse and panel edge."));
    rows.push_back(headline("Goals"));
    rows.push_back(note("Goal: every row confirmed in game",
        "Lab rows leave Labs only after an in-game test with a log line that proves the effect."));
    rows.push_back(note("Goal: workshops complete",
        "Confirm the weapon attachment native, the force fit for vehicles, and add pictures for parts."));
    rows.push_back(note("Goal: safe spawning for every model",
        "Props without the long wait that can hang the menu; NPC and vehicle spawns without invisible results."));
    rows.push_back(note("Goal: names and pictures for every logged ID",
        "Close the remaining unnamed keys (mostly streamed character kits) and fill the picture atlas."));
    rows.push_back(note("Goal (later): a GitHub wiki",
        "A wiki on the GitHub page: install, every menu page, the widgets, Lua mods and their API, known issues, FAQ."));
    rows.push_back(note("Goal: smooth and stable",
        "60 fps panel, no flicker, no slowdown over long sessions, nothing that can harm a save without a warning."));
}

// ===================================================================== Workshops
// Every list is read from the running game (menu/game/goods.h, menu/game/carparts.h), a slice each tick and only once somebody
// wants it. VINCO_Workshop.tsv beside the menu holds nothing but names of vehicle parts: the game loads its own in a workshop only.
// Vehicle parts go on with addVehiclePart (the game's own add; seen in the game with the siren and
// the saved cars) and are read back from the car's part list, with 0xAC7E989CA0303B7A(item) -> slot and 0x5F92584040AFFA8B(vehicle,
// slot) -> item in that slot. The force fit calls the game's own add-part routine (no kit check) under a fault guard.
struct WsWeaponPart {
    uint32_t weapon = 0, item = 0, place = 0;  // weapon 0: a finish, for many. place: where it sits, for a finish the first such place
    vinco::goods::Kind kind = vinco::goods::Kind::more;
    std::string slot, name;                    // slot: what the player reads for the place
};
struct WsVehiclePart { uint32_t item = 0; std::string name, swatch; };
struct WsCategory { std::string label; size_t first = 0, count = 0; uint32_t place = 0; };
struct WsPart { uint32_t item = 0, place = 0; };
std::vector<WsPart> g_wsParts;   // what belongs into the lists being made, place by place
size_t g_wsSorted = 0;           // so many of them have their name
bool g_wsWant = false, g_wsWantWeapons = false;  // a list was wanted: read
std::string g_wsListsFor = "?";  // the model the lists are for
void (*g_wsListsChanged)() = [] {};  // the studio follows
std::vector<WsWeaponPart> g_wsWeaponParts, g_wsDecorations;      // by weapon and slot; the finishes, each once
std::vector<std::pair<uint32_t, std::string>> g_wsWeapons;       // weapon item, name: those with parts, by name
unsigned g_wsWeaponsMade = 0;    // goes up with each new list of weapon parts, and when their places have got their names
std::vector<uint32_t> g_wsLatePlaces;  // places whose name was still being looked up when the list was made
std::vector<WsVehiclePart> g_wsVehicleParts;
std::vector<WsCategory> g_wsCategories;
std::string g_wsStatus = "not loaded";
int g_wsWeaponList = 0, g_wsWeaponShow = 0, g_wsWeaponSlot = 0, g_wsVehCategory = 0;
bool g_wsForce = false, g_wsDirty = false;
bool g_wsDirtyCars = false, g_wsDirtyGuns = false;  // only that one page shows the change (each has up to 1,000 rows and more)
uint32_t g_wsWeaponInHand = 0;
ULONGLONG g_wsNextWeaponRead = 0;
Vehicle g_wsFittedOn;
std::vector<uint32_t> g_wsFittedVehicle, g_wsFittedWeapon;
std::vector<uint32_t> g_wsCarBefore;  // every part g_wsFittedOn had before the first fit
struct WsPending { Vehicle vehicle; uint32_t item = 0, slot = 0, before = 0; std::string name; ULONGLONG due = 0; std::vector<uint32_t> parts; int back = 0; vinco::carcare::FitWatch watch; bool sure = false; };
std::vector<WsPending> g_wsPending;  // back: it was put back, so often looked whether the old parts are on again. sure: seen on the car twice
// The player took the parts off again, or chose another one for the same place, before a part had shown (about a second): whether it
// fits is not known then. Looked at all the same, it was missing and went into the file of refused parts for good. slot 0: every place.
void wsForgetPending(const Vehicle& v, uint32_t slot) {
    g_wsPending.erase(std::remove_if(g_wsPending.begin(), g_wsPending.end(), [&](const WsPending& p) {
        return p.vehicle == v && !p.back && (!slot || p.slot == slot);  // one that is being put back is still looked after
    }), g_wsPending.end());
}
uint32_t g_wsThrown = 0;              // the part of the last fit when it threw others off and was put back
bool g_wsThrownWhole = true;          // ... and all the others are on again
std::unordered_set<uint32_t> g_wsRefused;  // parts the game did not put on g_wsFittedOn, or that threw others off it
std::size_t g_wsOwnParts = 0;         // how many of the shown ones the vehicle's own list has; 0: the game has not said what is made for it
bool g_wsRefusedNew = false;          // the lists still show a part that was refused: made anew as soon as nobody looks at them

std::string wsHex(uint32_t h) {
    char b[16];
    snprintf(b, sizeof(b), "0x%08X", h);
    return b;
}

void wsSetStatus() {  // for the pages: what there is, or why there is nothing yet
    namespace goods = vinco::goods;
    std::string why;
    if (goods::state(nullptr, &why) == goods::State::ready) vinco::carparts::state(nullptr, &why);
    if (!why.empty() && why.back() == '.') why.pop_back();  // the pages put one behind it
    g_wsStatus = g_wsWeaponParts.empty() && g_wsVehicleParts.empty() && !why.empty()
                     ? why
                     : std::to_string(g_wsWeaponParts.size()) + " weapon parts for " + std::to_string(g_wsWeapons.size()) + " weapons, " + std::to_string(g_wsDecorations.size()) +
                           " finishes, " + std::to_string(g_wsVehicleParts.size()) + " vehicle parts in " + std::to_string(g_wsCategories.size()) + " categories";
}

const char* wsNothingYet() {  // the row in place of a list
    namespace goods = vinco::goods;
    return goods::state() == goods::State::off || vinco::carparts::state() == goods::State::off ? "This menu cannot read the game's list" : "The game's list is being read";
}

uint32_t wsReadWeaponInHand() {
    alignas(8) uint64_t weapon = 0;
    const BOOL read = WEAPON::GET_CURRENT_PED_WEAPON(me(), reinterpret_cast<Any>(&weapon), 0, TRUE);
    return read ? static_cast<uint32_t>(weapon) : 0;
}
std::string wsWeaponName(uint32_t hash) {
    for (const auto& w : g_wsWeapons) if (w.first == hash) return w.second;
    if (std::string words = vinco::goods::wordsFor(hash); !words.empty()) return words;
    return hash ? wsHex(hash) + " (no part list)" : "none";
}
uint32_t wsListedWeapon() {
    if (g_wsWeaponList <= 0) return g_wsWeaponInHand;
    return g_wsWeaponList - 1 < static_cast<int>(g_wsWeapons.size()) ? g_wsWeapons[g_wsWeaponList - 1].first : 0;
}

// Weapon attachments live on the weapon OBJECT in VI:
//   GET_CURRENT_PED_WEAPON_ENTITY_INDEX 0x650F4A03C4C6F56C(ped, 0) -> the weapon object in hand
//     (fallback GET_WEAPON_OBJECT_FROM_PED 0x4BFA2EE339598764(ped))
//   _IS_WEAPON_MOD_ON_WEAPON_OBJECT 0x0BBE7D0D80981DB3(object, hash) -> BOOL (entries' +0x20 hash compared)
//   _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4(object, u32 hash) -> BOOL
//   _ADD_WEAPON_OBJECT_COMPONENTS 0x7EB4D8252084C7E1(object, array*) -> BOOL. The array as the code reads it:
//     count at +0x08, stride at +0x10, u32 hashes from +0x28. The buffer keeps +0x00 = 0, so a reader that
//     expects a classic script array (count at +0x00) sees an empty list and does nothing. Native calls are guarded
//     by the hook (a fault is logged, not a crash). Lab until the read-back shows a part fitted in game.
Object wsWeaponObject() {
    const Ped p = me();
    Object o = vh::invoke<Entity>(0x650F4A03C4C6F56Cull, p, 0);
    if (!o.valid()) o = vh::invoke<Entity>(0x4BFA2EE339598764ull, p);
    return o;
}
bool wsPartOn(const Object& o, uint32_t item) { return o.valid() && vh::invoke<BOOL>(0x0BBE7D0D80981DB3ull, o, static_cast<int>(item)); }
void wsFitWeaponPart(uint32_t item, const std::string& name) {
    const uint32_t weapon = wsReadWeaponInHand();
    const Object o = wsWeaponObject();
    if (!weapon || !o.valid()) return notify("Weapon Workshop: take a weapon in hand first (no weapon object found)");
    if (wsPartOn(o, item)) return notify(name + " is already fitted");
    alignas(16) uint8_t array[64] = {};
    const uint64_t count = 1, stride = 4;
    memcpy(array + 0x08, &count, 8);
    memcpy(array + 0x10, &stride, 8);
    memcpy(array + 0x28, &item, 4);
    const BOOL ok = vh::invoke<BOOL>(0x7EB4D8252084C7E1ull, o, reinterpret_cast<Any>(array));
    const bool on = wsPartOn(o, item);
    char b[260];
    snprintf(b, sizeof(b), "Weapon Workshop: %s (%s) on %s: add %s, part on weapon %s", name.c_str(), wsHex(item).c_str(),
             wsWeaponName(weapon).c_str(), ok ? "TRUE" : "FALSE", on ? "yes" : "no");
    logLine((std::string("VINCO: ") + b).c_str());
    if (on) g_wsFittedWeapon.push_back(item);
    notify(std::string(on ? "Fitted: " : "Not fitted: ") + name + (on ? "" : " (the game refused it or the call form is "
                                                                         "wrong - see the log)"));
    g_wsDirty = true;  // refresh the fitted marks
}
void wsRemoveWeaponPart(uint32_t item, const std::string& name) {
    const Object o = wsWeaponObject();
    if (!o.valid()) return notify("Weapon Workshop: take a weapon in hand first");
    const BOOL ok = vh::invoke<BOOL>(0x097C22FBD51D88D4ull, o, static_cast<int>(item));
    const bool on = wsPartOn(o, item);
    logLine(("VINCO: Weapon Workshop: remove " + name + " (" + wsHex(item) + "): " + (ok ? "TRUE" : "FALSE") +
             ", still on: " + (on ? "yes" : "no")).c_str());
    notify(std::string(on ? "Still fitted: " : "Removed: ") + name);
    g_wsDirty = true;
}
void wsRemoveWeaponParts() {
    if (g_wsFittedWeapon.empty()) return notify("Weapon Workshop: no parts fitted in this session");
    if (!wsWeaponObject().valid()) return notify("Weapon Workshop: take a weapon in hand first");  // the list stays for then
    for (uint32_t item : g_wsFittedWeapon) wsRemoveWeaponPart(item, wsHex(item));
    g_wsFittedWeapon.clear();
}
int g_wsWeaponAction = 0;  // 0 fit, 1 remove

// The place a part goes to, 0 when the game names none: it answers -1 for that, or gives the argument back.
int wsSlotOf(uint32_t item) {
    const int slot = item ? vh::invoke<int>(0xAC7E989CA0303B7Aull, static_cast<int>(item)) : 0;
    return slot == -1 || slot == static_cast<int>(item) ? 0 : slot;
}
uint32_t wsItemInSlot(const Vehicle& v, int slot) {
    const int item = slot ? vh::invoke<int>(0x5F92584040AFFA8Bull, v, slot) : 0;
    return item == -1 || item == slot ? 0 : static_cast<uint32_t>(item);
}
std::string wsVehiclePartName(uint32_t item) {
    if (!item) return "nothing";
    return vinco::carparts::find(item) ? vinco::carparts::name(item) : wsHex(item);
}
bool wsPartsOf(const Vehicle& v, std::vector<uint32_t>* out) {  // every part on the car, sorted; false when it cannot be read
    out->assign(1024, 0);
    const int n = v.valid() ? getVehicleParts(v, out->data(), 1024) : -1;
    out->resize(static_cast<size_t>(std::clamp(n, 0, 1024)));
    std::sort(out->begin(), out->end());
    return n >= 0;
}
void wsPut(const Vehicle& v, uint32_t item) {
    if (!addVehiclePart(v, item)) _UNNAMED::_0xF8D9720AB9633C40(v, static_cast<int>(item));
}
void wsTake(const Vehicle& v, uint32_t item) {
    if (!removeVehiclePart(v, item)) vh::invoke<void>(0xBAF45734DD937C4Eull, v, static_cast<int>(item));
}
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // platform_pages.inc
// What no car of this model takes, also from earlier sessions. It is not offered again until "Offer refused parts again".
vinco::partmemory::Refused& wsMemory() {
    static vinco::partmemory::Refused* const all = [] {
        auto* const r = new vinco::partmemory::Refused;
        r->read(textcore::Lines(menuFile(L"VINCO_PartsRefused.tsv")));
        return r;
    }();
    return *all;
}
// On the script thread, and once for each version the studio's search refuses: not a write that waits for the disk (file_core.h).
void wsMemoryWrite() { filecore::writeSoon(menuFile(L"VINCO_PartsRefused.tsv"), wsMemory().text()); }
void wsNoteRefused(uint64_t model, uint32_t item, bool refused) {
    if (vhrt::running()) return;  // the tests fit what they know to be wrong
    if (!(refused ? wsMemory().add(model, item) : wsMemory().remove(model, item))) return;
    g_wsRefusedNew = g_wsRefusedNew || refused;
    char b[160];
    snprintf(b, sizeof(b), "VINCO: workshop: %s for model 0x%016llX: %s, %zu parts of this model", wsHex(item).c_str(), static_cast<unsigned long long>(model),
             refused ? "refused, not offered again" : "went on, offered again", wsMemory().count(model));
    logLine(b);
    wsMemoryWrite();
}
void wsOfferAgain() {
    const Vehicle v = myVehicle();
    const uint64_t model = v.valid() ? ENTITY::GET_ENTITY_MODEL(v) : 0;
    const std::size_t n = wsMemory().count(model);
    if (!v.valid()) return notify("Vehicle Workshop: get into a vehicle first");
    if (!n) return notify("Vehicle Workshop: no part was refused on this model");
    wsMemory().forget(model), wsMemoryWrite();
    g_wsRefused.clear(), g_wsListsFor = "?", g_wsDirty = true;
    notify("Vehicle Workshop: " + std::to_string(n) + " refused parts are offered again");
}
// Did ITEM go on? 1 yes, 0 no, -1 nobody can say. A paint set or a neon kit stands for other parts: then the list has changed.
int wsWentOn(const Vehicle& v, uint32_t item, int slot, const std::vector<uint32_t>& before) {
    if (slot && wsItemInSlot(v, slot) == item) return 1;
    std::vector<uint32_t> now;
    if (!wsPartsOf(v, &now)) return slot ? 0 : -1;
    return std::binary_search(now.begin(), now.end(), item) || (!before.empty() && now != before) ? 1 : 0;
}
// Some parts throw others off the car: "Wheel 38" counted as fitted, and all four wheels were gone (seen in the game on 2026-12-22 and
// 2026-12-24). One rule for this page, the studio and the tests, see carcare::thrownOffBy. Returns what went; empty: the part may stay.
std::string wsWhatFell(const Vehicle& v, uint32_t item, const std::vector<uint32_t>& before) {
    namespace care = vinco::carcare;
    namespace places = vinco::carparts;
    std::vector<uint32_t> now;
    if (before.empty() || !wsPartsOf(v, &now)) return {};
    const std::vector<uint32_t> gone = care::thrownOffBy(item, before, now, care::placeOf, places::tileOf(care::placeOf(item)) == places::Tile::wheels);
    std::string out;
    for (size_t i = 0; i < gone.size() && i < 8; ++i) {
        const uint32_t at = care::placeOf(gone[i]);
        out += (i ? ", " : "") + wsVehiclePartName(gone[i]) + " (" + (at ? places::placeName(at) : std::string("no place")) + ")";
    }
    return out;
}
// The car's parts as in BEFORE: what came goes, what went comes back. True when they were so already.
bool wsPutBack(const Vehicle& v, const std::vector<uint32_t>& before) {
    std::vector<uint32_t> now;
    if (before.empty() || !wsPartsOf(v, &now) || now == before) return true;
    for (const uint32_t item : now) if (!std::binary_search(before.begin(), before.end(), item)) wsTake(v, item);
    for (const uint32_t item : before) if (!std::binary_search(now.begin(), now.end(), item)) wsPut(v, item);
    return false;
}
void wsKeepBefore(const Vehicle& v) {  // the car as it was, before the first part goes on
    if (g_wsFittedOn != v) { g_wsFittedOn = v; g_wsFittedVehicle.clear(); g_wsCarBefore.clear(); g_wsRefused.clear(); }
    if (g_wsCarBefore.empty()) wsPartsOf(v, &g_wsCarBefore);
}

// ---- The lists for the vehicle you sit in.
std::string vehicleModelName(uint64_t key);
std::string wsModelId(const Vehicle& v) {  // "'64 Coquette (coquette)" -> "coquette"
    if (!v.valid()) return {};
    std::string s = vehicleModelName(ENTITY::GET_ENTITY_MODEL(v));
    const size_t a = s.rfind('('), b = s.rfind(')');
    if (a != std::string::npos && b != std::string::npos && b > a + 1) s = s.substr(a + 1, b - a - 1);
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
uint32_t wsKitOf(const Vehicle& v) {  // the goods with the vehicle's own list of parts, 0: the game does not say
    static std::string said;
    const vinco::carcare::Goods goods = vinco::carcare::goodsOf(v);
    if (v.valid() && !goods.number && goods.why != said) logLine(("VINCO: workshop: the vehicle's own list of parts is not known: " + (said = goods.why)).c_str());
    return goods.number;
}
uint32_t wsPaintOf(uint32_t item) {  // 0x01RRGGBB, or 0: the game names no colour for it. Asked once
    static std::unordered_map<uint32_t, uint32_t> known;
    const auto [at, isNew] = known.try_emplace(item, 0u);
    alignas(8) int64_t r = 0, g = 0, b = 0;  // the game writes three whole numbers
    if (isNew && _UNNAMED::_0xCC9674C536710C5C(static_cast<int>(item), reinterpret_cast<Any>(&r), reinterpret_cast<Any>(&g), reinterpret_cast<Any>(&b)))
        at->second = 0x01000000u | (static_cast<uint32_t>(r) & 0xFF) << 16 | (static_cast<uint32_t>(g) & 0xFF) << 8 | (static_cast<uint32_t>(b) & 0xFF);
    return at->second;
}
void wsStandInNames() {  // names for parts whose words the game has not loaded: rows P, part, name
    static bool done = false;
    if (done) return;
    done = true;
    std::vector<std::pair<uint32_t, std::string>> names;
    textcore::Lines lines(menuFile(L"VINCO_Workshop.tsv"));
    for (std::string_view line; lines.next(line);) {
        const std::vector<std::string_view> c = textcore::cells(line);
        uint64_t part = 0;
        if (c.size() >= 3 && c[0] == "P" && textcore::hexNumber(c[1], part) && !c[2].empty()) names.emplace_back(static_cast<uint32_t>(part), c[2]);
    }
    logLine(lines.opened() ? ("VINCO: workshop: " + std::to_string(names.size()) + " names for parts whose words are not loaded").c_str()
                           : "VINCO: workshop: no VINCO_Workshop.tsv beside the menu: parts without words of the game show their place and a number");
    vinco::carparts::useNames(std::move(names));
}
// The lists of the vehicle you sit in: place by place the parts of its own list first, then those every vehicle can carry. Of a vehicle
// whose list the game does not give, everything. The old lists stay until the new ones are complete.
struct WsListJob {
    enum Step { kIdle, kCollect, kWords, kNames } step = kIdle;
    std::string model;
    uint64_t key = 0;               // the model as a number, for what it refused and what must never go on it
    unsigned parts = 0, names = 0;  // versions the lists were made from
    uint64_t began = 0;
    std::vector<uint32_t> places, own;
    size_t place = 0, look = 0, mine = 0;
    std::vector<WsVehiclePart> list;
    std::vector<WsCategory> categories;
} g_wsJob;
template <class Work>
void wsSlice(Work work) {  // work() gives false when it is through
    const auto until = std::chrono::steady_clock::now() + std::chrono::microseconds(1500);
    while (work() && std::chrono::steady_clock::now() < until) {}
}
void wsStartLists(std::string model) {
    WsListJob& j = g_wsJob;
    j = WsListJob{};
    j.step = WsListJob::kCollect;
    j.model = std::move(model), j.parts = vinco::carparts::version(), j.names = vinco::goods::version(), j.began = GetTickCount64();
    j.places = vinco::carparts::places();
    if (const Vehicle v = myVehicle(); v.valid()) j.key = ENTITY::GET_ENTITY_MODEL(v);
    g_wsRefusedNew = false;
    j.own = vinco::carparts::fitting(wsKitOf(myVehicle()));
    std::sort(j.own.begin(), j.own.end());
    g_wsParts.clear(), g_wsSorted = 0;
    wsStandInNames();
}
bool wsCollect() {  // one place
    WsListJob& j = g_wsJob;
    if (j.place >= j.places.size()) {
        j.step = WsListJob::kWords;
        return false;
    }
    const uint32_t place = j.places[j.place++];
    if (vinco::carparts::tileOf(place) == vinco::carparts::Tile::none) return true;  // nobody's business
    std::vector<uint32_t> words;
    const bool all = j.own.empty() || vinco::carparts::fitsAll(place);
    for (const bool own : {true, false})
        for (const auto& part : vinco::carparts::inPlace(place)) {
            const bool has = std::binary_search(j.own.begin(), j.own.end(), part.id);
            if (has != own || (!has && !all)) continue;
            if (wsMemory().holds(j.key, part.id) || vinco::carcare::neverOn(j.key, part.id, place)) continue;  // refused before, or dangerous on this model
            g_wsParts.push_back({part.id, place}), words.push_back(part.id);
            j.mine += has;
        }
    vinco::texts::want(words);
    return true;
}
bool wsNameNext() {  // one part
    WsListJob& j = g_wsJob;
    if (g_wsSorted >= g_wsParts.size()) return false;
    const WsPart p = g_wsParts[g_wsSorted];
    if (!g_wsSorted || g_wsParts[g_wsSorted - 1].place != p.place) j.categories.push_back({vinco::carparts::placeName(p.place), j.list.size(), 0, p.place});
    ++g_wsSorted, ++j.categories.back().count;
    char colour[12] = "";
    if (vinco::carparts::groupOf(p.place) == vinco::carparts::Group::paint)
        if (const uint32_t rgb = wsPaintOf(p.item)) snprintf(colour, sizeof(colour), "#%06X", rgb & 0xFFFFFFu);
    j.list.push_back({p.item, vinco::carparts::name(p.item), colour});
    return true;
}
void wsListsTick(uint64_t now) {
    if (!g_wsWant) return;
    WsListJob& j = g_wsJob;
    if (vinco::carparts::state() != vinco::goods::State::ready) {  // not there yet, or read anew: its numbers may be others then
        if (j.step != WsListJob::kIdle) j.step = WsListJob::kIdle, g_wsParts.clear(), g_wsSorted = 0;
        return;
    }
    static uint64_t nextLook = 0;
    if (now >= nextLook) {
        nextLook = now + 500;
        const std::string model = wsModelId(myVehicle());
        const bool working = j.step != WsListJob::kIdle, anew = j.parts != vinco::carparts::version() || j.names != vinco::goods::version();
        const std::string has = working ? j.model : g_wsListsFor;
        const bool ownNow = !working && !model.empty() && j.own.empty() && !vinco::carparts::fitting(wsKitOf(myVehicle())).empty();  // the game had not said it yet
        if (has == "?" || ownNow || (model.empty() ? anew && has.empty() : anew || model != has)) {  // on foot the last lists stay
            if (model.empty() || vinco::carparts::offerOf(wsKitOf(myVehicle())).read) wsStartLists(model);
            else nextLook = now + 50;  // what it offers is being read, that takes a few ticks
        }
    }
    switch (j.step) {
    case WsListJob::kIdle: return;
    case WsListJob::kCollect: return wsSlice(wsCollect);
    case WsListJob::kWords:  // each word is looked up by the names of the game, a few hundred a tick; not for ever
        while (j.look < g_wsParts.size() && !vinco::texts::waiting(g_wsParts[j.look].item)) ++j.look;
        if (j.look >= g_wsParts.size() || now - j.began > 20000) j.step = WsListJob::kNames;
        return;
    case WsListJob::kNames: wsSlice(wsNameNext);
    }
    if (g_wsSorted < g_wsParts.size()) return;
    j.step = WsListJob::kIdle;
    g_wsListsFor = j.model;
    g_wsOwnParts = j.mine;
    g_wsVehicleParts = std::move(j.list), g_wsCategories = std::move(j.categories);
    char b[240];
    snprintf(b, sizeof(b), "VINCO: workshop lists for %s: %zu parts in %zu lists, %zu of them from its own list, after %.1f s", j.model.empty() ? "no vehicle" : j.model.c_str(),
             g_wsVehicleParts.size(), g_wsCategories.size(), j.mine, static_cast<double>(now - j.began) / 1000.0);
    logLine(b);
    g_wsDirty = true;
    g_wsListsChanged();
}
// What a place is called: a kind has a title of ours, any other place (slide, receiver, handguard ...) the game's name for it, else its tab's.
std::string wsSlotTitle(uint32_t place, vinco::goods::Kind kind) {
    namespace goods = vinco::goods;
    return kind == goods::Kind::more ? std::string(vhslots::titleOfPlace(goods::placeWords(place), goods::placeName(place))) : goods::textOf(kind).title;
}
const std::vector<WsWeaponPart>& wsShownParts() { return g_wsWeaponShow == 2 ? g_wsDecorations : g_wsWeaponParts; }
bool wsShown(const WsWeaponPart& p) { return g_wsWeaponShow || p.weapon == wsListedWeapon(); }
void wsLatePlaces() {  // the names that were being looked up are there: page and studio follow
    if (g_wsLatePlaces.empty() || std::any_of(g_wsLatePlaces.begin(), g_wsLatePlaces.end(), [](uint32_t place) { return vinco::goods::memory().waiting(place); })) return;
    const uint32_t chosen = partslots::placeAt(wsShownParts(), wsShown, g_wsWeaponSlot);
    std::unordered_map<uint32_t, std::string> names;
    for (const uint32_t place : g_wsLatePlaces) names[place] = wsSlotTitle(place, vinco::goods::Kind::more);
    g_wsLatePlaces.clear();
    for (auto& p : g_wsWeaponParts)
        if (const auto name = names.find(p.place); name != names.end() && p.kind == vinco::goods::Kind::more) p.slot = name->second;
    g_wsWeaponSlot = partslots::choiceOf(wsShownParts(), wsShown, chosen);  // the place chosen on the page stays the chosen one
    ++g_wsWeaponsMade;
    g_wsDirty = true;
}
// The parts and finishes of every weapon, a few weapons a tick.
void wsWeaponsTick() {
    namespace goods = vinco::goods;
    static unsigned made = 0;
    static bool working = false;
    static size_t at = 0;
    static std::vector<WsWeaponPart> parts, finishes;
    static std::vector<std::pair<uint32_t, std::string>> weapons;
    static std::unordered_set<uint32_t> seen, late;
    if (!g_wsWantWeapons || goods::state() != goods::State::ready) return;
    if (made != goods::version()) made = goods::version(), working = true, at = 0, parts.clear(), finishes.clear(), weapons.clear(), seen.clear(), late.clear();
    if (!working) return wsLatePlaces();
    const goods::View<uint32_t> all = goods::weapons();
    wsSlice([&all] {
        if (at >= all.size()) return false;
        const uint32_t weapon = all[at++];
        const auto places = goods::placesOf(weapon);
        const size_t before = parts.size();
        for (const goods::WeaponPlace& p : places) {
            const std::string slot = wsSlotTitle(p.slot, p.kind);
            if (p.kind == goods::Kind::more && goods::memory().waiting(p.slot)) late.insert(p.slot);
            for (const uint32_t part : p.parts) {
                if (!goods::isFinish(p.kind)) parts.push_back({weapon, part, p.slot, p.kind, slot, goods::wordsFor(part)});
                else if (seen.insert(part).second) finishes.push_back({0, part, p.slot, p.kind, slot, goods::wordsFor(part)});
            }
        }
        if (parts.size() != before) weapons.emplace_back(weapon, goods::name(weapon));
        return true;
    });
    if (at < all.size()) return;
    working = false;
    const uint32_t open = g_wsWeaponList > 0 && g_wsWeaponList <= static_cast<int>(g_wsWeapons.size()) ? g_wsWeapons[static_cast<size_t>(g_wsWeaponList) - 1].first : 0;
    const uint32_t chosen = partslots::placeAt(wsShownParts(), wsShown, g_wsWeaponSlot);
    std::sort(weapons.begin(), weapons.end(), [](const auto& a, const auto& b) { return std::make_pair(goods::sortKey(a.second), a.first) < std::make_pair(goods::sortKey(b.second), b.first); });
    std::stable_sort(finishes.begin(), finishes.end(), [](const WsWeaponPart& a, const WsWeaponPart& b) { return a.kind < b.kind; });
    g_wsWeaponParts.swap(parts), g_wsDecorations.swap(finishes), g_wsWeapons.swap(weapons);
    g_wsLatePlaces.assign(late.begin(), late.end());
    parts.clear(), finishes.clear(), weapons.clear(), seen.clear(), late.clear();
    const auto same = std::find_if(g_wsWeapons.begin(), g_wsWeapons.end(), [open](const auto& w) { return w.first == open; });
    g_wsWeaponList = open && same != g_wsWeapons.end() ? static_cast<int>(same - g_wsWeapons.begin()) + 1 : 0;
    g_wsWeaponSlot = partslots::choiceOf(wsShownParts(), wsShown, chosen);  // the place chosen on the page stays the chosen one
    ++g_wsWeaponsMade;
    g_wsDirty = true;
    logLine(("VINCO: workshop: " + std::to_string(g_wsWeaponParts.size()) + " weapon parts for " + std::to_string(g_wsWeapons.size()) + " weapons, " +
             std::to_string(g_wsDecorations.size()) + " finishes").c_str());
}

void wsFitVehiclePart(uint32_t item, const std::string& name) {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Vehicle Workshop: get into a vehicle first");
    const int slot = wsSlotOf(item);
    if (boostCrashModel(v) && (boostItem(item) || slot == static_cast<int>(0xCF237743u) || name.find("Nitrous") != std::string::npos || name.find("KERS") != std::string::npos ||
                               name.find("Boost") != std::string::npos))
        return notify("Vehicle Workshop: not on this vehicle - a boost here crashes the game when it is called");
    const uint32_t before = wsItemInSlot(v, slot);
    std::vector<uint32_t> parts;
    wsKeepBefore(v);
    wsPartsOf(v, &parts);
    g_wsThrown = 0;
    if (slot) wsForgetPending(v, static_cast<uint32_t>(slot));
    wsPut(v, item);
    g_wsFittedVehicle.push_back(item);
    g_wsPending.push_back({v, item, static_cast<uint32_t>(slot), before, name, GetTickCount64() + vinco::carcare::kFitShows, std::move(parts)});
    char b[240];
    snprintf(b, sizeof(b), "VINCO: Vehicle Workshop: fit %s (%s), slot 0x%08X held %s", name.c_str(), wsHex(item).c_str(),
             static_cast<uint32_t>(slot), wsHex(before).c_str());
    logLine(b);
    notify("Vehicle Workshop: fitting " + name);
}
void wsCheckPending() {
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_wsPending.size();) {
        WsPending p = g_wsPending[i];
        if (now < p.due) { ++i; continue; }
        g_wsPending.erase(g_wsPending.begin() + static_cast<std::ptrdiff_t>(i));
        if (!ENTITY::DOES_ENTITY_EXIST(p.vehicle)) continue;
        const auto refused = [&p] {  // it never counts as fitted, and its row says so from now on
            if (const auto it = std::find(g_wsFittedVehicle.rbegin(), g_wsFittedVehicle.rend(), p.item); it != g_wsFittedVehicle.rend()) g_wsFittedVehicle.erase(std::next(it).base());
            if (p.vehicle == g_wsFittedOn && g_wsRefused.insert(p.item).second) g_wsDirtyCars = true;
            wsNoteRefused(ENTITY::GET_ENTITY_MODEL(p.vehicle), p.item, true);
        };
        if (p.back) {  // are the old parts on again?
            const bool same = wsPutBack(p.vehicle, p.parts);
            if (!same && p.back++ < 4) {
                p.due = now + 500;
                g_wsPending.push_back(std::move(p));
                continue;
            }
            logLine(("VINCO: Vehicle Workshop: " + p.name + ": " + (same ? "the car is as it was" : "NOT all of the old parts came back")).c_str());
            g_wsThrownWhole = same;
            if (!same) ::vhfault::guard(::vhfault::Guard::carParts);
            notify(p.name + (same ? ": does not fit this car. It is as it was." : ": does not fit, and some parts did not come back. Repair the car."));
            continue;
        }
        const int on = wsWentOn(p.vehicle, p.item, static_cast<int>(p.slot), p.parts);
        const std::string fell = wsWhatFell(p.vehicle, p.item, p.parts);
        const auto next = p.watch.look(on, !fell.empty(), g_wsForce && g_labsEnabled, [&p] { return vinco::carcare::fitByForce(p.vehicle, p.item); });
        if (next == vinco::carcare::FitWatch::Next::again) {
            p.due = now + vinco::carcare::kFitShows;
            g_wsPending.push_back(std::move(p));
            continue;
        }
        if (next == vinco::carcare::FitWatch::Next::putBack) {
            wsPutBack(p.vehicle, p.parts);
            g_wsThrown = p.item;
            refused();
            logLine(("VINCO: Vehicle Workshop: " + p.name + " (" + wsHex(p.item) + "): does not fit, it threw off " + fell + "; put back").c_str());
            p.back = 1, p.due = now + 500;  // said once, when it is known whether all is back
            g_wsPending.push_back(std::move(p));
            continue;
        }
        if (on > 0 && !p.sure) {  // a wheel may fall a moment later: "fitted" is said when it still holds then
            p.sure = true, p.due = now + 300;
            g_wsPending.push_back(std::move(p));
            continue;
        }
        if (!on) refused();
        else if (on > 0) {
            if (g_wsRefused.erase(p.item)) g_wsDirtyCars = true;
            wsNoteRefused(ENTITY::GET_ENTITY_MODEL(p.vehicle), p.item, false);
        }
        char b[300];
        snprintf(b, sizeof(b), "VINCO: Vehicle Workshop: %s (%s): slot now %s: %s", p.name.c_str(), wsHex(p.item).c_str(),
                 wsHex(wsItemInSlot(p.vehicle, static_cast<int>(p.slot))).c_str(), p.watch.text(on).c_str());
        logLine(b);
        notify(p.name + ": " + p.watch.text(on));
    }
}
void wsRemoveVehicleParts() {
    const Vehicle v = myVehicle();
    if (!v.valid() || v != g_wsFittedOn || g_wsFittedVehicle.empty())
        return notify("Vehicle Workshop: nothing fitted on this vehicle in this session");
    wsForgetPending(v, 0);
    std::vector<uint32_t> now;
    if (!g_wsCarBefore.empty() && wsPartsOf(v, &now)) {  // the part list of before: what came goes, what went comes back
        for (const uint32_t item : now) if (!std::binary_search(g_wsCarBefore.begin(), g_wsCarBefore.end(), item)) wsTake(v, item);
        for (const uint32_t item : g_wsCarBefore) if (!std::binary_search(now.begin(), now.end(), item)) wsPut(v, item);
    } else
        for (auto it = g_wsFittedVehicle.rbegin(); it != g_wsFittedVehicle.rend(); ++it) wsTake(v, *it);
    notify("Vehicle Workshop: removed " + std::to_string(g_wsFittedVehicle.size()) + " parts fitted in this session");
    g_wsFittedVehicle.clear();
    g_wsCarBefore.clear();
}
void wsShowFitted() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Vehicle Workshop: get into a vehicle first");
    if (g_wsCategories.empty()) return notify("Vehicle Workshop: " + g_wsStatus);
    const WsCategory& c = g_wsCategories[std::clamp(g_wsVehCategory, 0, static_cast<int>(g_wsCategories.size()) - 1)];
    const int slot = wsSlotOf(g_wsVehicleParts[c.first].item);
    const uint32_t item = wsItemInSlot(v, slot);
    notify(c.label + ": " + (slot ? wsVehiclePartName(item) : std::string("slot unknown")));
}

void buildWeaponWorkshopPage() {
    std::vector<MenuRow> rows;
    auto info = [](std::string label, std::string d) { MenuRow i; i.caption = std::move(label); i.help = std::move(d); return i; };
    rows.push_back(info("In hand: " + wsWeaponName(g_wsWeaponInHand),
        "Parts are fitted to the weapon in your hand. Read from the game: " + g_wsStatus + "."));
    std::vector<std::string> weapons{"Weapon in hand"};
    for (const auto& w : g_wsWeapons) weapons.push_back(w.second);
    rows.push_back(oneOf("Parts list of", &g_wsWeaponList, weapons, [](int) { g_wsWeaponSlot = 0; g_wsDirtyGuns = true; }).explain(
        "Which weapon's part list is shown. Pick another weapon to try its parts on the one in your hand (incompatible)."));
    rows.push_back(oneOf("Show", &g_wsWeaponShow, {"Parts made for it", "Parts of every weapon", "Finishes and camos"},
                                    [](int) { g_wsWeaponSlot = 0; g_wsDirtyGuns = true; }).explain(
        "Parts made for it: the weapon's own part slots. Parts of every weapon: for incompatible tries; "
        "the game decides whether a part fits. Finishes: every coating, colour and pattern of all weapons."));
    const uint32_t listed = wsListedWeapon();
    const std::vector<std::string> slots = partslots::choices(wsShownParts(), wsShown);
    if (g_wsWeaponSlot >= static_cast<int>(slots.size())) g_wsWeaponSlot = 0;
    rows.push_back(oneOf("Slot", &g_wsWeaponSlot, slots, [](int) { g_wsDirtyGuns = true; }));
    rows.push_back(oneOf("Click on a part", &g_wsWeaponAction, {"Fit it", "Remove it"}).explain(
        "What a click on a part row does. Fitted parts of the weapon in hand are marked with [ON]."));
    rows.push_back(lab(buttonFor("Remove the parts I fitted", [] { wsRemoveWeaponParts(); }),
        "WEAPON _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4(weapon object, part) for every part fitted in this "
        "session."));
    const std::string fitText = "Fit: WEAPON _ADD_WEAPON_OBJECT_COMPONENTS 0x7EB4D8252084C7E1(weapon object in hand, "
        "[part]); remove: _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4. Read back with "
        "_IS_WEAPON_MOD_ON_WEAPON_OBJECT 0x0BBE7D0D80981DB3; the log shows both answers. Lab: the array form of the "
        "fit call was read from the game's code and has not been seen working in game.";
    const Object heldObject = wsWeaponObject();
    const bool markParts = g_wsWeaponShow != 1 && heldObject.valid();
    const std::string slotFilter = g_wsWeaponSlot > 0 ? slots[g_wsWeaponSlot] : "";
    size_t shown = 0;
    for (const auto& p : wsShownParts()) {
        if (!wsShown(p)) continue;
        if (!slotFilter.empty() && p.slot != slotFilter) continue;
        const uint32_t item = p.item;
        const std::string name = p.slot + ": " + (p.name.empty() ? wsHex(item) : p.name);
        std::string label = (markParts && wsPartOn(heldObject, item) ? "[ON] " : "") + name;
        if (g_wsWeaponShow == 1) label += "  (" + wsWeaponName(p.weapon) + ")";
        rows.push_back(lab(buttonFor(label, [item, name] {
                               g_wsWeaponAction ? wsRemoveWeaponPart(item, name) : wsFitWeaponPart(item, name);
                           }),
                           fitText + " Part " + wsHex(item) + (p.weapon ? " from " + wsWeaponName(p.weapon) + "'s slot list." : ".")));
        ++shown;
    }
    if (!shown)
        rows.push_back(info(g_wsWeaponParts.empty() ? wsNothingYet() : listed ? "No parts listed for this weapon" : "Take a weapon in hand or pick one above",
                            "Only weapons with part slots in the game have parts; " + g_wsStatus + "."));
    g_book.sheets[WEAPON_WORKSHOP_P] = {"Weapon Workshop", std::move(rows)};
}

void buildVehicleWorkshopPage() {
    std::vector<MenuRow> rows;
    auto info = [](std::string label, std::string d) { MenuRow i; i.caption = std::move(label); i.help = std::move(d); return i; };
    std::vector<std::string> cats;
    for (const auto& c : g_wsCategories) cats.push_back(c.label + " (" + std::to_string(c.count) + ")");
    if (cats.empty()) cats.push_back(g_wsParts.empty() ? "No data yet" : "Sorting ...");
    g_wsVehCategory = std::clamp(g_wsVehCategory, 0, static_cast<int>(cats.size()) - 1);
    rows.push_back(oneOf("Category", &g_wsVehCategory, cats, [](int) { g_wsDirtyCars = true; }).explain(
        "The places of a vehicle where a part sits. The list holds the parts of this vehicle's own list first, then those every vehicle can carry. " +
        std::string(g_wsOwnParts || g_wsVehicleParts.empty() || g_wsListsFor.empty() ? "" : "The game has not said which parts are made for this vehicle, so all are listed, and some will not fit. ") +
        "Read from the game: " + g_wsStatus + "."));
    rows.push_back(buttonFor("Open the workshop studio", [] { vstudio::open(); }).explain(
        "The car on a stage, all parts on a shelf below it: seven groups, their lists, one tile per part name. FIT tries the "
        "versions of that name one after the other, this model's own first, and stops at the one that goes on. Undo brings the part of "
        "before back; As before shows the car as it was for a moment. With Labs on, LIVE shows your own car through the menu "
        "(mouse or WASD turn, wheel or Z/X zoom); PICTURES shows the model's catalogue picture. In testing."));
    rows.push_back(buttonFor("Show the part fitted in this category", [] { wsShowFitted(); }).explain(
        "Reads the category's slot (0xAC7E989CA0303B7A) and the item in it (0x5F92584040AFFA8B) on the vehicle you sit in."));
    rows.push_back(buttonFor("Remove the parts I fitted", [] { wsRemoveVehicleParts(); }).explain(
        "Every part this vehicle had before the first one you fitted comes back, and what you fitted goes."));
    rows.push_back(buttonFor("Offer refused parts again", [] { wsOfferAgain(); }).explain(
        "A part the game did not put on, or that threw others off, is not offered again for this model of vehicle, in later sessions either. "
        "This brings them back into the lists. Kept in VINCO_PartsRefused.tsv beside the menu. In testing."));
    rows.push_back(risky(lab(onOff("Fit without the kit check (any part)", &g_wsForce),
        "When the normal fit is not taken (the vehicle's kit has no such part), the game's own add-part routine is called "
        "directly (no kit check). Same build only, the routine's first bytes are checked, every call is guarded and a "
        "fault switches it off for the session. Parts without geometry for this vehicle may stay invisible or sit wrong."),
        "Calls game code directly; a wrong part can make the vehicle look broken and the change may be saved with a "
        "personal vehicle."));
    if (!g_wsCategories.empty()) {
        const WsCategory& c = g_wsCategories[g_wsVehCategory];
        std::unordered_map<std::string, int> seen;
        for (size_t i = c.first; i < c.first + c.count; ++i) ++seen[g_wsVehicleParts[i].name];
        for (size_t i = c.first; i < c.first + c.count; ++i) {
            const WsVehiclePart& p = g_wsVehicleParts[i];
            std::string label = p.name;
            if (seen[p.name] > 1) label += "  " + wsHex(p.item);
            if (!p.swatch.empty()) label += "  " + p.swatch;
            const uint32_t item = p.item;
            const std::string name = p.name;
            rows.push_back(buttonFor(label, [item, name] { wsFitVehiclePart(item, name); }).explain(
                "Puts " + wsHex(item) + " on the vehicle you sit in, in place of the part that sits there. The vehicle's part "
                "list is read back after 0.7 s; the result is shown and logged. A part made for another model may stay invisible."));
            if (g_wsRefused.count(item))  // the label stays: pinned rows are found by it
                rows.back().help = "Tried on this car: the game did not put it on, or other parts came off with it. Press it to try once more.";
        }
    } else {
        rows.push_back(g_wsParts.empty() ? info(wsNothingYet(), g_wsStatus + ".") : info("Sorting the parts ...", "The names of the parts are read from the game; this takes a few seconds."));
    }
    g_book.sheets[VEHICLE_WORKSHOP_P] = {"Vehicle Workshop", std::move(rows)};
}

void buildWorkshopPages() {
    buildPortPages();
    wsSetStatus();
    buildWeaponWorkshopPage();
    buildVehicleWorkshopPage();
}

// Rebuilds a workshop page after its choices changed (never inside a row's own callback) and follows the weapon in
// hand while the weapon list shows "Weapon in hand".
void takeClothes();
void tickWorkshop(int activePage) {
    tickPorts(activePage);
    vhclothes::tick(GetTickCount64());
    takeClothes();
    g_wsWant = g_wsWant || activePage == VEHICLE_WORKSHOP_P;
    g_wsWantWeapons = g_wsWantWeapons || activePage == WEAPON_WORKSHOP_P;
    if (g_wsRefusedNew && g_wsJob.step == WsListJob::kIdle && activePage != VEHICLE_WORKSHOP_P && !vstudio::g_open) g_wsListsFor = "?";
    wsListsTick(GetTickCount64());
    if (g_wsJob.step == WsListJob::kIdle) wsWeaponsTick();  // one after the other: the time of a tick is for one of them
    wsCheckPending();
    if (!g_wsRefused.empty())
        if (const Vehicle v = myVehicle(); v.valid() && v != g_wsFittedOn) g_wsRefused.clear(), g_wsDirtyCars = true;  // another car, another try
    const ULONGLONG now = GetTickCount64();
    if (activePage == WEAPON_WORKSHOP_P && now >= g_wsNextWeaponRead) {
        g_wsNextWeaponRead = now + 1000;
        const uint32_t w = wsReadWeaponInHand();
        if (w != g_wsWeaponInHand) { g_wsWeaponInHand = w; g_wsDirtyGuns = true; }
    }
    if (activePage == WEAPON_WORKSHOP_P || activePage == VEHICLE_WORKSHOP_P) {  // the sentence on the page follows
        const std::string was = g_wsStatus;
        wsSetStatus();
        g_wsDirty = g_wsDirty || g_wsStatus != was;
    }
    if (!g_wsDirty && !g_wsDirtyCars && !g_wsDirtyGuns) return;
    // Each page only when something it shows has changed: the studio's search refuses one version after the other, and each of them
    // built the weapons' page anew as well.
    const bool guns = g_wsDirty || g_wsDirtyGuns, cars = g_wsDirty || g_wsDirtyCars;
    g_wsDirty = g_wsDirtyCars = g_wsDirtyGuns = false;
    wsSetStatus();
    if (guns) buildWeaponWorkshopPage();
    if (cars) buildVehicleWorkshopPage();
}

// ===================================================================== New vehicle / weapon rows (round 18)
// Each row says which native it calls and when it was seen working in the game. The two ammo cheats are bits at
// CPlayerInfo+0x10A (read in the code of the natives that set them).
Vehicle g_roundVehicle;
ULONGLONG g_roundNext = 0;

void tickWantedLock(ULONGLONG now) {
    if (!g_lockWanted || !g_labsEnabled || g_wish.law.noStars || now < g_nextWantedLock || !me().valid()) return;
    g_nextWantedLock = now + 1000;
    const int level = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
    if (level == g_lockedWanted) return;
    logLine(("VINCO: wanted level locked: " + std::to_string(level) + " -> " + std::to_string(g_lockedWanted)).c_str());
    giveStars(g_lockedWanted);
}
void tickFuelFloor(ULONGLONG now) {
    if (now < g_roundNext) return;
    g_roundNext = now + 500;
    const auto floorOf = [](const Vehicle& v, float share) { vh::invoke<void>(0x6B5AE56CDDA2D72Aull, v, share); };  // the tank never falls below it
    const Vehicle v = g_fuelFloor ? myVehicle() : Vehicle{};
    if (g_roundVehicle.valid() && g_roundVehicle != v) {  // the car you left may run dry again
        if (ENTITY::DOES_ENTITY_EXIST(g_roundVehicle)) floorOf(g_roundVehicle, 0.f);
        g_roundVehicle = Vehicle{};
    }
    if (!v.valid()) return;
    g_roundVehicle = v;
    floorOf(v, 1.f);
}
void tickRoundVehicle() {
    tickCarExtras();
    tickCleanMode();
    const ULONGLONG now = GetTickCount64();
    tickWantedLock(now);
    tickFuelFloor(now);
}

// Car alarms off and the vehicle jump key (2026-12-20). The alarm is read four times a second on the car you use only;
// the key on its edge, with the menu closed. Nothing is scanned.
void tickCarExtras() {
    static ULONGLONG nextAlarm = 0, nextJump = 0;
    static bool keyWas = false;
    const ULONGLONG now = GetTickCount64();
    if (g_noCarAlarm && now >= nextAlarm) {
        nextAlarm = now + 250;
        const Vehicle v = myVehicle();
        if (v.valid() && VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(v)) {
            VEHICLE::SET_VEHICLE_ALARM(v, FALSE);
            logLine("VINCO: car alarm switched off (Car alarms off)");
        }
    }
    static const int kJumpVk[] = {0, VK_DIVIDE, VK_PRIOR, VK_NEXT};
    const int vk = g_vehJumpKey > 0 && g_vehJumpKey < 4 ? kJumpVk[g_vehJumpKey] : 0;
    const bool down = vk && !g_open && keyDown(vk);
    if (down && !keyWas) {
        const Vehicle v = myVehicle();
        if (!v.valid()) notify("Vehicle jump: sit at the wheel of a vehicle, then press the key");
        else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) notify("Vehicle jump: you are a passenger here, and only the driver can do it");
        else if (now < nextJump || ENTITY::IS_ENTITY_IN_AIR(v)) {}  // the one-second wait or still in the air: quiet
        else if (ENTITY::IS_ENTITY_IN_WATER(v)) notify("Vehicle jump: your vehicle is in the water. Drive onto land first");
        else {
            nextJump = now + 1000;
            fling(v, ENTITY::GET_ENTITY_SPEED(v), kVehicleLeapUp);
            logLine("VINCO: vehicle jump (key)");
        }
    }
    keyWas = down;
}

void tickCleanMode() {
    const vhpanels::ByPlayer answer;
    static bool keyWas = false;
    static const int kVk[] = {0, VK_PAUSE, VK_SCROLL, VK_END};
    const int vk = g_cleanKey > 0 && g_cleanKey < 4 ? kVk[g_cleanKey] : 0;
    const bool down = vk && keyDown(vk);
    if (down && !keyWas) {
        g_cleanMode = !g_cleanMode;
        logLine(g_cleanMode ? "VINCO: clean recording mode ON (key)" : "VINCO: clean recording mode OFF (key)");
        if (!g_cleanMode) notify("Clean recording has ended. What VINCØ draws is on the screen again");
    }
    keyWas = down;
}

void spawnLastAgain() {
    if (g_lastSpawnPage < 0) return notify("Nothing spawned from a catalogue yet in this session");
    if (g_lastSpawnGotIn) spawnAndGetIn([] { spawnLibraryRecord(g_lastSpawnPage, g_lastSpawnRecord); });
    else spawnLibraryRecord(g_lastSpawnPage, g_lastSpawnRecord);
}

void showFuelLevel() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    alignas(16) Vector3 capacity{}, level{};
    vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
    char b[160];
    snprintf(b, sizeof(b), "Fuel: %.2f of %.2f (raw %.3f / %.3f); nitrous %s, active %s", level.x, capacity.x, level.x,
             capacity.x, vh::invoke<BOOL>(0xCAC43A3DF62352DDull, v) ? "fitted" : "none",
             vh::invoke<BOOL>(0x6A3A984C13B3B0E7ull, v) ? "yes" : "no");
    notify(b);
}

// The candidate list and per-native diagnostics. Scans write them on this fiber;
// the catalog worker serializes the candidates on its own thread.
vhcandidates::CandidateStore g_candidates;
vhdiscovery::NativeScanDiagnostics g_diagPeds, g_diagVehicles;
struct OtherSourceDiagnostics {
    uint32_t currentVehicle = 0, aimed = 0, aimedProps = 0, duplicates = 0, errors = 0;
    uint32_t sweepRays = 0, sweepHits = 0, sweepProps = 0;  // prop sweep (2026-12-14)
} g_diagOther;
uint64_t g_lastScanDurationUs = 0;
uint64_t g_lastPlayerModel = 0, g_lastSecondaryModel = 0;
constexpr uint64_t kStoryModels[] = {0x6B13B6B43F959856, 0xFBF1DAE41545B75D};  // Lucia, Jason: never in the library of people
uint64_t g_nativeCallsTotal = 0;
vhdiscovery::ScanVerdict g_lastPedVerdict = vhdiscovery::ScanVerdict::NotRun;
vhdiscovery::ScanVerdict g_lastVehicleVerdict = vhdiscovery::ScanVerdict::NotRun;
ULONGLONG g_lastRawLogAt = 0;

constexpr uint64_t kNearbyPedsNative = 0x8173B594DC070A03ull;      // GET_PED_NEARBY_PEDS (corroborated)
constexpr uint64_t kNearbyVehiclesNative = 0x05DEF27D30079634ull;  // GET_PED_NEARBY_VEHICLES (corroborated)
constexpr std::size_t kNearbyCapacity = 48;  // entry slots offered per call; deliberately not raised

// The nearby natives write through a pointer whose array ABI is not verified. The
// buffer therefore lives in one page between two PAGE_NOACCESS guard pages: a write
// or read before/after it faults (and nativeCall's SEH handler reports it) instead
// of corrupting the fiber stack. Allocated once; no per-scan allocation.
struct GuardedCells {
    uint8_t* region = nullptr;
    uint64_t* cells = nullptr;
    std::size_t count = 0;
    bool failed = false;

    bool ready() {
        if (cells) return true;
        if (failed) return false;
        SYSTEM_INFO info{};
        GetSystemInfo(&info);
        const std::size_t page = info.dwPageSize ? info.dwPageSize : 4096;
        region = static_cast<uint8_t*>(VirtualAlloc(nullptr, page * 3, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS));
        DWORD old = 0;
        if (!region || !VirtualProtect(region + page, page, PAGE_READWRITE, &old)) {
            if (region) VirtualFree(region, 0, MEM_RELEASE);
            region = nullptr;
            failed = true;
            return false;
        }
        cells = reinterpret_cast<uint64_t*>(region + page);
        count = std::min<std::size_t>(page / sizeof(uint64_t), 512);
        return true;
    }
    void release() {
        if (region) VirtualFree(region, 0, MEM_RELEASE);
        region = nullptr;
        cells = nullptr;
        count = 0;
    }
} g_nearbyBuffer;
uint64_t g_beforeImage[512];
vhdiscovery::DecodeResult g_decode;

// Indirect result of the nearby natives (see nearby_entity_buffer.h): the game's own list is
// copied, never dereferenced. Remembered variant per native: [0] peds, [1] vehicles.
uint64_t g_indirectCells[vhdiscovery::kIndirectMaxBytes / 8];
vhdiscovery::DecodeResult g_indirectTry;
int g_indirectVariant[2] = {-1, -1};

// Copies what can be read from the front and says how many bytes that was. For lists whose length nobody knows.
std::size_t copyGameMemory(uint64_t address, void* out, std::size_t bytes) {
    if (!address || !out || !bytes) return 0;
    if (vinco::image::copyOut(address, out, bytes)) return bytes;
    constexpr std::size_t kPage = 4096;  // it ends somewhere in between: page by page, up to the first one that cannot be read
    std::size_t done = 0;
    while (done < bytes) {
        const std::size_t piece = std::min(bytes - done, kPage - static_cast<std::size_t>((address + done) % kPage));
        if (!vinco::image::copyOut(address + done, static_cast<uint8_t*>(out) + done, piece)) break;
        done += piece;
    }
    return done;
}

// ---- Wallet cash through the game's inventory (wallet_inventory.h) ----
// Under SEH, without asking Windows about the region first (2026-12-22): that question costs milliseconds under the layer, and
// localInventory asks it 15 times. The garage list took 48 to 82 ms at every opening of its page.
namespace vhgaragegame { bool sehCopyBytes(uint64_t address, void* out, std::size_t bytes); }
template <typename T>
bool readGame(uint64_t address, T& out) {
    return vhgaragegame::sehCopyBytes(address, &out, sizeof(T));
}


bool gameCodeMatches(uint64_t address, const uint8_t* want, std::size_t size) {
    uint8_t got[32] = {};
    if (size > sizeof(got)) return false;
    return vhwallet::bytesMatch(got, vhgaragegame::sehCopyBytes(address, got, size) ? size : 0, want, size);
}

// The local player's inventory, after the build, code-byte and ped-pool checks. Empty message = ok.
std::string localInventory(const char* who, uint64_t& base, uint64_t& inventory) {
    const vinco::ledger::Access a = vinco::ledger::open(who);
    base = a.base, inventory = a.inv;
    return a.text;
}

// ---- The bank account: everything about bookings is in game/ledger.h -----------------------------------------------
namespace vhgaragegame { std::string backUpSaves(std::string* where, const wchar_t* what); std::vector<std::filesystem::path> saveDataRoots(); }
int bodyWho();

struct { int64_t amount = 0; ULONGLONG until = 0; } g_bankConfirm;

void bankDeposit(int64_t amount) {
    const ULONGLONG now = GetTickCount64();
    if (g_bankConfirm.amount != amount || now > g_bankConfirm.until) {
        g_bankConfirm = {amount, now + 5000};
        return notify("Bank: press again within 5 s to deposit $" + std::to_string(amount) +
                      " - this changes the save, there is no undo");
    }
    g_bankConfirm = {};
    notify(vinco::ledger::accountIn(amount).text);
}

// "My own amount": the digits count; $ , . and spaces are ignored. Nothing is paid in here.
void askBankAmount() {
    startTextEdit(CASH_P, "Bank amount", [](std::string text) {
        int64_t value = 0;
        for (const char c : text)
            if (c >= '0' && c <= '9' && value <= vinco::ledger::kAccountLimit) value = value * 10 + (c - '0');
        if (value < 1) return notify("Bank amount: no number typed");
        g_bankOwnAmount = std::min<int64_t>(value, vinco::ledger::kAccountLimit);
        notify("Bank amount: $" + std::to_string(g_bankOwnAmount) + " - now press Deposit to bank");
    }, nullptr);
    notify("Bank amount: type the number, Enter keeps it, Esc cancels");
}
// Confirm dialog accepted: that was the first press, so the deposit runs now.
void bankDepositConfirmed(int64_t amount) {
    if (amount <= 0) return askBankAmount();
    g_bankConfirm = {amount, GetTickCount64() + 5000};
    bankDeposit(amount);
}

// ---- Entity pool inspector (read only) ---------------------------------------------------------------------
// Pool globals of build 1794606036 (checked: the load sites below, places in the game's code, resolve exactly to
// these globals). Pool header: +0x00 storage, +0x08 slot size, +0x0C slot count,
// +0x28 flag words (uint32 per slot), +0x30 live mask - the same layout the wallet code already reads for peds.
struct PoolSite { const char* name; uint64_t site, global; uint8_t opcode[3]; uint8_t tail[12]; };
constexpr PoolSite kPoolSites[] = {
    {"Peds", 0x0003CFAC, 0x0ABB6918, {0x48, 0x8B, 0x0D}, {0x89, 0xC2, 0x81, 0xE2, 0xFF, 0xFF, 0x01, 0x00, 0x4C, 0x8B, 0x41, 0x28}},
    {"Vehicles", 0x00008C36, 0x0ABBE8C8, {0x48, 0x8B, 0x0D}, {0x89, 0xD0, 0x25, 0xFF, 0xFF, 0x01, 0x00, 0x4C, 0x8B, 0x41, 0x28, 0x45}},
    {"Objects", 0x000037C8, 0x0ABBE2E8, {0x48, 0x8B, 0x05}, {0x89, 0xD1, 0x81, 0xE1, 0xFF, 0xFF, 0x01, 0x00, 0x4C, 0x8B, 0x40, 0x28}},
};

std::string readEntityPools() {
    if (!vhcompat::known()) return "Pools: only for game build 1794606036";
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    std::string text = "Pools:";
    for (const PoolSite& ps : kPoolSites) {
        int32_t disp = 0;
        uint64_t pool = 0, storage = 0, flags = 0;
        uint32_t stride = 0, count = 0, mask = 0;
        char b[120];
        if (!gameCodeMatches(base + ps.site, ps.opcode, 3) || !readGame(base + ps.site + 3, disp) ||
            ps.site + 7 + static_cast<int64_t>(disp) != ps.global || !gameCodeMatches(base + ps.site + 7, ps.tail, sizeof(ps.tail))) {
            snprintf(b, sizeof(b), " %s code differs;", ps.name);
        } else if (!readGame(base + ps.global, pool) || !vhwallet::plausiblePointer(pool) || !readGame(pool, storage) ||
                   !readGame(pool + 0x08, stride) || !readGame(pool + 0x0C, count) || !readGame(pool + 0x28, flags) ||
                   !readGame(pool + 0x30, mask) || !vhwallet::plausiblePointer(storage) || !vhwallet::plausiblePointer(flags) ||
                   stride < 0x10 || stride > 0x10000 || count == 0 || count > 0x20000) {
            snprintf(b, sizeof(b), " %s header not plausible;", ps.name);
        } else {
            std::vector<uint32_t> words(count);
            const std::size_t want = static_cast<std::size_t>(count) * 4;
            const std::size_t got = copyGameMemory(flags, words.data(), want);
            uint32_t live = 0;
            for (std::size_t i = 0; i < got / 4; ++i) live += vhwallet::slotAlive(words[i], mask) ? 1u : 0u;
            snprintf(b, sizeof(b), " %s %u/%u (slot 0x%X)%s;", ps.name, live, count, stride, got == want ? "" : " partial");
        }
        text += b;
    }
    if (text.back() == ';') text.pop_back();
    logLine(("VINCO: " + text).c_str());
    return text;
}


#include "forward/K6.names.inc"
std::vector<std::string> g_nameGuesses;  // VINCO_NameGuesses.txt
std::unordered_map<Hash, size_t> g_guessByHash;  // joaat(guess) -> index: one hash per guess, once per load

std::string loadNameGuesses() {
    g_nameGuesses.clear();
    g_guessByHash.clear();  // with the list: its numbers point into it, also when the file is gone now
    std::ifstream in(dataFolder() / "VINCO_NameGuesses.txt");
    if (!in) return "Explorer: no VINCO_NameGuesses.txt in the folder mods\\VINCO (optional, one name per line)";
    std::string line;
    while (std::getline(in, line) && g_nameGuesses.size() < 5000) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line[start] == '#') continue;
        g_nameGuesses.push_back(line.substr(start));
    }
    g_guessByHash.clear();
    for (size_t i = 0; i < g_nameGuesses.size(); ++i) g_guessByHash.emplace(joaat(g_nameGuesses[i].c_str()), i);
    return "Explorer: " + std::to_string(g_nameGuesses.size()) + " name guesses loaded";
}

std::string nameForHash(Hash hash, const char* const* builtIn, size_t builtInCount) {
    // The built-in names hashed once per list (2026-12-20: 168 weather types x 240 names were hashed again each time).
    static const char* const* cachedFor = nullptr;
    static std::unordered_map<Hash, const char*> builtInByHash;
    if (cachedFor != builtIn || builtInByHash.empty()) {
        builtInByHash.clear();
        for (size_t i = 0; i < builtInCount; ++i) builtInByHash.emplace(joaat(builtIn[i]), builtIn[i]);
        cachedFor = builtIn;
    }
    if (const auto f = builtInByHash.find(hash); f != builtInByHash.end()) return f->second;
    if (const auto f = g_guessByHash.find(hash); f != g_guessByHash.end()) return g_nameGuesses[f->second];
    return {};
}

namespace vhgaragegame { bool sehCopyBytes(uint64_t address, void* out, std::size_t bytes); }  // a plain copy under SEH
std::string readGameWeatherList() {
    // 2026-12-20: the table rows are copied under SEH without asking Windows first (672 VirtualQuery calls held the game
    // 864 ms at start under the layer, log of 2026-12-20); each row once as a block.
    auto row = [](uint64_t address, void* out, std::size_t bytes) {
        return vhwallet::plausiblePointer(address) && vhgaragegame::sehCopyBytes(address, out, bytes);
    };
    constexpr uint64_t kWeatherCountRva = 0x0AB45E80, kWeatherTableRva = 0x0AB45EB8, kWeatherStride = 0x38;
    if (!vhcompat::known()) return "Explorer: only for game build 1794606036";
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    uint32_t count = 0;
    uint64_t table = 0;
    if (!readGame(base + kWeatherCountRva, count) || !readGame(base + kWeatherTableRva, table) || count == 0 ||
        count > 512 || !vhwallet::plausiblePointer(table))
        return "Explorer: weather table not readable (count " + std::to_string(count) + ")";
    if (g_nameGuesses.empty()) loadNameGuesses();
    g_gameWeathers.clear();
    std::vector<std::string> options;
    size_t named = 0;
    // One log write for the whole list (2026-12-19: 168 single lines, each flushed, held the menu 368 ms).
    std::string lines;
    lines.reserve(count * 64);
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t record[kWeatherStride] = {};
        if (!row(table + i * kWeatherStride, record, sizeof(record))) break;
        Hash hash = 0;
        memcpy(&hash, record, sizeof(hash));
        // Per-type snow amount, as the game's snow function reads it: record+0x28 -> data, float at +0x1C.
        uint64_t params = 0;
        memcpy(&params, record + 0x28, sizeof(params));
        float snow = -1.f;
        if (!row(params + 0x1C, &snow, sizeof(snow))) snow = -1.f;
        if (!hash || std::find(g_gameWeathers.begin(), g_gameWeathers.end(), hash) != g_gameWeathers.end()) continue;
        g_gameWeathers.push_back(hash);
        std::string name = nameForHash(hash, kWeatherNameGuesses, std::size(kWeatherNameGuesses));
        char hex[16];
        snprintf(hex, sizeof(hex), "0x%08X", hash);
        named += !name.empty();
        options.push_back(name.empty() ? hex : name);
        char snowText[32];
        snprintf(snowText, sizeof(snowText), snow >= 0.f ? ", snow %.2f" : ", snow ?", snow);
        lines += "\n    explorer weather " + std::to_string(g_gameWeathers.size()) + ": " + hex +
                 (name.empty() ? std::string(" (unknown name)") : " = " + name) + snowText;
    }
    logLine(("VINCO: explorer: the game's weather list (" + std::to_string(g_gameWeathers.size()) + " types)" + lines).c_str());
    for (MenuRow& item : g_book.sheets[WEATHER_P].rows)
        if (item.oneOf.at == &g_gameWeatherIndex) item.oneOf.texts = options.empty() ? std::vector<std::string>{"(empty)"} : options;
    g_gameWeatherIndex = 0;
    return "Explorer: " + std::to_string(g_gameWeathers.size()) + " weather types in the game, " + std::to_string(named) +
           " named - list in the VINCOHook log (VINCO/logs) and WORLD > Time & weather > Game weather list";
}

// ---- Story status: relationship (Jason & Lucia) and criminal status per protagonist ----
// Reading is passive; setting is confirmed in game 2026-12-08 (it changes the save, so it asks first and reads back).
//   0x079CC8ACD422F8FD()            -> relationship tier 0..3
//   0x3F29BC097139E9E0(tier 0..3)   set relationship tier
//   0x6FD083FFCF8D1155(character)   -> temperament tier: 2,4,5,7 = Psycho..Professional, 6 = not found
//   0xDBC5FD94E329B1B7(character)   -> temperament score (float)
//   0x4FA3A918D3A62600(character, score)
//   0xB99BA0E3611EFFBB(character, 0)  takes a forced status away, before every apply: it would hide the score
const char* kRelationshipTiers[] = {"1/4 Running on Empty", "2/4", "3/4", "4/4 Hot Together"};
const char* kCriminalTiers[] = {"1/4 Psycho", "2/4", "3/4", "4/4 Professional"};
constexpr int kCriminalGameTier[] = {2, 4, 5, 7};
constexpr int kTemperamentNotFound = 6;
struct StoryCharacter { const char* name; Hash hashes[2]; };
// Which of the two hashes answers depends on the save: the first one is asked first.
constexpr StoryCharacter kStoryCharacters[] = {{"Jason", {0x072B3FF4u, 0x257E5BACu}},
                                               {"Lucia", {0xD058819Fu, 0x2FE5AF54u}}};
int g_relTarget = 3, g_crimTarget[2] = {3, 3};
struct {
    int relationship = -1;            // 0..3, -1 unknown
    int criminal[2] = {-1, -1};       // 0..3, -1 unknown
    int rawTier[2] = {0, 0};          // game value (2/4/5/7, 6 = not found)
    Hash active[2] = {0, 0};          // character hash that answered
    int pendingRel = -1;              // relationship set, read back later
    ULONGLONG relDue = 0;
} g_story;
// Row positions on the Story page that show the current values.
constexpr size_t kStoryRelRow = 0, kStoryCrimRow[2] = {3, 6};

int criminalFromGameTier(int tier) {
    for (int i = 0; i < 4; ++i)
        if (kCriminalGameTier[i] == tier) return i;
    return -1;
}

// First hash of the character that the game knows (tier != 6), or 0.
Hash storyCharacterHash(int character, int* tier) {
    for (Hash hash : kStoryCharacters[character].hashes) {
        const int t = PLAYER::_0x6FD083FFCF8D1155(hash);
        if (t != kTemperamentNotFound) {
            if (tier) *tier = t;
            return hash;
        }
    }
    if (tier) *tier = kTemperamentNotFound;
    return 0;
}

void storyUpdateRows() {
    if (g_book.sheets.size() <= STORY_P || g_book.sheets[STORY_P].rows.size() <= kStoryCrimRow[1]) return;
    auto& items = g_book.sheets[STORY_P].rows;
    items[kStoryRelRow].caption = std::string("Relationship now: ") +
                                (g_story.relationship >= 0 ? kRelationshipTiers[g_story.relationship] : "unknown (Refresh)");
    for (int c = 0; c < 2; ++c) {
        std::string value;
        if (g_story.criminal[c] >= 0) value = kCriminalTiers[g_story.criminal[c]];
        else if (g_story.rawTier[c] == kTemperamentNotFound) value = "not found in this save";
        else if (g_story.rawTier[c]) value = "game value " + std::to_string(g_story.rawTier[c]);
        else value = "unknown (Refresh)";
        items[kStoryCrimRow[c]].caption = std::string(kStoryCharacters[c].name) + " criminal status now: " + value;
    }
}

std::string storyRefresh() {
    const int rel = PLAYER::_0x079CC8ACD422F8FD();
    g_story.relationship = rel >= 0 && rel <= 3 ? rel : -1;
    char b[320];
    int n = snprintf(b, sizeof(b), "Story: relationship tier %d", rel);
    for (int c = 0; c < 2; ++c) {
        int tier = 0;
        g_story.active[c] = storyCharacterHash(c, &tier);
        g_story.rawTier[c] = tier;
        g_story.criminal[c] = criminalFromGameTier(tier);
        if (n > 0 && static_cast<size_t>(n) < sizeof(b))
            n += snprintf(b + n, sizeof(b) - static_cast<size_t>(n), "; %s 0x%08X tier %d", kStoryCharacters[c].name,
                          g_story.active[c], tier);
    }
    logForNotify(b);
    storyUpdateRows();
    return b;
}

// Brings one of the two to a status, 0 to 3. True: the game says so itself afterwards.
bool storyApplyCriminal(Hash hash, int target) {
    // The limits between the four lie at -71, -41 and -11, the scale goes from -100 to +10: the middle of each band.
    constexpr float kMiddle[] = {-86.f, -56.f, -26.f, 4.f};
    target = std::clamp(target, 0, 3);
    const auto status = [hash] { return criminalFromGameTier(PLAYER::_0x6FD083FFCF8D1155(hash)); };
    if (!hash || PLAYER::_0x6FD083FFCF8D1155(hash) == kTemperamentNotFound) return false;  // not in this save: nothing is written
    PLAYER::_0xB99BA0E3611EFFBB(static_cast<int>(hash), 0);  // a forced status would hide the score
    if (status() == target) return true;
    const float before = PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(hash));
    if (!std::isfinite(before)) return logLine("VINCO: story: the score behind the status cannot be read - nothing set"), false;
    PLAYER::_0x4FA3A918D3A62600(hash, kMiddle[target]);
    const int now = status();
    if (now != target) PLAYER::_0x4FA3A918D3A62600(hash, before);
    char b[160];
    snprintf(b, sizeof(b), "VINCO: story: 0x%08X: score %.1f -> %.1f gives status %d, wanted %d%s", hash, before, kMiddle[target], now + 1, target + 1,
             now == target ? "" : ", old score put back");
    logLine(b);
    return now == target;
}

void storySetCriminal(int character) {
    const int target = std::clamp(g_crimTarget[character], 0, 3);
    int tier = 0;
    const Hash hash = storyCharacterHash(character, &tier);
    if (!hash) return notify(std::string("Story: ") + kStoryCharacters[character].name + " not found in this save - nothing set");
    const int before = criminalFromGameTier(tier);  // read before the change (the refresh below shows the new value)
    const bool ok = storyApplyCriminal(hash, target);
    storyRefresh();
    char b[200];
    snprintf(b, sizeof(b), "Story: %s criminal status %s -> %s (%s)", kStoryCharacters[character].name,
             before >= 0 ? kCriminalTiers[before] : "?", kCriminalTiers[target],
             ok ? "confirmed by read-back" : "not reached, old score restored");
    notify(b);
}

void storySetRelationship() {
    const int target = std::clamp(g_relTarget, 0, 3);
    PLAYER::_0x3F29BC097139E9E0(target);
    g_story.pendingRel = target;
    g_story.relDue = GetTickCount64() + 500;  // read back after the game processed it
    notify(std::string("Story: relationship ") + kRelationshipTiers[target] + " requested, checking...");
}

void tickStory() {
    if (g_story.pendingRel < 0 || GetTickCount64() < g_story.relDue) return;
    const int target = g_story.pendingRel;
    g_story.pendingRel = -1;
    storyRefresh();
    const std::string text = std::string("Story: relationship ") + kRelationshipTiers[target] +
                             (g_story.relationship == target ? " confirmed by read-back"
                                                             : " did not take (the game may block it, see docs)");
    notify(text);
}

void buildStoryPage() {
    std::vector<std::string> rel(kRelationshipTiers, kRelationshipTiers + 4), crim(kCriminalTiers, kCriminalTiers + 4);
    auto info = [](std::string label, std::string d) {
        MenuRow i;
        i.caption = std::move(label);  // plain row: click selects it, nothing to run
        i.help = std::move(d);
        return i;
    };
    const std::string readNote = "Read with the game's own getter when you press Refresh (no polling).";
    g_book.sheets[STORY_P] = {"Story & Relationships", {
        info("Relationship now: unknown (Refresh)", "Jason & Lucia relationship tier, native 0x079CC8ACD422F8FD(). " + readNote),
        oneOf("Relationship target", &g_relTarget, rel).explain("Tier for the row below."),
        risky(confirmed(buttonFor("Set relationship once", [] { storySetRelationship(); }).explain(
            "0x3F29BC097139E9E0(tier 0..3) once, then read back after 0.5 s. The game can block this setter; the read-back "
            "tells. Changes the save's story state: back it up. Confirmed in game 2026-12-08."),
            "Set the relationship tier now? This changes the save's story state."),
            "Jason and Lucia's relationship is story state: dialogue and later missions may play differently."),
        info("Jason criminal status now: unknown (Refresh)", "Temperament tier 0x6FD083FFCF8D1155(character): game value "
             "2/4/5/7 = Psycho..Professional, 6 = character not in this save. " + readNote),
        oneOf("Jason target", &g_crimTarget[0], crim).explain("Status for the row below."),
        risky(confirmed(buttonFor("Set Jason criminal status once", [] { storySetCriminal(0); }).explain(
            "0xB99BA0E3611EFFBB(character, 0), then temperament score 0x4FA3A918D3A62600 until the tier reads back as wanted; "
            "otherwise the old score is written back. Changes the save: back it up. Confirmed in game 2026-12-08."),
            "Set Jason's criminal status now? This changes the save."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it."),
        info("Lucia criminal status now: unknown (Refresh)", "Same getter as Jason, Lucia's character hash. " + readNote),
        oneOf("Lucia target", &g_crimTarget[1], crim).explain("Status for the row below."),
        risky(confirmed(buttonFor("Set Lucia criminal status once", [] { storySetCriminal(1); }).explain(
            "Same as Jason, with Lucia's character hash. Changes the save: back it up. Confirmed in game 2026-12-08."),
            "Set Lucia's criminal status now? This changes the save."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it."),
        buttonFor("Refresh current status", [] { notify(storyRefresh()); }).explain(
                  "Reads relationship and both criminal statuses now; the raw values go to the VINCOHook log (VINCO/logs)."),
        risky(onOff("Hold both criminal statuses at the targets", &g_crimHold, [](bool on) { if (!on) criminalHoldRelease(); }).explain(
            "Every 3 s: when a character's status differs from its target above, or its condition is cracked or "
            "irredeemable (0x8E7E5529D775CC9F), the same apply as the Set rows runs. The first change keeps the old "
            "score and condition; OFF writes them back. Confirmed in game 2026-12-11."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it.",
            "Hold the criminal statuses now? This changes the save while it is ON."),
        risky(onOff("Freeze mission timers", &g_freezeTimers, [](bool on) {
                if (!setScriptClockFrozen(on ? TRUE : FALSE)) {
                    g_freezeTimers = false;
                    return notify("Freeze mission timers: not possible on this version of the game (see the VINCOHook log)");
                }
                notify(on ? "Mission timers frozen" : "Mission timers run again (no time is caught up)");
            }).explain(
            "VINCOHook stops GET_GAME_TIMER for the game's scripts: mission countdowns compare a start time with this "
            "clock, so they stand still. The menu keeps the real clock. OFF lets the clock go on from where it stopped, "
            "so no countdown jumps ahead. Missions that count frame times themselves are not stopped. Confirmed in game 2026-12-21."),
            "Every game script sees the stopped clock while this is ON: phone, cutscene waits, police and AI timers can "
            "hang until you switch it OFF.",
            "Freeze the clock of all game scripts? Things that wait for time may hang until you switch it OFF."),
        risky(lab(buttonFor("Force mission fail", [] { forceMissionFail(); }),
            "God mode, Zero damage and Full damage proofs go OFF, then SET_ENTITY_HEALTH(you, 0). In a mission the game's "
            "own fail and retry screen follows; outside one it is an ordinary death."),
            "Your character dies: outside a mission the game takes its usual hospital fee.",
            "Kill your character now to fail the mission?"),
    }};
}

// Read-only probe: named weather/clock getters plus unnamed zero-argument getters that sit next to the
// weather code in the handler table (position only hints at meaning). Everything goes to the VINCOHook log (VINCO/logs).
std::string readWeatherProbe() {
    if (g_nameGuesses.empty()) loadNameGuesses();
    auto weatherName = [](Hash h) {
        std::string name = nameForHash(h, kWeatherNameGuesses, std::size(kWeatherNameGuesses));
        char hex[16];
        snprintf(hex, sizeof(hex), "0x%08X", h);
        return name.empty() ? std::string(hex) : name + " (" + hex + ")";
    };
    char b[512];
    snprintf(b, sizeof(b),
             "Probe: weather %s -> %s; snow %.3f rain %.3f wind %.2f; date %02d.%02d.%d, %d ms/game-minute; "
             "unnamed 0xDBF781FA=%.3f 0x3F3ACBCC=%d 0xA8DEA124=%d 0x538F38AD=%d",
             weatherName(MISC::GET_PREV_WEATHER_TYPE_HASH_NAME()).c_str(),
             weatherName(MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME()).c_str(), MISC::GET_SNOW_LEVEL(),
             MISC::GET_RAIN_LEVEL(), MISC::GET_WIND_SPEED(), CLOCK::GET_CLOCK_DAY_OF_MONTH(),
             CLOCK::GET_CLOCK_MONTH() + 1, CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE(),
             MISC::_0xDBF781FADEF18E60(), _UNNAMED::_0x3F3ACBCC0677FAF4(), _UNNAMED::_0xA8DEA12430B4DBDA(),
             static_cast<int>(_UNNAMED::_0x538F38AD956F1774()));
    logLine((std::string("VINCO: ") + b).c_str());
    return b;
}

// Vignette and screen effects off (2026-12-19, Lab): every 0.5 s the scripts' timecycle modifier is cleared
// (CLEAR_TIMECYCLE_MODIFIER, when GET_TIMECYCLE_MODIFIER_INDEX says one is set) and the animated screen effects are
// stopped (ANIMPOSTFX_STOP_ALL). Left alone while the menu's own Vision filter or night vision is on.
// The darker screen edges of the weather itself are not a modifier: the layer's own Vignette / Dark screen edges
// options (VODKA F10 menu) take those out in the shaders.
bool g_noScreenEffects = false;
int g_noFxLastIndex = -2;
void tickNoScreenEffects() {
    if (!g_noScreenEffects || g_visionMode || g_labs.nightVision || g_rain) return;
    const int index = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
    if (index != g_noFxLastIndex) {
        g_noFxLastIndex = index;
        logLine(("VINCO: screen effects off: timecycle modifier index " + std::to_string(index) +
                 (index >= 0 ? " (cleared)" : " (none set)")).c_str());
    }
    if (index >= 0) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    GRAPHICS::ANIMPOSTFX_STOP_ALL();
}

void applyGameWeather() {
    if (g_gameWeathers.empty()) return notify("Read the game's weather list first (RESEARCH > Explorer)");
    const Hash hash = g_gameWeathers[static_cast<size_t>(std::clamp(g_gameWeatherIndex, 0, static_cast<int>(g_gameWeathers.size()) - 1))];
    ::vhfault::step("weather-set");
    if (!(g_wish.nature.skyStays ? vinco::weather::set(hash, GetTickCount64()) : vinco::weather::once(hash, GetTickCount64()))) return notify("Weather: the game did not take it");
    char b[64];
    snprintf(b, sizeof(b), "Weather set to 0x%08X", hash);
    notify(b);
}

std::string bagTake(uint32_t item, int count) { return vinco::ledger::takeGoods(item, count).text; }

struct IndirectOutcome {
    uint64_t address = 0;
    std::size_t bytes = 0;
    int variant = -1;
    uint32_t exists[vhdiscovery::kIndirectVariants] = {};
};

// Copies the list behind `address` and decodes it with every variant; the variant with the most
// references DOES_ENTITY_EXIST confirms replaces g_decode. No hit: g_decode is left as it was.
IndirectOutcome decodeIndirect(bool peds, uint64_t address) {
    IndirectOutcome o;
    o.address = address;
    o.bytes = copyGameMemory(address, g_indirectCells, sizeof(g_indirectCells));
    const std::size_t cells = o.bytes / sizeof(uint64_t);
    if (cells < 2) return o;
    int& remembered = g_indirectVariant[peds ? 0 : 1];
    auto tryVariant = [&](int v) {
        vhdiscovery::decodeIndirectVariant(g_indirectCells, cells, v, g_indirectTry);
        uint32_t hits = 0;
        for (const Entity& e : g_indirectTry.entities)
            if (ENTITY::DOES_ENTITY_EXIST(e)) ++hits;
        o.exists[v] = hits;
        if (hits > (o.variant >= 0 ? o.exists[o.variant] : 0u)) {
            o.variant = v;
            g_decode = g_indirectTry;
        }
    };
    if (remembered >= 0) {
        tryVariant(remembered);
        if (o.variant >= 0) return o;
    }
    for (int v = 0; v < vhdiscovery::kIndirectVariants; ++v)
        if (v != remembered) tryVariant(v);
    if (o.variant >= 0 && o.variant != remembered) {
        remembered = o.variant;
        if (g_catalogLogger) {
            char line[200];
            snprintf(line, sizeof(line), "indirect %s list: using %s (existing H1/S2 %u, H2/S2 %u, H0/S2 %u)",
                     peds ? "peds" : "vehicles", vhdiscovery::indirectVariantName(o.variant), o.exists[0], o.exists[1],
                     o.exists[2]);
            g_catalogLogger->QueueDiagnostic(line);
        }
    }
    return o;
}
std::vector<Entity> g_seenThisScan;

enum class BufferInit { Zero, Canary, CanaryHeader1 };
const char* bufferInitName(BufferInit init) {
    return init == BufferInit::Zero ? "zero" : init == BufferInit::Canary ? "canary" : "canary-h1";
}

// Cell 0 = capacity (the 0.3.4 convention). Zero: everything else 0 (0.3.4 production).
// Canary: data cells hold kCanary, so unwritten slots are visible. CanaryHeader1: also cell 1.
void prepareBuffer(BufferInit init) {
    uint64_t* cells = g_nearbyBuffer.cells;
    const std::size_t n = g_nearbyBuffer.count;
    const uint64_t fill = init == BufferInit::Zero ? 0 : vhdiscovery::kCanary;
    for (std::size_t i = 0; i < n; ++i) cells[i] = fill;
    cells[0] = kNearbyCapacity;
    if (init != BufferInit::CanaryHeader1) cells[1] = 0;
    std::memcpy(g_beforeImage, cells, n * sizeof(uint64_t));
}

struct RawNativeResult {
    uint64_t ret0 = 0, ret1 = 0;
    int fault = 0;
};

// Raw call so the return cells (whether it returns anything is not certain) and the
// fault code are visible. Same argument cells as PED::GET_PED_NEARBY_*.
RawNativeResult callNearbyNative(bool peds, Ped player) {
    nativeInit(peds ? kNearbyPedsNative : kNearbyVehiclesNative);
    vh::push(player);
    vh::push(static_cast<Any>(reinterpret_cast<uintptr_t>(g_nearbyBuffer.cells)));
    if (peds) vh::push(-1);
    const uint64_t* ret = nativeCall();
    RawNativeResult result;
    result.ret0 = ret[0];
    result.ret1 = ret[1];
    result.fault = nativeLastFault();
    ++g_nativeCallsTotal;
    return result;
}

std::string utcNow() {
    SYSTEMTIME t;
    GetSystemTime(&t);
    char b[32];
    snprintf(b, sizeof(b), "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
             t.wSecond, t.wMilliseconds);
    return b;
}

float distanceBetween(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

struct ScanContext {
    Ped player, other;
    Vector3 playerPos;
    uint64_t pass = 0;
    std::string now;
    vhdiscovery::ValidationPolicy policy;
};

// Stage 2+3 for one reference: read facts, stopping at the first failed check.
vhdiscovery::EntityFacts readFacts(Entity e, vhdiscovery::ExpectedKind expected, const ScanContext& ctx) {
    using vhdiscovery::ExpectedKind;
    vhdiscovery::EntityFacts f;
    f.nonNull = e.valid();
    if (!f.nonNull) return f;
    f.exists = ENTITY::DOES_ENTITY_EXIST(e) != FALSE;
    if (!f.exists) return f;
    f.isPed = ENTITY::IS_ENTITY_A_PED(e) != FALSE;
    if (!f.isPed) {
        f.isVehicle = ENTITY::IS_ENTITY_A_VEHICLE(e) != FALSE;
        if (!f.isVehicle) f.isObject = ENTITY::IS_ENTITY_AN_OBJECT(e) != FALSE;
    }
    if ((expected == ExpectedKind::Ped && !f.isPed) || (expected == ExpectedKind::Vehicle && !f.isVehicle)) return f;
    f.distance = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), ctx.playerPos);
    f.distanceKnown = true;
    if (f.isPed) {
        f.isLocalPlayer = e == ctx.player;
        f.isSecondaryPlayer = ctx.other.valid() && e == ctx.other;
        if (!f.isLocalPlayer && !f.isSecondaryPlayer) f.playerFlag = PED::IS_PED_A_PLAYER(e) != FALSE;
        if (!f.isLocalPlayer && !f.isSecondaryPlayer && !f.playerFlag && ctx.policy.separateAnimals) {
            f.humanKnown = true;
            f.isHuman = PED::IS_PED_HUMAN(e) != FALSE;
        }
    }
    f.modelKey = ENTITY::GET_ENTITY_MODEL(e);  // full 64-bit key, never derived from a 32-bit hash
    return f;
}

bool toCandidateCategory(vhdiscovery::EntityCategory c, vhcandidates::Category& out) {
    switch (c) {
        case vhdiscovery::EntityCategory::Npc: out = vhcandidates::Category::Npc; return true;
        case vhdiscovery::EntityCategory::Animal: out = vhcandidates::Category::Animal; return true;
        case vhdiscovery::EntityCategory::Vehicle: out = vhcandidates::Category::Vehicle; return true;
        case vhdiscovery::EntityCategory::Prop: out = vhcandidates::Category::Prop; return true;
        default: return false;
    }
}

// Traits come from the live entity (entity natives only), once per model and session. Natives that
// take a model hash (IS_THIS_MODEL_A_BOAT, GET_VEHICLE_MODEL_NUMBER_OF_SEATS, GET_MODEL_DIMENSIONS)
// take one cell whose meaning (32-bit hash or 64-bit key) is unverified here, so they are not called.
std::unordered_set<std::string> g_traitsTried;
void recordTraits(Entity e, vhcandidates::Category category, const vhdiscovery::EntityFacts& facts,
                  const char* libraryType) {
    if (!g_traitsTried.insert(std::string(libraryType) + ':' + std::to_string(facts.modelKey)).second) return;
    if (g_catalogLogger->HasTraits(libraryType, "spawn_key64", facts.modelKey)) return;
    std::string traits;
    switch (category) {
        case vhcandidates::Category::Npc:
            traits = std::string(facts.humanKnown && facts.isHuman ? "Human" : "Ped") + " \xC2\xB7 " +
                     (PED::IS_PED_MALE(e) ? "male" : "female");
            break;
        case vhcandidates::Category::Animal: traits = "Animal \xC2\xB7 non-human ped"; break;
        case vhcandidates::Category::Vehicle: {
            const int passengers = VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(e);
            traits = passengers >= 0 && passengers < 32 ? "Vehicle \xC2\xB7 " + std::to_string(passengers + 1) + " seats"
                                                        : std::string("Vehicle");
            break;
        }
        case vhcandidates::Category::Prop: traits = "Object \xC2\xB7 aimed target"; break;
        default: return;
    }
    g_catalogLogger->SetTraits(libraryType, "spawn_key64", facts.modelKey, traits);
}

// Stages 2-4 for one reference. Returns the classification for the caller's counters.
vhdiscovery::EntityCategory processEntity(Entity e, vhdiscovery::ExpectedKind expected, const ScanContext& ctx,
                                          const char* source, vhdiscovery::NativeScanDiagnostics* diag) {
    if (std::find(g_seenThisScan.begin(), g_seenThisScan.end(), e) != g_seenThisScan.end()) {
        if (diag) ++diag->duplicates; else ++g_diagOther.duplicates;
        return vhdiscovery::EntityCategory::Rejected;
    }
    g_seenThisScan.push_back(e);
    const vhdiscovery::EntityFacts facts = readFacts(e, expected, ctx);
    if (facts.exists && diag) ++diag->validHandles;
    const vhdiscovery::Classification cls = vhdiscovery::validateAndClassify(facts, expected, ctx.policy);
    if (cls.reason != vhdiscovery::RejectReason::None) {
        if (diag) ++diag->errors; else ++g_diagOther.errors;
        if (sigWants(vhsignals::kFaults)) {
            char b[160];
            snprintf(b, sizeof(b), "rejected %s reference %016llX:%016llX (reason %d)", source,
                     static_cast<unsigned long long>(e.a), static_cast<unsigned long long>(e.b), static_cast<int>(cls.reason));
            sig(vhsignals::kFaults, b);
        }
        return vhdiscovery::EntityCategory::Rejected;
    }
    if (diag) {
        ++diag->validType;
        switch (cls.category) {
            case vhdiscovery::EntityCategory::Player: ++diag->players; break;
            case vhdiscovery::EntityCategory::Npc: ++diag->npcs; break;
            case vhdiscovery::EntityCategory::Animal: ++diag->animals; break;
            case vhdiscovery::EntityCategory::Vehicle: ++diag->vehicles; break;
            default: break;
        }
    }
    vhcandidates::Category category;
    if (!toCandidateCategory(cls.category, category)) return cls.category;  // players stop here
    const char* libraryType = vhcandidates::categoryLibraryType(category);
    if (g_readTraits) recordTraits(e, category, facts, libraryType);
    const std::string name = g_catalogLogger->ResolveName(libraryType, "spawn_key64", facts.modelKey);
    const auto recorded = g_candidates.Record(category, facts.modelKey, e.a, e.b, ctx.pass, source, name, ctx.now);
    if (recorded.created && diag) ++diag->newModelKeys;
    if (recorded.created && sigWants(vhsignals::kEntities)) {
        char b[160];
        snprintf(b, sizeof(b), "new %s model 0x%016llX via %s%s%s", libraryType, static_cast<unsigned long long>(facts.modelKey),
                 source, name.empty() ? "" : " - ", name.empty() ? "" : name.c_str());
        sig(vhsignals::kEntities, b);
    }
    // Libraries only grow through an explicit Accept; models already in one keep their counters current.
    g_catalogLogger->ObserveExisting(libraryType, "spawn_key64", facts.modelKey);
    return cls.category;
}

void resetScanFields(vhdiscovery::NativeScanDiagnostics& d) {
    const uint64_t calls = d.callsTotal;
    d = vhdiscovery::NativeScanDiagnostics{};
    d.callsTotal = calls;
}

// Stage 1 for one nearby native, then 2-4 for every decoded reference.
void scanNearby(bool peds, const ScanContext& ctx) {
    vhdiscovery::NativeScanDiagnostics& d = peds ? g_diagPeds : g_diagVehicles;
    resetScanFields(d);
    d.attempted = true;
    d.capacity = static_cast<uint32_t>(kNearbyCapacity);
    d.bound = nativeExists(peds ? kNearbyPedsNative : kNearbyVehiclesNative) != FALSE;
    if (!d.bound) { ++d.errors; return; }
    if (!g_nearbyBuffer.ready()) { ++d.errors; return; }

    const vhdiscovery::NearbyLayout& layout = vhdiscovery::layoutByIndex(g_layoutIndex);
    const std::size_t offeredCells = layout.headerCells + kNearbyCapacity * layout.strideCells;
    prepareBuffer(BufferInit::Zero);
    const RawNativeResult raw = callNearbyNative(peds, ctx.player);
    ++d.callsTotal;
    d.ret0 = raw.ret0;
    d.ret1 = raw.ret1;
    d.fault = raw.fault;
    const auto stats = vhdiscovery::analyzeWrites(g_beforeImage, g_nearbyBuffer.cells, g_nearbyBuffer.count, offeredCells);
    d.header0 = stats.header0;
    d.header1 = stats.header1;
    d.header0Changed = stats.header0Changed;
    d.header1Changed = stats.header1Changed;
    d.changedCells = static_cast<uint32_t>(stats.changedCells);
    d.changedBeyond = static_cast<uint32_t>(stats.changedBeyondExpected);
    d.rawCellCount = static_cast<uint32_t>(std::min<std::size_t>(std::size(d.rawCells), g_nearbyBuffer.count));
    for (uint32_t i = 0; i < d.rawCellCount; ++i) d.rawCells[i] = g_nearbyBuffer.cells[i];
    if (d.changedBeyond) ++d.errors;  // the native wrote past the capacity it was given
    if (d.fault) { ++d.errors; return; }

    vhdiscovery::decodeNearby(g_nearbyBuffer.cells, offeredCells, layout, kNearbyCapacity, stats.header0Changed, g_decode);
    if (g_decode.entities.empty() && vhdiscovery::isIndirectResult(stats)) {
        const IndirectOutcome io = decodeIndirect(peds, stats.header0);
        d.indirectAddress = io.address;
        d.indirectBytes = static_cast<uint32_t>(io.bytes);
        d.indirectVariant = io.variant;
        for (std::size_t i = 0; i < std::size(d.indirectCells) && i < io.bytes / sizeof(uint64_t); ++i)
            d.indirectCells[i] = g_indirectCells[i];
        // Cell 0 of our buffer held an address, and cell 0 of the copied list is not a verified count
        // (in game it is always larger than the 34 slots that fit, while slots inside hold nulls), so
        // a clamp here is not an error. The raw value is kept for the log line.
        d.indirectHead = io.bytes >= sizeof(uint64_t) ? g_indirectCells[0] : 0;
        g_decode.countClamped = false;
    }
    d.decoded = static_cast<uint32_t>(g_decode.entities.size());
    d.nullSlots = static_cast<uint32_t>(g_decode.nullSlots);
    d.unwrittenSlots = static_cast<uint32_t>(g_decode.unwrittenSlots);
    d.partialSlots = static_cast<uint32_t>(g_decode.partialSlots);
    d.duplicates += static_cast<uint32_t>(g_decode.duplicates);
    d.countClamped = g_decode.countClamped;
    d.truncated = g_decode.truncated;
    if (g_decode.countClamped) ++d.errors;
    if (g_decode.partialSlots) d.errors += static_cast<uint32_t>(g_decode.partialSlots);

    const auto expected = peds ? vhdiscovery::ExpectedKind::Ped : vhdiscovery::ExpectedKind::Vehicle;
    for (const Entity& candidate : g_decode.entities)
        processEntity(candidate, expected, ctx, peds ? "nearby-peds" : "nearby-vehicles", &d);
}

// ===================================================================== People and bodyguards (round 19)
// The people around come from GET_PED_NEARBY_PEDS through the guarded buffer, plus one hop: the lists of the people found, because
// the game's own list holds only about 16 entries.
// Never touches you, the other story character or a player ped.
std::vector<Ped> g_peopleList, g_guards;
Ped g_peopleSel;
int g_peopleRadius = 1, g_guardCount = 2;
bool g_riot = false, g_riotMe = false, g_war = false;
int g_riotLevel = 1, g_warSize = 1, g_warShells = 2;
// Riot crowd (2026-12-19): while Riot is on, the game is asked for more people (and with the last step more cars), so
// more join and the fight keeps going. Per-frame natives only; multiplied with the Pedestrians / Traffic rows.
int g_riotCrowd = 1;
extern const float kRiotCrowd[] = {1.f, 1.5f, 2.f, 3.f, 3.f};
bool g_guardsFollow = true, g_guardsRide = true, g_guardsDefend = true;
bool g_peopleDirty = false;
ULONGLONG g_nextRiot = 0, g_nextGuardTick = 0, g_nextPeopleRefresh = 0;
const float kPeopleRadii[] = {15.f, 30.f, 60.f, 120.f};

bool alivePed(const Ped& p) {
    // Not IS_PED_DEAD_OR_DYING: asked of every person nearby each tick it hung the game, and killed
    // people are often left at 6-10 health without being flagged dead. Small animals have less to begin with.
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || !ENTITY::IS_ENTITY_A_PED(p) || ENTITY::IS_ENTITY_DEAD(p)) return false;
    const int health = ENTITY::GET_ENTITY_HEALTH(p);
    return health > 20 || (health > 0 && ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE) <= 60);
}
bool isGuard(const Ped& p) {
    for (const Ped& g : g_guards)
        if (g == p) return true;
    return false;
}
// The scan decoder of the logger, without its diagnostics, catalog or candidate side effects.
void nearbyListOf(const Ped& source, std::vector<Entity>& out, bool peds = true) {
    if (!source.valid() || !g_nearbyBuffer.ready() || !nativeExists(kNearbyPedsNative)) return;
    const vhdiscovery::NearbyLayout& layout = vhdiscovery::layoutByIndex(g_layoutIndex);
    const std::size_t offeredCells = layout.headerCells + kNearbyCapacity * layout.strideCells;
    prepareBuffer(BufferInit::Zero);
    const RawNativeResult raw = callNearbyNative(peds, source);
    if (raw.fault) return;
    const auto stats = vhdiscovery::analyzeWrites(g_beforeImage, g_nearbyBuffer.cells, g_nearbyBuffer.count, offeredCells);
    if (stats.changedBeyondExpected) return;
    vhdiscovery::decodeNearby(g_nearbyBuffer.cells, offeredCells, layout, kNearbyCapacity, stats.header0Changed, g_decode);
    if (g_decode.entities.empty() && vhdiscovery::isIndirectResult(stats)) decodeIndirect(peds, stats.header0);
    out.insert(out.end(), g_decode.entities.begin(), g_decode.entities.end());
}
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t most = 3, std::vector<float>* metres = nullptr) {
    std::vector<Ped> result;
    const Ped self = me();
    if (!self.valid()) return result;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    const Ped other = otherCharacter();
    std::vector<Entity> raw;
    nearbyListOf(self, raw);
    std::vector<std::pair<float, Ped>> found;
    auto consider = [&](const Entity& e) {
        if (!e.valid() || e == self || e == other) return;
        for (const auto& f : found)
            if (f.second == e) return;
        if (!alivePed(e) || PED::IS_PED_A_PLAYER(e)) return;
        const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at);
        if (d <= radius) found.push_back({d, e});
    };
    for (const Entity& e : raw) consider(e);
    if (radius > 20.f) {  // one hop: what the nearest people (three, more for a crowd) see around them
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const std::size_t hops = std::min<std::size_t>(found.size(), most);
        std::vector<Ped> sources;
        // More than three: spread over the list, the far ones see what the near ones do not.
        for (std::size_t i = 0; i < hops; ++i) sources.push_back(found[most > 3 ? i * found.size() / hops : i].second);
        for (const Ped& s : sources) {
            raw.clear();
            nearbyListOf(s, raw);
            for (const Entity& e : raw) consider(e);
        }
    }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& f : found) {
        if (result.size() >= max) break;
        result.push_back(f.second);
        if (metres) metres->push_back(f.first);
    }
    return result;
}

std::string personName(const Ped& p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p)) return "nobody";
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(p);
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%016llX", static_cast<unsigned long long>(key));
    for (const auto* list : {&g_pedRecords, &g_animalRecords})
        for (const auto& r : *list)
            if (_stricmp(r.model_hash.c_str(), hex) == 0) return displayName(r);
    return hex;
}
// The same for the player's eyes: "Stranger" (an animal: "Animal") where the catalogue has no name. Logs and tests keep
// personName, which says which model it is.
std::string shownPersonName(const Ped& p) {
    const std::string n = personName(p);
    return vhperson::nameless(n) ? vhperson::shown(n, !PED::IS_PED_HUMAN(p)) : n;
}
std::string personLine(const Ped& p) {
    if (!alivePed(p)) return "Selected: nobody (scan or aim)";
    const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE));
    char b[160];
    snprintf(b, sizeof(b), "Selected: %s, %.0f m%s", shownPersonName(p).c_str(), d, isGuard(p) ? " (bodyguard)" : "");
    return b;
}
bool needPerson() {
    if (alivePed(g_peopleSel)) return true;
    notify("People: select a person first (Scan, Next or the person you aim at)");
    return false;
}
// Commands stick: the person ignores fear events (they come back with Clear tasks).
void holdPerson(const Ped& p) {
    if (PED::IS_PED_GETTING_INTO_A_VEHICLE(p)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);  // or they walk off to their car all the same (2026-12-22)
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    PED::SET_PED_KEEP_TASK(p, TRUE);
}
void peopleScan() {
    g_peopleList = peopleNearby(kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)], 32);
    if (!g_peopleList.empty() && !alivePed(g_peopleSel)) g_peopleSel = g_peopleList.front();
    notify("People: " + std::to_string(g_peopleList.size()) + " found");
    g_peopleDirty = true;
}
void peopleStep(int dir) {
    if (g_peopleList.empty()) peopleScan();
    if (g_peopleList.empty()) return;
    int i = 0;
    for (std::size_t k = 0; k < g_peopleList.size(); ++k)
        if (g_peopleList[k] == g_peopleSel) i = static_cast<int>(k) + dir;
    const int n = static_cast<int>(g_peopleList.size());
    g_peopleSel = g_peopleList[static_cast<std::size_t>(((i % n) + n) % n)];
    g_peopleDirty = true;
}
// The living person or animal under the crosshair. With the menu open nobody can be aimed at: then the person of up to 30 s ago.
vinco::AimMemory::Found aimedPerson(bool alive);
Ped livingTarget() {
    const Ped direct = aimedAt(), p = alivePed(direct) ? direct : aimedPerson(true).who;
    return alivePed(p) && p != me() && p != otherCharacter() ? p : Ped{};
}
void peopleSelectAimed() {
    const Ped p = livingTarget();
    if (!p.valid()) return notify("People: aim at a person (right mouse button), then click this row");
    g_peopleSel = p;
    g_peopleDirty = true;
    notify("Selected " + shownPersonName(p));
}

// True: that person is gone.
bool deletePerson(Ped p) { return p.valid() && p != me() && p != otherCharacter() && removeEntity(p); }

void crowd(const char* what, const std::function<void(const Ped&)>& f) {
    int n = 0;
    for (const Ped& p : peopleNearby(kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)], 32))
        if (!isGuard(p)) { f(p); ++n; }
    notify(std::string(what) + ": " + std::to_string(n) + " people");
}

#include "ped_tasks.inc"  // hands up, a fight
#include "guards.inc"
#include "riot.inc"

// ---- Freeze world AI (round 22)
// Every second the people in the radius (and the drivers of the cars near you) are pinned: FREEZE_ENTITY_POSITION,
// SET_BLOCKING_OF_NON_TEMPORARY_EVENTS (no fleeing or fighting back), TASK_STAND_STILL once; a car with a driver
// is frozen too. Never you, your car, the other story character, players or your bodyguards. OFF releases everyone
// it pinned (also those that left the radius meanwhile).
bool g_freezeAi = false;
int g_freezeAiRadius = 2;  // index into kPeopleRadii, 60 m
std::vector<Ped> g_aiFrozenPeds;
std::vector<Vehicle> g_aiFrozenCars;
ULONGLONG g_nextFreezeAi = 0;
constexpr std::size_t kFreezeAiMax = 96;

template <class T> bool listed(const std::vector<T>& list, const T& e) {
    return std::find(list.begin(), list.end(), e) != list.end();
}
void freezeAiPed(const Ped& p) {
    if (listed(g_aiFrozenPeds, p) || g_aiFrozenPeds.size() >= kFreezeAiMax) return;
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    if (!PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) TASK::TASK_STAND_STILL(p, -1);
    g_aiFrozenPeds.push_back(p);
}
void freezeAiCar(const Vehicle& v) {
    if (!v.valid() || v == myVehicle() || listed(g_aiFrozenCars, v) || g_aiFrozenCars.size() >= kFreezeAiMax) return;
    ENTITY::FREEZE_ENTITY_POSITION(v, TRUE);
    g_aiFrozenCars.push_back(v);
}
void freezeAiRelease() {
    int n = 0;
    for (const Ped& p : g_aiFrozenPeds)
        if (ENTITY::DOES_ENTITY_EXIST(p)) {
            ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
            if (!PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
            ++n;
        }
    for (const Vehicle& v : g_aiFrozenCars)
        if (ENTITY::DOES_ENTITY_EXIST(v)) ENTITY::FREEZE_ENTITY_POSITION(v, FALSE);
    g_aiFrozenPeds.clear();
    g_aiFrozenCars.clear();
    notify("Freeze world AI: OFF, " + std::to_string(n) + " people released");
}
void tickFreezeAi(const Ped& self, ULONGLONG now) {
    if (!g_freezeAi || now < g_nextFreezeAi) return;
    g_nextFreezeAi = now + 1000;
    g_aiFrozenPeds.erase(std::remove_if(g_aiFrozenPeds.begin(), g_aiFrozenPeds.end(),
                                        [](const Ped& e) { return !ENTITY::DOES_ENTITY_EXIST(e); }), g_aiFrozenPeds.end());
    g_aiFrozenCars.erase(std::remove_if(g_aiFrozenCars.begin(), g_aiFrozenCars.end(),
                                        [](const Vehicle& e) { return !ENTITY::DOES_ENTITY_EXIST(e); }), g_aiFrozenCars.end());
    const float radius = kPeopleRadii[std::clamp(g_freezeAiRadius, 0, 3)];
    const Vehicle mine = myVehicle();
    // What became yours since it was frozen is let go: the car you got into, whoever sits in it, a person you recruited. They are
    // spared below, but nothing gave them back, so the car stood and the guard did not move until the row went off.
    g_aiFrozenCars.erase(std::remove_if(g_aiFrozenCars.begin(), g_aiFrozenCars.end(), [&](const Vehicle& v) {
        if (!(v == mine)) return false;
        ENTITY::FREEZE_ENTITY_POSITION(v, FALSE);
        return true;
    }), g_aiFrozenCars.end());
    g_aiFrozenPeds.erase(std::remove_if(g_aiFrozenPeds.begin(), g_aiFrozenPeds.end(), [&](const Ped& p) {
        const Vehicle in = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
        if (!isGuard(p) && !(mine.valid() && in.valid() && in == mine)) return false;
        ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
        if (!in.valid()) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        return true;
    }), g_aiFrozenPeds.end());
    for (const Ped& p : peopleNearby(radius, 32)) {
        if (isGuard(p)) continue;
        const Vehicle v = PED::GET_VEHICLE_PED_IS_USING(p, FALSE);
        if (v.valid() && v == mine) continue;  // a passenger of your own car stays as is
        freezeAiPed(p);
        if (v.valid()) freezeAiCar(v);
    }
    // Cars near you whose driver the people list missed (race opponents at speed).
    std::vector<Entity> cars;
    nearbyListOf(self, cars, false);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    const Ped other = otherCharacter();
    for (const Entity& e : cars) {
        if (!e.valid() || e == mine || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
        const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1);
        if (!alivePed(driver) || driver == self || driver == other || PED::IS_PED_A_PLAYER(driver) || isGuard(driver)) continue;
        if (distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at) > radius) continue;
        freezeAiPed(driver);
        freezeAiCar(e);
    }
}

// Clear the area. The game's own CLEAR_AREA spared all 13 people in the test run of 2026-12-22
// (the population belongs to scripts), so each one is deleted; the native only takes fires' and projectiles' leftovers.
bool sparedFromClear(const Entity& e) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || e == me() || e == otherCharacter() || isGuard(e)) return true;
    if (ENTITY::GET_ENTITY_POPULATION_TYPE(e) == 7) return true;  // 7: a story mission's
    return modOwns(e);
}
void clearAreaNow() {
    const Ped self = me();
    if (!self.valid()) return;
    constexpr float kRadius = 50.f;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(self, FALSE);
    const std::vector<Ped> people = peopleNearby(kRadius, 96, 10);
    // The game names only the vehicles nearest to a person, so a few other people are asked too, and everybody for their own.
    std::vector<Entity> named;
    nearbyListOf(self, named, false);
    for (std::size_t i = 0; i < people.size(); ++i) {
        if (i % 4 == 0) nearbyListOf(people[i], named, false);
        named.push_back(PED::GET_VEHICLE_PED_IS_USING(people[i], FALSE));
    }
    std::vector<Vehicle> vehicles;
    for (const Entity& e : named)
        if (e.valid() && !listed(vehicles, e) && ENTITY::DOES_ENTITY_EXIST(e) && ENTITY::IS_ENTITY_A_VEHICLE(e) &&
            distanceBetween(ENTITY::GET_ENTITY_COORDS(e, FALSE), at) <= kRadius) vehicles.push_back(e);

    const Vehicle mine = myVehicle(), last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    int peopleGone = 0, vehiclesGone = 0, kept = 0;
    const auto count = [&kept](bool gone, int& n) { ++(gone ? n : kept); return gone; };
    for (const Vehicle& v : vehicles) {
        std::vector<Ped> inside;
        bool stays = v == mine || v == last || sparedFromClear(v);
        const int seats = std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v), 0, 64);  // every seat: a bodyguard sat on seat 5 of a bus
        for (int seat = -1; seat < seats; ++seat) {
            const Ped sitting = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
            if (!sitting.valid()) continue;
            inside.push_back(sitting);
            stays = stays || sparedFromClear(sitting) || PED::IS_PED_A_PLAYER(sitting);
        }
        if (stays) {
            ++kept;
            continue;
        }
        bool empty = true;
        for (const Ped& sitting : inside) empty = count(deletePerson(sitting), peopleGone) && empty;
        count(empty && removeEntity(v), vehiclesGone);
    }
    for (const Ped& p : people) {
        if (!ENTITY::DOES_ENTITY_EXIST(p)) continue;  // gone with a vehicle
        const bool stays = PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) || sparedFromClear(p) || PED::IS_PED_A_PLAYER(p);
        count(!stays && deletePerson(p), peopleGone);
    }
    MISC::CLEAR_AREA(at, kRadius, 0);  // takes no people; what fires and projectiles leave behind
    notify("Area cleared: " + std::to_string(peopleGone) + " people and " + std::to_string(vehiclesGone) + " vehicles gone, " +
           std::to_string(kept) + " kept");
}

std::vector<Ped> g_calmAnimals;
ULONGLONG g_nextAnimalCalm = 0;
void animalsIgnoreRelease() {
    for (const Ped& a : g_calmAnimals)
        if (ENTITY::DOES_ENTITY_EXIST(a)) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(a, FALSE);
    const std::size_t n = g_calmAnimals.size();
    g_calmAnimals.clear();
    if (n) notify("Animals ignore me: OFF, " + std::to_string(n) + " animals react again");
}
void tickAnimalsIgnore(ULONGLONG now) {
    if (!g_animalsIgnore || !g_labsEnabled || now < g_nextAnimalCalm) return;
    g_nextAnimalCalm = now + 500;
    g_calmAnimals.erase(std::remove_if(g_calmAnimals.begin(), g_calmAnimals.end(),
                                       [](const Ped& a) { return !ENTITY::DOES_ENTITY_EXIST(a); }), g_calmAnimals.end());
    for (const Ped& p : peopleNearby(60.f, 32)) {
        if (!alivePed(p) || PED::IS_PED_HUMAN(p) || isGuard(p)) continue;
        if (std::find(g_calmAnimals.begin(), g_calmAnimals.end(), p) != g_calmAnimals.end()) continue;
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, TRUE);
        PED::SET_PED_FLEE_ATTRIBUTES(p, 0, FALSE);
        g_calmAnimals.push_back(p);
    }
}
bool rdShowsRowsOf(int page, int storage);  // redesign_view.inc: the open tab shows rows of this (old) page
void tickPeople(int activePage) {
    const ULONGLONG now = GetTickCount64();  // People Nearby and Bodyguards left Labs 2026-12-12 (confirmed in game)
    const Ped self = me();
    if (!self.valid()) return;
    tickFreezeAi(self, now);  // Freeze world AI left Labs 2026-12-20 (confirmed in game); still risky: missions can stall
    VH_PERF_CALL("people.tickAnimalsIgnore", tickAnimalsIgnore(now));
    VH_PERF_CALL("people.tickArm", tickArm(now));
    VH_PERF_CALL("people.tickFighting", tickFighting(self, now));  // Riot and Civil war (riot.inc)
    VH_PERF_CALL("people.tickGuards", tickGuards(self, now));
    // Menu redesign: People Nearby and Bodyguards rows are shown by the PEOPLE tabs (and pinned rows on Home).
    const bool peopleShown = g_open && (rdShowsRowsOf(activePage, PEOPLE_P) || rdShowsRowsOf(activePage, SQUAD_P));  // closed: nobody sees them
    if (peopleShown && now >= g_nextPeopleRefresh) {
        g_nextPeopleRefresh = now + 1000;
        g_peopleDirty = true;  // distance and state of the selection
    }
    if (g_peopleDirty && peopleShown) {
        g_peopleDirty = false;
        buildPeoplePages();
    }
}

bool g_peopleSelectAll = false;
void buildPeoplePages() {
    auto info = [](std::string label, std::string d) { MenuRow i; i.caption = std::move(label); i.help = std::move(d); return i; };
    auto act = [](std::string label, std::function<void(const Ped&)> f, std::string d) {
        const std::string name = label;
        return buttonFor(std::move(label), [f, name] {
            if (g_peopleSelectAll) return crowd(name.c_str(), f);  // everyone in the scan radius, never bodyguards
            if (needPerson()) f(g_peopleSel);
        }).explain(std::move(d));
    };
    std::vector<MenuRow> rows;
    rows.push_back(headline("Who"));
    rows.push_back(info(g_peopleSelectAll ? std::string("Everyone in the scan radius (") + std::to_string(g_peopleList.size()) + " found)"
                                          : personLine(g_peopleSel),
        "The person the commands below go to."));
    rows.push_back(onOff("Select everyone nearby", &g_peopleSelectAll, [](bool on) {
            if (on) peopleScan();
            g_peopleDirty = true;
        }).explain(
        "ON: every command for the selected person goes to everyone in the scan radius instead (at most 32 people, "
        "never you, the other character or your bodyguards) - freeze a whole crowd at once. OFF: back to one person."));
    rows.push_back(oneOf("Scan radius", &g_peopleRadius, {"15 m", "30 m", "60 m", "120 m"}).explain(
        "How far Scan, the crowd actions and Recruit look. Beyond about 20 m the lists of the three nearest people are "
        "read too (the game's own list is short)."));
    rows.push_back(buttonFor("Scan people near me", [] { peopleScan(); }).explain(
        "GET_PED_NEARBY_PEDS through the guarded buffer (the layout the Discovery Logger uses), nearest first. You, the "
        "other story character and players are never in the list."));
    rows.push_back(buttonFor("Next person", [] { peopleStep(1); }).explain("Selects the next person of the scan."));
    rows.push_back(buttonFor("Previous person", [] { peopleStep(-1); }).explain("Selects the previous person of the scan."));
    rows.push_back(buttonFor("Select the person I aim at", [] { peopleSelectAimed(); }).explain(
        "GET_ENTITY_PLAYER_IS_FREE_AIMING_AT: aim at someone, then click this row."));
    rows.push_back(headline("Commands for the selected person"));
    rows.push_back(act("Freeze", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); }, "FREEZE_ENTITY_POSITION(person, TRUE)."));
    rows.push_back(act("Unfreeze", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); }, "FREEZE_ENTITY_POSITION(person, FALSE)."));
    rows.push_back(act("Bring to me", [](const Ped& p) {
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(me());
        ENTITY::SET_ENTITY_COORDS(p, vec(a.x + f.x * 2.f, a.y + f.y * 2.f, a.z), FALSE, FALSE, FALSE, FALSE, -1.0f);
    }, "Puts the person 2 m in front of you."));
    // Not through act(): with "Select everyone nearby" it went to each of up to 32 people in turn, and the way back was the one before the last.
    rows.push_back(buttonFor("Go to them", [] {
        Ped to = g_peopleSel;
        if (g_peopleSelectAll) {  // one way there, one way back: the nearest of them
            to = {};
            float best = 0.f;
            const Vector3 here = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            for (const Ped& p : peopleNearby(kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)], 32)) {
                if (isGuard(p)) continue;
                const float away = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), here);
                if (!to.valid() || away < best) to = p, best = away;
            }
            if (!to.valid()) return notify("Go to them: nobody in the scan radius");
        } else if (!needPerson()) {
            return;
        }
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(to, FALSE);
        teleport(mover(), vec(a.x + 1.5f, a.y, a.z));
    }).explain("Teleports you next to the person; with Select everyone nearby, next to the nearest of them (Undo last teleport brings you back)."));
    rows.push_back(act("Give weapons", [](const Ped& p) { peopleGiveWeapons(p); },
        "A gun from the set chosen under INVENTORY > Weapons > Weapon set, given through the game's own item give and drawn. The result "
        "is in the log a second later."));
    rows.push_back(act("Flee from me", [](const Ped& p) { holdPerson(p); vhpeds::flee(p, me()); },
        "The person runs away from you."));
    rows.push_back(act("Attack me", [](const Ped& p) { holdPerson(p); vhpeds::fight(p, me()); },
        "TASK_COMBAT_PED(person, you, 0, 2, 0, 0). The 2 makes unarmed people fight as well, they would run otherwise."));
    rows.push_back(act("Attack the nearest person", [](const Ped& p) {
        Ped target;
        for (const Ped& o : peopleNearby(60.f, 16))
            if (o != p) { target = o; break; }
        if (!target.valid()) return notify("No other person nearby");
        holdPerson(p);
        vhpeds::fight(p, target);
    }, "TASK_COMBAT_PED against the person closest to you."));
    rows.push_back(act("Hands up", [](const Ped& p) { holdPerson(p); vhpeds::handsUp(p, 10000, me()); },
        "TASK_HANDS_UP(person, 10000 ms, you, -1, 0) and the two values that let the arms go up. Confirmed in game 2026-12-23."));
    rows.push_back(act("Cower", [](const Ped& p) { holdPerson(p); TASK::TASK_COWER(p, 10000, me(), 0); },
        "The person cowers for ten seconds. In testing."));
    rows.push_back(act("Clear tasks", [](const Ped& p) {
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
        TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    }, "Cancels the commands; the person reacts normally again."));
    rows.push_back(act("Recruit as bodyguard", [](const Ped& p) { recruitGuard(p); g_peopleDirty = true; },
        "Makes this person a bodyguard (see the Bodyguards tab). Confirmed in game 2026-12-12 (log: the person joined "
        "your group)."));
    rows.push_back(confirmed(act("Delete", [](const Ped& p) {
        notify(deletePerson(p) ? "Deleted" : "The game kept this person (mission people can refuse)");
        g_peopleDirty = true;
    }, "Made a script's own first, then deleted; the game tells whether it worked."),
        g_peopleSelectAll ? "Remove EVERYONE in the scan radius from the world (" + std::to_string(g_peopleList.size()) + " found, your bodyguards stay)?"
                          : "Remove the selected person from the world?", true));
    rows.push_back(info("--- Everyone near me ---", "Crowd actions on everyone in the scan radius (not your bodyguards)."));
    rows.push_back(headline("Everyone in the radius"));
    rows.push_back(risky(onOff("Freeze world AI", &g_freezeAi, [](bool on) {
            g_nextFreezeAi = 0;
            if (on) notify("Freeze world AI: ON");
            else freezeAiRelease();
        }).explain(
        "Every second the people around you stand still and stop reacting (no fleeing, no fighting back); cars with a "
        "driver, race opponents too, are frozen in place. FREEZE_ENTITY_POSITION + SET_BLOCKING_OF_NON_TEMPORARY_EVENTS "
        "+ TASK_STAND_STILL. Never you, your car, the other character or your bodyguards. OFF releases everyone it "
        "pinned. Stops neither mission timers nor shots already fired. Confirmed in game 2026-12-20."),
        "A mission that waits for a person or car to arrive somewhere can stall while this is ON; switch it OFF and the "
        "mission goes on.",
        "Freeze the people and cars around you? Missions that wait for them can stall until you switch it OFF."));
    rows.push_back(oneOf("Freeze world AI radius", &g_freezeAiRadius, {"15 m", "30 m", "60 m", "120 m"}).explain(
        "How far Freeze world AI reaches. Beyond about 20 m the lists of the three nearest people are read too."));
    rows.push_back(headline("Riot and war"));
    rows.push_back(info(fightState(), "Who is fighting right now. Riot and Civil war exclude each other: switching one on ends the other."));
    rows.push_back(onOff("Riot", &g_riot, [](bool on) { setRiot(on); }).explain(
        "People near you take up weapons and fight each other. It starts next to you and spreads; everybody goes for somebody "
        "close and stays on them until they are down, and who does not join runs away. OFF: guns away, they walk on."));
    rows.push_back(oneOf("Intensity (riot and war)", &g_riotLevel, textsOf(kRiotLevelNames), [](int i) { riotLevelPicked(i); }).explain(
        "Works at once, for Riot and for Civil war. Brawl: fists, 40 m, 6 of 10 join. Armed: mixed guns, 60 m, 7 of 10. Heavy "
        "weapons: assault rifles, 90 m, drivers get out too. Total chaos: 120 m, everybody, better aim. In a Civil war fists "
        "count as Armed."));
    rows.push_back(oneOf("Crowd (riot and war)", &g_riotCrowd, {"As the game has it", "More people (x1.5)", "Crowded (x2)", "Packed (x3)", "Packed + traffic"}).explain(
        "While Riot or Civil war is on, the game is asked for more people around you (walking and sitting ones), so more "
        "join and the fight goes on longer; in a war twice as many again (x1.5 = 3 times the people, x3 = 6 times). "
        "'Packed + traffic' also asks for 1.5 times the cars. Works at once; ends with the fight. Multiplied "
        "with the Pedestrians and Traffic rows (0 there stays 0). More people cost frame rate."));
    rows.push_back(onOff("Fighters may attack me", &g_riotMe).explain(
        "For Riot and Civil war: now and then somebody picks you as the target. OFF: they only fight each other (a stray "
        "shot can still hit you)."));
    rows.push_back(risky(lab(onOff("Civil war", &g_war, [](bool on) { setWar(on); }),
        "Two sides fight around you: the state (police and tactical units) against armed rebels from the people around you. "
        "Squads of three to five arrive out of your view, 35 to 70 m away, always for the weaker side, until the size below "
        "is reached; the fallen are replaced. Three times the pedestrians is asked of the game as well. OFF removes the "
        "troops and calms the rest. Nobody new comes while you are inside a building or below about 18 fps."),
        "People a mission needs can die, and missions near you can fail. Do not save during it.",
        "Start a civil war around you? Mission people near you can be killed."));
    rows.push_back(lab(oneOf("Civil war size", &g_warSize, {"Skirmish (10 troops)", "Battle (20 troops)", "War (32 troops)", "All-out war (48 troops)", "Apocalypse (60 troops)"}),
        "How many troops the menu keeps alive around you, on top of the people of the game. From All-out war on, squads "
        "of four to seven arrive every 1.5 s. At most 100 people take part, the troops included: with 72 troops and 60 "
        "more the game crashed (2026-12-19). More people cost frame rate."));
    rows.push_back(lab(oneOf("Civil war shelling", &g_warShells, {"Off", "Rare", "Often", "Heavy", "Barrage"}, [](int) { g_nextShell = 0; }),
        "Salvos of real shells (tank shells, rockets, now and then a dynamite stack; explosion tags of build 1.0.2.1 - before "
        "2026-12-19 the Molotov was used, which only burns) where the fighting is, 25 to 90 m from you: 1-2 impacts every 10-18 "
        "s (Rare), 2-3 every 4-8 s, 3-5 every 1.5-3.5 s (Heavy), 4-6 every 0.7-1.6 s (Barrage). About one salvo in three blows "
        "up a car there. Never within 20 m of you, near the other character, your bodyguards or the car you came in. The "
        "20-second war line in the log counts salvos, impacts and cars."));
    rows.push_back(buttonFor("Everyone: hands up", [] {
        crowd("Hands up", [](const Ped& p) { holdPerson(p); vhpeds::handsUp(p, 10000, me()); });
    }).explain("TASK_HANDS_UP for everyone in the radius, 10 s."));
    rows.push_back(buttonFor("Everyone: flee from me", [] {
        crowd("Flee", [](const Ped& p) { holdPerson(p); vhpeds::flee(p, me()); });
    }).explain("TASK_FLEE_PED for everyone in the radius."));
    rows.push_back(buttonFor("Everyone: freeze", [] { crowd("Frozen", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); }); }).explain(
        "FREEZE_ENTITY_POSITION(TRUE) for everyone in the radius."));
    rows.push_back(buttonFor("Everyone: unfreeze and calm", [] {
        crowd("Released", [](const Ped& p) {
            ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        });
    }).explain("Undoes freeze and commands for everyone in the radius."));
    rows.push_back(headline("Saved people"));
    rows.push_back(buttonFor("Save the selected person", [] { savedPersonSaveSelected(); }).explain(
        "Saves the model of the selected person (or of the person you aimed at in the last 30 s) by name to "
        "VINCO_People.txt beside the menu: type a name, Enter saves. Only people of the world - never you or the other "
        "character. What is saved is the model; the game picks the clothes of a model afresh at every spawn, so the exact "
        "outfit is not kept. In testing."));
    rows.push_back(oneOf("Saved person", &g_savedPersonIndex, savedPeopleNames()).explain(
        "The saved person the three rows below use."));
    rows.push_back(buttonFor("Spawn the saved person", [] { savedPersonSpawn(); }).explain(
        "Spawns the saved person 4 m in front of you, the same way as the people catalogue (needs SETTINGS > Labs > "
        "experimental spawning). In testing."));
    rows.push_back(risky(buttonFor("Become the saved person", [] { savedPersonBecome(); }).explain(
        "You take the saved person's body, the same way as 'Become the person you aim at' (ME > Look); 'Back to my "
        "character' returns. In testing."),
        "Missions, the save and the phone expect Jason or Lucia: never open the phone, go back before you save or start a mission.",
        "Take the saved person's body? Never open the phone while borrowed; go back before you save."));
    rows.push_back(confirmed(buttonFor("Forget the saved person", [] { savedPersonForget(); }),
        "Forget the chosen saved person?", true));
    rows.push_back(headline("Map"));
    rows.push_back(onOff("Mark the selected person on the map", &g_markSelected).explain(
        "A pink blip (blip_style_objective) pinned to the selected person (BLIP_ADD_FOR_COORDS, then "
        "_BLIP_SET_ATTACHED_ENTITY): the game moves it and removes it when the person is gone."));
    rows.push_back(onOff("Mark bodyguards on the map", &g_markGuards).explain(
        "A teal blip (blip_style_companion) on every bodyguard; refreshed every second, at most 24 blips."));
    g_book.sheets[PEOPLE_P] = {"People Nearby", rows};

    std::vector<MenuRow> squad;
    squad.push_back(info("Bodyguards: " + std::to_string(g_guards.size()) + " of " + std::to_string(kMaxGuards),
        "On your side, armed, and set to stand and fight. They shoot whoever fights you or them."));
    squad.push_back(oneOf("How many", &g_guardCount, {"1", "2", "3", "5", "7", "10", "15", "20"}).explain(
        "How many people Recruit and Hire add. At most 20 bodyguards at once. The game's own group has room for seven; the "
        "others follow you by order. Only as many as your vehicle has seats ride with you."));
    squad.push_back(buttonFor("Hire security guards", [] {
        const int room = static_cast<int>(kMaxGuards) - static_cast<int>(g_guards.size());
        if (room <= 0) return notify("Bodyguards: " + std::to_string(kMaxGuards) + " is the most");
        g_guardsToHire = std::min(guardCountChoice(), room);
        notify("Hiring " + std::to_string(g_guardsToHire) + " security guard(s)");
    }).explain("Creates private security people next to you and recruits them. Use this when only police or nobody is around."));
    squad.push_back(buttonFor("Recruit the nearest people", [] { recruitNearest(); }).explain(
        "People near you join you. Police are skipped: the game never lets a police model fight police."));
    squad.push_back(buttonFor("Recruit the selected person", [] { if (needPerson()) { recruitGuard(g_peopleSel); g_peopleDirty = true; } }).explain(
        "The person selected under People Nearby."));
    squad.push_back(oneOf("Weapon set", &g_loadout, textsOf(kLoadoutNames)).explain(
        "What new guards carry: Basic an SMG, Gunslinger a revolver, Heavy an assault rifle, Stealth a tactical rifle. "
        "The same choice as under Weapons."));
    squad.push_back(oneOf("Guard health", &g_guardHealth, textsOf(kGuardHealthNames),
                                     [](int) { for (const Ped& g : g_guards) if (alivePed(g)) guardApplyHealth(g); }).explain(
        "Ordinary 200, Sturdy 450, Hard to kill 750, or invincible. Changes the guards you already have too."));
    squad.push_back(onOff("Follow me", &g_guardsFollow).explain(
        "They walk in formation behind you. A guard more than 45 m away (after a teleport) is moved to you."));
    squad.push_back(onOff("Ride with me", &g_guardsRide).explain(
        "Guards outside your vehicle are seated in free seats 0-7 (SET_PED_INTO_VEHICLE), and leave when you do."));
    squad.push_back(onOff("Defend me", &g_guardsDefend).explain(
        "They fight anyone within 60 m who fights you or them, police included, and whoever you shoot at, farther away too."));
    squad.push_back(buttonFor("Attack what I aim at", [] { guardsAttack(livingTarget()); }).explain(
        "This person gets your first guard, and all of them while nobody else is against you. With more opponents the guards "
        "share them out. The order stands until the person is down, however far away."));

    squad.push_back(onOff("Stand your ground (no fleeing)", &g_guardsStand, [](bool on) {
            if (on) for (const Ped& g : g_guards) guardHoldGround(g);
        }).explain(
        "This game's own combat settings: always fight, never flee, no cover, not overwhelmed by numbers. Set again after "
        "every fight order, because the order loads the model's own settings."));
    squad.push_back(buttonFor("Give guards weapons again", [] { for (const Ped& g : g_guards) if (alivePed(g)) peopleGiveWeapons(g); }).explain(
        "One gun of the weapon set above for each guard, drawn at once."));
    squad.push_back(buttonFor("Dismiss all bodyguards", [] { dismissGuards(); }).explain(
        "Out of your group, tasks cleared, they wander off and the game may remove them again."));
    g_book.sheets[SQUAD_P] = {"Bodyguards", squad};
}

// Labs OFF: the civil war ends and its troops go, everything frozen here moves again. Riot and bodyguards go on.
void peopleLabsOff() {
    if (g_freezeTimers) {
        g_freezeTimers = false;
        setScriptClockFrozen(FALSE);
    }
    if (g_animalsIgnore) {
        g_animalsIgnore = false;
        animalsIgnoreRelease();
    }
    if (!g_war) return;  // Riot is no Lab row: it goes on
    g_war = false;
    stopFighting();
}

// To the place the last teleport of this menu started from. teleport() remembers where it starts, so used twice this leads back again.
void backToLastPlace() {
    if (!g_undoValid) return notify("Nowhere to go back to: this menu has not teleported you yet");
    const Vector3 there = g_undoSpot;  // teleport() writes a new one over it
    const Entity who = mover();
    travelTo(who, there, ENTITY::GET_ENTITY_HEADING(who));
    notify("Back at the place you teleported from");
}

#include "forward/K1.inc"

// ===================================================================== Round 20 (2026-12-11): camera, auto-drive, body, throws
// All rows are [Lab]: locked until System > Labs is ON; Labs OFF (or "Reset all values") calls round20LabsOff(), which puts
// everything back.

#include "forward/K1.camera.inc"

#include "forward/K9.drive.inc"

// ---- Story: force mission fail, hold the criminal status --------------------------------------------------------
// Mission fail: god mode and the damage locks off, then SET_ENTITY_HEALTH(player, 0). In a mission
// the game's own fail and retry screen follows; outside one it is simply a death (hospital).
void forceMissionFail() {
    const Ped p = me();
    if (!p.valid()) return;
    setGuards({});  // god mode, zero damage and the proofs: all off, for good
    ENTITY::SET_ENTITY_HEALTH(p, 0, Entity{}, FALSE, FALSE);
    logLine("VINCO: force mission fail - SET_ENTITY_HEALTH(player, 0)");
    notify("Mission fail: your character was killed - the game's fail / retry screen follows in a mission");
}
#include "forward/K10.rating.inc"

#include "forward/K10.throws.inc"

#include "forward/K11.inc"
// What was aimed at lately (2026-12-11: with the menu open nobody can be aimed at). The one memory for the menu and the Lua mods.
vinco::AimMemory g_aims;
constexpr uint64_t kAimKept = 30000;  // so long the rows that need a person take the last one
bool aimablePerson(const Entity& target) {
    return target.valid() && ENTITY::DOES_ENTITY_EXIST(target) && ENTITY::IS_ENTITY_A_PED(target) &&
           !PED::IS_PED_A_PLAYER(target) && PED::IS_PED_HUMAN(target);
}
void tickAimMemory() {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_open || now < next) return;
    next = now + 100;
    if (const Entity e = aimedAt(); e.valid()) g_aims.feed(e, aimablePerson(e), now);
}
// The person aimed at now, else the one aimed at last, when that was in the past 30 s and they are still there.
vinco::AimMemory::Found aimedPerson(bool alive = false) {
    if (const Entity e = aimedAt(); aimablePerson(e)) return {e, 0};
    return g_aims.last(vinco::AimMemory::What::person, GetTickCount64(), kAimKept, [alive](const Entity& e) { return aimablePerson(e) && (!alive || !ENTITY::IS_ENTITY_DEAD(e)); });
}
void becomeAimed() {
    const auto target = aimedPerson(true);
    if (!target) return notify("Body change: nobody to change into. Aim at a person, no animal and no player; the menu keeps them for 30 s");
    if (target.age) notify("Body change: into the person you aimed at " + std::to_string(target.age / 1000) + " s ago");
    becomeModel(ENTITY::GET_ENTITY_MODEL(target.who), target.age ? "remembered" : "direct");
}
// Phone guard (2026-12-11): opening the phone on a borrowed ped crashed the game (crashes.log 19:27, null read in
// the game's own code). The phone is on the pad's d-pad up; larp maps keys to it in controls.ini (DpadUp = Up, 1).
bool g_phoneGuard = true;
std::vector<int> g_phoneKeys;
bool g_phoneKeysRead = false;
// True under VODKA, the layer VINCØ is developed on since 2026-12-19, and its fork Tequila: both have the same keys.
bool runsOnVodka() { return vhlayers::isFamily(vhlayers::Family::vodka); }
void readPhoneKeys() {
    g_phoneKeysRead = true;
    g_phoneKeys.clear();
    // VODKA names its key file (bindings.ini), Larp has controls.ini in the game folder (folders.h). Both write the
    // phone's key as "DpadUp = ...".
    const LayerKeys layer = vhlayers::keyFile();
    const bool vodka = layer.named || runsOnVodka();
    const std::string source = layer.file.filename().u8string();
    std::ifstream in(layer.file);
    std::string text, keys;
    for (vhkeywords::Line line; std::getline(in, text);)
        if (vhkeywords::lineOf(text, line) && line.action == "dpadup") keys = line.keys;
    std::string why = source + " DpadUp";
    // The layers' own defaults when the file has no DpadUp line (VODKA: Up; Larp: Up and 1).
    if (keys.empty()) { keys = vodka ? "Up" : "Up, 1"; why = "default (no DpadUp line in " + source + ")"; }
    std::string names;
    for (const auto& key : vhkeywords::keysOf(keys)) {
        g_phoneKeys.push_back(key.code);
        (names += names.empty() ? "" : ", ") += key.name;
    }
    logLine(("VINCO: phone guard keys from " + why + ": " + (names.empty() ? "none recognised" : names) +
             " + pad d-pad up").c_str());
}
void blockPhoneKeys() {  // for this tick the game's phone stays in the pocket
    if (!g_phoneKeysRead) readPhoneKeys();
    for (int vk : g_phoneKeys) blockGameKey(vk);
    blockGameInput(VH_BLOCK_PAD_DPAD_UP);
}
bool transformed();
void tickPhoneGuard() {
    if (g_phoneGuard && transformed()) blockPhoneKeys();
}

// Character replacer [Lab] (2026-12-11, "Lucia gegen Mandy dauerhaft"): there is no known native that swaps the
// story character's model (the one that lists call SET_PLAYER_MODEL does something else). It reuses the body change above: whenever
// you are Jason or Lucia with a replacement chosen, after 5 calm seconds the replacement body is taken again - so it
// comes back after a save load, a cutscene, an arrest or a death. Spawn keys = MurmurHash3 x64 low64 of the name
// (the same rule that gives kKyleMonsterKey); names of the game's own models.
struct ReplaceModel { const char* label; const char* name; uint64_t key; };
const ReplaceModel kReplaceModels[] = {
    {"Off", "", 0},
    {"Mandy", "cs_mandy", 0x95460BFDB3907738ull},
    {"Brian Bradley", "cs_brian_bradley", 0x9E6EA7CB5629A1D7ull},
    {"Phil Cassidy", "cs_phil_cassidy", 0xEB357E38621B8C2Eull},
    {"Big Mike", "cs_big_mike", 0x0FEB4E18559AAB0Eull},
    {"Debora", "cs_debora", 0xE0DC02F70672B1B0ull},
    {"Jess", "cs_jess", 0x522007F2E2D2E61Dull},
    {"Bailey", "cs_bailey", 0x34E708A23009DDB6ull},
    {"Last borrowed body", "", 0},
};
constexpr int kReplaceCount = static_cast<int>(sizeof(kReplaceModels) / sizeof(kReplaceModels[0]));
int g_replaceWith[2] = {0, 0};  // [0] Jason, [1] Lucia: index into kReplaceModels
uint64_t g_lastBorrowedKey = 0;
ULONGLONG g_replaceCalmSince = 0;
int bodyWho();
void tickCharacterReplace() {
    const ULONGLONG now = GetTickCount64();
    if (g_bodyPending) { g_replaceCalmSince = 0; return; }
    const Ped p = me();
    if (transformed() && p.valid()) g_lastBorrowedKey = ENTITY::GET_ENTITY_MODEL(p);
    const int who = bodyWho();
    if (who < 0 || !g_replaceWith[who] || g_replaceTries.resting(now) || bodySaveRests(now)) { g_replaceCalmSince = 0; return; }
    const int idx = std::clamp(g_replaceWith[who], 0, kReplaceCount - 1);
    const uint64_t key = idx == kReplaceCount - 1 ? g_lastBorrowedKey : kReplaceModels[idx].key;
    if (!key) { g_replaceCalmSince = 0; return; }
    // Only in calm play: no vehicle, alive, not arrested, no loading screen, fade or character switch.
    const bool calm = p.valid() && !myVehicle().valid() && !ENTITY::IS_ENTITY_DEAD(p) &&
                      vh::invoke<int>(0xBA0129776F5F60C5ull, p) == 0 && !DLC::GET_IS_LOADING_SCREEN_ACTIVE() &&
                      !CAM::IS_SCREEN_FADED_OUT() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    if (!calm) { g_replaceCalmSince = 0; return; }
    if (!g_replaceCalmSince) { g_replaceCalmSince = now; return; }
    if (now - g_replaceCalmSince < 5000) return;
    g_replaceCalmSince = 0;
    if (ENTITY::GET_ENTITY_MODEL(p) == key) return;
    logLine((std::string("VINCO: character replacer: ") + (who ? "Lucia" : "Jason") + " -> " +
             (idx == kReplaceCount - 1 ? "last borrowed body" : kReplaceModels[idx].name)).c_str());
    g_replaceTries.begun(tryModel(key, "character replacer"), now);  // a model that never loads would be tried for ever
}
std::vector<std::string> replaceNames() {
    std::vector<std::string> v;
    for (const auto& m : kReplaceModels) v.push_back(m.label);
    return v;
}

#include "forward/K11.tick.inc"

#include "forward/K10.stomp.inc"


#include "marker_calls.inc"

// ---- Map blips (People page) -----------------------------------------------------------------------------------
// Made and taken away by marker_calls.inc; _BLIP_SET_ATTACHED_ENTITY(blip, entity, 0x48C76438, 0, TRUE) pins it, so the game
// moves it (and removes it when the entity goes). Styles seen drawing there: companion (teal) for guards, objective (pink) for the pick.
struct MapMark { Entity e; int blip; bool guard; };
std::vector<MapMark> g_marks;
ULONGLONG g_nextMarks = 0;

void removeBlip(int& blip) {
    if (blip && HUD::DOES_BLIP_EXIST(blip)) markerCallRemove(blip);
    blip = 0;
}

void clearMarks() {
    for (MapMark& m : g_marks) removeBlip(m.blip);
    g_marks.clear();
}
void tickMarks() {
    if (!g_markSelected && !g_markGuards) {
        if (!g_marks.empty()) clearMarks();
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (now < g_nextMarks) return;
    g_nextMarks = now + 1000;
    std::vector<std::pair<Entity, bool>> wanted;
    if (g_markSelected && alivePed(g_peopleSel)) wanted.push_back({g_peopleSel, false});
    if (g_markGuards)
        for (const Ped& g : g_guards)
            if (alivePed(g) && !(g_markSelected && g == g_peopleSel)) wanted.push_back({g, true});
    for (std::size_t i = 0; i < g_marks.size();) {
        bool keep = false;
        for (const auto& w : wanted) keep = keep || (w.first == g_marks[i].e && w.second == g_marks[i].guard);
        if (keep && HUD::DOES_BLIP_EXIST(g_marks[i].blip)) { ++i; continue; }
        removeBlip(g_marks[i].blip);
        g_marks.erase(g_marks.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (const auto& w : wanted) {
        bool have = false;
        for (const MapMark& m : g_marks) have = have || m.e == w.first;
        if (have || g_marks.size() >= 24) continue;
        int blip = markerCallAdd(joaat(w.second ? "blip_style_companion" : "blip_style_objective"), ENTITY::GET_ENTITY_COORDS(w.first, FALSE));
        if (!blip) continue;
        // Pinned to the person: the game moves it and takes it away with them. It may answer with another number, which counts then.
        const int pinned = _UNNAMED::_0x62918CED7CBC0752(blip, w.first, 0x48C76438, 0, TRUE);
        if (pinned != 0 && pinned != -1) blip = pinned;
        g_marks.push_back({w.first, blip, w.second});
    }
}

// ---- Wiring ----------------------------------------------------------------------------------------------------
void tickRound20() {
    if (!g_rotUnits && g_camMode == CAM_OFF && me().valid()) learnRotationUnits();  // freecam needs it, Lab or not
    VH_PERF_CALL("r20.tickCamera", tickCamera());
    VH_PERF_CALL("r20.tickAutoDrive", tickAutoDrive());
    VH_PERF_CALL("r20.tickCriminalHold", tickCriminalHold());
    VH_PERF_CALL("r20.tickThrows", tickThrows());  // Shockwave and Stomp are confirmed rows: with or without Labs
    VH_PERF_CALL("r20.tickStomp", tickStomp());
    bodyFineKeep();
    VH_PERF_CALL("r20.tickBodyShape", tickBodyShape());
    VH_PERF_CALL("r20.tickBodyChange", tickBodyChange());  // also with Labs OFF: a borrowed ped must find its way back
    if (g_labsEnabled) tickCharacterReplace();
    VH_PERF_CALL("r20.tickMarks", tickMarks());
}
// Labs OFF / Reset all values: everything of round 20 back to the game's own.
void round20LabsOff() {
    // Freecam and Ghost observer left Labs 2026-12-19 (confirmed on VODKA): they stay on.
    fovRelease();
    g_wideFov = 0;
    // Auto-drive (cruising around left Labs 2026-12-20) and the body sliders are no Lab rows: they stay as they are.
    backToStoryCharacter(true);  // map marks stay: they left Labs with People Nearby (2026-12-12)
}
// The state line on the Player page: whether the body rows can work here.
std::string bodyShapeState() {
    if (transformed()) return "Body shape: only as Jason or Lucia (you play another ped)";
    if (!bodyUsable()) return "Body shape: locked - " + vinco::body::shape::whyNot();
    const int who = bodyWho();
    if (who < 0) return "Body shape: only as Jason or Lucia";
    return std::string("Body shape: ready for ") + (who ? "Lucia" : "Jason") +
           (g_bodyLetGo.empty() ? "" : " (" + std::to_string(g_bodyLetGo.size()) + " controls left to the game)");
}

std::string hexCells(const uint64_t* cells, std::size_t count) {
    std::string out;
    char b[24];
    for (std::size_t i = 0; i < count; ++i) {
        snprintf(b, sizeof(b), "%s%016llX", i ? " " : "", static_cast<unsigned long long>(cells[i]));
        out += b;
    }
    return out;
}

std::string diagnosticsLine(const char* what, const vhdiscovery::NativeScanDiagnostics& d, bool peds) {
    char ind[128] = "";
    if (d.indirectAddress)
        snprintf(ind, sizeof(ind), " indirect=0x%llX/%uB/%s head=0x%llX", static_cast<unsigned long long>(d.indirectAddress),
                 d.indirectBytes, vhdiscovery::indirectVariantName(d.indirectVariant),
                 static_cast<unsigned long long>(d.indirectHead));
    char b[640];
    snprintf(b, sizeof(b),
             "%s: bound=%d calls=%llu cap=%u h0=0x%llX%s h1=0x%llX%s ret=0x%llX fault=0x%08X changed=%u beyond=%u%s "
             "decoded=%u null=%u unwritten=%u partial=%u exist=%u type=%u players=%u npc=%u animal=%u vehicle=%u "
             "dup=%u newkeys=%u errors=%u -> %s",
             what, d.bound ? 1 : 0, static_cast<unsigned long long>(d.callsTotal), d.capacity,
             static_cast<unsigned long long>(d.header0), d.header0Changed ? "*" : "",
             static_cast<unsigned long long>(d.header1), d.header1Changed ? "*" : "",
             static_cast<unsigned long long>(d.ret0), static_cast<unsigned>(d.fault), d.changedCells, d.changedBeyond,
             ind, d.decoded, d.nullSlots, d.unwrittenSlots, d.partialSlots, d.validHandles, d.validType, d.players, d.npcs,
             d.animals, d.vehicles, d.duplicates, d.newModelKeys, d.errors,
             vhdiscovery::verdictText(vhdiscovery::verdictFor(d, peds)));
    return b;
}

// Signal recorder events of one scan pass (nothing is computed unless a source wants it).
void signalScanPass(vhdiscovery::ScanVerdict pedVerdict, vhdiscovery::ScanVerdict vehicleVerdict) {
    char b[320];
    if (sigWants(vhsignals::kDiscovery)) {
        snprintf(b, sizeof(b), "scan #%llu %.2f ms | peds decoded %u npc %u animal %u -> %s | vehicles decoded %u -> %s | "
                 "current vehicle %u aimed %u",
                 static_cast<unsigned long long>(g_scanPassCount), static_cast<double>(g_lastScanDurationUs) / 1000.0,
                 g_diagPeds.decoded, g_diagPeds.npcs, g_diagPeds.animals, vhdiscovery::verdictText(pedVerdict),
                 g_diagVehicles.decoded, vhdiscovery::verdictText(vehicleVerdict), g_diagOther.currentVehicle, g_diagOther.aimed);
        sig(vhsignals::kDiscovery, b);
    }
    if (sigWants(vhsignals::kFaults)) {
        if (g_diagPeds.fault) {
            snprintf(b, sizeof(b), "GET_PED_NEARBY_PEDS fault 0x%08X in scan #%llu", static_cast<unsigned>(g_diagPeds.fault),
                     static_cast<unsigned long long>(g_scanPassCount));
            sig(vhsignals::kFaults, b);
        }
        if (g_diagVehicles.fault) {
            snprintf(b, sizeof(b), "GET_PED_NEARBY_VEHICLES fault 0x%08X in scan #%llu",
                     static_cast<unsigned>(g_diagVehicles.fault), static_cast<unsigned long long>(g_scanPassCount));
            sig(vhsignals::kFaults, b);
        }
    }
    if (sigWants(vhsignals::kEntities)) {
        size_t entered = 0, left = 0;
        for (const Entity& e : g_seenThisScan)
            entered += std::find(g_sigPrevSeen.begin(), g_sigPrevSeen.end(), e) == g_sigPrevSeen.end();
        for (const Entity& e : g_sigPrevSeen)
            left += std::find(g_seenThisScan.begin(), g_seenThisScan.end(), e) == g_seenThisScan.end();
        if (entered || left) {
            snprintf(b, sizeof(b), "scan #%llu: %zu references in range (+%zu entered, -%zu left)",
                     static_cast<unsigned long long>(g_scanPassCount), g_seenThisScan.size(), entered, left);
            sig(vhsignals::kEntities, b);
        }
        g_sigPrevSeen = g_seenThisScan;
    } else {
        g_sigPrevSeen.clear();
    }
}

#include "forward/K1.sweep.inc"
void sweepProps(const ScanContext& ctx) {
    constexpr int kRays = 24;
    const float reach = std::min(40.f, ctx.policy.maxDistance);
    const Vector3 at = vec(ctx.playerPos.x, ctx.playerPos.y, ctx.playerPos.z + 0.6f);
    const float turn = static_cast<float>(g_propSweepTurn++ % 4) * (6.2831853f / kRays / 4.f);
    // Alternate scans look level and slightly down (most props stand on the ground or on tables).
    const float drop = (g_propSweepTurn % 2) ? -0.25f : 0.f;
    std::vector<Entity> seen;
    for (int i = 0; i < kRays; ++i) {
        const float a = turn + 6.2831853f * static_cast<float>(i) / kRays;
        const Vector3 to = vec(at.x + std::cos(a) * reach, at.y + std::sin(a) * reach, at.z + drop * reach);
        ++g_diagOther.sweepRays;
        Entity e{};
        if (!sweepHit(at, to, &e) || e == ctx.player) continue;
        if (std::find(seen.begin(), seen.end(), e) != seen.end()) continue;
        seen.push_back(e);
        ++g_diagOther.sweepHits;
        if (processEntity(e, vhdiscovery::ExpectedKind::Any, ctx, "sweep", nullptr) == vhdiscovery::EntityCategory::Prop)
            ++g_diagOther.sweepProps;
    }
}

void scanDiscovery(bool force) {
    // OFF means no scanner natives at all; the worker is sleeping after its final flush.
    if (!g_catalogLogger || !g_loggerToggle || !g_catalogLogger->IsEnabled()) return;
    const ULONGLONG now = GetTickCount64();
    if (!force && now < g_nextDiscoveryScan) return;
    g_nextDiscoveryScan = now + kScanIntervals[g_scanIntervalIndex];

    LARGE_INTEGER frequency{}, started{}, finished{};
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&started);

    ScanContext ctx;
    ctx.player = me();
    if (!ctx.player.valid() || !ENTITY::DOES_ENTITY_EXIST(ctx.player)) return;
    ctx.pass = ++g_scanPassCount;
    ctx.now = utcNow();
    ctx.playerPos = ENTITY::GET_ENTITY_COORDS(ctx.player, FALSE);
    ctx.policy.maxDistance = kMaxDistances[std::clamp(g_maxDistanceIndex, 0, 3)];
    ctx.policy.separateAnimals = g_separateAnimals;
    ctx.other = otherCharacter();
    if (ctx.other.valid() && !ENTITY::DOES_ENTITY_EXIST(ctx.other)) ctx.other = Ped{};

    // Player characters are never NPC candidates; their model keys are blocked for NPC/animal.
    // Both by their keys (VINCO_ModelNames.tsv), too: a mod can place the other one before the game itself ever had them near you.
    for (const uint64_t key : kStoryModels) g_candidates.MarkPlayerModel(key);
    g_lastPlayerModel = ENTITY::GET_ENTITY_MODEL(ctx.player);
    g_candidates.MarkPlayerModel(g_lastPlayerModel);
    g_lastSecondaryModel = ctx.other.valid() ? ENTITY::GET_ENTITY_MODEL(ctx.other) : 0;
    g_candidates.MarkPlayerModel(g_lastSecondaryModel);

    // The player is not observed on its own any more. If the nearby native returns
    // it, it is classified (and counted) as Player and never becomes a candidate.
    g_seenThisScan.clear();
    g_diagOther = OtherSourceDiagnostics{};

    scanNearby(true, ctx);
    scanNearby(false, ctx);

    // The player's current vehicle may not be returned by the nearby native.
    Vehicle current = myVehicle();
    if (current.valid() &&
        processEntity(current, vhdiscovery::ExpectedKind::Vehicle, ctx, "current-vehicle", nullptr) ==
            vhdiscovery::EntityCategory::Vehicle)
        ++g_diagOther.currentVehicle;

    // No verified object iterator exists: props come from the aimed-at entity only.
    if (const Entity target = aimedAt(); target.valid()) {
        ScanContext aimed = ctx;
        aimed.policy.maxDistance = 1000.f;  // aiming reaches farther than the nearby natives
        const auto category = processEntity(target, vhdiscovery::ExpectedKind::Any, aimed, "aimed", nullptr);
        if (category != vhdiscovery::EntityCategory::Rejected) ++g_diagOther.aimed;
        if (category == vhdiscovery::EntityCategory::Prop) ++g_diagOther.aimedProps;
    }
    if (g_propSweep && g_labsEnabled) sweepProps(ctx);

    QueryPerformanceCounter(&finished);
    g_lastScanDurationUs = frequency.QuadPart
        ? static_cast<uint64_t>((finished.QuadPart - started.QuadPart) * 1000000 / frequency.QuadPart) : 0;

    const auto pedVerdict = vhdiscovery::verdictFor(g_diagPeds, true);
    const auto vehicleVerdict = vhdiscovery::verdictFor(g_diagVehicles, false);
    signalScanPass(pedVerdict, vehicleVerdict);
    if (g_candidates.FullNews()) notify("Candidates: the list is full (" + std::to_string(vhcandidates::CandidateStore::kMaxCandidates) + " models). New models are not added any more.");
    const bool verdictChanged = pedVerdict != g_lastPedVerdict || vehicleVerdict != g_lastVehicleVerdict;
    g_lastPedVerdict = pedVerdict;
    g_lastVehicleVerdict = vehicleVerdict;
    const bool rawDue = g_rawDiagnostics && now - g_lastRawLogAt >= 5000;
    if (g_scanPassCount == 1 || g_scanPassCount % 60 == 0 || verdictChanged || rawDue) {
        char head[192];
        snprintf(head, sizeof(head), "scan #%llu duration=%lluus layout=%s player=0x%016llX other=0x%016llX",
                 static_cast<unsigned long long>(g_scanPassCount), static_cast<unsigned long long>(g_lastScanDurationUs),
                 vhdiscovery::layoutByIndex(g_layoutIndex).name, static_cast<unsigned long long>(g_lastPlayerModel),
                 static_cast<unsigned long long>(g_lastSecondaryModel));
        g_catalogLogger->QueueDiagnostic(head);
        g_catalogLogger->QueueDiagnostic(diagnosticsLine("  peds", g_diagPeds, true));
        g_catalogLogger->QueueDiagnostic(diagnosticsLine("  vehicles", g_diagVehicles, false));
        char other[160];
        snprintf(other, sizeof(other), "  other: aimed %u (props %u), prop sweep %s: rays %u, entity hits %u, props %u",
                 g_diagOther.aimed, g_diagOther.aimedProps, g_propSweep ? "on" : "off", g_diagOther.sweepRays,
                 g_diagOther.sweepHits, g_diagOther.sweepProps);
        g_catalogLogger->QueueDiagnostic(other);
        if (rawDue) {
            g_lastRawLogAt = now;
            g_catalogLogger->QueueDiagnostic("  raw peds: " + hexCells(g_diagPeds.rawCells, g_diagPeds.rawCellCount));
            g_catalogLogger->QueueDiagnostic("  raw vehicles: " + hexCells(g_diagVehicles.rawCells, g_diagVehicles.rawCellCount));
            for (const auto* diag : {&g_diagPeds, &g_diagVehicles})
                if (diag->indirectAddress)
                    g_catalogLogger->QueueDiagnostic(
                        std::string(diag == &g_diagPeds ? "  raw peds indirect: " : "  raw vehicles indirect: ") +
                        hexCells(diag->indirectCells, std::min<std::size_t>(12, diag->indirectBytes / 8)));
        }
    }
}

// ---------------------------------------------------------------------------
// Layout probe: an explicit, user-started diagnostic. It never records candidates.
// ---------------------------------------------------------------------------
struct ProbeOutcome {
    bool ran = false;
    BufferInit init = BufferInit::Zero;
    RawNativeResult raw;
    vhdiscovery::BufferWriteStats stats;
    uint32_t decoded[2] = {0, 0};  // per layout index
    uint32_t valid[2] = {0, 0};
};
ProbeOutcome g_probe[2][3];  // [peds/vehicles][init variant]
bool g_probeRan = false;
std::string g_probeSummary = "Probe not run";

void runLayoutProbe() {
    Ped player = me();
    if (!player.valid() || !ENTITY::DOES_ENTITY_EXIST(player)) return notify("Layout probe: player ped not available");
    if (!g_nearbyBuffer.ready()) return notify("Layout probe: guard buffer could not be allocated");
    ScanContext ctx;
    ctx.player = player;
    ctx.playerPos = ENTITY::GET_ENTITY_COORDS(player, FALSE);
    ctx.other = otherCharacter();
    ctx.policy.maxDistance = kMaxDistances[std::clamp(g_maxDistanceIndex, 0, 3)];
    ctx.policy.separateAnimals = g_separateAnimals;
    const BufferInit inits[3] = {BufferInit::Zero, BufferInit::Canary, BufferInit::CanaryHeader1};
    uint32_t validByLayout[2] = {0, 0};
    uint32_t validIndirect = 0;
    for (int kind = 0; kind < 2; ++kind) {
        const bool peds = kind == 0;
        if (!nativeExists(peds ? kNearbyPedsNative : kNearbyVehiclesNative)) continue;
        for (int v = 0; v < 3; ++v) {
            ProbeOutcome& o = g_probe[kind][v];
            o = ProbeOutcome{};
            o.ran = true;
            o.init = inits[v];
            prepareBuffer(o.init);
            o.raw = callNearbyNative(peds, player);
            o.stats = vhdiscovery::analyzeWrites(g_beforeImage, g_nearbyBuffer.cells, g_nearbyBuffer.count,
                                                 2 + kNearbyCapacity * 2);
            char line[384];
            snprintf(line, sizeof(line),
                     "probe %s %s: ret=0x%llX/0x%llX fault=0x%08X changed=%zu first=%lld last=%lld beyond=%zu",
                     peds ? "peds" : "vehicles", bufferInitName(o.init), static_cast<unsigned long long>(o.raw.ret0),
                     static_cast<unsigned long long>(o.raw.ret1), static_cast<unsigned>(o.raw.fault), o.stats.changedCells,
                     o.stats.firstChanged == SIZE_MAX ? -1LL : static_cast<long long>(o.stats.firstChanged),
                     o.stats.lastChanged == SIZE_MAX ? -1LL : static_cast<long long>(o.stats.lastChanged),
                     o.stats.changedBeyondExpected);
            if (g_catalogLogger) {
                g_catalogLogger->QueueDiagnostic(line);
                g_catalogLogger->QueueDiagnostic("  cells 0-23: " + hexCells(g_nearbyBuffer.cells, 24));
            }
            if (o.raw.fault) continue;
            for (int layoutIndex = 0; layoutIndex < 2; ++layoutIndex) {
                const auto& layout = vhdiscovery::layoutByIndex(layoutIndex);
                vhdiscovery::decodeNearby(g_nearbyBuffer.cells, layout.headerCells + kNearbyCapacity * 2, layout,
                                          kNearbyCapacity, o.stats.header0Changed, g_decode);
                o.decoded[layoutIndex] = static_cast<uint32_t>(g_decode.entities.size());
                for (const Entity& e : g_decode.entities) {
                    const auto expected = peds ? vhdiscovery::ExpectedKind::Ped : vhdiscovery::ExpectedKind::Vehicle;
                    const auto cls = vhdiscovery::validateAndClassify(readFacts(e, expected, ctx), expected, ctx.policy);
                    if (cls.reason == vhdiscovery::RejectReason::None) ++o.valid[layoutIndex];
                }
                validByLayout[layoutIndex] += o.valid[layoutIndex];
            }
            if (g_catalogLogger) {
                snprintf(line, sizeof(line), "  decoded/valid: H2/S2 %u/%u  H1/S2 %u/%u", o.decoded[0], o.valid[0],
                         o.decoded[1], o.valid[1]);
                g_catalogLogger->QueueDiagnostic(line);
            }
            if (vhdiscovery::isIndirectResult(o.stats)) {
                const IndirectOutcome io = decodeIndirect(peds, o.stats.header0);
                uint32_t valid = 0;
                if (io.variant >= 0) {
                    const auto expected = peds ? vhdiscovery::ExpectedKind::Ped : vhdiscovery::ExpectedKind::Vehicle;
                    for (const Entity& e : g_decode.entities)
                        if (vhdiscovery::validateAndClassify(readFacts(e, expected, ctx), expected, ctx.policy).reason ==
                            vhdiscovery::RejectReason::None)
                            ++valid;
                }
                validIndirect += valid;
                if (g_catalogLogger) {
                    snprintf(line, sizeof(line),
                             "  indirect list at 0x%llX: %zu bytes read, existing H1/S2 %u H2/S2 %u H0/S2 %u -> %s, valid %u",
                             static_cast<unsigned long long>(io.address), io.bytes, io.exists[0], io.exists[1],
                             io.exists[2], vhdiscovery::indirectVariantName(io.variant), valid);
                    g_catalogLogger->QueueDiagnostic(line);
                    g_catalogLogger->QueueDiagnostic("  indirect cells 0-23: " +
                                                     hexCells(g_indirectCells, std::min<std::size_t>(24, io.bytes / 8)));
                }
            }
        }
    }
    g_probeRan = true;
    char summary[160];
    if (validIndirect > 0)
        snprintf(summary, sizeof(summary), "Indirect list (address in cell 0) validated %u entities: scanner uses it",
                 validIndirect);
    else if (validByLayout[0] == 0 && validByLayout[1] == 0)
        snprintf(summary, sizeof(summary), "No valid entity in any layout/variant: native writes nothing usable here");
    else if (validByLayout[1] > validByLayout[0])
        snprintf(summary, sizeof(summary), "H1/S2 validated %u vs H2/S2 %u: consider switching the layout",
                 validByLayout[1], validByLayout[0]);
    else
        snprintf(summary, sizeof(summary), "H2/S2 validated %u vs H1/S2 %u: current default is consistent",
                 validByLayout[0], validByLayout[1]);
    g_probeSummary = summary;
    if (g_catalogLogger) g_catalogLogger->QueueDiagnostic(std::string("probe result: ") + summary);
    notify(std::string("Layout probe: ") + summary);
}

// ---------------------------------------------------------------------------
// Candidates -> libraries (stage 6, user action only)
// ---------------------------------------------------------------------------
void applyCandidateThresholds() {
    vhcandidates::Thresholds t;
    t.repeatedPasses = kRepeatedPasses[std::clamp(g_repeatedIndex, 0, 3)];
    t.observedPasses = std::min<uint32_t>(2, t.repeatedPasses);
    t.validatedPasses = std::max(kValidatedPasses[std::clamp(g_validatedIndex, 0, 3)], t.repeatedPasses);
    t.validatedDistinctEntities = kDistinctEntities[std::clamp(g_distinctIndex, 0, 2)];
    g_candidates.SetThresholds(t);
    refreshCandidateView(true);
}

// Returns true when the model is (now or already) in its library.
bool importCandidate(const vhcandidates::Candidate& c, bool quiet) {
    if (!g_catalogLogger) { if (!quiet) notify("Logger unavailable"); return false; }
    if (c.status == vhcandidates::Status::Rejected) {
        if (!quiet) notify("Rejected candidate: reopen it first (" + c.note + ")");
        return false;
    }
    const char* libraryType = vhcandidates::categoryLibraryType(c.category);
    const bool unresolved = c.name.empty() || c.name.rfind("Unresolved model ", 0) == 0;
    const auto result = g_catalogLogger->ImportRecord(libraryType, "spawn_key64", c.modelKey, c.name,
                                                      unresolved ? "fallback-hash" : "dictionary", c.sightings,
                                                      c.firstSeenUtc);
    using R = vhcatalog::CatalogLogger::ImportResult;
    if (result == R::Added || result == R::AlreadyPresent) {
        if (!g_candidates.Accept(c.category, c.modelKey, result == R::Added ? "imported" : "already in library")) {
            if (!quiet) notify("Player model cannot be imported as NPC/animal");
            return false;
        }
        if (!quiet)
            notify(result == R::Added ? std::string("Imported into ") + libraryType + " library: " + vhcandidates::formatKey(c.modelKey)
                                      : "Already in library - existing entry left unchanged");
        return true;
    }
    if (!quiet) notify(result == R::NotRunning ? "Logger worker not running" : "Invalid candidate; not imported");
    return false;
}

// Candidate page view: a filtered snapshot, rebuilt at most once a second while the
// page is open and after every user action (never a per-frame copy).
std::vector<vhcandidates::Candidate> g_candidateView;
int g_candidateCategoryFilter = -1;  // -1 all, else vhcandidates::Category
int g_candidateStatusFilter = 0;     // 0 pending, 1 validated, 2 accepted, 3 rejected, 4 all
int g_candidateSelection = 0;
ULONGLONG g_candidateViewAt = 0;
const char* kCandidateStatusFilters[] = {"PENDING", "VALIDATED", "ACCEPTED", "REJECTED", "ALL"};
const char* kCandidateCategoryFilters[] = {"ALL", "NPC", "ANIMAL", "VEHICLE", "PROP"};

bool candidatePassesStatusFilter(const vhcandidates::Candidate& c) {
    using vhcandidates::Status;
    switch (g_candidateStatusFilter) {
        case 0: return !c.manual();
        case 1: return c.status == Status::Validated;
        case 2: return c.status == Status::Accepted;
        case 3: return c.status == Status::Rejected;
        default: return true;
    }
}

// Round 11: a candidate keeps the name it got at its first sighting. Models seen before the dictionary knew them stayed
// "Unresolved" (141 of 302 in the 2026-12-08 test although the dictionary has them). Unnamed candidates get the
// dictionary name now; user names and library records are not touched.
int refreshCandidateNames() {
    if (!g_catalogLogger) return 0;
    int named = 0;
    for (const auto& c : g_candidates.Snapshot(-1)) {
        if (!c.name.empty() && c.name.rfind("Unresolved model ", 0) != 0) continue;
        const std::string name =
            g_catalogLogger->ResolveName(vhcandidates::categoryLibraryType(c.category), "spawn_key64", c.modelKey);
        if (name.rfind("Unresolved model ", 0) == 0) continue;
        if (g_candidates.SetName(c.category, c.modelKey, name)) ++named;
    }
    return named;
}

const vhcandidates::Candidate* selectedCandidate();
void refreshCandidateView(bool force) {
    const ULONGLONG now = GetTickCount64();
    if (!force && now - g_candidateViewAt < 1000) return;
    if (force) refreshCandidateNames();
    g_candidateViewAt = now;
    // The list sorts itself anew every second while models are seen. The mark stays on the model it was on, not on its line: ACCEPT and
    // REJECT took whatever had moved under the mark. (After a press or another filter the line counts: force.)
    const vhcandidates::Candidate* const marked = force ? nullptr : selectedCandidate();
    const auto category = marked ? marked->category : vhcandidates::Category::Npc;
    const uint64_t key = marked ? marked->modelKey : 0;
    const bool keep = marked != nullptr;
    auto all = g_candidates.Snapshot(g_candidateCategoryFilter);
    g_candidateView.clear();
    for (auto& c : all)
        if (candidatePassesStatusFilter(c)) g_candidateView.push_back(std::move(c));
    if (keep)
        for (size_t i = 0; i < g_candidateView.size(); ++i)
            if (g_candidateView[i].category == category && g_candidateView[i].modelKey == key) g_candidateSelection = static_cast<int>(i);
    g_candidateSelection = std::clamp(g_candidateSelection, 0, std::max(0, static_cast<int>(g_candidateView.size()) - 1));
}

const vhcandidates::Candidate* selectedCandidate() {
    if (g_candidateSelection < 0 || static_cast<size_t>(g_candidateSelection) >= g_candidateView.size()) return nullptr;
    return &g_candidateView[static_cast<size_t>(g_candidateSelection)];
}

void candidateAction(int action) {
    const vhcandidates::Candidate* c = selectedCandidate();
    if (action == 3) { acceptVisibleValidated(); return; }
    if (!c) return notify("No candidate selected");
    if (action == 0) {
        const bool early = c->status != vhcandidates::Status::Validated && c->status != vhcandidates::Status::Accepted;
        if (importCandidate(*c, false) && early) notify("Note: imported before validation (manual override)");
    } else if (action == 1) {
        g_candidates.Reject(c->category, c->modelKey, "rejected by user");
        notify("Candidate rejected: " + vhcandidates::formatKey(c->modelKey));
    } else if (action == 2) {
        if (g_candidates.Reopen(c->category, c->modelKey)) notify("Candidate reopened");
    }
    if (g_catalogLogger) g_catalogLogger->RequestFlush();
    refreshCandidateView(true);
    refreshCatalogPages();
}

// Round 11: the discovery scan only reads the ped and vehicle lists, so props never become candidates and the Prop
// Library stayed empty. This user action adds the dictionary's named props (VINCO_ModelNames.tsv, entity type
// "object", 64-bit spawn keys = MurmurHash3 low64 of the name) to the Prop Library. Existing records stay unchanged.
void importDictionaryProps() {
    if (!g_catalogLogger) return notify("Logger unavailable");
    const auto props = g_catalogLogger->DictionaryEntries("object", "spawn_key64");
    if (props.empty()) return notify("The model-name dictionary has no props (VINCO_ModelNames.tsv beside the menu)");
    size_t added = 0, present = 0, failed = 0;
    using R = vhcatalog::CatalogLogger::ImportResult;
    for (const auto& [key, name] : props) {
        const R r = g_catalogLogger->ImportRecord("object", "spawn_key64", key, name, "dictionary", 0, "");
        (r == R::Added ? added : r == R::AlreadyPresent ? present : failed)++;
    }
    g_catalogLogger->RequestFlush();
    char b[160];
    snprintf(b, sizeof(b), "Prop Library: %zu dictionary props added, %zu already there, %zu not added", added, present, failed);
    notify(b);
    refreshCatalogPages();
}

// Bulk import of validated candidates of one category (-1 = all). User action only, bounded per press.
void acceptValidated(int categoryFilter) {
    size_t imported = 0, skipped = 0;
    for (const auto& c : g_candidates.Snapshot(categoryFilter)) {
        if (c.status != vhcandidates::Status::Validated) continue;
        if (imported + skipped >= 200) break;  // bounded per action
        if (importCandidate(c, true)) ++imported; else ++skipped;
    }
    if (g_catalogLogger) g_catalogLogger->RequestFlush();
    char b[128];
    snprintf(b, sizeof(b), "Bulk import: %zu validated candidates accepted, %zu skipped", imported, skipped);
    notify(b);
    refreshCandidateView(true);
    refreshCatalogPages();
    g_statusCache.updatedAt = 0;  // counters on the next frame
}

void acceptVisibleValidated() { acceptValidated(g_candidateCategoryFilter); }

std::string shorten(const std::string& value, size_t maxChars) {  // counts bytes, but never cuts a letter of several bytes in half
    if (value.size() <= maxChars) return value;
    size_t keep = maxChars > 3 ? maxChars - 3 : maxChars;
    while (keep && (static_cast<unsigned char>(value[keep]) & 0xC0) == 0x80) --keep;
    return value.substr(0, keep) + (maxChars > 3 ? "..." : "");
}

// For a text whose size and place are shares of the window: cut to MOST, a share of its width (text_fit.h).
vhlang::Shown cutShare(const std::string& english, float size, float most) {
    return {vhfont::cut(vhlang::tr(english), size * vhhub::kRefH, most * vhhub::kRefW)};
}

void refreshCatalogPages(int onlyPage) {
    if (!g_catalogLogger) return;
    if (onlyPage == VEHICLE_HANGAR_P) {
        g_vehicleRecords = g_catalogLogger->Snapshot("vehicle");
        rebuildLibraryFilter(VEHICLE_HANGAR_P);
    } else if (onlyPage == NPC_LIBRARY_P) {
        g_pedRecords = g_catalogLogger->Snapshot("ped");
        rebuildLibraryFilter(NPC_LIBRARY_P);
    } else if (onlyPage == ANIMAL_LIBRARY_P) {
        g_animalRecords = g_catalogLogger->Snapshot("animal");
        rebuildLibraryFilter(ANIMAL_LIBRARY_P);
    } else if (onlyPage == PROP_LIBRARY_P) {
        g_objectRecords = g_catalogLogger->Snapshot("object");
        rebuildLibraryFilter(PROP_LIBRARY_P);
    } else {
        const auto records = g_catalogLogger->Snapshot();
        g_vehicleRecords.clear();
        g_pedRecords.clear();
        g_animalRecords.clear();
        g_objectRecords.clear();
        for (const auto& record : records) {
            if (record.entity_type == "vehicle") g_vehicleRecords.push_back(record);
            else if (record.entity_type == "ped") g_pedRecords.push_back(record);
            else if (record.entity_type == "animal") g_animalRecords.push_back(record);
            else if (record.entity_type == "object") g_objectRecords.push_back(record);
        }
        rebuildAllLibraryFilters();
    }
}

std::vector<vhcatalog::ModelRecord>& libraryRecords(int page) {
    if (page == VEHICLE_HANGAR_P) return g_vehicleRecords;
    if (page == NPC_LIBRARY_P) return g_pedRecords;
    if (page == ANIMAL_LIBRARY_P) return g_animalRecords;
    return g_objectRecords;
}

bool isLibraryPage(int page);
// Pages that open as a workspace window (catalogs and tools); the control center shows a preview card.
bool isWorkspacePage(int page) {
    return isLibraryPage(page) || page == WEAPON_LIBRARY_P || page == CLOTHING_LIBRARY_P || page == CANDIDATES_P ||
           page == LOGGER_P || page == SIGNALS_P;
}

bool isLibraryPage(int page) {
    return page == VEHICLE_HANGAR_P || page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P || page == PROP_LIBRARY_P;
}
bool workspaceHasSearch(int page) { return isLibraryPage(page) || page == WEAPON_LIBRARY_P || page == CLOTHING_LIBRARY_P; }

// Keys of an open workspace (menu redesign: shown in the menu's footer, the workspace sits in the content area).
std::vector<std::pair<std::string, std::string>> workspaceHints(int page) {
    if (isLibraryPage(page))
        return {{"CLICK", "Select"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"}, {"NUM 7/9", "Class / tab"},
                {"NUM 5", "Spawn (if enabled)"}, {"NUM .", "Name / class"}, {"NUM /", "Search"}, {"NUM *", "Quick switch"},
                {"ESC", "Back"}};
    if (page == CLOTHING_LIBRARY_P)
        return {{"CLICK", "Select"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"}, {"NUM 5", "Item id"},
                {"NUM /", "Search"}, {"NUM *", "Quick switch"}, {"ESC", "Back"}};
    if (page == WEAPON_LIBRARY_P)
        return {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"},
                {"NUM 5", "Equip"}, {"NUM /", "Search"}, {"NUM *", "Quick switch"}, {"ESC", "Back"}};
    if (page == CANDIDATES_P)
        return {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Category"}, {"PGUP/PGDN", "Status"},
                {"NUM 5", "Accept"}, {"NUM .", "Reject"}, {"NUM *", "Quick switch"}, {"ESC", "Back"}};
    return {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"}, {"NUM 5", "Apply"},
            {"NUM *", "Quick switch"}, {"ESC", "Back"}};
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
using namespace vhmenukeys::names;  // actUp and the others
volatile LONG g_pressed[actCount];   // presses nobody has asked about yet (take)
vhmenukeys::Directions g_directions;  // which of the four is held, and since when

// The keys nobody can take away. secondKeyRefusal asks here which keys are taken.
Act keyOfPrimary(DWORD vk) { return vhmenukeys::builtIn(static_cast<int>(vk)); }

// Second keys (Menu Keys page): the arrows, Enter and Backspace by default.
int g_secondKey[actCount] = {};
// What the number pad sends while NumLock is off or Shift is held. Its arrows, Page Up and Page Down need no line here: the built-in
// keys and the second keys have them.
constexpr vhkeywords::Pair<Act> kNumLockOff[] = {{VK_CLEAR, actChoose}, {VK_HOME, actPageBefore}, {VK_INSERT, actBack}, {VK_DELETE, actNextPart}};
// Which key of the menu this is, actNone: none. The player's second keys go before the number pad's other codes, so Home, Insert and
// Delete are free for them. Runs at every change of a key.
Act keyOf(DWORD vk) {
    if (const Act built = keyOfPrimary(vk); built != actNone && built != actMenu) return built;  // F4 counts as what the player made of it
    const int code = static_cast<int>(vk);
    Act second = vhkeywords::secondOf(g_secondKey, code, actNone);
    if (second == actOpen) second = actMenu;
    return second != actNone ? second : vhkeywords::actionOf(kNumLockOff, code, actNone);
}

// "Identify model" dialog: user name + class for one library model. The text is typed in onKey and guarded by
// g_nameTextLock; saving happens in the script (handleNameDialogInput).
struct NameDialog {
    bool open = false;
    int page = 0;
    std::string entityType, idKind, keyText, recordName, dictionaryName, traits;
    uint64_t key = 0;
    std::string text;      // edited user name (UTF-8), guarded by g_nameTextLock
    int classIndex = 0;    // 0 = no class, else ClassOptions(entityType)[classIndex - 1]
    int field = 0;         // 0 name, 1 class, 2 save, 3 clear, 4 cancel
} g_nameDialog;
std::mutex g_nameTextLock;
volatile LONG g_nameDialogEnter = 0, g_nameDialogEscape = 0;

// What this press types on the player's keyboard, or nothing.
std::string typedUtf8(DWORD vk, BYTE scanCode) {
    const bool writes = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') || vk == VK_SPACE || (vk >= VK_OEM_1 && vk <= VK_OEM_3) ||
                        (vk >= VK_OEM_4 && vk <= VK_OEM_8) || vk == VK_OEM_102;
    if (!writes) return {};
    // Asked past Windows' own answer: that one is "up" while the menu keeps the keys from the game.
    BYTE down[256] = {};
    constexpr int kSides[][3] = {{VK_SHIFT, VK_LSHIFT, VK_RSHIFT}, {VK_CONTROL, VK_LCONTROL, VK_RCONTROL}, {VK_MENU, VK_LMENU, VK_RMENU}};
    for (const auto& key : kSides)
        for (const int side : key)
            if (keyDownRaw(side)) down[side] = down[key[0]] = 0x80;
    down[VK_CAPITAL] = static_cast<BYTE>(GetKeyState(VK_CAPITAL) & 1);
    wchar_t typed[8] = {};
    constexpr UINT kLeaveAccents = 4;  // an accent waiting in a text field of the game survives
    const int n = ToUnicodeEx(vk, scanCode, down, typed, 8, kLeaveAccents, GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr)));
    const bool one = (n == 1 && typed[0] >= 0x20 && typed[0] != 0x7F) || (n == 2 && IS_SURROGATE_PAIR(typed[0], typed[1]));
    bool good = false;
    const std::string text = one ? textcore::fromWide({typed, static_cast<std::size_t>(n)}, &good) : std::string();
    return good ? text : std::string();
}

void popUtf8(std::string& text) { textcore::dropLastLetter(text); }

// In onKey. Returns true when the key was used by the dialog.
bool nameDialogKey(DWORD vk, BYTE scanCode) {
    if (vk == VK_RETURN) { InterlockedExchange(&g_nameDialogEnter, 1); return true; }
    if (vk == VK_ESCAPE) { InterlockedExchange(&g_nameDialogEscape, 1); return true; }
    std::lock_guard<std::mutex> lock(g_nameTextLock);
    if (vk == VK_BACK) { popUtf8(g_nameDialog.text); return true; }
    const std::string typed = typedUtf8(vk, scanCode);
    if (typed.empty()) return false;
    if (g_nameDialog.text.size() + typed.size() <= vhcatalog::CatalogLogger::kMaxNameBytes) g_nameDialog.text += typed;
    return true;
}

// In onKey: the custom trace pattern. Returns true when the key was used.
bool signalPatternKey(DWORD vk, BYTE scanCode) {
    std::lock_guard<std::mutex> lock(g_sigPatternLock);
    if (vk == VK_RETURN) { g_sigPatternEdit = false; return true; }
    if (vk == VK_ESCAPE) { g_sigPattern = g_sigPatternBefore; g_sigPatternEdit = false; return true; }
    if (vk == VK_BACK) { if (!g_sigPattern.empty()) g_sigPattern.pop_back(); return true; }
    const std::string typed = typedUtf8(vk, scanCode);
    if (typed.size() != 1) return !typed.empty();  // other characters are swallowed, not typed
    const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(typed[0])));
    if ((std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '*') && g_sigPattern.size() < 64) g_sigPattern += c;
    return true;
}

// In onKey: typing into the header search, and into the search of a catalogue. True: the key was used.
bool globalSearchKey(DWORD vk, BYTE scanCode) {
    const std::string letter = typedUtf8(vk, scanCode);
    std::lock_guard<std::mutex> lock(g_globalSearchLock);
    const vhmenukeys::Typed typed = vhmenukeys::searchTyped(g_globalSearchText, static_cast<int>(vk), vhmenukeys::latin(letter));
    if (typed.ends) g_globalSearchActive = false;
    return typed.used;
}
bool catalogueSearchKey(DWORD vk, BYTE scanCode) {
    const int page = g_book.way.empty() ? 0 : g_book.way.back();
    std::string& text = page == WEAPON_LIBRARY_P ? g_weaponSearchText : page == CLOTHING_LIBRARY_P ? g_clothSearchText : g_librarySearchText;
    const std::string letter = typedUtf8(vk, scanCode);
    const bool gamesWords = page == WEAPON_LIBRARY_P || page == CLOTHING_LIBRARY_P;  // in the player's language; the names of models are English
    const vhmenukeys::Typed typed = vhmenukeys::searchTyped(text, static_cast<int>(vk), gamesWords ? letter : vhmenukeys::latin(letter));
    if (typed.ends) g_searchActive = false;
    if (typed.changed) rebuildSearchFilter(page);
    return typed.used;
}

// The pad's buttons. `up` gives back what the press meant, also when the menu was closed meanwhile.
Act padKeyOf(DWORD vk, bool up) {
    static vhmenukeys::Pad pad;
    return pad.change(static_cast<int>(vk), up, g_open, g_padMenu);
}

std::string vkName(int vk);  // platform_pages.inc
// The numpad with NumLock off (or Shift held) sends the arrow block's keys, but not marked as extended: back to the
// numpad key, so a Lua mod's "numpad ." works either way (2026-12-21: the gravity gun's key never arrived).
DWORD numpadKeyOf(DWORD vk, BOOL extended) {
    if (extended) return vk;
    switch (vk) {
        case VK_DELETE: return VK_DECIMAL;
        case VK_INSERT: return VK_NUMPAD0;
        case VK_END: return VK_NUMPAD1;
        case VK_DOWN: return VK_NUMPAD2;
        case VK_NEXT: return VK_NUMPAD3;
        case VK_LEFT: return VK_NUMPAD4;
        case VK_CLEAR: return VK_NUMPAD5;
        case VK_RIGHT: return VK_NUMPAD6;
        case VK_HOME: return VK_NUMPAD7;
        case VK_UP: return VK_NUMPAD8;
        case VK_PRIOR: return VK_NUMPAD9;
        default: return vk;
    }
}
namespace vhpanels { bool onKey(int vk, bool repeat); bool closingKeyHeld(); void frame(); }  // notes.inc
namespace vhphoneui { bool onKey(int vk, bool repeat, DWORD code, BYTE scan); bool sentByUs(int vk); bool hasBackKey(); }  // phone.inc, phone_take.inc
namespace vhkeyscreen { bool isOpen(); void open(); void close(); void frame(); }  // keys_screen.inc: all keys on a picture
namespace vhesc { bool takesKeys(); void tick(); void shutdown(); }  // esc_menu.inc: the loading page and the page over the pause menu
// The parts of the menu that can take a key. Who is asked before whom stands in keys_core.h, with its test.
struct KeyTakers {
    using Press = vhmenukeys::Press;
    static DWORD code(const Press& p) { return static_cast<DWORD>(p.code); }
    static DWORD ours(const Press& p) { return static_cast<DWORD>(p.ours); }

    void heldButtons(const Press& p) { vhpad::note(p.code, p.up); }
    bool keysOnPicture(const Press&) { return vhkeyscreen::isOpen(); }
    bool rowKeyChosen(const Press& p) { return vhkeys::onKeyDown(p.ours, p.again, true); }
    bool modKeyChosen(const Press& p) {
        if (!g_luaKeyAsk) return false;
        int none = 0;
        g_luaKeyGot.compare_exchange_strong(none, p.ours);  // the first one counts
        return true;
    }
    bool secondKeyChosen(const Press& p) {
        if (g_keyCaptureFor < 0) return false;
        g_keyCaptureGot = p.code;
        return true;
    }
    bool typedIntoRow(const Press& p) { return g_textEdit && textEditKey(code(p), p.scan); }
    bool pausePage(const Press&) { return vhesc::takesKeys(); }
    bool panels(const Press& p) { return vhpanels::onKey(p.ours, p.again); }
    bool screens(const Press& p) { return vhscreens::onKey(p.ours, p.again, code(p), p.scan); }
    bool phone(const Press& p) { return vhphoneui::onKey(p.ours, p.again, code(p), p.scan); }
    bool toldToMods(const Press& p) { luaQueueKey(ours(p)); return false; }
    bool rowKeys(const Press& p) { vhkeys::onKeyDown(p.ours, p.again, false); return false; }
    bool tracePattern(const Press& p) { return g_sigPatternEdit && signalPatternKey(code(p), p.scan); }
    bool nameDialog(const Press& p) { return g_nameDialog.open && nameDialogKey(code(p), p.scan); }
    bool question(const Press& p) {
        if (!g_confirm.open || p.code != VK_RETURN) return false;
        InterlockedExchange(&g_confirmEnter, 1);
        return true;
    }
    bool modLibrary(const Press& p) { return vhmodlib::orderKey(code(p), p.again) || vhmodlib::searchKey(code(p), p.scan); }
    bool vehicleStudio(const Press& p) { return vstudio::searchKey(code(p), p.scan); }
    bool wardrobe(const Press& p) { return wstudio::searchKey(code(p), p.scan); }
    bool inspector(const Press& p) { return istudio::searchKey(code(p), p.scan); }
    bool search(const Press& p) { return g_globalSearchActive && globalSearchKey(code(p), p.scan); }
    bool catalogueSearch(const Press& p) { return g_searchActive && catalogueSearchKey(code(p), p.scan); }

    bool menuKeys(const Press& p) {
        Act key = keyOf(code(p));
        if (key == actNone) key = padKeyOf(code(p), p.up);
        if (key == actNone) return false;
        if (p.again) return true;
        g_directions.change(key, p.up);
        if (!p.up) InterlockedIncrement(&g_pressed[key]);
        return true;
    }
};
// The hook calls this once for every change of a key or a pad button, between two ticks of the script and on its thread.
void onKey(DWORD vk, WORD, BYTE scanCode, BOOL extended, BOOL, BOOL wasDown, BOOL isUpNow) {
    vhmenukeys::Press p;
    p.code = static_cast<int>(vk);
    p.ours = static_cast<int>(numpadKeyOf(vk, extended));
    p.scan = scanCode;
    p.again = wasDown && !isUpNow;
    p.up = isUpNow != FALSE;
    p.menuOpen = g_open;
    if (!p.up && vhphoneui::sentByUs(p.code)) return;  // pressed for the game's phone: no prompt, panel or mod of ours takes it for the player's
    p.opens = p.code && (p.code == g_secondKey[actOpen] || p.code == g_secondKey[actMenu]);
    static KeyTakers takers;
    vhmenukeys::give(takers, p);
}

// Has the key been pressed since the last question? The four directions count again while they are held.
bool take(Act k) {
    return g_directions.ask(k, InterlockedExchange(&g_pressed[k], 0) > 0, GetTickCount64());
}
int takeSideways() {  // -1 left, 1 right
    const bool left = take(actLeft), right = take(actRight);
    return right ? 1 : left ? -1 : 0;
}
void forgetPresses() {
    for (auto& pressed : g_pressed) InterlockedExchange(&pressed, 0);
    g_directions.stop();
}

std::string lowerCopy(const std::string& value) { return textcore::lowerLetters(value); }  // for searching: names come in the player's language

bool containsInsensitive(const std::string& value, const std::string& query) {
    if (query.empty()) return true;
    return textcore::searchable(value).find(lowerCopy(query)) != std::string::npos;
}

std::vector<int>& filteredLibraryIndices(int page) {
    if (page == VEHICLE_HANGAR_P) return g_visibleVehicles;
    if (page == NPC_LIBRARY_P) return g_visiblePeds;
    if (page == ANIMAL_LIBRARY_P) return g_visibleAnimals;
    return g_visibleProps;
}

void catRebuild(int page);  // catalogue_view.inc: families, classes, search and sort of a catalogue
void catStepFamily(int page, int direction);
void catStepChip(int page, int direction);
void catApply(int page, int family);
void catPickChip(int page, int index);
extern int g_catSort;
extern bool g_catFold;
const char* catName(int page);
void rebuildLibraryFilter(int page) { catRebuild(page); }

void rebuildAllLibraryFilters() {
    rebuildLibraryFilter(VEHICLE_HANGAR_P);
    rebuildLibraryFilter(NPC_LIBRARY_P);
    rebuildLibraryFilter(ANIMAL_LIBRARY_P);
    rebuildLibraryFilter(PROP_LIBRARY_P);
}

// The weapon library: the weapons of our list (weaponlist.h), so that it is there before the game has loaded its own, and behind them what
// the running game has besides (a newer version). A new list after another load or language, never in the middle of a tick.
struct LibraryWeapon { std::string name, group; uint32_t item = 0, type = 0; };  // item: the inventory's; type: the picture's, 0 without one
unsigned g_weaponsFor = ~0u;  // the filter was made from this list
const std::vector<LibraryWeapon>& libraryWeapons() {
    static std::vector<LibraryWeapon> list;
    static unsigned made = 0;
    const unsigned now = vinco::goods::version();
    if (!list.empty() && made == now) return list;
    made = now, list.clear();
    std::unordered_set<uint32_t> known;
    for (const auto& w : vinco::arms::kWeapons)
        if (known.insert(w.item).second) list.push_back({w.label, vinco::arms::titleOf(w.shelf), w.item, vhweapons::typeOf(w.item)});
    for (const uint32_t item : vinco::goods::weapons())  // without words it is nothing for a player: the bite of a dog
        if (std::string name = vinco::goods::wordsFor(item); !name.empty() && known.insert(item).second) list.push_back({std::move(name), "More weapons", item, vhweapons::typeOf(item)});
    return list;
}
// Weapon categories in the order of the list (Weapon Library workspace column).
std::vector<std::string> weaponCategories() {
    std::vector<std::string> list;
    for (const LibraryWeapon& w : libraryWeapons())
        if (std::find(list.begin(), list.end(), w.group) == list.end()) list.push_back(w.group);
    return list;
}

void rebuildWeaponFilter() {
    const auto& weapons = libraryWeapons();
    const std::vector<std::string> categories = weaponCategories();
    g_weaponsFor = vinco::goods::version();
    g_visibleWeapons.clear();
    g_weaponCategory = std::clamp(g_weaponCategory, 0, static_cast<int>(categories.size()));
    const std::vector<std::string> typed = wordsearch::wordsOf(g_weaponSearchText);  // every word somewhere, in any order: as the other libraries search
    for (size_t i = 0; i < weapons.size(); ++i) {
        const LibraryWeapon& w = weapons[i];
        if (g_weaponCategory > 0 && categories[static_cast<size_t>(g_weaponCategory - 1)] != w.group) continue;
        if (wordsearch::finds(typed, {w.name, w.group, vhweapons::typeWords(w.item)})) g_visibleWeapons.push_back(static_cast<int>(i));
    }
    g_weaponSelection = std::clamp(g_weaponSelection, 0, std::max(0, static_cast<int>(g_visibleWeapons.size()) - 1));
}
std::vector<int>& filteredWeaponIndices() {  // places in libraryWeapons()
    if (g_weaponsFor != vinco::goods::version()) rebuildWeaponFilter();
    return g_visibleWeapons;
}

// ---- Clothing Library (2026-12-11) -------------------------------------------------------------------------------
// Every piece of clothing of the running game (clothes_live.h), read once the library or the wardrobe studio is opened for the first
// time. VINCO_Clothing.tsv beside the menu only has names for pieces the game has no words for. ADD TO WARDROBE [Lab]: see below.
using ClothingItem = vhclothes::Piece;
std::vector<ClothingItem> g_clothes;
const std::shared_ptr<std::string> g_clothesCount = std::make_shared<std::string>();  // "6311 items" beside the row that opens them; empty: not known yet
unsigned g_clothesMade = 0;  // goes up when g_clothes was made anew: places in it are others then
std::vector<std::string> g_clothCategories;  // by size, largest first
std::vector<int> g_visibleClothes;
bool g_clothesLoaded = false;

// ---- Add to wardrobe [Lab] (2026-12-12) ----------------------------------------------------------------------------
// One piece goes into your wardrobe the way the game itself hands out goods, the same one that pays money into your wallet
// (menu/game/ledger.cpp: the code is compared before the first booking, and the saves are copied). Seen working in our logs: one shirt on
// 2026-12-13, 65 pieces on 12-19, 41 on 12-21, each with a transaction number of the game. Only for the character the piece is made for,
// and never twice: how many you own is read before it and again 1.5 s later. Saving keeps what was added.
struct WardrobeCheck { bool pending = false; ULONGLONG due = 0; uint32_t item = 0; int before = 0; std::string name; } g_wardrobeCheck;
uint32_t g_wardrobeArmed = 0;  // item id of the first click (a second click within 4 s adds)
ULONGLONG g_wardrobeArmedAt = 0;
int bodyWho();
int wardrobeCount(uint32_t item) {
    constexpr uint64_t kCountWithItemId = 0x0368842118780FA2ull;
    if (!nativeExists(kCountWithItemId) || !me().valid()) return -1;
    const int inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me());
    return INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID(inv, static_cast<Hash>(item), FALSE);
}
// One piece into the wardrobe. The booking module looks for a quiet moment and at the game's code, and copies the saves before the first one.
vinco::Answer wardrobeBook(const ClothingItem& c, int before) {
    const vinco::Answer a = vinco::ledger::wardrobeIn(c.hash);
    char b[300];
    snprintf(b, sizeof(b), "VINCO: Wardrobe: add %s 0x%08X -> %s (owned before %d)", c.base.c_str(), c.hash,
             a.outcome == vinco::Outcome::done ? "taken" : a.text.c_str(), before);
    if (a.outcome != vinco::Outcome::busy) logLine(b);
    return a;
}
void wardrobeAdd(const ClothingItem& c) {
    const std::string name = c.base + (c.variant.empty() ? "" : " (" + c.variant + ")");
    const int who = bodyWho();
    if (who < 0) return notify("Wardrobe: only as Jason or Lucia (not in a borrowed body)");
    const char* me_ = who ? "Lucia" : "Jason";
    if (!vhclothes::isFor(c.who, me_)) return notify("Wardrobe: " + name + " is for " + c.who + " - you play " + me_);
    if (g_wardrobeCheck.pending) return notify("Wardrobe: the last item is still being checked - try again in a moment");
    const int before = wardrobeCount(c.hash);
    if (before > 0) return notify("Wardrobe: you already own " + name);
    const vinco::Answer a = wardrobeBook(c, before);
    if (a.outcome != vinco::Outcome::done) return notify(a.text);
    g_wardrobeCheck = {true, GetTickCount64() + 1500, c.hash, before, name};
    notify("Wardrobe: " + name + " sent - checking in 1.5 s");
}
// Add all shown [Lab] (2026-12-13, requested as an "add all" function): every item of the current filter that is for the
// character you play and not owned yet, through the same add-items call, 6 per script tick (no per-item notify; one
// summary at the end, every call in the log). Esc-free: "Stop adding" on the same button.
std::vector<int> g_wardrobeQueue;  // indices into g_clothes
size_t g_wardrobeQueueAt = 0;
int g_wardrobeAdded = 0, g_wardrobeSkipped = 0, g_wardrobeFailed = 0;
ULONGLONG g_wardrobeWaits = 0;  // since when the next piece waits for the game or for another booking; 0: it does not
bool g_wardrobeAllArmed = false;
ULONGLONG g_wardrobeAllArmedAt = 0;
// later: not now, the same piece is tried again. stop: why says what ends the run.
enum class Put { added, skipped, refused, later, stop };
Put wardrobePut(const ClothingItem& c, std::string* why) {
    const int who = bodyWho();
    if (who < 0) return *why = "Wardrobe: only as Jason or Lucia (not in a borrowed body)", Put::stop;
    if (!vhclothes::isFor(c.who, who ? "Lucia" : "Jason")) return Put::skipped;
    const int have = wardrobeCount(c.hash);
    if (have > 0) return Put::skipped;
    const vinco::Answer a = wardrobeBook(c, have);
    *why = a.text;
    switch (a.outcome) {
    case vinco::Outcome::done: return Put::added;
    case vinco::Outcome::busy: return Put::later;
    case vinco::Outcome::failed: return Put::refused;
    default: return Put::stop;
    }
}
// For whoever adds single pieces: 1 added, 0 skipped (for the other character, or yours already), -1 not, why says the reason.
[[maybe_unused]] int wardrobeAddQuiet(const ClothingItem& c, std::string* why) {
    const Put put = wardrobePut(c, why);
    return put == Put::added ? 1 : put == Put::skipped ? 0 : -1;
}
void wardrobeAddAllShown() {
    if (!g_wardrobeQueue.empty()) {
        g_wardrobeQueue.clear();
        return notify("Wardrobe: stopped - " + std::to_string(g_wardrobeAdded) + " added so far");
    }
    if (g_wardrobeCheck.pending) return notify("Wardrobe: the last item is still being checked - try again in a moment");
    g_wardrobeQueue = g_visibleClothes;
    g_wardrobeQueueAt = 0;
    g_wardrobeAdded = g_wardrobeSkipped = g_wardrobeFailed = 0;
    g_wardrobeWaits = 0;
    notify("Wardrobe: adding up to " + std::to_string(g_wardrobeQueue.size()) + " items (only those for you, not owned)...");
}
void tickWardrobeQueue() {
    if (g_wardrobeQueue.empty()) return;
    for (int n = 0; n < 6 && g_wardrobeQueueAt < g_wardrobeQueue.size(); ++n, ++g_wardrobeQueueAt) {
        const int index = g_wardrobeQueue[g_wardrobeQueueAt];
        if (index < 0 || static_cast<size_t>(index) >= g_clothes.size()) continue;
        std::string why;
        const Put put = wardrobePut(g_clothes[static_cast<size_t>(index)], &why);
        const ULONGLONG now = GetTickCount64();
        if (put != Put::later) g_wardrobeWaits = 0;
        else if (!g_wardrobeWaits) g_wardrobeWaits = now;
        if (put == Put::later && now - g_wardrobeWaits < 30000) return;
        if (put == Put::later || put == Put::stop) {
            g_wardrobeQueue.clear();
            logForNotify(why);
            return notify(why + " (" + std::to_string(g_wardrobeAdded) + " added before)");
        }
        ++(put == Put::added ? g_wardrobeAdded : put == Put::skipped ? g_wardrobeSkipped : g_wardrobeFailed);
    }
    if (g_wardrobeQueueAt < g_wardrobeQueue.size()) return;
    g_wardrobeQueue.clear();
    std::string text = "Wardrobe: " + std::to_string(g_wardrobeAdded) + " items added, " +
                       std::to_string(g_wardrobeSkipped) + " skipped (other character or already yours) - save to keep them";
    if (g_wardrobeFailed)
        text = "Wardrobe: " + std::to_string(g_wardrobeAdded) + " items added, " + std::to_string(g_wardrobeSkipped) +
               " skipped (other character or already yours), " + std::to_string(g_wardrobeFailed) + " refused - save to keep them";
    logForNotify(text);
    notify(text);
}
void tickWardrobeCheck() {
    tickWardrobeQueue();
    if (!g_wardrobeCheck.pending || GetTickCount64() < g_wardrobeCheck.due) return;
    g_wardrobeCheck.pending = false;
    const int after = wardrobeCount(g_wardrobeCheck.item);
    const std::string text = after > g_wardrobeCheck.before
        ? "Wardrobe: " + g_wardrobeCheck.name + " is yours now - look in your wardrobe at a safehouse"
        : after < 0 ? "Wardrobe: " + g_wardrobeCheck.name + " sent; owned count not readable - check your wardrobe"
                    : "Wardrobe: the game did not add " + g_wardrobeCheck.name + " (owned count still " + std::to_string(after) + ")";
    logForNotify(text);
    notify(text);
}
#include "armour.inc"
#include "uniforms.inc"
#include "hud.inc"
#include "character_height.inc"
#include "other_people.inc"
#include "items_weather_map.inc"

void rebuildClothingFilter();
std::vector<vhclothes::StandIn> clothingStandIns() {  // hash, name, variant
    std::vector<vhclothes::StandIn> list;
    textcore::Lines lines(menuFile(L"VINCO_Clothing.tsv"));
    for (std::string_view line; lines.next(line);) {
        const std::vector<std::string_view> c = textcore::cells(line);
        uint64_t hash = 0;
        if (c.size() >= 3 && textcore::hexNumber(c[0], hash) && static_cast<uint32_t>(hash) && !c[1].empty()) list.push_back({static_cast<uint32_t>(hash), std::string(c[1]), std::string(c[2])});
    }
    return list;
}
// A new list of the game's: the pieces chosen, the open category and what waits for the wardrobe stay the same ones.
void takeClothes() {
    static size_t shown = 0;
    if (const size_t n = vhclothes::count(); n != shown) shown = n, *g_clothesCount = std::to_string(n) + " items";
    const unsigned made = vhclothes::version();
    if (!made || made == g_clothesMade) return;
    const auto hashAt = [](int i) { return i >= 0 && static_cast<size_t>(i) < g_clothes.size() ? g_clothes[static_cast<size_t>(i)].hash : 0u; };
    const uint32_t chosen = g_clothSelection >= 0 && static_cast<size_t>(g_clothSelection) < g_visibleClothes.size() ? hashAt(g_visibleClothes[static_cast<size_t>(g_clothSelection)]) : 0;
    const std::string category = g_clothCategory > 0 && static_cast<size_t>(g_clothCategory) <= g_clothCategories.size() ? g_clothCategories[static_cast<size_t>(g_clothCategory) - 1] : std::string();
    std::vector<uint32_t> waiting;
    for (const int i : g_wardrobeQueue) waiting.push_back(hashAt(i));
    g_clothes = vhclothes::pieces(), g_clothCategories = vhclothes::categories();
    g_clothesMade = made, g_clothesLoaded = true;
    if (!waiting.empty()) {
        std::unordered_map<uint32_t, int> at;
        for (size_t i = 0; i < g_clothes.size(); ++i) at.emplace(g_clothes[i].hash, static_cast<int>(i));
        for (size_t i = 0; i < waiting.size(); ++i) {
            const auto it = at.find(waiting[i]);
            g_wardrobeQueue[i] = it == at.end() ? -1 : it->second;
        }
    }
    const auto same = std::find(g_clothCategories.begin(), g_clothCategories.end(), category);
    g_clothCategory = category.empty() || same == g_clothCategories.end() ? 0 : static_cast<int>(same - g_clothCategories.begin()) + 1;
    rebuildClothingFilter();
    for (size_t i = 0; i < g_visibleClothes.size(); ++i)
        if (chosen && hashAt(g_visibleClothes[i]) == chosen) g_clothSelection = static_cast<int>(i);
}
void loadClothing() {  // asks for the list. g_clothesLoaded says whether it is there; until then this may be called every frame
    vhclothes::useStandIns(&clothingStandIns);
    vhclothes::want();
}
// What the pages say while there is nothing to show.
std::string clothesWhy() {
    std::string why;
    vhclothes::state(&why);
    return why.empty() ? "The game's list of clothes is being read ..." : why;
}

// Counted once for each list of the game's: the page asked for every category in every frame, each time over all 4,800 pieces.
int clothCategoryCount(const std::string& category) {
    static std::unordered_map<std::string, int> counts;
    static unsigned of = ~0u;
    static size_t pieces = 0;
    if (of != g_clothesMade || pieces != g_clothes.size()) {
        of = g_clothesMade, pieces = g_clothes.size(), counts.clear();
        for (const auto& c : g_clothes) ++counts[c.category];
    }
    const auto it = counts.find(category);
    return it == counts.end() ? 0 : it->second;
}
void rebuildClothingFilter() {
    if (!g_clothesLoaded) loadClothing();
    g_visibleClothes.clear();
    g_clothCategory = std::clamp(g_clothCategory, 0, static_cast<int>(g_clothCategories.size()));
    const std::string* only = g_clothCategory > 0 ? &g_clothCategories[static_cast<size_t>(g_clothCategory - 1)] : nullptr;
    const std::vector<std::string> typed = wordsearch::wordsOf(g_clothSearchText);  // once; every word somewhere, in any order: as the other libraries search
    for (size_t i = 0; i < g_clothes.size(); ++i) {
        const auto& c = g_clothes[i];
        if (only && c.category != *only) continue;
        if (wordsearch::finds(typed, {c.base, c.variant, c.category, c.who})) g_visibleClothes.push_back(static_cast<int>(i));
    }
    const int maxIndex = g_visibleClothes.empty() ? 0 : static_cast<int>(g_visibleClothes.size() - 1);
    g_clothSelection = std::clamp(g_clothSelection, 0, maxIndex);
}
std::string clothHash(uint32_t h) {
    char b[16];
    snprintf(b, sizeof(b), "0x%08X", h);
    return b;
}

void rebuildSearchFilter(int page) {
    if (page == CLOTHING_LIBRARY_P) rebuildClothingFilter();
    else if (page == WEAPON_LIBRARY_P) rebuildWeaponFilter();
    else if (isLibraryPage(page)) rebuildLibraryFilter(page);
}

// Global search (header): every function row on every page, label matches first, then descriptions.
bool globalSearchShown() {
    std::lock_guard<std::mutex> lock(g_globalSearchLock);
    return g_globalSearchActive || !g_globalSearchText.empty();
}

std::string globalSearchQuery() {
    std::lock_guard<std::mutex> lock(g_globalSearchLock);
    return g_globalSearchText;
}

void clearGlobalSearch() {
    std::lock_guard<std::mutex> lock(g_globalSearchLock);
    g_globalSearchText.clear();
    g_globalSearchActive = false;
}

// Another number as soon as a page has got new rows.
std::size_t rowsStamp() {
    std::size_t stamp = g_book.sheets.size();
    for (const MenuSheet& page : g_book.sheets) stamp = stamp * 31 + page.rows.size() + reinterpret_cast<std::uintptr_t>(page.rows.data());
    return stamp;
}
// A result is a page and a row on it. When a page was built anew they are searched again, at most twice a second; whoever reads one
// before that asks vhlist::resultRow whether the row is still there.
void refreshSearchResults() {
    static std::size_t builtFrom = 0;
    static ULONGLONG builtAt = 0;
    const ULONGLONG now = GetTickCount64();
    const std::string query = globalSearchQuery();
    const bool same = query == g_searchBuiltFor;
    if (same && (query.empty() || now - builtAt < 500 || rowsStamp() == builtFrom)) return;
    builtAt = now, builtFrom = rowsStamp();
    g_searchBuiltFor = query;
    g_searchResults.clear();
    if (!same) g_searchCursor = 0;
    if (query.empty()) return;
    rdSearch(query);  // menu redesign: the tabs' rows, each with its "GROUP > Tab" path (redesign_view.inc)
}

// Set when the menu closes: the game input stays blocked until the closing key (F4, Esc,
// NUM 0) and the mouse buttons are released, so the press never reaches the game
// (Esc would open the pause menu, a held button would fire).
bool g_holdBlockAfterClose = false;

bool closingInputHeld() {
    for (int vk : {VK_F4, VK_ESCAPE, VK_NUMPAD0, VK_INSERT, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON})
        if (keyDownRaw(vk)) return true;
    if (vhpanels::closingKeyHeld()) return true;
    return (g_secondKey[actMenu] && keyDownRaw(g_secondKey[actMenu])) || (g_secondKey[actOpen] && keyDownRaw(g_secondKey[actOpen]));  // both close it too
}

void endTyping(vinco::layers::Fields which = ~0u);
void setMenuOpen(bool open) {
    if (g_open == open) return;
    if (!open) vhkeyscreen::close();
    if (!open) endTyping();  // a name, or the wait for a key: the next key would be taken for it when the menu opens again
    g_open = open;
    g_directions.stop();  // a direction that is still held belongs to the game now, or did until now
    if (open) rdCheckLayout();  // once: rows that point at nothing, storage rows no tab shows (log)
    g_sigPatternEdit = false;
    sig(vhsignals::kMenu, open ? "menu opened" : "menu closed");
    ::vhfault::step(open ? "menu-open" : "menu-closed");
    g_holdBlockAfterClose = !open;
    g_searchActive = false;
    g_nameDialog.open = false;
    g_hubOpen = false;
    g_confirm.open = false;
    g_globalSearchActive = false;
    g_scrollDrag = {};
    overlaySetMouseMode(open && !(g_panelStyle == 1 && g_miniPlay));
    if (!open) {
        g_hitRegions.clear();
        g_thumbPages.ReleaseAll();  // closed menu: no decoded preview pages
    }
}

int currentPageForSignals() { return g_book.way.empty() ? MAIN : g_book.way.back(); }

void selectMenuPage(int page) {
    // Menu redesign: a storage page (old Player & Vitals, Driving, ...) opens the tab that shows its rows.
    if (const int tab = rdStorageTab(page); tab >= 0) page = tab;
    // Build the potentially large catalog snapshot only when the user opens a library.
    if (isLibraryPage(page)) refreshCatalogPages(page);
    if (page == NPC_LIBRARY_P) refreshCatalogPages(ANIMAL_LIBRARY_P);  // People & animals lists both
    else if (page == ANIMAL_LIBRARY_P) refreshCatalogPages(NPC_LIBRARY_P);
    if (page == CANDIDATES_P) refreshCandidateView(true);
    g_searchActive = false;
    g_sigPatternEdit = false;
    if (!isWorkspacePage(page)) g_workspaceOpen = false;
    else if (vhtheme::studio() && (isLibraryPage(page) || page == WEAPON_LIBRARY_P || page == CLOTHING_LIBRARY_P))
        g_workspaceOpen = true;  // Studio look: a catalogue opens at once (Esc still closes it to its card)
    if (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P || page == PROP_LIBRARY_P) g_modelDbPage = page;
    clearGlobalSearch();
    if (page != currentPageForSignals()) {
        sig(vhsignals::kMenu, std::string("page ") + pageTabLabel(page));
        ::vhfault::step(vhfaults::pageStep(page));
    }
    g_groups.remember(rdNavTab(page));
    g_book.way.clear();
    g_book.way.push_back(MAIN);
    if (page != MAIN) {  // a sub-page sits on its tab: Esc goes back to the tab
        if (const int parent = rdParentTab(page); parent >= 0) g_book.way.push_back(parent);
        g_book.way.push_back(page);
    } else {
        rdRebuildHome();
    }
}

int currentPage() { return g_book.way.empty() ? MAIN : g_book.way.back(); }

// PageUp/PageDown: previous/next group, reopening the page last used there.
void cycleMenuGroup(int direction) { selectMenuPage(g_groups.stepGroup(rdNavTab(currentPage()), direction)); }

// NUM 7/9: previous/next page inside the active group.
void cycleMenuPage(int direction) { selectMenuPage(g_groups.stepPage(rdNavTab(currentPage()), direction)); }

// Workspaces: a window over the control center for the catalogs and tools.
void openWorkspace(int page) {
    selectMenuPage(page);
    if (!isWorkspacePage(page)) return;
    g_workspaceOpen = true;
    g_hubOpen = false;
    sig(vhsignals::kMenu, std::string("workspace ") + pageTabLabel(page));
}

void closeWorkspace() {
    g_workspaceOpen = false;
    g_searchActive = false;
}
// Esc / X in a workspace: opened from a row, back to that row's tab; a catalogue tab keeps its card (NUM 5 opens it).
void leaveWorkspace() {
    closeWorkspace();
    if (g_book.way.size() > 2 && !isWorkspacePage(g_book.way[g_book.way.size() - 2])) selectMenuPage(g_book.way[g_book.way.size() - 2]);
}

// Vehicle finder (from the Hangar): the Discovery Center showing the validated vehicle candidates, ready to accept.
void openVehicleFinder() {
    g_candidateCategoryFilter = static_cast<int>(vhcandidates::Category::Vehicle);
    g_candidateStatusFilter = 1;  // VALIDATED
    g_candidateSelection = 0;
    openWorkspace(CANDIDATES_P);
    refreshCandidateView(true);
}

// Launcher tiles: Vehicle Hangar, Model Database, Discovery Center, Weapon Library, Discovery Logger,
// Signal Recorder.
constexpr int kHubTileCount = 8;  // menu redesign: the five catalogues, then the three research tools
int hubTilePage(int tile) {
    switch (tile) {
        case 0: return VEHICLE_HANGAR_P;
        case 1: return PROP_LIBRARY_P;
        case 2: return g_modelDbPage == ANIMAL_LIBRARY_P ? ANIMAL_LIBRARY_P : NPC_LIBRARY_P;
        case 3: return CLOTHING_LIBRARY_P;
        case 4: return WEAPON_LIBRARY_P;
        case 5: return CANDIDATES_P;
        case 6: return LOGGER_P;
        default: return SIGNALS_P;
    }
}

void toggleDiscoveryLogger() {
    if (!g_loggerReady || !g_catalogLogger) return notify("Logger unavailable");
    g_loggerToggle = !g_loggerToggle;
    g_catalogLogger->SetEnabled(g_loggerToggle);
    g_nextDiscoveryScan = 0;
    notify(g_loggerToggle ? "Discovery Logger ON" : "Discovery Logger OFF - data flush requested");
}

uint64_t parseModelKey(const std::string& text) {
    try {
        size_t used = 0;
        const uint64_t value = std::stoull(text, &used, 0);
        return used == text.size() ? value : 0;
    } catch (...) { return 0; }
}

struct SpawnedEntity { Entity e; std::string what; };
std::vector<SpawnedEntity> g_spawned;
constexpr size_t kSpawnedMost = 256;

// Round 11: peds and animals were reported as spawned but nobody saw them. Every spawn is now logged with what the
// game says about the new entity right away and again 2 s later (exists, visible, distance, model), and the entity is
// marked as a mission entity (SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE), corroborated) so the population cleanup
// does not remove it at once.
struct SpawnCheck { Entity e; std::string what; uint64_t key = 0; int at = 0; bool byMod = false; };  // a mod tries places and takes away what does not fit: no word to you
std::vector<SpawnCheck> g_spawnChecks;

void logSpawnState(const Entity& e, const std::string& what, uint64_t key, const char* when) {
    const bool exists = e.valid() && ENTITY::DOES_ENTITY_EXIST(e);
    char b[300];
    if (!exists) {
        snprintf(b, sizeof(b), "VINCO: spawn %s %016llX %s: entity %016llX:%016llX does not exist", what.c_str(),
                 static_cast<unsigned long long>(key), when, static_cast<unsigned long long>(e.a),
                 static_cast<unsigned long long>(e.b));
    } else {
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE), mine = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const float dx = at.x - mine.x, dy = at.y - mine.y, dz = at.z - mine.z;
        snprintf(b, sizeof(b),
                 "VINCO: spawn %s %016llX %s: exists, visible %s, model %016llX, %.1f m away (dz %.1f), at %.1f %.1f %.1f",
                 what.c_str(), static_cast<unsigned long long>(key), when, ENTITY::IS_ENTITY_VISIBLE(e) ? "yes" : "no",
                 static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(e)), std::sqrt(dx * dx + dy * dy + dz * dz), dz,
                 at.x, at.y, at.z);
    }
    logLine(b);
}

void tickSpawnChecks() {
    if (g_spawnChecks.empty()) return;
    const int now = MISC::GET_GAME_TIMER();
    for (auto it = g_spawnChecks.begin(); it != g_spawnChecks.end();) {
        if (now < it->at) { ++it; continue; }
        logSpawnState(it->e, it->what, it->key, "after 2 s");
        if (!it->byMod && !ENTITY::DOES_ENTITY_EXIST(it->e)) notify("Spawned " + it->what + " is gone again (see the VINCOHook log (VINCO/logs))");
        it = g_spawnChecks.erase(it);
    }
}

// Spawn and get in (2026-12-19): some vehicles are hard to enter on foot (boats, aircraft, big trucks, odd doors). The
// buttons set this for one spawn; the vehicle spawn paths of the libraries, My vehicles and Saved cars then seat you at
// the wheel (SET_PED_INTO_VEHICLE(ped, vehicle, -1), as Enter nearest vehicle). Lua spawns never seat anyone.
void seatIfAsked(const Vehicle& v, const char* what) {
    if (!g_seatInSpawn) return;
    g_seatInSpawn = false;
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    PED::SET_PED_INTO_VEHICLE(me(), v, -1);
    logLine((std::string("VINCO: spawn and get in: ") + what + " - put at the wheel").c_str());
}
void rememberSpawn(const Entity& e, std::string what, uint64_t key = 0) {
    if (!e.valid()) return;
    ::vhfault::step(what == "vehicle" ? "made-vehicle" : what == "object" ? "made-object" : "made-person");
    if (ENTITY::DOES_ENTITY_EXIST(e)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
        if (what == "vehicle") noKeyWatch(e);
        // Round 13: spawned peds and animals existed, moved and had the right model, but IS_ENTITY_VISIBLE said no
        // (log 21:55-21:57). SET_ENTITY_VISIBLE(entity, toggle) takes 3 cells; scripts pass 1 (x1276) or 0.
        if (!ENTITY::IS_ENTITY_VISIBLE(e)) {
            ENTITY::SET_ENTITY_VISIBLE(e, TRUE);
            logLine(("VINCO: spawn " + what + ": was invisible, SET_ENTITY_VISIBLE(TRUE) -> visible " +
                     (ENTITY::IS_ENTITY_VISIBLE(e) ? "yes" : "no")).c_str());
        }
    }
    logSpawnState(e, what, key, "right away");
    if (g_spawnChecks.size() < 16) g_spawnChecks.push_back({e, what, key, MISC::GET_GAME_TIMER() + 2000});
    // The list has an end. What is gone from the world leaves it first; only then the oldest, which stays in the world but can no longer
    // be deleted or saved in a set from here. (It was 64, and always the oldest: a set of more props lost the rest when it was saved.)
    if (g_spawned.size() >= kSpawnedMost) {
        const auto gone = std::find_if(g_spawned.begin(), g_spawned.end(), [](const SpawnedEntity& s) { return !ENTITY::DOES_ENTITY_EXIST(s.e); });
        if (gone == g_spawned.end()) logLine("VINCO: spawn: 256 things of yours stand in the world; the oldest is no longer on the menu's list (it stays where it is)");
        g_spawned.erase(gone == g_spawned.end() ? g_spawned.begin() : gone);
    }
    g_spawned.push_back({e, std::move(what)});
}
#include "set_down.inc"  // what the menu made for you comes down onto the ground

std::string mySpawnsText() {
    if (g_spawned.empty()) return "No spawned entities this session";
    int alive = 0;
    for (const auto& s : g_spawned) alive += ENTITY::DOES_ENTITY_EXIST(s.e) ? 1 : 0;
    std::string text = "Spawned: " + std::to_string(g_spawned.size()) + ", still existing: " + std::to_string(alive);
    logLine(("VINCO: " + text + " (" + readEntityPools() + ")").c_str());
    return text;
}

void deleteMySpawns() {
    int gone = 0, kept = 0;
    for (auto& s : g_spawned) {
        if (!ENTITY::DOES_ENTITY_EXIST(s.e)) { ++gone; continue; }
        const bool still = !removeEntity(s.e);
        (still ? kept : gone)++;
        char b[128];
        snprintf(b, sizeof(b), "VINCO: delete %s %016llX:%016llX -> %s", s.what.c_str(),
                 static_cast<unsigned long long>(s.e.a), static_cast<unsigned long long>(s.e.b), still ? "still exists" : "gone");
        logLine(b);
    }
    g_spawned.erase(std::remove_if(g_spawned.begin(), g_spawned.end(),
                                   [](const SpawnedEntity& s) { return !ENTITY::DOES_ENTITY_EXIST(s.e); }),
                    g_spawned.end());
    notify("Delete: " + std::to_string(gone) + " gone, " + std::to_string(kept) + " still there (see log)");
}

void spawnCopyOfMyVehicle() {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(v);
    if (!key) return notify("Vehicle model not readable");
    const Vector3 position = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.f));
    const float heading = ENTITY::GET_ENTITY_HEADING(me());
    Vehicle created{};
    const std::string before = readEntityPools();
    const BOOL ok = spawnVehicle(key, position, heading, &created);
    if (ok) rememberSpawn(created, "vehicle", key), vhdown::setDown(created, "vehicle", key, ENTITY::GET_ENTITY_COORDS(me(), FALSE));
    char b[96];
    snprintf(b, sizeof(b), "%016llX", static_cast<unsigned long long>(key));
    logLine(("VINCO: spawn copy " + std::string(b) + (ok ? " ok" : " failed") + "; before " + before + "; after " +
             readEntityPools()).c_str());
    notify(ok ? "Vehicle copy spawned" : "Spawn failed; see the VINCOHook log (VINCO/logs) (experimental path)");
}

// ---- My vehicles ------------------------------------------------------------------------------------------------
struct MyVehicle { uint64_t key = 0; std::string name, source, added; };
std::vector<MyVehicle> g_myVehicles;
Vehicle g_myVehLast{};
KeptFile g_myVehiclesFile;
void myVehiclesSave() {
    std::string text = "# VINCO My vehicles: spawn_key64\tname\tsource\tadded (UTC)\n";
    for (const auto& v : g_myVehicles) {
        char k[24];
        snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(v.key));
        text += std::string(k) + '\t' + v.name + '\t' + v.source + '\t' + v.added + '\n';
    }
    if (!g_myVehiclesFile.write(menuFile(L"VINCO_MyVehicles.tsv"), text)) logLine("VINCO: My vehicles: the list could not be written, the old file stays");
}
void myVehiclesRefreshRow();
void myVehiclesLoad() {
    g_myVehicles.clear();
    textcore::Lines lines = g_myVehiclesFile.read(menuFile(L"VINCO_MyVehicles.tsv"));
    if (g_myVehiclesFile.unread()) logLine("VINCO: My vehicles: another program holds VINCO_MyVehicles.tsv: it is read again before the list is changed");
    for (std::string_view line; lines.next(line);) {
        std::vector<std::string_view> c = textcore::cells(line);
        c.resize(4);
        uint64_t key = 0;
        if (textcore::hexNumber(c[0], key) && key) g_myVehicles.push_back({key, std::string(c[1]), std::string(c[2]), std::string(c[3])});
    }
    myVehiclesRefreshRow();
}
// A list that could not be read at the start is read now. Still held by another program: nothing may be added to an empty list, or the
// next write would take the player's own away.
bool myVehiclesThere(bool quiet) {
    if (g_myVehiclesFile.unread()) myVehiclesLoad();
    if (g_myVehiclesFile.unread() && !quiet) notify("My vehicles: another program holds the list. Close it and try again");
    return !g_myVehiclesFile.unread();
}
// Before something is done with the car in the row. The row was empty until now if the list had to be read again: then the player chooses first.
bool myVehiclesChosen() {
    if (!g_myVehiclesFile.unread()) return true;
    if (myVehiclesThere(false)) notify("My vehicles: the list is there again. Choose the vehicle first");
    return false;
}

void myVehiclesRefreshRow() {
    MenuRow* row = pageRow(DRIVING_P, "My vehicle");
    if (!row) return;
    std::vector<std::string> o;
    for (const auto& v : g_myVehicles) o.push_back(v.name);
    if (o.empty()) o.push_back("(list is empty)");
    row->oneOf.texts = std::move(o);
    g_myVehIndex = std::clamp(g_myVehIndex, 0, static_cast<int>(row->oneOf.texts.size()) - 1);
}
std::string vehicleModelName(uint64_t key) {
    if (g_catalogLogger) {
        const auto d = g_catalogLogger->Describe("vehicle", "spawn_key64", key);
        if (!d.name.empty()) return d.name;
    }
    char b[40];
    snprintf(b, sizeof(b), "Vehicle 0x%016llX", static_cast<unsigned long long>(key));
    return b;
}
void myVehiclesAddCurrent(const char* source, bool quiet) {
    const Vehicle v = myVehicle();
    if (!v.valid()) { if (!quiet) notify("Get into a vehicle first"); return; }
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(v);
    if (!key || !myVehiclesThere(quiet)) return;
    for (const auto& m : g_myVehicles)
        if (m.key == key) { if (!quiet) notify("My vehicles: " + m.name + " is already on the list"); return; }
    g_myVehicles.push_back({key, vehicleModelName(key), source, utcNow()});
    vhcarpics::link(v, vinco::carpics::listCar(key, g_myVehicles.back().added));
    myVehiclesSave();
    myVehiclesRefreshRow();
    g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1;
    logLine(("VINCO: My vehicles: added " + g_myVehicles.back().name + " (" + source + ")").c_str());
    // A police car on this list comes back as a plain car (model only) and the game does not know it (2026-12-19 test).
    if (!quiet && svc::trackerCount(v) > 0)
        return notify("My vehicles: " + g_myVehicles.back().name + " added - model only, it comes back as a plain car. To "
                      "keep this police car with siren and look: 'Make this police car mine' just below");
    notify("My vehicles: " + g_myVehicles.back().name + " added");
}
void myVehiclesSpawnSelected() {
    if (!myVehiclesChosen()) return;
    if (g_myVehicles.empty()) return notify("My vehicles: the list is empty");
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const MyVehicle& m = g_myVehicles[std::clamp(g_myVehIndex, 0, static_cast<int>(g_myVehicles.size()) - 1)];
    const Vector3 position = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.f));
    Vehicle created{};
    const BOOL ok = spawnVehicle(m.key, position, ENTITY::GET_ENTITY_HEADING(me()), &created);
    if (ok && created.valid()) {
        rememberSpawn(created, "vehicle", m.key);
        vhdown::setDown(created, "vehicle", m.key, ENTITY::GET_ENTITY_COORDS(me(), FALSE));  // before you are put at its wheel
        VEHICLE::SET_VEHICLE_IS_STOLEN(created, FALSE);
        VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(created, TRUE);
        seatIfAsked(created, m.name.c_str());
        // The list knows the model only: this one shows how it comes back, but takes no picture away that you have.
        if (const auto owner = vinco::carpics::listCar(m.key, m.added); !vhcarpics::there(owner)) vhcarpics::link(created, owner);
    }
    logLine(("VINCO: My vehicles: spawn " + m.name + (ok ? " ok" : " failed")).c_str());
    notify(ok ? "My vehicles: " + m.name + " spawned" : "My vehicles: spawn failed (see the VINCOHook log)");
}
void myVehiclesRemoveSelected() {
    if (!myVehiclesChosen()) return;
    if (g_myVehicles.empty()) return notify("My vehicles: the list is empty");
    const int i = std::clamp(g_myVehIndex, 0, static_cast<int>(g_myVehicles.size()) - 1);
    const std::string name = g_myVehicles[i].name;
    const auto owner = vinco::carpics::listCar(g_myVehicles[i].key, g_myVehicles[i].added);
    g_myVehicles.erase(g_myVehicles.begin() + i);
    vhcarpics::forgotten(owner);
    myVehiclesSave();
    myVehiclesRefreshRow();
    notify("My vehicles: " + name + " removed from the list");
}
// Every 0.5 s (slow tick): only compares the vehicle handle; one native call when it changed.
void myVehiclesTick() {
    if (!g_myVehAuto || !g_labsEnabled) return;
    const Vehicle v = myVehicle();
    if (v == g_myVehLast) return;
    g_myVehLast = v;
    if (v.valid() && !VEHICLE::IS_VEHICLE_STOLEN(v)) myVehiclesAddCurrent("auto-add (not stolen)", true);
}

#include "service_vehicles.inc"

// Garages (docs/GARAGE-RESEARCH.md). A parked car is an item of the inventory that sits in a slot of its garage. No native puts
// an item into a slot of our choice, so a copy is booked the way the game books its own goods. The booking module (game/ledger.h) does it:
// it waits for a quiet moment, compares the game's code, copies the saves once a session, and after a fault it books no more cars.
namespace vhgaragegame {
namespace ledger = vinco::ledger;
// An item in the game's memory, and its definition.
constexpr uint64_t kItemCount = 0x18, kItemId = 0x20, kItemParent = 0x30, kItemDef = 0x38, kItemSlot = 0x40, kDefHash = 0x08;

// May a car be booked now, and in which inventory? 0: no, `why` is the sentence for the player.
uint64_t openForCars(std::string* why) {
    if (!ledger::mayBook(ledger::Kind::garage, why)) return 0;
    const ledger::Access yours = ledger::open("Garage");
    *why = yours.text;
    return yours.ok ? yours.inv : 0;
}
// The guarded read of the whole menu. Windows is not asked first whether the memory is there: that takes 0.2 ms each time under a
// layer, and there are thousands of reads.
bool sehCopyBytes(uint64_t address, void* out, std::size_t bytes) { return vinco::image::copyOut(address, out, bytes); }

// Every item of the inventory. The list is a table of groups with 16 places each; a group and an item are read as one block.
std::vector<vhgarage::InvItem> items(uint64_t inventory) {
    constexpr uint64_t kList = 0x10, kGroupCount = 0x60, kGroups = 0x68;
    constexpr uint32_t kMostGroups = 4096;
    struct Group {
        uint8_t mark[16];  // below 0x80: this place is in use
        struct { uint64_t key[2], item; } place[16];
    };
    static_assert(sizeof(Group) == 400);
    std::vector<vhgarage::InvItem> all;
    uint64_t list = 0, groups = 0;
    uint32_t count = 0;
    if (!sehCopyBytes(inventory + kList, &list, sizeof list) || !vhwallet::plausiblePointer(list) ||
        !sehCopyBytes(list + kGroupCount, &count, sizeof count) || count > kMostGroups ||
        !sehCopyBytes(list + kGroups, &groups, sizeof groups) || !vhwallet::plausiblePointer(groups))
        return all;
    for (uint32_t g = 0; g < count; ++g) {
        Group group;
        if (!sehCopyBytes(groups + g * sizeof(Group), &group, sizeof group)) break;
        for (int i = 0; i < 16; ++i) {
            uint8_t block[kItemSlot + 4];
            if (group.mark[i] >= 0x80 || !vhwallet::plausiblePointer(group.place[i].item) ||
                !sehCopyBytes(group.place[i].item, block, sizeof block))
                continue;
            vhgarage::InvItem item;
            uint64_t definition = 0;
            item.ptr = group.place[i].item;
            memcpy(&item.parent, block + kItemParent, sizeof item.parent);
            memcpy(&item.slot, block + kItemSlot, sizeof item.slot);
            memcpy(&definition, block + kItemDef, sizeof definition);
            if (!vhwallet::plausiblePointer(definition) || !sehCopyBytes(definition + kDefHash, &item.hash, sizeof item.hash)) item.hash = 0;
            all.push_back(item);
        }
    }
    return all;
}

// Your inventory, for the bank. "" = go on. The game's code is compared by the booking itself.
std::string ready(const char* who, uint64_t& base, uint64_t& inventory, bool) {
    const ledger::Access yours = ledger::open(who);
    base = yours.base, inventory = yours.inv;
    return yours.text;
}

// The layer's data folders, where <title>\saves lies: layers.h knows them. Only folders that exist.
std::vector<std::filesystem::path> saveDataRoots() { return vhlayers::saveRoots(); }
// The saves are copied into VINCO's own folder (save-copies), once a session. Empty = done; where: the name of the copy.
std::string backUpSaves(std::string* where, const wchar_t* what) { return ledger::copySaves(where, what); }

vhgarage::Copy g_copy;  // the copy of a car that is under way
bool g_copyFault = false;  // one ended in a fault of the game's code: bookings for the garage are off for this session

// Name of a saved car: its item is vehiclespec_<code>_base_spec_item, the code stands in the name list ("SFB 1000 (sfb1000)").
// Built once, at the first use.
const std::map<uint32_t, std::string>& carNames() {
    static std::map<uint32_t, std::string> names;
    if (names.empty() && g_catalogLogger)
        for (const auto& [key, name] : g_catalogLogger->DictionaryEntries("vehicle", "spawn_key64")) {
            const auto open = name.rfind(" ("), close = name.rfind(')');
            if (open == std::string::npos || close == std::string::npos || close < open + 2) continue;
            names[vhgarage::joaat("vehiclespec_" + lowerCopy(name.substr(open + 2, close - open - 2)) + "_base_spec_item")] =
                name.substr(0, open);
        }
    return names;
}
std::string carName(uint32_t hash) {
    const auto it = carNames().find(hash);
    if (it != carNames().end()) return it->second;
    char b[24];
    snprintf(b, sizeof(b), "Car %08X", hash);
    return b;
}

// The two selection rows. Index 0 is Automatic; the rest is kept by identity (property, spot, car), because the item
// addresses change when a save is loaded.
struct PickedCar { uint32_t property = 0, containerSlot = 0, hash = 0; int spot = -1; };
struct PickedGarage { uint32_t property = 0, containerSlot = 0; };
std::vector<PickedCar> g_pickCars;
std::vector<PickedGarage> g_pickGarages;
bool g_pickDirty = true;
bool g_tenPending = true;  // the garages are to be looked at (start, load, a new garage)

// Menu redesign: what the last read found, for the spot grid on VEHICLE > Garage (no extra reads).
struct GarageCard { int number = 0, spots = 0; bool real = false; std::vector<std::pair<std::string, int>> cars; std::vector<std::pair<vinco::carpics::Owner, uint64_t>> whose; };  // whose: for its picture, and the model
std::vector<GarageCard> g_garageCards;
std::string g_garageCardsNote = "not read yet";
void refreshPick() {
    MenuRow* carRow = pageRow(DRIVING_P, "Garage: car");
    MenuRow* garageRow = pageRow(DRIVING_P, "Garage: garage");
    if (!carRow || !garageRow) return;
    PickedCar car;
    PickedGarage garage;
    if (g_garageCarIndex > 0 && static_cast<std::size_t>(g_garageCarIndex) <= g_pickCars.size()) car = g_pickCars[g_garageCarIndex - 1];
    if (g_garageIndex > 0 && static_cast<std::size_t>(g_garageIndex) <= g_pickGarages.size()) garage = g_pickGarages[g_garageIndex - 1];
    g_pickCars.clear();
    g_pickGarages.clear();
    g_garageCarIndex = g_garageIndex = 0;
    std::vector<std::string> cars{"Automatic"}, garages{"Automatic"};
    uint64_t base = 0, inventory = 0;
    g_garageCards.clear();
    g_garageCardsNote = localInventory("Garage", base, inventory);
    if (g_garageCardsNote.empty()) {
        int number = 0;
        std::vector<vinco::carpics::Owner> there;
        for (const auto& g : vhgarage::listGarages(items(inventory))) {
            ++number;
            GarageCard gc{number, g.spots, g.real, {}, {}};
            for (const auto& c : g.cars) gc.cars.push_back({carName(c.hash), c.spot}), gc.whose.push_back({vhcarpics::garageOwner(c.ptr, c.hash), vhcarpics::garageModel(c.hash)}), there.push_back(gc.whose.back().first);
            g_garageCards.push_back(std::move(gc));
            if (g_garageTen && g.real && g.spots < 10) g_tenPending = true;  // bought since the last load
            const std::string no = std::to_string(number);
            std::string text = no + ": " + std::to_string(g.cars.size()) + "/" + std::to_string(g.spots) +
                               (g.real ? "" : " safehouse") + (g.cars.empty() ? " empty" : " " + carName(g.cars[0].hash));
            if (g.cars.size() > 1) text += " +" + std::to_string(g.cars.size() - 1);
            g_pickGarages.push_back({g.property, g.containerSlot});
            garages.push_back(text);
            if (g.property == garage.property && g.containerSlot == garage.containerSlot && garage.property)
                g_garageIndex = static_cast<int>(g_pickGarages.size());
            for (const auto& c : g.cars) {
                g_pickCars.push_back({g.property, g.containerSlot, c.hash, c.spot});
                cars.push_back(carName(c.hash) + " (garage " + no + ")");
                if (g.property == car.property && g.containerSlot == car.containerSlot && c.hash == car.hash && c.spot == car.spot)
                    g_garageCarIndex = static_cast<int>(g_pickCars.size());
            }
        }
        vhcarpics::garagesRead(there);
    }
    carRow->oneOf.texts = std::move(cars);
    garageRow->oneOf.texts = std::move(garages);
}

// The chosen car and garage as items of this moment; 0 = Automatic. False: chosen, but gone.
bool chosenItems(const std::vector<vhgarage::InvItem>& all, uint64_t& car, uint64_t& garage) {
    car = garage = 0;
    const bool wantCar = g_garageCarIndex > 0 && static_cast<std::size_t>(g_garageCarIndex) <= g_pickCars.size();
    const bool wantGarage = g_garageIndex > 0 && static_cast<std::size_t>(g_garageIndex) <= g_pickGarages.size();
    for (const auto& g : vhgarage::listGarages(all)) {
        if (wantGarage) {
            const PickedGarage& p = g_pickGarages[g_garageIndex - 1];
            if (g.property == p.property && g.containerSlot == p.containerSlot) garage = g.ptr;
        }
        if (wantCar) {
            const PickedCar& p = g_pickCars[g_garageCarIndex - 1];
            for (const auto& c : g.cars)
                if (g.property == p.property && g.containerSlot == p.containerSlot && c.hash == p.hash && c.spot == p.spot) car = c.ptr;
        }
    }
    return (!wantCar || car) && (!wantGarage || garage);
}

// ---- All garages: 10 spots ----------------------------------------------------------------------------------------------
// The item database (pointer at image+0x0ABB75A0) has a sorted table at +0x58 (pointer, u16 count): 0x68 bytes an entry, the
// item hash at +0x00 and its info at +0x08, which is what an item's definition pointer points to (the hash again at +0x08
// of the info). The info starts with a pointer to a record whose +0x18 / +0x20 are the slots the item offers (12 bytes
// each, sorted by hash). garage_01 offers slotid_vehicle_0, garage_10 offers 0..9, and every saved car fits into 0..19.
constexpr uint64_t kRvaItemDatabase = 0x0ABB75A0, kDbTable = 0x58, kDbEntry = 0x68, kDbInfo = 0x08;

uint64_t itemInfo(uint64_t base, uint32_t hash) {
    uint64_t db = 0, table = 0;
    uint32_t count = 0;
    if (!sehCopyBytes(base + kRvaItemDatabase, &db, 8) || !vhwallet::plausiblePointer(db) ||
        !sehCopyBytes(db + kDbTable, &table, 8) || !vhwallet::plausiblePointer(table) || !sehCopyBytes(db + kDbTable + 8, &count, 4))
        return 0;
    uint32_t low = 0, high = count & 0xFFFF;
    while (low < high) {
        const uint32_t mid = (low + high) / 2;
        uint32_t key = 0, again = 0;
        const uint64_t entry = table + static_cast<uint64_t>(mid) * kDbEntry;
        if (!sehCopyBytes(entry, &key, 4)) return 0;
        if (key == hash) return sehCopyBytes(entry + kDbInfo + 8, &again, 4) && again == hash ? entry + kDbInfo : 0;
        if (key < hash) low = mid + 1;
        else high = mid;
    }
    return 0;
}

// How many of slotid_vehicle_0.. in a row the item offers.
int offeredSpots(uint64_t info) {
    uint64_t record = 0, list = 0;
    uint32_t count = 0, slots[64 * 3];
    if (!info || !sehCopyBytes(info, &record, 8) || !vhwallet::plausiblePointer(record) || !sehCopyBytes(record + 0x18, &list, 8) ||
        !vhwallet::plausiblePointer(list) || !sehCopyBytes(record + 0x20, &count, 4))
        return 0;
    count &= 0xFFFF;
    if (!count || count > 64 || !sehCopyBytes(list, slots, count * 12)) return 0;
    int n = 0;
    for (bool found = true; found; n += found) {
        found = false;
        for (uint32_t i = 0; i < count; ++i) found = found || slots[i * 3] == vhgarage::spotSlot(n);
    }
    return n;
}

// The property table (image+0x07BD5BE8: pointer, u16 count; 0x90 bytes each: +0x08 property, +0x58 places {pointer, u16
// count, u16 capacity}). A garage gets a longer copy of its place list in memory of our own, which stays for the life of the
// process; the game's own list is not touched. The longer one is in use only while the player is far from that garage.
constexpr uint64_t kRvaEstateTable = 0x07BD5BE8, kEstateSize = 0x90, kEstateKey = 0x08, kEstateLots = 0x58;
constexpr float kLotsOff = 250.f, kLotsOn = 300.f;
using vhgarage::LotsPatch;
std::vector<LotsPatch> g_lotsPatches;
// The lists themselves: menu/garage_lots.h (tests/garagelotstest.cpp). Here only what reaches into the game's memory.
const vhgarage::LotsMemory kLotsMemory{
    sehCopyBytes, writeGameBytes,
    [](std::size_t bytes) { return VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }};  // never freed: scripts may hold it
void useLots(LotsPatch& p, bool longer) { vhgarage::useLots(kLotsMemory, p, longer); }
// Also when the menu goes (shutdownMenuPlugin): guarded reads and writes only, no call of the game.
void restoreLots() { vhgarage::restoreLots(kLotsMemory, g_lotsPatches); }

void syncLots() {
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    for (LotsPatch& p : g_lotsPatches) {
        const float away = std::hypot(at.x - p.x, at.y - p.y);
        if (away < kLotsOff) useLots(p, false);
        else if (away > kLotsOn) useLots(p, true);
    }
}

// Prepares the longer lists; syncLots puts them in place. Counts the spots before and after.
void prepareLots(uint64_t base, const std::vector<vhgarage::GarageView>& garages, int& before, int& after) {
    uint64_t table = 0;
    uint32_t count = 0;
    if (!sehCopyBytes(base + kRvaEstateTable, &table, 8) || !sehCopyBytes(base + kRvaEstateTable + 8, &count, 4) ||
        !vhwallet::plausiblePointer(table) || !(count & 0xFFFF) || (count & 0xFFFF) > 512)
        return logLine("VINCO: garages: the game's property table is not readable - the count stays");
    count &= 0xFFFF;
    std::vector<uint64_t> seen;  // a property can have two garages but has one place list
    for (const auto& g : garages)
        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t header = table + i * kEstateSize + kEstateLots;
            uint32_t key = 0;
            if (!sehCopyBytes(table + i * kEstateSize + kEstateKey, &key, 4)) break;
            if (key != g.property || !g.property || std::find(seen.begin(), seen.end(), header) != seen.end()) continue;
            int had = 0, has = 0;
            if (!vhgarage::prepareLots(kLotsMemory, header, g.real ? g.spots : 0, g_lotsPatches, &had, &has)) continue;
            seen.push_back(header);
            before += had;
            after += has;
        }
}

// Every garage you drive into gets the garage_10 definition: one pointer of the garage item, the cars under it stay. The
// game writes the item's hash into the save from that definition. quiet = after a load, only the log.
// False = the garages are not there yet, so it is worth another try.
bool makeTen(bool quiet) {
    const auto say = [quiet](const std::string& text) {
        if (quiet) logLine(("VINCO: after the load: " + text).c_str());
        else notify(text);
    };
    uint64_t base = 0, inventory = 0;
    std::string why = localInventory("Garage", base, inventory);
    if (!why.empty()) {
        if (!quiet) notify(why);
        return false;
    }
    restoreLots();
    auto garages = vhgarage::listGarages(items(inventory));
    if (garages.empty()) {
        if (!quiet) notify("Garages: none found (load a save first)");
        return false;
    }
    const uint64_t ten = itemInfo(base, vhgarage::garageHash(10));
    int small = 0, changed = 0, refused = 0;
    for (const auto& g : garages) small += g.real && g.spots < 10;
    std::string backup;
    if (small && offeredSpots(ten) != 10) why = "the game's 10-spot garage was not found";
    else if (small) why = backUpSaves(&backup, L"garage");
    // The save protection asks first: nothing is changed now, and the garages are looked at again when the answer is there (tickTen).
    const bool asked = small && !why.empty() && vhsaves::sayNow() == vhsave::Guard::ASKS;
    if (!why.empty()) say("Garages: " + why + " - no garage changed");
    char b[240];
    if (small && why.empty()) ::vhfault::step("garage");
    for (auto& g : garages) {
        if (!why.empty() || !g.real || g.spots >= 10) continue;
        uint64_t now = 0, check = 0;
        const uint64_t own = itemInfo(base, vhgarage::garageHash(g.spots));
        // The item must point exactly where the database says: then the layout is the one this was made for.
        const bool ok = own && offeredSpots(own) == g.spots && sehCopyBytes(g.ptr + kItemDef, &now, 8) && now == own &&
                        writeGameBytes(g.ptr + kItemDef, &ten, 8) && sehCopyBytes(g.ptr + kItemDef, &check, 8) && check == ten;
        snprintf(b, sizeof(b), "VINCO: garages: property %08X garage_%02d -> garage_10: %s (%zu cars)", g.property, g.spots,
                 ok ? "ok" : "NOT CHANGED", g.cars.size());
        logLine(b);
        ++(ok ? changed : refused);
        if (ok) g.spots = 10;
    }
    int before = 0, after = 0, big = 0;
    prepareLots(base, garages, before, after);
    syncLots();
    for (const auto& g : garages) big += g.real && g.spots >= 10;
    g_pickDirty = true;
    std::string text = "Garages: " + std::to_string(big) + " with 10 spots (" + std::to_string(changed) + " changed now";
    if (refused) text += ", " + std::to_string(refused) + " NOT changed, see log";
    text += "), the game counts " + std::to_string(after) + " spots instead of " + std::to_string(before);
    if (!backup.empty()) text += "; save backup " + backup;
    say(text);
    return !asked;
}

// Another save has other garages: after each loading screen, and once after the start, they are looked at again. Nothing is
// read while there is nothing to do; a try costs about 15 ms and there are at most 12 of them, 5 s apart.
// Crash fix (2026-12-18): loading a save while a longer place list was in place crashed the game three times (crashes.log
// 2026-12-17 02:08 and 02:12, 2026-12-18 23:36: the same breakpoint at image+0x3BF4 as the world unloads). The longer list
// lives in our own memory, and the load most likely hands it to the game's allocator to free. A load starts from the
// pause menu, so the game's own lists are put back as soon as the game stands still (the frame count does not move: the
// pause menu), a loading screen shows or the screen is faded out, every tick, before anything else. They come back by
// distance 15 s after the game runs again: in the crash log the load began a second after the pause menu closed.
bool g_lotsHeldBack = false;
ULONGLONG g_lotsRestUntil = 0;
bool lotsMustRest() {
    static int lastFrame = -1, stillTicks = 0;
    const int frame = MISC::GET_FRAME_COUNT();
    stillTicks = frame == lastFrame ? stillTicks + 1 : 0;  // two ticks on one frame: the pause menu (one can be a double call)
    lastFrame = frame;
    return stillTicks >= 2 || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT();
}
void guardLotsForLoads() {
    if (g_lotsPatches.empty()) return void(g_lotsHeldBack = false);
    const ULONGLONG now = GetTickCount64();
    if (lotsMustRest()) g_lotsRestUntil = now + 15000;
    if (now >= g_lotsRestUntil) {
        if (g_lotsHeldBack) logLine("VINCO: garages: the game runs again - the longer spot lists come back by distance");
        g_lotsHeldBack = false;
        return;
    }
    VH_PERF("garage.guardLists");
    const bool any = vhgarage::holdLotsBack(kLotsMemory, g_lotsPatches);
    if (any && !g_lotsHeldBack)
        logLine("VINCO: garages: pause menu, loading screen or fade - the game's own spot lists are back while it lasts");
    g_lotsHeldBack = true;
}

void tickTen() {
    static ULONGLONG next = 0;
    static int tries = 0;
    // A load is noticed even while the guard holds the lists back (log 2026-12-18: two loads, no re-apply after them).
    // After a load the player is a new entity; the loading screen may be gone before the menu ticks again.
    static Ped lastMe;
    const Ped nowMe = me();
    const bool newPlayer = nowMe.valid() && lastMe.valid() && !(nowMe == lastMe);
    if (nowMe.valid()) lastMe = nowMe;
    if (g_garageTen && (newPlayer || DLC::GET_IS_LOADING_SCREEN_ACTIVE())) {
        g_tenPending = true;
        tries = 0;
        next = GetTickCount64() + 5000;  // and some time for the inventory after the screen
        return;
    }
    if (g_lotsHeldBack) return;  // guardLotsForLoads (tickHeld) has the game's own lists in place
    if (!g_garageTen || GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    if (!g_labsEnabled) {  // locked again: the game's own lists are back, and the rest waits
        if (!g_lotsPatches.empty()) restoreLots();
        g_tenPending = true;
        return;
    }
    if (DLC::GET_IS_LOADING_SCREEN_ACTIVE()) {
        g_tenPending = true;
        tries = 0;
        next += 4000;  // and some time for the inventory after the screen
        return;
    }
    if (g_tenPending && !g_copy.stage) {
        if (tries && vhsaves::sayNow() == vhsave::Guard::ASKS) return void(next += 1000);  // the question is open: no try is used up, and it is not asked again
        bool made = false;
        VH_PERF_CALL("garage.makeTen", made = makeTen(true));
        g_tenPending = !made && ++tries < 12;
        next += 4000;
        return;
    }
    VH_PERF_CALL("garage.syncLots", syncLots());
}

void logItems(const std::vector<vhgarage::InvItem>& all) {
    int number = 0, cars = 0, spots = 0, safehouse = 0, owned = 0;
    char b[240];
    for (const auto& g : vhgarage::listGarages(all)) {
        snprintf(b, sizeof(b), "VINCO: garage %d: garage_%02d item %016llX, property %08X%s", ++number, g.spots,
                 static_cast<unsigned long long>(g.ptr), g.property, g.real ? "" : " (safehouse parking)");
        logLine(b);
        spots += g.spots;
        if (!g.real) safehouse += g.spots;
        for (const auto& c : g.cars) {
            ++cars;
            snprintf(b, sizeof(b), "VINCO: garage %d:   spot %d%s %s %08X (%d parts)", number, c.spot,
                     c.spot >= g.spots ? " (BEYOND THE LIMIT)" : "", carName(c.hash).c_str(), c.hash, c.parts);
            logLine(b);
        }
    }
    // Every saved car, also those that stand in no garage: the game's "14/13 vehicles stored" is compared with these sums.
    for (const auto& i : all) {
        if (!carNames().count(i.hash)) continue;
        ++owned;
        const vhgarage::InvItem* parent = vhgarage::byPtr(all, i.parent);
        if (parent && vhgarage::garageSpots(parent->hash)) continue;
        snprintf(b, sizeof(b), "VINCO: garage: not in a garage: %s %08X, slot %08X under %08X", carName(i.hash).c_str(), i.hash,
                 i.slot, parent ? parent->hash : 0);
        logLine(b);
    }
    snprintf(b, sizeof(b), "Garages: %d cars in %d spots, %d of them safehouse parking (%d without); %d saved cars in all",
             cars, spots, safehouse, spots - safehouse, owned);
    notify(b);
}
}  // namespace vhgaragegame

void garageList() {
    uint64_t base = 0, inventory = 0;
    const std::string why = localInventory("Garage", base, inventory);  // read only: no code checks needed
    if (!why.empty()) return notify(why);
    vhgaragegame::logItems(vhgaragegame::items(inventory));
}

namespace vhgaragegame {
bool itemId(uint64_t item, vinco::Guid& id) { return sehCopyBytes(item + kItemId, &id, sizeof id) && !id.none(); }

// The next step of the running copy: is the car in its spot, then the parts the game has not put in itself, and its colours.
void stepCopy() {
    const ULONGLONG start = GetTickCount64();
    if (!g_copy.due(start)) return;
    const auto end = [](const std::string& text) {
        g_copy = {};
        g_pickDirty = true;
        notify(text);
    };
    const char* const kGone = "Garage: inventory gone before the parts were copied - check the garage";
    // Half a car must not get into a save: the parts wait while the game saves or loads and while something else is booked.
    std::string why;
    if (g_copy.stage == vhgarage::Copy::completing && !ledger::mayBook(ledger::Kind::garage, &why)) {
        if (!g_copy.late(start)) return;
        logLine(("VINCO: garage copy: stopped. " + why).c_str());
        return end("Garage: the parts were not copied - check the garage");
    }
    const vhgarage::Plan& plan = g_copy.plan;
    const ledger::Access yours = ledger::open("Garage");
    if (!yours.ok) {
        logLine(("VINCO: garage copy: stopped. " + yours.text).c_str());
        return end(kGone);
    }
    const auto all = items(yours.inv);
    const std::string name = carName(plan.sourceHash), spot = std::to_string(plan.extraSpot + 1);
    char b[240];
    if (g_copy.stage == vhgarage::Copy::looking) {
        const ULONGLONG now = GetTickCount64();
        if (g_copy.look(all, now - start, now) != vhgarage::Copy::Seen::never) return;
        logLine(("VINCO: garage copy: no car in spot " + spot + ". What is new elsewhere:").c_str());
        for (const auto& i : g_copy.strange(all)) {
            const vhgarage::InvItem* parent = vhgarage::byPtr(all, i.parent);
            snprintf(b, sizeof(b), "VINCO: garage copy:   %08X in slot %08X under %08X", i.hash, i.slot, parent ? parent->hash : 0);
            logLine(b);
        }
        return end("Garage: the game did not keep the car in spot " + spot + " - no car there");
    }

    const vhgarage::InvItem *source = g_copy.source(all), *made = g_copy.made(all);
    if (!source || !made) {
        logLine(source ? "VINCO: garage copy: stopped, the new car is gone" : "VINCO: garage copy: stopped, the car it is made from is gone");
        return end(kGone);
    }
    vinco::Guid id;
    itemId(made->ptr, id);  // without an id every part is refused
    int refused = 0;
    for (const vhgarage::CarPart& part : g_copy.missing(all)) {
        const ledger::Result r = ledger::bookInto(yours.inv, yours.query, part.hash, 1, id, part.slot, ledger::kReasonIn, ledger::Kind::garage);
        if (r.ok()) continue;
        ++refused;
        snprintf(b, sizeof(b), "VINCO: garage copy: part %08X for slot %08X not added: %s", part.hash, part.slot, r.text.c_str());
        logLine(b);
        if (r.what == ledger::Booked::fault) return g_copyFault = true, ::vhfault::guard(::vhfault::Guard::garage), end(ledger::stopped("Garage"));
    }
    // Without a property the car would belong to no garage: then it keeps the record the game gave it.
    vhgarage::CarRecord record{};
    bool recordDone = plan.property && sehCopyBytes(source->ptr + vhgarage::kCarRecordAt, record.data(), record.size());
    if (recordDone) {
        record = vhgarage::parkedCopy(record, static_cast<uint32_t>(time(nullptr)) | 1u, plan.property);
        recordDone = writeGameBytes(made->ptr + vhgarage::kCarRecordAt, record.data(), record.size());
    }
    const std::string parts = std::to_string(plan.parts.size() - static_cast<std::size_t>(refused));
    logLine(("VINCO: garage copy: " + name + " in spot " + spot + ", " + parts + " of " + std::to_string(plan.parts.size()) + " parts, record " +
             (recordDone ? "copied" : "NOT copied")).c_str());
    end("Garage: " + name + " is in the garage (" + parts + " parts" +
        (!recordDone ? ", car record NOT copied" : refused ? ", " + std::to_string(refused) + " refused" : "") +
        "). Save, reload and look in the garage; report what you see");
}

// A car into a free spot of a garage, 0: the first one there is. The answer is a sentence for the player. SENT: the game took it, stepCopy goes on.
std::string garageCopySend(const std::vector<vhgarage::InvItem>& all, uint64_t inventory, uint64_t car, uint64_t garage, bool* sent) {
    const vhgarage::Plan plan = vhgarage::planFreeSpot(all, car, garage);
    if (!plan.ok) return "Garage: " + plan.why + " - nothing changed";
    vinco::Guid id;
    if (!itemId(plan.garage, id)) return "Garage: garage item not readable - nothing changed";
    std::string saved;
    if (const std::string why = backUpSaves(&saved, L"garage"); !why.empty()) return "Garage: " + why;

    ::vhfault::step("garage");
    const ledger::Result r = ledger::bookInto(inventory, 0, plan.sourceHash, 1, id, vhgarage::spotSlot(plan.extraSpot), ledger::kReasonIn, ledger::Kind::garage);
    const std::string name = carName(plan.sourceHash), spot = std::to_string(plan.extraSpot + 1), size = std::to_string(plan.spots);
    char b[400];
    snprintf(b, sizeof(b), "VINCO: garage copy: %s %08X to spot %s of garage_%02d, property %08X, %zu parts: %s, saves copied to %s", name.c_str(),
             plan.sourceHash, spot.c_str(), plan.spots, plan.property, plan.parts.size(), r.ok() ? "taken" : r.text.c_str(), saved.c_str());
    logLine(b);
    if (r.what == ledger::Booked::refused || r.what == ledger::Booked::noTransaction) return "Garage: the game refused the car (see log)";
    if (r.what == ledger::Booked::fault) g_copyFault = true, ::vhfault::guard(::vhfault::Guard::garage);
    if (!r.ok()) return "Garage: " + r.text;
    g_copy.begin(plan, all, GetTickCount64());
    *sent = true;
    return "Garage: " + name + " sent to spot " + spot + " of a " + size + "-car garage - checking whether the game keeps it (save backup: " + saved + ")";
}
}  // namespace vhgaragegame

// Row: the chosen car, or the first one there is, into a free spot.
void garageCopyToFreeSpot() {
    using namespace vhgaragegame;
    if (g_copy.stage) return notify("Garage: the last step is still running");
    std::string why;
    const uint64_t inventory = openForCars(&why);
    if (!inventory) return notify(why);
    uint64_t car = 0, garage = 0;
    const auto all = items(inventory);
    if (!chosenItems(all, car, garage)) {
        g_pickDirty = true;
        return notify("Garage: the chosen car or garage is not there any more - choose again");
    }
    bool sent = false;
    notify(garageCopySend(all, inventory, car, garage, &sent));
}

// Every tick. The two rows are read when their page opens and after a change, not every frame: that takes 15 ms.
void tickGarageExperiment() {
    using namespace vhgaragegame;
    VH_PERF_CALL("garage.tickTen", tickTen());
    static bool shownBefore = false;
    const bool shown = g_open && rdShowsRowsOf(currentPage(), DRIVING_P);
    if (shown && !shownBefore) g_pickDirty = true;
    shownBefore = shown;
    if (shown && g_pickDirty && !g_copy.stage) {
        g_pickDirty = false;
        VH_PERF_CALL("garage.refreshPick", refreshPick());
    }
    stepCopy();
}

// Row: takes the chosen car out, but only while its double stands elsewhere.
void garageRemoveChosen() {
    using namespace vhgaragegame;
    if (g_copy.stage) return notify("Garage: the last step is still running");
    if (g_garageCarIndex <= 0) return notify("Garage: choose the car in the row 'Garage: car' first");
    std::string why, saved;
    const uint64_t inventory = openForCars(&why);
    if (!inventory) return notify(why);
    uint64_t car = 0, garage = 0;
    const auto all = items(inventory);
    chosenItems(all, car, garage);
    g_pickDirty = true;
    if (!car) return notify("Garage: the chosen car or garage is not there any more - choose again");
    const std::vector<uint64_t> away = vhgarage::planRemoveCopy(all, car, why);
    if (away.empty()) return notify("Garage: " + why + " - nothing changed");

    // Everything is read before the first one goes.
    std::map<uint64_t, ledger::Out> goods;
    for (const uint64_t item : away) {
        ledger::Out& o = goods[item];
        const vhgarage::InvItem* known = vhgarage::byPtr(all, item);
        o.goods = known ? known->hash : 0;
        if (!o.goods || !itemId(item, o.guid) || !sehCopyBytes(item + kItemCount, &o.amount, sizeof o.amount) || o.amount < 1)
            return notify("Garage: garage item not readable - nothing changed");
    }
    const std::string name = carName(goods[car].goods);
    why = backUpSaves(&saved, L"garage");
    if (!why.empty()) return notify("Garage: " + why);

    ledger::Result last;
    const std::size_t gone = vhgarage::takeInOrder(away, [&](uint64_t item) {
        last = ledger::bookOut(inventory, 0, {goods[item]}, ledger::kReasonOut, ledger::Kind::garage);
        return last.ok();
    });
    char b[400];
    snprintf(b, sizeof(b), "VINCO: garage copy: %s taken out: %zu of %zu items, the last one: %s, saves copied to %s", name.c_str(), gone, away.size(),
             last.ok() ? "taken" : last.text.c_str(), saved.c_str());
    logLine(b);
    if (gone == away.size()) return notify("Garage: the copy of " + name + " is gone (save backup: " + saved + ")");
    if (!gone && last.what != ledger::Booked::fault) return notify("Garage: the game refused to take the car out - nothing changed");
    notify("Garage: the copy could not be taken out completely. Do not save; load your last save");
}

void garageTenChanged(bool on) {
    const auto path = menuFile(L"VINCO_Garage.ini");  // kept at once, like the colours
    if (!path.empty()) filecore::writeSoon(path, on ? "ten=1\n" : "ten=0\n");
    if (on) vhgaragegame::g_tenPending = !vhgaragegame::makeTen(false);
    else {
        vhgaragegame::restoreLots();
        notify("Garages: the game's own count of spots is back; changed garages keep their 10 spots");
    }
}

void loadGarageTenAtStart() {
    std::ifstream in(menuFile(L"VINCO_Garage.ini"));
    std::string line;
    if (in && std::getline(in, line)) g_garageTen = line.rfind("ten=1", 0) == 0;
}

uint32_t spawnVehicleSoon(uint64_t model, const Vector3& at, float heading);  // platform_pages.inc
uint32_t spawnObjectSoon(uint64_t model, const Vector3& at);
struct LibraryPedSpawn {
    uint32_t ticket;
    uint64_t key;
    const char* kind;  // ped, animal, vehicle, object
    std::string hash;
    ULONGLONG since;
    bool getIn = false;
    Vector3 you{};  // where you stood when you asked: from there the ground is followed to it
};
std::vector<LibraryPedSpawn> g_libraryPeds;
bool libraryPedsFull() {  // asked before the request: a request without a place here would leave somebody nobody looks after
    if (g_libraryPeds.size() < 8) return false;
    notify("Spawn: eight are still on their way, wait a moment");
    return true;
}
// What was asked for from a library is there, failed, or did not come within 20 s (the model never loaded).
// VINCOHook ends each ticket itself after 20 s (hook/tasks.h, kGiveUpAfter). Let go here at the same moment, a ticket the hook answers one
// tick later left somebody in the world whom nobody took away: so the hook's answer is waited for, and the limit here is the longer one.
constexpr ULONGLONG kLibraryTicketWaits = 30000;  // ms; only ends the wait for a hook that does not answer at all
constexpr ULONGLONG kLibraryNeverLoaded = 19500;  // ms; a "failed" after so long is the hook's own limit: the model never loaded
void tickPendingLibrarySpawns() {
    for (size_t i = 0; i < g_libraryPeds.size();) {
        LibraryPedSpawn& s = g_libraryPeds[i];
        Entity created{};
        const int state = spawnPersonState(s.ticket, &created);
        const ULONGLONG waited = GetTickCount64() - s.since;
        if (state == 1 && waited <= kLibraryTicketWaits) { ++i; continue; }
        const bool late = waited >= kLibraryNeverLoaded;
        const bool ok = state == 2 && created.valid();
        if (ok) rememberSpawn(created, s.kind, s.key);
        if (ok) vhdown::setDown(created, s.kind, s.key, s.you);  // before you are put at its wheel
        if (ok && s.getIn) g_seatInSpawn = true, seatIfAsked(created, s.hash.c_str()), g_seatInSpawn = false;
        char b[200];
        snprintf(b, sizeof(b), "VINCO: spawn %s %s %s (%llu ms, the menu did not wait)", s.kind, s.hash.c_str(),
                 ok ? "done" : late ? "not there after 20 s (the game did not load the model)" : "failed (details from VINCOHook above)",
                 GetTickCount64() - s.since);
        logLine(b);
        const std::string kind = s.kind;
        // 2026-12-16 log, props: three of three that failed were building and map parts (ma_..., fh_...)
        notify(ok ? (kind == "animal" ? "Animal spawned" : kind == "ped" ? "Person spawned" : kind == "vehicle" ? "Vehicle spawned" : "Thing spawned")
               : late ? "Spawn failed: the game did not load this model"
               : kind == "object" ? "Spawn failed: the game did not load this model as a prop (fixed map and building parts cannot be spawned)"
                                  : "Spawn failed: see the VINCOHook log (VINCO/logs)");
        sig(vhsignals::kEntities, std::string(ok ? "spawn done " : "spawn failed ") + kind + " " + s.hash);
        g_libraryPeds.erase(g_libraryPeds.begin() + static_cast<long long>(i));
    }
}

// ---- Saved people (2026-12-20) ----
// VINCO_People.txt beside the menu: "name|0xMODEL" per line, at most 200. Read once, written whole (atomic).
struct SavedPerson { std::string name; uint64_t model; };
std::vector<SavedPerson> g_savedPeople;
KeptFile g_savedPeopleFile;
bool g_peopleRowBehind = false;  // the row was filled while another program held the file
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // platform_pages.inc
std::string cleanTypedName(std::string s);                                         // platform_pages.inc
bool readSavedPeople() {  // false: another program holds the file, so nobody knows who is in it
    return g_savedPeopleFile.readNamed(menuFile(L"VINCO_People.txt"), [](std::string_view line) {
        const size_t bar = line.rfind('|');
        if (bar == std::string_view::npos || bar == 0) return;
        if (g_savedPeople.size() >= 200) return g_savedPeopleFile.leftOut();  // more than the list takes: the file is not written short
        const uint64_t key = std::strtoull(std::string(line.substr(bar + 1)).c_str(), nullptr, 16);
        if (key) g_savedPeople.push_back({textcore::nameAtStart(line.substr(0, bar)), key});
    });
}
const char* const kPeopleHeld = "Saved people: VINCO_People.txt is in use by another program, so nothing is changed";
const char* const kPeopleCut = "Saved people: VINCO_People.txt holds more than 200 people, so nothing is changed. Take lines out of the file first";
const char* peopleNotWritten() { return g_savedPeopleFile.cut() ? kPeopleCut : "Saved people: writing failed"; }
bool writeSavedPeople() {
    std::string text = "# VINCO saved people: name|0xMODEL (64-bit model key)\n";
    char b[32];
    for (const auto& p : g_savedPeople) {
        snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(p.model));
        text += textcore::nameToStart(p.name) + "|" + b + "\n";
    }
    return g_savedPeopleFile.write(menuFile(L"VINCO_People.txt"), text);
}
std::vector<std::string> savedPeopleNames() {
    g_peopleRowBehind = !readSavedPeople();
    std::vector<std::string> o;
    for (const auto& p : g_savedPeople) o.push_back(p.name);
    if (o.empty()) o.push_back(g_peopleRowBehind ? "(in use elsewhere)" : "(nobody saved yet)");
    return o;
}
void savedPeopleRefreshRow() {
    if (MenuRow* row = pageRow(PEOPLE_P, "Saved person")) {
        row->oneOf.texts = savedPeopleNames();
        g_savedPersonIndex = std::clamp(g_savedPersonIndex, 0, static_cast<int>(row->oneOf.texts.size()) - 1);
    }
}
const SavedPerson* chosenSavedPerson() {
    if (!readSavedPeople()) return notify(kPeopleHeld), nullptr;
    if (g_peopleRowBehind)  // the row showed nobody until now: else the first one would be taken for the chosen one
        return savedPeopleRefreshRow(), notify("Saved people: the list is there again. Choose the person first"), nullptr;
    if (g_savedPersonIndex < 0 || static_cast<size_t>(g_savedPersonIndex) >= g_savedPeople.size()) {
        notify("Saved people: nobody saved yet - select a person and use 'Save the selected person'");
        return nullptr;
    }
    return &g_savedPeople[static_cast<size_t>(g_savedPersonIndex)];
}
void savedPersonSaveSelected() {
    Ped p = g_peopleSel;
    if (!alivePed(p) || !aimablePerson(p)) {  // else the person aimed at in the last 30 s
        p = aimedPerson().who;
        if (!p.valid()) return notify("Saved people: select a person first (Scan, Next or aim at them)");
    }
    if (!aimablePerson(p) || p == otherCharacter()) return notify("Saved people: only people of the world can be saved");
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(p);
    if (!key) return notify("Saved people: the model of this person is not readable");
    const std::string suggested = shownPersonName(p);
    startTextEdit(PEOPLE_P, "Save the selected person", [key, suggested](std::string name) {
        if (!readSavedPeople()) return notify(kPeopleHeld);
        if (g_savedPeople.size() >= 200) return notify("Saved people: 200 is the limit - forget someone first");
        name = cleanTypedName(name);
        if (name.empty()) name = suggested;
        g_savedPeople.push_back({name, key});
        notify(writeSavedPeople() ? "Saved person " + name : std::string(peopleNotWritten()));
        g_savedPersonIndex = static_cast<int>(g_savedPeople.size()) - 1;
        savedPeopleRefreshRow();
    }, nullptr);
}
void savedPersonSpawn() {
    const SavedPerson* sp = chosenSavedPerson();
    if (!sp) return;
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const Vector3 position = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 4.f, 0.f));
    const float heading = ENTITY::GET_ENTITY_HEADING(me());
    char hex[24];
    snprintf(hex, sizeof(hex), "0x%016llX", static_cast<unsigned long long>(sp->model));
    if (libraryPedsFull()) return;
    if (const uint32_t ticket = spawnPersonSoon(sp->model, position, heading)) {
        g_libraryPeds.push_back({ticket, sp->model, "ped", hex, GetTickCount64(), false, ENTITY::GET_ENTITY_COORDS(me(), FALSE)});
        return notify("Spawn requested: " + sp->name + " appears in a moment");
    }
    Ped created{};
    const bool ok = spawnPed(sp->model, position, heading, &created);
    if (ok) rememberSpawn(created, "ped", sp->model), vhdown::setDown(created, "ped", sp->model, ENTITY::GET_ENTITY_COORDS(me(), FALSE));
    logLine((std::string("VINCO: saved person ") + sp->name + " " + hex + (ok ? " spawned" : " failed")).c_str());
    notify(ok ? sp->name + " is here" : std::string("Spawn failed; see the VINCOHook log (VINCO/logs)"));
}
void savedPersonBecome() {
    if (const SavedPerson* sp = chosenSavedPerson()) becomeModel(sp->model, "saved person");
}
void savedPersonForget() {
    if (!chosenSavedPerson()) return;
    const std::string name = g_savedPeople[static_cast<size_t>(g_savedPersonIndex)].name;
    g_savedPeople.erase(g_savedPeople.begin() + g_savedPersonIndex);
    notify(writeSavedPeople() ? "Forgot " + name : std::string(peopleNotWritten()));
    savedPeopleRefreshRow();
}

void spawnLibraryRecord(int page, int recordIndex) {
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    auto& records = libraryRecords(page);
    if (recordIndex < 0 || static_cast<size_t>(recordIndex) >= records.size()) return;
    const auto& record = records[static_cast<size_t>(recordIndex)];
    if (record.model_id_kind != "spawn_key64") return notify("This record is not a 64-bit spawn key");
    const uint64_t key = parseModelKey(record.model_hash);
    if (!key) return notify("Invalid model key");
    g_lastSpawnPage = page, g_lastSpawnRecord = recordIndex, g_lastSpawnGotIn = g_seatInSpawn;  // Spawn the last one again
    const Vector3 position = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 4.f, 0.f));
    const Vector3 you = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float heading = ENTITY::GET_ENTITY_HEADING(me());
    BOOL ok = FALSE;
    if (libraryPedsFull()) return;
    if (page == VEHICLE_HANGAR_P) {
        if (const uint32_t ticket = spawnVehicleSoon(key, position, heading)) {  // since 2026-12-22: half a second for the menu before
            g_libraryPeds.push_back({ticket, key, "vehicle", record.model_hash, GetTickCount64(), g_seatInSpawn, you});
            return notify("Spawn requested: the vehicle appears in a moment");
        }
        Vehicle created{};
        ok = spawnVehicle(key, position, heading, &created);
        if (ok) rememberSpawn(created, "vehicle", key);
        if (ok) vhdown::setDown(created, "vehicle", key, you);
        if (ok) seatIfAsked(created, record.model_hash.c_str());
    } else if (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P) {
        // 2026-12-19 log: the waiting call held the menu (and the game's script thread) 15.6 s for a model that never
        // loaded. The request now goes over without waiting; tickPendingLibrarySpawns reports it (no ticket:
        // the waiting call as before).
        if (const uint32_t ticket = spawnPersonSoon(key, position, heading)) {
            g_libraryPeds.push_back({ticket, key, page == ANIMAL_LIBRARY_P ? "animal" : "ped", record.model_hash, GetTickCount64(), false, you});
            return notify("Spawn requested: the person appears in a moment");
        }
        Ped created{};
        ok = spawnPed(key, position, heading, &created);
        if (ok) rememberSpawn(created, page == ANIMAL_LIBRARY_P ? "animal" : "ped", key);
        if (ok) vhdown::setDown(created, page == ANIMAL_LIBRARY_P ? "animal" : "ped", key, you);
    } else if (page == PROP_LIBRARY_P) {
        if (const uint32_t ticket = spawnObjectSoon(key, position)) {
            g_libraryPeds.push_back({ticket, key, "object", record.model_hash, GetTickCount64(), false, you});
            return notify("Spawn requested: the thing appears in a moment");
        }
        Object created{};
        ok = spawnObject(key, position, &created);
        if (ok) rememberSpawn(created, "object", key), vhdown::setDown(created, "object", key, you);
    }
    if (!ok) {
        char b[160];
        snprintf(b, sizeof(b), "VINCO: spawn %s %s failed (details from VINCOHook above)", record.entity_type.c_str(),
                 record.model_hash.c_str());
        logLine(b);
    }
    if (!ok && page == PROP_LIBRARY_P)  // 2026-12-16 log: three of three were building and map parts (ma_..., fh_...)
        return notify("Spawn failed: the game did not load this model as a prop (fixed map and building parts cannot be spawned)");
    notify(ok ? "Experimental spawn requested" : "Spawn failed; see the VINCOHook log (VINCO/logs) (experimental path)");
    sig(vhsignals::kEntities, std::string(ok ? "spawn requested " : "spawn failed ") + record.entity_type + " " +
                                  record.model_hash);
}

template <typename Fn>
bool hasPedGotWeaponCompat(Fn fn, Ped player, Hash weapon) {
    if constexpr (std::is_invocable_r_v<BOOL, Fn, Ped, Hash, BOOL, BOOL>)
        return fn(player, weapon, FALSE, TRUE) != FALSE;
    else
        return false;
}
bool playerHasWeapon(Ped player, Hash weapon) { return hasPedGotWeaponCompat(&WEAPON::HAS_PED_GOT_WEAPON, player, weapon); }

template <typename Fn>
bool setCurrentPedWeaponCompat(Fn fn, Ped player, Hash weapon) {
    if constexpr (std::is_invocable_v<Fn, Ped, Hash, BOOL, int, BOOL, BOOL, int>) {
        fn(player, weapon, TRUE, 0, FALSE, FALSE, 0);
        return true;
    } else if constexpr (std::is_invocable_v<Fn, Ped, Hash, BOOL, BOOL>) {
        fn(player, weapon, TRUE, FALSE);
        return true;
    } else {
        return false;
    }
}

void equipWeaponIfOwned(int weaponIndex) {  // a place in libraryWeapons()
    const auto& weapons = libraryWeapons();
    if (weaponIndex < 0 || static_cast<size_t>(weaponIndex) >= weapons.size()) return;
    const LibraryWeapon weapon = weapons[static_cast<size_t>(weaponIndex)];
    Ped player = me();
    if (!playerHasWeapon(player, weapon.item)) return notify("You don't own " + weapon.name + " yet: use GIVE first");
    if (!setCurrentPedWeaponCompat(&WEAPON::SET_CURRENT_PED_WEAPON, player, weapon.item))
        return notify("Equip signature is not recognised in this SDK build");
    notify("Equipped " + weapon.name);
}
// GIVE of the weapon library: the game's own give, then the inventory is asked for half a second whether it is there.
void giveLibraryWeapon(int weaponIndex) {
    const auto& weapons = libraryWeapons();
    if (weaponIndex < 0 || static_cast<size_t>(weaponIndex) >= weapons.size()) return;
    const LibraryWeapon weapon = weapons[static_cast<size_t>(weaponIndex)];  // a copy: WAIT lets the list be made anew
    const Ped p = me();
    if (playerHasWeapon(p, weapon.item)) return notify("Weapon: you already own " + weapon.name + " - use EQUIP IF OWNED");
    if (std::string why; !vhsaves::may("The weapons you own.", &why)) return notify(why);  // as every other way to give you one
    if (!giveWeaponTo(p, weapon.item)) return notify("Weapon: the game refused " + weapon.name + " (VINCOHook log)");
    vinco::ledger::booked(vinco::ledger::Kind::parts);  // the inventory is at work: the next booking waits a moment
    for (int i = 0; i < 30 && !playerHasWeapon(p, weapon.item); ++i) WAIT(0);
    notify("Weapon: " + weapon.name + (playerHasWeapon(p, weapon.item) ? " is in your inventory" : " was given but is not listed as yours"));
}

std::string displayName(const vhcatalog::ModelRecord& record) {
    return record.user_name.empty() ? record.model_name : record.user_name;
}

// Badge for where the shown name comes from: USER (named in the menu), DICT (dictionary or a
// resolved record name), AUTO (no name yet; only key and traits).
const char* nameBadge(const vhcatalog::ModelRecord& record) {
    if (!record.user_name.empty()) return "USER";
    const bool unresolved = record.name_source == "fallback-hash" || record.model_name.rfind("Unresolved model ", 0) == 0;
    return unresolved ? "AUTO" : "DICT";
}

void openNameDialog(int page, int recordIndex) {
    auto& records = libraryRecords(page);
    if (recordIndex < 0 || static_cast<size_t>(recordIndex) >= records.size()) return;
    const auto& record = records[static_cast<size_t>(recordIndex)];
    const uint64_t key = parseModelKey(record.model_hash);
    if (!key) return notify("Invalid model key");
    if (!g_catalogLogger) return notify("Logger unavailable");
    const auto d = g_catalogLogger->Describe(record.entity_type, record.model_id_kind, key);
    NameDialog dialog;
    dialog.open = true;
    dialog.page = page;
    dialog.entityType = record.entity_type;
    dialog.idKind = record.model_id_kind;
    dialog.key = key;
    dialog.keyText = record.model_hash;
    dialog.recordName = record.model_name;
    dialog.dictionaryName = d.dictionaryName;
    dialog.traits = d.traits;
    dialog.text = d.userName;
    const auto& options = vhcatalog::CatalogLogger::ClassOptions(record.entity_type);
    const auto it = std::find(options.begin(), options.end(), d.modelClass);
    dialog.classIndex = it == options.end() ? 0 : static_cast<int>(it - options.begin()) + 1;
    g_searchActive = false;
    InterlockedExchange(&g_nameDialogEnter, 0);
    InterlockedExchange(&g_nameDialogEscape, 0);
    std::lock_guard<std::mutex> lock(g_nameTextLock);
    g_nameDialog = dialog;
}

std::string nameDialogClass() {
    const auto& options = vhcatalog::CatalogLogger::ClassOptions(g_nameDialog.entityType);
    const int i = g_nameDialog.classIndex;
    return i >= 1 && static_cast<size_t>(i) <= options.size() ? options[static_cast<size_t>(i - 1)] : std::string();
}

void stepNameDialogClass(int direction) {
    const int count = static_cast<int>(vhcatalog::CatalogLogger::ClassOptions(g_nameDialog.entityType).size()) + 1;
    g_nameDialog.classIndex = (g_nameDialog.classIndex + direction + count) % count;
}

void finishNameDialog(bool clear) {
    if (!g_catalogLogger) return notify("Logger unavailable");
    std::string text;
    {
        std::lock_guard<std::mutex> lock(g_nameTextLock);
        text = g_nameDialog.text;
    }
    using NR = vhcatalog::CatalogLogger::NameResult;
    const NR result = g_catalogLogger->SetUserName(g_nameDialog.entityType, g_nameDialog.idKind, g_nameDialog.key,
                                                   clear ? std::string() : text, clear ? std::string() : nameDialogClass());
    if (result == NR::Invalid) return notify("Name not accepted (\"Unresolved model\" is reserved)");
    if (result == NR::NotRunning) return notify("Logger not running - name not saved");
    notify(result == NR::Cleared ? "User name and class removed" : "Saved to VINCO_UserNames.tsv");
    g_nameDialog.open = false;
    refreshCatalogPages(g_nameDialog.page);
}

// Fiber: navigation and buttons of the open dialog. Page input is paused meanwhile.
void handleNameDialogInput() {
    for (Act k : {actGroupBefore, actGroupAfter, actPageBefore, actPageAfter, actLauncher, actSearch}) take(k);
    (void)overlayTakeMouseWheel();  // no list scrolling behind the dialog
    if (InterlockedExchange(&g_nameDialogEscape, 0) || take(actBack) || take(actNextPart)) {
        g_nameDialog.open = false;
        return;
    }
    if (InterlockedExchange(&g_nameDialogEnter, 0)) return finishNameDialog(false);
    int& field = g_nameDialog.field;
    if (take(actUp)) field = field >= 2 ? 1 : std::max(0, field - 1);
    if (take(actDown)) field = std::min(field + 1, 2);
    const int direction = takeSideways();
    if (direction && field == 1) stepNameDialogClass(direction);
    else if (direction && field >= 2) field = std::clamp(field + direction, 2, 4);
    if (take(actChoose)) {
        if (field == 0) field = 1;
        else if (field == 1) stepNameDialogClass(1);
        else if (field == 2) finishNameDialog(false);
        else if (field == 3) finishNameDialog(true);
        else g_nameDialog.open = false;
    }
}

void nameDialogClick(int arg) {
    if (arg < 0) return;  // backdrop: swallow the click
    if (arg == 10 || arg == 11) {
        g_nameDialog.field = 1;
        return stepNameDialogClass(arg == 10 ? -1 : 1);
    }
    g_nameDialog.field = arg;
    if (arg == 2) finishNameDialog(false);
    else if (arg == 3) finishNameDialog(true);
    else if (arg == 4) g_nameDialog.open = false;
}

void vhCrumb(const std::string& what);  // platform_pages.inc
void activateOption(int pageIndex, int itemIndex, int direction = 0, bool confirmedByUser = false) {
    if (pageIndex < 0 || static_cast<size_t>(pageIndex) >= g_book.sheets.size()) return;
    MenuSheet& page = g_book.sheets[static_cast<size_t>(pageIndex)];
    if (itemIndex < 0 || static_cast<size_t>(itemIndex) >= page.rows.size()) return;
    MenuRow& item = page.rows[static_cast<size_t>(itemIndex)];
    // A row of a new tab (or of Home) runs the row it points at, with that row's question, Lab lock and log line.
    if (item.stands.page >= 0 || !item.stands.parts.empty()) return rdActivate(pageIndex, itemIndex, direction, confirmedByUser);
    if (item.held.locked) return;
    if (item.onOff.at && *item.onOff.at) confirmedByUser = true;  // switching a risky row OFF needs no question
    const bool stays = vhsaves::staysOf(pageIndex, item) != nullptr;
    if (const auto say = vhsaves::sayNow(); stays && say != vhsave::Guard::GO) {  // the save protection, before the row's own question
        if (say != vhsave::Guard::ASKS) return notify(vhsave::Guard::why(say));
        askNow(item);
        g_confirm = {true, pageIndex, itemIndex, direction, 0, true};
        InterlockedExchange(&g_confirmEnter, 0);
        return;
    }
    if (!confirmedByUser && !item.held.question.empty()) {  // ask first; CANCEL has the focus
        askNow(item);
        g_confirm = {true, pageIndex, itemIndex, direction, 0};
        InterlockedExchange(&g_confirmEnter, 0);
        return;
    }
    if (item.opens >= 0) return isWorkspacePage(item.opens) ? openWorkspace(item.opens) : selectMenuPage(item.opens);
    rdNoteUse(pageIndex, itemIndex);  // Home > Recent (rows of sub-pages; tab rows note themselves)
    std::string text = page.heading + " > " + item.caption;
    vhCrumb(text);  // into a crash report, if the game crashes now (0.8.2)
    vhfaults::noteRow(pageIndex, item.caption);
    // From a callback on, item may be gone: what the signal below says is put together before.
    if (item.onOff.at) {
        *item.onOff.at = !*item.onOff.at;
        byYou(item.onOff.at);
        text += *item.onOff.at ? " = ON" : " = OFF";
        callRow(item.onOff.then, *item.onOff.at);
    } else if (item.oneOf.at && !item.oneOf.texts.empty()) {
        const int count = static_cast<int>(item.oneOf.texts.size());
        if (direction == 0) direction = 1;
        *item.oneOf.at = std::clamp((*item.oneOf.at + direction + count) % count, 0, count - 1);
        text += " = " + item.oneOf.texts[static_cast<size_t>(*item.oneOf.at)];
        callRow(item.oneOf.then, *item.oneOf.at);
    } else if (item.button.run) {
        const ULONGLONG started = GetTickCount64();
        const auto run = item.button.run;
        run();
        // Presses made while a long action ran (Give every weapon) must not run it again.
        if (GetTickCount64() - started > 100)
            forgetPresses();
    }
    sig(vhsignals::kMenu, text);
}

// Confirm dialog: CANCEL (0), CONFIRM (1), yes for this session (2, only from the save protection); the backdrop (-1) swallows clicks.
void acceptConfirm() {
    const ConfirmState c = g_confirm;
    g_confirm.open = false;
    activateOption(c.page, c.item, c.direction, true);
}

void confirmClick(int arg) {
    if (arg < 0) return;
    g_confirm.focus = arg;
    if (g_confirm.stays) {
        const bool general = g_confirm.page < 0;  // no row of its own: a mod, or a page that books by itself
        if (arg > 0 || general) vhsaves::answered(arg > 0, arg == 2);
        if (general) { g_confirm.open = false; return; }
    }
    if (arg >= 1) acceptConfirm();
    else g_confirm.open = false;
}

// Dashboard: 6 status cards (a click opens their page), 5 quick toggles that run the same menu item (and
// its callback) as their page, 12 shortcuts. Index order = vhui::homeRect order.
struct HomeLink { const char* badge; const char* title; const char* group; int page; };  // page -1: launcher
const HomeLink kHomeQuick[] = {
    {"P", "Player & Vitals", "Player", PLAYER_P},       {"W", "Wanted & Police", "Player", WANTED_P},
    {"$", "Cash & Banking", "Player", CASH_P},           {"A", "Weapons & Loadouts", "Player", WEAPONS_P},
    {"V", "Vehicle Condition", "Garage", VEHICLE_P},     {"D", "Driving", "Garage", DRIVING_P},
    {"T", "Teleport & Places", "World", TELEPORT_P},     {"TW", "Time & Weather", "World", TIME_P},
    {"WT", "World & Traffic", "World", WORLD_P},         {"PN", "People Nearby", "People", PEOPLE_P},
    {"DB", "Workspaces", "Discovery", -1},               {"SYS", "Display & System", "System", MISC_P}};
struct HomeToggle { const char* title; const char* area; bool* flag; };
const HomeToggle kHomeToggles[] = {{"God mode", "Player", &g_wish.you.unharmed}, {"Never wanted", "Player", &g_wish.law.noStars},
                                   {"Indestructible", "Current vehicle", &g_wish.car.unbreakable},
                                   {"Auto repair", "Current vehicle", &g_wish.car.mendsItself},
                                   {"Stop the clock", "World time", &g_wish.clock.stands}};
constexpr int kHomeTileCount = vhui::kHomeCount;
static_assert(std::size(kHomeQuick) == vhui::kQuickCount && std::size(kHomeToggles) == vhui::kToggleCount,
              "dashboard rows must be full");

// The page/item that owns a flag, so a quick toggle behaves exactly like its menu row.
bool findFlagItem(const bool* flag, int& pageOut, int& itemOut) {
    for (size_t p = 0; p < g_book.sheets.size(); ++p)
        for (size_t i = 0; i < g_book.sheets[p].rows.size(); ++i)
            if (g_book.sheets[p].rows[i].onOff.at == flag) {
                pageOut = static_cast<int>(p);
                itemOut = static_cast<int>(i);
                return true;
            }
    return false;
}

void activateHomeTile(int index) {
    if (index < 0 || index >= kHomeTileCount) return;
    if (index < vhui::kMetricCount) {
        switch (index) {
            case 0: return openWorkspace(LOGGER_P);
            case 1: return selectMenuPage(LABS_P);
            case 2: return selectMenuPage(VEHICLE_P);
            case 3: g_hubOpen = true; return;
            case 4: return openWorkspace(CANDIDATES_P);
            default: return selectMenuPage(EXPLORER_P);
        }
    }
    index -= vhui::kMetricCount;
    if (index < vhui::kToggleCount) {
        int page = 0, item = 0;
        if (!findFlagItem(kHomeToggles[index].flag, page, item)) return notify("Toggle not available");
        return activateOption(page, item);
    }
    const HomeLink& link = kHomeQuick[index - vhui::kToggleCount];
    if (link.page < 0) g_hubOpen = true;
    else selectMenuPage(link.page);
}

// Wheel notches since the last call (+ = down). Every notch counts: the old code moved one row per script tick
// however far the wheel was turned (fast scrolling lost notches and felt laggy). High-resolution wheels and touchpads
// send fractions of a notch; the remainder is kept for the next call.
int g_wheelRemainder = 0;
int wheelSteps() {
    g_wheelRemainder += overlayTakeMouseWheel();
    const int notches = g_wheelRemainder / WHEEL_DELTA;
    g_wheelRemainder -= notches * WHEEL_DELTA;
    return -notches;
}

// Scroll bar click or drag: the list shows the rows under the pointer's position on the track (y = window fraction).
// The lists keep the cursor in the middle, so this moves the cursor (selection only, nothing is applied).
void scrollListTo(int list, int page, float y) {
    int count = 0;
    int* cur = nullptr;
    if (list == SCROLL_SEARCH) {
        if (!globalSearchShown()) return;
        count = static_cast<int>(g_searchResults.size());
        cur = &g_searchCursor;
    } else if (list == SCROLL_PAGE) {
        if (page < 0 || static_cast<size_t>(page) >= g_book.sheets.size() || page != (g_book.way.empty() ? MAIN : g_book.way.back()))
            return;
        count = static_cast<int>(g_book.sheets[static_cast<size_t>(page)].rows.size());
        cur = &g_book.chosen[static_cast<size_t>(page)];
    } else {
        return;
    }
    const int shown = std::min(count, vhui::kRowsVisible);
    if (count <= shown) return;
    *cur = vhui::cursorForFirst(vhui::scrollFirstAt(y * vhhub::kRefH, shown, count), shown, count);
}

int itemRightKind(const MenuRow& it);
std::string itemValueText(const MenuRow& it);
std::string selectedItemDescription(int pageIndex, const MenuRow& item);
void addHit(float x, float y, float w, float h, int kind, int arg);
int wheelSteps();
#include "mini_bar.inc"

void dispatchMouseClick(float x, float y) {
    for (auto it = g_hitRegions.rbegin(); it != g_hitRegions.rend(); ++it) {
        if (x < it->x || y < it->y || x > it->x + it->w || y > it->y + it->h) continue;
        const int page = g_book.way.empty() ? MAIN : g_book.way.back();
        switch (it->kind) {
            case HIT_NAV: selectMenuPage(it->arg); return;
            case HIT_OPTION: {
                int direction = 0;
                if (page >= 0 && static_cast<size_t>(page) < g_book.sheets.size() &&
                    it->arg >= 0 && static_cast<size_t>(it->arg) < g_book.sheets[page].rows.size()) {
                    const MenuRow& item = g_book.sheets[page].rows[static_cast<size_t>(it->arg)];
                    const MenuRow* leaf = rdLeaf(item);  // a tab row: the value of the row it points at
                    if (item.oneOf.at || (leaf && leaf->oneOf.at)) direction = x < it->x + it->w * 0.55f ? -1 : 1;
                }
                activateOption(page, it->arg, direction);
                return;
            }
            case HIT_OPTION_SELECT:  // click on a row outside its control: select it (details), change nothing
                if (page >= 0 && static_cast<size_t>(page) < g_book.sheets.size() && it->arg >= 0 &&
                    static_cast<size_t>(it->arg) < g_book.sheets[page].rows.size())
                    g_book.chosen[page] = it->arg;
                return;
            case HIT_WEAPON_GIVE: {
                g_searchActive = false;
                const auto& visible = filteredWeaponIndices();
                if (g_weaponSelection >= 0 && static_cast<size_t>(g_weaponSelection) < visible.size())
                    giveLibraryWeapon(visible[static_cast<size_t>(g_weaponSelection)]);
                return;
            }
            case HIT_LIBRARY_CARD:
                if (isLibraryPage(page)) g_book.chosen[page] = it->arg; // position in the cached filtered index list
                return;
            case HIT_LIBRARY_SEARCH:
                g_searchActive = true;
                return;
            case HIT_LIBRARY_REFRESH:
                g_searchActive = false;
                refreshCatalogPages(page);
                g_book.chosen[page] = 0;
                notify("Library snapshot refreshed");
                return;
            case HIT_LIBRARY_FILTER:
                g_libraryFilter = it->arg;
                rebuildAllLibraryFilters();
                return;
            case HIT_LIBRARY_ACTION: {
                if (!isLibraryPage(page)) return;
                const auto& visible = filteredLibraryIndices(page);
                if (g_book.chosen[page] < 0 || static_cast<size_t>(g_book.chosen[page]) >= visible.size()) return;
                const int recordIndex = visible[static_cast<size_t>(g_book.chosen[page])];
                if (it->arg == 0) spawnLibraryRecord(page, recordIndex);
                else if (it->arg == 3) spawnAndGetIn([&] { spawnLibraryRecord(page, recordIndex); });
                else if (it->arg == 1) notify("Model key: " + libraryRecords(page)[static_cast<size_t>(recordIndex)].model_hash);
                else if (it->arg == 2) openNameDialog(page, recordIndex);
                return;
            }
            case HIT_CLOTH_CARD:
                g_searchActive = false;
                g_clothSelection = it->arg;
                return;
            case HIT_CLOTH_SEARCH:
                g_searchActive = true;
                return;
            case HIT_CLOTH_CATEGORY:
                g_searchActive = false;
                g_clothCategory = it->arg;
                g_clothSelection = 0;
                rebuildClothingFilter();
                return;
            case HIT_CLOTH_ACTION:
                if (g_clothSelection >= 0 && static_cast<size_t>(g_clothSelection) < g_visibleClothes.size()) {
                    const auto& c = g_clothes[static_cast<size_t>(g_visibleClothes[static_cast<size_t>(g_clothSelection)])];
                    logLine(("VINCO: Clothing Library: " + c.base + " (" + c.variant + ") " + clothHash(c.hash)).c_str());
                    notify("Item id " + clothHash(c.hash) + ": " + c.base + (c.variant.empty() ? "" : " (" + c.variant + ")"));
                }
                return;
            case HIT_CLOTH_ADD:
                if (it->arg == 1) {  // ADD ALL SHOWN: two clicks within 4 s (a running one stops at once)
                    if (!g_labsEnabled) return;
                    const ULONGLONG now = GetTickCount64();
                    if (!g_wardrobeQueue.empty()) { wardrobeAddAllShown(); return; }
                    if (!g_wardrobeAllArmed || now - g_wardrobeAllArmedAt > 4000) {
                        g_wardrobeAllArmed = true;
                        g_wardrobeAllArmedAt = now;
                        notify("Wardrobe: click again within 4 s to add all " + std::to_string(g_visibleClothes.size()) +
                               " shown items that are for you (the next save keeps them)");
                    } else {
                        g_wardrobeAllArmed = false;
                        wardrobeAddAllShown();
                    }
                    return;
                }
                if (g_labsEnabled && g_clothSelection >= 0 && static_cast<size_t>(g_clothSelection) < g_visibleClothes.size()) {
                    const auto& c = g_clothes[static_cast<size_t>(g_visibleClothes[static_cast<size_t>(g_clothSelection)])];
                    const ULONGLONG now = GetTickCount64();
                    if (g_wardrobeArmed != c.hash || now - g_wardrobeArmedAt > 4000) {
                        g_wardrobeArmed = c.hash;  // changes the save: a second click confirms
                        g_wardrobeArmedAt = now;
                        notify("Wardrobe: click again within 4 s to add " + c.base + " (the next save keeps it)");
                    } else {
                        g_wardrobeArmed = 0;
                        wardrobeAdd(c);
                    }
                }
                return;
            case HIT_WEAPON_CARD:
                g_searchActive = false;
                g_weaponSelection = it->arg; // position in cached filtered weapon list
                return;
            case HIT_WEAPON_SEARCH:
                g_searchActive = true;
                return;
            case HIT_WEAPON_EQUIP: {
                g_searchActive = false;
                const auto& visible = filteredWeaponIndices();
                if (g_weaponSelection >= 0 && static_cast<size_t>(g_weaponSelection) < visible.size())
                    equipWeaponIfOwned(visible[static_cast<size_t>(g_weaponSelection)]);
                return;
            }
            case HIT_CAND_ROW:
                g_candidateSelection = it->arg;
                return;
            case HIT_CAND_FILTER:
                if (it->arg >= 10) g_candidateStatusFilter = it->arg - 10;
                else g_candidateCategoryFilter = it->arg - 1;
                g_candidateSelection = 0;
                refreshCandidateView(true);
                return;
            case HIT_CAND_ACTION:
                candidateAction(it->arg);
                return;
            case HIT_LOGGER_SWITCH:
                toggleDiscoveryLogger();
                return;
            case HIT_GROUP:
                selectMenuPage(g_groups.pageOfGroup(it->arg));
                return;
            case HIT_PAGE_TAB:  // a catalogue tab opens its catalogue at once (NUM 7/9 show its card first)
                if (isWorkspacePage(it->arg)) openWorkspace(it->arg);
                else selectMenuPage(it->arg);
                return;
            case HIT_HOME_TILE:
                g_homeFocus = it->arg;
                activateHomeTile(it->arg);
                return;
            case HIT_NAME_DIALOG:
                nameDialogClick(it->arg);
                return;
            case HIT_SEARCH_ROW:
                g_searchCursor = it->arg;
                return;
            case HIT_SEARCH_OPTION: {
                if (it->arg < 0 || static_cast<size_t>(it->arg) >= g_searchResults.size()) return;
                const std::pair<int, int> result = g_searchResults[static_cast<size_t>(it->arg)];
                g_searchCursor = it->arg;
                if (const MenuRow* row = vhlist::resultRow(g_book.sheets, result))
                    activateOption(result.first, result.second, row->oneOf.at ? (x < it->x + it->w * 0.55f ? -1 : 1) : 0);
                return;
            }
            case HIT_LAUNCHER:
                g_searchActive = false;
                g_hubOpen = !g_hubOpen;
                return;
            case HIT_GLOBAL_SEARCH:
                g_searchActive = false;
                g_globalSearchActive = true;
                return;
            case HIT_WORKSPACE_OPEN:
                openWorkspace(it->arg);
                return;
            case HIT_WORKSPACE_CLOSE:  // the launcher sits above a workspace: close the top window
                if (g_hubOpen) g_hubOpen = false;
                else leaveWorkspace();
                return;
            case HIT_STUDIO:
                // Each studio has its own range; less than theirs is the strip of chips or the wardrobe inside the character editor.
                if (cstudio::g_open && it->arg >= cstudio::kBase) cstudio::click(it->arg - cstudio::kBase);
                else if (wpstudio::g_open && it->arg >= wpstudio::kBase) wpstudio::click(it->arg);
                else vstudio::click(it->arg);
                return;
            case HIT_MODLIB:
                vhmodlib::libraryClick(it->arg, x, y);
                return;
            case HIT_HUB_TILE:
                g_hubFocus = it->arg;
                openWorkspace(hubTilePage(it->arg));
                return;
            case HIT_CATEGORY:  // >= 1000: Model Database type (page), else weapon category
                g_searchActive = false;
                if (it->arg >= 1000) return openWorkspace(it->arg - 1000);
                g_weaponCategory = it->arg;
                g_weaponSelection = 0;
                rebuildWeaponFilter();
                return;
            case HIT_CONFIRM:
                confirmClick(it->arg);
                return;
            case HIT_LABS_BLOCK:
                selectMenuPage(LABS_P);
                return;
            case HIT_MINI_TAB:
                g_miniTab = std::clamp(it->arg, 0, vhmini::kTabs - 1);
                return;
            case HIT_MINI_ROW:
                miniRowClick(it->arg, (x - it->x) / it->w);
                return;
            case HIT_MINI_FULL:
                miniFullMenu();
                return;
            case HIT_STUDIO_OPEN:
                vstudio::openLast();
                return;
            case HIT_MINI_SWITCH:
                setPanelStyle(1);
                return;
            case HIT_MINI_CLOSE:
                setMenuOpen(false);
                return;
            case HIT_BACKDROP:  // modal backdrop: swallow the click
                return;
            case HIT_PART:  // one control of a merged row (menu redesign)
                rdPartClick(it->arg, x, it->x, it->w);
                return;
            case HIT_ACTIVE_CHIP:  // Home: switch one active row off (-1: all of them)
                rdChipClick(it->arg);
                return;
            case HIT_LIVE:  // context panel: a read-out button of the tab
                rdLiveClick(it->arg);
                return;
            case HIT_PIN:  // context panel: pin the selected row to Home / take it off
                rdPinToggle(page, it->arg);
                return;
            case HIT_CAT_FAMILY:  // catalogue: a family on the left (page * 1000 + family)
                catApply(it->arg / 1000, it->arg % 1000);
                return;
            case HIT_CAT_CHIP:  // catalogue: a class chip (0 = all)
                if (isLibraryPage(page)) catPickChip(page, it->arg);
                return;
            case HIT_CAT_SORT:  // catalogue: pictures first, A-Z, most seen
                g_catSort = std::clamp(it->arg, 0, 2);
                rebuildAllLibraryFilters();
                return;
            case HIT_CAT_FOLD:  // catalogue details: FOR RESEARCH open / closed
                g_catFold = !g_catFold;
                return;
            case HIT_DESIGN:
                rdDesignClick(it->arg);
                return;
            case HIT_GARAGE_CARD:  // VEHICLE > Garage: a car card (my vehicles, then saved cars)
            case HIT_GARAGE_ACT:   // the buttons under the cards
            case HIT_GARAGE_PICK:  // a garage chip: the garage the copy goes into
            case HIT_GARAGE_SPOT:  // a parked car: the car to copy
                rdGarageClick(it->kind, it->arg);
                return;
            case HIT_VEHICLE_CLASS:  // Hangar class filter: +1 next, -1 previous, 0 all
                g_vehicleClassFilter = it->arg == 0 ? 0 : vhhub::wrap(g_vehicleClassFilter + it->arg, kVehicleClassGroupCount);
                rebuildLibraryFilter(VEHICLE_HANGAR_P);
                g_book.chosen[VEHICLE_HANGAR_P] = 0;
                return;
            case HIT_PROP_CATEGORY:  // Prop Library category filter: +1 next, -1 previous, 0 all
                g_propCategoryFilter = it->arg == 0 ? 0 : vhhub::wrap(g_propCategoryFilter + it->arg, kPropCategoryCount);
                rebuildLibraryFilter(PROP_LIBRARY_P);
                g_book.chosen[PROP_LIBRARY_P] = 0;
                return;
            case HIT_PROP_IMPORT:  // empty Prop Library: the user adds the dictionary's props (never automatic)
                importDictionaryProps();
                return;
            case HIT_VEHICLE_FINDER:  // Hangar: 0 open the finder, 1 accept every validated vehicle candidate
                g_searchActive = false;
                if (it->arg == 0) return openVehicleFinder();
                acceptValidated(static_cast<int>(vhcandidates::Category::Vehicle));
                return;
            case HIT_SCROLLBAR:  // jump there now, then follow the mouse while the button is held
                g_scrollDrag = {it->arg, page};
                scrollListTo(it->arg, page, y);
                return;
            default: return;
        }
    }
}

// The nearest row that can be chosen, from `cur` on in this direction.
int skipHeadings(const MenuSheet& page, int cur, int dir) {
    return vhlist::pastHeadings(cur, dir, static_cast<int>(page.rows.size()), [&page](int row) { return page.rows[static_cast<size_t>(row)].read.heading; });
}

// Up, down and the wheel in a list of so many rows. An empty one only takes the presses away: else they would act on the next page.
vhlist::Cursor moveInList(int row, int count) {
    vhlist::Moves m;
    m.up = take(actUp), m.down = take(actDown);
    m.wheel = wheelSteps();
    if (count > 0) return vhlist::moved(row, count, vhui::kRowsVisible, m);
    for (const Act k : {actLeft, actRight, actChoose}) take(k);
    return {};
}
void genericListInput(int activePage) {
    MenuSheet& page = g_book.sheets[static_cast<size_t>(activePage)];
    const vhlist::Cursor cursor = moveInList(g_book.chosen[activePage], static_cast<int>(page.rows.size()));
    if (page.rows.empty()) return;
    // Also without a move: the page can have been built anew under the cursor.
    const int at = g_book.chosen[activePage] = skipHeadings(page, cursor.row, cursor.direction);
    if (const int turn = takeSideways()) {
        MenuRow& row = page.rows[static_cast<size_t>(at)];
        if (row.oneOf.at && !row.oneOf.texts.empty() && !row.held.locked) {
            if (!row.held.question.empty()) return activateOption(activePage, at, turn);  // it asks first
            vhfaults::noteRow(activePage, row.caption);
            const int value = *row.oneOf.at = vhlist::around(*row.oneOf.at, turn, static_cast<int>(row.oneOf.texts.size()));
            callRow(row.oneOf.then, value);  // may build the page anew: the row counts for nothing from here on
        }
    }
    if (take(actChoose)) activateOption(activePage, at);
}
void searchResultsInput() {
    const int count = static_cast<int>(g_searchResults.size());
    g_searchCursor = moveInList(g_searchCursor, count).row;
    if (!count) return;
    const std::pair<int, int> result = g_searchResults[static_cast<size_t>(g_searchCursor)];
    if (const int turn = takeSideways())
        if (const MenuRow* row = vhlist::resultRow(g_book.sheets, result); row && row->oneOf.at) activateOption(result.first, result.second, turn);
    if (take(actChoose)) activateOption(result.first, result.second);
}

void handlePageInput() {
    if (vhmodlib::shown(currentPage()) && !globalSearchShown()) {  // MODS > Library: NUM 7/9 are its own (views, sections)
        if (take(actGroupBefore)) return cycleMenuGroup(-1);
        if (take(actGroupAfter)) return cycleMenuGroup(1);
        return vhmodlib::libraryInput();
    }
    if (take(actGroupBefore)) cycleMenuGroup(-1);
    if (take(actGroupAfter)) cycleMenuGroup(1);
    if (take(actPageBefore)) cycleMenuPage(-1);
    if (take(actPageAfter)) cycleMenuPage(1);

    const int activePage = g_book.way.empty() ? MAIN : g_book.way.back();
    if (globalSearchShown()) {
        take(actNextPart);
        take(actPin);
        take(actRowKey);
        return searchResultsInput();
    }
    // Menu redesign: Home and the tabs (merged rows: NUM . picks the control, NUM + pins).
    if (rdUsesView(activePage)) return rdListInput(activePage);
    // Numpad . only acts inside a workspace (name a model / reject a candidate); never let a press from
    // the control center wait in the queue and act on arrival.
    take(actNextPart);
    take(actPin);
    take(actRowKey);
    if (activePage == MAIN) {
        // Dashboard: 2D focus over status cards, quick toggles and shortcuts.
        const int dx = takeSideways();
        const int dy = take(actDown) ? 1 : take(actUp) ? -1 : 0;
        if (dx || dy) g_homeFocus = vhui::homeMove(g_homeFocus, dx, dy);
        (void)overlayTakeMouseWheel();  // nothing to scroll on the dashboard
        if (take(actChoose)) activateHomeTile(g_homeFocus);
    } else if (isWorkspacePage(activePage)) {
        // Preview card of a workspace: NUM 5 opens it.
        for (Act k : {actUp, actDown, actLeft, actRight}) take(k);
        (void)overlayTakeMouseWheel();
        if (take(actChoose)) openWorkspace(activePage);
    } else {
        genericListInput(activePage);
    }
}

// Catalog grids: NUM 4/6 one card, NUM 8/2 and the wheel one row.
int catalogMove() {
    int d = 0;
    if (take(actLeft)) d -= 1;
    if (take(actRight)) d += 1;
    if (take(actUp)) d -= vhui::kCardCols;
    if (take(actDown)) d += vhui::kCardCols;
    d += wheelSteps() * vhui::kCardCols;  // one card row per notch
    return d;
}

void moveSelection(int& selected, int count, int delta) {
    if (count > 0 && delta) selected = std::clamp(selected + delta, 0, count - 1);
}

// Open workspace: PgUp/PgDn category, NUM 7/9 name filter (Model Database), NUM 5 main action,
// NUM . name a model / reject a candidate.
void handleWorkspaceInput() {
    const int page = currentPage();
    const int category = take(actGroupAfter) ? 1 : take(actGroupBefore) ? -1 : 0;
    const int filter = take(actPageAfter) ? 1 : take(actPageBefore) ? -1 : 0;
    if (isLibraryPage(page)) {  // menu redesign: PgUp/PgDn the families (left), NUM 7/9 the class chips
        if (category) return catStepFamily(page, category);
        if (filter) return catStepChip(page, filter);
        const auto& visible = filteredLibraryIndices(page);
        int& selected = g_book.chosen[page];  // index in cached visible list
        moveSelection(selected, static_cast<int>(visible.size()), catalogMove());
        if (take(actChoose) && !visible.empty()) spawnLibraryRecord(page, visible[static_cast<size_t>(selected)]);
        if (take(actNextPart) && !visible.empty()) openNameDialog(page, visible[static_cast<size_t>(selected)]);
    } else if (page == CLOTHING_LIBRARY_P) {
        take(actNextPart);
        if (!g_clothesLoaded) rebuildClothingFilter();
        const int step = category ? category : filter;
        if (step) {
            g_clothCategory = vhhub::wrap(g_clothCategory + step, static_cast<int>(g_clothCategories.size()) + 1);
            g_clothSelection = 0;
            rebuildClothingFilter();
        }
        moveSelection(g_clothSelection, static_cast<int>(g_visibleClothes.size()), catalogMove());
        if (take(actChoose) && !g_visibleClothes.empty()) {
            const auto& c = g_clothes[static_cast<size_t>(g_visibleClothes[static_cast<size_t>(g_clothSelection)])];
            notify("Item id " + clothHash(c.hash) + ": " + c.base + (c.variant.empty() ? "" : " (" + c.variant + ")"));
        }
    } else if (page == WEAPON_LIBRARY_P) {
        take(actNextPart);
        const int step = category ? category : filter;
        if (step) {
            g_weaponCategory = vhhub::wrap(g_weaponCategory + step, static_cast<int>(weaponCategories().size()) + 1);
            g_weaponSelection = 0;
            rebuildWeaponFilter();
        }
        const auto& visible = filteredWeaponIndices();
        moveSelection(g_weaponSelection, static_cast<int>(visible.size()), catalogMove());
        if (take(actChoose) && !visible.empty()) equipWeaponIfOwned(visible[static_cast<size_t>(g_weaponSelection)]);
    } else if (page == CANDIDATES_P) {
        refreshCandidateView(false);
        if (category) {
            g_candidateStatusFilter = vhhub::wrap(g_candidateStatusFilter + category, 5);
            g_candidateSelection = 0;
            refreshCandidateView(true);
        }
        const int n = static_cast<int>(g_candidateView.size());
        if (take(actUp) && n) g_candidateSelection = std::max(0, g_candidateSelection - 1);
        if (take(actDown) && n) g_candidateSelection = std::min(n - 1, g_candidateSelection + 1);
        const int steps = wheelSteps();
        if (steps && n) g_candidateSelection = vhui::wheelCursor(g_candidateSelection, steps, 12, n);  // 12 rows shown
        const int direction = takeSideways();
        if (direction) {
            g_candidateCategoryFilter = (g_candidateCategoryFilter + 1 + direction + 5) % 5 - 1;
            g_candidateSelection = 0;
            refreshCandidateView(true);
        }
        if (take(actChoose)) candidateAction(0);
        if (take(actNextPart)) candidateAction(1);
    } else {
        take(actNextPart);
        genericListInput(page);  // Discovery Logger, Signal Recorder: their switch lists
    }
}

// Workspace launcher: 3 x 2 tiles.
void handleHubInput() {
    for (Act k : {actGroupBefore, actGroupAfter, actPageBefore, actPageAfter, actNextPart}) take(k);
    (void)overlayTakeMouseWheel();
    const int dx = takeSideways();
    const int dy = take(actDown) ? 1 : take(actUp) ? -1 : 0;
    if (dx || dy) g_hubFocus = vhhub::gridMove(g_hubFocus, kHubTileCount, 4, dx, dy);
    if (take(actChoose)) openWorkspace(hubTilePage(g_hubFocus));
}

// Confirm dialog: NUM 4/6 choose, NUM 5 / Enter press, ESC / NUM 0 cancel.
void handleConfirmInput() {
    for (Act k : {actGroupBefore, actGroupAfter, actPageBefore, actPageAfter, actUp, actDown, actNextPart, actLauncher, actSearch}) take(k);
    (void)overlayTakeMouseWheel();
    if (take(actBack)) return confirmClick(0);
    if (take(actLeft)) g_confirm.focus = std::max(0, g_confirm.focus - 1);
    if (take(actRight)) g_confirm.focus = std::min(g_confirm.stays ? 2 : 1, g_confirm.focus + 1);
    const bool enter = InterlockedExchange(&g_confirmEnter, 0) != 0;
    if (take(actChoose) || enter) confirmClick(g_confirm.focus);
}

// ---- Arrange widgets (2026-12-19): the menu stays open for its mouse cursor and input block, but instead of the panel
// the widgets are shown with frames (game_state.inc drawArrange); drag them with the left button.
bool g_arrange = false;
int g_arrangeHeld = -1, g_arrangeHot = -1;
float g_arrangeGrabX = 0.f, g_arrangeGrabY = 0.f;
int g_arrangeEditHot = -1, g_arrangeEditHeld = -1;  // the widget panel's part under the mouse / in hand (a slider)
float g_arrangeFromX = 0.f, g_arrangeFromY = 0.f;
bool g_arrangeMoved = false;
bool g_arrangeMouse = false, g_arrangeEnter = false, g_arrangeR = false, g_arrangeO = false, g_arrangePlus = false, g_arrangeMinus = false;
void arrangeStart() {
    vhgs::designsHeld();
    vhgs::arrangeBegin();
    g_arrange = true;
    g_arrangeHeld = g_arrangeEditHot = g_arrangeEditHeld = -1;
    vhgs::g_editWidget = -1;
    g_arrangeMouse = keyDownRaw(VK_LBUTTON);  // the click on the row itself is no grab
    g_arrangeEnter = keyDownRaw(VK_RETURN);
    const std::string on = vhgs::widgetsOverlapping();
    logLine(("VINCO: arrange widgets: started, widgets on each other: " + (on.empty() ? std::string("none") : on)).c_str());
}
void arrangeEnd(bool keep) {
    if (!g_arrange) return;
    g_arrange = false;
    g_arrangeHeld = -1;
    vhgs::g_editWidget = -1;
    if (keep) vhgs::savePlaces();
    else vhgs::arrangeCancel();
    logLine(keep ? "VINCO: arrange widgets: kept (VINCO_Widgets.ini)" : "VINCO: arrange widgets: cancelled");
    notify(keep ? "Widgets: places kept" : "Widgets: back where they were");
}
void handleArrangeInput() {
    if (take(actBack)) return arrangeEnd(false);
    const bool enter = keyDownRaw(VK_RETURN);
    if ((enter && !g_arrangeEnter) || take(actChoose)) { g_arrangeEnter = enter; return arrangeEnd(true); }
    g_arrangeEnter = enter;
    float mx = 0.f, my = 0.f;
    const bool have = overlayMousePosition(&mx, &my);
    if (vhgs::g_editWidget >= 0 && g_arrangeEditHeld < 0) vhgs::editPlace();
    g_arrangeEditHot = have ? vhgs::editAt(mx, my) : -1;
    g_arrangeHot = have && g_arrangeEditHot < 0 && !vhgs::orderAt(mx, my) ? vhgs::widgetAt(mx, my) : -1;
    const bool o = keyDownRaw('O');
    if (o && !g_arrangeO && g_arrangeHeld < 0) vhgs::orderPlaces();
    g_arrangeO = o;
    const bool r = keyDownRaw('R');
    if (r && !g_arrangeR && g_arrangeHot >= 0 && g_arrangeHeld < 0) vhgs::resetPlace(g_arrangeHot);
    g_arrangeR = r;
    // + / - (main keys or numpad): the widget under the mouse (or in hand) a size step bigger or smaller.
    const int target = g_arrangeHeld >= 0 ? g_arrangeHeld : g_arrangeHot;
    const bool plus = keyDownRaw(VK_OEM_PLUS) || keyDownRaw(VK_ADD), minus = keyDownRaw(VK_OEM_MINUS) || keyDownRaw(VK_SUBTRACT);
    if (plus && !g_arrangePlus && target >= 0) vhgs::resizeWidget(target, 1);
    if (minus && !g_arrangeMinus && target >= 0) vhgs::resizeWidget(target, -1);
    g_arrangePlus = plus;
    g_arrangeMinus = minus;
    const bool down = keyDownRaw(VK_LBUTTON);
    if (down && !g_arrangeMouse && have) {
        if (g_arrangeEditHot >= 0) {  // the panel at the widget's edge
            if (vhgs::editIsSlider(g_arrangeEditHot)) g_arrangeEditHeld = g_arrangeEditHot;
            else vhgs::editClick(g_arrangeEditHot);
        } else if (vhgs::orderAt(mx, my)) {
            vhgs::orderPlaces();
        } else if (g_arrangeHot >= 0) {
            float x, y, w, h;
            vhgs::widgetBox(g_arrangeHot, x, y, w, h);
            g_arrangeHeld = g_arrangeHot;
            g_arrangeGrabX = mx - x, g_arrangeGrabY = my - y;
            g_arrangeFromX = mx, g_arrangeFromY = my;
            g_arrangeMoved = false;
        } else {
            vhgs::g_editWidget = -1;  // a click beside everything closes the panel
        }
    }
    if (down && have && g_arrangeEditHeld >= 0) vhgs::editSlide(g_arrangeEditHeld, mx);
    if (down && have && g_arrangeHeld >= 0) {
        if (std::fabs(mx - g_arrangeFromX) + std::fabs(my - g_arrangeFromY) > 0.006f) g_arrangeMoved = true;
        if (g_arrangeMoved) vhgs::moveWidget(g_arrangeHeld, mx - g_arrangeGrabX, my - g_arrangeGrabY);
    }
    if (!down) {
        if (g_arrangeHeld >= 0 && !g_arrangeMoved) {  // a click: its panel
            vhgs::g_editWidget = g_arrangeHeld;
            vhgs::editPlace();
        }
        g_arrangeHeld = g_arrangeEditHeld = -1;
    }
    g_arrangeMouse = down;
    forgetPresses();  // no other menu key acts while arranging
}

// ---- The input step: input_layers.h decides who gets what and in which order, here is what the menu does then.
extern bool g_rdRightWasDown;  // redesign_view.inc
namespace vhmodlib { extern std::atomic<bool> g_searchOn, g_orderTyping; }  // mod_library.inc
namespace vstudio { extern std::atomic<bool> g_findActive; }  // vehicle_studio.inc
namespace wstudio { extern std::atomic<bool> g_searchOn; }    // wardrobe_studio.inc
namespace istudio { extern std::atomic<bool> g_searchOn; }    // inspect_studio.inc
namespace vhkeys { extern std::atomic<int> g_capture; }       // row_keys.inc
// Everything in the menu that letters go into, and how one leaves it. The words of a search stay. What wants an Enter, a name or a
// pattern, does not count without it, and who waits for a key hears Esc.
struct LetterField {
    bool (*on)();
    void (*leave)();
};
constexpr LetterField kLetterFields[] = {
    {[]() -> bool { return g_textEdit; }, [] { textEditKey(VK_ESCAPE, 0); }},  // a name in a row
    {[]() -> bool { return g_sigPatternEdit; }, [] { signalPatternKey(VK_ESCAPE, 0); }},
    {[]() -> bool { return g_globalSearchActive; }, [] { g_globalSearchActive = false; }},
    {[]() -> bool { return g_searchActive; }, [] { g_searchActive = false; }},  // of a catalogue
    {[]() -> bool { return vhmodlib::g_searchOn; }, [] { vhmodlib::g_searchOn = false; }},
    {[]() -> bool { return vhmodlib::g_orderTyping; }, [] { vhmodlib::g_orderTyping = false; }},
    {[]() -> bool { return vstudio::g_findActive; }, [] { vstudio::g_findActive = false; }},
    {[]() -> bool { return wstudio::g_searchOn; }, [] { wstudio::g_searchOn = false; }},
    {[]() -> bool { return istudio::g_searchOn; }, [] { istudio::g_searchOn = false; }},
    {[]() -> bool { return vhkeys::g_capture != 0; }, [] { vhkeys::onKeyDown(VK_ESCAPE, false, true); }},
    {[]() -> bool { return g_luaKeyAsk; }, [] { g_luaKeyGot = VK_ESCAPE; }},
    {[]() -> bool { return g_keyCaptureFor >= 0; }, [] { g_keyCaptureGot = VK_ESCAPE; }},
};
vinco::layers::Fields lettersInto() {
    vinco::layers::Fields into = 0;
    for (std::size_t i = 0; i < std::size(kLetterFields); ++i)
        if (kLetterFields[i].on()) into |= 1u << i;
    return into;
}
void endTyping(vinco::layers::Fields which) {
    which &= lettersInto();
    for (std::size_t i = 0; i < std::size(kLetterFields); ++i)
        if (which >> i & 1) kLetterFields[i].leave();
}
struct MenuInput final : vinco::layers::Hands {
    using Layer = vinco::layers::Layer;
    using Back = vinco::layers::Back;
    using Search = vinco::layers::Search;

    std::size_t keys() const override { return actCount; }
    long waiting(std::size_t key) const override { return key == actMenu ? 0 : g_pressed[key]; }
    void drop(std::size_t key, long presses) override { InterlockedExchangeAdd(&g_pressed[key], -presses); }
    void dropWheel() override {
        (void)overlayTakeMouseWheel();
        g_wheelRemainder = 0;
    }
    bool openPressed() override { return take(actMenu); }
    bool launcherPressed() override { return take(actLauncher); }
    bool searchPressed() override { return take(actSearch); }
    bool backPressed() override { return take(actBack); }

    bool shown() const override { return g_open; }
    void show(bool on) override { setMenuOpen(on); }
    bool inFront() const override { return gameInFront(); }
    unsigned long long now() const override { return GetTickCount64(); }
    bool arranging() const override { return g_arrange; }
    void arrange() override { handleArrangeInput(); }
    void keepPlaces() override { arrangeEnd(true); }
    vinco::layers::Open look() const override {
        const int page = currentPage();
        vinco::layers::Open open;
        open.nameDialog = g_nameDialog.open;
        open.confirm = g_confirm.open;
        open.miniBar = miniShown();
        open.miniPlays = miniPlayThrough();
        open.character = cstudio::g_open;
        open.weapon = wpstudio::g_open;
        open.vehicle = vstudio::g_open;
        open.launcher = g_hubOpen;
        open.workspace = g_workspaceOpen && isWorkspacePage(page);
        open.workspaceSearch = workspaceHasSearch(page);
        open.typing = lettersInto() != 0;
        open.results = globalSearchShown();
        open.modLibrary = vhmodlib::shown(page);
        open.deeper = g_book.way.size() > 1;
        return open;
    }
    vinco::layers::Fields fields() const override { return lettersInto(); }
    void endTyping(vinco::layers::Fields which) override { ::endTyping(which); }
    int page() const override { return currentPage(); }
    unsigned begun() const override { return g_textEditBegun; }

    vinco::layers::Mouse mouse() override {
        vinco::layers::Mouse m;
        m.down = keyDownRaw(VK_LBUTTON);  // raw: the click is hidden from the game, and from GetAsyncKeyState with it
        m.there = overlayMousePosition(&m.x, &m.y);
        return m;
    }
    void click(float x, float y) override {
        dispatchMouseClick(x, y);
        if (g_hubOpen) ::endTyping();  // the header can be clicked under the launcher, but its field is not for then
        else if (g_globalSearchActive) closeWorkspace();  // it would cover the results
    }
    void drag(float y) override {
        if (g_scrollDrag.list != SCROLL_NONE) scrollListTo(g_scrollDrag.list, g_scrollDrag.page, y);
    }
    void letGo() override { g_scrollDrag = {}; }
    void rightButton(bool acts) override {
        if (acts) rdRightClick();
        else g_rdRightWasDown = keyDownRaw(VK_RBUTTON);
    }

    void input(Layer layer) override {
        static void (*const kInput[])() = {handleNameDialogInput, handleConfirmInput, handleMiniInput, cstudio::input,     wpstudio::input,
                                           vstudio::input,        handleHubInput,     handleWorkspaceInput, handlePageInput};
        static_assert(std::size(kInput) == std::size(vinco::layers::kLayers), "one for each layer, in the order of the enum");
        kInput[static_cast<std::size_t>(layer)]();
    }
    void launcher() override {
        ::endTyping();
        g_hubOpen = !g_hubOpen;
    }
    void search(Search where) override {
        if (where == Search::ModLibrary) return vhmodlib::startSearch();
        ::endTyping();
        if (where == Search::Workspace) {
            g_searchActive = true;
        } else {
            closeWorkspace();  // one without a search of its own: it would cover the results
            g_globalSearchActive = true;
        }
    }
    bool undo(Back step) override {
        switch (step) {
            case Back::Typing: ::endTyping(); break;  // the words and what they found stay, they are the next step
            case Back::Character: cstudio::close(); break;
            case Back::Weapon: wpstudio::close(); break;
            case Back::Vehicle: vstudio::close(); break;
            case Back::Launcher: g_hubOpen = false; break;
            case Back::Workspace: leaveWorkspace(); break;
            case Back::Results: clearGlobalSearch(); break;
            case Back::ModLibrary: return vhmodlib::stepBack();
            case Back::Page:
                selectMenuPage(g_book.way[g_book.way.size() - 2]);
                closeWorkspace();  // the way back shows a catalogue's card and never opens the catalogue (Studio look)
                break;
            case Back::Menu: setMenuOpen(false); break;
        }
        return true;
    }
};
static_assert(actCount <= vinco::layers::Hands::kMost);

void handleInput() {
    if (vhkeyscreen::isOpen()) {  // it reads the keys and the mouse itself; only F4 is still the menu's
        for (int k = 0; k < actCount; ++k) if (k != actMenu) InterlockedExchange(&g_pressed[k], 0);
        if (take(actMenu)) setMenuOpen(false);
        return;
    }
    static vinco::layers::InputStep step;
    static MenuInput menu;
    const vhpanels::ByPlayer answer;  // what a row says while this runs is an answer to the player
    const ByYourHand hand(g_open);  // while it is closed no row is set in here
    step.run(menu);
}

// ---------------------------------------------------------------------------
// Control Center overlay (layout in vinco_ui.h): header with launcher, global search and logger state,
// group sidebar with the Labs block, page title + sub-page tabs, function list + inspector (or the
// dashboard / a workspace preview), workspace windows, the launcher and the confirm dialog on top.
// ---------------------------------------------------------------------------
constexpr uint32_t kBg = 0x080D16FF; // opaque bars: no translucent panel edge over the game image
constexpr uint32_t kPanel = 0x121823F0;
constexpr uint32_t kPanel2 = 0x18202DF2;
constexpr uint32_t kLine = 0x232C3AFF;
constexpr uint32_t kCyan = vhhub::kMint;  // hub accent; the name is kept for the existing page code
constexpr uint32_t kGreen = 0x57E2A5FF;
constexpr uint32_t kOn = kGreen;
constexpr uint32_t kAmber = 0xF2C56BFF;
constexpr uint32_t kText = 0xF2F5F8FF;
constexpr uint32_t kMuted = 0x8C97A8FF;
constexpr uint32_t kSelected = 0x1A2533F4;
constexpr uint32_t kDisabled = 0x5A6577FF;
static_assert(vhhub::kTopBar == kBg, "hub bars use the opaque menu base");

void addHit(float x, float y, float w, float h, int kind, int arg) {
    g_hitRegions.push_back({x, y, w, h, kind, arg});
}

std::string selectedItemDescription(int pageIndex, const MenuRow& item) {
    if (pageIndex == WEAPONS_P && (item.oneOf.at == &g_loadout || item.caption == "Give selected weapon set")) {
        const int index = std::clamp(g_loadout, 0, 3);
        return std::string(kLoadoutNames[index]) + " — " + kLoadoutDescriptions[index];
    }
    if (!item.help.empty()) return item.help;
    if (item.held.locked) return "This operation has no verified backend in the current game-build SDK. It is intentionally disabled instead of calling an unknown native.";
    if (item.onOff.at) return "Toggle this option on or off. Its value is applied by the plugin while the feature is active.";
    if (item.oneOf.at) return "Use left/right to change the value. The selected value is shown on the right of this row.";
    if (item.opens >= 0) return "Open this category to see its dedicated controls and content.";
    if (item.button.run) return "Run this action once. The result comes as a notification.";
    return "Select an item to see its details.";
}

void refreshStatusCache() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_statusCache.updatedAt < 750) return;
    g_statusCache.updatedAt = now;
    g_statusCache.vehicles = g_catalogLogger ? g_catalogLogger->Count("vehicle") : 0;
    g_statusCache.peds = g_catalogLogger ? g_catalogLogger->Count("ped") : 0;
    g_statusCache.animals = g_catalogLogger ? g_catalogLogger->Count("animal") : 0;
    const auto statusCounts = g_candidates.StatusCounts();
    g_statusCache.candidatesValidated = statusCounts[static_cast<size_t>(vhcandidates::Status::Validated)];
    g_statusCache.candidatesPending = statusCounts[0] + statusCounts[1] + statusCounts[2];
    const auto vehicleCounts = g_candidates.StatusCounts(static_cast<int>(vhcandidates::Category::Vehicle));
    g_statusCache.vehicleCandidatesValidated = vehicleCounts[static_cast<size_t>(vhcandidates::Status::Validated)];
    g_statusCache.vehicleCandidatesPending = vehicleCounts[0] + vehicleCounts[1] + vehicleCounts[2];
    g_statusCache.objects = g_catalogLogger ? g_catalogLogger->Count("object") : 0;
    g_statusCache.named = g_catalogLogger ? g_catalogLogger->ResolvedCount() : 0;
    Vehicle vehicle = myVehicle();
    g_statusCache.inVehicle = vehicle.valid() && ENTITY::DOES_ENTITY_EXIST(vehicle);
    g_statusCache.vehicleKey = 0;
    g_statusCache.vehicleName.clear();
    if (g_statusCache.inVehicle) {
        g_statusCache.vehicleKey = ENTITY::GET_ENTITY_MODEL(vehicle);
        if (g_catalogLogger)
            g_statusCache.vehicleName = g_catalogLogger->Describe("vehicle", "spawn_key64", g_statusCache.vehicleKey).name;
        if (vhperson::nameless(g_statusCache.vehicleName)) g_statusCache.vehicleName.clear();  // shown as "Unnamed model"
    }
}

std::string countText(uint64_t value) { return std::to_string(static_cast<unsigned long long>(value)); }

// vhui draws in reference pixels; hit regions and thumbnails take window fractions.
void hitRect(const vhhub::Rect& r, int kind, int arg) {
    addHit(vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h), kind, arg);
}

// Labs block (sidebar): switched-on [Lab] toggles and the number of [Lab] rows.
// Both numbers from one walk over all pages, and four times a second at most: the full screen asked for each of them in every frame.
struct LabCounts { int active = 0, rows = 0; };
const LabCounts& labCounts() {
    static LabCounts counts;
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (at && now - at < 250) return counts;
    at = now, counts = {};
    for (const MenuSheet& page : g_book.sheets)
        for (const MenuRow& item : page.rows) {
            if (!item.held.lab) continue;
            ++counts.rows;
            if (item.onOff.at && *item.onOff.at) ++counts.active;
        }
    return counts;
}
int labsActiveCount() { return labCounts().active; }
int labRowCount() { return labCounts().rows; }

int itemRightKind(const MenuRow& it) {
    if (it.read.heading) return 0;
    if (it.held.locked) return 5;
    if (it.opens >= 0) return 4;
    if (it.read.details) return 0;
    if (it.onOff.at) return 1;
    if (it.oneOf.at && !it.oneOf.texts.empty()) return 2;
    return it.button.run ? 3 : 0;
}

std::string itemValueText(const MenuRow& it) {
    if (!it.oneOf.at || it.oneOf.texts.empty()) return {};
    return it.oneOf.texts[static_cast<size_t>(std::clamp(*it.oneOf.at, 0, static_cast<int>(it.oneOf.texts.size()) - 1))];
}

vhui::RowView rowViewFor(const MenuRow& item, bool selected, bool compact) {
    vhui::RowView v;
    v.label = vhui::stripLab(item.caption);
    v.typing = takesName(item.caption);
    v.kind = itemRightKind(item);
    v.value = itemValueText(item);
    v.on = item.onOff.at && *item.onOff.at;
    v.selected = selected;
    v.disabled = item.held.locked;
    v.lab = item.held.lab;
    v.info = item.read.details;
    v.confirm = !item.held.question.empty();
    v.destructive = item.held.red;
    v.header = item.read.heading;
    // Lab rows carry the LAB badge; the sub line only says what to do while they are locked (round 20: less noise).
    if (item.held.lab && item.held.locked && !compact) v.sub = "Locked  \xC2\xB7  turn on SETTINGS > Labs to use it";
    if (!item.held.reach.empty() && !compact) {
        v.risk = true;
        v.sub = std::string(item.held.lab ? "[Lab]  \xC2\xB7  " : "") + "Can change the rest of the game - back up the save";
    }
    return v;
}

// One function row, drawn by vhui; the clicks are registered on the same rectangles. A click on the row
// only selects it (inspector on the right); only the control itself acts: the switch, the value arrows,
// the RUN button. Links and info rows open from anywhere on the row.
void drawItemRow(const vhhub::Rect& row, const MenuRow& item, bool selected, int rowKind, int controlKind, int arg,
                 const char* path = nullptr, bool compact = false) {
    vhui::RowView view = rowViewFor(item, selected, compact);
    if (path) view.path = path;
    vhui::drawRow(row, view);
    if (item.read.heading) return;  // a heading has no hit region
    const int kind = view.kind;
    const float controlW = vhui::listRowControlWidth(kind);
    const bool wholeRowActs = kind == 4 || (kind == 0 && item.read.details);
    hitRect(row, wholeRowActs ? controlKind : rowKind, arg);
    if (!wholeRowActs && controlW > 0.f)  // value control: left half steps back, right half forward
        hitRect(vhui::rowControlRect(row, kind), controlKind, arg);
}

vhui::InspectorView inspectorFor(int pageIndex, const MenuRow& item, int position, int count) {
    vhui::InspectorView v;
    v.title = vhui::stripLab(item.caption);
    v.typing = takesName(item.caption);
    v.description = selectedItemDescription(pageIndex, item);
    v.lab = item.held.lab;
    v.labsOn = g_labsEnabled;
    v.confirm = !item.held.question.empty();
    v.destructive = item.held.red;
    v.risk = item.held.reach;
    switch (itemRightKind(item)) {
        case 1:
            v.state = *item.onOff.at ? "STATUS ON" : "STATUS OFF";
            v.stateColour = *item.onOff.at ? vhui::kMint : vhui::kMuted;
            break;
        case 2:
            v.state = "READY";
            v.stateColour = vhui::kGreen;
            v.value = itemValueText(item);
            break;
        case 3: v.state = "READY"; v.stateColour = vhui::kGreen; break;
        case 4: v.state = "OPENS PAGE"; v.stateColour = vhui::kBlue; break;
        case 5:
            v.state = item.held.lab ? "EXPERIMENTAL \xC2\xB7 LOCKED" : "UNAVAILABLE";
            v.stateColour = vhui::kAmber;
            break;
        default: v.state = item.read.details ? "INFO" : "READ ONLY"; break;
    }
    v.interaction.push_back("Click the control on the right to apply; click the row to inspect.");
    v.interaction.push_back(item.oneOf.at ? "NUM 4/6 change the value  \xC2\xB7  NUM 5 next value"
                                       : "NUM 8/2 move  \xC2\xB7  NUM 5 apply  \xC2\xB7  WHEEL scroll");
    v.footer = vhui::upper(std::string(pageTabLabel(pageIndex))) + "  \xC2\xB7  ROW " + std::to_string(position + 1) +
               " OF " + std::to_string(count);
    return v;
}

std::string listFooter(int first, int shown, int count) {
    std::string text = "SHOWING " + std::to_string(count ? first + 1 : 0) + "-" + std::to_string(first + shown) + " OF " +
                       std::to_string(count);
    return count > shown ? "SCROLL TO VIEW MORE  \xC2\xB7  " + text : text;
}

// Control center: function list of the active page on the left, control inspector on the right.
void drawGenericPage(int activePage) {
    MenuSheet& page = g_book.sheets[static_cast<size_t>(activePage)];
    const int count = static_cast<int>(page.rows.size());
    int& cur = g_book.chosen[activePage];
    cur = std::clamp(cur, 0, std::max(0, count - 1));
    if (count > 0) cur = skipHeadings(page, cur, 1);
    const int shown = std::min(count, vhui::kRowsVisible);
    const int first = std::max(0, std::min(cur - shown / 2, count - shown));
    vhui::drawListPanel("Functions", listFooter(first, shown, count));
    for (int slot = 0; slot < shown; ++slot) {
        const int i = first + slot;
        drawItemRow(vhui::rowRect(slot), page.rows[static_cast<size_t>(i)], i == cur, HIT_OPTION_SELECT, HIT_OPTION, i);
    }
    vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_PAGE);
    if (count > 0)
        vhui::drawInspector(vhui::inspectorPanel(), inspectorFor(activePage, page.rows[static_cast<size_t>(cur)], cur, count));
}

// Global search results: rows from every page ("Page > row") with their own controls.
void drawSearchResults() {
    const int count = static_cast<int>(g_searchResults.size());
    int& cur = g_searchCursor;
    cur = std::clamp(cur, 0, std::max(0, count - 1));
    const int shown = std::min(count, vhui::kRowsVisible);
    const int first = std::max(0, std::min(cur - shown / 2, count - shown));
    vhui::drawListPanel("Results", listFooter(first, shown, count));
    if (count == 0) {
        const std::string query = globalSearchQuery();
        vhhub::T(query.empty() ? "Type to search every function on every page." : "No function matches \"" + query + "\".",
                 vhui::kContentX + 18, vhui::kRowsTop + 8, 15, vhui::kMuted);
        return;
    }
    for (int slot = 0; slot < shown; ++slot) {
        const int index = first + slot;
        const std::pair<int, int> result = g_searchResults[static_cast<size_t>(index)];
        const MenuRow* item = vhlist::resultRow(g_book.sheets, result);
        if (!item) continue;
        drawItemRow(vhui::rowRect(slot), *item, index == cur, HIT_SEARCH_ROW, HIT_SEARCH_OPTION, index,
                    static_cast<size_t>(index) < g_searchPaths.size() ? g_searchPaths[static_cast<size_t>(index)].c_str()
                                                                     : pageTabLabel(result.first));
    }
    vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_SEARCH);
    const std::pair<int, int> selected = g_searchResults[static_cast<size_t>(cur)];
    const MenuRow* item = vhlist::resultRow(g_book.sheets, selected);
    if (!item) return;
    const vhhub::Rect panel = vhui::inspectorPanel();
    vhui::drawInspector(panel, inspectorFor(selected.first, *item, selected.second,
                                            static_cast<int>(g_book.sheets[static_cast<size_t>(selected.first)].rows.size())));
    const vhhub::Rect go{panel.x + panel.w - 24 - 180, panel.y + panel.h - 64, 180, 40};
    vhui::button(go, "GO TO PAGE  \xE2\x80\xBA", vhui::kOutline, 12.5f);
    hitRect(go, HIT_NAV, selected.first);
}

// Compact switch list inside the Logger and Signal Recorder workspaces (window fractions).
void drawCompactList(int activePage, float x, float y, float w, float h, int maxRows) {
    MenuSheet& page = g_book.sheets[static_cast<size_t>(activePage)];
    const int count = static_cast<int>(page.rows.size());
    if (count <= 0) return;
    int& cur = g_book.chosen[activePage];
    cur = std::clamp(cur, 0, count - 1);
    const float X = x * vhhub::kRefW, Y = y * vhhub::kRefH, W = w * vhhub::kRefW, H = h * vhhub::kRefH;
    const float pitch = std::min(54.f, (H - 30.f) / static_cast<float>(std::max(1, maxRows)));
    const int shown = std::min(count, maxRows);
    const int first = std::max(0, std::min(cur - shown / 2, count - shown));
    for (int i = first; i < first + shown; ++i) {
        const vhhub::Rect row{X, Y + (i - first) * pitch, W - (count > shown ? 12.f : 0.f), pitch - 6.f};
        drawItemRow(row, page.rows[static_cast<size_t>(i)], i == cur, HIT_OPTION_SELECT, HIT_OPTION, i, nullptr, true);
    }
    if (count > shown) {
        const float trackH = shown * pitch - 6.f, thumbH = std::max(20.f, trackH * shown / count);
        vhhub::softR({X + W - 6, Y, 4, trackH}, vhui::kTrack, 2);
        vhhub::softR({X + W - 6, Y + (trackH - thumbH) * first / std::max(1, count - shown), 4, thumbH}, vhui::kMuted, 2);
    }
    const MenuRow& selected = page.rows[static_cast<size_t>(cur)];
    vhhub::T(vhhub::cutTo(selectedItemDescription(activePage, selected), 13, W - 8), X + 4, Y + shown * pitch + 2, 13,
             selected.held.locked ? vhui::kAmber : vhui::kMuted);
}

void drawMainDashboard() {
    refreshStatusCache();
    const auto& c = g_statusCache;
    g_homeFocus = std::clamp(g_homeFocus, 0, kHomeTileCount - 1);
    char line[128];
    vhui::Metric m[vhui::kMetricCount];
    snprintf(line, sizeof(line), "scan #%llu  \xC2\xB7  %.2f ms", static_cast<unsigned long long>(g_scanPassCount),
             static_cast<double>(g_lastScanDurationUs) / 1000.0);
    m[0] = {"Discovery logger", !g_loggerReady ? "N/A" : g_loggerToggle ? "ON" : "OFF",
            !g_loggerReady ? "unavailable" : g_loggerToggle ? std::string(line) : "no scan natives called",
            !g_loggerReady ? vhui::kAmber : g_loggerToggle ? vhui::kGreen : vhui::kMuted};
    const int labsActive = labsActiveCount();
    m[1] = {"Labs", g_labsEnabled ? "EXPERIMENTAL" : "OFF",
            g_labsEnabled ? std::to_string(labsActive) + " active  \xC2\xB7  " + std::to_string(labRowCount()) + " lab rows"
                          : "all lab rows locked",
            g_labsEnabled ? vhui::kAmber : vhui::kGreen};
    snprintf(line, sizeof(line), "0x%016llX", static_cast<unsigned long long>(c.vehicleKey));
    m[2] = {"Vehicle", c.inVehicle ? c.vehicleName.empty() ? std::string("Unnamed model") : c.vehicleName : "On foot", c.inVehicle ? std::string(line) : "no vehicle",
            vhui::kBlue};
    m[3] = {"Libraries", countText(c.vehicles + c.peds + c.animals + c.objects) + " models",
            "veh " + countText(c.vehicles) + "  npc " + countText(c.peds) + "  ani " + countText(c.animals) + "  prop " +
                countText(c.objects),
            vhui::kMint};
    m[4] = {"Candidates", countText(c.candidatesValidated) + " ready", countText(c.candidatesPending) + " pending",
            c.candidatesValidated ? vhui::kAmber : vhui::kMuted};
    const unsigned build = getGameVersion();
    m[5] = {"Game build", vhcompat::find(build) ? "Scarlett 1.0.2.1" : std::to_string(build),
            vhcompat::find(build) ? "verified build" : "unknown build: checks refuse writes",
            vhcompat::find(build) ? vhui::kMuted : vhui::kRed};
    for (int i = 0; i < vhui::kMetricCount; ++i) {
        const vhhub::Rect r = vhui::metricRect(i);
        vhui::drawMetric(r, m[i], g_homeFocus == i);
        hitRect(r, HIT_HOME_TILE, i);
    }
    vhui::kicker("Quick toggles", vhui::kContentX, 294);
    for (int i = 0; i < vhui::kToggleCount; ++i) {
        const int index = vhui::kMetricCount + i;
        const vhhub::Rect r = vhui::toggleTileRect(i);
        vhui::drawToggleTile(r, kHomeToggles[i].title, kHomeToggles[i].area, *kHomeToggles[i].flag, g_homeFocus == index);
        hitRect(r, HIT_HOME_TILE, index);
    }
    vhui::kicker("Quick access", vhui::kContentX, 398);
    for (int i = 0; i < vhui::kQuickCount; ++i) {
        const int index = vhui::kMetricCount + vhui::kToggleCount + i;
        const HomeLink& link = kHomeQuick[i];
        const std::string sub = link.page < 0 ? std::string("6 workspaces")
                                              : std::string(link.group) + "  \xC2\xB7  " +
                                                    countText(g_book.sheets[static_cast<size_t>(link.page)].rows.size()) + " functions";
        const vhhub::Rect r = vhui::quickTileRect(i);
        vhui::drawQuickTile(r, link.badge, link.title, sub, g_homeFocus == index);
        hitRect(r, HIT_HOME_TILE, index);
    }
    std::vector<vhui::ActivityLine> lines;
    {
        std::lock_guard<std::mutex> lock(g_activityLock);
        for (const auto& entry : g_activity) {
            if (lines.size() >= 12) break;
            lines.push_back({entry.stamp, entry.text});
        }
    }
    vhui::drawActivity(vhui::activityRect(), lines);
}

// Control center card for a page that opens as a workspace.
void drawWorkspacePreviewFor(int page) {
    refreshStatusCache();
    const auto& c = g_statusCache;
    std::string title = g_book.sheets[static_cast<size_t>(page)].heading, desc;
    std::vector<std::string> facts;
    if (page == VEHICLE_HANGAR_P) {
        desc = "Your vehicle library: the vehicles you accepted from the Discovery Centre, as cards with preview images, "
               "search and filters. The Vehicle finder on the left shows the validated vehicle candidates and accepts "
               "them. Spawning stays locked until SETTINGS > Labs > Enable experimental library spawning.";
        facts = {countText(c.vehicles) + " vehicles in the Hangar",
                 countText(c.vehicleCandidatesValidated) + " validated in the Vehicle finder",
                 "Filters: all, named, unresolved", "Name and class models yourself (NUM .)"};
    } else if (isLibraryPage(page)) {
        title = "Model Database";
        desc = "NPC, animal and prop models found by the logger, in one database with categories. The player model is "
               "never imported as an NPC; nothing is imported automatically.";
        facts = {countText(c.peds) + " NPC models", countText(c.animals) + " animal models", countText(c.objects) + " prop models",
                 countText(c.named) + " models with a name"};
    } else if (page == CLOTHING_LIBRARY_P) {
        if (!g_clothesLoaded) rebuildClothingFilter();
        desc = "Every clothing item of the game by category - glasses, crop tops, shoes, jewellery and more - with "
               "search and an inspector (colour, for whom). The wardrobe studio puts a piece on; ADD TO WARDROBE [LAB] keeps it.";
        facts = {countText(g_clothes.size()) + " clothing items", countText(g_clothCategories.size()) + " categories",
                 "Pictures: atlas type 'clothing'", "Source: the running game"};
    } else if (page == WEAPON_LIBRARY_P) {
        desc = "All weapon entries by category, with search and an inspector. Equip works for weapons you own; a single "
               "grant is a [Lab] feature.";
        facts = {countText(libraryWeapons().size()) + " weapon entries", countText(weaponCategories().size()) + " categories",
                 "EQUIP IF OWNED", g_labsEnabled ? "GIVE [LAB] unlocked" : "GIVE [LAB] locked (Labs OFF)"};
    } else if (page == CANDIDATES_P) {
        title = "Discovery Centre";
        desc = "Models the logger has seen but not yet in a library. Review them, accept the validated ones into a "
               "library or reject them.";
        facts = {countText(c.candidatesValidated) + " validated", countText(c.candidatesPending) + " pending",
                 "Filters by category and status", "Accept one or all validated"};
    } else if (page == LOGGER_P) {
        desc = "Switches, scan interval and thresholds of the Discovery Logger, with the full diagnostics of the last scan.";
        facts = {!g_loggerReady ? "Logger unavailable" : g_loggerToggle ? "Logger ON" : "Logger OFF",
                 std::string("Interval ") + kScanIntervalNames[g_scanIntervalIndex], "Scan #" + countText(g_scanPassCount),
                 "Bounded: 48 peds + 48 vehicles, aimed props"};
    } else {
        desc = "Records native calls, scans, entity and menu events into a rotating log, with a live view.";
        facts = {g_signalsEnabled ? "Recording ON" : "Recording OFF", "Native tracer with presets or a custom pattern",
                 "Sources: natives, scans, entities, menu, faults"};
    }
    vhui::drawWorkspacePreview(title, desc, facts, addHit, HIT_WORKSPACE_OPEN, page);
}

// A page of the picture library in the data folder, as createTexture takes it.
std::string thumbPageFile(const std::string& type, int page) { return utf8Path(vhfolders::inside(g_thumbDirectory, vhthumbs::AtlasIndex::PageFile(type, page))); }

// One atlas tile, if the index has one for this model and its page is loaded; false otherwise (nothing drawn).
bool drawAtlasTile(const std::string& type, const std::string& kind, const std::string& hash, float x, float y, float w,
                   float h) {
    vhthumbs::TileRef ref;
    if (!g_thumbIndex.Find(type, kind, hash, ref)) return false;
    const int texture = g_thumbPages.Acquire(thumbPageFile(type, ref.page));
    if (texture < 0) return false;
    const vhthumbs::SourceRect src = vhthumbs::tileRect(ref.tile);
    vinco::draw::image(texture, {x, y, w, h}, {src.x, src.y, src.w, src.h});
    return true;
}
bool drawAtlasTile(const std::string& type, const std::string& kind, const std::string& hash, const vhhub::Rect& r) {
    return drawAtlasTile(type, kind, hash, vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h));
}

void drawThumbnail(const vhcatalog::ModelRecord& record, float x, float y, float w, float h) {
    if (drawAtlasTile(record.entity_type, record.model_id_kind, record.model_hash, x, y, w, h)) return;
    vhtheme::rect(x, y, w, h, 0x0C121BFF);
    vhtheme::rect(x, y, w, 0.001f, kLine);
    vhtheme::rect(x, y + h - 0.001f, w, 0.001f, kLine);
    vhtheme::text("NO PREVIEW", x + w * 0.5f, y + h * 0.5f - 0.006f, 0.0072f, kDisabled, 1);
}

void drawThumbnail(const vhcatalog::ModelRecord& record, const vhhub::Rect& r) {
    drawThumbnail(record, vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h));
}

bool isPlayerModel(int page, const vhcatalog::ModelRecord& record) {
    const uint64_t key = record.model_id_kind == "spawn_key64" ? parseModelKey(record.model_hash) : 0;
    return (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P) && key && (key == g_lastPlayerModel || key == g_lastSecondaryModel || g_candidates.IsPlayerModel(key));
}

#include "catalogue_view.inc"

uint32_t verdictColor(vhdiscovery::ScanVerdict v) {
    if (v == vhdiscovery::ScanVerdict::Ok) return kGreen;
    if (v == vhdiscovery::ScanVerdict::NotRun) return kMuted;
    return kAmber;
}

// Discovery Logger: the settings list on top, the full diagnostics of the last scan below.
uint32_t signalColor(uint32_t source) {
    switch (source) {
        case vhsignals::kNatives: return 0x48D6F0FF;
        case vhsignals::kDiscovery: return kCyan;
        case vhsignals::kEntities: return 0xB6E05AFF;
        case vhsignals::kMenu: return kMuted;
        case vhsignals::kFaults: return 0xFF6B6BFF;
        default: return kAmber;
    }
}

// Signals page: switches on top (compact list), live view of the newest events below.
void drawSignalsPage(float x, float y, float w, float h) {
    const float listH = 0.262f;
    drawCompactList(SIGNALS_P, x, y, w, listH, 7);
    const float py = y + listH + 0.012f, ph = h - listH - 0.012f;
    vhtheme::rect(x + 0.012f, py, w - 0.024f, ph, kPanel2);
    const float left = x + 0.025f;
    char line[256];
    const vhsignals::Stats st = g_signals ? g_signals->GetStats() : vhsignals::Stats{};
    snprintf(line, sizeof(line), "LIVE  |  %s  |  recorded %llu  written %llu  dropped %llu  |  log %.1f KB  rotations %llu%s",
             g_signalsEnabled ? "RECORDING" : "OFF", static_cast<unsigned long long>(st.recorded),
             static_cast<unsigned long long>(st.written), static_cast<unsigned long long>(st.droppedPending),
             static_cast<double>(st.bytesWritten) / 1024.0, static_cast<unsigned long long>(st.rotations),
             st.writeErrors ? "  |  WRITE ERRORS" : "");
    vhtheme::text(line, left, py + 0.010f, 0.0100f, g_signalsEnabled ? kGreen : kMuted, 0);

    char trace[200] = {};
    vhTraceStatus(trace, sizeof(trace));
    std::string pattern;
    bool editing;
    {
        std::lock_guard<std::mutex> lock(g_sigPatternLock);
        pattern = g_sigPattern;
        editing = g_sigPatternEdit;
    }
    snprintf(line, sizeof(line), "Tracer: %s  |  target: %s  |  sources: %s", trace,
             g_sigPresetIndex > 0 ? kSigPresets[std::clamp(g_sigPresetIndex, 1, 4)] : "custom pattern",
             vhsignals::Recorder::SourceList(sigSourceMask()).c_str());
    vhtheme::text(cutShare(line, 0.0090f, w - 0.040f), left, py + 0.032f, 0.0090f, kMuted, 0);
    // Custom pattern field (typing: keyboard, Enter keeps, Esc restores).
    const float fieldY = py + 0.052f, fieldW = 0.22f;
    vhtheme::rect(left, fieldY, fieldW, 0.026f, editing ? 0x1C3342F4 : 0x182437F4);
    if (editing) vhtheme::rect(left, fieldY + 0.024f, fieldW, 0.002f, kCyan);
    vhtheme::text(pattern.empty() && !editing ? vhlang::shown("custom pattern (empty)") : vhlang::Shown{pattern + (editing ? "|" : "")},
             left + 0.006f, fieldY + 0.005f, 0.0095f, pattern.empty() ? kDisabled : kText, 0);
    vhtheme::text(editing ? "typing: letters, digits, _ and *  \xC2\xB7  ENTER keep  \xC2\xB7  ESC restore"
                     : "custom pattern: NAME, PREFIX* or 0x<id>  (row 'Type custom pattern')",
             left + fieldW + 0.010f, fieldY + 0.006f, 0.0085f, editing ? kCyan : kDisabled, 0);

    const float listTop = fieldY + 0.038f, step = 0.0172f;
    const int rows = std::max(1, static_cast<int>((py + ph - 0.010f - listTop) / step));
    const auto events = g_signals ? g_signals->Recent(static_cast<size_t>(rows)) : std::vector<vhsignals::Event>{};
    if (events.empty()) {
        vhtheme::text(g_signalsEnabled ? "No events yet." : "Recording is OFF: nothing is recorded or written.", left, listTop,
                 0.0095f, kMuted, 0);
        return;
    }
    float ly = listTop;
    for (const auto& e : events) {
        vhtheme::text(e.stamp.c_str(), left, ly, 0.0085f, kDisabled, 0);
        vhtheme::text(vhsignals::sourceTag(e.source), left + 0.060f, ly, 0.0085f, signalColor(e.source), 0);
        vhtheme::text(cutShare(e.text, 0.0085f, w - 0.138f), left + 0.098f, ly, 0.0085f, kText, 0);
        ly += step;
    }
}

void drawLoggerPage(float x, float y, float w, float h) {
    const float listH = 0.262f;  // 7 compact rows; leaves room for raw diagnostics above the footer
    drawCompactList(LOGGER_P, x, y, w, listH, 7);

    const float py = y + listH + 0.012f, ph = h - listH - 0.012f;
    vhtheme::rect(x + 0.012f, py, w - 0.024f, ph, kPanel2);
    const float left = x + 0.025f;
    char line[200];
    snprintf(line, sizeof(line), "LAST SCAN #%llu  |  %.2f ms  |  %s  |  %s",
             static_cast<unsigned long long>(g_scanPassCount), static_cast<double>(g_lastScanDurationUs) / 1000.0,
             kScanIntervalNames[g_scanIntervalIndex], vhdiscovery::layoutByIndex(g_layoutIndex).name);
    vhtheme::text(line, left, py + 0.010f, 0.0100f, kCyan, 0);
    if (!g_loggerToggle) {
        vhtheme::text("Logger is OFF: no scanner natives are called. Turn it ON to see diagnostics.", left, py + 0.034f,
                 0.0100f, kMuted, 0);
    }
    const auto pedVerdict = vhdiscovery::verdictFor(g_diagPeds, true);
    const auto vehVerdict = vhdiscovery::verdictFor(g_diagVehicles, false);
    snprintf(line, sizeof(line), "NPC scan: %s", vhdiscovery::verdictText(pedVerdict));
    vhtheme::text(line, left, py + 0.056f, 0.0100f, verdictColor(pedVerdict), 0);
    snprintf(line, sizeof(line), "Vehicle scan: %s", vhdiscovery::verdictText(vehVerdict));
    vhtheme::text(line, left, py + 0.076f, 0.0100f, verdictColor(vehVerdict), 0);

    // Table: label | GET_PED_NEARBY_PEDS | GET_PED_NEARBY_VEHICLES
    const float col1 = x + w * 0.46f, col2 = x + w * 0.74f;
    float ty = py + 0.102f;
    const float step = 0.0178f;
    vhtheme::text("NEARBY PEDS", col1, ty, 0.0085f, kCyan, 0);
    vhtheme::text("NEARBY VEHICLES", col2, ty, 0.0085f, kCyan, 0);
    ty += step;
    auto row = [&](const char* label, const std::string& a, const std::string& b, uint32_t color = kText) {
        vhtheme::text(label, left, ty, 0.0088f, kMuted, 0);
        vhtheme::text(a.c_str(), col1, ty, 0.0088f, color, 0);
        vhtheme::text(b.c_str(), col2, ty, 0.0088f, color, 0);
        ty += step;
    };
    auto num = [](uint64_t v) { return std::to_string(v); };
    auto hex = [](uint64_t v, bool changed) {
        char b[32];
        snprintf(b, sizeof(b), "0x%llX%s", static_cast<unsigned long long>(v), changed ? " (written)" : "");
        return std::string(b);
    };
    const auto& P = g_diagPeds;
    const auto& V = g_diagVehicles;
    row("Native calls (session)", num(P.callsTotal), num(V.callsTotal));
    row("Buffer capacity (entries)", num(P.capacity), num(V.capacity));
    row("Header cell 0 (raw)", hex(P.header0, P.header0Changed), hex(V.header0, V.header0Changed));
    row("Header cell 1 (raw)", hex(P.header1, P.header1Changed), hex(V.header1, V.header1Changed));
    row("Return cell 0 (raw)", hex(P.ret0, false), hex(V.ret0, false));
    row("Changed cells / past capacity", num(P.changedCells) + " / " + num(P.changedBeyond),
        num(V.changedCells) + " / " + num(V.changedBeyond));
    row("Decoded entities", num(P.decoded), num(V.decoded));
    row("Valid handles (exist)", num(P.validHandles), num(V.validHandles));
    row("Valid type", num(P.validType), num(V.validType));
    row("Players / NPC / Animals", num(P.players) + " / " + num(P.npcs) + " / " + num(P.animals),
        "vehicles " + num(V.vehicles));
    row("Duplicates", num(P.duplicates), num(V.duplicates));
    row("New model keys", num(P.newModelKeys), num(V.newModelKeys));
    char faultP[24], faultV[24];
    snprintf(faultP, sizeof(faultP), "%u%s", P.errors, P.fault ? " FAULT" : "");
    snprintf(faultV, sizeof(faultV), "%u%s", V.errors, V.fault ? " FAULT" : "");
    row("Errors", faultP, faultV, P.errors || V.errors ? kAmber : kText);
    snprintf(line, sizeof(line), "Other sources: current vehicle %u, aimed %u (props %u), sweep hits %u (props %u), errors %u  |  player model 0x%016llX",
             g_diagOther.currentVehicle, g_diagOther.aimed, g_diagOther.aimedProps, g_diagOther.sweepHits,
             g_diagOther.sweepProps, g_diagOther.errors,
             static_cast<unsigned long long>(g_lastPlayerModel));
    vhtheme::text(line, left, ty + 0.002f, 0.0085f, kMuted, 0);
    ty += step;
    vhtheme::text((std::string("Probe: ") + g_probeSummary).c_str(), left, ty + 0.002f, 0.0085f,
             g_probeRan ? kAmber : kMuted, 0);
    ty += step;
    if (g_rawDiagnostics) {
        vhtheme::text(("raw P: " + hexCells(P.rawCells, std::min<uint32_t>(P.rawCellCount, 6))).c_str(), left, ty + 0.002f,
                 0.0080f, kMuted, 0);
        ty += step * 0.9f;
        vhtheme::text(("raw V: " + hexCells(V.rawCells, std::min<uint32_t>(V.rawCellCount, 6))).c_str(), left, ty + 0.002f,
                 0.0080f, kMuted, 0);
    }
}

// Discovery Candidates: filters, a list, and the controlled import.
void drawCandidatePage(float x, float y, float w, float h) {
    float chipX = x + 0.014f;
    const float chipY = y + 0.010f;
    for (int i = 0; i < 5; ++i) {
        const float chipW = 0.068f;
        const bool on = g_candidateCategoryFilter == i - 1;
        vhtheme::rect(chipX, chipY, chipW, 0.030f, on ? kSelected : 0x1C2838F4);
        vhtheme::text(kCandidateCategoryFilters[i], chipX + chipW * 0.5f, chipY + 0.008f, 0.0088f, on ? kCyan : kMuted, 1);
        addHit(chipX, chipY, chipW, 0.030f, HIT_CAND_FILTER, i);
        chipX += chipW + 0.006f;
    }
    chipX = x + 0.014f;
    const float chip2Y = chipY + 0.038f;
    for (int i = 0; i < 5; ++i) {
        const float chipW = 0.078f;
        const bool on = g_candidateStatusFilter == i;
        vhtheme::rect(chipX, chip2Y, chipW, 0.030f, on ? kSelected : 0x1C2838F4);
        vhtheme::text(kCandidateStatusFilters[i], chipX + chipW * 0.5f, chip2Y + 0.008f, 0.0085f, on ? kCyan : kMuted, 1);
        addHit(chipX, chip2Y, chipW, 0.030f, HIT_CAND_FILTER, 10 + i);
        chipX += chipW + 0.006f;
    }
    const auto counts = g_candidates.StatusCounts(g_candidateCategoryFilter);
    char text[200];
    snprintf(text, sizeof(text), "new %llu  obs %llu  rep %llu  valid %llu  acc %llu  rej %llu",
             static_cast<unsigned long long>(counts[0]), static_cast<unsigned long long>(counts[1]),
             static_cast<unsigned long long>(counts[2]), static_cast<unsigned long long>(counts[3]),
             static_cast<unsigned long long>(counts[4]), static_cast<unsigned long long>(counts[5]));
    vhtheme::text(text, x + w - 0.014f, chip2Y + 0.009f, 0.0088f, kMuted, 2);

    const auto thresholds = g_candidates.GetThresholds();
    const float listY = chip2Y + 0.044f;
    const int rows = 12;
    const float rowH = 0.031f;
    const int n = static_cast<int>(g_candidateView.size());
    const int first = std::max(0, std::min(g_candidateSelection - rows / 2, n - rows));
    for (int r = 0; r < rows; ++r) {
        const int index = first + r;
        const float ry = listY + r * rowH;
        if (index >= n) break;
        const auto& c = g_candidateView[static_cast<size_t>(index)];
        const bool selected = index == g_candidateSelection;
        vhtheme::rect(x + 0.012f, ry, w - 0.024f, rowH - 0.003f, selected ? kSelected : 0x142132F0);
        const uint32_t statusColor = c.status == vhcandidates::Status::Validated ? kGreen
                                   : c.status == vhcandidates::Status::Accepted ? kCyan
                                   : c.status == vhcandidates::Status::Rejected ? kDisabled : kAmber;
        vhtheme::text(vhcandidates::statusName(c.status), x + 0.020f, ry + 0.008f, 0.0088f, statusColor, 0);
        vhtheme::text(vhcandidates::categoryName(c.category), x + 0.085f, ry + 0.008f, 0.0088f, kMuted, 0);
        const auto shown = g_catalogLogger
                               ? g_catalogLogger->Describe(vhcandidates::categoryLibraryType(c.category), "spawn_key64", c.modelKey)
                               : vhcatalog::ModelDisplay{c.name};
        snprintf(text, sizeof(text), "%llu passes  %llu seen  %u ind  %d%%", static_cast<unsigned long long>(c.passes),
                 static_cast<unsigned long long>(c.sightings), c.distinctEntities, c.confidence(thresholds));
        vhtheme::text(text, x + w - 0.020f, ry + 0.008f, 0.0088f, c.conflicts ? kAmber : kMuted, 2);
        const float facts = vhfont::width(text, 0.0088f * vhhub::kRefH) / vhhub::kRefW;
        vhtheme::text(cutShare(shown.name, 0.0092f, w - 0.020f - facts - 0.010f - 0.135f), x + 0.135f, ry + 0.008f, 0.0092f, selected ? kText : kMuted, 0);
        addHit(x + 0.012f, ry, w - 0.024f, rowH - 0.003f, HIT_CAND_ROW, index);
    }
    if (n == 0) {
        vhtheme::text("No candidates for this filter. Turn the Discovery Logger ON and explore.", x + 0.020f, listY + 0.010f,
                 0.0105f, kMuted, 0);
    }

    // Details and actions.
    const float detailY = y + h - 0.150f;
    vhtheme::rect(x + 0.012f, detailY, w - 0.024f, 0.140f, kPanel2);
    const vhcandidates::Candidate* c = selectedCandidate();
    const float bx = x + w - 0.180f, bw = 0.160f, bh = 0.026f;
    const char* labels[4] = {"ACCEPT -> LIBRARY", "REJECT", "REOPEN", "ACCEPT ALL VALIDATED"};
    const uint32_t colors[4] = {0x145D53FF, 0x5A2C2CFF, 0x344052FF, 0x1C3342F4};
    for (int i = 0; i < 4; ++i) {
        const float by = detailY + 0.008f + i * (bh + 0.006f);
        vhtheme::rect(bx, by, bw, bh, colors[i]);
        vhtheme::text(labels[i], bx + bw * 0.5f, by + 0.007f, 0.0085f, i == 0 ? kGreen : i == 1 ? kAmber : kText, 1);
        addHit(bx, by, bw, bh, HIT_CAND_ACTION, i);
    }
    if (!c) {
        vhtheme::text("Select a candidate. Validated models can be imported one by one or in bulk.", x + 0.025f,
                 detailY + 0.016f, 0.0100f, kMuted, 0);
        return;
    }
    const char* libraryType = vhcandidates::categoryLibraryType(c->category);
    const auto shown = g_catalogLogger ? g_catalogLogger->Describe(libraryType, "spawn_key64", c->modelKey)
                                       : vhcatalog::ModelDisplay{c->name};
    // Atlas picture of the selected candidate (16:9 on a 16:9 screen); player models never show one.
    const float imgX = x + 0.020f, imgY = detailY + 0.008f, imgH = 0.124f, imgW = imgH;
    const bool playerModel = g_candidates.IsPlayerModel(c->modelKey);
    if (playerModel || !drawAtlasTile(libraryType, "spawn_key64", vhcandidates::formatKey(c->modelKey), imgX, imgY, imgW, imgH)) {
        vhtheme::rect(imgX, imgY, imgW, imgH, 0x0C121BFF);
        vhtheme::text(playerModel ? "PLAYER" : "NO PREVIEW", imgX + imgW * 0.5f, imgY + imgH * 0.5f - 0.006f, 0.0072f, kDisabled, 1);
    }
    const float tx = imgX + imgW + 0.012f, most = bx - 0.010f - tx;  // up to the buttons
    vhtheme::text(cutShare(shown.name, 0.0125f, most), tx, detailY + 0.012f, 0.0125f, kText, 0);
    snprintf(text, sizeof(text), "%s  |  %s  |  library type '%s'", vhcandidates::formatKey(c->modelKey).c_str(),
             vhcandidates::categoryName(c->category), libraryType);
    vhtheme::text(text, tx, detailY + 0.040f, 0.0092f, kCyan, 0);
    snprintf(text, sizeof(text), "%s  |  confidence %d%%  |  conflicts %u  |  source %s", vhcandidates::statusName(c->status),
             c->confidence(thresholds), c->conflicts, c->source.c_str());
    vhtheme::text(text, tx, detailY + 0.062f, 0.0090f, kMuted, 0);
    snprintf(text, sizeof(text), "%s%sfirst %s  last %s", shown.traits.empty() ? "" : "Traits (auto): ",
             shown.traits.empty() ? "" : (shown.traits + "  |  ").c_str(), c->firstSeenUtc.c_str(), c->lastSeenUtc.c_str());
    vhtheme::text(cutShare(text, 0.0085f, most), tx, detailY + 0.084f, 0.0085f, kMuted, 0);
    snprintf(text, sizeof(text), "Validated after %u passes, %u individual(s). %s", thresholds.validatedPasses,
             thresholds.validatedDistinctEntities, c->note.empty() ? "" : ("Note: " + c->note).c_str());
    vhtheme::text(cutShare(text, 0.0085f, most), tx, detailY + 0.106f, 0.0085f, c->note.empty() ? kMuted : kAmber, 0);
    vhtheme::text("NUM 5 accept  \xC2\xB7  NUM . reject  \xC2\xB7  NUM 4/6 category", tx, detailY + 0.124f, 0.0080f, kDisabled, 0);
}

uint32_t swatchRgb(const std::string& s) {
    if (s.size() == 7 && s[0] == '#') return static_cast<uint32_t>(std::strtoul(s.c_str() + 1, nullptr, 16));
    return 0x3A4456;
}
// Clothing Library workspace: categories (compact column), 3 x 3 cards, inspector. Without an atlas tile the card
// shows the item's own colour (swatch).
void drawClothingLibrary() {
    if (!g_clothesLoaded) rebuildClothingFilter();
    const auto& visible = g_visibleClothes;
    const int n = static_cast<int>(visible.size());
    g_clothSelection = std::clamp(g_clothSelection, 0, std::max(0, n - 1));
    std::vector<vhui::Category> cats{{"All items", countText(g_clothes.size()), HIT_CLOTH_CATEGORY, 0, g_clothCategory == 0}};
    for (size_t i = 0; i < g_clothCategories.size(); ++i)
        cats.push_back({g_clothCategories[i], countText(clothCategoryCount(g_clothCategories[i])), HIT_CLOTH_CATEGORY,
                        static_cast<int>(i) + 1, g_clothCategory == static_cast<int>(i) + 1});
    vhui::drawCategories(cats, addHit);

    const int rows = (n + vhui::kCardCols - 1) / vhui::kCardCols;
    const int firstRow = std::clamp(g_clothSelection / vhui::kCardCols - 1, 0, std::max(0, rows - vhui::kCardRows));
    for (int slot = 0; slot < vhui::kCardSlots && n > 0; ++slot) {
        const int pos = firstRow * vhui::kCardCols + slot;
        const vhhub::Rect r = vhui::cardRect(slot);
        if (pos >= n) {
            vhui::drawEmptyCard(r);
            continue;
        }
        const auto& c = g_clothes[static_cast<size_t>(visible[static_cast<size_t>(pos)])];
        const std::string hash = clothHash(c.hash);
        vhui::CardView card;
        card.title = c.base;
        card.sub = c.variant.empty() ? hash : c.variant;
        card.badge = vhui::upper(c.who == "-" ? c.category : c.who);
        card.selected = pos == g_clothSelection;
        vhui::drawCard(r, card);
        if (!drawAtlasTile("clothing", "native_hash32", hash, vhui::cardImageRect(r)))
            vhui::drawSwatchStub(vhui::cardImageRect(r), vhui::upper(c.category), swatchRgb(c.swatch));
        vhui::drawCardBadge(r, card);
        addHit(vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h), HIT_CLOTH_CARD, pos);
    }
    vhui::CatalogInspectorView iv;
    if (n == 0) {
        const vhhub::Rect g = vhui::cardGrid();
        vhhub::T(vhui::cutTo(g_clothes.empty() ? clothesWhy() : std::string("NO MATCHING ITEMS"), 18, g.w - 48), g.x + 24,
                 g.y + 28, 18, vhui::kAmber);
        iv.title = "Nothing selected";
        vhui::drawCatalogInspector(iv, addHit);
        return;
    }
    const auto& c = g_clothes[static_cast<size_t>(visible[static_cast<size_t>(g_clothSelection)])];
    const std::string hash = clothHash(c.hash);
    iv.title = c.base;
    iv.sub = c.variant.empty() ? c.category : c.variant;
    iv.facts = {{"Category", c.category}, {"For", c.who == "-" ? "not tagged" : c.who}, {"Item id", hash},
                {"Colour", c.swatch.empty() ? "-" : c.swatch}};
    iv.description = "Read from the running game. The item id is the 32-bit hash the inventory uses.";
    const bool armed = g_wardrobeArmed == c.hash && GetTickCount64() - g_wardrobeArmedAt <= 4000;
    iv.note = g_labsEnabled ? "Add to wardrobe [Lab]: the game's own add-items call (as Wallet cash), only for the "
                              "character the item is for; two clicks, owned check after 1.5 s. Saving keeps it."
                            : "Add to wardrobe: [Lab] - turn on SETTINGS > Labs first";
    iv.buttons.push_back({"SHOW ITEM ID", vhui::kPrimary, HIT_CLOTH_ACTION, 0, true});
    vhui::CatalogButton add{!g_labsEnabled ? "WARDROBE: LABS OFF" : armed ? "CLICK AGAIN TO ADD" : "ADD TO WARDROBE [LAB]",
                            vhui::kLocked, HIT_CLOTH_ADD, 0, true};
    add.clickable = g_labsEnabled;
    iv.buttons.push_back(add);
    const bool allArmed = g_wardrobeAllArmed && GetTickCount64() - g_wardrobeAllArmedAt <= 4000;
    vhui::CatalogButton all{!g_wardrobeQueue.empty() ? "STOP ADDING (" + std::to_string(g_wardrobeAdded) + ")"
                            : allArmed ? "CLICK AGAIN: ADD ALL"
                                       : "ADD ALL SHOWN (" + std::to_string(visible.size()) + ") [LAB]",
                            vhui::kLocked, HIT_CLOTH_ADD, 1, true};
    all.clickable = g_labsEnabled;
    iv.buttons.push_back(all);
    vhui::drawCatalogInspector(iv, addHit);
    if (!drawAtlasTile("clothing", "native_hash32", hash, vhui::catalogImageRect()))
        vhui::drawSwatchStub(vhui::catalogImageRect(), vhui::upper(c.category), swatchRgb(c.swatch));
}

// Weapon Library workspace: categories, 3 x 3 cards, inspector with EQUIP IF OWNED and GIVE [LAB].
void drawWeaponLibrary() {
    const auto& visible = filteredWeaponIndices();
    const int n = static_cast<int>(visible.size());
    g_weaponSelection = std::clamp(g_weaponSelection, 0, std::max(0, n - 1));
    const std::vector<std::string> categories = weaponCategories();
    std::vector<vhui::Category> cats{{"Category", "", 0, 0, false},
                                     {"All weapons", countText(libraryWeapons().size()), HIT_CATEGORY, 0, g_weaponCategory == 0}};
    for (size_t i = 0; i < categories.size(); ++i)
        cats.push_back({categories[i], "", HIT_CATEGORY, static_cast<int>(i) + 1, g_weaponCategory == static_cast<int>(i) + 1});
    vhui::drawCategories(cats, addHit);

    const int rows = (n + vhui::kCardCols - 1) / vhui::kCardCols;
    const int firstRow = std::clamp(g_weaponSelection / vhui::kCardCols - 1, 0, std::max(0, rows - vhui::kCardRows));
    for (int slot = 0; slot < vhui::kCardSlots && n > 0; ++slot) {
        const int pos = firstRow * vhui::kCardCols + slot;
        const vhhub::Rect r = vhui::cardRect(slot);
        if (pos >= n) {
            vhui::drawEmptyCard(r);
            continue;
        }
        const LibraryWeapon& weapon = libraryWeapons()[static_cast<size_t>(visible[static_cast<size_t>(pos)])];
        vhui::CardView card;
        card.title = weapon.name;
        card.sub = wsHex(weapon.item);
        card.badge = vhui::upper(weapon.group);
        card.selected = pos == g_weaponSelection;
        vhui::drawCard(r, card);
        if (!weapon.type || !drawAtlasTile("weapon", "native_hash32", wsHex(weapon.type), vhui::cardImageRect(r)))
            vhui::drawImageStub(vhui::cardImageRect(r), vhui::upper(weapon.group.substr(0, 3)), vhui::kMint);
        vhui::drawCardBadge(r, card);
        addHit(vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h), HIT_WEAPON_CARD, pos);
    }
    vhui::CatalogInspectorView iv;
    if (n == 0) {
        const vhhub::Rect g = vhui::cardGrid();
        vhhub::T("NO MATCHING WEAPONS", g.x + 24, g.y + 28, 18, vhui::kAmber);
        iv.title = "Nothing selected";
        vhui::drawCatalogInspector(iv, addHit);
        return;
    }
    const LibraryWeapon& weapon = libraryWeapons()[static_cast<size_t>(visible[static_cast<size_t>(g_weaponSelection)])];
    iv.title = weapon.name;
    iv.sub = weapon.group;
    iv.facts = {{"Item id", wsHex(weapon.item)}, {"Entry", countText(visible[static_cast<size_t>(g_weaponSelection)] + 1) + " of " + countText(libraryWeapons().size())}};
    if (const char* const words = vhweapons::typeWords(weapon.item); *words) iv.facts.push_back({"Game name", words});
    iv.description = "Equip selects the weapon when you already own it (read with HAS_PED_GOT_WEAPON first).";
    iv.note = g_labsEnabled ? "GIVE [Lab]: the game gives it to you, then the menu looks for half a second whether you have it"
                            : "GIVE [Lab]: turn on SETTINGS > Labs first";
    iv.buttons.push_back({"EQUIP IF OWNED", vhui::kPrimary, HIT_WEAPON_EQUIP, 0, true});
    vhui::CatalogButton give{g_labsEnabled ? "GIVE [LAB]" : "GIVE: LABS OFF", vhui::kLocked, HIT_WEAPON_GIVE, 0, true};
    give.clickable = g_labsEnabled;  // GIVE [LAB] only registers its hit region while Labs is ON
    iv.buttons.push_back(give);
    vhui::drawCatalogInspector(iv, addHit);
    if (!weapon.type || !drawAtlasTile("weapon", "native_hash32", wsHex(weapon.type), vhui::catalogImageRect()))
        vhui::drawImageStub(vhui::catalogImageRect(), vhui::upper(weapon.group), vhui::kMint);
}

// Modal "Identify model" card (layout in hub_ui.h); a full-screen backdrop region swallows other clicks.
void drawNameDialog() {
    vhhub::NameDialogView view;
    view.entityType = g_nameDialog.entityType;
    view.keyText = g_nameDialog.keyText;
    view.idKind = g_nameDialog.idKind;
    view.dictionaryName = g_nameDialog.dictionaryName;
    view.traits = g_nameDialog.traits;
    view.modelClass = nameDialogClass();
    view.field = g_nameDialog.field;
    view.maxBytes = vhcatalog::CatalogLogger::kMaxNameBytes;
    view.caret = (GetTickCount64() / 500) % 2 == 0;
    {
        std::lock_guard<std::mutex> lock(g_nameTextLock);
        view.text = g_nameDialog.text;
    }
    vhhub::drawNameDialog(view, addHit, HIT_NAME_DIALOG);
}

bool caretOn() { return (GetTickCount64() / 500) % 2 == 0; }

// Look Modern (deck_parts.h): the sign of each group and page, the numbers in the column on the left.
int rdActiveCount();
int rdPinnedCount();
int rdRowCount(int page);
int signOfPage(int page) {
    using namespace vhdeck;
    switch (page) {
        case MAIN: return S_HOME;
        case ME_VITALS_P: case STORY_TAB_P: return S_HEART;
        case ME_MOVES_P: return S_PLAY;
        case ME_WANTED_P: case RES_GAPS_P: return S_ALARM;
        case ME_LOOK_P: return S_USER;
        case ME_VIEW_P: case RES_SIGNALS_P: case SET_DESIGNS_P: return S_SCREEN;
        case INV_WEAPONS_P: case INV_ITEMS_P: return S_CASE;
        case INV_WORKSHOP_P: case VEH_WORKSHOP_P: return S_WRENCH;
        case VEH_THIS_P: return S_WHEEL;
        case VEH_HANDLING_P: case SET_MENU_P: return S_GEAR;
        case VEH_GARAGE_P: return S_HOME;
        case VEHICLE_HANGAR_P: case NPC_LIBRARY_P: return S_GRID;
        case GO_TO_P: return S_PLACE;
        case PLACES_P: case RES_LIBRARIES_P: return S_STAR;
        case NEARBY_P: case CROWD_P: return S_PEOPLE;
        case GUARDS_P: case SET_ABOUT_P: return S_CHECK;
        case TIME_WEATHER_P: return S_GLOBE;
        case CITY_P: return S_CITY;
        case BUILD_P: return S_BOX;
        case MODS_BUILTIN_P: case MODS_P: return S_PUZZLE;
        case RES_DISCOVERY_P: return S_SEARCH;
        case RES_EXPLORER_P: return S_LAYERS;
        case SET_LABS_P: return S_FLASK;
        case SET_SYSTEM_P: return S_POWER;
        default: return S_LIST;
    }
}

// Header (launcher, global search, logger, build), group sidebar with the Labs block, footer key hints,
// page title + sub-page tabs of the active group.
void drawHubChrome(int activePage) {
    vhui::FrameView frame;
    frame.groups = &g_groups.names;
    frame.captions = kGroupCaptions;
    frame.activeGroup = g_groups.groupOf(rdNavTab(activePage));
    frame.pulse = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount64() % 1400) / 1400.f * 6.2832f));
    frame.loggerState = !g_loggerReady ? 0 : g_loggerToggle ? 2 : 1;
    frame.build = std::string("GAME 1.0.2.1  \xC2\xB7  ") + vhui::kBrandName + " " + vhcompat::kVersion + " " + vhcompat::kReleaseStage;
    const int logo = brandLogoTexture();
    frame.logo = logo >= 0;
    frame.searchText = globalSearchQuery();
    frame.searchActive = g_globalSearchActive;
    frame.caret = caretOn();
    frame.labsOn = g_labsEnabled;
    frame.labsActive = labsActiveCount();
    frame.labRows = labRowCount();
    frame.openKey = vkName(g_secondKey[actOpen] ? g_secondKey[actOpen] : g_secondKey[actMenu]);
    if (g_workspaceOpen && isWorkspacePage(activePage))
        frame.hints = workspaceHints(activePage);
    else if (vhmodlib::shown(activePage) && !globalSearchShown())
        frame.hints = vhmodlib::footerHints();
    else if (rdUsesView(activePage) && !globalSearchShown())
        frame.hints = {{"CLICK", "Select"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"}, {"NUM 5", "Run"},
                       {"NUM .", "Control"}, {"NUM +", "Pin"}, {"PGUP/PGDN", "Group"}, {"NUM 7/9", "Tab"},
                       {"NUM /", "Search"}, {"ESC", "Back"}};
    else
        frame.hints = {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 8/2", "Move"}, {"NUM 4/6", "Value"},
                       {"NUM 5", "Apply"}, {"ESC", "Back"}, {"PGUP/PGDN", "Group"}, {"NUM 7/9", "Page"},
                       {"NUM *", "Workspaces"}, {"NUM /", "Search"}};
    vhui::HitKinds kinds;
    kinds.group = HIT_GROUP;
    kinds.pageTab = HIT_PAGE_TAB;
    kinds.logger = HIT_LOGGER_SWITCH;
    kinds.launcher = HIT_LAUNCHER;
    kinds.search = HIT_GLOBAL_SEARCH;
    kinds.labs = HIT_LABS_BLOCK;
    kinds.mini = HIT_MINI_SWITCH;
    kinds.studio = HIT_STUDIO_OPEN;
    kinds.close = HIT_MINI_CLOSE;
    const bool modern = vhtheme::modern();
    if (modern) {
        using namespace vhdeck;
        frame.signs = {S_HOME, S_USER, S_CASE, S_WHEEL, S_PLACE, S_PEOPLE, S_GLOBE, S_PUZZLE, S_FLASK, S_GEAR};  // as g_groups
        frame.active = rdActiveCount(), frame.pinned = rdPinnedCount();
    }
    vhui::drawFrame(frame, kinds, addHit);
    if (logo >= 0 && !modern) {
        const vhhub::Rect r = vhui::brandLogoRect();
        vinco::draw::image(logo, {vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h)});
    }

    vhui::PageHeader header;
    if (modern) {  // the pages of the group stay on the left, also beside what the search finds
        header.group = g_groups.names[static_cast<size_t>(frame.activeGroup)];
        for (int page : g_groups.pages[static_cast<size_t>(frame.activeGroup)]) {
            header.signs.push_back(signOfPage(page)), header.counts.push_back(rdRowCount(page));
            if (globalSearchShown()) header.tabs.push_back(pageTabLabel(page)), header.tabArgs.push_back(page);
        }
    }
    if (globalSearchShown()) {
        const std::string query = globalSearchQuery();
        header.title = "Search";
        header.subtitle = query.empty() ? "Type a word: every function on every page is searched."
                                        : countText(g_searchResults.size()) + " functions match \"" + query + "\"";
    } else {
        header.title = isLibraryPage(activePage) ? std::string(catName(activePage))  // the catalogue's name, not the page key
                                                 : g_book.sheets[static_cast<size_t>(activePage)].heading;
        header.subtitle = pageSubtitle(activePage);
        {  // the tabs of the group; a sub-page lights its tab
            const int tab = rdNavTab(activePage);
            if (tab != activePage) header.subtitle = std::string(pageTabLabel(tab)) + "  \xE2\x80\xBA  " + header.subtitle;
            for (int page : g_groups.pages[static_cast<size_t>(frame.activeGroup)]) {
                if (page == tab) header.activeTab = static_cast<int>(header.tabs.size());
                header.tabs.push_back(pageTabLabel(page));
                header.tabArgs.push_back(page);
            }
        }
    }
    vhui::drawPageHeader(header, addHit, HIT_PAGE_TAB);
}

std::string workspaceTitle(int page) {
    if (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P || page == PROP_LIBRARY_P) return "Model Database";
    if (page == CANDIDATES_P) return "Discovery Centre";
    return g_book.sheets[static_cast<size_t>(page)].heading;
}

// Workspace window over the control center (catalogs and tools).
void drawWorkspace(int activePage) {
    const bool library = isLibraryPage(activePage);
    vhui::WorkspaceView view;
    view.title = library ? catName(activePage) : workspaceTitle(activePage);
    view.subtitle = library ? catSummary(activePage) : pageSubtitle(activePage);
    const bool clothing = activePage == CLOTHING_LIBRARY_P;
    view.search = workspaceHasSearch(activePage);
    view.searchActive = g_searchActive;
    view.caret = caretOn();
    view.searchText = activePage == WEAPON_LIBRARY_P ? g_weaponSearchText : clothing ? g_clothSearchText : g_librarySearchText;
    view.searchHint = activePage == WEAPON_LIBRARY_P ? "Search weapons: name or category  (NUM /)"
                      : clothing                     ? "Search clothing: name, colour, category, Jason or Lucia"
                                                     : "Search: name, class, traits or model key  (NUM /)";
    view.hints = workspaceHints(activePage);
    vhui::WorkspaceKinds kinds;
    kinds.close = HIT_WORKSPACE_CLOSE;
    kinds.search = activePage == WEAPON_LIBRARY_P ? HIT_WEAPON_SEARCH : clothing ? HIT_CLOTH_SEARCH : HIT_LIBRARY_SEARCH;
    kinds.launcher = HIT_LAUNCHER;
    kinds.backdrop = HIT_BACKDROP;
    vhui::drawWorkspaceFrame(view, kinds, addHit);
    if (library) {
        drawLibraryPage(activePage);
    } else if (activePage == WEAPON_LIBRARY_P) {
        drawWeaponLibrary();
    } else if (clothing) {
        drawClothingLibrary();
    } else {
        const vhhub::Rect body = vhui::workspaceBody();
        const float x = vhhub::fx(body.x + 16), y = vhhub::fy(body.y + 12);
        const float w = vhhub::fx(body.w - 32), h = vhhub::fy(body.h - 24);
        if (activePage == CANDIDATES_P) drawCandidatePage(x, y, w, h);
        else if (activePage == LOGGER_P) drawLoggerPage(x, y, w, h);
        else drawSignalsPage(x, y, w, h);
    }
}

// Workspace launcher (NUM * or the 4-square button).
void drawWorkspaceHubScreen() {
    refreshStatusCache();
    const auto& c = g_statusCache;
    const std::vector<vhui::HubTile> tiles{
        {"VH", "Hangar", "Every vehicle model by family and class, with pictures. Spawning is experimental and locked.",
         countText(c.vehicles) + " vehicles", 0x48D6F0FF},
        {"PR", "Props", "Props by category and sub-category, with pictures, for the prop editor and spawning.",
         countText(c.objects) + " props", 0xF0B860FF},
        {"PA", "People & animals", "NPC and animal models by group. The player is never an NPC.",
         countText(c.peds) + " people  \xC2\xB7  " + countText(c.animals) + " animals", 0xF07AB8FF},
        {"WD", "Wardrobe", "Every clothing item by category, for Jason and Lucia, with colour swatches.",
         g_clothesLoaded ? countText(g_clothes.size()) + " items" : "clothing catalogue", 0xC69CF5FF},
        {"WP", "Weapons", "Weapon entries by category. Equip what you own; a single grant is a [Lab] feature.",
         countText(libraryWeapons().size()) + " weapons", 0xB6E05AFF},
        {"DC", "Discovery Centre", "Candidates found by the logger: review them, accept them into a library or reject them.",
         countText(c.candidatesValidated) + " validated  \xC2\xB7  " + countText(c.candidatesPending) + " pending", vhui::kAmber},
        {"LG", "Discovery Logger", "Scanner switches, interval, thresholds and the diagnostics of the last scan.",
         !g_loggerReady ? "unavailable" : g_loggerToggle ? "logger ON" : "logger OFF", vhui::kMint},
        {"SR", "Signal Recorder", "Record native calls, scans, entity and menu events into a rotating log.",
         g_signalsEnabled ? "recording ON" : "recording OFF", vhui::kBlue}};
    g_hubFocus = std::clamp(g_hubFocus, 0, kHubTileCount - 1);
    vhui::drawWorkspaceHub(tiles, g_hubFocus, addHit, HIT_HUB_TILE, HIT_WORKSPACE_CLOSE, HIT_BACKDROP);
}

void drawConfirmDialog() {
    if (g_confirm.stays && g_confirm.page < 0) {
        vhui::ConfirmView view;
        view.title = "Change your save?";
        view.stays = vhsaves::g_wants;
        view.question = "A mod or a row wants to change this. The game writes it down when it saves next.";
        view.detail = "A copy of your saves is made first. SETTINGS > System > Save protection.";
        view.focus = g_confirm.focus;
        return vhui::drawConfirm(view, addHit, HIT_CONFIRM);
    }
    if (g_confirm.page < 0 || static_cast<size_t>(g_confirm.page) >= g_book.sheets.size() || g_confirm.item < 0 ||
        static_cast<size_t>(g_confirm.item) >= g_book.sheets[static_cast<size_t>(g_confirm.page)].rows.size()) {
        g_confirm.open = false;
        return;
    }
    const MenuRow& item = g_book.sheets[static_cast<size_t>(g_confirm.page)].rows[static_cast<size_t>(g_confirm.item)];
    vhui::ConfirmView view;
    view.title = vhui::stripLab(item.caption);
    view.question = item.held.question;
    view.detail = item.held.lab ? "[Lab] feature: experimental, not verified in game. Details in the inspector." : "";
    view.destructive = item.held.red;
    view.risk = item.held.reach;
    view.focus = g_confirm.focus;
    if (const char* const stays = g_confirm.stays ? vhsaves::staysOf(g_confirm.page, item) : nullptr) {
        view.stays = stays;
        if (view.question.empty()) view.question = "The game writes this down when it saves next.";
        view.detail = std::string("Way back: ") + vhsaves::backOf(item);
    }
    vhui::drawConfirm(view, addHit, HIT_CONFIRM);
}

#include "redesign_view.inc"
#include "vehicle_studio.inc"
#include "character_studio.inc"

void draw() {
    g_hitRegions.clear();
    if (g_arrange) return vhgs::drawArrange(g_arrangeHot, g_arrangeHeld, g_arrangeEditHeld >= 0 ? g_arrangeEditHeld : g_arrangeEditHot);  // Arrange widgets: no panel
    if (g_book.way.empty()) selectMenuPage(MAIN);
    const vhtheme::PagesDrawn pages;  // here, and not on the displays over the game, the look Modern has its own colours
    if (RECT r{}; gameInFront() && GetClientRect(GetForegroundWindow(), &r) && r.right >= 320 && r.bottom >= 200)
        vhhub::pixel() = {std::max(1.f, vhhub::kRefW / static_cast<float>(r.right)), std::max(1.f, vhhub::kRefH / static_cast<float>(r.bottom))};
    vhdeck::Pointer& mouse = vhdeck::pointer();
    if (overlayMousePosition(&mouse.x, &mouse.y)) mouse.x *= vhhub::kRefW, mouse.y *= vhhub::kRefH;
    else mouse = {};
    if (vhkeyscreen::isOpen()) return vhkeyscreen::frame();
    if (miniShown()) {
        drawMiniBar();
        if (g_confirm.open) drawConfirmDialog();
        return;
    }
    if (cstudio::g_open) {  // so is the character editor
        cstudio::draw();
        if (g_confirm.open) drawConfirmDialog();
        return;
    }
    if (wpstudio::g_open) {  // the weapon workshop too (weapon_studio.inc)
        wpstudio::draw();
        if (g_confirm.open) drawConfirmDialog();
        return;
    }
    if (vstudio::g_open) {  // the workshop studio is a screen of its own
        vstudio::draw();
        if (g_nameDialog.open) drawNameDialog();  // the model inspector names models with the libraries' dialog
        if (g_confirm.open) drawConfirmDialog();
        return;
    }
    vhmodlib::everyFrame(g_book.way.back());  // the tabs follow SETTINGS > Menu > Mod library; a mod's own page opens in the library
    const int activePage = g_book.way.back();
    const bool workspace = g_workspaceOpen && isWorkspacePage(activePage);
    // Every page that draws from the picture library: the clothes, the weapons and the candidates draw from it too, and without them
    // here each of their pictures' pages was marked for unloading in every frame and taken again while drawing.
    const bool pictures = workspace && (isLibraryPage(activePage) || activePage == WEAPON_LIBRARY_P || activePage == CLOTHING_LIBRARY_P || activePage == CANDIDATES_P);
    if (pictures || activePage == VEH_GARAGE_P) g_thumbPages.BeginFrame();  // car cards
    else if (g_thumbPages.Resident()) g_thumbPages.ReleaseAll();  // no previews on screen: free decoded pages
    refreshSearchResults();
    if (vhmodlib::shown(activePage) && !globalSearchShown() && vhmodlib::shelfOn())  // the mod manager has a frame of its own
        vhmodlib::drawShelfFrame(vkName(g_secondKey[actOpen] ? g_secondKey[actOpen] : g_secondKey[actMenu]));
    else drawHubChrome(activePage);
    if (globalSearchShown()) drawSearchResults();
    else if (vhmodlib::shown(activePage)) vhmodlib::drawLibrary();  // MODS > Library draws its own three columns
    else if (rdUsesView(activePage)) rdDrawPage(activePage);  // menu redesign: Home and the tabs
    else if (activePage == MAIN) drawMainDashboard();
    else if (isWorkspacePage(activePage)) {
        if (!workspace) drawWorkspacePreviewFor(activePage);  // the open workspace covers the content area
    } else drawGenericPage(activePage);
    if (workspace) drawWorkspace(activePage);
    if (g_hubOpen) drawWorkspaceHubScreen();
    if (g_confirm.open) drawConfirmDialog();
    if (g_nameDialog.open) drawNameDialog();
}

#include "speedo_atlas.h"
#include "game_state.inc"
namespace vhgame { int keyNamed(int button); }  // game_bridge.inc
#include "notes.inc"
#include "phone_take.inc"    // ours straight from the pocket
#include "phone.inc"
#include "radio.inc"
#include "map_places.inc"
#include "map_names.inc"
#include "game_bridge.inc"   // the game's own menu, seen from ours
#include "tips.inc"          // the game's tips, our hints and what your training brought, in our look
#include "hud_scene.inc"     // what is shown when

// Row "Coordinates on screen": where you, or your vehicle, are.
void drawPosition() {
    if (!g_wish.screen.place || !vhgs::playing()) return;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
    char text[96];
    snprintf(text, sizeof(text), "%.1f  %.1f  %.1f", at.x, at.y, at.z);
    const float y = vhgs::underWidgets(0.40f, 0.005f, 0.20f, 0.03f);  // under the compass and whatever else stands there
    vhtheme::rect(0.40f, y, 0.20f, 0.03f, 0x0E1118D0);
    vhtheme::text(text, 0.50f, y + 0.004f, 0.018f, vhhub::kText, 1);
}
void drawRideBars() {
    const float wish = vinco::viewing::rideBars();
    if (!(wish > 0.f)) return;
    static float screen = 16.f / 9.f;  // while another window is in front the last known shape stays
    RECT r{};
    if (const HWND front = GetForegroundWindow(); front && gameInFront() && GetClientRect(front, &r) && r.right >= 320 && r.bottom >= 200)
        screen = static_cast<float>(r.right) / static_cast<float>(r.bottom);
    const float bar = vinco::film::barHeight(wish, screen);
    if (bar > 0.f) vhtheme::rect(0.f, 0.f, 1.f, bar, 0x000000FFu), vhtheme::rect(0.f, 1.f - bar, 1.f, bar, 0x000000FFu);
}
void drawHud() {
    vhgs::tick();
    VH_PERF_CALL("hudScene", vhgs::sceneTick());
    // A take of a camera ride (vh.play_camera, shows "nothing"): as in Clean recording mode, and the game's own display is away too, as with
    // "displays". Only a screen of the game in a pause (it has a gate) comes back meanwhile: no key prompt and no subtitle belongs into the film.
    const bool take = vhgs::rideBare(), away = rideHidesGame();
    static bool taken = false;
    if (away != taken) {
        taken = away;
        setRenderPhaseHidden(30, away || g_hideGameHud ? TRUE : FALSE), hideMapPhase();
        if (!away) vhgs::g_gameHudUp = false;  // asked anew below when a row hides it
    }
    if (!g_cleanMode && !take) vhgs::drawWidget();
    if (g_hideGameHud || g_hideGameRadar || away) {
        vhgs::GamePhases need = vhgs::gamePhases();
        if (away && !need.gate) need.hud = need.radar = false;
        setRenderPhaseShown(30, need.hud, need.gate);
        vhgs::g_gameHudUp = need.hud;  // the game shows its own crosshair then
        setRenderPhaseShown(2, need.radar, need.gate);
    }
    vhstats::tick();  // Home: session stats (session_stats.inc), once a second
    // Clean recording mode, or a page of ours over the whole screen: nothing else of ours on it (the Lua shapes are cleared each frame).
    if (!vhgs::pageOver()) drawRideBars();  // black bars of a ride are part of the film: also in clean recording mode
    if (g_cleanMode || take || vhgs::pageOver()) return vhphoneui::frame(), vhpanels::frame();
    drawPosition();

    vhgs::drawMinimap(false);          // 2026-12-24: our own minimap, under all others (minimap_widget.inc)
    vhgs::drawSpeedo(g_wish.screen.dial, false);  // 2026-12-19: a round gauge while driving (game_state.inc); cruise control shows there
    vhgs::drawNav(g_wish.screen.dial, false);  // 2026-12-19: the navigation widget, only with a waypoint
    if (!vhgs::rideNoNotes()) vhguide::drawCard();  // 2026-12-21: the step of a guide (guide_card.inc)
    vhgs::drawModMeters(false);        // 2026-12-21: bars of the Lua mods (vh.meter)
    vhgs::drawStatus(false);           // 2026-12-21: the status widget (status_widget.inc)
    vhgs::drawWanted(false);           // 2026-12-21: the police stars (wanted_widget.inc)
    vhgs::drawWeapon(false);           // 2026-12-21: gun, calibre and rounds (weapon_widget.inc)
    vhgs::drawCrosshair();             // stands in for the game's while its HUD is hidden
    vhgs::drawMeters(false);            // 2026-12-20: story meters (relationship, criminal profiles)
    drawLuaShapes();                    // 2026-12-20: shapes of the Lua mods (Route arrows)
    vhphoneui::frame();                 // 2026-12-22: our apps on the phone (phone.inc)
    vhpanels::frame();                  // 2026-12-22: notifications, questions, prompts (notes.inc), over everything else
}

// This run's log file with this name in VINCO/logs; empty when VINCOHook cannot say.
std::filesystem::path runLogPath(const char* base) { return vhfolders::runLog(base); }

// Menu frame statistics while open, logged every 10 s: how often the game ran this script (each menu frame is one
// script tick, so a choppy list at a low rate comes from the game's frame rate, not from the overlay) and the longest
// gap between two frames. The overlay logs its own repaint times ("overlay: ... repaints").
struct { ULONGLONG since = 0, last = 0, longestGap = 0, drawMs = 0; unsigned frames = 0; } g_menuFrames;
void noteMenuFrame(ULONGLONG drawStart) {
    const ULONGLONG now = GetTickCount64();
    auto& st = g_menuFrames;
    if (st.last && now - st.last < 2000) st.longestGap = std::max(st.longestGap, drawStart - st.last);
    else st.since = drawStart;  // menu just opened: start a new window
    st.last = now;
    st.drawMs += now - drawStart;
    ++st.frames;
    if (now - st.since >= 10000) {
        char b[160];
        snprintf(b, sizeof(b), "VINCO: menu frames %.1f per s, longest gap %llu ms, draw %.1f ms avg",
                 st.frames * 1000.0 / static_cast<double>(now - st.since), static_cast<unsigned long long>(st.longestGap),
                 static_cast<double>(st.drawMs) / st.frames);
        logLine(b);
        st.since = now;
        st.frames = 0;
        st.longestGap = st.drawMs = 0;
    }
}

void scriptMainImpl() {
    vhlicence::waitUntilOpen();  // first of all: without a yes to the licence nothing is built, read or changed (licence_gate.inc)
    build();
    loadGarageTenAtStart();
    loadThemeAtStart();
    captureStartValues();
    loadUnlockAtStart();
    loadSettingsAtStart();
    takeLeftBehind();
    g_hitRegions.reserve(160);
    rebuildWeaponFilter();
    g_catalogLogger = new (std::nothrow) vhcatalog::CatalogLogger();
    const auto logDirectory = dataFolder();
    g_thumbDirectory = logDirectory;
    logLine(("VINCO: " + loadThumbIndex()).c_str());
    // Logs of this run go to VINCO/logs/<name>_<date>_<time>.log (one file per game start, round 12); the catalog,
    // candidates and other data files stay in the data folder itself.
    const std::filesystem::path signalsLog = runLogPath("VINCO_Signals"), discoveryLog = runLogPath("VINCO_Discovery");
    if (!logDirectory.empty()) {
        vhsignals::Options options;
        options.rotateBytes = 32ull << 20;  // 32 MB per file in one run, then <name>.1.log
        if (!signalsLog.empty()) {
            options.fileName = signalsLog.filename().u8string();
            auto old = signalsLog.filename();
            options.oldFileName = old.replace_extension(".1.log").u8string();
        }
        g_signals = new (std::nothrow) vhsignals::Recorder(options);
        if (g_signals)  // no thread, no file until Recording is ON
            g_signals->SetDirectory(signalsLog.empty() ? logDirectory : signalsLog.parent_path());
    }
    if (g_catalogLogger && !discoveryLog.empty()) g_catalogLogger->SetDiagnosticLogFile(discoveryLog);
    applyCandidateThresholds();
    if (g_catalogLogger) {
        // Candidates persist beside the catalog, loaded and saved by the worker thread only.
        g_catalogLogger->SetAuxFile(
            "VINCO_Candidates.tsv", [](const std::string& text) { g_candidates.Deserialize(text); },
            [] { return g_candidates.Serialize(); });
    }
    if (!g_catalogLogger || logDirectory.empty() || !g_catalogLogger->Start(logDirectory)) {
        delete g_catalogLogger;
        g_catalogLogger = nullptr;
        g_loggerReady = false;
        logLine("VINCO: Discovery Logger could not start; menu remains available");
    } else {
        g_loggerReady = true;
        logLine("VINCO: Discovery Logger worker ready (default OFF)");
    }
    g_loggerToggle = false;
    char hello[192];
    const std::string firstOpen = vkName(g_secondKey[actOpen] ? g_secondKey[actOpen] : g_secondKey[actMenu]), secondOpen = g_secondKey[actMenu] && g_secondKey[actOpen] ? " or " + vkName(g_secondKey[actMenu]) : std::string();
    snprintf(hello, sizeof(hello), "VINCO ready on game build %u: %s%s opens unified control (mouse + keyboard)",
             getGameVersion(), firstOpen.c_str(), secondOpen.c_str());
    notify(hello);
    for (;;) {
        vhlang::screenTextBegin();
        vhperf::tickBegin();
        VH_PERF_CALL("handleInput", handleInput());
        VH_PERF_CALL("tickHeld", tickHeld());
        VH_PERF_CALL("releaseTest", vhrt::tick());  // release-test, or the mod tests
        vhgs::tickTestCopy();  // your widgets, set aside for a run of the test version: its copy goes, or comes back
        VH_PERF_CALL("mapNames", vhmap::tick());
        VH_PERF_CALL("radio", vhradio::tick());
        VH_PERF_CALL("tips", vhtips::tick());
        VH_PERF_CALL("gameBridge", vhgame::bridgeTick());
        VH_PERF_CALL("pedTasks", vhpeds::tick());
        VH_PERF_CALL("tickRestoreSettings", tickRestoreSettings());
        tickLeftBehind(!g_restorePending);
        VH_PERF_CALL("tickWorkshop", tickWorkshop(g_book.way.empty() ? MAIN : g_book.way.back()));
        VH_PERF_CALL("tickStudio", vstudio::tick());
        VH_PERF_CALL("tickCharacter", cstudio::tick());
        VH_PERF_CALL("tickWeaponStudio", wpstudio::tick());
        VH_PERF_CALL("studioPlace", vhonsite::tick());
        VH_PERF_CALL("tickPeople", tickPeople(g_book.way.empty() ? MAIN : g_book.way.back()));
        VH_PERF_CALL("tickImpact", tickImpact());
        VH_PERF_CALL("tickRound20", tickRound20());
        VH_PERF_CALL("tickRoundVehicle", tickRoundVehicle());
        VH_PERF_CALL("tickSpawnChecks", tickSpawnChecks());
        VH_PERF_CALL("scanDiscovery", scanDiscovery(false));
        VH_PERF_CALL("drawLuaDim", drawLuaDim());  // a Lua mod's dark screen (vh.dim), under the menu
        if (g_open) {
            const ULONGLONG drawStart = GetTickCount64();
            VH_PERF_CALL("draw", draw());
            noteMenuFrame(drawStart);
            VH_PERF_CALL("blockInputForMenu", blockInputForMenu());
        } else if (g_holdBlockAfterClose) {
            if (closingInputHeld()) blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE | VH_BLOCK_PAD_NAV);  // B of the pad closes a window, too
            else g_holdBlockAfterClose = false;  // all released: the game has its input back
        } else if (g_noLeftClickGas && !keyDownRaw(VK_RBUTTON) && myVehicle().valid() && !vhgame::pageOpen()) {  // on the map the click sets the waypoint (2026-12-29)
            VH_PERF_CALL("blockGameInput", blockGameInput(VH_BLOCK_LEFT_CLICK));
        }
        VH_PERF_CALL("screens", vhscreens::frame());  // under the notifications of drawHud
        VH_PERF_CALL("drawHud", drawHud());
        VH_PERF_CALL("escMenu", vhesc::tick());
        VH_PERF_CALL("faults", vhfaults::tick());
        vhperf::tickEnd();
        WAIT(0);
    }
}

void shutdownMenuPlugin();

// What stopped the script (2026-12-22): a fault of the processor carries no text, so its code, its address and the calls
// that led there are kept and logged when nobody caught it. Kept only: what else catches it goes on as before.
struct { unsigned code = 0; void* at = nullptr; void* calls[14] = {}; int n = 0; } g_fault;
void __cdecl keepFault(unsigned code, EXCEPTION_POINTERS* p) {
    g_fault.code = code;
    g_fault.at = p && p->ExceptionRecord ? p->ExceptionRecord->ExceptionAddress : nullptr;
    g_fault.n = CaptureStackBackTrace(1, 14, g_fault.calls, nullptr);
}
// Where an address lies, for the log: the file that holds it and the distance from its start. "game" is the game's own, as the hook writes it.
std::string placeInCode(void* at) {
    HMODULE module = nullptr;
    if (!at || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<const wchar_t*>(at), &module) || !module) return "?";
    std::string name = "game";
    if (module != GetModuleHandleW(nullptr)) {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(module, path, MAX_PATH - 1);
        name = utf8Path(std::filesystem::path(path).filename());
    }
    char distance[24];
    snprintf(distance, sizeof(distance), "+0x%llX", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(at) - reinterpret_cast<uintptr_t>(module)));
    return (name.empty() ? "?" : name) + distance;
}

void logFault() {
    vhfaults::scriptEnded();
    logLine((std::string("VINCO: the script stopped in the part: ") + (vhperf::g_entered >= 0 ? vhperf::g_s[vhperf::g_entered].name : "start")).c_str());
    if (!g_fault.code) return;
    char b[64];
    snprintf(b, sizeof(b), "VINCO: last fault 0x%08X at ", g_fault.code);
    std::string s = b + placeInCode(g_fault.at) + ", calls:";
    for (int i = 0; i < g_fault.n; ++i) s += " " + placeInCode(g_fault.calls[i]);
    logLine(s.c_str());
}

void scriptMain() {
    _set_se_translator(keepFault);
    try {
        scriptMainImpl();
    } catch (const std::exception& e) {
        logLine((std::string("VINCO: script exception (") + e.what() + "); shutting down Discovery Logger").c_str());
        logFault();
        shutdownMenuPlugin();
    } catch (...) {
        logLine("VINCO: script exception; shutting down Discovery Logger");
        logFault();
        shutdownMenuPlugin();
    }
}

void leaveWhatIsHeld();  // leaving.inc
namespace vhhung { void shutdown(); }  // world_signs.inc
void shutdownMenuPlugin() {
    vinco::weather::stop();  // the changed bytes of the game's code first: nothing below may keep them in
    vinco::snow::stop();
    // The longer garage lists are our memory and the game points at them. Left in, the next menu finds lists that are long enough, keeps
    // no record of them and cannot put the game's own back before a save is loaded (the crashes of 2026-12-17/18).
    vhgaragegame::restoreLots();
    vhforeign::end();
    leaveWhatIsHeld();
    vhrt::shutdown();  // release-test
    arrivalOver();
    keepLeftBehind();
    vhmap::shutdown();
    vhhung::shutdown();
    vhtongues::shutdown();
    vhradio::shutdown();
    vhonsite::shutdown();
    vhscreens::shutdown();
    vhcarpics::shutdown();
    vhface::shutdown();
    vhesc::shutdown();
    vhgs::pickupStop();   // ... and its own hint for picking up
    vhgs::minimapStop();  // the game has its small map again; the next line hands that over
    vhgame::shutdown();
    setMenuOpen(false);
    overlaySetMouseMode(false);
    // From vincoStop, so outside DllMain, after the menu's script ended and before its code goes; or from scriptMain when
    // an exception ended it. So it may run twice.
    if (g_catalogLogger) {
        if (!g_catalogLogger->Stop())
            logLine("VINCO: Discovery Logger final persistence failed; check disk space and folder permissions, or a file was held by another program");
        delete g_catalogLogger;
        g_catalogLogger = nullptr;
    }
    g_loggerReady = false;
    g_loggerToggle = false;
    g_nearbyBuffer.release();
    // A trace started from the Signals page keeps running in VINCOHook (the tracer belongs to the
    // script thread, this may not be it); the recorder itself writes what is pending and stops.
    if (g_signals) {
        g_signals->Stop();
        delete g_signals;
        g_signals = nullptr;
    }
    g_signalsEnabled = false;
}

#include "session_stats.inc"
#include "weapon_studio.inc"  // needs game_state.inc above
// The studio shell (vehicle_studio.inc) leads to the screens that are not drawn through it, and the character editor has
// the wardrobe's columns as its first tab.
[[maybe_unused]] const bool g_studioShell = [] {
    vstudio::g_openWeapon = [] { wpstudio::open(); };
    vstudio::g_openCharacter = [](int tab) { cstudio::open(tab); };
    vstudio::g_ownScreen = [] { return wpstudio::g_open ? 3 : cstudio::g_open ? 4 : 0; };
    vstudio::g_closeOwnScreens = [] {  // with their cameras: the next studio may start its own in this very tick
        if (wpstudio::g_open) wpstudio::close(), wpstudio::camStop();
        if (cstudio::g_open) cstudio::close();
    };
    cstudio::g_wardrobeEmbed = wstudio::drawEmbedded;
    cstudio::g_wardrobeInput = wstudio::inputEmbedded;
    cstudio::g_wardrobeLive = [](bool on) { wstudio::g_embed.live = wstudio::g_embed.viewChips = on; };
    cstudio::g_wardrobeHole = wstudio::embeddedHole;
    cstudio::g_wardrobeAim = wstudio::aimCamera;
    cstudio::g_wardrobeHints = [] { return wstudio::footerHints(wstudio::g_embed); };
    return true;
}();
#include "platform_pages.inc"
#include "extra_rows.inc"
#include "row_keys.inc"
#include "mod_library.inc"
#include "crash_search.inc"   // which mod makes the game crash: it switches the mods and the parts of Better Life
#include "keys_screen.inc"   // SETTINGS > Menu > Keys: all keys on a picture of the keyboard
#include "interface.inc"      // the displays as a whole, and what the setup assistant chose
#include "designs_page.inc"   // SETTINGS > Designs
#include "minimap_marks.inc"  // what our own minimap takes from the mods and the names packs
#include "esc_menu.inc"      // the loading page and the page over the game's pause menu
#include "car_pictures.inc"  // pictures of your own cars
#include "id_pictures.inc"   // the picture on the identity card
#include "library_pictures.inc"  // the pictures of the libraries for what a mod names
#include "screens.inc"       // the screens of the mods, over a shop of the game or by themselves
#include "studio_place.inc"  // our wardrobe and workshop beside the game's own
#include "faults.inc"        // the steps before a fault and how things stood
#include "release_test.inc"  // release-test: it uses all of the above
#include "leaving.inc"       // last: it asks all of them what they hold

// ---------------------------------------------------------------------------
// Start and end: what VINCOHook.dll calls (sdk/vinco/hook.h). Nothing of ours may use the hook before vincoStart, so no
// global object does.
// ---------------------------------------------------------------------------
// Hook and menu come together and belong together. When only one of the two was copied, the menu does not start, and says why
// in the chosen language. The first fields of the table and its log and notify are the same in every version.
bool hookFits(const VincoHook& hook) {
    if (hook.oldest <= VINCO_VERSION && hook.version >= VINCO_VERSION) return true;
    const std::string apart = "VINCOHook.dll and VINCO.asi are from different versions. Copy the whole mods folder of the download.";
    char table[96];
    snprintf(table, sizeof(table), " (table %u, for menus from %u on; this menu: %u)", hook.version, hook.oldest, VINCO_VERSION);
    if (vinco::has(&VincoHook::log)) logLine(("VINCO: not started. " + apart + table).c_str());
    if (!vinco::has(&VincoHook::notify)) return false;
    std::map<std::string, std::string> words;
    try {
        const auto ini = vhlaunch::readIni();
        const auto code = ini.find("lang");
        if (code != ini.end()) vhlang::languages().look(vhlaunch::besideMenu(L"lang")), vhlang::loadWords(dataFolder(), vhlang::fromCode(code->second), words);
    } catch (const std::exception&) {}  // English then
    const auto own = words.find(apart);
    showNotification((own == words.end() ? apart : own->second).c_str());
    return false;
}
// One step of the end. A step that fails must not keep the next one from its turn.
template <class F> void endStep(const char* what, F step) {
    try {
        step();
    } catch (const std::exception& e) {
        logLine((std::string("VINCO: at the end, ") + what + ": " + e.what()).c_str());
    } catch (...) {
        logLine((std::string("VINCO: at the end, ") + what + ": failed").c_str());
    }
}

bool g_started = false;  // vincoStart has said yes

}  // namespace

// Once per load, outside the loader lock and long before the first tick. 0: the hook unloads us again.
extern "C" __declspec(dllexport) int vincoStart(const VincoHook* hook) {
    if (!hook) return 0;
    vinco::hook = hook;
    try {
        if (!hookFits(*hook)) return 0;
        if (!hook->addScript(scriptMain)) return logLine("VINCO: not started: the hook did not take the menu's script"), 0;
        hook->addKeys(onKey);
        g_started = true;
        vhwriter::start({[](const std::string& line) { logLine(line.c_str()); }, [](const std::string& text) { showNotification(text.c_str()); }});
#if VINCO_RELEASE_TEST
        logLine("VINCO: this is the test version (VINCO-TEST-VERSION): the Release test is in it, see tests-in-game/README.md");
#endif
        vhrt::closedInTheMiddle();  // release-test: the game closed in a run: the player's files as at its START, before anything reads them
        vhlaunch::start();
        return 1;
    } catch (...) {
        vhwriter::stop();
        return 0;
    }
}
// On the tick thread, after our script has ended and our keys are gone, before the code goes. The hook runs no natives for us
// here. Called twice it does nothing the second time; when an exception ended the script, the first step has been done
// already and does no harm again.
extern "C" __declspec(dllexport) void vincoStop(void) {
    if (!std::exchange(g_started, false)) return;
    g_gameOutOfReach = true;
    vhlaunch::g_threadEnd = true, vhfiles::g_goes = true, vhesc::g_stop = true, vhmap::g_want = false;  // all of them at once, then the waiting
    // First, while the rows are as you left them. After a fault not: they may be half built, and the one that you set last may be its cause.
    if (!g_whatWasHeldIsLeft) endStep("the settings", [] { vhlaunch::keepAtTheEnd(); });
    endStep("the menu", [] { shutdownMenuPlugin(); });
    endStep("the 3D module", [] { vs3d::stop(); });
    endStep("the update check", [] { if (!vhupdate::shutdown()) logLine("VINCO: the update check still waits for its answer; its code stays until then"); });
    endStep("the test reports", [] { if (!vhreports::stop()) logLine("VINCO: the test reports still wait for the network; their code stays until then"); });
    endStep("the launch screen", [] { vhlaunch::stop(); });
    endStep("the file check", [] { if (!vhfiles::stop()) logLine("VINCO: the file check still waits for the disk; its code stays until then"); });
    endStep("the files", [] { if (!vhwriter::stop()) logLine("VINCO: the disk has not taken every file yet; the menu's code stays until then"); });
}
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_module = module;
    return TRUE;
}

// The menu's side of host.h, for the parts that are compiled alone.
#if __has_include("host_side.inc")
#include "host_side.inc"
#endif
