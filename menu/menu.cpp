// ViceMenu: the cheat menu bundled with ViceHook.
//
// Keyboard and mouse only. F4 opens and closes it. The mouse clicks tabs, rows and
// buttons and the wheel scrolls lists; numpad 8/2 move, 4/6 change a value, 5
// selects, 0 or Esc go back (NumLock on: with it off the numpad sends the arrow
// keys, which the game uses). While it is open the game gets no keyboard, mouse
// buttons, mouse motion or wheel (no camera turning behind the menu); the next F4
// gives everything back. Toggles are re-applied while on, because the game's own
// scripts set the same state back.
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cctype>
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
#include <thread>
#include <new>
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>

#include "candidate_store.h"
#include "catalog_logger.h"
#include "luahost.h"
#include "discovery_core.h"
#include "nearby_entity_buffer.h"
#include "weapon_catalog.h"
#include "hub_ui.h"
#include "vice_ui.h"
#include "mini_ui.h"
#include "thumb_atlas.h"
#include "signal_recorder.h"
#include "wallet_inventory.h"
#include "garage_items.h"
#include "guard_combat.h"
#include "interior_sets_data.h"

#include "../src/core.h"
#include "../sdk/inc/natives.h"
#include "compat.h"

namespace vhcompat {  // the running game is one of the supported builds (compat.h)
inline bool known() { return find(getGameVersion()) != nullptr; }
}  // namespace vhcompat

namespace {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) {
        h += static_cast<uint8_t>(tolower(static_cast<uint8_t>(*s)));
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    h += h << 15;
    return h;
}

Vector3 vec(float x, float y, float z) { return Vector3{x, y, z, 0}; }

// Recent activity (dashboard): newest first, the last 40 results of actions and toggles.
struct ActivityEntry { std::string stamp, text; };
std::deque<ActivityEntry> g_activity;
std::mutex g_activityLock;

// Text a helper already wrote to the log and returns for the caller to notify(): logged once, not twice.
std::string g_loggedForNotify;

void logForNotify(const std::string& text) {
    logLine(("ViceMenu: " + text).c_str());
    g_loggedForNotify = text;
}

// 2026-12-20: clean recording mode - one key hides everything VINCO draws (widgets, Lua shapes, notifications); the
// menu still shows when it is opened. Notifications go on into the log and the activity list.
bool g_cleanMode = false;

void notify(const std::string& s) {
    if (!g_cleanMode) showNotification(s.c_str());
    if (s != g_loggedForNotify) logLine(("ViceMenu: " + s).c_str());
    g_loggedForNotify.clear();
    SYSTEMTIME t;
    GetLocalTime(&t);
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "%02u:%02u:%02u", t.wHour, t.wMinute, t.wSecond);
    std::lock_guard<std::mutex> lock(g_activityLock);
    g_activity.push_front({stamp, s});
    if (g_activity.size() > 40) g_activity.pop_back();
}

Ped me() { return PLAYER::PLAYER_PED_ID(); }

Vehicle myVehicle() { return PED::GET_VEHICLE_PED_IS_USING(me(), FALSE); }

// What moves when the player moves: the vehicle when driving.
Entity mover() {
    Vehicle v = myVehicle();
    return v.valid() ? v : me();
}

Vector3 g_undoSpot{};
bool g_undoValid = false;
// Every teleport of you (or the vehicle you drive) remembers where you were, for Teleport > Undo last teleport.
void teleport(Entity e, Vector3 p) {
    if (e.valid() && e == mover()) {
        g_undoSpot = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        g_undoValid = true;
    }
    ENTITY::SET_ENTITY_COORDS(e, p, FALSE, FALSE, FALSE, FALSE, -1.0f);
}
// Moves without remembering: the per-frame and follow-up steps (no-clip, freecam, the second stage of the waypoint
// teleport), so Undo goes back to where the user started, not to a spot half way.
void placeAt(Entity e, Vector3 p) { ENTITY::SET_ENTITY_COORDS(e, p, FALSE, FALSE, FALSE, FALSE, -1.0f); }

bool groundZ(Vector3 at, float* z) {
    // The native writes whole 16-byte vectors: both targets must be 16-byte aligned. With plain locals every probe that
    // FOUND ground faulted (0xC0000005 in the logs up to 2026-12-16) and three of those blocked it for the session.
    alignas(16) float normal[4] = {};
    alignas(16) float found[4] = {};
    at.z = 1000.f;
    if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(at, reinterpret_cast<Any>(found), reinterpret_cast<Any>(normal)))
        return false;
    if (!std::isfinite(found[0])) return false;
    *z = found[0];
    return true;
}

// Any window of this process in front (the game's or the menu overlay's); under Wine / Proton also no foreground window
// at all, which the compositor's focus can mean there (issue #5, 2026-12-20).
bool gameInFront() {
    static const bool wine = [] {
        const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        return nt && GetProcAddress(nt, "wine_get_version") != nullptr;
    }();
    HWND fg = GetForegroundWindow();
    if (!fg) return wine;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}
bool keyDown(int vk) {
    return gameInFront() && GetAsyncKeyState(vk) < 0;
}
// The same, but read past ViceHook's input block (keyDownRaw): for features that block the game's keyboard
// themselves (freecam) and still need the keys. GetAsyncKeyState answers "up" to plugins while a block is on.
bool keyHeld(int vk) {
    return gameInFront() && keyDownRaw(vk);
}

// ---------------------------------------------------------------------------
// State of the features
// ---------------------------------------------------------------------------
struct {
    bool god, neverWanted, policeIgnore, everyoneIgnore, noRagdoll, invisible, stamina, fastRun, freeze;
    int runRate = 2;  // index into kRates
    bool infAmmo;
    bool vehGod, vehAutoRepair, seatbelt, vehInvisible;
    bool noclip;
    bool clockFrozen, clockSync;
    int timeScale;  // index into kScales
    int weather;
    bool holdWeather;
    int traffic = 4, peds = 4;  // index into kDensity; 4 = 1.0 (normal)
    bool noCops, noTrains, noBoats;
    bool showCoords, showSpeed;
    int savedWanted = -1;
    int wanted;  // choice for "Set wanted level"
    bool superJump, explosiveAmmo, oneShot;
    int power;   // index into kPower; 0 = normal
    bool fleePeds;
    int gravity; // SET_GRAVITY_LEVEL 0..3
} S;

const float kRates[] = {1.25f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 5.0f};
const float kScales[] = {1.0f, 0.75f, 0.5f, 0.25f};
const float kDensity[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
namespace vhgs { extern bool g_densNative[2]; }  // game_state.inc: Parked cars / Scenario people set their native themselves
const float kPower[] = {1.0f, 2.0f, 5.0f, 10.0f, 25.0f, 50.0f};
const char* kGravity[] = {"Normal", "Low", "Very low", "None"};
const float kRain[] = {0.0f, 0.25f, 0.5f, 1.0f};
const float kWind[] = {0.0f, 3.0f, 8.0f, 12.0f};
int g_rain, g_wind;
const char* kWeathers[] = {"sunny", "am_clear", "highpressure", "am_mixed", "fog", "am_fog", "am_heavyrain",
                           "am_thunder_storm", "am_thunder_lightning_au", "am_tropical_storm", "hurricane"};
const char* kWeatherNames[] = {"Sunny", "Clear", "High pressure", "Mixed", "Fog", "Heavy fog", "Heavy rain",
                               "Thunderstorm", "Lightning", "Tropical storm", "Hurricane"};
const char* kLoadoutNames[] = {"Basic", "Gunslinger", "Heavy", "Stealth"};
// 2026-12-13: the game ignores its cheat collections for the story player (in game: "owned 0 -> 0"), so the player's
// sets are now VINCO groups of the ViceHook 0.9 weapon list, given the game's way (giveWeapon, confirmed in game).
// 2026-12-16: the cheat collections are in no file of this game, so people never got a gun from them either: bodyguards,
// rioters and People Nearby now get one gun each the same way (guard_combat.h, guards.inc).
const char* kLoadoutDescriptions[] = {
    "Pistols, SMGs and shotguns, given one by one the game's way (Give Weapon page).",
    "Every pistol and revolver, given one by one the game's way.",
    "Assault rifles, machine guns, launchers and thrown weapons, given one by one the game's way.",
    "Sniper rifles, tactical rifles, pistols and melee weapons, given one by one the game's way."
};
int g_loadout;


// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------
void heal() {
    Ped p = me();
    ENTITY::SET_ENTITY_HEALTH(p, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), Entity{}, FALSE, FALSE);
    for (int i = 0; i < 6; i++) {  // the six per-ped vitals {current, max}
        float max = PED::VI_GET_PED_VITAL_MAX(p, i);
        if (max > 0) PED::VI_SET_PED_VITAL(p, max, i);
    }
}

void clearWanted() {
    PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
}

void setWanted(int level) {
    clearWanted();
    if (level > 0) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), level);
}

// A push up (and forward): no velocity getter exists, so the direction comes from the heading.
void launch(Entity e, float forward, float up) {
    Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
    ENTITY::SET_ENTITY_VELOCITY(e, vec(f.x * forward, f.y * forward, up));
}

void enterNearestVehicle() {
    Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    Vehicle v = VEHICLE::GET_CLOSEST_VEHICLE(p, 50.f, 0, 70);
    if (!v.valid()) return notify("No vehicle within 50 m");
    PED::SET_PED_INTO_VEHICLE(me(), v, -1);
}

Ped otherCharacter() { return PLAYER::VI_GET_SECONDARY_PLAYER_PED(); }

void bringOtherCharacter() {
    Ped o = otherCharacter();
    if (!o.valid()) return notify("The other character is not available");
    teleport(o, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0, 2.5f, 0)));
    notify("Brought the other character");
}

void goToOtherCharacter() {
    Ped o = otherCharacter();
    if (!o.valid()) return notify("The other character is not available");
    Vector3 p = ENTITY::GET_ENTITY_COORDS(o, FALSE);
    if (p.z < -100.f || p.z > 3000.f) return notify("The other character is parked off the map");
    teleport(mover(), ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(o, vec(0, -2.5f, 0)));
}

void vehicleDoors(bool open) {
    Vehicle v = myVehicle();
    if (!v.valid()) return notify("Not in a vehicle");
    if (!open) return VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE);
    for (int d = 0; d < 6; d++) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, FALSE, FALSE);
}

void fixTyres() {
    Vehicle v = myVehicle();
    if (!v.valid()) return notify("Not in a vehicle");
    for (int t = 0; t < 8; t++) VEHICLE::SET_VEHICLE_TYRE_FIXED(v, t);
}

void repairVehicle() {
    Vehicle v = myVehicle();
    if (!v.valid()) return notify("Not in a vehicle");
    VEHICLE::SET_VEHICLE_FIXED(v);
    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_BODY_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f);
}

void flipVehicle() {
    Vehicle v = myVehicle();
    if (!v.valid()) return notify("Not in a vehicle");
    Vector3 r = ENTITY::GET_ENTITY_ROTATION(v, 2);
    ENTITY::SET_ENTITY_ROTATION(v, vec(0, 0, r.z), 2, TRUE);
}

void boost(float add) {
    Vehicle v = myVehicle();
    if (!v.valid()) return notify("Not in a vehicle");
    float speed = add == 0 ? 0 : ENTITY::GET_ENTITY_SPEED(v) + add;
    VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, speed, FALSE);
}

void step(float fwd, float up) {
    Entity e = mover();
    Vector3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(e, vec(0, fwd, up));
    teleport(e, p);
}

// Teleport to the map waypoint: held over it at a few heights until the game has ground there (it streams around the
// player, so 800 m up never loaded anything), then put on the ground once the answer stays the same. The heights and
// the settling follow ACDevkit/Kerosene's teleport (MIT).
struct {
    int phase;  // 0 idle, 1 looking for ground, 2 settling on it
    Vector3 dest;
    Entity mover;
    std::size_t step = 0;
    float ground = 0.f;
    ULONGLONG started = 0, stepUntil = 0, sameSince = 0;
    bool afloat = false;  // a vehicle that was in the water when the teleport began (a boat): it may land on water
} g_tp;
struct TpStep { float height; int ms; };
constexpr TpStep kTpSteps[] = {{40.f, 1400}, {140.f, 700}, {8.f, 700}, {280.f, 600}, {450.f, 600}, {650.f, 600}, {850.f, 600}};
constexpr ULONGLONG kTpBudgetMs = 10000, kTpSettleMs = 250, kTpSettleMaxMs = 1500;
std::string g_tpWhat = "the waypoint";  // what the held teleport goes to (waypoint, landmark)

// The map's own waypoint place (x, y, ground z floats at image+0x076CFCE0, build 1794606036; found by
// KillianG/gta6-mod-sdk, teleport with it confirmed in game by ghst-trainer users). Copied, never dereferenced.
constexpr uint64_t kRvaWaypointPlace = 0x076CFCE0;
std::size_t copyGameMemory(uint64_t address, void* out, std::size_t bytes);
bool gameCodeMatches(uint64_t address, const uint8_t* want, std::size_t size);
bool readWaypointPlace(Vector3* out) {
    if (!vhcompat::known()) return false;
    float xyz[3] = {};
    if (copyGameMemory(reinterpret_cast<uintptr_t>(getGameBase()) + kRvaWaypointPlace, xyz, sizeof(xyz)) != sizeof(xyz))
        return false;
    for (float f : xyz)
        if (!(f > -20000.f && f < 20000.f)) return false;
    if (xyz[0] == 0.f && xyz[1] == 0.f) return false;
    *out = vec(xyz[0], xyz[1], xyz[2]);
    return true;
}

float tpHeight() {  // the place's own height first, when it has one
    const std::size_t n = std::size(kTpSteps);
    if (g_tp.dest.z > 1.f) return g_tp.step == 0 ? g_tp.dest.z + 30.f : kTpSteps[(g_tp.step - 1) % n].height;
    return kTpSteps[g_tp.step % n].height;
}
int tpStepMs() {
    const std::size_t n = std::size(kTpSteps);
    if (g_tp.dest.z > 1.f) return g_tp.step == 0 ? 900 : kTpSteps[(g_tp.step - 1) % n].ms;
    return kTpSteps[g_tp.step % n].ms;
}
void beginTeleport(Vector3 dest, const std::string& what) {
    const ULONGLONG now = GetTickCount64();
    g_tp.dest = dest;
    g_tpWhat = what;
    g_tp.mover = mover();
    if (!g_tp.mover.valid()) return;
    g_tp.afloat = !ENTITY::IS_ENTITY_A_PED(g_tp.mover) && ENTITY::IS_ENTITY_IN_WATER(g_tp.mover);
    g_tp.phase = 1;
    g_tp.step = 0;
    g_tp.started = now;
    g_tp.stepUntil = now + static_cast<ULONGLONG>(tpStepMs());
    teleport(g_tp.mover, vec(dest.x, dest.y, tpHeight()));
}
void startWaypointTeleport() {
    if (!HUD::IS_WAYPOINT_ACTIVE()) return notify("No waypoint set");
    g_tp.dest = MAP::_GET_WAYPOINT_COORDS();
    Vector3 place{};
    const bool havePlace = readWaypointPlace(&place);
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: waypoint reads: native %.1f %.1f %.1f; map place %s %.1f %.1f %.1f", g_tp.dest.x,
             g_tp.dest.y, g_tp.dest.z, havePlace ? "ok" : "none", place.x, place.y, place.z);
    logLine(b);
    // The native can come back empty; the map's own place is the confirmed fallback.
    if (g_tp.dest.x == 0.f && g_tp.dest.y == 0.f) {
        if (!havePlace) return notify("Waypoint position not readable");
        g_tp.dest = place;
    }
    beginTeleport(g_tp.dest, "the waypoint");
}

// The calm water surface at x, y when it lies above the ground found there.
bool waterAbove(float x, float y, float ground, float* out) {
    if (!nativeExists(0x5D9D3FC0230C96F5ull)) return false;
    for (const float ref : {ground + 3.f, std::max(ground, 0.f) + 40.f}) {
        alignas(16) float h[4] = {};
        if (!WATER::GET_WATER_HEIGHT_NO_WAVES(vec(x, y, ref), reinterpret_cast<Any>(h))) continue;
        if (std::isfinite(h[0]) && h[0] > ground + 0.3f && h[0] < ground + 80.f && h[0] > -20.f && h[0] < 300.f) {
            *out = h[0];
            return true;
        }
    }
    return false;
}
void endTeleport(float z, const std::string& text) {
    const Entity e = g_tp.mover;
    g_tp.phase = 0;
    placeAt(e, vec(g_tp.dest.x, g_tp.dest.y, z));
    if (!S.noclip && !(S.freeze && e == me())) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    ENTITY::SET_ENTITY_VELOCITY(e, vec(0.f, 0.f, 0.f));
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: teleport: %s at %.1f %.1f %.1f after %llu ms, height step %zu", text.c_str(), g_tp.dest.x,
             g_tp.dest.y, z, static_cast<unsigned long long>(GetTickCount64() - g_tp.started), g_tp.step);
    logLine(b);
    notify(text);
}

void tickWaypointTeleport() {
    if (g_tp.phase == 0) return;
    const ULONGLONG now = GetTickCount64();
    const Entity e = g_tp.mover;
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || e != mover()) {  // you got out or became someone else meanwhile
        g_tp.phase = 0;
        if (e.valid() && ENTITY::DOES_ENTITY_EXIST(e) && !S.freeze) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
        return notify("Teleport stopped: you changed vehicle or character");
    }
    const Vector3 d = g_tp.dest;
    const float lift = ENTITY::IS_ENTITY_A_PED(e) ? 1.0f : 1.3f;
    if (!S.noclip) ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    float z = 0.f;
    if (g_tp.phase == 1) {
        const float h = tpHeight();
        STREAMING::REQUEST_COLLISION_AT_COORD(vec(d.x, d.y, h));
        if (h > 60.f) STREAMING::REQUEST_COLLISION_AT_COORD(vec(d.x, d.y, 20.f));
        placeAt(e, vec(d.x, d.y, h));
        if (groundZ(d, &z)) {
            g_tp.phase = 2;
            g_tp.ground = z;
            g_tp.stepUntil = now + kTpSettleMaxMs;
            g_tp.sameSince = now;
            return;
        }
        if (now - g_tp.started >= kTpBudgetMs) {
            if (waterAbove(d.x, d.y, -30.f, &z)) return endTeleport(z + lift, "Teleported to " + g_tpWhat + " (on the water)");
            return endTeleport(d.z > 1.f ? d.z + lift : 40.f, "Ground did not load: placed at the height of " + g_tpWhat);
        }
        if (now >= g_tp.stepUntil) {
            ++g_tp.step;
            g_tp.stepUntil = now + static_cast<ULONGLONG>(tpStepMs());
        }
        return;
    }
    STREAMING::REQUEST_COLLISION_AT_COORD(vec(d.x, d.y, g_tp.ground));
    placeAt(e, vec(d.x, d.y, g_tp.ground + lift));
    if (groundZ(d, &z) && std::fabs(z - g_tp.ground) > 0.3f) {  // more detail came in (a roof, a hilltop): follow it
        g_tp.ground = z;
        g_tp.sameSince = now;
    }
    const bool loaded = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(e) != FALSE;
    if (now < g_tp.stepUntil && (now - g_tp.sameSince < kTpSettleMs || !loaded)) return;
    float wz0 = 0.f;
    const bool wet = waterAbove(d.x, d.y, g_tp.ground, &wz0);
    if (!g_tp.afloat && (wet || g_tp.ground < -0.5f)) {
        // Ground under water: the nearest dry ground within 150 m instead, if there is any (method from upstream
        // ViceHook 0.15.0, MIT). Rings of probes, nearest first; only the water case pays for them.
        const float w = wet ? wz0 : 0.f;
        for (float r : {5.f, 10.f, 20.f, 30.f, 50.f, 75.f, 100.f, 150.f}) {
            const int steps = r > 30.f ? 16 : 8;
            for (int a = 0; a < steps; a++) {
                const float t = a * 6.283185f / steps;
                const Vector3 p = vec(d.x + r * std::cos(t), d.y + r * std::sin(t), 0.f);
                float gz = 0.f, wz = 0.f;
                if (!groundZ(p, &gz) || gz < w + 0.2f || waterAbove(p.x, p.y, gz, &wz)) continue;
                g_tp.dest.x = p.x, g_tp.dest.y = p.y;
                char b[160];
                snprintf(b, sizeof(b), "ViceMenu: teleport: water at the target, dry ground %.0f m away", r);
                logLine(b);
                return endTeleport(gz + lift, "Teleported to " + g_tpWhat + " (nearest dry ground, " + std::to_string(int(r)) + " m)");
            }
        }
        if (!wet) return endTeleport(lift, "Teleported to " + g_tpWhat + " (sea level)");
        return endTeleport(w + lift, "Teleported to " + g_tpWhat + " (on the water)");
    }
    endTeleport(g_tp.ground + lift, "Teleported to " + g_tpWhat);
}

bool g_weatherOwned = false;  // weather set by the menu this session (Fix game weather leaves it alone)
void setWeather(int i) {
    g_weatherOwned = true;
    MISC::SET_WEATHER_TYPE(joaat(kWeathers[i]), TRUE, FALSE, TRUE, 0.0f, FALSE, FALSE);
}

void addHours(int h) {
    int hour = ((CLOCK::GET_CLOCK_HOURS() + h) % 24 + 24) % 24;
    CLOCK::SET_CLOCK_TIME(hour, CLOCK::GET_CLOCK_MINUTES(), 0, FALSE);
    char buf[32];
    snprintf(buf, sizeof(buf), "Time %02d:%02d", hour, CLOCK::GET_CLOCK_MINUTES());
    notify(buf);
}

// ---------------------------------------------------------------------------
// Held features: re-applied while on
// ---------------------------------------------------------------------------
ULONGLONG g_lastSlow;

void tickNoclip() {
    Entity e = mover();
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    ENTITY::SET_ENTITY_COLLISION(e, FALSE, FALSE, FALSE);
    Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    Vector3 c = CAM::GET_GAMEPLAY_CAM_COORD();
    // The camera looks at the player, so camera -> player is the view direction
    // (no need to know whether camera angles are degrees or radians here).
    float dx = p.x - c.x, dy = p.y - c.y, dz = p.z - c.z;
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.01f) return;
    dx /= len, dy /= len, dz /= len;
    float speed = (keyDown(VK_SHIFT) ? 60.f : 15.f) * MISC::GET_FRAME_TIME();
    float f = (keyDown('W') ? 1.f : 0.f) - (keyDown('S') ? 1.f : 0.f);
    float u = (keyDown(VK_SPACE) ? 1.f : 0.f) - (keyDown(VK_CONTROL) ? 1.f : 0.f);
    if (f == 0 && u == 0) return;
    placeAt(e, vec(p.x + dx * f * speed, p.y + dy * f * speed, p.z + dz * f * speed + u * speed));
}

void stopNoclip() {
    Entity e = mover();
    ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    ENTITY::SET_ENTITY_COLLISION(e, TRUE, TRUE, FALSE);
}

bool g_jumpBoosted;
void tickSuperJump(Ped p) {
    bool jumping = PED::IS_PED_JUMPING(p);
    if (jumping && !g_jumpBoosted) launch(p, 8.f, 16.f);
    g_jumpBoosted = jumping;
}

// Explosive bullets / one-shot kills: act on what the player aims at while shooting.
void tickAimedShots(Ped p) {
    if (!PED::IS_PED_SHOOTING(p)) return;
    Entity target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) ||
        !target.valid())
        return;
    if (S.oneShot && ENTITY::IS_ENTITY_A_PED(target)) ENTITY::SET_ENTITY_HEALTH(target, 0, p, FALSE, FALSE);
    // Tag 0 = grenade (1.0.2.1 eExplosionTag, VISE docs; tag 2 is the Molotov, only fire)
    if (S.explosiveAmmo) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(target, FALSE), 0, 1.0f, TRUE, FALSE, 0.5f);
}

// ---------------------------------------------------------------------------
// Labs (System > Labs): new features behind one master switch, OFF by default. Every native
// here is in the build's NativeDB with this exact argument list, but only "corroborated"
// (name matches the code), not verified in game. Nothing is applied while the master is OFF.
// ---------------------------------------------------------------------------
bool g_labsEnabled = false;
void myVehiclesAddCurrent(const char* source, bool quiet);
void myVehiclesTick();
bool g_infiniteBreath = false;  // confirmed in game 2026-12-11, was the Lab row "Infinite underwater breath"
// Infinite focus [Lab]: _SET_PLAYER_SPECIAL_ABILITY_METER 0x74C5D2DAF356C98E(ped, slot, fraction) - signature from
// VISE (h, i32, f32, 1.0.2.1) and LeonidaX (Entity ped, int slot, float frac). Which slot is the focus meter is not
// known: the slot is a choice, and the read-back of VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT goes to the log.
bool g_infiniteFocus = false;
int g_focusSlot = 0;
ULONGLONG g_focusNextLog = 0;
// Police / everyone ignore you: the table lists an entity, but GET_PLAYER_WANTED_LEVEL is listed the same way and only
// works with the player's index. Both forms are sent, as Kerosene 0.12.1 does (its issue #207); the wrong one names nobody.
constexpr uint64_t kIgnoreEveryone = 0x76DA47ADCB9CF589ull, kIgnorePolice = 0x3CDC5451252F7504ull;
void setIgnore(uint64_t native, const Ped& p, bool on) {
    vh::invoke<void>(native, p, on ? TRUE : FALSE);
    vh::invoke<void>(native, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
}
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
        snprintf(b, sizeof(b), "ViceMenu: infinite focus: meter(player, slot %d, 1.0); read back slot %d = %.3f", slot, slot,
                 PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, slot));
        logLine(b);
    }
}
struct LabsState {
    bool strong = false;     // VEHICLE::SET_VEHICLE_STRONG
    bool noExplode = false;  // VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, FALSE)
    bool noLockon = false;   // VEHICLE::SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(v, FALSE)
    // From the user's cheat table gta6_v6.5.CT (native hash + argument values as the table passes them):
    bool armour = false;       // refill every worn armour slot (VI_GET_PED_VITAL_MAX + 0xD4074D363491668F)
    bool fuel = false;         // 0x27AF2B2CB362AC7B(vehicle, 1.0): _SET_PETROL_LEVEL_FRACTION (vi-natives), refill
    bool nightVision = false;  // 0x2F40D851A5AE175E(TRUE/FALSE): the table's native night vision
    // From oakboat/gta6master (MIT, same build):
    bool proofs = false;       // SET_ENTITY_PROOFS(ped, 0xFF, FALSE), the old mask is read first and put back
    bool nitro = false;        // 0xF8608BD96BB7A1E7(vehicle, 1.0): nitro refill per gta6master (the table calls it fuel)
} g_labs;
// First-person view: 0xF800DCFF50A3EC2B(TRUE/FALSE) once per change (cheat table). Confirmed in game 2026-12-08,
// so it is a normal Display row now and no longer reset by the Labs switch.
bool g_firstPerson = false;
// Confirmed in game 2026-12-08, so normal rows now (not reset by the Labs switch):
bool g_freezeTimers = false;    // Freeze mission timers: ViceHook stops the game scripts' GET_GAME_TIMER
bool g_animalsIgnore = false;   // hunting: animals near you stop reacting to you (2026-12-12)
void animalsIgnoreRelease();
bool g_calmBystanders = false;  // EVENT::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME every frame
bool g_reserveAmmo = false;     // WEAPON 0xB97496400434A90C(ped, TRUE): infinite reserve ammo, FALSE when OFF
// Proof mask saved before "Full damage proofs" changed it, per ped.
struct { bool valid = false; Ped ped; Hash mask = 0; } g_proofsSaved;
// "Survives heavy explosions": the vehicle's own proof mask before it was set to 0xFF (round 11). SET_ENTITY_PROOFS
// (entity, mask, p2) unpacks 8 proof bits (hexm static analysis); which bit is the explosion proof is not known, so
// all eight are set - that also covers bullets, fire and collisions. The old mask is read first and put back.
struct { bool valid = false; Vehicle veh; Hash mask = 0; } g_vehProofsSaved;
int g_labsTeleportIndex = 1;
// Larp maps the left mouse button to the right trigger (fire / accelerate) itself, controls.ini cannot unbind it.
// ON: while the menu is closed and the player sits in a vehicle without aiming (right button up), the left button's
// press is kept from the game (ViceHook VH_BLOCK_LEFT_CLICK, needs the ViceHook.dll of round 11). Aiming + left click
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
    g_vehGodApplied = Vehicle{};
    if (!v.valid() || !ENTITY::DOES_ENTITY_EXIST(v)) return;
    ENTITY::SET_ENTITY_INVINCIBLE(v, FALSE);
    VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, TRUE);
    VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, TRUE);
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
        snprintf(b, sizeof(b), "ViceMenu: vehicle proofs before 'survives explosions': 0x%08X", g_vehProofsSaved.mask);
        logLine(b);
    }
    VEHICLE::SET_VEHICLE_EXPLODES_ON_HIGH_EXPLOSION_DAMAGE(v, FALSE);
    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_DAMAGE(v, TRUE);
    VEHICLE::SET_DISABLE_VEHICLE_PETROL_TANK_FIRES(v, TRUE);
    ENTITY::SET_ENTITY_PROOFS(v, 0xFF, FALSE);
}

// Map reveal as the table does it: a 131-column grid of 128 m cells from (-16384, -16384), 0x16B59
// cells in all, map hash 0x36548962; a cell is revealed only if 0x7F9AA9034D23A7FB says it is not
// yet. Spread over frames (200 cells per frame, about 8 s at 60 fps) so no frame stalls.
constexpr uint32_t kFowCells = 0x16B59, kFowColumns = 0x131, kFowPerFrame = 200;  // CE assembler numbers are hex: 305 x 305 grid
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

// Every worn armour slot (0..5) with a maximum above 0 is set to that maximum, as the table does.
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

// All eight proof bits, as gta6master does it; their single meanings are unknown, so only "all" is offered.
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
void labsSetNightVision(bool on) {
    _UNNAMED::_0x2F40D851A5AE175E(on ? TRUE : FALSE);
    if (!on) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();  // the table clears the filter when switching off
    g_nightVisionChecks = on ? 3 : 0;
    logLine(on ? "ViceMenu: night vision: started (effect 0xBA6F5E18)" : "ViceMenu: night vision: stopped");
}
void tickNightVision() {  // every 0.5 s while the row is ON
    const bool using_ = GRAPHICS::GET_USINGNIGHTVISION() != FALSE;
    if (g_nightVisionChecks > 0) {
        --g_nightVisionChecks;
        logLine(using_ ? "ViceMenu: night vision: GET_USINGNIGHTVISION = 1 (the game shows it)"
                       : "ViceMenu: night vision: GET_USINGNIGHTVISION = 0");
    }
    if (!using_) _UNNAMED::_0x2F40D851A5AE175E(TRUE);
}

void tickLabsFrame() {
    if (g_calmBystanders) EVENT::SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME();  // confirmed: not a Lab row any more
    tickMapReveal();                                                      // confirmed: not a Lab row any more
}

// ---- More cheat-table features ([Lab]); every call and argument as the table passes it (see
// cheat-table comparison, re-check). Each is re-applied every 0.5 s while ON and undone when OFF. ----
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
const float kTopSpeeds[] = {0.f, -50.f, 25.f, 50.f, 75.f, 100.f};
const float kTopSpeedPower[] = {1.f, 1.f, 2.f, 4.f, 6.f, 10.f};  // engine power to reach the raised limit
// Power control (2026-12-20): with a lot of engine power the wheels spin and the car hardly steers. The game has no
// named grip or handling native in this build, so the extra power is shaped instead, as a traction control does:
// less of it while you steer (A / D or the arrow keys) and while the car pulls away, eased in and out (0.25 s).
// 0 off (full power always), 1 gentle, 2 strong.
int g_powerControl = 1;
float powerShaped(float full, const Vehicle& v) {
    static float factor = 1.f;
    static ULONGLONG at = 0;
    if (full <= 1.f || g_powerControl == 0) { factor = 1.f; return full; }
    const bool steering = keyDown('A') || keyDown('D') || keyDown(VK_LEFT) || keyDown(VK_RIGHT);
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    const float steerKeep = g_powerControl == 2 ? 0.2f : 0.5f, launchKeep = g_powerControl == 2 ? 0.25f : 0.5f;
    float want = steering ? steerKeep : 1.f;
    if (std::isfinite(speed) && speed < 10.f) want *= launchKeep + (1.f - launchKeep) * std::max(0.f, speed) / 10.f;
    const ULONGLONG now = GetTickCount64();
    const float dt = at ? std::clamp((now - at) / 1000.f, 0.f, 0.1f) : 0.f;
    at = now;
    factor += (want - factor) * std::min(1.f, dt * 4.f);
    return 1.f + (full - 1.f) * factor;
}
constexpr int kDamageTypes = 19;  // the table loops type 0..0x12
Hash g_moreWeapon = 0;            // weapon the multiplier was set on
Vehicle g_moreVehicle;            // vehicle the vehicle rows were applied to
struct NamedHash { const char* name; Hash hash; };
const NamedHash kVisionModes[] = {{"Off", 0}, {"Tactical night vision", 0x8655EAC1u}, {"Night vision grade", 0x8074D52Bu},
                                  {"Full bright (+2 EV)", 0x44219129u}};
const NamedHash kUpgrades[] = {{"Nitro kit A", 0x1B6F6504u}, {"Nitro kit B", 0x587B20F4u},
                               {"Bulletproof windows", 0xB8F23806u}, {"Blackout tint", 0xA4BAA01Bu}};
struct TeleportPreset { const char* name; float x, y, z; };
// The table's 25 presets (decoded floats); it places the entity without ground snap, so z is used as given.
const TeleportPreset kTeleportPresets[] = {
    {"Jason's Keys house (Key Lento)", -2349.55f, -5535.81f, 7.10f}, {"Bayside Apartments", -383.37f, 1343.63f, 5.45f},
    {"Pegassi Residences penthouse", -12.13f, -913.20f, 185.37f}, {"Pegassi rooftop gym", -9.59f, -952.46f, 198.38f},
    {"Starlet Motel (Kelly County)", -5339.51f, 3505.03f, 67.00f}, {"Watson Bay safehouse", -4581.84f, -2945.18f, 2.40f},
    {"Y Hotel (Ocean Beach)", 1960.78f, 1572.10f, 4.50f}, {"Vice City downtown", -914.20f, 90.51f, 2.90f},
    {"Vice Beach / Ocean Beach", 1916.43f, 575.27f, 3.50f}, {"Starfish Island", 590.47f, 520.64f, 3.00f},
    {"Little Cuba", -1211.92f, -262.74f, 14.90f}, {"Vice City Intl Airport", -2336.67f, -764.08f, 10.10f},
    {"Port Gellhorn downtown", -6359.52f, 3589.42f, 8.00f}, {"Ambrosia town centre", -3297.92f, 4247.76f, 31.50f},
    {"Mount Kalaga peak", -4252.31f, 6547.13f, 279.87f}, {"Leonida State Prison", -5140.81f, 1631.15f, 26.06f},
    {"Vice City Casino", -107.99f, 3137.20f, 3.00f}, {"NINE1NINE nightclub", -668.68f, 473.12f, 4.50f},
    {"Coast Guard base", -7542.88f, 2011.48f, 2.90f}, {"IAA black site", -5707.83f, -1637.76f, 5.30f},
    {"Presidential bunker", 131.60f, 5293.23f, 3.45f}, {"Underwater research facility", -8783.44f, -6748.31f, -33.60f},
    {"Phil's Ammu-Nation", -1790.53f, -2473.66f, 5.10f}, {"Pay 'n' Spray (downtown)", -631.64f, -254.33f, 3.70f},
    {"Muscle Sands beach gym", 2016.78f, 404.53f, 4.80f}};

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
    if ((bits & kMoreTopSpeed) && !S.power) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
    if (bits & kMoreGravity) VEHICLE::SET_VEHICLE_GRAVITY(v, TRUE);
    if (bits & kMoreContact) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(v, TRUE);
}

// Round 14: peds the multiplier was set on while aiming (moreTickAimedDamage), reset to 1.0 with the player.
struct AimedDamage { Entity ped; Hash weapon; };
std::vector<AimedDamage> g_moreAimedPeds;
constexpr size_t kMaxAimedPeds = 32;
Hash g_moreAimedWeapon = 0;
void moreResetWeapon() {
    if (g_moreWeapon && me().valid()) PED::_0x8260873322470EBB(me(), g_moreWeapon, 1.0f);
    g_moreWeapon = 0;
    for (const AimedDamage& a : g_moreAimedPeds)
        if (a.ped.valid() && ENTITY::DOES_ENTITY_EXIST(a.ped)) PED::_0x8260873322470EBB(a.ped, a.weapon, 1.0f);
    g_moreAimedPeds.clear();
    g_moreAimedWeapon = 0;
}

void moreSetZeroDamage(bool on) {
    const Ped p = me();
    if (!p.valid()) return;
    for (int type = 0; type < kDamageTypes; ++type) PED::_SET_PED_INDEXED_COMPONENT_FLOAT(p, type, on ? 0.0f : 1.0f);
}

// One log line per change, so a test leaves proof in the ViceHook log (2026-12-19).
void moreZeroDamageChanged(bool on) {
    if (!on) moreSetZeroDamage(false);
    logLine(on ? "ViceMenu: zero damage ON: 19 damage types x0.0 on the player, every 0.5 s"
               : "ViceMenu: zero damage OFF: 19 damage types back to x1.0");
}
void proofsChanged(bool on) {
    char b[128];
    if (!on) {
        snprintf(b, sizeof(b), "ViceMenu: full damage proofs OFF: mask 0x%08X put back", g_proofsSaved.valid ? static_cast<unsigned>(g_proofsSaved.mask) : 0u);
        labsRestoreProofs();
    } else {
        snprintf(b, sizeof(b), "ViceMenu: full damage proofs ON: mask before 0x%08X, now 0xFF", me().valid() ? static_cast<unsigned>(ENTITY::GET_ENTITY_PROOFS(me())) : 0u);
    }
    logLine(b);
}
void aiMeleeChanged(int i) {
    if (i == 0) PED::RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER();
    static const char* const names[] = {"off (game reset)", "x0 (none)", "x0.25", "x0.5", "x2", "x5"};
    logLine((std::string("ViceMenu: NPC melee damage ") + names[std::clamp(i, 0, 5)] + (i ? ", set every 0.5 s" : "")).c_str());
}

void moreSetVision(int mode) {
    mode = std::clamp(mode, 0, 3);
    _UNNAMED::_0x2F40D851A5AE175E(FALSE);
    if (mode == 0) return GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    GRAPHICS::_0xDF6B189FEBC2F881(static_cast<int>(kVisionModes[mode].hash));
    GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(1.0f);
}

void moreResetAltDamage();
void playerModelRestore(bool quiet);
extern uint64_t g_swapOriginalModel;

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
        if (g_more.silentSteps) PED::SET_PED_CONFIG_FLAG(p, 61, TRUE);
        if (g_more.altDamage) moreResetAltDamage();
    }
    moreResetWeapon();
    if (g_swapOriginalModel) playerModelRestore(true);
    // Kill engine and No gravity are confirmed rows (not Lab): they stay as they are; only the Lab vehicle rows go back.
    moreRestoreVehicle(kMoreTopSpeed | kMoreContact);
    // Vision filter left Labs 2026-12-20 (confirmed in game): it stays.
    // Zero damage and NPC melee damage left Labs 2026-12-19 (confirmed on VODKA): they stay as well.
    const bool killEngine = g_more.killEngine, noGravity = g_more.noGravity, zeroDamage = g_more.zeroDamage;
    const int aiMelee = g_more.aiMelee;
    g_more = {};
    g_more.killEngine = killEngine;
    g_more.noGravity = noGravity;
    g_more.zeroDamage = zeroDamage;
    g_more.aiMelee = aiMelee;
}

// In game 2026-12-08 the multiplier showed no effect. Its sibling 0x3E81CFC1C0233E07(ped, type, x) ("Zero damage")
// scales the damage the ped *takes*, so 0x8260873322470EBB(ped, weapon, x) on the player may scale what the player
// takes from that weapon, not what it deals. Test: the same call on the ped you aim at while shooting (the target then
// takes x from your weapon). Every change of weapon/target state is logged once to the ViceHook log (ViceLogs).
void moreLogWeaponDamage(bool read, Hash weapon) {
    static int lastState = -2;
    static Hash lastWeapon = 0;
    const int state = read ? (weapon ? 1 : 0) : -1;
    if (state == lastState && weapon == lastWeapon) return;
    lastState = state;
    lastWeapon = weapon;
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: weapon damage x%.0f: GET_CURRENT_PED_WEAPON %s, weapon 0x%08X%s",
             kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)], read ? "ok" : "returned FALSE", weapon,
             state == 1 ? " - set on the player; aimed targets get it while you shoot" : " - nothing set");
    logLine(b);
}

void moreTickAimedDamage(Ped p) {
    if (g_more.weaponMult <= 0 || !g_moreWeapon || !PED::IS_PED_SHOOTING(p)) return;
    Entity target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) ||
        !target.valid() || !ENTITY::IS_ENTITY_A_PED(target))
        return;
    bool known = false;
    for (const AimedDamage& a : g_moreAimedPeds) known = known || (a.ped == target && a.weapon == g_moreWeapon);
    if (!known) {
        if (g_moreAimedPeds.size() >= kMaxAimedPeds) return;  // the list is full: set nothing that cannot be reset
        g_moreAimedPeds.push_back({target, g_moreWeapon});
    }
    PED::_0x8260873322470EBB(target, g_moreWeapon, kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)]);
    if (g_moreAimedWeapon != g_moreWeapon) {
        g_moreAimedWeapon = g_moreWeapon;
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: weapon damage: multiplier also set on an aimed ped for weapon 0x%08X", g_moreWeapon);
        logLine(b);
    }
}

// Second damage candidate (research round 3, 2026-12-08): SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER 0xEE484EF528851B79,
// 3 cells (ped = 2, float). NativeDB confidence "guide-order-conflict": the name is a third-party guess that contradicts
// the code layout, so what it scales is unknown. The two getters of the DB (0x6FC6758E4241EB7C inferred-medium,
// 0xF51D11EB6C918352 guide-order-conflict) are read back once per change; if one returns x, it reads the field the
// setter writes. Everything goes to the ViceHook log (ViceLogs).
int g_altDamageLogged = -1;  // last value logged; -1 after Off so the next On logs again
void moreTickAltDamage(Ped p) {
    int& lastLogged = g_altDamageLogged;
    const float x = kWeaponMults[std::clamp(g_more.altDamage, 0, 5)];
    PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(p, x);
    if (lastLogged == g_more.altDamage) return;
    lastLogged = g_more.altDamage;
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: weapon damage (alt) x%.0f: SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player); "
             "read back 0x6FC6=%.3f, 0xF51D=%.3f", x, PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(p),
             PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D(p));
    logLine(b);
}

void moreResetAltDamage() {
    g_altDamageLogged = -1;
    if (!me().valid()) return;
    PED::SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me(), 1.0f);
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: weapon damage (alt) off: set 1.0; read back 0x6FC6=%.3f, 0xF51D=%.3f",
             PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(me()), PED::GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D(me()));
    logLine(b);
}

void moreTick(Ped p) {
    if (p.valid()) {
        if (g_more.altDamage > 0) moreTickAltDamage(p);
        if (g_more.policeOff) MISC::_0xBD98CF676638B3A1(TRUE);
        if (g_more.noReports) _UNNAMED::_0xD41C3E867A5D4652(TRUE);
        if (g_more.silentSteps) PED::SET_PED_CONFIG_FLAG(p, 61, FALSE);
        if (g_more.weaponMult > 0) {
            // GET_CURRENT_PED_WEAPON writes the hash through the pointer in its second cell, as the table passes it.
            alignas(8) uint64_t weapon = 0;
            const BOOL read = WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(&weapon), 0, TRUE);
            const Hash hash = read ? static_cast<Hash>(weapon) : 0;
            if (read) {
                if (hash != g_moreWeapon) moreResetWeapon();
                if (hash) {
                    PED::_0x8260873322470EBB(p, hash, kWeaponMults[std::clamp(g_more.weaponMult, 0, 5)]);
                    g_moreWeapon = hash;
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
    if (!S.power && kTopSpeedPower[i] <= 1.f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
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
    const bool labTopSpeed = g_labsEnabled && g_more.topSpeed > 0, labContact = g_labsEnabled && g_more.noContactBoom;
    const int want = (g_more.killEngine ? kMoreEngine : 0) | (labTopSpeed ? kMoreTopSpeed : 0) |
                     (g_more.noGravity ? kMoreGravity : 0) | (labContact ? kMoreContact : 0);
    if (g_moreApplied & ~want) moreRestoreVehicle(g_moreApplied & ~want);
    if (!want) return;
    if (want & kMoreEngine) VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, TRUE);
    if (want & kMoreTopSpeed) VEHICLE::MODIFY_VEHICLE_TOP_SPEED(v, kTopSpeeds[std::clamp(g_more.topSpeed, 0, 5)]);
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
    const int index = g_labsEnabled ? std::clamp(g_more.topSpeed, 0, 5) : 0;
    const Vehicle v = index ? myVehicle() : Vehicle{};
    if (s_car.valid() && (!(v == s_car) || index != s_index)) {
        if (s_best > 5.f) {
            char b[160];
            snprintf(b, sizeof(b), "ViceMenu: top speed %+.0f%%: fastest %.0f mph, this vehicle's normal limit %.0f mph",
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
    if (!S.power && kTopSpeedPower[index] > 1.f) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, powerShaped(kTopSpeedPower[index], v));
}

// Radio: station ids are 32-bit hashes; GET_RADIO_STATION_NAME(index) returns the hash in this build.
// Round 14 (2026-12-09): the "tune" call VISE used, 0xBB4785FF35F169D8(entity, station, TRUE, FALSE), is
// GIVE_WEAPON_COMPONENT_TO_ENTITY on hexm, and the game refused it on the vehicle in our test - removed.
// Round 18 (2026-12-11): VISE's disassembly and vi-natives both name that hash AUDIO _CHANGE_ENTITY_RADIO_STATION
// (CPhysical radio emitter). The in-game refusal stands, so the row stays off until a new test with VISE's
// station list (GET_NUM_UNLOCKED_RADIO_STATIONS + GET_RADIO_STATION_NAME) shows a station change.
// Research round 3 (2026-12-08): the replacement hashes the reports offered (SET_VEH_RADIO_STATION etc.) do not exist
// in this build. What does exist (NativeDB, corroborated) is used for diagnosis: DOES_PLAYER_VEH_HAVE_RADIO,
// GET_PLAYER_RADIO_STATION_INDEX, IS_RADIO_RETUNING - logged before the call, right after it and 1.5 s later (a retune
// may take a moment) - and SKIP_RADIO_FORWARD as a second way to change the station.
int g_radioReadbackAt = 0;           // GET_GAME_TIMER time of the delayed read-back, 0 = none pending
const char* g_radioReadbackWhat = "";
std::string radioState() {
    char b[96];
    snprintf(b, sizeof(b), "has radio %s, station index %d, retuning %s", AUDIO::DOES_PLAYER_VEH_HAVE_RADIO() ? "yes" : "no",
             AUDIO::GET_PLAYER_RADIO_STATION_INDEX(), AUDIO::IS_RADIO_RETUNING() ? "yes" : "no");
    return b;
}
void radioScheduleReadback(const char* what) {
    g_radioReadbackAt = MISC::GET_GAME_TIMER() + 1500;
    g_radioReadbackWhat = what;
}
void tickRadioReadback() {
    if (!g_radioReadbackAt || MISC::GET_GAME_TIMER() < g_radioReadbackAt) return;
    g_radioReadbackAt = 0;
    logLine((std::string("ViceMenu: Radio ") + g_radioReadbackWhat + " +1.5 s: " + radioState()).c_str());
}
void moreRadioSkip(bool quiet = false) {  // quiet: the NUM * key (game_state.inc), no notification
    const Vehicle v = myVehicle();
    if (!v.valid()) return quiet ? void() : notify("Get into a vehicle first");
    const std::string before = radioState();
    AUDIO::SKIP_RADIO_FORWARD();
    logLine(("ViceMenu: Radio skip forward (SKIP_RADIO_FORWARD) | before: " + before + " | after: " + radioState()).c_str());
    radioScheduleReadback("skip forward");
    if (!quiet) notify("Radio: skip forward sent - result in the ViceHook log (ViceLogs)");
}

// ---- Research round 3 follow-ups (2026-12-08). All natives below are in the NativeDB with the cell counts used.

// Focus meter, read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(ped, slot) -> float (inferred-medium) for slots 0..3
// (the slot range the explorer notes use), plus IS_SPECIAL_ABILITY_ENABLED / IS_SPECIAL_ABILITY_ACTIVE (corroborated).
// Nothing is written; the values go to the log so a later "fill focus" row knows which slot is the meter.
void focusReadMeter() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    std::string line = "ViceMenu: focus meter (read only):";
    char b[96];
    for (int slot = 0; slot < 4; ++slot) {
        snprintf(b, sizeof(b), " slot %d amount %.3f enabled %s active %s;", slot,
                 PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, slot), PLAYER::IS_SPECIAL_ABILITY_ENABLED(p, slot) ? "yes" : "no",
                 PLAYER::IS_SPECIAL_ABILITY_ACTIVE(p, slot) ? "yes" : "no");
        line += b;
    }
    logLine(line.c_str());
    snprintf(b, sizeof(b), "Focus slot 0: %.3f (all slots in the ViceHook log (ViceLogs))", PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, 0));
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

// Round 13 (2026-12-08): DISABLED. hexm's static analysis shows 0x895CEAF912BFC7FF is NOT SET_PLAYER_MODEL but an
// unnamed PLAYER function (BOOL, const char*, BOOL) on a global (1 script call); our NativeDB name was wrong. The model
// key was passed where it reads a string pointer. In game the model stayed the same (log 21:50). No native is called
// any more until a real player-model native is found. Old note follows.
// Player model swap: SET_PLAYER_MODEL 0x895CEAF912BFC7FF (int, uint, bool; corroborated). Model cells carry the full
// 64-bit model key in this build (GET_ENTITY_MODEL returns it, the discovery logger uses it), so the key is passed as
// a 64-bit cell - never cut to the 32-bit Hash of the SDK wrapper. The int is the player index (GET_PLAYER_INDEX);
// the bool's meaning is unknown and stays FALSE. The model is copied from a ped that exists in the world, so it is
// loaded. Risky: the save, missions, outfit and weapons can depend on the player model - swap back before saving.
constexpr uint64_t kNativeSetPlayerModel = 0x895CEAF912BFC7FFull, kNativeIsModelValid = 0xF848F103C6D37271ull,
                   kNativeIsModelAPed = 0x292E82253C0F6216ull;
uint64_t g_swapOriginalModel = 0;  // player model before the first swap; 0 = no swap active

void playerModelSet(uint64_t key, const char* what) {
    const uint64_t before = ENTITY::GET_ENTITY_MODEL(me());
    (void)kNativeSetPlayerModel;  // not called: wrong native (see above)
    const uint64_t after = me().valid() ? ENTITY::GET_ENTITY_MODEL(me()) : 0;
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: player model %s: key %016llX, model before %016llX, after %016llX", what,
             static_cast<unsigned long long>(key), static_cast<unsigned long long>(before),
             static_cast<unsigned long long>(after));
    logLine(b);
}

void playerModelCopyAimed() {
    return notify("Player model: disabled - the native was misnamed in the NativeDB (see the details)");
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    if (myVehicle().valid()) return notify("Player model: get out of the vehicle first");
    Entity target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) ||
        !target.valid() || !ENTITY::IS_ENTITY_A_PED(target) || PED::IS_PED_A_PLAYER(target) || !PED::IS_PED_HUMAN(target))
        return notify("Player model: aim at a person (no animals, no player) and try again");
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(target);
    if (!key || !vh::invoke<BOOL>(kNativeIsModelValid, key) || !vh::invoke<BOOL>(kNativeIsModelAPed, key))
        return notify("Player model: the game does not report that model as a valid ped model");
    if (!g_swapOriginalModel) g_swapOriginalModel = ENTITY::GET_ENTITY_MODEL(p);
    playerModelSet(key, "copy aimed ped");
    notify("Player model changed - use 'back to the original model' before you save");
}

void playerModelRestore(bool quiet) {
    if (!g_swapOriginalModel) {
        if (!quiet) notify("Player model: nothing to restore");
        return;
    }
    if (me().valid()) playerModelSet(g_swapOriginalModel, "restore original");
    g_swapOriginalModel = 0;
    if (!quiet) notify("Player model: original model set again");
}

// Emotes (2026-12-08): scenarios started in place on the player. Names and hashes come from ragetools/vi-data
// scenarios.json (local copy, no license - only the names and their joaat hashes are used here; every hash is
// joaat(lowercase name), checked by the contract test). Native TASK_START_SCENARIO_IN_PLACE_HASH 0xEDD6EAB0ADB4ABC9
// (ped, scenario hash, duration, playEnterAnim, conditional anim hash, heading, p6), 8 cells as in the NativeDB.
// Argument values follow the game's own scripts (1,116 call sites): duration 0 (x792), enter anim TRUE (x427),
// conditional anim 0 (always), heading -1.0 (x1070 = keep the current heading), p6 FALSE (x1078).
// Stop: CLEAR_PED_TASKS(ped, TRUE, FALSE) - scripts pass 1 (x2430 of 2465) and 0 (always) in those two slots.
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
    snprintf(b, sizeof(b), "ViceMenu: emote %s: TASK_START_SCENARIO_IN_PLACE_HASH(player, 0x%08X, 0, TRUE, 0, -1.0, FALSE)",
             e.scenario, e.hash);
    logLine(b);
    g_emoteReadbackAt = MISC::GET_GAME_TIMER() + 1500;
    notify(std::string("Emote: ") + e.label + " - 'Stop emote' or a move key ends it");
}

void emoteStop() {
    const Ped p = me();
    if (!p.valid()) return notify("No player ped");
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    g_emoteReadbackAt = 0;
    logLine("ViceMenu: emote stop: CLEAR_PED_TASKS(player, TRUE, FALSE)");
    notify("Emote stopped");
}

// 1.5 s after the start: is the player really in that scenario? (IS_PED_USING_SCENARIO_HASH, corroborated, 3 cells)
void tickEmoteReadback() {
    if (!g_emoteReadbackAt || MISC::GET_GAME_TIMER() < g_emoteReadbackAt) return;
    g_emoteReadbackAt = 0;
    const Ped p = me();
    if (!p.valid()) return;
    const Emote& e = kEmotes[std::clamp(g_emoteIndex, 0, kEmoteCount - 1)];
    const bool using_ = PED::IS_PED_USING_SCENARIO_HASH(p, e.hash);
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: emote %s read-back after 1.5 s: IS_PED_USING_SCENARIO_HASH = %s", e.scenario,
             using_ ? "yes" : "no");
    logLine(b);
    if (!using_) notify(std::string("Emote '") + e.label + "' did not start here (see the ViceHook log (ViceLogs))");
}

// Tracker parts (category "tracker" 0x8C570222): the six item hashes LeonidaX verified live (PS5, same
// native hashes); removed with the part remover 0xBAF45734DD937C4E(vehicle, item).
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
    VEHICLE::_0x5FC35E2C773B430B(v, me());     // SET_VEHICLE_OWNER_PED (name from LeonidaX)
    const int player = PLAYER::GET_PLAYER_INDEX();
    PLAYER::_0xB75562FC1AFDD722(player, v, TRUE);  // REGISTER_PLAYER_VEHICLE(player, vehicle, TRUE) as LeonidaX calls it
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: register vehicle %016llX:%016llX model %016llX, player index %d, stolen now %s",
             static_cast<unsigned long long>(v.a), static_cast<unsigned long long>(v.b),
             static_cast<unsigned long long>(ENTITY::GET_ENTITY_MODEL(v)), player,
             VEHICLE::IS_VEHICLE_STOLEN(v) ? "yes" : "no");
    logLine(b);
    notify("Vehicle: registered as personal vehicle (trackers untouched) - drive into a Pay 'n' Spray to make it stick");
    myVehiclesAddCurrent("registered", true);
}

// No key needed (2026-12-19): every vehicle the menu spawns is unlocked and its two immobilizer bits cleared, again
// 1 s and 4 s later in case the game locks it after its first frames - Kerosene 0.13.5 src/nokey.cpp (MIT, Gamen0ut's
// pull request #54; checked in game there: a spawned Coquette D10 lost "Clone Key" and started).
bool g_noKeySpawned = true;
struct NoKeyJob { Vehicle v; ULONGLONG born; int next; };
std::vector<NoKeyJob> g_noKeyJobs;
void noKeyUnlock(const Vehicle& v) {
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
    VEHICLE::_0xE0EF4FFB6A7C23C7(v, FALSE);
    VEHICLE::_0xEF7185CF3B34C7C6(v, FALSE);
}
void noKeyWatch(const Vehicle& v) {
    if (!g_noKeySpawned || !v.valid()) return;
    if (g_noKeyJobs.size() >= 64) g_noKeyJobs.erase(g_noKeyJobs.begin());
    g_noKeyJobs.push_back({v, GetTickCount64(), 0});
}
void noKeyTick() {
    static constexpr ULONGLONG kAgain[] = {0, 1000, 4000};
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_noKeyJobs.size();) {
        NoKeyJob& j = g_noKeyJobs[i];
        bool done = !ENTITY::DOES_ENTITY_EXIST(j.v);
        if (!done && now >= j.born + kAgain[j.next]) {
            noKeyUnlock(j.v);
            done = ++j.next >= 3;
        }
        if (done) g_noKeyJobs.erase(g_noKeyJobs.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    }
}

void moreHotwire() {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Get into a vehicle first");
    VEHICLE::_0xE0EF4FFB6A7C23C7(v, FALSE);
    VEHICLE::_0xEF7185CF3B34C7C6(v, FALSE);
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1);
    notify("Vehicle: hotwire flags cleared, doors unlocked");
}

// Vehicles a boost crashes the game on (reported to Save Garage 1.64.0: the Pumper and the wheelchair have a boost slot
// but no engine to tune; fitted, the game crashes when the vehicle is called or spawned). Facts only, our own check.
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

void moreTeleportPreset() {
    const TeleportPreset& t = kTeleportPresets[std::clamp(g_presetIndex, 0, static_cast<int>(std::size(kTeleportPresets)) - 1)];
    teleport(mover(), vec(t.x, t.y, t.z));
    notify(std::string("Teleported: ") + t.name);
}

std::vector<std::string> presetNames() {
    std::vector<std::string> o;
    for (const auto& t : kTeleportPresets) o.push_back(t.name);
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
    if (g_reserveAmmo && me().valid()) WEAPON::_0xB97496400434A90C(me(), TRUE);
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
    // Fuel: 0x27AF2B2CB362AC7B(vehicle, 1.0), accepted range [0,1] (gta6master's static analysis). Nitro:
    // 0xF8608BD96BB7A1E7(vehicle, 1.0) = VEHICLE _SET_NITROUS_LEVEL per vi-natives (natives.h still calls it
    // TASK::SET_NEXT_DESIRED_MOVE_STATE, an older guess).
    if (v.valid() && g_labs.fuel) _UNNAMED::_0x27AF2B2CB362AC7B(v, 1.0f);
    if (v.valid() && g_labs.nitro) TASK::SET_NEXT_DESIRED_MOVE_STATE(v, 1.0f);
    if (!g_labsEnabled) return;
    const Ped p = me();
    if (p.valid()) {
        if (g_labs.nightVision) tickNightVision();
    }
    tickNoScreenEffects();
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
    heal();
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
// Events come from this fiber (menu, scans) and from ViceHook's native tracer (polled lines);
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
// Custom trace pattern, typed on the keyboard thread (onKey) and read on the fiber.
std::mutex g_sigPatternLock;
std::string g_sigPattern = "SET_PED_*", g_sigPatternBefore;
std::atomic<bool> g_sigPatternEdit{false};  // set on the fiber, cleared by Enter/Esc on the keyboard thread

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

// Stops a trace or count this page started (never one started from the console).
void sigStopOurTrace(const char* why) {
    if (!g_sigTraceOurs) return;
    g_sigTraceOurs = false;
    if (!vhTraceActive()) return;
    const std::string r = sigTraceText(vhTraceStop);
    logLine(("ViceMenu: signals: " + std::string(why) + ": " + r).c_str());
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
void tickWeaponGive();
void tickWardrobeCheck();
void tickUpstream();
extern bool g_saveWarn;
void quitGame();
int giveWeaponSetGame(int set);  // upstream_features.inc: the set's weapon groups through giveWeapon
void giveWeaponSet() {
    if (!me().valid()) return;
    const int set = std::clamp(g_loadout, 0, 3);
    const int n = giveWeaponSetGame(set);
    if (n < 0) return;
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: weapon set %s: %d weapons given (giveWeapon)", kLoadoutNames[set], n);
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
void tickWalletBooking();
void tickBankBooking();
void tickArmour();
void tickGarageExperiment();
void tickStory();
namespace vhgaragegame { void guardLotsForLoads(); }
void drawLuaDim();  // upstream_features.inc
void drawLuaShapes();  // upstream_features.inc: vh.draw_* of the Lua mods, this frame
namespace svc {  // service_vehicles.inc
extern int g_index;
std::vector<std::string> names();
void spawnSelected();
void policeLookOnMyCar();
void policeToKeeper();
int trackerCount(const Vehicle& v);
void prepareForWorkshop();
void tick();
}
namespace vhguide { void play(const std::string& title, const std::vector<std::string>& lines); }  // upstream_features.inc
namespace vhtrain {  // training.inc
extern int g_who, g_skill, g_level;
extern bool g_freezeShown;
void refreshShown();
void setLevel(int level, const char* what);
void setFreeze(bool on);
void withRecord(int w, std::function<void()> fn);
std::string describe(int w);
int who();
std::vector<std::string> whoNames();
void tick();
}
namespace vhuni {  // uniforms.inc
extern int g_donor, g_look, g_group, g_piece;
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

void tickPendingLibrarySpawns();  // below spawnLibraryRecord: people and animals asked for from a library
void tickHeld() {
    VH_PERF_CALL("held.guardLotsForLoads", vhgaragegame::guardLotsForLoads());  // first, also while there is no player: a load must never meet our spot lists
    Ped p = me();
    if (!p.valid()) return;
    VH_PERF_CALL("held.librarySpawns", tickPendingLibrarySpawns());
    ULONGLONG now = GetTickCount64();
    // Every frame.
    if (S.fastRun) {
        // 2026-12-16: the game's scripted move-speed multiplier (0x80F03F9F84F9BF26, read by its input code, reset with
        // 0x4670BDA1B8A2937B) stays, and run.inc adds the push that carries you: the multiplier alone was not felt.
        static const bool hasMul = nativeExists(0x80F03F9F84F9BF26ull) != FALSE;
        if (hasMul) TASK::_0x80F03F9F84F9BF26(kRates[S.runRate], FALSE);
    }
    VH_PERF_CALL("held.tickRun", tickRun(p));
    if (S.noclip) tickNoclip();
    if (S.traffic != 4) {
        VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);
        VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);
        if (!vhgs::g_densNative[1]) VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);  // else Parked cars sets it
    }
    if (S.peds != 4) {
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.peds]);
        if (!vhgs::g_densNative[0]) PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.peds]);  // else Scenario people sets it
    }
    if (g_war && g_labsEnabled) PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(3.f);
    if ((g_riot || (g_war && g_labsEnabled)) && g_riotCrowd > 0) {  // a war starts from 3 times (2 x the crowd step)
        const float f = (g_war ? 2.f : 1.f) * kRiotCrowd[std::clamp(g_riotCrowd, 0, 4)] * (S.peds != 4 ? kDensity[S.peds] : 1.f);
        PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(f);
        PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(f);
        if (g_riotCrowd == 4) {  // and traffic: more cars on the road to block, crash and burn
            const float v = 1.5f * (S.traffic != 4 ? kDensity[S.traffic] : 1.f);
            VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(v);
            VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(v);
        }
    }
    if (S.timeScale) MISC::SET_TIME_SCALE(kScales[S.timeScale]);
    if (S.neverWanted) {
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, TRUE);
    }
    if (S.fleePeds) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(p);
    if (S.superJump) tickSuperJump(p);
    VH_PERF_CALL("held.tickPhoneGuard", tickPhoneGuard());
    VH_PERF_CALL("held.tickAimMemory", tickAimMemory());
    if (S.explosiveAmmo || S.oneShot) tickAimedShots(p);
    if (g_labsEnabled && g_more.weaponMult > 0) moreTickAimedDamage(p);
    if (S.power) {
        Vehicle v = myVehicle();
        if (v.valid()) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, powerShaped(kPower[S.power], v));
    }
    VH_PERF_CALL("held.tickTopSpeed", tickTopSpeed());
    VH_PERF_CALL("held.tickWaypointTeleport", tickWaypointTeleport());
    VH_PERF_CALL("held.tickLabsFrame", tickLabsFrame());
    VH_PERF_CALL("held.tickSignals", tickSignals());
    VH_PERF_CALL("held.tickWeaponGive", tickWeaponGive());
    VH_PERF_CALL("held.tickWardrobeCheck", tickWardrobeCheck());
    VH_PERF_CALL("held.tickUpstream", tickUpstream());
    VH_PERF_CALL("held.tickWalletBooking", tickWalletBooking());
    VH_PERF_CALL("held.tickBankBooking", tickBankBooking());
    VH_PERF_CALL("held.tickArmour", tickArmour());
    VH_PERF_CALL("held.tickStory", tickStory());
    VH_PERF_CALL("held.tickGarageExperiment", tickGarageExperiment());
    VH_PERF_CALL("held.svc.tick", svc::tick());
    VH_PERF_CALL("held.vhuni.tick", vhuni::tick());
    VH_PERF_CALL("held.vhtrain.tick", vhtrain::tick());
    VH_PERF_CALL("held.noKeyTick", noKeyTick());

    // Every 500 ms: the game's scripts set these back now and then.
    if (now - g_lastSlow < 500) return;
    g_lastSlow = now;
    VH_PERF("held.every500ms");
    if (S.god) {
        ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE);
        ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, FALSE);
    }
    if (S.neverWanted) PLAYER::SET_MAX_WANTED_LEVEL(0);
    if (S.policeIgnore) setIgnore(kIgnorePolice, p, true);
    if (S.everyoneIgnore) setIgnore(kIgnoreEveryone, p, true);
    if (S.everyoneIgnore || S.policeIgnore) calmFighters(!S.everyoneIgnore);
    if (S.noRagdoll) PED::SET_PED_CAN_RAGDOLL(p, FALSE);
    if (S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, FALSE);
    if (S.stamina) PED::_RESTORE_PED_STAMINA(p, 100.f);
    if (S.freeze) ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    if (S.infAmmo) WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE);
    if (S.seatbelt) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 1);
    Vehicle v = myVehicle();
    if (g_vehGodApplied.valid() && (v != g_vehGodApplied || !S.vehGod)) restoreVehGod();
    if (g_vehInvisApplied.valid() && (v != g_vehInvisApplied || !S.vehInvisible)) restoreVehInvisible();
    if (v.valid()) {
        if (S.vehGod) {
            ENTITY::SET_ENTITY_INVINCIBLE(v, TRUE);
            VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, FALSE);
            VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, FALSE);
            g_vehGodApplied = v;
        }
        if (S.vehAutoRepair) repairVehicle();
        if (S.vehInvisible) {
            ENTITY::SET_ENTITY_VISIBLE(v, FALSE);
            g_vehInvisApplied = v;
        }
    }
    if (S.clockSync) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        CLOCK::SET_CLOCK_TIME(t.wHour, t.wMinute, t.wSecond, FALSE);
    }
    if (S.holdWeather) setWeather(S.weather);
    if (S.noCops) PED::SET_CREATE_RANDOM_COPS(FALSE);
    if (S.noTrains) VEHICLE::SET_RANDOM_TRAINS(FALSE);
    if (S.noBoats) VEHICLE::SET_RANDOM_BOATS(FALSE);
    VH_PERF_CALL("held.tickLabsSlow", tickLabsSlow());
}

// ---------------------------------------------------------------------------
// Menu model
// ---------------------------------------------------------------------------
// Menu redesign (2026-12-19): one control of a merged row: 0 button, 1 value, 2 switch, 3 opens a page.
struct RdPart {
    int kind = 0;
    int page = -1;          // storage page of the row it runs (3: the page it opens)
    std::string label;      // that row's label (without "  [Lab]")
    std::string text;       // button text, switch caption or value caption
    mutable int cache = -1; // index of that row on its page, checked against the label before use
};

struct Item {
    // Menu redesign (2026-12-19): a row of a new tab shows and runs a row of a storage page (old page + label),
    // or several of them as one row with a control each (parts). Settings stay keyed by the storage row.
    int refPage = -1;
    std::string refLabel;
    mutable int refCache = -1;
    std::vector<RdPart> parts;
    std::string verb;  // button text of an action row (default RUN)
    std::string was;   // where the row was before the redesign (context panel)
    std::string label;
    bool* flag = nullptr;                   // toggle
    std::function<void(bool)> onToggle;     // called when a toggle changes
    int* value = nullptr;                   // choice: index into options
    std::vector<std::string> options;
    std::function<void(int)> onChoice;      // called when the choice changes
    std::function<void()> action;           // select
    int page = -1;                          // select opens this page
    bool disabled = false;                  // visible but not actionable
    bool infoOnly = false;                  // catalog row: opens details, never implies spawn
    bool lab = false;                       // experimental: locked while System > Labs master is OFF
    std::string description;                // shown in the context/status panel
    std::string confirm;                    // non-empty: the confirm dialog asks this before it runs
    bool destructive = false;               // confirm dialog in red, CANCEL focused
    std::string risk;                       // non-empty: may change the rest of the game (red warning everywhere)
    bool header = false;                    // section heading: drawn as a caption, never selected or saved
};

struct Page {
    std::string title;
    std::vector<Item> items;
};

std::vector<Page> g_pages;
std::vector<int> g_stack{0};
std::vector<int> g_cursor;
bool g_open;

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
               HIT_GARAGE_CARD, HIT_GARAGE_ACT, HIT_GARAGE_PICK, HIT_GARAGE_SPOT };  // menu redesign 2026-12-19 (redesign_view.inc)
std::vector<HitRegion> g_hitRegions;
bool g_mouseWasDown = false;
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
std::string g_globalSearchText;  // typed on the keyboard thread, guarded by g_globalSearchLock
std::mutex g_globalSearchLock;
std::string g_searchBuiltFor;
std::vector<std::pair<int, int>> g_searchResults;  // page, item
int g_searchCursor = 0;
int g_weaponCategory = 0;  // 0 all, else index + 1 into weaponCategories()
struct ConfirmState { bool open = false; int page = 0, item = 0, direction = 0, focus = 0; } g_confirm;
volatile LONG g_confirmEnter = 0;
std::string g_librarySearchText;
std::string g_weaponSearchText;
std::string g_clothSearchText;
int g_clothCategory = 0, g_clothSelection = 0;  // category: 0 all, else index + 1 into g_clothCategories
int g_libraryFilter = 0; // 0 all, 1 resolved names, 2 unresolved
// Round 15: Hangar class filter, the game's class slots (six.mics.dev explorer index, keyed by model name).
// Group 0 = all classes; the Hangar is always sorted by this order, then by name. Tokens: ClassOptions("vehicle").
struct VehicleClassGroup { const char* label; const char* tokens; };
const VehicleClassGroup kVehicleClassGroups[] = {
    {"All classes", ""}, {"Super", "super"}, {"Sports", "sports"}, {"Sports classics", "sportsclassic"},
    {"Muscle", "muscle"}, {"Coupes", "coupe"}, {"Sedans", "sedan"}, {"Compacts", "compact"}, {"SUVs", "suv"},
    {"Off-road", "offroad"}, {"Pickups", "pickup"}, {"Vans", "van"}, {"Motorcycles", "motorcycle"},
    {"Bicycles", "bicycle"}, {"Boats", "boat"}, {"Helicopters", "helicopter"}, {"Planes", "plane"},
    {"Emergency", "emergency"}, {"Military", "military"}, {"Service", "service"}, {"Utility", "utility"},
    {"Commercial", "commercial"}, {"Industrial", "industrial"}, {"Trucks & buses", "truck|bus"},
    {"Trailers", "trailer"}, {"Trains", "train"}, {"Other / no class", ""}};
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
// game's own prop group (vi-data objects.json, tools/names_from_reference_docs.py --vidata). Group 0 = all; the last
// group takes props without a class (the older dictionary props) and unknown categories.
struct PropCategory { const char* label; const char* token; };
const PropCategory kPropCategories[] = {
    {"All categories", ""}, {"Shops & commercial", "commercial"}, {"Mission props", "leveldesign"},
    {"Roadside", "roadside"}, {"Furniture", "furniture"}, {"Interior fittings", "interiors"}, {"Signs", "signs"},
    {"Building parts", "building"}, {"Storage & boxes", "storage"}, {"Lighting", "lighting"},
    {"Recreation", "recreational"}, {"Doors", "doors"}, {"Industrial", "industrial"}, {"Electronics", "electronics"},
    {"Garden", "garden"}, {"Tools", "tools"}, {"Static vehicles", "vehiclesstatic"}, {"Motorsport", "motorsport"},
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
bool g_unlockPersist = false;      // Settings: Labs + spawning switched on at every start (ViceMenu_Unlock.ini)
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
namespace vhupdate { extern bool g_atStart, g_beta; void ask(bool quiet); }  // 0.9.0, upstream_features.inc
void resetAllValues();
// Panel colours, changelog, workshops and the round-18 rows (implemented after the settings code).
void saveTheme();
void applyPanelStyle();
// Settings > Panel: 0 = full-screen Control Center (default), 1 = mini bar at the left edge (mini_bar.inc).
int g_panelStyle = 0;
bool g_miniPlay = true;  // mini bar: the game keeps its input, the bar is used with the menu keys only
void loadThemeAtStart();
void appendChangelogRows(std::vector<Item>& rows);
void buildCreditsPage();
void buildThanksPage();
void buildWorkshopPages();
void tickWorkshop(int activePage);
// Round 41: Give Items, Customize Weapon, Fix game weather, map fog (menu/kerosene_ports.inc).
void buildPortPages();
void tickPorts(int activePage);
bool g_hideFog = false;
bool g_fastRegen = false;  // Player & Vitals: Kerosene's fast health regeneration (menu/kerosene_ports.inc)
namespace siren { void toggleOnMyVehicle(); }
namespace vhports::wfix { extern bool g_on, g_letGo, g_timedFix; extern int g_seasonPick; void changed(); std::string statusText(); void letGo(const char* why); bool ready(); bool busy(); uint64_t lockKey(); }
// game_state.inc (2026-12-19): weather widget, density getters, field of view, teleport on map click.
void arrangeStart();  // Arrange widgets, below handleInput
namespace vhstats { void tick(); float drawHomeCard(float x, float y, float w); void resetAll(); }  // session_stats.inc
namespace vhgs { extern bool g_widgetsHidden; extern int g_widget, g_widgetPos, g_unit, g_fovPick, g_densPick[2]; extern bool g_mapClickTp, g_densNative[2]; void densityChanged(int i); void fovPicked(int i); void mapClickRemember(); void labsOff(); float drawMenuCard(float x, float y, float w); extern bool g_radioKey; extern int g_unitPick; extern int g_navWidget; extern bool g_tripOn; void drawNav(bool speedoShown, bool preview); int widgetAt(float mx, float my); void moveWidget(int i, float x, float y); void widgetBox(int i, float& x, float& y, float& w, float& h); void savePlaces(); void drawArrange(int hot, int held); extern int g_sizePick[4]; extern int g_meters; extern int g_weightPick; void weightRelease(); void drawMeters(bool preview); void resizeWidget(int i, int step); void sizeChanged(int i); void arrangeBegin(); void arrangeCancel(); void resetPlace(int i); void resetPlaces(); extern int g_speedoLook, g_speedoPos; extern bool g_cruiseKeys; void drawSpeedo(bool shown); void cruiseToggle(); }
void buildPeoplePages();
void tickPeople(int activePage);
void undoTeleport();
void tickImpact();
void lightningStrike();
int g_impactMode = 0;
// Round 20 rows (implemented after the people block): camera, auto-drive, story hold, body and powers, map blips.
bool g_freecam = false, g_ghost = false, g_crimHold = false, g_stompLanding = false, g_markSelected = false, g_markGuards = false;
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
bool g_sixStars = false, g_lockWanted = false;
int g_lockedWanted = 0;
ULONGLONG g_nextWantedLock = 0;
int g_nitroCapacity = 0, g_interiorColour = 0;
const float kNitroCapacities[] = {0.f, 1.f, 2.f, 5.f, 10.f};
struct InteriorColour { const char* name; int r, g, b; };
const InteriorColour kInteriorColours[] = {{"Unchanged", -1, -1, -1}, {"Black", 10, 10, 10}, {"White", 235, 235, 235},
                                            {"Red", 170, 20, 25}, {"Tan", 190, 150, 100}, {"Blue", 25, 60, 150}};
// Preview thumbnails: ViceHook_Thumbs.tsv + thumbs/<type>_<page>.png beside the catalog. Only the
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
// Cash amounts. "Add cash to wallet" goes through the game's inventory (wallet_inventory.h, the
// cheat table's method); SET_PED_MONEY only sets a ped field the wallet does not show (in-game
// test 2026-12-08: read-back matched, wallet unchanged).
// The wallet holds at most $20,000 (walletAddCash adds only what still fits).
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
std::string walletAddCash(int64_t requested);
std::string walletTakeCash(int64_t amount);
bool playerHasWeapon(Ped player, Hash weapon);
std::string walletBalanceText();
std::string allBalancesText();
void bankDeposit(int64_t amount);
void armourStart(bool quiet);
void armourAuto(bool on);
void bankDepositConfirmed(int64_t amount);
std::string readEntityPools();
void spawnCopyOfMyVehicle();
// My vehicles (2026-12-11): the menu's own list of the player's vehicles, ViceMenu_MyVehicles.tsv beside the menu.
int g_myVehIndex = 0;
bool g_garageTen = false;  // every garage you drive into has 10 spots, kept by the menu (ViceMenu_Garage.ini)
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
// 2026-12-20: saved people (ViceMenu_People.txt: name|0xMODEL), on PEOPLE_P; implemented below tickPendingLibrarySpawns.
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
void giveWeapon(Hash weapon, const char* name);
uint32_t weaponItemKey(const std::string& modelName);          // upstream_features.inc
void giveLibraryWeapon(Hash weapon, const char* modelName);  // upstream_features.inc
std::string readGameWeatherList();
std::string readWeatherProbe();
void buildStoryPage();
constexpr int kPedMoneyFieldMax = 0xFFFF;  // SET_PED_MONEY wraps above this (in-game read-back, 2026-12-08)

Item action(std::string l, std::function<void()> f) { Item i; i.label = std::move(l); i.action = std::move(f); return i; }
Item toggle(std::string l, bool* b, std::function<void(bool)> f = nullptr) {
    Item i; i.label = std::move(l); i.flag = b; i.onToggle = std::move(f); return i;
}
const std::vector<std::string> kWidgetSizes = {"60 %", "70 %", "80 %", "90 %", "100 %", "110 %", "120 %", "130 %", "140 %", "150 %", "160 %"};
Item choice(std::string l, int* v, std::vector<std::string> o, std::function<void(int)> f = nullptr) {
    Item i; i.label = std::move(l); i.value = v; i.options = std::move(o); i.onChoice = std::move(f); return i;
}
Item link(std::string l, int page) { Item i; i.label = std::move(l); i.page = page; return i; }
Item unavailable(std::string l) { Item i; i.label = std::move(l); i.disabled = true; return i; }
Item described(Item i, std::string d) { i.description = std::move(d); return i; }
// Section heading inside a list (round 20): a caption with a rule, skipped by the cursor, the mouse and search.
Item section(std::string l) { Item i; i.label = std::move(l); i.header = true; return i; }
// Experimental row on its topic page: marked, explained and locked until the Labs master is ON.
Item lab(Item i, std::string d) {
    i.lab = true;
    i.label += "  [Lab]";
    i.disabled = !g_labsEnabled;
    i.description = std::move(d) + " Experimental: locked until SETTINGS > Labs > Experimental features is ON.";
    return i;
}
// Row that changes the save or deletes something: the confirm dialog asks first (mouse and keyboard).
Item confirmed(Item i, std::string question, bool destructive = false) {
    i.confirm = std::move(question);
    i.destructive = destructive;
    return i;
}

// Row whose effect can reach into the rest of the game (story state, save, progress): red sub line in the list,
// red warning box in the inspector, and a destructive confirm dialog that repeats the risk. Wraps a finished row
// (after lab()/described()), so the description keeps its own text behind the warning.
Item risky(Item i, std::string risk, std::string question = "") {
    i.risk = std::move(risk);
    if (!question.empty()) i.confirm = std::move(question);
    else if (i.confirm.empty()) i.confirm = "Run \"" + vhui::stripLab(i.label) + "\" now? Back up the save first.";
    i.destructive = true;
    i.description = "WARNING - can change the rest of the game: " + i.risk + " " + i.description;
    return i;
}

std::vector<std::string> names(const char* const* a, size_t n) { return {a, a + n}; }
template <size_t N> std::vector<std::string> floats(const float (&a)[N], const char* fmt) {
    std::vector<std::string> o;
    for (float f : a) { char b[16]; snprintf(b, sizeof(b), fmt, f); o.push_back(b); }
    return o;
}

std::string utf8Path(const std::filesystem::path& path) {
    const std::wstring wide = path.wstring();
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, out.data(), needed, nullptr, nullptr);
    out.pop_back();
    return out;
}

// Reads ViceHook_Thumbs.tsv. A missing file is normal (no previews yet). Returns a status line.
std::string loadThumbIndex() {
    if (g_thumbDirectory.empty()) return "Thumbnail index: no directory";
    std::ifstream in(g_thumbDirectory / "ViceHook_Thumbs.tsv", std::ios::binary);
    if (!in) {
        g_thumbIndex.Parse({});
        g_thumbPages.ReleaseAll();
        g_thumbPages.ForgetMissing();
        return "Thumbnail index: no ViceHook_Thumbs.tsv - previews stay empty";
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
    DIAG_P, TEST_P
};  // TEST_P (2026-12-20): SETTINGS > About > Test list (menu/tester_tools.inc)  // DIAG_P (0.9.0): SETTINGS > About > Diagnostic centre and rollback (upstream_features.inc)  // WEAPON_CUSTOM_P, ITEMS_P: round 41 (2026-12-18), ported from Kerosene 0.13 (menu/kerosene_ports.inc)  // the last 7 pages (2026-12-13) come from ViceHook 0.9
// Menu redesign (2026-12-19): ME_VITALS_P .. CHANGELOG_P are the tabs of the new structure (menu/redesign_layout.inc).
// Their rows point at the rows of the 17 storage pages (PLAYER_P, DRIVING_P, ...), which are no longer shown.
constexpr size_t kPageCount = 76;
constexpr int kFirstViewPage = ME_VITALS_P;
// Ported from ViceHook 0.7.0-0.9.0 (menu/upstream_features.inc, included at the end of this file).
std::atomic<bool> g_textEdit{false};   // a row is taking a typed name (keyboard thread -> textEditKey)
bool textEditKey(DWORD vk, BYTE scanCode);
void buildUpstreamPages();
void tickUpstream();
void noteOwnSettingsWrite();
void luaQueueKey(DWORD vk);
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
     {MODS_BUILTIN_P, MODS_P},
     {RES_DISCOVERY_P, RES_LIBRARIES_P, RES_EXPLORER_P, RES_SIGNALS_P, RES_GAPS_P},
     {SET_MENU_P, SET_LABS_P, SET_SYSTEM_P, SET_ABOUT_P}},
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
const Item* rdLeaf(const Item& it);
extern std::vector<std::string> g_searchPaths;
int textEditPage();              // upstream_features.inc: page of the row taking a typed name (-1: none)
size_t savedCarCount();          // upstream_features.inc: ViceMenu_Cars.txt, for the garage cards
std::string savedCarName(size_t i);
uint64_t savedCarModel(size_t i);
size_t savedCarParts(size_t i);
void spawnSavedCar(size_t i);
void rebuildBuiltinModsPage();   // upstream_features.inc: MODS > Built-in from the Lua host's mods
std::string textEditShown();     // that row as shown ("Name: ..._")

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
        case LANDMARKS_P: return "The story's 149 mission start points, A-Z.";
        case PROP_EDITOR_P: return "Move, turn and delete spawned props; save and load prop sets.";
        case SAVED_CARS_P: return "Save the car you sit in with every part; spawn it again exactly so.";
        case WEAPON_GIVE_P: return "117 weapons given the game's own way, one, a group or all.";
        case KEYS_P: return "A second key for every menu key: no numpad needed.";
        case ABOUT_P: return "Versions, game build, layer and log path; copy them for a bug report.";
        case MODS_P: return "Lua mods from mods\\scripts: list, open, reload.";
        case LUA_P: return "The page of the Lua mod you opened.";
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
        case CREDITS_P: return "Projects VINC\xC3\x98 draws on, rights of Rockstar Games, free-software notice.";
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
bool g_rawDiagnostics = false;    // raw buffer cells in the Logger page and the Discovery log (ViceLogs)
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
    for (Page& page : g_pages)
        for (Item& item : page.items)
            if (item.lab) { item.disabled = !on; ++rows; }
    notify(std::string(on ? "Labs: experimental features ON - " : "Labs: experimental features OFF - ") +
           std::to_string(rows) + (on ? " [Lab] rows unlocked (not verified in game)" : " [Lab] rows locked, settings put back"));
}

void buildLabsPage() {
    g_pages[LABS_P] = {"Labs", {
        described(toggle("Experimental features", &g_labsEnabled, [](bool on) { setLabsEnabled(on); }),
                  "Master switch, OFF at every start. It unlocks the rows marked [Lab] on the topic pages. While OFF no [Lab] "
                  "native is called. Turning it OFF puts back what they changed: vehicle flags and proofs, "
                  "night vision, weapon damage, police and vehicle Lab rows. [Lab] natives are "
                  "corroborated by name or taken from the cheat table gta6_v6.5.CT with its argument values; none is "
                  "verified in game yet."),
        described(unavailable("Research: friendly factions, damage proofs, police dispatch"),
                  "Not built: the table sets relationship groups and damage multipliers through game functions and "
                  "natives whose argument values are not all visible; SET_ENTITY_PROOFS takes a flag word whose bits are "
                  "unknown. Not guessed."),
        described(unavailable("Research: unlimited focus (now Player > Infinite focus [Lab])"),
                  "Not built: the special-ability natives (VI_*SPECIAL_ABILITY*) are only inferred; 'Focus meter: read' "
                  "(Player) logs the slots first. Built since: freecam (Display), bodyguards (People), tuning (Garage > "
                  "Vehicle Workshop)."),
        described(unavailable("Blocked: cutscene skip, clothing, bank balance"),
                  "Cutscene skip: no native in build 1794606036 - the table skips cutscenes by editing the anim-scene "
                  "manager directly; not built. Clothing and the bank had no known interface when this row was written; "
                  "both are built since through the game's own routines (ME > Look > Wardrobe, INVENTORY > Items & "
                  "money > Bank). The research database in the wiki keeps the state of every topic."),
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
    notify(on ? "Signals: recording ON -> ViceLogs folder" : "Signals: recording OFF - log flushed");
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
    logLine((std::string("ViceMenu: native trace ") + pattern + ": " + b).c_str());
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

// Interior entity sets (2026-12-08). The table (menu/interior_sets_data.h) is generated by tools/gen_interior_sets.py
// from ragetools/vi-data interiors.json (credited in NOTICE.md): MLO name hash -> entity set
// hashes. The interior is identified by GET_INTERIOR_LOCATION_AND_NAMEHASH 0xC3D4FD797BAE1782 (int, Any*, Any*;
// per the static analysis it writes a Vec3V to the first pointer - our 16-byte Vector3 - and the uint32 m_nameHash to
// the second - an 8-byte cell here). Switching: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) and
// DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE) with the values the game's scripts pass (p2 0 in all 312 calls, p3 1
// in 308; bImmediate 1 in 368 of 372), state read with IS_INTERIOR_ENTITY_SET_ACTIVE. The NativeDB has no
// REFRESH_INTERIOR, so a change may only show after the interior reloads (leave and come back).
struct InteriorScan { int id = 0; int row = -1; };
InteriorScan g_intScan;
int g_intSetIndex = 0;

int interiorTableRow(uint32_t nameHash) {
    const auto* b = vhinterior::kInteriors;
    const auto* e = b + vhinterior::kInteriorCount;
    const auto* it = std::lower_bound(b, e, nameHash, [](const vhinterior::InteriorSetRow& r, uint32_t h) { return r.nameHash < h; });
    return (it != e && it->nameHash == nameHash) ? static_cast<int>(it - b) : -1;
}

Item* pageRow(int page, const std::string& label) {
    for (Item& i : g_pages[page].items)
        if (vhui::stripLab(i.label) == label) return &i;
    return nullptr;
}

std::string interiorSetName(const vhinterior::EntitySetRow& set) {
    char b[24];
    snprintf(b, sizeof(b), "hash_%08X", set.hash);
    return set.name ? std::string(set.name) : std::string(b);
}

// Rebuilds the options of the "Interior set" row from the scanned interior (state read live).
void interiorSetOptions() {
    Item* row = pageRow(TELEPORT_P, "Interior set");
    if (!row) return;
    row->options.clear();
    if (g_intScan.row < 0) {
        row->options.push_back("scan an interior first");
        g_intSetIndex = 0;
        return;
    }
    const auto& in = vhinterior::kInteriors[g_intScan.row];
    for (int k = 0; k < in.count; ++k) {
        const auto& set = vhinterior::kEntitySets[in.first + k];
        const bool on = INTERIOR::IS_INTERIOR_ENTITY_SET_ACTIVE(g_intScan.id, static_cast<int>(set.hash));
        row->options.push_back(std::to_string(k + 1) + "/" + std::to_string(in.count) + "  " + interiorSetName(set) +
                               (on ? "  ON" : "  off"));
    }
    g_intSetIndex = row->options.empty() ? 0 : std::clamp(g_intSetIndex, 0, static_cast<int>(row->options.size()) - 1);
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
    snprintf(b, sizeof(b), "ViceMenu: interior %s (%s) id %d name hash %08X at %.1f %.1f %.1f, %d sets, %d active:", in.name,
             in.display[0] ? in.display : "-", id, h, pos.x, pos.y, pos.z, in.count, active);
    logLine((b + line).c_str());
    snprintf(b, sizeof(b), "Interior %s: %d entity sets, %d active (list in the ViceHook log (ViceLogs))", in.display[0] ? in.display : in.name,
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
    const Item* list = pageRow(TELEPORT_P, "Interior set");
    if (!list || static_cast<int>(list->options.size()) != in.count) {  // pages were rebuilt since the scan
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
    snprintf(b, sizeof(b), "ViceMenu: interior %s id %d set %s (%08X): %s -> %s via %s", in.name, now,
             interiorSetName(set).c_str(), set.hash, before ? "ON" : "off", after ? "ON" : "off",
             before ? "DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE)" : "ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE)");
    logLine(b);
    interiorSetOptions();
    notify(interiorSetName(set) + (after ? " is ON" : " is off") +
           (after == before ? " - unchanged (see the ViceHook log (ViceLogs))" : " - leave and re-enter if nothing changes"));
}

void buildSignalsPage() {
    auto sources = [](bool) {
        if (g_signals) g_signals->SetSources(sigSourceMask());
        if (g_sigNatives && g_signalsEnabled) sigSkipOldTraceLines();
    };
    g_pages[SIGNALS_P] = {"Signal Recorder", {
        described(toggle("Recording", &g_signalsEnabled, [](bool on) { setSignalsEnabled(on); }),
                  "Records the chosen sources into a Signals file in the ViceLogs folder. Confirmed in game 2026-12-08 "
                  "(log: recording ON, the Signals files were written)."),
        toggle("Source: native tracer", &g_sigNatives, sources),
        toggle("Source: discovery scans", &g_sigDiscovery, sources),
        toggle("Source: entity events", &g_sigEntities, sources),
        toggle("Source: menu actions", &g_sigMenu, sources),
        toggle("Source: faults and rejects", &g_sigFaults, sources),
        choice("Trace target", &g_sigPresetIndex, names(kSigPresets, 5)),
        action("Type custom pattern", [] {
            std::lock_guard<std::mutex> lock(g_sigPatternLock);
            g_sigPatternBefore = g_sigPattern;
            g_sigPatternEdit = true;
            g_sigPresetIndex = 0;
        }),
        action("Start native trace", [] { sigStartTrace(); }),
        choice("Count duration", &g_sigCountIndex, names(kSigCountNames, 4)),
        action("Count every native", [] { sigStartCount(); }),
        action("Stop trace / count", [] {
            if (!vhTraceActive()) return notify("Nothing is traced");
            g_sigTraceOurs = false;
            const std::string r = sigTraceText(vhTraceStop);
            if (g_signals) g_signals->Record(vhsignals::kNatives, "stop: " + r);
            notify(r);
        }),
        action("Clear live view", [] { if (g_signals) g_signals->ClearHistory(); }),
        action("Write log now", [] {
            if (!g_signals) return;
            g_signals->Flush();
            notify("Signals: log flush requested");
        }),
    }};
    auto& items = g_pages[SIGNALS_P].items;
    items[0].description = "Master switch, OFF at every start. OFF: nothing is recorded, no native is hooked for the recorder, "
                           "nothing is written. ON: events go to the live view below and to ViceLogs/ViceHook_Signals_<date>_<time>.log, "
                           "one file per game start (written by a worker thread; past 32 MB it continues in a .1.log).";
    items[1].description = "Lines of ViceHook's native tracer (the game's own calls to the traced natives, with arguments and "
                           "results; also written to ViceLogs/ViceTrace_<date>_<time>.log). OFF by default: tracing hooks natives. Turning it OFF stops "
                           "a trace started here.";
    items[2].description = "One line per discovery scan pass: duration, decoded entities and verdicts. Needs the Discovery "
                           "Logger ON (no scans otherwise).";
    items[3].description = "Entity references entering/leaving the scan range between passes, new model keys, library spawns.";
    items[4].description = "Menu opened/closed, page changes and every activated option with its new state.";
    items[5].description = "Faults (SEH) of the nearby natives and scan results rejected by validation.";
    items[6].description = "What 'Start native trace' traces: a name prefix (PREFIX*), or the custom pattern: a NAME, a "
                           "PREFIX* or a 0x<id> from the NativeDB. At most 40 distinct calls per native are logged.";
    items[7].description = "Type the custom pattern (letters, digits, _ and *). ENTER keeps it, ESC restores the old one.";
    items[8].description = "Hooks the matching natives in ViceHook's tracer. Calls by ViceHook and plugins are not traced.";
    items[9].description = "How long 'Count every native' runs.";
    items[10].description = "Counts the game's calls to every native for the chosen time; the ranked list comes in as tracer "
                            "lines when it ends. Hooks every bound native while it runs.";
    items[11].description = "Stops any running trace or count (also one started from the console).";
    items[12].description = "Empties the live view; the log file is not touched.";
    items[13].description = "Asks the worker to write pending events now (it also writes every 0.5 s).";
}

void build() {
    g_pages.resize(kPageCount);
    // Every page in the order of the sidebar groups, named as the page itself (round 20: was out of date).
    g_pages[MAIN] = {"Control Centre", {link("Player & Vitals", PLAYER_P), link("Wanted & Police", WANTED_P),
                                    link("Cash & Banking", CASH_P), link("Weapons & Loadouts", WEAPONS_P),
                                    link("Weapon Library", WEAPON_LIBRARY_P), link("Vehicle Condition", VEHICLE_P),
                                    link("Driving", DRIVING_P), link("Vehicle Hangar", VEHICLE_HANGAR_P),
                                    link("Vehicle Workshop", VEHICLE_WORKSHOP_P), link("Weapon Workshop", WEAPON_WORKSHOP_P),
                                    link("Teleport & Places", TELEPORT_P), link("Time", TIME_P), link("Weather", WEATHER_P),
                                    link("World & Traffic", WORLD_P), link("Story & Relationships", STORY_P),
                                    link("People Nearby", PEOPLE_P), link("Bodyguards", SQUAD_P),
                                    link("NPC Library", NPC_LIBRARY_P), link("Animal Library", ANIMAL_LIBRARY_P),
                                    link("Prop Library", PROP_LIBRARY_P), link("Discovery Logger", LOGGER_P),
                                    link("Display", MISC_P), link("Settings", SETTINGS_P),
                                    link("Credits & Legal", CREDITS_P), link("Special Thanks", THANKS_P)}};
    g_pages[PLAYER_P] = {"Player & Vitals", {
        section("Health and protection"),
        toggle("God mode", &S.god, [](bool on) {
            if (!on) { ENTITY::SET_ENTITY_INVINCIBLE(me(), FALSE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(me(), TRUE); }
        }),
        action("Heal and restore vitals", [] { heal(); notify("Healed"); }),
        described(toggle("Fast health regeneration", &g_fastRegen),
            "Your health refills on its own: 1.5 s after the last hit, 4% of your maximum every 0.5 s (empty to full in "
            "about 13 s), never while dead. Works at once. Method: Kerosene (MIT), from SixEyedVixen's pull request #68."),
        lab(action("Revive from downed", [] {
                if (me().valid()) _UNNAMED::_0x604D19A4CFF22B27(me());
                notify("Revive from downed requested");
            }),
            "0x604D19A4CFF22B27(player): the game revives only a 'downed' ped (death state 4) and clears the state - "
            "the first half of the table's Heal."),
        lab(action("Revive player (only when dead)", [] { labsRevive(); }),
            "Only if IS_ENTITY_DEAD reports the player dead: RESURRECT_PED + REVIVE_INJURED_PED, then a normal heal. "
            "The game's own death/respawn script may still take over."),
        described(action("Fill body armour now", [] { armourStart(false); }),
            "The game gives armour only while a vest is worn. Vest on: the armour is filled. No vest: the menu puts the "
            "black armour vest on you (first only on the body; if that gives no armour, through your wardrobe, where it "
            "then stays), waits for the game and fills it. Shows the armour as value / maximum; every step is in the log. Confirmed in game 2026-12-17."),
        described(toggle("Infinite body armour", &g_labs.armour, [](bool on) { armourAuto(on); }),
            "Keeps the armour full, checked every 0.5 s. No vest on: one is put on first, as 'Fill body armour now' does. "
            "Confirmed in game 2026-12-17."),
        described(toggle("Zero damage (all 19 damage types)", &g_more.zeroDamage, [](bool on) { moreZeroDamageChanged(on); }),
            "PED 0x3E81CFC1C0233E07(player, type, 0.0) for type 0..18, every 0.5 s, 1.0 when OFF. Its handler calls the same game "
            "function the cheat table's 'Invincible Player' calls directly (checked in the code bytes). Confirmed in game 2026-12-19 (VODKA)."),
        described(toggle("Full damage proofs", &g_labs.proofs, [](bool on) { proofsChanged(on); }),
            "Reads the player's proof mask (GET_ENTITY_PROOFS), then SET_ENTITY_PROOFS(player, 0xFF, FALSE) every 0.5 s; "
            "OFF puts the saved mask back. All eight bits at once, as oakboat/gta6master does: what each single bit "
            "protects against is not known, so no single proofs are offered. Confirmed in game 2026-12-19 (VODKA)."),
        toggle("No ragdoll", &S.noRagdoll, [](bool on) { if (!on) PED::SET_PED_CAN_RAGDOLL(me(), TRUE); }),
        toggle("Unlimited stamina", &S.stamina),
        described(toggle("Infinite underwater breath", &g_infiniteBreath),
            "Every 0.5 s: SET_PED_MAX_TIME_UNDERWATER(player, 99999) and 0x16CA1E254AE061BD(0, 100), the values the "
            "cheat table uses. OFF leaves the last values (the game resets them on its own). Confirmed in game 2026-12-11."),
        described(action("Clean player (blood, dirt, wet, sweat)", [] { labsCleanPlayer(); }),
            "CLEAR_PED_BLOOD_DAMAGE, CLEAR_PED_ENV_DIRT, CLEAR_PED_WETNESS and SET_PED_SWEAT (0) on the player. "
            "Confirmed in game 2026-12-11."),
        section("Movement and powers"),
        described(toggle("Fast run", &S.fastRun, [](bool on) { if (!on) stopFastRun(); }),
            "Walking, running and sprinting are multiplied by Run speed: a force carries you the way you move, adjusted "
            "every frame until the speed fits (a sprint is 7 m/s; x2 is 14). Only on the ground, not against walls, and "
            "a jump keeps the speed you had. The log says what a sprint reached. Method: Kerosene (MIT). Confirmed in game "
            "2026-12-17 (log: a sprint at x2 reached 20 m/s, x2.5 reached 25 m/s)."),
        described(choice("Run speed", &S.runRate, floats(kRates, "x%.2f")),
            "The multiplier Fast run uses. x4 and x5 are hard to steer in streets."),
        described(toggle("Run indoors (apartments)", &g_runIndoors, [](bool on) { if (!on) runIndoorsRelease(); }),
            "Hold Shift and a direction inside an interior to run. The walking limit is lifted every frame and you are told "
            "to go no slower than a sprint; if the game still makes you walk after 0.6 s, you are pushed to running speed. "
            "Lifting the limit alone was not enough. The log says which of the two it was. Confirmed in game 2026-12-17."),
        toggle("Super jump", &S.superJump),
        action("Launch up", [] { launch(me(), 0.f, 25.f); }),
        described(action("Shockwave now", [] { shockwaveNow(); }),
            "Everyone and every car within the radius is thrown out and up, harder the closer it is: a person is knocked "
            "out first (TASK_KNOCKED_OUT), then gets its speed (SET_ENTITY_VELOCITY); a car is made dynamic and woken. "
            "Never you, your car, the other story character, players, bodyguards or animals. Riptide's Superhuman blast. Confirmed in game 2026-12-11."),
        described(toggle("Stomp on landing", &g_stompLanding),
            "After 0.6 s or more in the air (Super jump, a fall), the landing sends a shockwave. Confirmed in game 2026-12-16."),
        described(choice("Shockwave radius", &g_shockRadius, floats(kShockRadii, "%.0f m")),
            "For Shockwave now and Stomp on landing. From 35 m on, the people and cars around others are looked up too, "
            "because the game's own list only holds what is close to you."),
        described(choice("Shockwave strength", &g_shockStrength, floats(kShockStrengths, "x%.1f")),
            "How fast everyone and everything is thrown."),
        lab(toggle("Silent footsteps", &g_more.silentSteps, [](bool on) { if (!on) PED::SET_PED_CONFIG_FLAG(me(), 61, TRUE); }),
            "SET_PED_CONFIG_FLAG(player, 61, FALSE), TRUE when OFF - the table's config-flag call (same game function)."),
        toggle("Invisible", &S.invisible, [](bool on) { if (!on) ENTITY::SET_ENTITY_VISIBLE(me(), TRUE); }),
        toggle("Freeze in place", &S.freeze, [](bool on) { if (!on) ENTITY::FREEZE_ENTITY_POSITION(me(), FALSE); }),
        section("Characters"),
        action("Bring the other character here", [] { bringOtherCharacter(); }),
        risky(described(action("Become the person you aim at", [] { becomeAimed(); }),
            "HOW TO USE: aim at the person (right mouse button), then open the menu with F4 and pick this row - you do "
            "not need to keep aiming: the menu remembers the last person you aimed at for 30 s. "
            "A ped of the aimed person's model is created next to you and control moves to it with _CHANGE_PLAYER_TO_PED "
            "(player, ped, TRUE, FALSE, FALSE) - Cookie Trainer's model change, checked in game there and here 2026-12-11. "
            "It is permanent: it lasts until 'Back to my character' or until you load a save (it is never saved). "
            "With 'Return on arrest or death' ON you are put back after an arrest or a death. Your story character is "
            "kept hidden 25 m below you. The menu remembers the last person you aimed at for 30 s, so aim, open the menu "
            "and pick this row - no need to keep aiming. The phone crashed the game while borrowed (2026-12-11): "
            "'Block the phone while borrowed' below keeps the phone key from the game. "
            "(0x895CEAF912BFC7FF, the old row, is not SET_PLAYER_MODEL.)"),
            "Missions, the save and the phone expect Jason or Lucia: never open the phone, go back before you save or "
            "start a mission.",
            "Play as the aimed person's model now? Go back before you save."),
        risky(lab(action("Hulk form (Kyle's monster)", [] { becomeModel(kKyleMonsterKey, "hulk form"); }),
            "The same change into cs_kyle_monster (spawn key 0x4C602B0FD4B9212B), Riptide's Hulk Mode body. He moves "
            "with his own move set; pair it with Super jump, Stomp on landing and Shockwave below. Works in game "
            "2026-12-11; undo with the row below."),
            "Missions, the save and the phone expect Jason or Lucia: go back before you save or start a mission.",
            "Turn into Kyle's monster now? Go back before you save."),
        described(action("Hulk form: undo", [] { backToStoryCharacter(false); }),
            "Back to Jason or Lucia - the same as 'Back to my character' below: control moves back, the monster ped is "
            "deleted."),
        described(toggle("Block the phone while borrowed", &g_phoneGuard),
            "While you play a borrowed ped (Become the person, Hulk form, Character replacer) the keys bound to the "
            "pad's d-pad up (DpadUp in VODKA's bindings.ini, default Up; on Larp in controls.ini, default Up and 1) and a "
            "real pad's d-pad up are kept from "
            "the game every frame, so the phone cannot open - the game crashed with a null read in its own code when "
            "the phone opened on a borrowed ped (crashes.log 2026-12-11 19:27). Assumes the phone is on d-pad up "
            "(as in the Standard scheme); the blocked keys are in the ViceHook log. Needs ViceHook.dll of 2026-12-11 "
            "(blockGameKey)."),
        described(toggle("Return on arrest or death", &g_bodyAutoReturn),
            "For 'Become the person you aim at': ON (default) puts you back into Jason or Lucia 2 s after an arrest "
            "(TASK IS_PED_BEING_ARRESTED 0xBA0129776F5F60C5, corroborated) or 2.5 s after the borrowed ped died. OFF keeps "
            "the borrowed body through both - the game's own busted/wasted handling then runs on a ped that is not "
            "Jason or Lucia, which is the same untested ground as the phone."),
        lab(toggle("Use the game's own switch flags", &g_bodyGameFlags),
            "Test (2026-12-13): body changes call CHANGE_PLAYER_PED with (FALSE, TRUE, FALSE), the values the game's own "
            "lead switch passes (ViceHook 0.9.0's analysis, run in game there under larp). OFF keeps ours, (TRUE, FALSE, "
            "FALSE). The last flags decide how the game treats the ped you leave; the phone crash on a borrowed ped "
            "may behave differently - report what you see."),
        described(action("Back to my character", [] { backToStoryCharacter(false); }),
            "Control moves back to your story character (shown again where you stand), the borrowed ped is deleted. "
            "Labs OFF and Reset all values do this too. With a Character replacer below set, the replacement comes "
            "back after 5 s - set it to Off first."),
        risky(lab(choice("Character replacer: Jason", &g_replaceWith[0], replaceNames()),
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
        risky(lab(choice("Character replacer: Lucia", &g_replaceWith[1], replaceNames()),
            "As the Jason row, for Lucia - for example Lucia as Mandy. Works in game 2026-12-11 (Jason as Mandy), but "
            "not tested enough yet: it stays a Lab row."),
            "Same limits as Become the person: never open the phone (crash 2026-12-11), missions and the save expect "
            "Jason or Lucia.",
            "Replace Lucia permanently? Keep 'Block the phone while borrowed' ON."),
        described(unavailable("Character height"),
            "No height or scale native is known for this build: RDR2's _SET_PED_SCALE (0x25ACFC650B65C538) does not "
            "exist in the 1.0.2.1 native table, and the NativeDB has no other ped-scale setter. The Body shape rows "
            "below change proportions only. Not guessed."),
        described(toggle("Infinite focus", &g_infiniteFocus),
            "Every 0.5 s: _SET_PLAYER_SPECIAL_ABILITY_METER 0x74C5D2DAF356C98E(player, slot, 1.0) - full meter. Signature "
            "from VISE and LeonidaX; which slot is the focus meter is not known yet, so pick it below. Every 10 s the "
            "slot is read back (VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT) into the ViceHook log. Confirmed in game 2026-12-11 "
            "with slot 0."),
        described(choice("Focus slot", &g_focusSlot, {"0", "1", "2", "3"}),
            "Ability slot for Infinite focus (0 is the usual main slot). 'Focus meter: read' logs all four."),
        lab(action("Focus meter: read", [] { focusReadMeter(); }),
            "Read only: VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(player, slot) for slots 0..3 plus IS_SPECIAL_ABILITY_ENABLED/"
            "ACTIVE; all values to the ViceHook log (ViceLogs). Nothing is changed. Names are inferred, so this only finds out which "
            "slot is the focus meter."),
        section("Emotes"),
        described(choice("Emote", &g_emoteIndex, emoteNames()),
            "Scenario to play in place (names from the game's scenario list; the hash is joaat of the name)."),
        described(action("Play emote", [] { emotePlay(); }),
            "TASK_START_SCENARIO_IN_PLACE_HASH(player, scenario, 0, TRUE, 0, -1.0, FALSE) - the values the game's own "
            "scripts pass. On foot only. After 1.5 s IS_PED_USING_SCENARIO_HASH is read back and logged; some scenarios "
            "need a prop or spot and may not start everywhere. Confirmed in game 2026-12-11."),
        described(action("Stop emote", [] { emoteStop(); }),
            "CLEAR_PED_TASKS(player, TRUE, FALSE), as the game's scripts call it (also clears other player tasks)."),
        section("Body shape"),
        described(action("Body shape: check", [] { notify(bodyShapeState()); }),
            "Says whether the body rows work here: game build 1.0.2.1 (the first bytes of three game routines are "
            "compared before anything is called), Jason or Lucia played."),
        described(choice("Body fat", &g_bodyFat, names(kBodySteps, 7)),
            "Every fat control of the body at once, on top of the character's own value (read once). Written again every "
            "frame, because the game resets them; a control the game's animation keeps setting back is left to it. "
            "Confirmed in game 2026-12-17."),
        described(choice("Body muscle", &g_bodyMuscle, names(kBodySteps, 7)), "Every muscle control of the body at once. Confirmed in game 2026-12-17."),
        described(choice(std::string("Shape: ") + kBodyGroups[0], &g_bodyGroup[0], names(kBodySteps, 7)),
            "Chest fat and muscle, breast size, height, spacing and roundness, cleavage, chest height."),
        described(choice(std::string("Shape: ") + kBodyGroups[1], &g_bodyGroup[1], names(kBodySteps, 7)),
            "Belly fat, muscle and roundness, love handles."),
        described(choice(std::string("Shape: ") + kBodyGroups[2], &g_bodyGroup[2], names(kBodySteps, 7)),
            "Hip fat, muscle, width and height; butt fat, muscle and size."),
        described(choice(std::string("Shape: ") + kBodyGroups[3], &g_bodyGroup[3], names(kBodySteps, 7)), "Thigh and calf fat and muscle."),
        described(choice(std::string("Shape: ") + kBodyGroups[4], &g_bodyGroup[4], names(kBodySteps, 7)),
            "Shoulder, upper arm and forearm fat and muscle, biceps, triceps."),
        described(choice(std::string("Shape: ") + kBodyGroups[5], &g_bodyGroup[5], names(kBodySteps, 7)), "Back and neck fat and muscle."),
        described(action("Body shape: back to own", [] { bodyShapeReset(); notify("Body shape: back to the character's own"); }),
            "Every slider to Own: the next frame writes the character's own values back once, then the game has them. "
            "Method: KLVS and Z-ROX (Modmee); control ids and layout from Cookie Trainer (MIT). Game memory: build 1.0.2.1 "
            "only; a fault switches it off for the session."),
        section("Training (strength, cardio, focus)"),
        described(choice("Training of", &vhtrain::g_who, vhtrain::whoNames(), [](int) { vhtrain::refreshShown(); }),
            "Jason or Lucia: the values the phone's Fitness app shows. Starts on whoever you play; the other lead works too."),
        described(choice("Skill", &vhtrain::g_skill, {"All three", "Strength", "Cardio", "Focus"}, [](int) { vhtrain::refreshShown(); }),
            "What the rows below change: strength (max health, body), cardio (max stamina), focus, or all three."),
        described(action("Set max (level 4)", [] { vhtrain::setLevel(3, "at level 4"); }),
            "The highest level workouts give, its progress at zero. Each strength level adds 10 max health and each cardio "
            "level 10 max stamina, as the game's own workouts do. Lucia's special strength level 5 is left as it is."),
        confirmed(described(action("Set low (level 1)", [] { vhtrain::setLevel(0, "at level 1"); }),
            "Back to the first level, progress at zero. Max health and stamina drop by 10 per level, as the game's own "
            "settlement takes them back."), "Set the chosen training back to level 1? Max health and stamina drop with it."),
        described(choice("Level", &vhtrain::g_level, {"1", "2", "3", "4"}), "The level 'Set this level' writes."),
        described(action("Set this level", [] { vhtrain::setLevel(vhtrain::g_level, "set"); }),
            "The chosen level, progress at zero."),
        described(toggle("Freeze training (never drops)", &vhtrain::g_freezeShown, [](bool on) { vhtrain::setFreeze(on); }),
            "Keeps the chosen values exactly as they are now: when the game lowers them because you did not train, they are "
            "put back within a second. Kept in ViceMenu_Training.ini, so it holds after loads and restarts. Set max first, "
            "then freeze, to keep the top level for good."),
        described(action("Show the current values", [] { const int w = vhtrain::who(); vhtrain::withRecord(w, [w] { notify(vhtrain::describe(w)); }); }),
            "Levels as the Fitness app counts them (1 to 4), and which are frozen."),
        described(action("How training works", [] {
            vhguide::play("Training", {
                "Strength, cardio and focus each have 4 levels (the phone's Fitness app). Workouts raise them; not training lowers them again.",
                "ME > Vitals > Train: choose Jason or Lucia and a skill (or all three), then Set max, Set low or a level of your own.",
                "Freeze keeps the values as they are now, after loads too. Strength adds max health and cardio max stamina, 10 per level.",
                "A new strength level changes the body after you save and load once."});
        }), "Four short steps in the game's own hint box. Method: Kerosene's Training Levels (MIT). Game build 1.0.2.1 only. After "
            "changing strength, save and load once to see the new body."),
    }};
    g_pages[WANTED_P] = {"Wanted & Police", {
        section("Wanted level"),
        toggle("Never wanted", &S.neverWanted, [](bool on) {
            if (on) { S.savedWanted = PLAYER::GET_MAX_WANTED_LEVEL(); PLAYER::SET_MAX_WANTED_LEVEL(0); clearWanted(); }
            else {
                PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(me(), FALSE);
                PLAYER::SET_MAX_WANTED_LEVEL(S.savedWanted > 0 ? S.savedWanted : 5);
            }
        }),
        action("Clear wanted level", [] { clearWanted(); notify("Wanted level cleared"); }),
        choice("Wanted level to set", &S.wanted, {"0", "1", "2", "3", "4", "5", "6"}),
        action("Set wanted level", [] {
            if (S.wanted > 5 && !g_sixStars) return notify("6 stars need 'Allow six stars' ON");
            setWanted(S.wanted);
            if (g_lockWanted) g_lockedWanted = S.wanted;
            notify("Wanted level " + std::to_string(PLAYER::GET_PLAYER_WANTED_LEVEL(me())));
        }),
        described(toggle("Allow six stars", &g_sixStars, [](bool on) {
                if (on) { PLAYER::SET_MAX_WANTED_LEVEL(6); PLAYER::_SET_MAX_WANTED_LEVEL_2(20000); }
                else if (!S.neverWanted) PLAYER::SET_MAX_WANTED_LEVEL(5);
            }),
            "SET_MAX_WANTED_LEVEL(6) and _SET_MAX_WANTED_LEVEL_2 0xEA51341D15921F32(20000): the game caps both the stars "
            "and the wanted score; with both raised a chase reaches 6 stars (traced in game by Kerosene 0.10.1, PR #58: "
            "a story script itself calls SET_MAX_WANTED_LEVEL(6) at the sixth star). OFF sets the star cap back to 5. Confirmed in game 2026-12-16."),
        lab(toggle("Lock wanted level", &g_lockWanted, [](bool on) {
                if (on) g_lockedWanted = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
                notify(on ? "Wanted level locked at " + std::to_string(g_lockedWanted) : std::string("Wanted level unlocked"));
            }),
            "Keeps the wanted level you have when switching ON: once a second it is set back (CLEAR + "
            "VI_RAISE_PLAYER_WANTED_LEVEL) if it moved. Never wanted wins over it. Kerosene 0.10.1 does the same."),
        section("Police"),
        toggle("Police ignore you", &S.policeIgnore, [](bool on) { if (!on) setIgnore(kIgnorePolice, me(), false); }),
        toggle("No random police", &S.noCops, [](bool on) { if (!on) PED::SET_CREATE_RANDOM_COPS(TRUE); }),
        lab(toggle("Police dispatch off", &g_more.policeOff, [](bool on) { if (!on) MISC::_0xBD98CF676638B3A1(FALSE); }),
            "MISC 0xBD98CF676638B3A1(TRUE) every 0.5 s, FALSE when OFF - exactly as the cheat table's 'Police Dispatch Off'."),
        lab(toggle("No crime reports", &g_more.noReports, [](bool on) { if (!on) _UNNAMED::_0xD41C3E867A5D4652(FALSE); }),
            "0xD41C3E867A5D4652(TRUE) every 0.5 s, FALSE when OFF - the table's 'No Crime Reports'."),
        section("People around you"),
        toggle("Everyone ignores you", &S.everyoneIgnore, [](bool on) { if (!on) setIgnore(kIgnoreEveryone, me(), false); }),
        lab(toggle("Animals ignore me (hunting)", &g_animalsIgnore, [](bool on) { if (!on) animalsIgnoreRelease(); }),
            "Every 0.5 s each animal within 60 m (IS_PED_HUMAN false, never your bodyguards) gets "
            "SET_BLOCKING_OF_NON_TEMPORARY_EVENTS and SET_PED_FLEE_ATTRIBUTES(0): it should not flee from you, not even "
            "after a shot, and predators should not attack you. OFF gives every animal its reactions back. People are "
            "not touched. The flee number is the GTA V one: check in game."),
        described(toggle("Calm bystanders (no shocking events)", &g_calmBystanders),
            "SUPPRESS_SHOCKING_EVENTS_NEXT_FRAME every frame while ON: bystanders should not react to gunfire, crashes "
            "and the like. Nothing to put back when OFF. Confirmed in game 2026-12-08."),
        section("Uniforms (police, SWAT, navy, coast guard)"),
        described(choice("Uniform look", &vhuni::g_donor, vhuni::donorNames()),
            "Whose look to wear: 50 police, tactical (SWAT), navy, coast guard, fire and security officers of the game. "
            "You stay Jason or Lucia (missions, phone and money as usual); only the clothes and gear change."),
        described(choice("Look number", &vhuni::g_look, vhuni::lookNames()),
            "Most officers have several looks (with or without cap, vest, long sleeves...). A number past the last one "
            "takes the last."),
        described(action("Wear this uniform look", [] { vhuni::wearChosenLook(); }),
            "The officer's whole look goes onto you, the way Kerosene's 'Wear Their Look' does it (MIT; the game's own "
            "look and dressing routines, build 1.0.2.1 only, every routine's first bytes checked, every call under "
            "SEH). Its files load first (up to 10 s). Nothing is saved: after a load the game puts your outfit back - "
            "unless 'Keep after loads' is ON."),
        described(choice("Uniform pieces", &vhuni::g_group, {"Police & security gear", "Tactical & military gear", "Uniforms & workwear"},
            [](int) { vhuni::refreshPieces(); }),
            "Single pieces that no shop sells: 756 from Kerosene's Extra Pieces list (MIT), only those for your body are listed."),
        described(choice("Uniform piece", &vhuni::g_piece, {"(open the group row first)"}),
            "Category and name of the piece. Pieces from an officer's kit load that officer's kit first."),
        described(action("Put this piece on", [] { vhuni::wearChosenPiece(); }),
            "Over what you wear now, in its slot. Up to 6 s to load; the log says what the game answered."),
        risky(confirmed(described(action("Unlock the uniform pieces in your wardrobe", [] { vhuni::toWardrobe(); }),
            "The 109 uniform pieces that the game's item catalogue has (tactical shirts, cargos, boots, helmets, body "
            "armour, work uniforms) go into your wardrobe as owned clothes, on top of what you have: wear them at any "
            "wardrobe like bought ones, and saving keeps them. Only the pieces for your character, never twice (the "
            "clothing library's add, build 1.0.2.1). The police kit pieces and the officer looks are not catalogue items: "
            "the game would take them out of the wardrobe, so they stay on the rows above."),
            "Add the uniform pieces to your wardrobe? Saving keeps them."),
            "Changes the save: the pieces are owned for good."),
        described(action("Take off the pieces put on here", [] { vhuni::takeOffAll(); }),
            "Takes off every piece this page put on (0xD91AA37E72B91618)."),
        described(action("Back to your own look", [] { vhuni::ownLook(); }),
            "Your character's own default look; your saved outfits are at any wardrobe. Ends 'Keep after loads' for the look."),
        described(toggle("Keep after loads", &vhuni::g_keep),
            "After a load, a new game or a character switch the uniform look and the pieces from this page go on "
            "again 5 s later (the game drops clothes it does not sell when it loads). OFF: nothing is put on again."),
    }};
    g_pages[WEAPONS_P] = {"Weapons & Loadouts", {
        section("Give weapons"),
        choice("Weapon set", &g_loadout, names(kLoadoutNames, 4)),
        described(action("Give selected weapon set", [] { giveWeaponSet(); }),
            "Gives every weapon of the set one by one, the game's way (VI_GIVE_ITEM_TO_PED_ASYNC, as on ARSENAL > Give "
            "Weapon). The game's own cheat collections are ignored for your character (in game 2026-12-13). Needs the "
            "new ViceHook.dll."),
        link("Open single Weapon Library", WEAPON_LIBRARY_P),
        link("Give a single weapon: Weapon Library > GIVE [LAB]", WEAPON_LIBRARY_P),
        section("Ammo"),
        toggle("Infinite ammo (no reload)", &S.infAmmo, [](bool on) { if (!on) WEAPON::SET_PED_INFINITE_AMMO_CLIP(me(), FALSE); }),
        described(toggle("Infinite reserve ammo", &g_reserveAmmo, [](bool on) {
                if (!on && me().valid()) WEAPON::_0xB97496400434A90C(me(), FALSE);
            }),
            "WEAPON 0xB97496400434A90C(player, TRUE) every 0.5 s, FALSE when OFF: the separate infinite-ammo switch of "
            "the PC reference menu as gta6master calls it (the clip switch above is a different native). Confirmed in game 2026-12-08."),
        toggle("Explosive bullets (aimed target)", &S.explosiveAmmo),
        described(toggle("Explosive ammo cheat (game's own)", &g_explosiveCheat, [](bool on) {
                vh::invoke<void>(0xFC2FB742A0E6A6F3ull, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
            }),
            "PLAYER _SET_EXPLOSIVE_AMMO_CHEAT 0xFC2FB742A0E6A6F3(player, on) (vi-natives); per VISE it sets the game's "
            "persistent cheat bit 0x01 at CPlayerInfo+0x10A, the classic explosive-ammo cheat. OFF clears it. "
            "Confirmed in game 2026-12-11."),
        described(toggle("Fire ammo cheat (game's own)", &g_fireCheat, [](bool on) {
                vh::invoke<void>(0x080FFE81EDA3499Eull, PLAYER::GET_PLAYER_INDEX(), on ? TRUE : FALSE);
            }),
            "PLAYER _SET_FORCE_PLAYER_CHEAT_FLAG 0x080FFE81EDA3499E(player, on) (vi-natives); per VISE the fire-ammo bit "
            "0x02 at CPlayerInfo+0x10A. OFF clears it. Confirmed in game 2026-12-11."),
        described(choice("Impact effect", &g_impactMode, {"Off", "Explosive", "Incendiary", "Teleport gun", "Delete gun", "Force gun"}),
            "When you shoot, a line probe from the gameplay camera along its aim finds the hit (SHAPETEST "
            "START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE + GET_SHAPE_TEST_RESULT, status 2 = done) and there: "
            "ADD_EXPLOSION / START_SCRIPT_FIRE / teleports you / deletes the entity hit / pushes it with "
            "APPLY_FORCE_TO_ENTITY. Same calls and arguments as Cookie Trainer 1.x (probe checked in game there). "
            "Explosions and fire never go off within 3 m of you. Never deletes you or the vehicle you sit in. "
            "Confirmed in game 2026-12-11 (explosive, incendiary, teleport, delete and force gun)."),
        section("Damage"),
        toggle("One-shot kills (aimed target)", &S.oneShot),
        lab(choice("Weapon damage", &g_more.weaponMult, {"Off", "x2", "x5", "x10", "x50", "x100"},
                   [](int i) { if (i == 0) moreResetWeapon(); }),
            "PED 0x8260873322470EBB(player, current weapon, x) every 0.5 s; the previous weapon goes back to 1.0 on a "
            "switch and when Off. Current weapon via GET_CURRENT_PED_WEAPON as the cheat table reads it. No effect in "
            "game 2026-12-08: now also set on the ped you aim at while shooting (the native may scale the damage a "
            "ped takes); what happens is logged to the ViceHook log (ViceLogs). 2026-12-19 (VODKA): more damage seen in game while 'Weapon damage (alt native)' was on as well, so which of the two does it is still open: test each alone."),
        lab(choice("Weapon damage (alt native)", &g_more.altDamage, {"Off", "x2", "x5", "x10", "x50", "x100"},
                   [](int i) { if (i == 0) moreResetAltDamage(); }),
            "SET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER(player, x) every 0.5 s, 1.0 when Off (0xEE484EF528851B79, "
            "ped + float). Its name is a third-party guess the code layout contradicts, so the effect is unknown - "
            "it may scale the damage others deal to you. The two getters are read back and logged on every change. 2026-12-19: x2 read back as 2.000 (the value is stored); tested only together with 'Weapon damage'."),
        described(choice("NPC melee damage", &g_more.aiMelee, {"Off", "x0 (none)", "x0.25", "x0.5", "x2", "x5"},
                   [](int i) { aiMeleeChanged(i); }),
            "SET_AI_MELEE_WEAPON_DAMAGE_MODIFIER(x) every 0.5 s (0x22BE8DAB99B9F212, one float, NativeDB corroborated; "
            "its GTA V hash converts to exactly this one). Off calls the game's own RESET_AI_MELEE_WEAPON_DAMAGE_MODIFIER. "
            "Applies to all NPC punches/melee, not only against you. Confirmed in game 2026-12-19 (VODKA)."),
    }};
    if (Item* row = pageRow(WEAPONS_P, "Weapon set")) row->description = "Select one of the four sets; the details panel lists the weapon groups in it.";
    g_pages[VEHICLE_P] = {"Vehicle Condition", {
        section("Repair"),
        action("Repair and clean", [] { repairVehicle(); if (myVehicle().valid()) notify("Vehicle repaired"); }),
        action("Fix tyres", [] { fixTyres(); }),
        action("Flip upright", [] { flipVehicle(); }),
        toggle("Auto repair", &S.vehAutoRepair),
        section("Protection"),
        toggle("Indestructible", &S.vehGod, [](bool on) { if (!on) restoreVehGod(); }),
        toggle("Seatbelt (never fall off)", &S.seatbelt, [](bool on) { if (!on) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(me(), 0); }),
        lab(toggle("No explosion on contact", &g_more.noContactBoom, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(myVehicle(), TRUE);
            }),
            "SET_ALLOW_VEHICLE_EXPLODES_ON_CONTACT(vehicle, FALSE), TRUE when OFF - second half of the table's "
            "'Anti-Lockon & No Explode on Contact'."),
        lab(toggle("Reinforced vehicle", &g_labs.strong, [](bool on) { if (!on) labsRestoreVehicle(kLabsStrong); }),
            "SET_VEHICLE_STRONG(TRUE) on the current vehicle every 0.5 s. OFF, or leaving the vehicle for another one, "
            "sets it back to FALSE (assumed default)."),
        lab(toggle("Survives heavy explosions", &g_labs.noExplode, [](bool on) { if (!on) labsRestoreVehicle(kLabsExplode); }),
            "The explode flag alone had no effect in game. Now also SET_ENTITY_PROOFS(vehicle, 0xFF, FALSE) - all eight "
            "proof bits, because which one is the explosion bit is unknown, so bullets, fire and crashes are covered too - "
            "and the petrol tank takes no damage and catches no fire. OFF puts the vehicle's old proof mask (read first, "
            "logged) and the defaults back."),
        lab(toggle("No homing-missile lock-on", &g_labs.noLockon, [](bool on) { if (!on) labsRestoreVehicle(kLabsLockon); }),
            "SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON(FALSE) on the current vehicle (native name spelled as in the game). "
            "OFF sets TRUE again (assumed default)."),
        section("Other"),
        toggle("Invisible vehicle", &S.vehInvisible, [](bool on) { if (!on) restoreVehInvisible(); }),
        action("Show current vehicle model ID", [] {
            Vehicle v = myVehicle();
            if (!v.valid()) return notify("Not in a vehicle");
            const uint64_t modelKey = ENTITY::GET_ENTITY_MODEL(v);
            char b[112];
            snprintf(b, sizeof(b), "Vehicle model key: 0x%016llX", static_cast<unsigned long long>(modelKey));
            notify(b);
        }),
        action("Explode", [] {
            Vehicle v = myVehicle();  // the same failure behaviour as every vehicle action (feature spec vehicle.explode)
            if (!v.valid()) return notify("Not in a vehicle");
            VEHICLE::EXPLODE_VEHICLE(v, TRUE, FALSE, Entity{});
        }),
    }};
    g_pages[DRIVING_P] = {"Driving", {
        section("Controls"),
        described(toggle("Left click does not accelerate", &g_noLeftClickGas),
            "ON by default. Larp itself puts the left mouse button on the right trigger (fire / accelerate); controls.ini cannot unbind "
            "it. ON: while you sit in a vehicle, the menu is closed and the right button is up, the left button's press "
            "does not reach the game (W stays the accelerator). Aiming with the right button + left click still fires. "
            "Uses the left-click block of the ViceHook.dll that comes with VINCO."),
        choice("Engine power", &S.power, floats(kPower, "x%.0f"), [](int i) {
            Vehicle v = myVehicle();
            if (i == 0 && v.valid()) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f);
        }),
        described(choice("Power control", &g_powerControl, {"Off (full power always)", "Gentle", "Strong"}),
            "With a lot of Engine power (or Top speed) the wheels spin and the car hardly steers. The game has no grip or "
            "handling native in this build, so this works like a traction control: while you steer (A / D or the arrow "
            "keys) the extra power drops to half (Gentle) or a fifth (Strong), and it comes in gradually while the car "
            "pulls away (below 36 kph / 22 mph); eased in and out. Off: full power always, as before. In testing."),
        described(choice("Vehicle weight", &vhgs::g_weightPick, {"Normal", "x1.25", "x1.5", "x2"}, [](int i) { if (i == 0) vhgs::weightRelease(); }),
            "The mass of the car you drive, held every frame: a heavier car spins its wheels less under a lot of Engine "
            "power, leans on the road and is pushed around less (it also pulls away a bit slower). Normal puts the "
            "car's own weight back; leaving the car does too. The log says the weight before and after. Method: "
            "ViceHook 0.26's vehicle handling (MIT), checked against this game build before use. In testing."),
        action("Speed boost", [] { boost(15.f); }),
        lab(choice("Top speed", &g_more.topSpeed, {"Off", "-50%", "+25%", "+50%", "+75%", "+100%"},
                   [](int i) { topSpeedPicked(i); }),
            "Moves the vehicle's speed limit (MODIFY_VEHICLE_TOP_SPEED) and gives the engine the power to reach it (x2 to x10; "
            "Engine power above wins when it is set). Before 2026-12-16 only the limit was raised, which is not felt when "
            "the engine never gets there. Needs a long straight road; the log says how fast you went."),
        action("Jump", [] {
            Vehicle v = myVehicle();  // feature spec vehicle.jump
            if (!v.valid()) return notify("Not in a vehicle");
            launch(v, ENTITY::GET_ENTITY_SPEED(v), 9.f);
        }),
        action("Stop", [] { boost(0.f); }),
        action("Engine on", [] {
            Vehicle v = myVehicle();
            if (v.valid()) VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
        }),
        described(toggle("Kill engine (stays off)", &g_more.killEngine, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_VEHICLE_ENGINE_ON(myVehicle(), TRUE, TRUE, FALSE);
            }),
            "SET_VEHICLE_ENGINE_ON(vehicle, FALSE, TRUE, TRUE); OFF (vehicle, TRUE, TRUE, FALSE) - as the table. Confirmed in game 2026-12-08."),
        described(toggle("No gravity", &g_more.noGravity, [](bool on) {
                if (!on && myVehicle().valid()) VEHICLE::SET_VEHICLE_GRAVITY(myVehicle(), TRUE);
            }),
            "SET_VEHICLE_GRAVITY(vehicle, FALSE), TRUE when OFF. The table passes the integer 0/1, which matches "
            "the NativeDB's bool. Confirmed in game 2026-12-08."),
        section("Fuel and nitrous"),
        described(action("Show fuel and nitrous", [] { showFuelLevel(); }),
            "Reads VEHICLE _GET_VEHICLE_PETROL_CAPACITY_AND_LEVEL 0x9D3825FF88C2ACF0(vehicle, &capacity, &level), _HAS_NITROUS "
            "0xCAC43A3DF62352DD and IS_NITROUS_ACTIVE 0x6A3A984C13B3B0E7 (vi-natives). Nothing is changed."),
        described(toggle("Infinite fuel (tank never drops)", &g_fuelFloor, [](bool on) {
                const Vehicle v = myVehicle();
                if (!on && v.valid()) vh::invoke<void>(0x6B5AE56CDDA2D72Aull, v, 0.f);
            }),
            "VEHICLE _SET_MIN_PETROL_LEVEL_FRACTION 0x6B5AE56CDDA2D72A(vehicle, 1.0) every 0.5 s: the level cannot drop "
            "below a full tank; OFF sets 0.0 (scripts pass 0.05, 1.0 and 0). Confirmed in game by Kerosene 0.10.1 and "
            "here 2026-12-20."),
        described(toggle("Keep the tank full (refill)", &g_labs.fuel),
            "Every 0.5 s: _SET_PETROL_LEVEL_FRACTION 0x27AF2B2CB362AC7B(current vehicle, 1.0) refills the tank (named in "
            "ragetools vi-natives; Kerosene checked the fuel natives in game). 'Infinite fuel (tank never drops)' instead "
            "holds a minimum level; one of the two is enough. Confirmed in game 2026-12-16."),
        described(choice("Nitrous capacity", &g_nitroCapacity, {"Unchanged", "x1", "x2", "x5", "x10"}, [](int i) {
                const Vehicle v = myVehicle();
                if (!v.valid()) return notify("Get into a vehicle first");
                if (i > 0 && boostCrashModel(v)) return notify("Not on this vehicle: a boost here crashes the game when it is called");
                vh::invoke<void>(0x20040CD6E8318D64ull, v, i > 0 ? kNitroCapacities[i] : 1.f);
                notify(std::string("Nitrous capacity ") + (i > 0 ? "set" : "back to x1"));
            }),
            "VEHICLE _OVERRIDE_NITROUS_CAPACITY 0x20040CD6E8318D64(vehicle, float) once on the vehicle you sit in (writes "
            "the engine component's nitrous capacity, VISE; scripts pass 1.0). Needs a nitrous kit (Workshop > Nitrous). Confirmed in game 2026-12-16."),
        described(toggle("Infinite nitro (needs a nitro kit)", &g_labs.nitro),
            "Every 0.5 s: VEHICLE _SET_NITROUS_LEVEL 0xF8608BD96BB7A1E7(current vehicle, 1.0) refills the nitrous. "
            "Confirmed in game 2026-12-16."),
        section("Auto-drive"),
        described(action("Auto-drive to the waypoint", [] { driveStart(1); }),
            "Follows the game's GPS route, the line on the map, turns included (the cruise task with the GPS-route flag "
            "0x4000000, Kerosene 0.14, MIT); without a route, or past its end, the road by the waypoint "
            "(TASK_VEHICLE_DRIVE_TO_COORD(you, car, waypoint, speed, style, 0, 0, 15 m, 0)) - you must sit in the driver's "
            "seat. Stops at the waypoint, when it is removed, when you leave the wheel, or when you press W or S. A moved "
            "waypoint is followed. Cookie Trainer's Auto-Drive. The road-node way confirmed in game 2026-12-17; the GPS route in testing."),
        described(action("Auto-drive: cruise around", [] { driveStart(2); }),
            "TASK_VEHICLE_DRIVE_WANDER(you, car, speed, style, FALSE): drives anywhere until you press W or S. "
            "Confirmed in game 2026-12-20."),
        described(choice("Auto-drive style", &g_driveStyle, names(kDriveStyleNames, 4), [](int) { driveRetune(); }),
            "GTA V's driving-style flags: Careful 786468, Normal 786603, Rushed 1074528293, Ignore lights 2883621. "
            "Works at once, also while the car is driving. Confirmed in game 2026-12-17."),
        described(choice("Auto-drive speed", &g_driveSpeed, {"25 mph", "35 mph", "50 mph", "60 mph", "80 mph"}, [](int) { driveRetune(); }),
            "Cruise speed. Works at once, also while the car is driving. Confirmed in game 2026-12-17."),
        described(action("Stop auto-drive", [] { driveStop("stopped"); }), "CLEAR_PED_TASKS(you): you have the wheel again."),
        section("This vehicle"),
        described(action("Police siren on / off", [] { siren::toggleOnMyVehicle(); }),
            "Puts the four parts every police car shares on the car or motorbike you sit in (or takes them off again): "
            "then the horn switches a police siren with lights on and off, and the look stays as it is. Changes the "
            "vehicle; the same row takes it off. Uses ViceHook.dll's part routine (the Workshop's); the result is in the "
            "log. Method: Kerosene (MIT), from Gamen0ut's pull request #70."),
        described(choice("Police & service version", &svc::g_index, svc::names()),
            "30 police, coast guard, military, taxi and service versions the game builds from a plain model and one of "
            "its presets (each spawn takes the model's next preset), and the Rhino tank. List and presets: Kerosene "
            "0.13.5 data/vehicles.txt (MIT)."),
        described(action("Spawn this version (no tracker)", [] { svc::spawnSelected(); }),
            "Spawns it 7 m in front of you, applies the preset with _APPLY_VEHICLE_PRESET_BY_HASH (the Stockade's and "
            "Tempesta's body is put back, as Kerosene does), then takes the six tracker parts off so a workshop can take "
            "it. A real police version stays a police vehicle to the game (no fuel, no mod shop): for a car to keep, "
            "use the police look below. Needs experimental spawning."),
        risky(described(action("Police look on this car (stays a normal car)", [] { svc::policeLookOnMyCar(); }),
            "The patrol car's parts of your model (light bar, markings, push bar...) go onto the car you sit in, but its "
            "mod kit stays the normal one: to the game it stays a normal car you can register, fuel and tune (a real "
            "police version gets no fuel and no mod shop). A hidden copy of your model gets the police preset for a "
            "second, its parts are read and the copy is deleted. Needs experimental spawning. Changes the vehicle. "
            "Finding: NotHGM/save-garage and Neon Tide (PS5 tests); presets: Kerosene (MIT)."),
            "The parts stay on the car; the mod shop can take them off again."),
        risky(described(action("Police car to keep (the one you sit in)", [] { svc::policeToKeeper(); }),
            "A police car the game made stays a police vehicle to it (no fuel, no mod shop, the garage does not take it), "
            "and the Garage rows below only copy cars that already stand in one of your garages. This row spawns a normal "
            "car of the same model, puts all parts of the police car on it except the six trackers (light bar, markings, "
            "push bar...), places it where the police car stands, seats you in it and deletes the police car. Then it is "
            "cleaned and registered: drive into a Pay 'n' Spray or mod shop, then into your garage. Needs experimental "
            "spawning. Finding: NotHGM/save-garage and Neon Tide (police look on a normal car, PS5 tests; facts only)."),
            "replaces the police car with a new car of yours; the police car is deleted.",
            "Turn this police car into a normal car of yours with the same look? The police car is deleted."),
        described(action("Prepare for the workshop (no tracker, registered)", [] { svc::prepareForWorkshop(); }),
            "Clean this vehicle and Register as personal vehicle in one go, then the parts are read back and the log says "
            "whether a tracker part stayed on (the workshop refuses a car with one). Then drive into a Pay 'n' Spray or "
            "mod shop. Changes the save."),
        described(action("Clean this vehicle", [] { moreCleanVehicle(); }),
            "Not stolen, owned by you, unlocked, and the six tracker parts removed with 0xBAF45734DD937C4E (hashes "
            "verified live by LeonidaX on PS5; ghst-trainer does the same). Changes the vehicle. Confirmed in game 2026-12-08."),
        risky(confirmed(described(action("Register as personal vehicle", [] { moreRegisterVehicle(); }),
            "Not stolen, owned by you, SET_VEHICLE_OWNER_PED 0x5FC35E2C773B430B(vehicle, player) and REGISTER_PLAYER_VEHICLE "
            "0xB75562FC1AFDD722(player index, vehicle, TRUE) as LeonidaX calls them; then drive into a Pay 'n' Spray. "
            "The tracker parts are left alone (use 'Clean the vehicle' for that); the result goes to the "
            "log. Changes the save. Note (2026-12-11): vi-natives and VISE name 0xB75562FC1AFDD722 "
            "_SET_BLOCK_ENTITY_FOR_PLAYER_INTERACTION, not REGISTER_PLAYER_VEHICLE - check in game whether the car "
            "really stays yours (park it far away, come back later)."),
            "Register the vehicle you sit in as your personal vehicle? This changes the save."),
            "The vehicle becomes a saved personal vehicle for good; the game may treat it like a bought one in missions "
            "and garages."),
        section("My vehicles"),
        risky(described(action("Make this police car mine (siren and look)", [] { svc::policeToKeeper(); }),
            "The same as 'Police car to keep' above: sit in the police car, use this row and confirm. You get a normal "
            "car of the same model with all its police parts (light bar, siren, markings) except the trackers, at the "
            "wheel and registered; the police car is deleted. Then drive it into a Pay 'n' Spray or mod shop and into "
            "your garage, so the game keeps it. The list below only remembers models: a police car spawned from it "
            "comes back plain."),
            "replaces the police car with a new car of yours; the police car is deleted.",
            "Turn this police car into a normal car of yours with the same look? The police car is deleted."),
        described(choice("My vehicle", &g_myVehIndex, {"(list is empty)"}),
            "The menu's own list of your vehicles (ViceMenu_MyVehicles.tsv beside the menu, one row per model). The game "
            "has no known native that lists owned or garaged vehicles, so the list fills itself: 'Register as personal "
            "vehicle' adds the car, 'Add the vehicle I sit in' adds it by hand, and the optional auto-add below checks "
            "each vehicle you get into once. Model only: paint, upgrades and police parts are not stored, and the game "
            "does not know the list (it is not your garage)."),
        described(action("Spawn selected vehicle", [] { myVehiclesSpawnSelected(); }),
            "Spawns the selected model 6 m ahead on the experimental library spawn path (needs SETTINGS > Labs > Enable "
            "experimental library spawning), then marks it as not stolen and owned by you (SET_VEHICLE_IS_STOLEN FALSE, "
            "SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER TRUE, as Register does). Remembered for 'Delete my spawned entities'."),
        described(action("Spawn selected vehicle and get in", [] { spawnAndGetIn([] { myVehiclesSpawnSelected(); }); }),
            "As 'Spawn selected vehicle', then puts you at the wheel - for vehicles that are hard to get into on foot "
            "(boats, aircraft, big trucks)."),
        described(action("Add the vehicle I sit in", [] { myVehiclesAddCurrent("added by hand", false); }),
            "Puts the model of your current vehicle on the list (once per model)."),
        confirmed(described(action("Remove selected from the list", [] { myVehiclesRemoveSelected(); }),
            "Only the list entry: the game's vehicle and the save are not touched."),
            "Remove the selected vehicle from the My vehicles list?"),
        lab(toggle("Auto-add my vehicles", &g_myVehAuto),
            "Each time you get into another vehicle, one check: when the game does not call it stolen "
            "(IS_VEHICLE_STOLEN 0x14E9193CDDCCA2CF, inferred) it goes on the list. No scans: one native call per vehicle "
            "change. Mission vehicles you were given count as not stolen too, so remove what does not belong."),
        risky(lab(toggle("All garages: 10 spots", &g_garageTen, [](bool on) { garageTenChanged(on); }),
            "One switch, remembered: every garage you own becomes the game's own 10-spot garage (garage_10), with its cars left where "
            "they are, and the game's count of spots grows with it, so you can register more cars. Done again by itself after "
            "each load and for a garage you buy later. Within 250 m of a garage its own count is the original one, so no car is "
            "placed in a wall: inside you see what you saw before, the other cars come by phone. The parking of a safehouse "
            "stays as it is. OFF: the original count is back at once; garages already changed keep their 10 spots in the save. "
            "The game may allow about 40 cars in all. Not yet tested in game."),
            "changes the type of every garage in your save (the save folder is copied first) and a list of the game in memory.",
            "Give every garage 10 spots and keep it that way? This changes the save (a backup is made first)."),
        described(choice("Garage: car", &g_garageCarIndex, {"Automatic"}),
            "The saved car that the two rows below copy or remove, with the number of its garage. The list is read from your "
            "save when this page opens. Automatic takes the first car of the game's own list, not the one you sit in."),
        described(choice("Garage: garage", &g_garageIndex, {"Automatic"}),
            "Where the copy goes: number, cars / spots, first car. Automatic takes the first garage with a free spot."),
        risky(described(action("Garage: copy the car into a free spot", [] { garageCopyToFreeSpot(); }),
            "Copies the car chosen in 'Garage: car' with its parts into a free spot of the garage chosen in 'Garage: garage'. "
            "Only cars that already stand in one of your garages can be copied, not the car you sit in (for a police car: "
            "'Police car to keep' first, then drive it into the garage). "
            "The copy stays as a normal car of yours, also after saving and loading (Confirmed in game 2026-12-17). Way back: "
            "'remove the copy', or the save backup made first."),
            "writes a new car into your inventory and so into the save (backup made automatically).",
            "Copy the chosen car into a free spot of the chosen garage? This changes the save (a backup is made first)."),
        risky(lab(action("Garage: remove the copy", [] { garageRemoveChosen(); }),
            "Takes the car chosen in 'Garage: car' out of its garage, with its parts. Only while an exact copy (same car, same "
            "parts) is parked in another spot, so the last one always stays. The save folder is copied first. Not yet tested "
            "in game."),
            "removes a car from your inventory and so from the save (backup made automatically).",
            "Remove the chosen copy from its garage? This changes the save (a backup is made first)."),
        described(action("Garage: list garages and cars", [] { garageList(); }),
            "Read only. Writes every garage with its spots and the cars in it to the ViceHook log, also saved cars that stand "
            "in no garage, and shows the sums. Confirmed in game 2026-12-17."),
        described(toggle("Car alarms off", &g_noCarAlarm),
            "The alarm of the car you are in or getting into is switched off the moment it sounds (IS_VEHICLE_ALARM_ACTIVATED, "
            "then SET_VEHICLE_ALARM FALSE; checked four times a second, the log says when). Idea: Riptide's Auto Remove Car "
            "Alarms (MIT). In testing."),
        described(choice("Vehicle jump key", &g_vehJumpKey, {"Off", "NUM /", "Page Up", "Page Down"}),
            "With the menu closed this key makes the vehicle you drive hop up, keeping its speed (the same push as Jump "
            "above). Only the driver, not in the air or in water, once a second at most. Idea: Riptide's Vehicle Jump, from "
            "Gamen0ut's pull request #72 (MIT). Off by default. In testing."),
        described(toggle("No key needed for spawned vehicles", &g_noKeySpawned),
            "Every vehicle the menu spawns (libraries, My vehicles, police and service versions) starts without the Key "
            "Cloner: unlocked and its immobilizer cleared, again 1 s and 4 s later. Kerosene's 'No Key Needed' (MIT, "
            "checked in game there). ON by default."),
        described(action("Hotwire and unlock this vehicle", [] { moreHotwire(); }),
            "VEHICLE 0xE0EF4FFB6A7C23C7(v, FALSE), 0xEF7185CF3B34C7C6(v, FALSE), SET_VEHICLE_DOORS_LOCKED(v, 1) - "
            "the table's Auto-Hotwire, once. Confirmed in game 2026-12-08."),
        described(choice("Upgrade", &g_upgradeIndex, {"Nitro kit A", "Nitro kit B", "Bulletproof windows", "Blackout tint"}),
            "Recipe for the row below; the nitro kit is what 'Infinite nitro' needs. Confirmed in game 2026-12-08."),
        described(action("Install upgrade", [] { moreInstallUpgrade(); }),
            "0xF8D9720AB9633C40(vehicle, recipe hash) with the table's recipe hashes. Changes the vehicle permanently. Confirmed in game 2026-12-08."),
        lab(choice("Interior colour", &g_interiorColour, {"Unchanged", "Black", "White", "Red", "Tan", "Blue"}, [](int i) {
                const Vehicle v = myVehicle();
                if (!v.valid() || i <= 0) return;
                const InteriorColour& c = kInteriorColours[i];
                vh::invoke<void>(0xF572D40E6E37C972ull, v, c.r, c.g, c.b);
                notify(std::string("Interior colour: ") + c.name);
            }),
            "VEHICLE _SET_INTERIOR_DIRT_COLOUR 0xF572D40E6E37C972(vehicle, r, g, b) (vi-natives; VISE: values up to 255, "
            "the vehicle's shader extension). Not undone by choosing Unchanged."),
        action("Open all doors", [] { vehicleDoors(true); }),
        action("Close all doors", [] { vehicleDoors(false); }),
        action("Lock doors", [] {
            Vehicle v = myVehicle();
            if (v.valid()) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 2); notify("Doors locked"); }
        }),
        action("Unlock doors", [] {
            Vehicle v = myVehicle();
            if (v.valid()) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1); notify("Doors unlocked"); }
        }),
        action("Lights on", [] { Vehicle v = myVehicle(); if (v.valid()) VEHICLE::SET_VEHICLE_LIGHTS(v, 3); }),
        action("Lights normal", [] { Vehicle v = myVehicle(); if (v.valid()) VEHICLE::SET_VEHICLE_LIGHTS(v, 0); }),
        section("Radio"),
        described(unavailable("Radio: choose station / off"),
            "Removed: the call used for it (0xBB4785FF35F169D8) is GIVE_WEAPON_COMPONENT_TO_ENTITY on hexm, "
            "not a radio call - the game refused it on the vehicle. No radio-set native is known for this build yet."),
        lab(toggle("Radio: next track on NUM *", &vhgs::g_radioKey),
            "In a vehicle with the menu closed, NUM * asks the game for the next track or station (SKIP_RADIO_FORWARD, the "
            "row below), without a notification; the station index goes into the log. Lab until the log shows it works."),
        lab(action("Radio: skip forward", [] { moreRadioSkip(); }),
            "AUDIO SKIP_RADIO_FORWARD() (0x71D163DA92244226, no arguments, NativeDB corroborated): the game's own "
            "'next track/station' call. Logs DOES_PLAYER_VEH_HAVE_RADIO, the station index and IS_RADIO_RETUNING "
            "before, right after and 1.5 s later."),
    }};
    g_pages[TELEPORT_P] = {"Teleport & Places", {
        section("Places"),
        described(action("Undo last teleport", [] { undoTeleport(); }),
                  "Back to where you stood before the last teleport of this menu (you, or the vehicle you drive). "
                  "Cookie Trainer has the same row."),
        described(choice("Place", &g_presetIndex, presetNames()),
                  "The cheat table's 25 named places (coordinates decoded from its data)."),
        described(action("Go to place", [] { moreTeleportPreset(); }),
                  "Teleports to the place above at the table's height (no ground snap, as in the table)."),
        described(action("To map waypoint", [] { startWaypointTeleport(); }),
                  "Teleports to the waypoint set on the map and waits for the ground there before it lets go. "
                  "Confirmed in game 2026-12-16 (the log records the arrival at the waypoint on 5 days up to 2026-12-20)."),
        described(toggle("Teleport on map click", &vhgs::g_mapClickTp, [](bool on) { if (on) vhgs::mapClickRemember(); }),
            "Set a waypoint on the map: as soon as the map is closed and the game runs again, you are teleported there "
            "(the same teleport as 'To map waypoint'). A waypoint that was already set when you switched it on is left alone. "
            "Confirmed in game 2026-12-19 (log: the map click was seen and the teleport followed)."),
        action("Into the nearest vehicle", [] { enterNearestVehicle(); }),
        action("To the other character", [] { goToOtherCharacter(); }),
        section("Short moves"),
        action("Forward 5 m", [] { step(5, 0); }),
        action("Up 5 m", [] { step(0, 5); }),
        action("Down 5 m", [] { step(0, -5); }),
        described(choice("Ground teleport distance", &g_labsTeleportIndex, names(kLabsTeleportNames, 4)),
            "Distance for the ground teleport below. Confirmed in game 2026-12-08."),
        described(action("Teleport forward onto the ground", [] { labsTeleportForward(); }),
            "Moves you (or your vehicle) forward by the distance, then onto the ground if it is loaded within 40 m of "
            "that height; otherwise the height is kept. Confirmed in game 2026-12-08."),
        toggle("No-clip (W/S, Space/Ctrl, Shift)", &S.noclip, [](bool on) { if (!on) stopNoclip(); }),
        section("Interiors"),
        lab(action("Interior here: read id", [] { interiorReadHere(); }),
            "Read only: GET_INTERIOR_FROM_ENTITY(player), IS_VALID_INTERIOR, IS_INTERIOR_READY."),
        lab(action("Interior sets: scan here", [] { interiorSetsScan(); }),
            "Finds the interior you stand in (GET_INTERIOR_LOCATION_AND_NAMEHASH) in the local list of 687 interiors "
            "with entity sets and reads every set's state (IS_INTERIOR_ENTITY_SET_ACTIVE) into the row below and the log."),
        lab(choice("Interior set", &g_intSetIndex, {"scan an interior first"}),
            "Entity sets of the scanned interior with their state. Most are known only by hash."),
        risky(lab(action("Interior set: switch on/off", [] { interiorSetToggle(); }),
                  "Switches the selected set: ACTIVATE_INTERIOR_ENTITY_SET(id, set, 0, TRUE) or "
                  "DEACTIVATE_INTERIOR_ENTITY_SET(id, set, TRUE), with the game scripts' values; the state is read back "
                  "and logged. There is no refresh native, so leave and re-enter the interior if nothing changes."),
              "Story and mission scripts switch these sets themselves (furniture, damage, mission props). A switched "
              "set can hide or show a mission object, and the game may keep it until the interior reloads.",
              "Switch the selected interior entity set? Mission props can depend on it - back up the save first."),
    }};
    // 2026-12-13: the three unnamed position slots left for TRAVEL > Saved Positions (named, unlimited, kept on disk).
    g_pages[TELEPORT_P].items.push_back(section("Saved positions"));
    g_pages[TELEPORT_P].items.push_back(link("Saved Positions (named, kept on disk)", POSITIONS_P));
    g_pages[TIME_P] = {"Time", {
        action("Hour +1", [] { addHours(1); }),
        action("Hour -1", [] { addHours(-1); }),
        action("Morning (07:00)", [] { CLOCK::SET_CLOCK_TIME(7, 0, 0, FALSE); }),
        action("Noon (12:00)", [] { CLOCK::SET_CLOCK_TIME(12, 0, 0, FALSE); }),
        action("Evening (19:00)", [] { CLOCK::SET_CLOCK_TIME(19, 0, 0, FALSE); }),
        action("Midnight (00:00)", [] { CLOCK::SET_CLOCK_TIME(0, 0, 0, FALSE); }),
        described(toggle("Freeze clock", &S.clockFrozen, [](bool on) { CLOCK::PAUSE_CLOCK(on ? TRUE : FALSE, FALSE); }),
            "Stops the game's clock. Sun, clouds and light can keep moving: the sky runs on its own."),
        toggle("Follow PC clock", &S.clockSync),
        choice("Game speed", &S.timeScale, floats(kScales, "x%.2f"), [](int i) { if (i == 0) MISC::SET_TIME_SCALE(1.0f); }),
    }};
    g_pages[WEATHER_P] = {"Weather", {
        choice("Weather", &S.weather, names(kWeatherNames, 11)),
        action("Apply", [] { setWeather(S.weather); notify(std::string("Weather: ") + kWeatherNames[S.weather]); }),
        toggle("Keep this weather", &S.holdWeather),
        action("Back to normal weather", [] { S.holdWeather = false; g_weatherOwned = false; MISC::CLEAR_WEATHER_TYPE_PERSIST(); }),
        described(choice("Weather widget", &vhgs::g_widget, {"Off", "In game", "In the menu", "Both"}),
            "A small weather card: symbol, temperature, the weather now, what it turns into and how far (%), time and "
            "wind. In game: over the game in the corner you pick below, hidden while the menu, the pause menu or a shop is "
            "open. In the menu: on Home, in the right column. Read from the game's weather state once a second (build 1.0.2.1)."
            " The game has no temperature: it is an estimate from the in-game month, hour and "
            "sky (Miami-like values). Weather state addresses: facts from VODKA's notes."),
        described(choice("Widget position", &vhgs::g_widgetPos, {"Top right", "Top left", "Bottom right", "Bottom left"}),
            "Where the weather widget sits over the game (In game or Both)."),
        described(choice("Widget units", &vhgs::g_unitPick, {"Like the game", "\xC2\xB0" "C, kph, km", "\xC2\xB0" "F, mph, miles"}),
            "Units of the weather widget, the speedometer, the trip computer, the navigation widget, the session stats and "
            "the built-in Lua mods. Like the game: the game's own setting (Vice City is in the US, so it says miles)."),
        section("Fix game weather"),
        lab(toggle("Fix game weather", &vhports::wfix::g_on, [](bool) { vhports::wfix::changed(); }),
            "The 1.0.2.1 weather is stuck: always early winter, and weather a mission sets stays for hours. On: the season "
            "follows your story (forward only), weather a mission left forced goes back to the cycle in free roam (20 s after "
            "a mission, 30 s after loading, 3 min otherwise), timed weather ends as the script asked (3 bytes of game code, put "
            "back when off) and weather holds more than a day ahead are cleared. Never during a mission, an activity or a "
            "loading screen; weather you set here is left alone. Every address is checked first. Method: ACDevkit/Kerosene "
            "0.13 Fix Game Weather (MIT), from the findings of lowbit, VI-Patch, sov87 / maxdoorman and the larp authors."),
        lab(choice("Season", &vhports::wfix::g_seasonPick, {"Follow the story", "Early winter", "Late winter", "Early spring",
                   "Late spring", "Early summer", "Late summer", "Early autumn", "Late autumn"}),
            "Follow the story moves the season to where your story is (saves start in early winter). Or pick one and keep it. "
            "Summer and autumn bring the most rain."),
        lab(toggle("Let go of stuck weather", &vhports::wfix::g_letGo),
            "Weather a mission left forced goes back to the normal cycle in free roam."),
        lab(toggle("Timed weather ends properly", &vhports::wfix::g_timedFix),
            "A 3-byte fix in SET_WEATHER_TYPE (mov r8b,1 -> mov r8b,bl at 0x03E95141), undone when off."),
        lab(action("Weather fix: show status", [] { notify("Weather fix: " + vhports::wfix::statusText()); }),
            "Season now, the story's season, whether a script holds the weather, and what the fix did."),
        choice("Rain", &g_rain, floats(kRain, "%.2f"), [](int i) { MISC::SET_RAIN(kRain[i]); }),
        choice("Wind speed", &g_wind, floats(kWind, "%.0f m/s"), [](int i) { MISC::SET_WIND_SPEED(kWind[i]); }),
        described(choice("Game weather list", &g_gameWeatherIndex, {"(read on the Explorer page)"}),
                  "Weather types the game has loaded, read from its own table (RESEARCH > Explorer > Read the game's "
                  "weather list). Names come from matching hashes; unknown ones show as 0x..."),
        described(action("Apply listed weather", [] { applyGameWeather(); }),
                  "SET_WEATHER_TYPE with the hash chosen above, like Apply. Only types in the game's list are offered."),
        described(action("Lightning flash", [] { MISC::FORCE_LIGHTNING_FLASH(); }),
            "FORCE_LIGHTNING_FLASH: the sky lights up for a moment and it thunders. By day you mostly hear it; there is no "
            "bolt. For a bolt use the row below."),
        described(action("Lightning strike (where I look)", [] { lightningStrike(); }),
            "A real bolt (_FORCE_LIGHTNING_FLASH_AT_COORDS) on the spot in the middle of your view, at least 15 m away from "
            "you; looking at the sky puts it 30 m ahead. It can blow things up and set them on fire. Riptide's bolt. "
            "Confirmed in game 2026-12-17."),
    }};
    g_pages[WORLD_P] = {"World & Traffic", {
        choice("Traffic", &S.traffic, floats(kDensity, "x%.2f")),
        choice("Pedestrians", &S.peds, floats(kDensity, "x%.2f")),
        lab(choice("Parked cars", &vhgs::g_densPick[1], {"Game's own", "x0 (none)", "x0.25", "x0.5", "x0.75", "x1.25", "x1.5"}, [](int) { vhgs::densityChanged(1); }),
            "Scales the game's parked-car density live, on top of Traffic: the game's density getter (0x04F566A0) reads a value "
            "the menu keeps at the game's own value times this factor, so missions that clear the streets still do. 'Game's "
            "own' puts the getter back. Lower values can help the frame rate in dense areas. Address: VODKA's notes. On VODKA "
            "the getter is VODKA's own (its traffic density slider), so the factor goes through the game's per-frame "
            "native instead, as Traffic does."),
        lab(choice("Scenario people", &vhgs::g_densPick[0], {"Game's own", "x0 (none)", "x0.25", "x0.5", "x0.75", "x1.25", "x1.5"}, [](int) { vhgs::densityChanged(0); }),
            "Scales the people the game places in scenes (sitting, working, chatting; getter 0x000E9F40), as Parked cars "
            "does. Pedestrians above scales walking people."),
        toggle("No random trains", &S.noTrains, [](bool on) { if (!on) VEHICLE::SET_RANDOM_TRAINS(TRUE); }),
        toggle("No random boats", &S.noBoats, [](bool on) { if (!on) VEHICLE::SET_RANDOM_BOATS(TRUE); }),
        toggle("Pedestrians flee", &S.fleePeds),
        choice("Gravity", &S.gravity, names(kGravity, 4), [](int i) { MISC::SET_GRAVITY_LEVEL(i); }),
        action("Clear the area (50 m)", [] { MISC::CLEAR_AREA(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 50.f, 0); }),
        action("Explosion ahead", [] {
            Vector3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0, 12, 0));
            FIRE::ADD_EXPLOSION(p, 0, 1.0f, TRUE, FALSE, 1.0f);  // grenade (tag 2 is the Molotov)
        }),
        described(toggle("Show the whole map (fog hidden)", &g_hideFog, [](bool on) {
                if (!on) vh::invoke<void>(0x1B95E258670B3C14ull, FALSE);
            }),
            "MAP SET_MINIMAP_HIDE_FOW 0x1B95E258670B3C14(TRUE) every 2 s: the pause map and the minimap show everything "
            "without revealing it in the save. Off gives the fog back. Native and argument: VISE 0.7 (MIT) and rage.tools."),
        risky(confirmed(described(action("Reveal the whole map", [] { labsStartMapReveal(); }),
            "Clears the map's fog of war cell by cell as the cheat table does: SET_MINIMAP_FOW_REVEAL_COORDINATE with "
            "map hash 0x36548962 on a 128 m grid, skipping cells 0x7F9AA9034D23A7FB reports as revealed. Spread over "
            "several seconds (200 cells per frame). Probably permanent in the save. Confirmed in game 2026-12-08."),
            "Reveal the whole map? This is probably permanent in the save."),
            "Map discovery is saved; places the story would reveal step by step are open from now on."),
    }};
    g_pages[MISC_P] = {"Display", {
        section("On screen"),
        toggle("Show position", &S.showCoords),
        described(toggle("Speedometer", &S.showSpeed),
            "A round gauge at the bottom while you drive: the ring fills with your speed up to the car's own top speed (the "
            "game has no known native for engine revs or the gear), the speed in the middle; two small arcs show fuel "
            "(left) and repair (right), a NOS badge nitrous (blue while it burns); cruise control right above it. "
            "Units as WORLD > Time & weather > Widget units. Hidden while the menu, the pause menu or a shop is open."),
        described(choice("Speedometer look", &vhgs::g_speedoLook, {"Gauge (in a vehicle)", "Simple line (always)"}),
            "Gauge: the round dial, only in a vehicle. Simple line: the old one-line speed, on foot too."),
        described(choice("Speedometer position", &vhgs::g_speedoPos, {"Bottom right", "Bottom centre", "Right, middle"}),
            "Where the gauge sits."),
        described(toggle("Cruise control keys", &vhgs::g_cruiseKeys),
            "With the menu closed, in a vehicle: NUM 9 holds the speed you drive at (at least 20 kph / 15 mph), NUM + and "
            "NUM - change it by 10. Braking (S or Space), leaving the car or a crash turn it off; W lets you go faster, "
            "letting go returns to the set speed. Shown inside the speedometer, never as a notification. The built-in Lua mod Cruise control "
            "stands aside while these keys are on. Method of VISE's cruise control (MIT)."),
        described(action("Cruise control on / off", [] { vhgs::cruiseToggle(); }), "The same as NUM 9."),
        described(toggle("Trip computer (NUM 3)", &vhgs::g_tripOn),
            "Inside the speedometer, in the pill under the speed while the cruise control is off: NUM 3 steps through trip "
            "distance, average speed, driving time and range; NUM 3 held for a second starts a new trip. Counted from the "
            "vehicle's speed five times a second, only while it moves. Range is an estimate (distance per fuel used since "
            "the fuel was last higher); the game has no consumption value."),
        described(choice("Navigation widget", &vhgs::g_navWidget, {"Off", "On"}),
            "A banner at the top of the screen while a waypoint is set (hidden once you arrive, back with the next waypoint): the next turn as a symbol in a glowing badge, the "
            "distance to it, the instruction and the distance left, a small arrow that points where the road takes you (in "
            "a vehicle from the car's nose) and a bar that fills as the turn comes closer; the time to the waypoint or the "
            "turn after it on the right. The route is the game's own, read from its GPS data (a fixed read path, a few "
            "times a second, at most 256 points); it is there within moments of setting the waypoint. Without a route: "
            "the direct distance. In testing. Dark glass a little denser by day, white text with a soft rim. The arrow "
            "moves every frame, worked out from the copied route; nothing without a waypoint."),
        described(choice("Story meters widget", &vhgs::g_meters, {"Off", "When a value changes", "Always"}),
            "Three bars: Jason & Lucia's relationship (0 to 100) and the criminal profile of each (Psycho, Violent, "
            "Hardened, Professional; the score runs from -100 to +10). When a value changes: shown for 6 s, the moved "
            "bar's name green (up) or red (down). The game's own story values, read once a second, nothing written; "
            "the log has each change. Natives as VISE 0.9.1 reads them (MIT); idea: the mod HUD Meters. In testing."),
        described(action("Arrange widgets on the screen", [] { arrangeStart(); }),
            "Shows the weather widget, the speedometer and the navigation widget with frames instead of the menu: drag them "
            "with the mouse wherever you like. R puts the one under the mouse back to its default place, ENTER or F4 keeps, "
            "ESC cancels. The places are kept in ViceMenu_Widgets.ini beside the menu (keep it when you update)."),
        described(choice("Weather widget size", &vhgs::g_sizePick[0], kWidgetSizes, [](int) { vhgs::sizeChanged(0); }),
            "60 to 160 % of the normal size, text and art alike. Kept in ViceMenu_Widgets.ini. Also + / - while arranging "
            "the widgets, on the one under the mouse."),
        described(choice("Speedometer size", &vhgs::g_sizePick[1], kWidgetSizes, [](int) { vhgs::sizeChanged(1); }),
            "60 to 160 % of the normal size, the cruise control and trip pill with it. Kept in ViceMenu_Widgets.ini."),
        described(choice("Navigation widget size", &vhgs::g_sizePick[2], kWidgetSizes, [](int) { vhgs::sizeChanged(2); }),
            "60 to 160 % of the normal size. Kept in ViceMenu_Widgets.ini."),
        described(choice("Story meters size", &vhgs::g_sizePick[3], kWidgetSizes, [](int) { vhgs::sizeChanged(3); }),
            "60 to 160 % of the normal size. Kept in ViceMenu_Widgets.ini."),
        described(toggle("Clean recording mode", &g_cleanMode, [](bool on) {
                logLine(on ? "ViceMenu: clean recording mode ON" : "ViceMenu: clean recording mode OFF");
            }),
            "For screenshots and videos: with the menu closed nothing VINCO draws is on screen - no widgets, no position, "
            "no Lua mod shapes or arrows, no notifications (they still go into the log). Opening the menu shows the menu "
            "as usual. The key below switches it without opening the menu. Not kept after a restart on purpose. In testing."),
        described(choice("Clean recording key", &g_cleanKey, {"Off", "Pause", "Scroll Lock", "End"}),
            "Switches Clean recording mode on and off, also with the menu closed. Off by default; the choice is kept."),
        described(toggle("Hide all widgets", &vhgs::g_widgetsHidden),
            "Takes every widget off the screen at once - weather, speedometer (and cruise control), navigation banner and "
            "story meters - for screenshots, videos or a clean screen. Their own settings stay as they are; OFF brings "
            "them all back. Route arrows are a Lua mod: switch it off in MODS > Built-in."),
        described(action("Put all widgets back", [] { vhgs::resetPlaces(); notify("Widgets: all back at their default places and sizes"); }),
            "The weather widget, the speedometer and the navigation widget back at their default places and at 100 % "
            "(corner and position choices count again)."),
        action("Log position", [] {
            Vector3 p = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
            char b[96];
            snprintf(b, sizeof(b), "Position %.2f %.2f %.2f", p.x, p.y, p.z);
            notify(b);
        }),
        section("Camera"),
        described(toggle("First-person view", &g_firstPerson, [](bool on) { _UNNAMED::_0xF800DCFF50A3EC2B(on ? TRUE : FALSE); }),
            "0xF800DCFF50A3EC2B(TRUE) once when switched ON, (FALSE) when OFF, as the cheat table does. Confirmed in game."),
        described(toggle("Freecam", &g_freecam, [](bool on) {
                if (on) freecamStart();
                else if (g_ghost) ghostSet(false);
                else freecamStop("off");
            }),
            "A script camera you fly (CREATE_CAMERA DEFAULT_SCRIPTED_CAMERA, then _FLY_CAMERA; RENDER_SCRIPT_CAMS). With the "
            "menu closed: W/A/S/D, Space or E up, Ctrl or Q down, Shift x4, Alt x0.25, Z/X zoom; the mouse turns it. Your "
            "character stays frozen where it was. If the camera does not render within 0.4 s, it flies with your "
            "character instead (no-clip) and puts it back on exit. Cookie Trainer's freecam. Confirmed in game 2026-12-19 (VODKA)."),
        described(toggle("Ghost observer", &g_ghost, [](bool on) { ghostSet(on); }),
            "Freeze, invisible, everyone and the police ignore you, freecam on - one switch. OFF gives each row back the "
            "state it had before. Cookie Trainer's Ghost Observer. Confirmed in game 2026-12-19 (VODKA)."),
        described(choice("Field of view (game camera)", &vhgs::g_fovPick, {"Normal", "+10%", "+20%", "+30%", "+40%", "+60%"},
                   [](int i) { vhgs::fovPicked(i); }),
            "Widens the game's own camera lens, on foot and in vehicles, eased in and out. One instruction of the game "
            "(the camera's view-angle store at 0x053AFAC5) jumps to a small stub of the menu that widens only the final "
            "frame. Method as in VI-FirstPerson (erfet, MIT) and gta6-fov-wheel (MIT), our own code. Cutscenes are widened "
            "as well. Normal lets the values pass unchanged. It switches the script-camera row below off. Confirmed in game "
            "2026-12-20."),
        lab(choice("Wide field of view", &g_wideFov, {"Off", "+10%", "+25%", "+40%", "+60%"}, [](int i) { if (!i) fovRelease(); }),
            "The game has no native for the gameplay camera's FOV, so a script camera takes its place every frame: where "
            "the gameplay camera is, turned the same way, with a wider lens (the view's width x1.1 to x1.6). It steps "
            "aside while the freecam runs. Cutscenes may take the camera back: switch it OFF and ON again then."),
        action("Stop camera shake", [] { CAM::STOP_GAMEPLAY_CAM_SHAKING(TRUE); }),
        section("Screen filters"),
        described(choice("Vision filter", &g_visionMode, {"Off", "Tactical night vision", "Night vision grade", "Full bright (+2 EV)"},
                   [](int i) { moreSetVision(i); }),
            "GRAPHICS 0xDF6B189FEBC2F881(timecycle hash) + SET_TIMECYCLE_MODIFIER_STRENGTH(1.0), the table's vision "
            "modes 1-3; Off clears the timecycle modifier. Confirmed in game 2026-12-20."),
        lab(toggle("Night vision", &g_labs.nightVision, [](bool on) { labsSetNightVision(on); }),
            "The game's night vision (0x2F40D851A5AE175E: its handler starts the screen effect 0xBA6F5E18, as VISE's notes "
            "say too). Tested 2026-12-20: the game reports it off at once (GET_USINGNIGHTVISION = 0), so this build's "
            "story data seem to lack the effect. For the look, use Vision filter > Tactical night vision above "
            "(confirmed in game). OFF stops it and clears the screen filter."),
        action("Clear screen effects", [] { GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(); }),
        lab(toggle("Vignette and screen effects off", &g_noScreenEffects, [](bool on) { g_noFxLastIndex = -2; if (on) tickNoScreenEffects(); }),
            "Every 0.5 s clears the timecycle modifier the game's scripts set (darker or tinted screen, CLEAR_TIMECYCLE_"
            "MODIFIER) and stops the animated screen effects (ANIMPOSTFX_STOP_ALL: blur, flashes, the wasted and "
            "drunk looks). Waits while Vision or Night vision is on. The weather's own dark screen "
            "edges are no modifier: VODKA's F10 menu has Vignette and Dark screen edges for those. The log says "
            "which modifier was cleared."),
    }};

    g_pages[VEHICLE_HANGAR_P] = {"Vehicle Hangar", {action("Open the vehicle model catalogue", [] {})}};
    g_pages[NPC_LIBRARY_P] = {"NPC Library", {action("Open the NPC model catalogue", [] {})}};
    g_pages[ANIMAL_LIBRARY_P] = {"Animal Library", {action("Open the animal model catalogue", [] {})}};
    g_pages[CANDIDATES_P] = {"Discovery Candidates", {action("Review discovered models before library import", [] {})}};
    g_pages[PROP_LIBRARY_P] = {"Prop Library", {action("Open the prop model catalogue", [] {})}};
    g_pages[WEAPON_LIBRARY_P] = {"Weapon Library", {action("Select a weapon to inspect or equip if already owned", [] {})}};
    g_pages[CLOTHING_LIBRARY_P] = {"Clothing Library", {action("Select a clothing item to inspect it", [] {})}};
    g_pages[LOGGER_P] = {"Discovery Logger", {
        toggle("Background Discovery Logger", &g_loggerToggle, [](bool on) {
            if (!g_loggerReady) {
                g_loggerToggle = false;
                return notify("Discovery Logger is unavailable; see the ViceHook log (ViceLogs)");
            }
            g_catalogLogger->SetEnabled(on);
            g_nextDiscoveryScan = 0;
            notify(on ? "Discovery Logger ON" : "Discovery Logger OFF - data flushed; scanner idle");
        }),
        choice("Scan interval", &g_scanIntervalIndex, names(kScanIntervalNames, 5), [](int) {
            g_nextDiscoveryScan = 0;
        }),
        action("Scan now (requires logger ON)", [] {
            if (!g_loggerReady || !g_catalogLogger || !g_loggerToggle || !g_catalogLogger->IsEnabled())
                return notify("Turn the Discovery Logger ON before a manual scan");
            scanDiscovery(true);
            refreshCatalogPages();
            notify("Manual discovery scan complete - see diagnostics below");
        }),
        link("Review discovery candidates", CANDIDATES_P),
        toggle("Raw native diagnostics", &g_rawDiagnostics),
        action("Run nearby-native layout probe", [] { runLayoutProbe(); }),
        choice("Nearby buffer layout", &g_layoutIndex, {"H2/S2 (0.3.4)", "H1/S2 (GTA V)"}, [](int) {
            g_nextDiscoveryScan = 0;
            notify(std::string("Nearby buffer layout: ") + vhdiscovery::layoutByIndex(g_layoutIndex).name);
        }),
        toggle("Separate animals (IS_PED_HUMAN)", &g_separateAnimals),
        toggle("Read model traits (sex, seats)", &g_readTraits),
        choice("Max. plausible distance", &g_maxDistanceIndex, names(kMaxDistanceNames, 4)),
        choice("Repeated after", &g_repeatedIndex, names(kRepeatedNames, 4), [](int) { applyCandidateThresholds(); }),
        choice("Validated after", &g_validatedIndex, names(kValidatedNames, 4), [](int) { applyCandidateThresholds(); }),
        choice("Validated needs", &g_distinctIndex, names(kDistinctNames, 3), [](int) { applyCandidateThresholds(); }),
        lab(toggle("Prop sweep (find props without aiming)", &g_propSweep),
            "Every scan casts 24 line probes around you (up to 40 m, the fan turns a little each scan) and records every "
            "object they hit, so props are found while you walk or drive, not only when you aim at them. Same probe as "
            "Impact effect (confirmed in game). The scan line in the Discovery log counts rays, hits and props. "
            "Not yet tested in game."),
        unavailable("Full object-pool scan unavailable: no verified object iterator (the sweep above covers what the rays hit)"),
        action("Refresh model libraries", [] { refreshCatalogPages(); notify("Model libraries refreshed"); }),
        action("Reload model-name dictionary", [] {
            if (!g_catalogLogger || !g_catalogLogger->ReloadNameMap()) return notify("Model-name dictionary could not be loaded");
            refreshCatalogPages();
            const int named = refreshCandidateNames();
            notify("Model-name dictionary reloaded; old records upgraded, " + std::to_string(named) + " candidates named");
        }),
        action("Reload thumbnail index", [] { notify(loadThumbIndex()); }),
        action("Flush catalogue to disk", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            g_catalogLogger->RequestFlush(); notify("Catalogue flush requested");
        }),
        action("Show discovery statistics", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            char b[160];
            snprintf(b, sizeof(b), "Models %llu | Vehicles %llu | NPCs %llu | Props %llu",
                     static_cast<unsigned long long>(g_catalogLogger->Count()),
                     static_cast<unsigned long long>(g_catalogLogger->Count("vehicle")),
                     static_cast<unsigned long long>(g_catalogLogger->Count("ped")),
                     static_cast<unsigned long long>(g_catalogLogger->Count("object")));
            notify(b);
        }),
        action("Show catalogue folder", [] {
            if (!g_catalogLogger) return notify("Logger unavailable");
            const auto path = g_catalogLogger->Directory().wstring();
            if (path.empty()) return notify("Logger path not ready");
            const int needed = WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, nullptr, 0, nullptr, nullptr);
            if (needed <= 1) return notify("Could not convert catalogue folder path");
            std::string utf8(static_cast<size_t>(needed), '\0');
            WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, utf8.data(), needed, nullptr, nullptr);
            utf8.pop_back();
            notify(("Catalogue folder: " + utf8).c_str());
        }),
        described(action("Prop Library: add the dictionary's props", [] { importDictionaryProps(); }),
            "The scan reads only the ped and vehicle lists, so props never turn up as candidates. This adds the named props "
            "of the model-name dictionary (ViceHook_ModelNames.tsv, 64-bit spawn keys) to the Prop Library. Existing "
            "entries stay unchanged; nothing is spawned."),
    }};
    for (Item& item : g_pages[LOGGER_P].items) {
        if (item.label == "Raw native diagnostics")
            item.description = "Shows the first raw buffer cells of each nearby native call and writes them to ViceLogs/ViceHook_Discovery_<date>_<time>.log (rate limited).";
        else if (item.label == "Run nearby-native layout probe")
            item.description = "Calls each nearby native 3x (zero / canary / canary header) in a guard-page buffer and validates both layouts. Diagnostic only.";
        else if (item.label == "Nearby buffer layout")
            item.description = "Switch ONLY after the probe showed valid entities for the other layout. Nothing is switched automatically.";
        else if (item.label == "Separate animals (IS_PED_HUMAN)")
            item.description = "Non-human peds go to the Animal category. IS_PED_HUMAN is only corroborated: check the counts below.";
        else if (item.label == "Read model traits (sex, seats)")
            item.description = "Once per model and session the scan reads traits from the live entity: IS_PED_MALE for peds, "
                                "GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS + 1 for vehicles (both only corroborated). Model-hash natives "
                                "such as IS_THIS_MODEL_A_BOAT are not called: their argument width is unverified on this build.";
        else if (item.label == "Reload thumbnail index")
            item.description = "Reads ViceHook_Thumbs.tsv (entity_type, model_id_kind, model_hash, page, tile) beside the catalog. "
                               "Pages are thumbs/<type>_<page>.png, 1024 px, 4 x 7 tiles of 240 x 135. Without an entry the "
                               "preview slot stays empty; at most 3 pages stay decoded.";
        else if (item.label == "Max. plausible distance")
            item.description = "Nearby results farther from the player than this are rejected as implausible (wrong layout guard).";
        else if (item.label == "Repeated after" || item.label == "Validated after" || item.label == "Validated needs")
            item.description = "Candidate thresholds: distinct scan passes (and individuals) a model needs before it counts as stable.";
    }
    g_pages[CASH_P] = {"Cash & Banking", {
        choice("Cash amount", &g_cashAmountIndex, names(kCashAmountNames, 5)),
        risky(confirmed(action("Add cash to wallet (game inventory)", [] {
            notify(walletAddCash(kCashAmounts[std::clamp(g_cashAmountIndex, 0, 4)]));
        }), "Add the selected cash amount to your wallet? This changes the save."),
            "The money stays in the save; prices, rewards and story balance are not adjusted for it."),
        described(action("Read cash, bank and stash", [] { notify(allBalancesText()); }),
                  "Calls the game's own read-only getters for cash, bank, stash and total (no arguments; each one's code "
                  "bytes are checked first, and that it reads the local player). Nothing is changed."),
        described(action("Read wallet balance", [] { notify(walletBalanceText()); }),
                  "Reads the cash balance with the game's own balance function (RVA 0x00B1EF00, from gta6master; its "
                  "prologue bytes are checked first). Read only."),
        action("Set ped money field (max $65,535, not the wallet)", [] {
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
        section("Bank account"),
        described(choice("Bank amount", &g_bankAmountIndex, names(kBankAmountNames, 12), [](int i) { if (i == 11) askBankAmount(); }),
            "What the row below pays in. \"My own amount\" asks for a number; the account holds $2,000,000 at most."),
        risky(confirmed(described(action("Deposit to bank", [] { bankDepositConfirmed(bankAmount()); }),
            "Pays the amount into the bank account (BuckMe) as a real transaction of the game, so it can be spent, withdrawn "
            "and transferred. The wallet is not charged. Only what still fits into the account is paid in; its limit grows "
            "with the story. Before the first deposit of a session your saves are copied (saves.before-vinco-bank-...). "
            "The balance is read back for up to 5 s and the result shown. Save the game to keep it. "
            "Confirmed in game 2026-12-17."),
            "Deposit the chosen bank amount into the account? This changes the save and cannot be undone from the menu.", true),
            "Bank money stays in the save for good. The menu has no function that takes it out again."),
    }};
    g_pages[SETTINGS_P] = {"Settings", {
        section("Panel"),
        described(choice("Panel colours", &vhtheme::mode(), {"Dark", "Light", "High contrast"}, [](int) { saveTheme(); }),
                  "Colour mode of this panel. Saved at once (ViceMenu_Theme.ini beside the menu) and used at every start."),
        described(choice("Panel style", &g_panelStyle, {"Full screen", "Mini bar (left)"}, [](int) { applyPanelStyle(); }),
                  "Switches at once. Full screen: this menu. Mini bar: a small bar at the left edge with the most used "
                  "functions in six tabs, the rest of the screen stays free. Back: FULL SCREEN on the bar or NUM *; MINI "
                  "BAR at the top of this menu does the same as this row. F4 opens the design you used last."),
        described(toggle("Game pad drives the menu", &g_padMenu),
                  "OFF by default (the menu is made for mouse and keyboard). ON: RB + d-pad left opens and closes the "
                  "menu; d-pad up and down pick a row, left and right change a value, A runs, B goes back, LB and RB "
                  "switch the page, Y pins the row to Home. While the menu is open the d-pad, A, B, X, Y and the "
                  "shoulders do not reach the game. Works with Xbox pads and with the pads the layer reads through SDL "
                  "(VODKA). In testing."),
        described(toggle("Mini bar: keep playing while it is open", &g_miniPlay, [](bool) { applyPanelStyle(); }),
                  "ON (normal): you walk, drive and look around while the bar is open, and use it with the menu keys: NUM 8/2 "
                  "row, 4/6 value, 5 run, 7/9 tab, 0 close; there is no mouse pointer. The numpad does not reach the game "
                  "meanwhile. OFF: the mouse works on the bar and the game waits for your input, as in the full menu. Works "
                  "at once, also while the bar is open, and is saved."),
        section("Saved settings"),
        described(toggle("Keep Labs and spawning unlocked", &g_unlockPersist, [](bool on) { setUnlockPersist(on); }),
                  "Stays ON across game restarts until you switch it OFF here (ViceMenu_Unlock.ini beside the menu), "
                  "independent of saved settings: at every start Labs > Experimental features and library spawning are "
                  "switched on. Switching it OFF only forgets that; Labs and spawning stay as they are for this session."),
        described(action("Save current settings", [] { saveSettings(); }),
                  "Writes every switch and choice of the topic pages to ViceMenu_Settings.ini beside the menu. At every "
                  "start they are put back once the player is in the world (a few seconds after loading), or at once with "
                  "'Load saved settings now'. Not saved: "
                  "teleport, cash, story, explorer and signal pages, and rows that can change the save (red warning). "
                  "[Lab] rows come back only while Labs is on. Confirmed in game 2026-12-12 (log: the settings were written on 4 days)."),
        described(action("Load saved settings now", [] { loadSettingsNow(); }),
                  "Puts the saved switches and choices back at once, without a restart: after 'Reset all values', after "
                  "trying things out, or when the file was copied over while the game runs. Confirmed in game 2026-12-12 (log: "
                  "the saved values were put back on 9 days up to 2026-12-20)."),
        described(action("Forget saved settings", [] { forgetSettings(); }),
                  "Stops the restore at start: ViceMenu_Settings.ini is renamed to ViceMenu_Settings.ini.old (kept)."),
        described(choice("Settings profile", &g_profile, {"Profile 1", "Profile 2", "Profile 3"}),
                  "Three more sets of switches and choices besides the saved settings, e.g. one for driving, one for "
                  "chaos, one for screenshots. Pick one here, then SAVE or LOAD on the row below. Each is a file beside "
                  "the menu (ViceMenu_Profile_1.ini to _3.ini) that you can copy to another PC or give to a friend."),
        described(action("Save to the profile", [] { saveProfile(); }),
                  "Writes every switch and choice (the same rows as Save current settings) into the profile picked above. "
                  "The saved settings at start are not changed."),
        described(action("Load the profile", [] { loadProfile(); }),
                  "Puts the profile's switches and choices back at once. Rows that can change the save are never in a "
                  "profile; [Lab] rows come back only while Labs is on."),
        described(action("Undo the last settings change", [] { undoSettings(); }),
                  "Before Load saved settings now, a profile, an import or a reset, the menu keeps a snapshot of every switch "
                  "and choice (ViceMenu_Backups, the newest 10). This puts the newest one back; press again to go one "
                  "further back. SETTINGS > About > Diagnostic centre lists them all."),
        described(toggle("Check for updates at start", &vhupdate::g_atStart),
                  "OFF by default. ON: 30 s after you are in the game, the menu asks GitHub's public release list of VINCO "
                  "once (api.github.com) and says when a newer version is out. It sends nothing about you or your PC - a "
                  "plain request with a generic name - and it never downloads or installs anything: you update by hand."),
        described(toggle("Beta channel (pre-releases)", &vhupdate::g_beta),
                  "OFF by default. ON: the update check also tells you about pre-releases for testers (see BETA.md on "
                  "GitHub). Pre-releases are not finished; keep a backup of your mods folder."),
        described(action("Check for updates now", [] { vhupdate::ask(false); }),
                  "Asks GitHub's public release list once now (the same request as at start, also with the switch off) and "
                  "says whether a newer VINCO is out. Nothing is downloaded."),
        described(action("Import settings (ViceMenu_Import.ini)", [] { importSettings(); }),
                  "Reads ViceMenu_Import.ini beside the menu - a settings or profile file from another PC, a friend or a "
                  "guide, renamed to that name - and puts its values back at once. Rows it names that do not exist in "
                  "this version are skipped and counted. Nothing else is read."),
        described(action("Performance: the last minute", [] {
            const std::string& t = vhperf::g_last;
            notify(t.substr(0, t.find('\n')));
        }), "What the menu cost the game in the last full minute: menu ticks a second, how long the game ran between "
            "two ticks (its frame) and how often it stood over 100 ms, and what the menu took per tick. The log has a "
            "line every minute, the parts that cost most, and a line for each stall with what the menu did just before."),
        confirmed(described(action("Reset the session stats", [] { vhstats::resetAll(); }),
            "Sets the all-time totals of the Session stats card on Home back to zero (ViceMenu_Stats.ini beside the menu). "
            "Keep that file when you update: without it the totals start again."), "Reset the all-time session stats?"),
        confirmed(described(action("Reset all values", [] { resetAllValues(); }),
                            "Puts every switch and choice back to its value at game start and undoes what it changed (same "
                            "as switching each one off). Labs goes OFF unless 'Keep Labs and spawning unlocked' is ON. "
                            "Saved settings are not touched."),
                  "Reset every switch and choice to its start value?", true),
        section("Game"),
        described(toggle("Warn when the game saves with mods on", &g_saveWarn),
                  "ON (normal): when the game starts saving (its own save-in-progress native, polled twice a second) "
                  "while Lua mods are on, a notice names up to three of them - a save made with mods may need them to "
                  "load as it was. Each save is logged either way. Idea: ViceHook 0.24 and VISE 0.9.1 (MIT). "
                  "Confirmed in game 2026-12-20 (log: 9 game saves seen while Lua mods ran)."),
        confirmed(described(action("Quit game", [] { quitGame(); }),
                  "Closes the game to the desktop: the game window is asked to close, and if the game still runs 10 s "
                  "later it is ended. Never while the game is saving. Unsaved progress is lost - save first. Idea: "
                  "VISE 0.9.1 and Vice Patch."),
                  "Quit the game now? Unsaved progress is lost.", true),
        section("Spawning"),
        toggle("Enable experimental library spawning", &g_allowLibrarySpawn),
        described(action("Spawn a copy of my vehicle", [] { spawnCopyOfMyVehicle(); }),
                  "Same experimental spawn path as the libraries (needs the switch above), with the model of the vehicle "
                  "you sit in, 6 m ahead. The new entity is remembered for the delete row below."),
        described(action("Spawn the last one again", [] { spawnLastAgain(); }),
                  "Spawns the last vehicle, person, animal or prop you spawned from a catalogue once more, the same way "
                  "(with Spawn and get in you are seated again). Needs the experimental spawning switch above. In testing."),
        described(action("List my spawned entities", [] { notify(mySpawnsText()); }),
                  "Entities this menu spawned in this session, and whether they still exist."),
        confirmed(lab(action("Delete my spawned entities", [] { deleteMySpawns(); }),
            "DELETE_ENTITY (1 cell) with a pointer to each remembered entity, the convention of earlier GTA titles - "
            "not confirmed for VI; DOES_ENTITY_EXIST is read back and logged. Only entities this menu spawned."),
            "Delete every entity this menu spawned in this session?", true),
        section("Libraries"),
        action("Reload model-name dictionary", [] {
            if (!g_catalogLogger || !g_catalogLogger->ReloadNameMap()) return notify("Model-name dictionary could not be loaded");
            refreshCatalogPages();
            const int named = refreshCandidateNames();
            notify("Model-name dictionary reloaded; " + std::to_string(named) + " candidates named");
        }),
        action("Refresh all libraries", [] { refreshCatalogPages(); notify("Libraries refreshed"); }),
        action("Reset library search", [] { g_librarySearchText.clear(); g_weaponSearchText.clear(); g_clothSearchText.clear(); g_searchActive = false; g_libraryScroll = 0; g_weaponScroll = 0; notify("Search cleared"); }),
    }};
    buildLabsPage();
    buildSignalsPage();
    buildStoryPage();
    buildWorkshopPages();
    buildPeoplePages();
    appendChangelogRows(g_pages[SETTINGS_P].items);
    buildCreditsPage();
    buildThanksPage();
    buildUpstreamPages();
    myVehiclesLoad();
    g_pages[EXPLORER_P] = {"Explorer", {
        described(action("Read the game's weather list", [] { notify(readGameWeatherList()); }),
                  "Copies the game's loaded weather table (count at RVA 0x0AB45E80, table at 0x0AB45EB8, 0x38 bytes per "
                  "entry; from gta6master) with VirtualQuery + ReadProcessMemory, nothing is called. Each hash is "
                  "matched against known names and ViceHook_NameGuesses.txt; all lines go to the ViceHook log (ViceLogs), and the list "
                  "fills WORLD > Time & weather > Game weather list. Unknown hashes (e.g. snow, if the game has it) show as 0x... "
                  "Runs by itself once per game start, 10 s after you are in the world; this row reads it again."),
        described(action("Read entity pools", [] { notify(readEntityPools()); }),
                  "Read only: live slots of the ped, vehicle and object pools (globals from KillianG/gta6-mod-sdk; the "
                  "game's own load sites are checked to point at them). Use it before/after a spawn."),
        described(action("Read weather & world state", [] { notify(readWeatherProbe()); }),
                  "Read only: current/next weather (named via the name list), snow, rain and wind level, game date, "
                  "clock speed and four unnamed getters next to the weather code. Line goes to the ViceHook log (ViceLogs)."),
        described(action("Reload ViceHook_NameGuesses.txt", [] { notify(loadNameGuesses()); }),
                  "One name per line beside ViceMenu.asi (e.g. snow, xmas, blizzard). Every name is hashed (joaat) and "
                  "matched against the lists read here, so a guess is only shown when its hash really is in the game."),
        described(unavailable("Trace what the game calls: System > Signals"),
                  "The Signal Recorder traces the game's own calls to a native (prefix, name or 0x<id>) with arguments "
                  "and results. That is how argument values are found before a feature is built."),
    }};
    buildRedesignPages();  // the new tabs (menu/redesign_view.inc): rows that point at the pages above
    g_cursor.assign(g_pages.size(), 0);
}

// ---------------------------------------------------------------------------
// Discovery logger bridge (natives are called only from this script fiber)
// ---------------------------------------------------------------------------
std::filesystem::path moduleDirectory() {
    wchar_t path[MAX_PATH]{};
    if (!g_module) return {};
    const DWORD length = GetModuleFileNameW(g_module, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    path[length] = L'\0';
    return std::filesystem::path(path).parent_path();
}

// ---------------------------------------------------------------------------
// Saved settings, persistent unlock and reset (Settings page). Values are keyed by page title + row label, so a
// renamed row simply loses its saved value; nothing is guessed.
// ---------------------------------------------------------------------------
struct SavedValue { int kind; int value; };  // kind 0 toggle, 1 choice
std::map<std::string, SavedValue> g_startValues;  // every switch/choice right after build(): the reset target
std::map<std::string, SavedValue> g_pendingRestore;
bool g_restorePending = false;
ULONGLONG g_restoreAt = 0;

std::string settingKey(const Page& page, const Item& item) { return page.title + '\x1f' + item.label; }

bool savablePage(size_t index) {
    return index != TELEPORT_P && index != CASH_P && index != STORY_P && index != EXPLORER_P && index != SIGNALS_P &&
           index != CANDIDATES_P && index != LOGGER_P && index != VEHICLE_WORKSHOP_P && index != WEAPON_WORKSHOP_P &&
           index != WEAPON_CUSTOM_P && index != ITEMS_P &&
           index != PEOPLE_P && index != SQUAD_P && index != CREDITS_P && index != THANKS_P &&
           index != TEST_P &&  // the test list keeps its results in ViceMenu_TestResults.ini
           index != LUA_P;  // a mod keeps its own values (vh.store); its page is built at run time
}
// Rows that are never saved or restored: the unlock switch itself, the Labs master (the unlock switch owns it) and
// rows that can change the rest of the game.
bool savableItem(const Item& item) {
    if (!item.risk.empty() || (item.disabled && !item.lab)) return false;
    if (item.flag == &g_unlockPersist || item.flag == &g_labsEnabled) return false;
    if (item.flag == &g_freecam || item.flag == &g_ghost) return false;
    if (item.flag == &g_cleanMode) return false;  // clean recording mode: never hidden at start
    if (item.value == &g_bankAmountIndex) return false;  // an amount of money is chosen afresh every session  // live camera states, never at start
    if (item.value == &g_myVehIndex) return false;  // options come from ViceMenu_MyVehicles.tsv
    if (item.value == &g_savedPersonIndex) return false;  // options come from ViceMenu_People.txt
    if (item.value == &g_garageCarIndex || item.value == &g_garageIndex) return false;  // options come from the loaded save
    if (item.flag == &g_freezeTimers) return false;  // never frozen again by a restore at start
    if (item.page < 0 && item.value && item.onChoice == nullptr && item.label.rfind("Position to forget", 0) == 0) return false;
    return item.flag || item.value;
}

void captureStartValues() {
    g_startValues.clear();
    for (const Page& page : g_pages)
        for (const Item& item : page.items) {
            if (item.flag) g_startValues[settingKey(page, item)] = {0, *item.flag ? 1 : 0};
            else if (item.value) g_startValues[settingKey(page, item)] = {1, *item.value};
        }
}

// Sets one row to a value the way a click would: only when it differs, then its callback.
bool applyValue(Item& item, int value) {
    if (item.flag) {
        const bool on = value != 0;
        if (*item.flag == on) return false;
        *item.flag = on;
        if (item.onToggle) item.onToggle(on);
        return true;
    }
    if (item.value && !item.options.empty()) {
        const int v = std::clamp(value, 0, static_cast<int>(item.options.size()) - 1);
        if (*item.value == v) return false;
        *item.value = v;
        if (item.onChoice) item.onChoice(v);
        return true;
    }
    return false;
}

std::filesystem::path menuFile(const wchar_t* name) {
    const auto dir = moduleDirectory();
    return dir.empty() ? std::filesystem::path{} : dir / name;
}

void writeUnlockFile(bool on) {
    const auto path = menuFile(L"ViceMenu_Unlock.ini");
    if (path.empty()) return;
    std::error_code ec;
    if (!on) { std::filesystem::remove(path, ec); return; }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << "# ViceMenu: Labs and library spawning are switched on at every start until SETTINGS > Labs > 'Keep Labs and "
           "spawning unlocked' is switched OFF.\nunlock=1\n";
}

void applyUnlock() {
    if (!g_labsEnabled) { g_labsEnabled = true; setLabsEnabled(true); }
    g_allowLibrarySpawn = true;
}

void setUnlockPersist(bool on) {
    writeUnlockFile(on);
    if (on) applyUnlock();
    notify(on ? "Labs and spawning unlocked - also after a restart, until this switch is OFF"
              : "Unlock no longer kept: Labs and spawning stay as they are until the game restarts");
}

void loadUnlockAtStart() {
    const auto path = menuFile(L"ViceMenu_Unlock.ini");
    std::ifstream in(path, std::ios::binary);
    std::string line;
    while (in && std::getline(in, line))
        if (line.rfind("unlock=1", 0) == 0) {
            g_unlockPersist = true;
            applyUnlock();
            logLine("ViceMenu: ViceMenu_Unlock.ini - Labs and library spawning unlocked at start");
            return;
        }
}

// 0.8.3: the settings file, a profile or an import - the same format (kind<TAB>page<TAB>row<TAB>value).
void saveSettingsTo(const std::filesystem::path& path, bool own);
bool g_quietSave = false;  // a snapshot (0.9.0 rollback): no notification
void saveSettings() { saveSettingsTo(menuFile(L"ViceMenu_Settings.ini"), true); }
void saveSettingsTo(const std::filesystem::path& path, bool own) {
    const std::string fileName = path.filename().u8string();
    if (path.empty()) return notify("Settings: menu folder not found");
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return notify("Settings: " + fileName + " could not be written");
    out << "# ViceMenu saved settings: kind<TAB>page<TAB>row<TAB>value (toggle 0/1, choice index). Put back at start.\n";
    size_t n = 0;
    for (size_t pi = 0; pi < g_pages.size(); ++pi) {
        if (!savablePage(pi)) continue;
        for (const Item& item : g_pages[pi].items) {
            if (!savableItem(item)) continue;
            if (item.label.find('\t') != std::string::npos || item.label.find('\n') != std::string::npos) continue;
            out << (item.flag ? "toggle" : "choice") << '\t' << g_pages[pi].title << '\t' << item.label << '\t'
                << (item.flag ? (*item.flag ? 1 : 0) : *item.value) << '\n';
            ++n;
        }
    }
    out.close();
    if (own) noteOwnSettingsWrite();
    if (!own && g_quietSave) return;
    if (!own) return notify(out ? fileName + ": " + std::to_string(n) + " switches and choices saved" : "Settings: writing " + fileName + " failed");
    notify(out ? "Settings saved: " + std::to_string(n) + " switches and choices (put back at every start, or with Load saved settings now)"
               : std::string("Settings: writing ViceMenu_Settings.ini failed"));
}

void forgetSettings() {
    const auto path = menuFile(L"ViceMenu_Settings.ini");
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return notify("No saved settings");
    auto old = path;
    old += L".old";
    std::filesystem::rename(path, old, ec);
    g_restorePending = false;
    notify(ec ? "Settings: could not rename ViceMenu_Settings.ini" : "Saved settings forgotten (kept as ViceMenu_Settings.ini.old)");
}

void readSettingsFile(const std::filesystem::path& path);
void loadSettingsAtStart() { readSettingsFile(menuFile(L"ViceMenu_Settings.ini")); }
void readSettingsFile(const std::filesystem::path& path) {
    g_pendingRestore.clear();
    std::ifstream in(path, std::ios::binary);
    std::string line;
    while (in && std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> f;
        size_t start = 0;
        for (size_t tab; (tab = line.find('\t', start)) != std::string::npos; start = tab + 1) f.push_back(line.substr(start, tab - start));
        f.push_back(line.substr(start));
        if (f.size() != 4 || (f[0] != "toggle" && f[0] != "choice")) continue;
        char* end = nullptr;
        const long v = strtol(f[3].c_str(), &end, 10);
        if (end == f[3].c_str() || *end) continue;
        // Rows renamed since an older save keep their saved value (round 20/21: clearer name; 2026-12-13: back to UK
        // spelling, so the US names of rounds 20-27 map to the UK ones).
        static const std::pair<const char*, const char*> kRenamedRows[] = {
            {"Infinite fuel  [Lab]", "Keep the tank full (refill)"},
            {"Infinite fuel (tank never drops)  [Lab]", "Infinite fuel (tank never drops)"},  // left Labs 2026-12-20
            {"Field of view (game camera)  [Lab]", "Field of view (game camera)"},
            {"Vision filter  [Lab]", "Vision filter"},
            {"Freeze world AI  [Lab]", "Freeze world AI"},
            {"Freeze world AI radius  [Lab]", "Freeze world AI radius"},
            {"Keep the tank full (refill)  [Lab]", "Keep the tank full (refill)"},  // left Labs 2026-12-16
            {"Nitrous capacity  [Lab]", "Nitrous capacity"},
            {"Infinite nitro (needs a nitro kit)  [Lab]", "Infinite nitro (needs a nitro kit)"},
            {"Stomp on landing  [Lab]", "Stomp on landing"},
            {"Allow six stars  [Lab]", "Allow six stars"},
            {"Infinite body armor  [Lab]", "Infinite body armour"},
            {"Infinite body armour  [Lab]", "Infinite body armour"},  // left Labs 2026-12-17
            {"Run indoors (apartments)  [Lab]", "Run indoors (apartments)"},
            {"Body fat  [Lab]", "Body fat"},
            {"Body muscle  [Lab]", "Body muscle"},
            {"Shape: Chest  [Lab]", "Shape: Chest"},
            {"Shape: Belly and waist  [Lab]", "Shape: Belly and waist"},
            {"Shape: Hips and butt  [Lab]", "Shape: Hips and butt"},
            {"Shape: Legs  [Lab]", "Shape: Legs"},
            {"Shape: Arms and shoulders  [Lab]", "Shape: Arms and shoulders"},
            {"Shape: Back and neck  [Lab]", "Shape: Back and neck"},
            {"Auto-drive style  [Lab]", "Auto-drive style"},
            {"Auto-drive speed  [Lab]", "Auto-drive speed"},
            {"Interior color  [Lab]", "Interior colour  [Lab]"},
            {"Panel colors", "Panel colours"},
        };
        for (const auto& [oldLabel, newLabel] : kRenamedRows)
            if (f[2] == oldLabel) f[2] = newLabel;
        g_pendingRestore[f[1] + '\x1f' + f[2]] = {f[0] == "toggle" ? 0 : 1, static_cast<int>(v)};
    }
    g_restorePending = !g_pendingRestore.empty();
}

// Called every tick: once the player has been in the world for 5 s, the saved values are put back (on this fiber).
void tickRestoreSettings() {
    if (!g_restorePending) return;
    if (!me().valid()) { g_restoreAt = 0; return; }
    const ULONGLONG now = GetTickCount64();
    if (!g_restoreAt) { g_restoreAt = now + 5000; return; }
    if (now < g_restoreAt) return;
    g_restorePending = false;
    size_t applied = 0, kept = 0, skipped = 0;
    for (size_t pi = 0; pi < g_pages.size(); ++pi) {
        if (!savablePage(pi)) continue;
        for (Item& item : g_pages[pi].items) {
            const auto it = g_pendingRestore.find(settingKey(g_pages[pi], item));
            if (it == g_pendingRestore.end()) continue;
            if (!savableItem(item) || (item.lab && !g_labsEnabled) || it->second.kind != (item.flag ? 0 : 1)) { ++skipped; continue; }
            (applyValue(item, it->second.value) ? applied : kept)++;
        }
    }
    g_pendingRestore.clear();
    char b[160];
    snprintf(b, sizeof(b), "Saved settings put back: %zu changed, %zu already so, %zu skipped", applied, kept, skipped);
    notify(b);  // notify() also writes the line to the log
}

// The same restore as at start, right now (round 31).
// Rollback (0.9.0, ROADMAP.md P2): a snapshot of every switch and choice before the menu changes many at once.
std::filesystem::path backupDir() { return menuFile(L"ViceMenu_Backups"); }
void snapshotSettings(const char* reason) {
    std::error_code ec;
    const auto dir = backupDir();
    if (dir.empty()) return;
    std::filesystem::create_directories(dir, ec);
    SYSTEMTIME t;
    GetLocalTime(&t);
    char name[96];
    snprintf(name, sizeof(name), "Settings_%04u%02u%02u-%02u%02u%02u_%s.ini", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, reason);
    g_quietSave = true;
    saveSettingsTo(dir / name, false);
    g_quietSave = false;
    std::vector<std::filesystem::path> all;  // the newest 10 stay (names sort by time)
    for (auto& e : std::filesystem::directory_iterator(dir, ec))
        if (e.path().filename().u8string().rfind("Settings_", 0) == 0) all.push_back(e.path());
    std::sort(all.begin(), all.end());
    for (size_t i = 0; i + 10 < all.size(); ++i) std::filesystem::remove(all[i], ec);
}
std::vector<std::filesystem::path> settingsSnapshots() {  // newest first, without the ones already undone
    std::vector<std::filesystem::path> all;
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(backupDir(), ec)) {
        const std::string n = e.path().filename().u8string();
        if (n.rfind("Settings_", 0) == 0 && e.path().extension() == ".ini") all.push_back(e.path());
    }
    std::sort(all.rbegin(), all.rend());
    return all;
}
void restoreFrom(const std::filesystem::path& path, const std::string& what);
void restoreSnapshot(const std::filesystem::path& p) {
    restoreFrom(p, "Snapshot " + p.stem().u8string().substr(9));
    std::error_code ec;
    std::filesystem::rename(p, std::filesystem::path(p).concat(L".undone"), ec);  // the next undo goes one further back
}
void undoSettings() {
    const auto list = settingsSnapshots();
    if (list.empty()) return notify("Nothing to undo - no settings snapshot in ViceMenu_Backups yet");
    restoreSnapshot(list.front());
}

void loadSettingsNow() {
    if (!me().valid()) return notify("Settings: load a save first");
    snapshotSettings("before-load");
    loadSettingsAtStart();
    if (!g_restorePending) return notify("No saved settings");
    g_restoreAt = GetTickCount64();
    tickRestoreSettings();
}

// Profiles and import (0.8.3, ROADMAP.md P1): the same restore as Load saved settings now, from another file.
std::filesystem::path profileFile() {
    return menuFile((L"ViceMenu_Profile_" + std::to_wstring(std::clamp(g_profile, 0, 2) + 1) + L".ini").c_str());
}
void saveProfile() { saveSettingsTo(profileFile(), false); }
void restoreFrom(const std::filesystem::path& path, const std::string& what) {
    if (!me().valid()) return notify("Settings: load a save first");
    std::error_code ec;
    if (path.empty() || !std::filesystem::exists(path, ec)) return notify(what + ": " + path.filename().u8string() + " not found beside the menu");
    readSettingsFile(path);
    if (!g_restorePending) return notify(what + ": no switches or choices in " + path.filename().u8string());
    g_restoreAt = GetTickCount64();
    tickRestoreSettings();
    logLine(("ViceMenu: " + what + " read from " + path.filename().u8string()).c_str());
}
void loadProfile() {
    snapshotSettings("before-profile");
    restoreFrom(profileFile(), "Profile " + std::to_string(std::clamp(g_profile, 0, 2) + 1));
}
void importSettings() {
    snapshotSettings("before-import");
    restoreFrom(menuFile(L"ViceMenu_Import.ini"), "Import");
}

void resetAllValues() {
    snapshotSettings("before-reset");
    g_restorePending = false;
    size_t changed = 0;
    for (Page& page : g_pages)
        for (Item& item : page.items) {
            if (item.flag == &g_labsEnabled || item.flag == &g_unlockPersist || item.flag == &g_allowLibrarySpawn) continue;
            const auto it = g_startValues.find(settingKey(page, item));
            if (it != g_startValues.end() && applyValue(item, it->second.value)) ++changed;
        }
    if (!g_unlockPersist) {
        if (g_labsEnabled) { g_labsEnabled = false; setLabsEnabled(false); }
        g_allowLibrarySpawn = false;
    }
    notify("All values reset: " + std::to_string(changed) + " rows back to their start value" +
           (g_unlockPersist ? " (Labs and spawning stay unlocked)" : ""));
}

// ===================================================================== Panel colours (Settings > Panel colours)
// The mode lives in ViceMenu_Theme.ini beside the menu ("theme=0|1|2") and is written at once on every change, so it
// survives a restart without "Save current settings". vhtheme (theme.h) maps every colour the menu draws.
void saveTheme() {
    const auto path = menuFile(L"ViceMenu_Theme.ini");
    if (path.empty()) return;
    std::ofstream out(path, std::ios::trunc);
    out << "theme=" << vhtheme::mode() << "\nstyle=" << g_panelStyle << "\nbarplay=" << (g_miniPlay ? 1 : 0) << "\n";
}
void loadThemeAtStart() {
    const auto path = menuFile(L"ViceMenu_Theme.ini");
    std::ifstream in(path);
    std::string line;
    while (in && std::getline(in, line)) {
        if (line.rfind("theme=", 0) == 0 && line.size() > 6 && line[6] >= '0' && line[6] < '0' + vhtheme::kModeCount)
            vhtheme::mode() = line[6] - '0';
        if (line.rfind("style=", 0) == 0) g_panelStyle = line == "style=1" ? 1 : 0;
        if (line.rfind("barplay=", 0) == 0) g_miniPlay = line == "barplay=1";  // "miniplay" had OFF as its default: not read any more
    }
    logLine((std::string("ViceMenu: panel colours ") + vhtheme::modeName(vhtheme::mode())).c_str());
}

// ===================================================================== Changelog and goals (Settings, bottom)
// ---------------------------------------------------------------------------
// Brand and Credits & Legal (2026-12-11): VINCØ, a ViceHook inspired Modmenu.
// ---------------------------------------------------------------------------
// Header logo: VINCO_Logo.png beside ViceHook.dll (createTexture resolves relative paths there). -1 = not there,
// then the header shows the mint "V" chip. Asked once per session.
int brandLogoTexture() {
    static int texture = -2;
    if (texture == -2) {
        texture = createTexture("VINCO_Logo.png");
        logLine(texture >= 0 ? "ViceMenu: brand logo VINCO_Logo.png loaded" : "ViceMenu: VINCO_Logo.png not found - header shows the V chip");
    }
    return texture;
}

void buildCreditsPage() {
    auto note = [](std::string label, std::string d) {
        Item i;
        i.label = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.description = std::move(d);
        return i;
    };
    std::vector<Item> rows;
    rows.push_back(section("VINC\xC3\x98"));
    rows.push_back(note("VINC\xC3\x98 - a ViceHook inspired Modmenu",
        "VINC\xC3\x98 is a mod menu for GTA VI (build 1.0.2.1) that started from ViceHook (0.3 line). It is free "
        "software, given away free of charge: please never pay for it."));
    rows.push_back(section("Projects VINC\xC3\x98 draws on"));
    rows.push_back(note("ViceHook - Ethan Aldrich (MIT)",
        "The base of VINC\xC3\x98: script hook, native calls, overlay, console and the original menu. "
        "Copyright (c) 2026 Ethan Aldrich, MIT License; the licence text ships as LICENSE and stays with every copy. "
        "Ported later: the fault cutoff (0.4.0), and from 0.7-0.9 (2026-12-13) giveWeapon and the 117-weapon list, the vehicle "
        "part list (vehparts.cpp), landmarks, and the ideas of saved positions, prop editor, Garage, second keys and About."));
    rows.push_back(note("ScriptHook VI NativeDB - modpapi (CC BY 4.0)",
        "Native names, ids and argument types (data/natives-1794606036.json, sdk natives.h, the console's name table), "
        "plus documented spawn findings marked (SHVI). No ScriptHook VI code is used."));
    rows.push_back(note("MinHook - Tsuda Kageyu (BSD 2-Clause)",
        "Function hooking library linked into ViceHook. Copyright (C) 2009-2017 Tsuda Kageyu."));
    rows.push_back(note("gta6master - oakboat (MIT)",
        "Addresses and calls of the same game build: wallet and balance functions, ownership and reference-menu calls."));
    rows.push_back(note("Kerosene (ACDevkit), gta6-mod-sdk (KillianG), Cookie Trainer (sn7d) - MIT",
        "Methods and checked native arguments: banking, fuel and nitrous, part fitting, people and bodyguard commands, "
        "control ids and layout. From Kerosene 0.13.5: the item and weapon-part catalogues (copied unchanged), "
        "Customize Weapon (with Maxello1's add request), Fix game weather, the auto-drive's road node (akarakalp), "
        "fast health regeneration (SixEyedVixen) and the police siren (Gamen0ut). "
        "Copyright (c) 2026 ACDevkit and the Kerosene contributors, MIT; the licence text ships in third_party."));
    rows.push_back(note("ViceHook 0.16 and VISE 0.8 - MIT",
        "The 30 s native rescan when a layer finishes its handlers late and the dry-ground search after a "
        "teleport (ViceHook 0.15/0.16, Ethan Aldrich); the Lua API's timers, events, JSON, storage and map markers and "
        "the built-in Map markers mod (ViceHook 0.16); vh.key_down and the wallet pay-out behind vh.cash_take "
        "(ViceHook 0.14-0.16); SET_MINIMAP_HIDE_FOW for Show the whole map and the way map markers are drawn (VISE); "
        "the built-in Courier jobs and Cruise control mods and the speedometer's cruise control follow VISE's delivery flow and "
        "cruise control examples; the explosion tags of 1.0.2.1 and vehicle health in 0..1 come from VISE's research notes, "
        "Bounty follows Kerosene's Bounties example."));
    rows.push_back(note("2026-12-20: Kerosene 0.14, VISE 0.9.1, ViceHook 0.26 - MIT",
        "Run indoors with the game's default movement profile and auto-drive along the GPS route (Kerosene 0.14; "
        "D-E-N-U, chendaleiQ); Quit game, the save-in-progress native and the story values of Story meters (VISE 0.9.1, "
        "letilav0); Vehicle weight after ViceHook 0.26's vehicle handling and the save warning idea of ViceHook 0.24 "
        "(Ethan Aldrich). Methods, rewritten; the idea of Story meters comes from the mod HUD Meters."));
    rows.push_back(note("ragetools vi-data and vi-natives",
        "Mod item categories and weapon part slots (Vehicle and Weapon Workshop), native research."));
    rows.push_back(note("Clothing pictures - viced.gg and GTA Fits",
        "The product pictures in the Clothing Library come from viced.gg (WAN Interactive Network) and gtafits.com "
        "(Akrew). Free use with this mention. Thank you!"));
    rows.push_back(note("Independent of ViceHook",
        "VINC\xC3\x98 is built on ViceHook's open code (MIT) but is a separate project: ViceHook and Ethan Aldrich "
        "are not involved and do not support it. Report bugs and wishes only at github.com/BattleOnTheRock/VINCO/issues."));
    rows.push_back(note("worldsmith by worldsmithh",
        "The garage experiment's method (the game's inventory transaction, its addresses and the item layout) is from "
        "worldsmith by worldsmithh and the worldsmith contributors (GPL-3.0), as used in Raxu14/palmline. Our own code."));
    rows.push_back(note("Model pictures and names - six.mics.dev, gta6.house, NotHGM",
        "Vehicle, ped, animal, prop and weapon pictures in the libraries come from six.mics.dev and gta6.house; model "
        "names from NotHGM/gta6-hash-database (MIT), ragetools vi-data and the SixStarMods wiki. Thank you!"));
    rows.push_back(note("Research references",
        "Methods and facts learned, no code taken: letilav0/VISE (MIT), a0yark/LeonidaX (MIT), NotHGM/save-garage "
        "(GPL-3.0; also the report that a boost crashes the game on the Pumper and the wheelchair), ghstace/ghst-trainer (GPL-3.0), KLVS and Z-ROX (Modmee), the FearLess cheat table, hexm.net "
        "NativeDB, DurtyFree/gta-vi-data-dumps. Full list with links, licences and checksums: README and NOTICE.md."));
    rows.push_back(note("VI-FirstPerson (erfet) and gta6-fov-wheel - MIT",
        "The method of Field of view (game camera): the camera's view-angle store and the final-view getter of build "
        "1.0.2.1, widening only the final frame. VI-FirstPerson: Copyright (c) 2026 erfet; gta6-fov-wheel: Copyright (c) "
        "2026 first_person_native contributors; both MIT. Our own code."));
    rows.push_back(note("VODKA (skuza) - facts only",
        "The layer VINC\xC3\x98 is tested on (GPL-3.0). Facts from its notes, no code: the game's pause and menu flags, "
        "the weather state for the weather widget, the parked-car and scenario-people density getters."));
    rows.push_back(note("VIctory and Larp (runtime, not included)",
        "VINC\xC3\x98 runs inside the game started by VIctory / the Larp compatibility layer. Neither is part of "
        "VINC\xC3\x98; both belong to their authors."));
    rows.push_back(section("Rights"));
    rows.push_back(note("All rights to the game belong to Rockstar Games",
        "Grand Theft Auto, GTA VI, Vice City, Leonida and all game code, data, models, names, images and trademarks "
        "are the property of Rockstar Games and Take-Two Interactive. All rights reserved by them. VINC\xC3\x98 is a "
        "non-commercial fan project, not affiliated with or endorsed by Rockstar Games or Take-Two Interactive, and "
        "contains no game code or game files. The picture and name library shows and names the game's models and "
        "items; all rights to them stay with Rockstar Games and Take-Two."));
    rows.push_back(section("Free software - please do not sell"));
    rows.push_back(note("Free of charge - no sale, no paid access",
        "VINC\xC3\x98 is offered free of charge. Its authors do not want it sold, bundled with paid products or put "
        "behind paid access, keys or downloads. If you paid for VINC\xC3\x98 you were deceived: report the seller. "
        "Limit: the code's MIT licence itself allows selling copies, as long as the copyright and licence text stay "
        "with them; the game's content and the pictures belong to their rights holders."));
    rows.push_back(note("Legal note (Germany)",
        "Selling or commercially distributing works without the rights holder's consent (for example the game's "
        "content) is copyright infringement. "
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
    g_pages[CREDITS_P] = {"Credits & Legal", std::move(rows)};
}

void buildThanksPage() {
    auto note = [](std::string label, std::string d) {
        Item i;
        i.label = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.description = std::move(d);
        return i;
    };
    std::vector<Item> rows;
    rows.push_back(section("Special Thanks"));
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
    g_pages[THANKS_P] = {"Special Thanks", std::move(rows)};
}

void appendChangelogRows(std::vector<Item>& rows) {
    auto note = [](std::string label, std::string d) {
        Item i;
        i.label = std::move(label);  // plain row: selecting shows the text, nothing runs
        i.description = std::move(d);
        return i;
    };
    rows.push_back(section("Changelog"));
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
        "rows with log proof first, and a test report in ViceLogs (also on the clipboard, nothing is sent). Clean "
        "recording mode, Car alarms off, Vehicle jump key, Spawn the last one again, saved people, saved car: spawn and "
        "get in / update. Two new built-in mods: Sandbox guns and Threat arrows. All in testing."));
    rows.push_back(note("2026-12-20  Quality data from the logs",
        "Eight rows the logs prove working are marked Confirmed in game: To map waypoint, Teleport on map click, Fast "
        "run, Recruit as bodyguard, Warn when the game saves, Recording, Save and Load saved settings (tools/log_evidence.py); "
        "Freeze world AI confirmed by an in-game test."));
    rows.push_back(note("2026-12-20  Release 0.9.0",
        "The roadmap's P0, P1 and P2 are done. Released after 0.8.0: the steps 0.8.1 to 0.8.5 were never released on "
        "their own, all their changes are in 0.9.0 (listed below). New ViceHook.dll: update both files."));
    rows.push_back(note("2026-12-20  0.9.0 Product",
        "Update check (off by default; the menu's only network access, it never downloads), beta channel, settings "
        "snapshots with undo, install script with backup and rollback, Diagnostic centre (SETTINGS > About), the wiki "
        "published from the source, a beta programme."));
    rows.push_back(note("2026-12-20  0.8.5 (not released alone)",
        "P0 and P1 of the roadmap: crash reports, hook register, build and native checks (new ViceHook.dll: update both "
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
        "ViceHook.dll writes a crash report (where, which native, the last menu row) into ViceLogs; About shows it and the "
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
        "guides skip with NUM ., mixed weather fixed, stutter fixes (new ViceHook.dll). Details below."));
    rows.push_back(note("2026-12-20  3D route arrows",
        "Route arrows are solid 3D bodies on the road now (chevrons or arrows, floating or flat, three sizes), with a glow "
        "and a shadow; arrows behind your car are left out. New ViceHook.dll (filled polygons): update both files."));
    rows.push_back(note("2026-12-20  Route arrows",
        "New built-in Lua mod Route arrows (MODS > Built-in, off by default): with a waypoint set, glowing arrows show "
        "the GPS route on the road ahead, the next turn brighter. New Lua functions vh.gps_route, vh.world_to_screen "
        "and vh.draw_arrow / draw_rect / draw_text. In testing. Guides: NUM . shows the next step at once."));
    rows.push_back(note("2026-12-20  Quit game, story meters, vehicle weight",
        "Quit game and a save warning (SETTINGS > System), Story meters widget and Vehicle weight (VEHICLE > Handling), "
        "auto-drive along the GPS route, run indoors with the game's own movement. Weather widget: symbol and words "
        "agree in mixed weather. All in testing; ideas from VISE 0.9.1, Kerosene 0.14 and ViceHook 0.26 (MIT)."));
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
        "removed, the Linux / Wine menu fix (issue #5; new ViceHook.dll). Details below."));
    rows.push_back(note("2026-12-20  Cruise control, power control, Labs, Linux",
        "The cruise control (speedometer and built-in mod) accelerates at a normal rate and never above the car's top "
        "speed. New Power control (VEHICLE > Driving): less extra engine power while you steer and pull away. Out of "
        "Labs: Infinite fuel, Auto-drive: cruise around, Freeze world AI, Field of view, Vision filter. Night vision "
        "fixed (it was restarted every 0.5 s). Snow removed. Linux / Wine: the menu no longer closes when the mouse "
        "mode starts (issue #5; ViceHook.dll changed too). [Lab] Minimap override (test)."));
    rows.push_back(note("2026-12-20  Release 0.7.0",
        "Navigation banner with the next turn from the game's own route, trip computer, arranging and resizing the "
        "widgets, session stats on Home, day of the week and sun showers in the weather widget, units like the game. "
        "Details below."));
    rows.push_back(note("2026-12-20  Widget sizes",
        "Weather widget, speedometer and navigation banner each 60 to 160 % (rows under Speedometer, trip and "
        "navigation, or + / - while arranging), kept in ViceMenu_Widgets.ini. The banner sits under the game's compass."));
    rows.push_back(note("2026-12-20  Navigation banner with turns",
        "The navigation widget is a banner at the top now: the next turn, the distance to it, the distance left and a "
        "bar, from the game's own route (read from its GPS data) right after you set the waypoint; the arrow follows "
        "the road smoothly. In testing."));
    rows.push_back(note("2026-12-20  Units like the game, navigation arrow",
        "Widget units: like the game by default (miles in Vice City), also for the built-in Lua mods. The navigation "
        "arrow turns each frame and points from the car's nose."));
    rows.push_back(note("2026-12-19  Trip computer, navigation widget, arranging widgets",
        "Trip computer in the speedometer (NUM 3). Navigation widget while a waypoint is set, nearly see-through. Arrange "
        "widgets on the screen: drag them with the mouse, kept in ViceMenu_Widgets.ini (keep it when you update). Sun "
        "shower in the weather widget."));
    rows.push_back(note("2026-12-19  Session stats, day of the week, radio key",
        "Home: Session stats (play time, distance driven and on foot, top speed, money earned and spent, wanted levels "
        "shaken off, deaths; this session and all time, kept in ViceMenu_Stats.ini - keep it when you update). Weather "
        "widget with the day of the week. [Lab] Radio: next track on NUM *. [Lab] Vignette and screen effects off."));
    rows.push_back(note("2026-12-19  Weather widget, round and consistent",
        "Round corners (the glass panel had another aspect than the widget), the weather that dominates names the card "
        "and picks the symbol (no more \"Sunny\" beside a rain cloud), Steady from 97 %, a cleaner layout."));
    rows.push_back(note("2026-12-19  Release 0.6.0",
        "Two widgets: the weather widget and the speedometer with cruise control, in rounded glass; field of view, "
        "density, map-click teleport, spawn and get in, real explosions, more chaos in riots and civil war, the pause "
        "menu fix (new ViceHook.dll). Details below."));
    rows.push_back(note("2026-12-19  Speedometer gauge and cruise control",
        "VEHICLE > Handling: Speedometer is a round glass gauge while you drive (ring up to the car's top speed, kph or mph, "
        "fuel and repair arcs, NOS badge), cruise control inside it under the speed (NUM 9, NUM + / NUM -), its messages "
        "in the gauge only. The built-in Lua mod Cruise control stands aside while the speedometer's cruise keys are on "
        "(vh.speedometer_cruise). The weather widget uses the same rounded, more see-through glass (VINCO_Speedo.png)."));
    rows.push_back(note("2026-12-19  Weather widget, field of view, density, map click, pause menu",
        "Weather widget (WORLD > Time & weather): symbol, estimated temperature, the weather now, what it turns into and "
        "how far, time and wind; once a second, hidden in pause menus. [Lab] Field of view (game camera), [Lab] Parked "
        "cars and Scenario people density, Teleport on map click. Fixed: F4 could do nothing in the pause menu when the "
        "game's script that carried the menu ended there (ViceHook.dll changed too). Out of Labs (confirmed on VODKA): "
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
        "invisible in the open menu on VODKA (new ViceHook.dll; confirmed in game)."));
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
        "MODS > Lua scripts switches each mod on or off at once (kept in ViceMenu_LuaMods.ini). Two built-in mods, off "
        "until switched on: Partner (companion, emergency call, self-defence, saved vehicle spots) and Map markers. "
        "Lua mods get ViceHook 0.16's timers, events, JSON, storage and map markers. Player > Fast health "
        "regeneration and GARAGE > Driving > Police siren on / off (Kerosene). In-game check open."));
    rows.push_back(note("2026-12-18  Release 0.4.1",
        "The second key to open the menu (asked for by a user) and VODKA partly confirmed as a layer."));
    rows.push_back(note("2026-12-18  Second key to open the menu",
        "SYSTEM > Menu Keys > Open / close menu: any free key opens and closes the menu too, also while it is closed; "
        "F4 keeps working. Saved in ViceMenu_Keys.ini, works at once."));
    rows.push_back(note("2026-12-18  Release 0.4.0",
        "Second release: everything since 0.3.4 below, as source and as a prebuilt download on GitHub Releases."));
    rows.push_back(note("2026-12-18  Give items, customize weapons, weather fix",
        "New pages Arsenal > Give Items (1,627 items of the game's catalogue, with a count) and Customize Weapon (parts, "
        "finishes and camos of the gun in your hands, booked the game's own way); World > Weather > Fix game weather [Lab] "
        "(season follows the story, stuck mission weather is let go). Methods and catalogues: Kerosene 0.13.5 (MIT). In-game check open."));
    rows.push_back(note("2026-12-18  Teleport, map, nitro, auto-drive",
        "A teleport into water now lands on the nearest dry ground within 150 m (not with a boat; ViceHook 0.16). New switch "
        "Show the whole map (fog hidden, nothing saved). No boost on the Pumper and the wheelchair: it crashes the game when "
        "they are called. Auto-drive heads for the road nearest the waypoint, slows down at the end and gets going again when "
        "stuck. ViceHook.dll looks for late native handlers for up to 30 s. In-game check open."));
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
        "new size All-out war (48). Arming and creating people no longer holds up the menu (new ViceHook.dll)."));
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
        "(facts and method: Kerosene). In-game check open."));
    rows.push_back(note("2026-12-16  Bank deposit is a real transaction [Lab]",
        "The menu used to write the account's number, which only changed what is shown: the game then refused "
        "to pay from the account. The money now goes through the game's own transaction (method: Kerosene), "
        "the saves are copied first, and success is reported only after the balance was read back. New row: "
        "Deposit cash amount to bank. In-game check open."));
    rows.push_back(note("2026-12-16  Mini bar: an optional second panel",
        "Settings > Panel style > Mini bar (left): a small bar at the left edge with 48 of the most used "
        "functions in six tabs instead of the full screen. FULL SCREEN on it opens this menu. Optional, the "
        "full screen stays the default. With \"keep playing\" ON you walk and drive while the bar is open."));
    rows.push_back(note("2026-12-16  Bodyguards stay and fight, weapons arrive",
        "Guards fled from the police because the GTA V behaviour numbers mean other things in VI; they now "
        "get the real ones (Kerosene) again after every order. Weapons are given with the game's item call "
        "and checked in their hands. New rows: How many, Hire security guards, Recruit the nearest people, "
        "Weapon set, Guard health."));
    rows.push_back(note("2026-12-16  Teleport and Weapon Library",
        "Teleport steps down from above until the ground is loaded, instead of waiting at 800 m. GIVE and "
        "EQUIP use the weapon's item key, so knuckle duster, machete, stun gun and others arrive."));
    rows.push_back(note("2026-12-16  Names and pictures",
        "2,437 more model names (1,082 of 1,190 unknown models in the logs resolved by an exact 64-bit "
        "match), pictures for 734 more people and 215 more props, and 366 clothing pieces that were refused "
        "their shared picture."));
    rows.push_back(note("2026-12-16  From ViceHook 0.10.1",
        "Spawned people are made visible; no short hitch every 2 s without an Xbox pad; Give every weapon "
        "leaves out tools and sports items, which kept switching weapons when you picked unarmed."));
    rows.push_back(note("2026-12-14  First public release (0.3.4)",
        "Source, picture and name library, and a prebuilt download on GitHub Releases with SHA-256 checksums: "
        "github.com/BattleOnTheRock/VINCO/releases. The main page shows a gallery of every menu page."));
    rows.push_back(note("2026-12-14  Garage experiment [Lab, risky]",
        "Driving > My vehicles: list garages and cars, copy a car into a spot beyond the garage's limit, and undo. "
        "Uses the game's inventory transaction (method of worldsmith by worldsmithh); the save is backed up first."));
    rows.push_back(note("2026-12-14  NativeDB v0.6.0, 32 new pictures",
        "Native names from ScriptHook VI v0.6.0 (224 natives named); the old _0x names stay as aliases for mods. "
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
    rows.push_back(note("2026-12-13  From ViceHook 0.7-0.9",
        "New pages: Saved Positions (named, unlimited), Landmarks (149 mission starts), Prop Editor (move, turn, sets), "
        "Saved Cars (whole part list, exact copy), Give Weapon (117, the game's own way), Menu Keys (second keys: "
        "arrows, Enter, Backspace), About (copy for bug report). Sidebar: new ARSENAL, TRAVEL and TOOLS groups. "
        "ViceHook.dll: native fault cutoff, giveWeapon, vehicle parts. Presses during a long action no longer run it "
        "again; ViceMenu_Settings.ini is read again when changed on disk. Needs the new ViceHook.dll."));
    rows.push_back(note("2026-12-12  Freeze mission timers [Lab]",
        "Story & Relationships: ViceHook stops the clock the game's scripts read, so mission countdowns stand still. "
        "Needs the new ViceHook.dll."));
    rows.push_back(note("2026-12-12  Fast run really runs faster",
        "Run speed had no effect in game: the move rate override alone does not change the speed. Fast run now sets the "
        "velocity while you run or sprint on foot."));
    rows.push_back(note("2026-12-12  Animals ignore me (hunting) [Lab]",
        "Wanted & Police > People around you: animals within 60 m stop fleeing from you and do not attack you."));
    rows.push_back(note("2026-12-12  CREDITS in the sidebar, menu in the pause menu",
        "Credits & Legal and Special Thanks moved to their own sidebar entry (CREDITS). ViceHook keeps ticking when the "
        "game's frame counter stops in the pause menu, so the menu should open and work there too (check in game)."));
    rows.push_back(note("2026-12-12  Clothing Library: add to wardrobe [Lab]",
        "The inspector has ADD TO WARDROBE [Lab]: the game's own add-items call that Wallet cash uses, with the clothing "
        "item id. Only for the character the item is for, two clicks, never twice; the owned count is checked after 1.5 s."));
    rows.push_back(note("2026-12-12  People Nearby and Bodyguards out of Labs, clothing pictures",
        "Confirmed in game: every People Nearby and Bodyguards row works without Labs now (Freeze world AI stays a Lab "
        "row). The Clothing Library shows the first real product pictures (viced.gg, GTA Fits; see Credits)."));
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
        "Data: ViceHook_Clothing.tsv beside the menu, made by tools/build_clothing_catalog.py from the local vi-data "
        "items.json. Cards show the item's colour until atlas pictures (type 'clothing') exist. Catalogue only."));
    rows.push_back(note("2026-12-11  Phone guard, aim memory, My vehicles",
        "Become the person: the menu remembers the last person you aimed at for 30 s (aim, open the menu, pick the row). "
        "New 'Block the phone while borrowed' (default ON): the d-pad-up keys from controls.ini and the pad's d-pad up "
        "are kept from the game while you play a borrowed ped - the phone crashed the game there (new ViceHook.dll "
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
        "New page Home > Special Thanks: a thank-you to cyberleak, the GitHub creators and contributors and the "
        "community that tested and dug along."));
    rows.push_back(note("2026-12-11  Rebrand: VINC\xC3\x98",
        "ViceMenu is now VINC\xC3\x98 - a ViceHook inspired Modmenu, with its own logo in the header "
        "(VINCO_Logo.png beside ViceHook.dll). New page Home > Credits & Legal: the projects VINC\xC3\x98 draws on, "
        "the rights of Rockstar Games / Take-Two, and the free-software notice (no sale, legal references). File "
        "names (ViceHook.dll, ViceMenu.asi, ViceLogs, ini files) stay unchanged so saved settings and logs keep working."));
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
        "undo last teleport. Template: Cookie Trainer / Kerosene (MIT), natives and arguments as checked there."));
    rows.push_back(note("2026-12-11  Weapon and Vehicle Workshop",
        "New tabs under GARAGE. Vehicle Workshop: 11,462 mod items in 127 categories from ragetools/vi-data, fitted "
        "with the confirmed install native; optional force fit without the kit check [Lab]. Weapon Workshop: 1,710 "
        "attachments for 42 weapons from the weapons' own part slots, plus 501 finishes [Lab]."));
    rows.push_back(note("2026-12-11  Panel colours, cursor fix, settings",
        "Dark / Light / High contrast panel. Fixed: the mouse cursor could stay on the game image after closing the "
        "panel (until Alt+Tab). New: save settings, keep Labs and spawning unlocked across restarts, reset all values."));
    rows.push_back(note("2026-12-11  Smoother lists, bigger catalogues",
        "Panel repaints up to 60 per second (30 on slow machines), 12 picture pages kept in memory. 19,202 model names "
        "(17k props with categories and a category filter), more pictures incl. the taser. New rows [Lab] from "
        "vi-natives / VISE / Kerosene research: fuel and nitrous, interior colour, ammo cheats, six stars, wanted lock."));
    rows.push_back(note("2026-12-09  Full review, Hangar classes, props",
        "Every function re-checked; Hangar grouped by class; props addable from the dictionary; story read-outs and "
        "duplicate log lines fixed; bank deposit [Lab]."));
    rows.push_back(note("2026-12-08  Control Centre redesign, confirmed rows",
        "New hub layout; confirmed in game and taken out of Labs: calm bystanders, infinite reserve ammo, kill engine, "
        "no gravity, clean / register / hotwire vehicle, install upgrade, ground teleport. Logs per run in ViceLogs, "
        "left-click guard, spawned NPCs/animals made visible, radio rows that called a weapon native switched off."));
    rows.push_back(note("0.3.4  Unified menu",
        "Mouse and keyboard menu (F4), Discovery Logger, Weapon Library, hotfix for mouse and panel edge."));
    rows.push_back(section("Goals"));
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
// Data: ViceHook_Workshop.tsv beside the menu (tools/build_workshop_data.py from ragetools/vi-data, build 1.0.2.1).
//   W weapon_hash WEAPON slot item name   - parts listed in the weapon's own part slots (its condition item hash)
//   D item name                           - weapon finishes/camos (no weapon given in the data)
//   V category item name swatch           - vehicle mod items
// Vehicle parts are fitted with VEHICLE 0xF8D9720AB9633C40(vehicle, item) (our "Install upgrade", confirmed in game
// 2026-12-08; Kerosene 0.10.2 fits paint and nitrous with it) and read back with 0xAC7E989CA0303B7A(item) -> slot and
// 0x5F92584040AFFA8B(vehicle, slot) -> item in that slot (vi-natives names, Kerosene uses both in game).
// The force fit calls the game's own add-part routine (no kit check) as Kerosene 0.10.2 (MIT) does, under SEH.
struct WsWeaponPart { uint32_t weapon = 0, item = 0; std::string slot, name; };
struct WsVehiclePart { uint32_t item = 0; std::string name, swatch; };
struct WsCategory { std::string label; size_t first = 0, count = 0; };
std::vector<WsWeaponPart> g_wsWeaponParts;
std::vector<std::pair<uint32_t, std::string>> g_wsWeapons;       // weapon hash, readable name (file order)
std::vector<std::pair<uint32_t, std::string>> g_wsDecorations;   // item, name
std::vector<WsVehiclePart> g_wsVehicleParts;
std::vector<WsCategory> g_wsCategories;
std::string g_wsStatus = "not loaded";
int g_wsWeaponList = 0, g_wsWeaponShow = 0, g_wsWeaponSlot = 0, g_wsVehCategory = 0;
bool g_wsForce = false, g_wsDirty = false;
uint32_t g_wsWeaponInHand = 0;
ULONGLONG g_wsNextWeaponRead = 0;
Vehicle g_wsFittedOn;
std::vector<uint32_t> g_wsFittedVehicle, g_wsFittedWeapon;
struct WsPending { Vehicle vehicle; uint32_t item = 0, slot = 0, before = 0; std::string name; ULONGLONG due = 0; };
std::vector<WsPending> g_wsPending;

std::string wsPretty(const std::string& weapon) {  // WEAPON_PISTOL_CIVILIAN -> Pistol civilian
    std::string s = weapon.rfind("WEAPON_", 0) == 0 ? weapon.substr(7) : weapon;
    for (char& c : s) c = c == '_' ? ' ' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    return s;
}
std::string wsHex(uint32_t h) {
    char b[16];
    snprintf(b, sizeof(b), "0x%08X", h);
    return b;
}

void wsLoad() {
    g_wsWeaponParts.clear(); g_wsWeapons.clear(); g_wsDecorations.clear(); g_wsVehicleParts.clear(); g_wsCategories.clear();
    std::ifstream in(menuFile(L"ViceHook_Workshop.tsv"));
    if (!in) { g_wsStatus = "ViceHook_Workshop.tsv not found beside the menu"; return; }
    std::string line;
    auto hex = [](const std::string& s) { return static_cast<uint32_t>(std::strtoul(s.c_str(), nullptr, 16)); };
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        size_t start = 0;
        for (size_t tab; (tab = line.find('\t', start)) != std::string::npos; start = tab + 1) f.push_back(line.substr(start, tab - start));
        f.push_back(line.substr(start));
        if (f[0] == "W" && f.size() >= 6) {
            WsWeaponPart p{hex(f[1]), hex(f[4]), f[3], f[5]};
            if (p.weapon && p.item) {
                if (g_wsWeapons.empty() || g_wsWeapons.back().first != p.weapon) g_wsWeapons.push_back({p.weapon, wsPretty(f[2])});
                g_wsWeaponParts.push_back(std::move(p));
            }
        } else if (f[0] == "D" && f.size() >= 3) {
            if (hex(f[1])) g_wsDecorations.push_back({hex(f[1]), f[2]});
        } else if (f[0] == "V" && f.size() >= 5) {
            const uint32_t item = hex(f[2]);
            if (!item) continue;
            if (g_wsCategories.empty() || g_wsCategories.back().label != f[1])
                g_wsCategories.push_back({f[1], g_wsVehicleParts.size(), 0});
            g_wsVehicleParts.push_back({item, f[3], f[4] == "-" ? "" : f[4]});
            ++g_wsCategories.back().count;
        }
    }
    char b[200];
    snprintf(b, sizeof(b), "%zu weapon parts for %zu weapons, %zu finishes, %zu vehicle parts in %zu categories",
             g_wsWeaponParts.size(), g_wsWeapons.size(), g_wsDecorations.size(), g_wsVehicleParts.size(), g_wsCategories.size());
    g_wsStatus = b;
    logLine(("ViceMenu: workshop data: " + g_wsStatus).c_str());
}

uint32_t wsReadWeaponInHand() {
    alignas(8) uint64_t weapon = 0;
    const BOOL read = WEAPON::GET_CURRENT_PED_WEAPON(me(), reinterpret_cast<Any>(&weapon), 0, TRUE);
    return read ? static_cast<uint32_t>(weapon) : 0;
}
std::string wsWeaponName(uint32_t hash) {
    for (const auto& w : g_wsWeapons) if (w.first == hash) return w.second;
    return hash ? wsHex(hash) + " (no part list)" : "none";
}
uint32_t wsListedWeapon() {
    if (g_wsWeaponList <= 0) return g_wsWeaponInHand;
    return g_wsWeaponList - 1 < static_cast<int>(g_wsWeapons.size()) ? g_wsWeapons[g_wsWeaponList - 1].first : 0;
}

// Weapon attachments live on the weapon OBJECT in VI (VISE disassembly, vi-natives):
//   GET_CURRENT_PED_WEAPON_ENTITY_INDEX 0x650F4A03C4C6F56C(ped, 0) -> the weapon object in hand
//     (fallback GET_WEAPON_OBJECT_FROM_PED 0x4BFA2EE339598764(ped))
//   _IS_WEAPON_MOD_ON_WEAPON_OBJECT 0x0BBE7D0D80981DB3(object, hash) -> BOOL (entries' +0x20 hash compared)
//   _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4(object, u32 hash) -> BOOL
//   _ADD_WEAPON_OBJECT_COMPONENTS 0x7EB4D8252084C7E1(object, array*) -> BOOL. The array layout is VISE's reading of
//     the code: count at +0x08, stride at +0x10, u32 hashes from +0x28. The buffer keeps +0x00 = 0, so a reader that
//     expects a classic script array (count at +0x00) sees an empty list and does nothing. Native calls are guarded
//     by the hook (a fault is logged, not a crash). Lab until the read-back shows a part fitted in game.
// (0xBB4785FF35F169D8, which hexm calls GIVE_WEAPON_COMPONENT_TO_ENTITY, is AUDIO _CHANGE_ENTITY_RADIO_STATION per
// VISE's disassembly and vi-natives - not used here.)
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
    logLine((std::string("ViceMenu: ") + b).c_str());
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
    logLine(("ViceMenu: Weapon Workshop: remove " + name + " (" + wsHex(item) + "): " + (ok ? "TRUE" : "FALSE") +
             ", still on: " + (on ? "yes" : "no")).c_str());
    notify(std::string(on ? "Still fitted: " : "Removed: ") + name);
    g_wsDirty = true;
}
void wsRemoveWeaponParts() {
    if (g_wsFittedWeapon.empty()) return notify("Weapon Workshop: no parts fitted in this session");
    for (uint32_t item : g_wsFittedWeapon) wsRemoveWeaponPart(item, wsHex(item));
    g_wsFittedWeapon.clear();
}
int g_wsWeaponAction = 0;  // 0 fit, 1 remove

// ---- force fit (game code, same build only)
namespace wsraw {
constexpr uint64_t kVehicleResolveRva = 0x00D35050;  // CVehicle* (const guid16*)
constexpr uint64_t kModCompRva = 0x04E68150;         // CVehicleModComponent* (uint32 ecs id), ECS accessor
constexpr uint64_t kAddPartRva = 0x03D1E560;         // void (component, const item def*, uint32 flag, bool)
constexpr uint64_t kModCatalogRva = 0x0AB83EB8, kItemDatabaseRva = 0x0AB83EC0;
const uint8_t kAddPartSig[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                               0x48, 0x81, 0xEC, 0x58, 0x04, 0x00, 0x00, 0x48, 0x89, 0xCE};
using ResolveFn = uint64_t(__fastcall*)(const void*);
using CompFn = uint64_t(__fastcall*)(uint32_t);
using AddPartFn = void(__fastcall*)(uint64_t, uint64_t, uint32_t, uint8_t);
int g_disabled = 0;  // set after a fault: no further calls this session
}  // namespace wsraw

int sehWsResolve(uint64_t fn, const uint64_t* guid, uint64_t* out) {
    __try { *out = reinterpret_cast<wsraw::ResolveFn>(fn)(guid); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
int sehWsComp(uint64_t fn, uint32_t ecs, uint64_t* out) {
    __try { *out = reinterpret_cast<wsraw::CompFn>(fn)(ecs); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
int sehWsAddPart(uint64_t fn, uint64_t comp, uint64_t def) {
    __try { reinterpret_cast<wsraw::AddPartFn>(fn)(comp, def, 0, 1); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
// Item definition for a mod item hash: the mod catalog (count +0x14, offsets +0x18) indexes the item database; each
// entry has its hash at +0x20 (Kerosene's paint scan walks the same layout).
int sehWsFindDef(uint64_t base, uint32_t hash, uint64_t* out) {
    *out = 0;
    __try {
        const uint64_t cat = *reinterpret_cast<const uint64_t*>(base + wsraw::kModCatalogRva);
        const uint64_t db = *reinterpret_cast<const uint64_t*>(base + wsraw::kItemDatabaseRva);
        if (cat < 0x10000 || db < 0x10000 || (cat >> 47) || (db >> 47)) return -1;
        const uint32_t count = *reinterpret_cast<const uint32_t*>(cat + 0x14);
        const uint64_t offsets = *reinterpret_cast<const uint64_t*>(cat + 0x18);
        if (!count || count > 131072 || offsets < 0x10000 || (offsets >> 47)) return -2;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t off = reinterpret_cast<const uint32_t*>(offsets)[i];
            if (off && *reinterpret_cast<const uint32_t*>(db + off + 0x20) == hash) { *out = db + off; return 0; }
        }
        return -3;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
bool wsExecutable(uint64_t address) {
    MEMORY_BASIC_INFORMATION mi{};
    return VirtualQuery(reinterpret_cast<void*>(address), &mi, sizeof(mi)) && mi.State == MEM_COMMIT &&
           (mi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}

std::string wsForceFit(const Vehicle& v, uint32_t item) {
    if (wsraw::g_disabled) return "force fit switched off for this session after a fault";
    if (!vhcompat::known()) return "force fit only for game build 1794606036 - nothing called";
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base || !wsExecutable(base + wsraw::kVehicleResolveRva) || !wsExecutable(base + wsraw::kModCompRva) ||
        !wsExecutable(base + wsraw::kAddPartRva))
        return "force fit: game code not found - nothing called";
    if (!gameCodeMatches(base + wsraw::kAddPartRva, wsraw::kAddPartSig, sizeof(wsraw::kAddPartSig)))
        return "force fit: add-part routine differs from 1.0.2.1 - nothing called";
    alignas(16) uint64_t guid[2] = {v.a, v.b};
    uint64_t vehicle = 0, comp = 0, def = 0;
    int code = sehWsResolve(base + wsraw::kVehicleResolveRva, guid, &vehicle);
    if (code || !vehicle) return "force fit: vehicle not resolved (" + std::to_string(code) + ")";
    uint32_t ecs = 0;
    if (copyGameMemory(vehicle + 0x9C, &ecs, sizeof(ecs)) != sizeof(ecs) || !ecs) return "force fit: no ECS id on the vehicle";
    code = sehWsComp(base + wsraw::kModCompRva, ecs, &comp);
    if (code || !comp) return "force fit: the vehicle has no mod component (" + std::to_string(code) + ")";
    code = sehWsFindDef(base, item, &def);
    if (code || !def) return "force fit: item " + wsHex(item) + " not in the game's mod catalogue (" + std::to_string(code) + ")";
    code = sehWsAddPart(base + wsraw::kAddPartRva, comp, def);
    if (code) {
        wsraw::g_disabled = 1;
        return "force fit faulted (" + std::to_string(code) + "): switched off for this session";
    }
    return "force fit: add-part called";
}

int wsSlotOf(uint32_t item) { return vh::invoke<int>(0xAC7E989CA0303B7Aull, static_cast<int>(item)); }
uint32_t wsItemInSlot(const Vehicle& v, int slot) {
    return slot ? static_cast<uint32_t>(vh::invoke<int>(0x5F92584040AFFA8Bull, v, slot)) : 0;
}
std::string wsVehiclePartName(uint32_t item) {
    for (const auto& p : g_wsVehicleParts) if (p.item == item) return p.name;
    return item ? wsHex(item) : "nothing";
}

void wsFitVehiclePart(uint32_t item, const std::string& name) {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Vehicle Workshop: get into a vehicle first");
    if (boostCrashModel(v) && (boostItem(item) || name.find("Nitrous") != std::string::npos || name.find("KERS") != std::string::npos ||
                               name.find("Boost") != std::string::npos))
        return notify("Vehicle Workshop: not on this vehicle - a boost here crashes the game when it is called");
    const int slot = wsSlotOf(item);
    const uint32_t before = wsItemInSlot(v, slot);
    if (g_wsFittedOn != v) { g_wsFittedOn = v; g_wsFittedVehicle.clear(); }
    _UNNAMED::_0xF8D9720AB9633C40(v, static_cast<int>(item));
    g_wsFittedVehicle.push_back(item);
    g_wsPending.push_back({v, item, static_cast<uint32_t>(slot), before, name, GetTickCount64() + 700});
    char b[240];
    snprintf(b, sizeof(b), "ViceMenu: Vehicle Workshop: fit %s (%s), slot 0x%08X held %s", name.c_str(), wsHex(item).c_str(),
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
        const uint32_t after = wsItemInSlot(p.vehicle, static_cast<int>(p.slot));
        std::string result;
        if (!p.slot) result = "no slot known for this item; look at the vehicle";
        else if (after == p.item) result = "fitted";
        else if (g_wsForce && g_labsEnabled) {
            result = wsForceFit(p.vehicle, p.item);
            const uint32_t forced = wsItemInSlot(p.vehicle, static_cast<int>(p.slot));
            result += forced == p.item ? " - now fitted" : " - slot still holds " + wsHex(forced);
        } else result = "not taken (this vehicle's kit has no such part; force fit [Lab] can try)";
        char b[300];
        snprintf(b, sizeof(b), "ViceMenu: Vehicle Workshop: %s (%s): slot now %s: %s", p.name.c_str(), wsHex(p.item).c_str(),
                 wsHex(after).c_str(), result.c_str());
        logLine(b);
        notify(p.name + ": " + result);
    }
}
void wsRemoveVehicleParts() {
    const Vehicle v = myVehicle();
    if (!v.valid() || v != g_wsFittedOn || g_wsFittedVehicle.empty())
        return notify("Vehicle Workshop: nothing fitted on this vehicle in this session");
    for (auto it = g_wsFittedVehicle.rbegin(); it != g_wsFittedVehicle.rend(); ++it)
        vh::invoke<void>(0xBAF45734DD937C4Eull, v, static_cast<int>(*it));
    notify("Vehicle Workshop: removed " + std::to_string(g_wsFittedVehicle.size()) + " parts fitted in this session");
    g_wsFittedVehicle.clear();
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
    std::vector<Item> rows;
    auto info = [](std::string label, std::string d) { Item i; i.label = std::move(label); i.description = std::move(d); return i; };
    rows.push_back(info("In hand: " + wsWeaponName(g_wsWeaponInHand),
        "Parts are fitted to the weapon in your hand. Data: " + g_wsStatus + " (ViceHook_Workshop.tsv)."));
    std::vector<std::string> weapons{"Weapon in hand"};
    for (const auto& w : g_wsWeapons) weapons.push_back(w.second);
    rows.push_back(described(choice("Parts list of", &g_wsWeaponList, weapons, [](int) { g_wsWeaponSlot = 0; g_wsDirty = true; }),
        "Which weapon's part list is shown. Pick another weapon to try its parts on the one in your hand (incompatible)."));
    rows.push_back(described(choice("Show", &g_wsWeaponShow, {"Parts made for it", "Parts of every weapon", "Finishes and camos"},
                                    [](int) { g_wsWeaponSlot = 0; g_wsDirty = true; }),
        "Parts made for it: the weapon's own part slots (vi-data). Parts of every weapon: all 1,710, for incompatible tries; "
        "the game decides whether a part fits. Finishes: 501 weapon decorations."));
    const uint32_t listed = wsListedWeapon();
    std::vector<std::string> slots{"All slots"};
    if (g_wsWeaponShow < 2)
        for (const auto& p : g_wsWeaponParts)
            if ((g_wsWeaponShow == 1 || p.weapon == listed) && std::find(slots.begin(), slots.end(), p.slot) == slots.end())
                slots.push_back(p.slot);
    if (g_wsWeaponSlot >= static_cast<int>(slots.size())) g_wsWeaponSlot = 0;
    rows.push_back(choice("Slot", &g_wsWeaponSlot, slots, [](int) { g_wsDirty = true; }));
    rows.push_back(described(choice("Click on a part", &g_wsWeaponAction, {"Fit it", "Remove it"}),
        "What a click on a part row does. Fitted parts of the weapon in hand are marked with [ON]."));
    rows.push_back(lab(action("Remove the parts I fitted", [] { wsRemoveWeaponParts(); }),
        "WEAPON _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4(weapon object, part) for every part fitted in this "
        "session."));
    const std::string fitText = "Fit: WEAPON _ADD_WEAPON_OBJECT_COMPONENTS 0x7EB4D8252084C7E1(weapon object in hand, "
        "[part]); remove: _REMOVE_WEAPON_OBJECT_COMPONENT 0x097C22FBD51D88D4. Read back with "
        "_IS_WEAPON_MOD_ON_WEAPON_OBJECT 0x0BBE7D0D80981DB3; the log shows both answers. Lab: the array form of the "
        "fit call is VISE's reading of the code, not yet seen working in game.";
    const Object heldObject = wsWeaponObject();
    const bool markParts = g_wsWeaponShow != 1 && heldObject.valid();
    const std::string slotFilter = g_wsWeaponSlot > 0 ? slots[g_wsWeaponSlot] : "";
    size_t shown = 0;
    if (g_wsWeaponShow == 2) {
        for (const auto& d : g_wsDecorations) {
            const uint32_t item = d.first;
            const std::string name = d.second;
            const std::string mark = markParts && wsPartOn(heldObject, item) ? "[ON] " : "";
            rows.push_back(lab(action(mark + name, [item, name] {
                                   g_wsWeaponAction ? wsRemoveWeaponPart(item, name) : wsFitWeaponPart(item, name);
                               }),
                               fitText + " Part " + wsHex(item) + "."));
            ++shown;
        }
    } else {
        for (const auto& p : g_wsWeaponParts) {
            if (g_wsWeaponShow == 0 && p.weapon != listed) continue;
            if (!slotFilter.empty() && p.slot != slotFilter) continue;
            const uint32_t item = p.item;
            const std::string name = p.slot + ": " + p.name;
            std::string label = (markParts && wsPartOn(heldObject, item) ? "[ON] " : "") + name;
            if (g_wsWeaponShow == 1) label += "  (" + wsWeaponName(p.weapon) + ")";
            rows.push_back(lab(action(label, [item, name] {
                                   g_wsWeaponAction ? wsRemoveWeaponPart(item, name) : wsFitWeaponPart(item, name);
                               }),
                               fitText + " Part " + wsHex(item) + " from " + wsWeaponName(p.weapon) + "'s slot list."));
            ++shown;
        }
    }
    if (!shown)
        rows.push_back(info(listed ? "No parts listed for this weapon" : "Take a weapon in hand or pick one above",
                            "Only the 42 weapons with part slots in the game data have parts; " + g_wsStatus + "."));
    g_pages[WEAPON_WORKSHOP_P] = {"Weapon Workshop", std::move(rows)};
}

void buildVehicleWorkshopPage() {
    std::vector<Item> rows;
    auto info = [](std::string label, std::string d) { Item i; i.label = std::move(label); i.description = std::move(d); return i; };
    std::vector<std::string> cats;
    for (const auto& c : g_wsCategories) cats.push_back(c.label + " (" + std::to_string(c.count) + ")");
    if (cats.empty()) cats.push_back("No data");
    g_wsVehCategory = std::clamp(g_wsVehCategory, 0, static_cast<int>(cats.size()) - 1);
    rows.push_back(described(choice("Category", &g_wsVehCategory, cats, [](int) { g_wsDirty = true; }),
        "Mod item categories of the game (ragetools/vi-data items.json, names derived from the parts). Data: " + g_wsStatus + "."));
    rows.push_back(described(action("Show the part fitted in this category", [] { wsShowFitted(); }),
        "Reads the category's slot (0xAC7E989CA0303B7A) and the item in it (0x5F92584040AFFA8B) on the vehicle you sit in."));
    rows.push_back(described(action("Remove the parts I fitted", [] { wsRemoveVehicleParts(); }),
        "0xBAF45734DD937C4E(vehicle, part) for each part fitted on this vehicle in this session, newest first."));
    rows.push_back(risky(lab(toggle("Fit without the kit check (any part)", &g_wsForce),
        "When the normal fit is not taken (the vehicle's kit has no such part), the game's own add-part routine is called "
        "directly (RVA 0x03D1E560, no kit check; method of ACDevkit/Kerosene 0.10.2, MIT). Same build only, the routine's "
        "first bytes are checked, every call is guarded and a fault switches it off for the session. Parts without "
        "geometry for this vehicle may stay invisible or sit wrong."),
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
            rows.push_back(described(action(label, [item, name] { wsFitVehiclePart(item, name); }),
                "Fits " + wsHex(item) + " on the vehicle you sit in: 0xF8D9720AB9633C40(vehicle, item), the install native "
                "confirmed in game 2026-12-08. The slot is read back after 0.7 s; the result is shown and logged. Parts "
                "of the same name exist once per vehicle model - the one for your vehicle is taken, the others are not."));
        }
    } else {
        rows.push_back(info("No workshop data", g_wsStatus + ". Copy ViceHook_Workshop.tsv beside the menu."));
    }
    g_pages[VEHICLE_WORKSHOP_P] = {"Vehicle Workshop", std::move(rows)};
}

void buildWorkshopPages() {
    buildPortPages();
    if (g_wsCategories.empty() && g_wsWeaponParts.empty()) wsLoad();
    buildWeaponWorkshopPage();
    buildVehicleWorkshopPage();
}

// Rebuilds a workshop page after its choices changed (never inside a row's own callback) and follows the weapon in
// hand while the weapon list shows "Weapon in hand".
void tickWorkshop(int activePage) {
    tickPorts(activePage);
    wsCheckPending();
    const ULONGLONG now = GetTickCount64();
    if (activePage == WEAPON_WORKSHOP_P && now >= g_wsNextWeaponRead) {
        g_wsNextWeaponRead = now + 1000;
        const uint32_t w = wsReadWeaponInHand();
        if (w != g_wsWeaponInHand) { g_wsWeaponInHand = w; g_wsDirty = true; }
    }
    if (!g_wsDirty) return;
    g_wsDirty = false;
    buildWeaponWorkshopPage();
    buildVehicleWorkshopPage();
}

// ===================================================================== New vehicle / weapon rows (round 18)
// Names and signatures from ragetools/vi-natives (dist natives.json, 2026-12-11); fuel floor confirmed in game by
// Kerosene 0.10.1; cheat bits from VISE's static analysis (CPlayerInfo+0x10A).
Vehicle g_roundVehicle;
ULONGLONG g_roundNext = 0;

void tickRoundVehicle() {
    tickCarExtras();
    tickCleanMode();
    const ULONGLONG now = GetTickCount64();
    if (g_lockWanted && g_labsEnabled && !S.neverWanted && now >= g_nextWantedLock) {
        g_nextWantedLock = now + 1000;
        const int level = PLAYER::GET_PLAYER_WANTED_LEVEL(me());
        if (level != g_lockedWanted) {
            logLine(("ViceMenu: wanted level " + std::to_string(level) + " while locked: back to " +
                     std::to_string(g_lockedWanted)).c_str());
            setWanted(g_lockedWanted);
        }
    }
    if (now < g_roundNext) return;
    g_roundNext = now + 500;
    const Vehicle v = myVehicle();
    if (g_roundVehicle.valid() && v != g_roundVehicle) {
        vh::invoke<void>(0x6B5AE56CDDA2D72Aull, g_roundVehicle, 0.f);  // floor off on the vehicle left behind
        g_roundVehicle = Vehicle{};
    }
    if (!v.valid()) return;  // Infinite fuel left Labs 2026-12-20 (confirmed in game)
    if (g_fuelFloor) { vh::invoke<void>(0x6B5AE56CDDA2D72Aull, v, 1.f); g_roundVehicle = v; }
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
            logLine("ViceMenu: car alarm switched off (Car alarms off)");
        }
    }
    static const int kJumpVk[] = {0, VK_DIVIDE, VK_PRIOR, VK_NEXT};
    const int vk = g_vehJumpKey > 0 && g_vehJumpKey < 4 ? kJumpVk[g_vehJumpKey] : 0;
    const bool down = vk && !g_open && keyDown(vk);
    if (down && !keyWas) {
        const Vehicle v = myVehicle();
        if (!v.valid()) notify("Vehicle jump: get in a vehicle first");
        else if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) notify("Vehicle jump: only the driver can jump it");
        else if (now < nextJump || ENTITY::IS_ENTITY_IN_AIR(v)) {}  // the one-second wait or still in the air: quiet
        else if (ENTITY::IS_ENTITY_IN_WATER(v)) notify("Vehicle jump: not in water");
        else {
            nextJump = now + 1000;
            launch(v, ENTITY::GET_ENTITY_SPEED(v), 9.f);
            logLine("ViceMenu: vehicle jump (key)");
        }
    }
    keyWas = down;
}

void tickCleanMode() {
    static bool keyWas = false;
    static const int kVk[] = {0, VK_PAUSE, VK_SCROLL, VK_END};
    const int vk = g_cleanKey > 0 && g_cleanKey < 4 ? kVk[g_cleanKey] : 0;
    const bool down = vk && keyDown(vk);
    if (down && !keyWas) {
        g_cleanMode = !g_cleanMode;
        logLine(g_cleanMode ? "ViceMenu: clean recording mode ON (key)" : "ViceMenu: clean recording mode OFF (key)");
        if (!g_cleanMode) notify("Clean recording mode off");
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

// Copies up to `bytes` from `address` in this process. Only committed, readable pages; stops at
// the end of the region. Returns the number of bytes copied (0 = nothing readable).
std::size_t copyGameMemory(uint64_t address, void* out, std::size_t bytes) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(address)), &mbi, sizeof(mbi))) return 0;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || mbi.Protect == 0) return 0;
    const uint64_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    if (regionEnd <= address) return 0;
    bytes = static_cast<std::size_t>(std::min<uint64_t>(bytes, regionEnd - address));
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(address)), out, bytes,
                           &got))
        return 0;
    return static_cast<std::size_t>(got);
}

// ---- Wallet cash through the game's inventory (wallet_inventory.h) ----
template <typename T>
bool readGame(uint64_t address, T& out) {
    return copyGameMemory(address, &out, sizeof(T)) == sizeof(T);
}


bool gameCodeMatches(uint64_t address, const uint8_t* want, std::size_t size) {
    uint8_t got[32] = {};
    if (size > sizeof(got)) return false;
    return vhwallet::bytesMatch(got, copyGameMemory(address, got, size), want, size);
}

// SEH wrappers: no C++ objects in these frames.
int sehInvGet(vhwallet::InvGetFn fn, uint32_t inventoryId, uint64_t* out) {
    __try {
        *out = fn(inventoryId);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}
int sehInvAddCash(vhwallet::InvAddItemsFn fn, uint64_t inner, vhwallet::AddResult* result, uint64_t amount) {
    __try {
        fn(inner, result, vhwallet::kCurrencyCash, amount, vhwallet::kItemAddReason, &result->flag);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}

int sehInvAddItem(vhwallet::InvAddItemsFn fn, uint64_t inner, vhwallet::AddResult* result, uint32_t item, uint64_t amount) {
    __try {
        fn(inner, result, item, amount, vhwallet::kItemAddReason, &result->flag);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}

int sehInvBalance(vhwallet::InvBalanceFn fn, uint64_t inventory, int64_t* out) {
    __try {
        *out = fn(inventory, vhwallet::kCurrencyCash, vhwallet::kBalanceAccount);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}
int sehWeaponSubmit(vhwallet::WeaponSubmitFn fn, uint64_t weapons, uint32_t* txn, vhwallet::WeaponRequest* request,
                    void* callbacks) {
    __try {
        fn(weapons, txn, request, callbacks);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}

// The local player's inventory, after the build, code-byte and ped-pool checks. Empty message = ok.
std::string localInventory(const char* who, uint64_t& base, uint64_t& inventory) {
    using namespace vhwallet;
    const std::string tag = std::string(who) + ": ";
    if (!vhcompat::known()) return tag + "only for game build 1794606036 - nothing called";
    base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!plausiblePointer(base)) return tag + "game image not found";
    if (!gameCodeMatches(base + kRvaBuildCheck, kBuildCheckBytes, sizeof(kBuildCheckBytes)) ||
        !gameCodeMatches(base + kRvaInvGet, kInvGetBytes, sizeof(kInvGetBytes)))
        return tag + "game code differs from build 1794606036 - nothing called";
    uint64_t ped = 0, poolAddress = 0;
    PedPool pool;
    if (!readGame(base + kRvaLocalPed, ped) || !readGame(base + kRvaPedPool, poolAddress) || !plausiblePointer(poolAddress) ||
        !readGame(poolAddress + 0x00, pool.base) || !readGame(poolAddress + 0x08, pool.stride) ||
        !readGame(poolAddress + 0x0C, pool.count) || !readGame(poolAddress + 0x28, pool.flags) ||
        !readGame(poolAddress + 0x30, pool.mask))
        return tag + "local player or ped pool not readable";
    const int64_t slot = pedSlot(ped, pool);
    uint32_t slotFlags = 0;
    if (slot < 0 || !readGame(pool.flags + static_cast<uint64_t>(slot) * 4, slotFlags) || !slotAlive(slotFlags, pool.mask))
        return tag + "local player is not a live ped-pool slot - nothing called";
    uint32_t inventoryId = 0;
    if (!readGame(ped + kPedInventoryIdOffset, inventoryId)) return tag + "inventory id not readable";
    const int fault = sehInvGet(reinterpret_cast<InvGetFn>(base + kRvaInvGet), inventoryId, &inventory);
    if (fault) {
        char b[96];
        snprintf(b, sizeof(b), "inventory lookup faulted (0x%08X)", static_cast<unsigned>(fault));
        return tag + b;
    }
    if (!plausiblePointer(inventory)) return tag + "player inventory not available (load a save first)";
    return {};
}

// Wallet cash balance, or -1 (no call when the balance function's bytes differ).
int64_t readWalletBalance(uint64_t base, uint64_t inventory) {
    using namespace vhwallet;
    if (!gameCodeMatches(base + kRvaInvBalance, kInvBalanceBytes, sizeof(kInvBalanceBytes))) return -1;
    int64_t balance = -1;
    if (sehInvBalance(reinterpret_cast<InvBalanceFn>(base + kRvaInvBalance), inventory, &balance)) return -1;
    return balance;
}

// The game's own local-player balance getters, int64 (): each loads the local CPed* (RVA 0x0AB56E38),
// takes INV_GET(ped+0x9C) and tail-calls the balance worker with its account (source: KillianG/gta6-mod-sdk,
// eyyun/Cron - bank getter rose by exactly the added amount in game). Prologue checked byte by byte; the
// displacement in bytes 7..10 must point at kRvaLocalPed.
struct BalanceGetter { const char* name; uint64_t rva; };
constexpr BalanceGetter kBalanceGetters[] = {
    {"Cash", 0x00B7C9E0}, {"Bank", 0x00B7C910}, {"Stash", 0x00B7C990}, {"Total", 0x00B7CA30}};
constexpr uint8_t kGetterHead[] = {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x05};
constexpr uint8_t kGetterTail[] = {0x48, 0x85, 0xC0, 0x74, 0x17, 0x8B, 0x88, 0x9C, 0x00, 0x00, 0x00, 0xE8};
using BalanceFn = int64_t (*)();
int sehBalance(BalanceFn fn, int64_t* out) {
    __try {
        *out = fn();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}
bool balanceGetterOk(uint64_t base, uint64_t rva) {
    int32_t disp = 0;
    return gameCodeMatches(base + rva, kGetterHead, sizeof(kGetterHead)) &&
           readGame(base + rva + 7, disp) && rva + 11 + static_cast<int64_t>(disp) == vhwallet::kRvaLocalPed &&
           gameCodeMatches(base + rva + 11, kGetterTail, sizeof(kGetterTail));
}

std::string allBalancesText() {
    uint64_t base = 0, inventory = 0;
    const std::string why = localInventory("Balances", base, inventory);  // same build/ped/inventory checks
    if (!why.empty()) return why;
    std::string text = "Balances:";
    for (const auto& g : kBalanceGetters) {
        int64_t value = -1;
        char b[64];
        if (!balanceGetterOk(base, g.rva)) snprintf(b, sizeof(b), " %s code differs;", g.name);
        else if (const int fault = sehBalance(reinterpret_cast<BalanceFn>(base + g.rva), &value))
            snprintf(b, sizeof(b), " %s fault 0x%08X;", g.name, static_cast<unsigned>(fault));
        else snprintf(b, sizeof(b), " %s $%lld;", g.name, static_cast<long long>(value));
        text += b;
    }
    if (!text.empty() && text.back() == ';') text.pop_back();
    logForNotify(text);
    return text;
}

// Cash through the game's own getter (second, independent reader next to the inventory balance), -1 if not readable.
int64_t readCashGetter(uint64_t base) {
    int64_t value = -1;
    if (!balanceGetterOk(base, kBalanceGetters[0].rva)) return -1;
    if (sehBalance(reinterpret_cast<BalanceFn>(base + kBalanceGetters[0].rva), &value)) return -1;
    return value;
}

// ---- Bank deposit [Lab] ----------------------------------------------------------------------------------
// Round 31 (2026-12-16): the money is paid in by the game's own transaction, the steps its pay function 0x011FC930
// takes itself (0x02EC47E0, read in the 1.0.2.1 executable), with the bank's currency definition given to the slot
// search. Up to round 30 the account's number was written directly; that only changed what is shown: the game then
// refuses purchases from the account, the cash machine and transfers until the save is loaded again. Method and call
// details: ACDevkit/Kerosene src/wallet.cpp (MIT; realKarasu's PR #98, Storm's PR #125). The game finds the account's
// money slots itself and says how much fits, so nothing goes past the limit of the current story chapter.
// This changes the save: there is no reverse booking. No HUD message is posted (it doubled the bank in Kerosene).
namespace vhgaragegame { std::string backUpSaves(std::string* where, const wchar_t* what = L"garage"); }
int bodyWho();
namespace vhbank {
constexpr uint32_t kBucketBank = 0x545AA73Au;  // PATHSET_PLAYER_CURRENCY_BANK (VISE)
constexpr uint32_t kPayReason = 0xBC9403C8u;   // the reason the game files a cash credit under
constexpr uint64_t kRvaReady = 0x00129270, kRvaCurrencyDef = 0x03338D40, kRvaNewTransaction = 0x02EC2410,
                   kRvaFindSlots = 0x008F8C70, kRvaMakeChange = 0x02EBA520, kRvaAddChange = 0x015A4F20,
                   kRvaFreeChange = 0x00BFE920, kRvaCommit = 0x00DAABA0, kRvaFree = 0x04D9C130,
                   kRvaNoItemId = 0x0ABB6900, kRvaBankGetter = 0x00B7C910;
constexpr uint64_t kTxChangesOff = 0x16C;  // transaction -> how many changes it holds
constexpr uint32_t kSlotSize = 0x38, kMaxSlots = 64;
constexpr int64_t kBankCap = 2000000;  // "Checking allows up to $2M" (shamair28/Victory-LowVRAM trainer note)
struct Sig { uint64_t rva; uint8_t b[12]; };
constexpr Sig kSigs[] = {
    {kRvaReady, {0x48, 0x89, 0xD0, 0x48, 0x85, 0xD2, 0x74, 0x0A, 0x89, 0xCA, 0x48, 0x89}},
    {kRvaCurrencyDef, {0x56, 0x48, 0x8B, 0x05, 0x58, 0xE8, 0x87, 0x07, 0x48, 0x85, 0xC0, 0x74}},
    {kRvaNewTransaction, {0x48, 0x83, 0xEC, 0x28, 0x89, 0xD0, 0x48, 0x8D, 0x54, 0x24, 0x27, 0x44}},
    {kRvaFindSlots, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81}},
    {kRvaMakeChange, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x48}},
    {kRvaAddChange, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00}},
    {kRvaFreeChange, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48}},
    {kRvaCommit, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6, 0x49, 0x8B}},
    {kRvaFree, {0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
};
// The list the slot search fills: it starts on its own four slots and moves to the game's heap when there are more.
struct alignas(16) SlotList { uint32_t capacity, count; uint8_t* data; uint8_t own[4 * kSlotSize]; };
static_assert(offsetof(SlotList, data) == 0x08 && offsetof(SlotList, own) == 0x10, "slot list layout");
using ReadyFn = uint32_t (*)(uint32_t id, uint64_t storage);
using CurrencyDefFn = void* (*)(uint32_t bucket);
using NewTransactionFn = uint64_t (*)(uint64_t query, uint32_t reason, uint8_t flags, uint32_t zero);
using FindSlotsFn = uint8_t (*)(uint64_t query, uint32_t item, int64_t amount, SlotList* out, void* definition, void* none);
using MakeChangeFn = void (*)(void* change, uint32_t item, int64_t amount, const uint8_t* slot, uint32_t slotId, uint8_t zero,
                              uint32_t reason, const uint8_t* id, uint64_t none, uint8_t one);
using AddChangeFn = void (*)(uint64_t tx, void* change, uint8_t flags);
using FreeChangeFn = void (*)(void* change);
using CommitFn = void (*)(uint64_t query, uint32_t* transaction, uint64_t* tx);
using FreeFn = void (*)(void* p);
using DeleteTransactionFn = void (*)(uint64_t tx, uint32_t freeIt);

enum Result { kTaken = 0, kNotReady = 1, kRefused = 2, kFault = 3, kFull = 4 };
// `fits`: how much of `amount` the account has room for; that is what is paid in. No C++ objects in this frame.
int sehPay(uint64_t base, uint64_t inventory, uint64_t query, int64_t amount, int64_t* fits, uint32_t* slotCount) {
    *fits = 0;
    *slotCount = 0;
    __try {
        if (!reinterpret_cast<ReadyFn>(base + kRvaReady)(*reinterpret_cast<const uint32_t*>(inventory + 0x0C),
                                                         *reinterpret_cast<const uint64_t*>(inventory + 0x10)))
            return kNotReady;
        void* def = reinterpret_cast<CurrencyDefFn>(base + kRvaCurrencyDef)(kBucketBank);
        if (!def) return kRefused;
        const uint32_t none = *reinterpret_cast<const uint32_t*>(base + vhwallet::kRvaTxnNone);
        uint32_t transaction = none;
        uint64_t tx = reinterpret_cast<NewTransactionFn>(base + kRvaNewTransaction)(query, kPayReason, 0, 0);
        if (!tx) return kRefused;
        SlotList slots;
        slots.capacity = 4;
        slots.count = 0;
        slots.data = slots.own;
        const bool found = reinterpret_cast<FindSlotsFn>(base + kRvaFindSlots)(query, vhwallet::kCurrencyCash, amount, &slots,
                                                                              def, nullptr) != 0;
        *slotCount = slots.count;
        for (uint32_t k = 0; found && slots.data && k < slots.count && k < kMaxSlots; ++k) {
            const uint8_t* slot = slots.data + k * kSlotSize;
            const uint32_t slotId = *reinterpret_cast<const uint32_t*>(slot + 0x30);
            const int64_t room = *reinterpret_cast<const int64_t*>(slot + 0x20);
            const int64_t part = room < amount - *fits ? room : amount - *fits;
            if (!slotId || !*reinterpret_cast<const uint64_t*>(slot) || !*reinterpret_cast<const uint64_t*>(slot + 8) ||
                part <= 0)
                continue;
            alignas(16) uint8_t change[0x200];
            alignas(16) uint8_t id[16];
            memset(change, 0, sizeof(change));
            memcpy(id, reinterpret_cast<const void*>(base + kRvaNoItemId), sizeof(id));
            reinterpret_cast<MakeChangeFn>(base + kRvaMakeChange)(change, vhwallet::kCurrencyCash, part, slot, slotId, 0,
                                                                  kPayReason, id, 0, 1);
            reinterpret_cast<AddChangeFn>(base + kRvaAddChange)(tx, change, 0);
            reinterpret_cast<FreeChangeFn>(base + kRvaFreeChange)(change);
            *fits += part;
        }
        if (*reinterpret_cast<const uint32_t*>(tx + kTxChangesOff))
            reinterpret_cast<CommitFn>(base + kRvaCommit)(query, &transaction, &tx);  // the game owns it from here
        else
            (*reinterpret_cast<DeleteTransactionFn**>(tx))[3](tx, 1);
        if (slots.data && slots.data != slots.own) reinterpret_cast<FreeFn>(base + kRvaFree)(slots.data);
        if (transaction != none) return kTaken;
        return found && slots.count && !*fits ? kFull : kRefused;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kFault;
    }
}
}  // namespace vhbank

struct { int64_t amount = 0; ULONGLONG until = 0; } g_bankConfirm;
struct { int64_t before = 0, paid = 0, asked = 0; ULONGLONG until = 0, next = 0; } g_bankBooking;  // until != 0: being checked
bool g_bankFaulted = false, g_bankSaved = false;

void bankDeposit(int64_t amount) {
    using namespace vhbank;
    const ULONGLONG now = GetTickCount64();
    if (g_bankConfirm.amount != amount || now > g_bankConfirm.until) {
        g_bankConfirm = {amount, now + 5000};
        return notify("Bank: press again within 5 s to deposit $" + std::to_string(amount) +
                      " - this changes the save, there is no undo");
    }
    g_bankConfirm = {};
    if (g_bankFaulted) return notify("Bank: switched off for this session after a fault (see the ViceHook log)");
    if (g_bankBooking.until) return notify("Bank: the last deposit is still being checked - try again in a few seconds");
    if (bodyWho() < 0) return notify("Bank: only as Jason or Lucia (not in a borrowed body)");
    uint64_t base = 0, inventory = 0, query = 0;
    const std::string why = localInventory("Bank", base, inventory);  // build, code bytes, live local ped, inventory
    if (!why.empty()) return notify(why);
    for (const Sig& sg : kSigs)
        if (!gameCodeMatches(base + sg.rva, sg.b, sizeof(sg.b))) {
            char b[96];
            snprintf(b, sizeof(b), "Bank: game code at RVA %08llX differs - nothing changed", static_cast<unsigned long long>(sg.rva));
            return notify(b);
        }
    if (!balanceGetterOk(base, kRvaBankGetter)) return notify("Bank: bank getter code differs - nothing changed");
    if (!readGame(inventory + vhwallet::kInventoryInnerOffset, query) || !vhwallet::plausiblePointer(query))
        return notify("Bank: player inventory not available (load a save first)");
    int64_t before = -1;
    if (sehBalance(reinterpret_cast<BalanceFn>(base + kRvaBankGetter), &before) || before < 0)
        return notify("Bank: balance not readable - nothing changed");
    const int64_t asked = std::min(amount, kBankCap - before);
    if (asked <= 0) return notify("Bank: full - the account already holds the most it can ($2,000,000)");
    if (!g_bankSaved) {  // once per session, before the first deposit
        std::string folder;
        const std::string failed = vhgaragegame::backUpSaves(&folder, L"bank");
        if (!failed.empty()) return notify("Bank: " + failed);
        g_bankSaved = true;
        logLine(("ViceMenu: bank: saves copied to " + folder).c_str());
    }
    logLine(("ViceMenu: before: " + allBalancesText()).c_str());
    int64_t fits = 0;
    uint32_t slots = 0;
    const int result = sehPay(base, inventory, query, asked, &fits, &slots);
    char b[240];
    snprintf(b, sizeof(b), "ViceMenu: bank deposit: asked $%lld, fits $%lld, %u money slot(s), result %d "
             "(0 taken, 1 not ready, 2 refused, 3 fault, 4 full), bank before $%lld",
             static_cast<long long>(amount), static_cast<long long>(fits), slots, result, static_cast<long long>(before));
    logLine(b);
    switch (result) {
        case kNotReady: return notify("Bank: inventory not ready - nothing changed, try again in a moment");
        case kRefused: return notify("Bank: the game did not take the deposit - nothing changed");
        case kFull: return notify("Bank: the account is full for now - its limit grows with the story; nothing changed");
        case kFault:
            g_bankFaulted = true;
            return notify("Bank: the game's transaction faulted - switched off for this session; do not save, load your save");
        default: break;
    }
    g_bankBooking = {before, fits, amount, GetTickCount64() + 5000, 0};
    notify("Bank: deposit handed to the game - checking the balance...");
}

// The game books a transaction a moment later: read the bank back until the money is there, 5 s at most.
void tickBankBooking() {
    const ULONGLONG now = GetTickCount64();
    if (!g_bankBooking.until || now < g_bankBooking.next) return;
    g_bankBooking.next = now + 200;
    uint64_t base = 0, inventory = 0;
    int64_t bank = -1;
    if (localInventory("Bank", base, inventory).empty() && balanceGetterOk(base, vhbank::kRvaBankGetter))
        if (sehBalance(reinterpret_cast<BalanceFn>(base + vhbank::kRvaBankGetter), &bank)) bank = -1;
    const bool booked = bank >= g_bankBooking.before + g_bankBooking.paid;
    if (!booked && now < g_bankBooking.until) return;
    char b[260];
    if (booked)
        snprintf(b, sizeof(b), "Bank: $%lld -> $%lld - booked by the game%s. Save the game to keep it.",
                 static_cast<long long>(g_bankBooking.before), static_cast<long long>(bank),
                 g_bankBooking.paid < g_bankBooking.asked ? " (only what still fitted into the account)" : "");
    else
        snprintf(b, sizeof(b), "Bank: the game took $%lld, but the balance reads $%lld (was $%lld) - check the bank app before you save",
                 static_cast<long long>(g_bankBooking.paid), static_cast<long long>(bank), static_cast<long long>(g_bankBooking.before));
    g_bankBooking.until = 0;
    logLine(("ViceMenu: after:  " + allBalancesText()).c_str());
    notify(b);
}

// Confirm dialog accepted: that was the first press, so the deposit runs now (same checks as above).
// "My own amount": the digits count; $ , . and spaces are ignored. Nothing is paid in here.
void askBankAmount() {
    startTextEdit(CASH_P, "Bank amount", [](std::string text) {
        int64_t value = 0;
        for (const char c : text)
            if (c >= '0' && c <= '9' && value <= vhbank::kBankCap) value = value * 10 + (c - '0');
        if (value < 1) return notify("Bank amount: no number typed");
        g_bankOwnAmount = std::min<int64_t>(value, vhbank::kBankCap);
        notify("Bank amount: $" + std::to_string(g_bankOwnAmount) + " - now press Deposit to bank");
    }, nullptr);
    notify("Bank amount: type the number, Enter keeps it, Esc cancels");
}
void bankDepositConfirmed(int64_t amount) {
    if (amount <= 0) return askBankAmount();
    g_bankConfirm = {amount, GetTickCount64() + 5000};
    bankDeposit(amount);
}

// ---- Entity pool inspector (read only) ---------------------------------------------------------------------
// Pool globals of build 1794606036 (KillianG/gta6-mod-sdk pools; checked: the load sites below resolve exactly to
// these globals in larp-image-b99f876b74d4a77f.dll). Pool header: +0x00 storage, +0x08 slot size, +0x0C slot count,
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
    logLine(("ViceMenu: " + text).c_str());
    return text;
}

std::string walletBalanceText() {
    uint64_t base = 0, inventory = 0;
    const std::string why = localInventory("Wallet", base, inventory);
    if (!why.empty()) return why;
    const int64_t balance = readWalletBalance(base, inventory);
    if (balance < 0) return "Wallet: balance not readable (code differs or the call faulted)";
    const std::string text = "Wallet balance: $" + std::to_string(balance);
    logForNotify(text);
    return text;
}

// Single weapon through the game's own inventory request (gta6master's method, [Lab]). Ownership is
// polled with HAS_PED_GOT_WEAPON for 5 s; the result comes as a notification.
struct { Hash weapon = 0; ULONGLONG until = 0, nextCheck = 0; std::string name; } g_weaponGive;

void giveWeapon(Hash weapon, const char* name) {
    using namespace vhwallet;
    if (!g_labsEnabled) return notify("Weapon: turn on SETTINGS > Labs > Experimental features first");
    if (g_weaponGive.weapon) return notify("Weapon: still waiting for the last request");
    if (!WEAPON::IS_WEAPON_VALID(weapon)) return notify("Weapon: hash is not valid on this game build");
    const Ped player = me();
    if (playerHasWeapon(player, weapon))
        return notify(std::string("Weapon: you already own ") + name + " - use EQUIP IF OWNED");
    uint64_t base = 0, inventory = 0;
    const std::string why = localInventory("Weapon", base, inventory);
    if (!why.empty()) return notify(why);
    if (!gameCodeMatches(base + kRvaWeaponSubmit, kWeaponSubmitBytes, sizeof(kWeaponSubmitBytes)))
        return notify("Weapon: game code differs from build 1794606036 - nothing called");
    uint32_t txnNone = 0;
    if (!readGame(base + kRvaTxnNone, txnNone)) return notify("Weapon: game value not readable");
    WeaponRequest request;
    request.weapon = weapon;
    request.ammo = kWeaponAmmo;
    alignas(16) uint64_t callbacks[13] = {};  // empty callback storage, as gta6master passes it
    uint32_t txn = txnNone;
    const int fault = sehWeaponSubmit(reinterpret_cast<WeaponSubmitFn>(base + kRvaWeaponSubmit),
                                      inventory + kInventoryWeaponOffset, &txn, &request, callbacks);
    char b[192];
    if (fault) {
        snprintf(b, sizeof(b), "Weapon: request faulted (0x%08X)", static_cast<unsigned>(fault));
    } else if (txn == txnNone) {
        snprintf(b, sizeof(b), "Weapon: the inventory rejected %s (no transaction)", name);
    } else {
        snprintf(b, sizeof(b), "Weapon: %s requested (txn 0x%08X), checking ownership...", name, static_cast<unsigned>(txn));
        g_weaponGive.weapon = weapon;
        g_weaponGive.name = name;
        g_weaponGive.until = GetTickCount64() + 5000;
        g_weaponGive.nextCheck = 0;
    }
    notify(b);
}

void tickWeaponGive() {
    if (!g_weaponGive.weapon) return;
    const ULONGLONG now = GetTickCount64();
    if (now < g_weaponGive.nextCheck) return;
    g_weaponGive.nextCheck = now + 250;
    const bool owned = playerHasWeapon(me(), g_weaponGive.weapon);
    if (!owned && now < g_weaponGive.until) return;
    const std::string text = owned ? "Weapon: " + g_weaponGive.name + " is in your inventory"
                                   : "Weapon: " + g_weaponGive.name + " did not arrive within 5 s";
    notify(text);
    g_weaponGive = {};
}

// ---- Explorer: read game tables (copies only) and match hashes against names ----
// Known weather names plus guesses; a name is only shown when its joaat hash is in the game's list.
const char* kWeatherNameGuesses[] = {
    // Names from the game's weather.xml as listed by ACDevkit/Kerosene (MIT, same build, runtime dump);
    // then older guesses (GTA V names such as snow/xmas/blizzard do not exist in 1.0.2.1).
    "am_highpressure", "am_highpressure_cool", "am_clear", "am_clear_cool", "am_sunny", "am_scattered_clouds", "am_clouds", "am_mixed", "am_mixed_heavy", "am_overcast_light", "am_overcast_bright", "am_overcast", "am_haze", "am_haze_cool", "am_veryhaze", "am_misty", "am_patchymist", "am_fog", "am_veryfoggy", "am_seafog", "am_drizzle", "am_shower", "am_heavyshowera", "am_heavyshowerb", "am_rain", "am_heavyrain", "am_convection", "am_thunder", "am_thunder_lightning", "am_thunder_storm", "am_tropical_storm", "am_hurricane", "sandstorm", "highpressure", "sunny", "misty", "fog", "clouds", "overcastdark", "drizzle", "rain", "thunder", "thunderstorm", "hurricane", "shower", "am_highpressure_w", "am_highpressure_cooln_w", "am_clear_w", "am_clear_cooln_w", "am_sunny_w", "am_mixed_w", "am_misty_w", "am_patchymist_w", "am_fog_w", "am_veryfoggy_w", "am_overcast_bright_w", "am_scattered_clouds_w", "am_drizzle_w", "am_shower_w", "am_convection_w", "am_seafog_w", "am_highpressure_sp", "am_highpressure_cooln_sp", "am_clear_sp", "am_sunny_sp", "am_scattered_clouds_sp", "am_mixed_sp", "am_overcast_bright_sp", "am_clouds_sp", "am_drizzle_sp", "am_rain_sp", "am_heavyrain_sp", "am_shower_sp", "am_shower_clear_sp", "am_shower_mixed_sp", "am_shower_mixedh_sp", "am_shower_thin_sp", "am_shower_thick_sp", "am_convection_sp", "am_misty_sp", "am_patchymist_sp", "am_fog_sp", "am_veryfoggy_sp", "am_seafog_sp", "am_highpressure_su", "am_clear_su", "am_sunny_su", "am_clear_cool_su", "am_scattered_clouds_su", "am_scattered_cool_clouds_su", "am_clouds_su", "am_haze_su", "am_haze_cool_su", "am_veryhaze_su", "am_mixed_su", "am_mixed_cool_su", "am_mixed_heavy_su", "am_overcast_bright_su", "am_overcast_bright_cool_su", "am_overcast_su", "am_rain_su", "am_heavyrain_su", "am_shower_su", "am_shower_clear_su", "am_shower_mixed_su", "am_shower_mixedh_su", "am_shower_thin_su", "am_shower_thick_su", "am_heavyshowera_su", "am_heavyshowerb_su", "am_drizzle_su", "am_thunder_su", "am_thunder_thick_su", "am_thunder_lightning_su", "am_thunder_storm_su", "am_tropical_storm_su", "am_convection_su", "am_highpressure_au", "am_clear_au", "am_clear_cool_au", "am_sunny_au", "am_scattered_clouds_au", "am_scattered_clouds_cool_au", "am_clouds_au", "am_mixed_au", "am_mixed_heavy_au", "am_haze_au", "am_overcast_bright_au", "am_overcast_au", "am_rain_au", "am_heavyrain_au", "am_shower_au", "am_shower_clear_au", "am_shower_mixed_au", "am_shower_mixedh_au", "am_shower_thin_au", "am_shower_thick_au", "am_heavyshowera_au", "am_heavyshowerb_au", "am_drizzle_au", "am_thunder_au", "am_thunder_thick_au", "am_thunder_lightning_au", "am_thunder_storm_au", "am_tropical_storm_au", "am_hurricane_au", "am_misty_au", "am_patchymist_au", "am_fog_au", "am_veryfoggy_au", "am_convection_au", "am_seafog_au", "am_mission_stealsafe", "am_mission_confront", "am_mission_escort", "am_mission_escortmb", "am_mission_wheelchair", "am_mission_launchparty", "am_mission_penthouse", "am_mission_confront02", "am_mission_confront03", "am_mission_kidnap", "am_mission_keyscookout", "am_mission_airportfinale", "am_mission_takendeal", "overcast", "hail", "am_hail", "calibration",
    "clear", "extrasunny", "clearing", "neutral", "snow", "snowlight", "blizzard", "xmas", "halloween", "smog", "foggy", "lowpressure", "heatwave", "am_cloudy", "am_light_rain", "am_storm", "am_snow", "am_smog", "am_wind", "am_windy", "am_heatwave", "am_lowpressure", "am_lightning", "tropical_storm", "hurricane_eye", "mixed", "heavyrain", "lightrain", "storm", "haze", "windy", "cloudy", "partly_cloudy", "am_partly_cloudy"};
std::vector<std::string> g_nameGuesses;  // ViceHook_NameGuesses.txt
std::unordered_map<Hash, size_t> g_guessByHash;  // joaat(guess) -> index: one hash per guess, once per load

std::string loadNameGuesses() {
    g_nameGuesses.clear();
    std::ifstream in(moduleDirectory() / "ViceHook_NameGuesses.txt");
    if (!in) return "Explorer: no ViceHook_NameGuesses.txt beside ViceMenu.asi (optional, one name per line)";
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
    logLine(("ViceMenu: explorer: the game's weather list (" + std::to_string(g_gameWeathers.size()) + " types)" + lines).c_str());
    for (Item& item : g_pages[WEATHER_P].items)
        if (item.value == &g_gameWeatherIndex) item.options = options.empty() ? std::vector<std::string>{"(empty)"} : options;
    g_gameWeatherIndex = 0;
    return "Explorer: " + std::to_string(g_gameWeathers.size()) + " weather types in the game, " + std::to_string(named) +
           " named - list in the ViceHook log (ViceLogs) and WORLD > Time & weather > Game weather list";
}

// ---- Story status: relationship (Jason & Lucia) and criminal status per protagonist ----
// Natives and values as the cheat table (FearLess "GTA VI (Victory)") calls them; oakboat/gta6master
// uses the same natives and the same 2/4/5/7 tier mapping. Reading is passive; setting is confirmed in game (risky, asks first).
//   0x079CC8ACD422F8FD()            -> relationship tier 0..3
//   0x3F29BC097139E9E0(tier 0..3)   set relationship tier
//   0x6FD083FFCF8D1155(character)   -> temperament tier: 2,4,5,7 = Psycho..Professional, 6 = not found
//   0xDBC5FD94E329B1B7(character)   -> temperament score (float)
//   0x4FA3A918D3A62600(character, score)
//   0xB99BA0E3611EFFBB(character, 0)  called first by the table on every apply
const char* kRelationshipTiers[] = {"1/4 Running on Empty", "2/4", "3/4", "4/4 Hot Together"};
const char* kCriminalTiers[] = {"1/4 Psycho", "2/4", "3/4", "4/4 Professional"};
constexpr int kCriminalGameTier[] = {2, 4, 5, 7};
constexpr int kTemperamentNotFound = 6;
struct StoryCharacter { const char* name; Hash hashes[2]; };
// The table tries the first hash, then the second; which one answers depends on the save.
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
    if (g_pages.size() <= STORY_P || g_pages[STORY_P].items.size() <= kStoryCrimRow[1]) return;
    auto& items = g_pages[STORY_P].items;
    items[kStoryRelRow].label = std::string("Relationship now: ") +
                                (g_story.relationship >= 0 ? kRelationshipTiers[g_story.relationship] : "unknown (Refresh)");
    for (int c = 0; c < 2; ++c) {
        std::string value;
        if (g_story.criminal[c] >= 0) value = kCriminalTiers[g_story.criminal[c]];
        else if (g_story.rawTier[c] == kTemperamentNotFound) value = "not found in this save";
        else if (g_story.rawTier[c]) value = "game value " + std::to_string(g_story.rawTier[c]);
        else value = "unknown (Refresh)";
        items[kStoryCrimRow[c]].label = std::string(kStoryCharacters[c].name) + " criminal status now: " + value;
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

// One-time set, as the table's apply: reset call, then temperament score until the tier matches.
// Psycho/Professional try +-100 and +-1000; the middle tiers search the score range [-1000, 1000]
// (14 steps for each edge, then the middle of the band). No match: the old score is written back.
bool storyApplyCriminal(Hash hash, int target) {
    const int wantTier = kCriminalGameTier[target];
    PLAYER::_0xB99BA0E3611EFFBB(static_cast<int>(hash), 0);
    if (PLAYER::_0x6FD083FFCF8D1155(hash) == wantTier) return true;
    const float oldScore = PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(hash));
    auto trySet = [&](float score) {
        PLAYER::_0x4FA3A918D3A62600(hash, score);
        return PLAYER::_0x6FD083FFCF8D1155(hash);
    };
    bool ok = false;
    if (target == 0) {
        ok = trySet(-100.f) == wantTier || trySet(-1000.f) == wantTier;
    } else if (target == 3) {
        ok = trySet(100.f) == wantTier || trySet(1000.f) == wantTier;
    } else {
        float lo = -1000.f, hi = 1000.f;  // lowest score that reaches the tier
        for (int i = 0; i < 14; ++i) {
            const float mid = (lo + hi) * 0.5f;
            (trySet(mid) >= wantTier ? hi : lo) = mid;
        }
        const float bandLow = hi;
        lo = bandLow;
        hi = 1000.f;  // highest score that stays in the tier
        for (int i = 0; i < 14; ++i) {
            const float mid = (lo + hi) * 0.5f;
            (trySet(mid) > wantTier ? hi : lo) = mid;
        }
        ok = trySet((bandLow + lo) * 0.5f) == wantTier;
    }
    if (!ok) PLAYER::_0x4FA3A918D3A62600(hash, oldScore);
    return ok;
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
        Item i;
        i.label = std::move(label);  // plain row: click selects it, nothing to run
        i.description = std::move(d);
        return i;
    };
    const std::string readNote = "Read with the game's own getter when you press Refresh (no polling).";
    g_pages[STORY_P] = {"Story & Relationships", {
        info("Relationship now: unknown (Refresh)", "Jason & Lucia relationship tier, native 0x079CC8ACD422F8FD(). " + readNote),
        described(choice("Relationship target", &g_relTarget, rel), "Tier for the row below."),
        risky(confirmed(described(action("Set relationship once", [] { storySetRelationship(); }),
            "0x3F29BC097139E9E0(tier 0..3) once, as the cheat table does, then read back after 0.5 s. gta6master "
            "reports the game can block this setter; the read-back tells. Changes the save's story state: back it up. Confirmed in game 2026-12-08."),
            "Set the relationship tier now? This changes the save's story state."),
            "Jason and Lucia's relationship is story state: dialogue and later missions may play differently."),
        info("Jason criminal status now: unknown (Refresh)", "Temperament tier 0x6FD083FFCF8D1155(character): game value "
             "2/4/5/7 = Psycho..Professional, 6 = character not in this save. " + readNote),
        described(choice("Jason target", &g_crimTarget[0], crim), "Status for the row below."),
        risky(confirmed(described(action("Set Jason criminal status once", [] { storySetCriminal(0); }),
            "As the cheat table: 0xB99BA0E3611EFFBB(character, 0), then temperament score 0x4FA3A918D3A62600 until "
            "the tier reads back as wanted; otherwise the old score is written back. Changes the save: back it up. Confirmed in game 2026-12-08."),
            "Set Jason's criminal status now? This changes the save."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it."),
        info("Lucia criminal status now: unknown (Refresh)", "Same getter as Jason, Lucia's character hash. " + readNote),
        described(choice("Lucia target", &g_crimTarget[1], crim), "Status for the row below."),
        risky(confirmed(described(action("Set Lucia criminal status once", [] { storySetCriminal(1); }),
            "Same as Jason, with Lucia's character hash. Changes the save: back it up. Confirmed in game 2026-12-08."),
            "Set Lucia's criminal status now? This changes the save."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it."),
        described(action("Refresh current status", [] { notify(storyRefresh()); }),
                  "Reads relationship and both criminal statuses now; the raw values go to the ViceHook log (ViceLogs)."),
        risky(described(toggle("Hold both criminal statuses at the targets", &g_crimHold, [](bool on) { if (!on) criminalHoldRelease(); }),
            "Every 3 s: when a character's status differs from its target above, or its condition is cracked or "
            "irredeemable (0x8E7E5529D775CC9F), the same apply as the Set rows runs. The first change keeps the old "
            "score and condition; OFF writes them back. Riptide's Keep Professional Profile (WorldSmith's research). "
            "Confirmed in game 2026-12-11."),
            "The criminal status is story state: dialogue, contacts and later missions may react to it.",
            "Hold the criminal statuses now? This changes the save while it is ON."),
        risky(lab(toggle("Freeze mission timers", &g_freezeTimers, [](bool on) {
                if (!setScriptClockFrozen(on ? TRUE : FALSE)) {
                    g_freezeTimers = false;
                    return notify("Freeze mission timers: this ViceHook.dll cannot freeze the clock (update it)");
                }
                notify(on ? "Mission timers frozen" : "Mission timers run again (no time is caught up)");
            }),
            "ViceHook stops GET_GAME_TIMER for the game's scripts: mission countdowns compare a start time with this "
            "clock, so they stand still. The menu keeps the real clock. OFF lets the clock go on from where it stopped, "
            "so no countdown jumps ahead. Missions that count frame times themselves are not stopped."),
            "Every game script sees the stopped clock while this is ON: phone, cutscene waits, police and AI timers can "
            "hang until you switch it OFF.",
            "Freeze the clock of all game scripts? Things that wait for time may hang until you switch it OFF."),
        risky(lab(action("Force mission fail", [] { forceMissionFail(); }),
            "God mode, Zero damage and Full damage proofs go OFF, then SET_ENTITY_HEALTH(you, 0). In a mission the game's "
            "own fail and retry screen follows; outside one it is an ordinary death. Cookie Trainer's Mission Fail."),
            "Your character dies: outside a mission the game takes its usual hospital fee.",
            "Kill your character now to fail the mission?"),
    }};
}

// Read-only probe: named weather/clock getters plus unnamed zero-argument getters that sit next to the
// weather code in the handler table (position only hints at meaning). Everything goes to the ViceHook log (ViceLogs).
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
    logLine((std::string("ViceMenu: ") + b).c_str());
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
    if (!g_noScreenEffects || g_visionMode || g_labs.nightVision) return;
    const int index = GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX();
    if (index != g_noFxLastIndex) {
        g_noFxLastIndex = index;
        logLine(("ViceMenu: screen effects off: timecycle modifier index " + std::to_string(index) +
                 (index >= 0 ? " (cleared)" : " (none set)")).c_str());
    }
    if (index >= 0) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    GRAPHICS::ANIMPOSTFX_STOP_ALL();
}

void applyGameWeather() {
    if (g_gameWeathers.empty()) return notify("Read the game's weather list first (RESEARCH > Explorer)");
    const Hash hash = g_gameWeathers[static_cast<size_t>(std::clamp(g_gameWeatherIndex, 0, static_cast<int>(g_gameWeathers.size()) - 1))];
    // (hash, now, persist, 0, 0.0, flags 2 = clouds at once, 0): the call ACDevkit/Kerosene verified on this
    // build for types outside the current weather cycle; the older call only works inside the cycle.
    MISC::SET_WEATHER_TYPE(hash, TRUE, TRUE, FALSE, 0.0f, 2, FALSE);
    char b[64];
    snprintf(b, sizeof(b), "Weather set to 0x%08X", hash);
    notify(b);
}

// Adds `requested` (clamped to 1 .. 10,000,000, then to what fits under the $20,000 wallet) CURRENCY_CASH to the local player's inventory.
// Every value is copied and checked first; any mismatch returns a message and calls nothing.
// The game books an inventory add a moment later (log 2026-12-09: +$10,000 read $3,424 -> $3,424 at once, the
// money arrived; the next add then read $0 and would have gone past the $20,000 wallet). So: one booking at a
// time, the balance read back after 1.5 s, and nothing added while the two balance readers disagree.
struct { ULONGLONG due = 0, until = 0; int64_t before = 0, amount = 0; } g_walletBooking;

void tickWalletBooking() {
    if (!g_walletBooking.due || GetTickCount64() < g_walletBooking.due) return;
    uint64_t base = 0, inventory = 0;
    std::string text;
    if (!localInventory("Wallet", base, inventory).empty()) {
        text = "Wallet: balance not readable after the booking - check the wallet in game";
    } else {
        const int64_t wallet = readWalletBalance(base, inventory), cash = readCashGetter(base);
        char b[200];
        snprintf(b, sizeof(b), "Wallet: balance now $%lld (game getter $%lld; was $%lld, %s$%lld requested)%s",
                 static_cast<long long>(wallet), static_cast<long long>(cash), static_cast<long long>(g_walletBooking.before),
                 g_walletBooking.amount < 0 ? "-" : "+", static_cast<long long>(std::llabs(g_walletBooking.amount)),
                 wallet == g_walletBooking.before + g_walletBooking.amount ? " - booked" : " - check the wallet in game");
        text = b;
    }
    g_walletBooking.due = 0;  // `until` keeps the lock a little longer
    notify(text);
}

std::string walletAddCash(int64_t requested) {
    using namespace vhwallet;
    if (g_walletBooking.until && GetTickCount64() < g_walletBooking.until)
        return "Wallet: the last booking is still being processed - try again in a few seconds";
    uint64_t base = 0, inventory = 0;
    {
        const std::string why = localInventory("Wallet", base, inventory);
        if (!why.empty()) return why;
    }
    if (!gameCodeMatches(base + kRvaInvAddItems, kInvAddItemsBytes, sizeof(kInvAddItemsBytes)))
        return "Wallet: game code differs from build 1794606036 - nothing called";
    const int64_t before = readWalletBalance(base, inventory);
    const int64_t cashGetter = readCashGetter(base);
    if (before >= 0 && cashGetter >= 0 && cashGetter != before) {
        char d[160];
        snprintf(d, sizeof(d), "Wallet: balance reads disagree (inventory $%lld, game getter $%lld) - nothing added, try again shortly",
                 static_cast<long long>(before), static_cast<long long>(cashGetter));
        return d;
    }

    uint64_t inner = 0;
    if (!readGame(inventory + kInventoryInnerOffset, inner) || !plausiblePointer(inner))
        return "Wallet: player inventory not available (load a save first)";
    AddResult result{};
    if (!readGame(base + kRvaTxnNone, result.txn)) return "Wallet: game value not readable";
    const uint32_t txnNone = result.txn;
    // The wallet is one $20,000 money box (slotid_currency_cash_20000; NotHGM/save-garage: "Cash goes up to $20,000",
    // more is cut back when the save loads). Read the balance first and never add past it.
    constexpr int64_t kWalletCap = 20000;
    if (before < 0) return "Wallet: balance not readable - nothing added";
    if (before >= kWalletCap) return "Wallet: full ($20,000 is the game's wallet limit) - nothing added";
    const int64_t amount = std::min<int64_t>(clampAmount(requested), kWalletCap - before);
    if (amount <= 0) return "Wallet: amount must be above $0";

    const int fault = sehInvAddCash(reinterpret_cast<InvAddItemsFn>(base + kRvaInvAddItems), inner, &result,
                                    static_cast<uint64_t>(amount));
    char balance[96] = "";
    if (!fault) {
        snprintf(balance, sizeof(balance), "; balance was $%lld, read back in 1.5 s", static_cast<long long>(before));
        const ULONGLONG now = GetTickCount64();
        g_walletBooking.due = now + 1500;
        g_walletBooking.until = now + 4000;
        g_walletBooking.before = before;
        g_walletBooking.amount = amount;
    }
    char b[256];
    if (fault)
        snprintf(b, sizeof(b), "Wallet: adding cash faulted (0x%08X) - check the wallet", static_cast<unsigned>(fault));
    else
        snprintf(b, sizeof(b), "Wallet: added $%lld cash via inventory (txn 0x%08X%s, flag %u%s)",
                 static_cast<long long>(amount), static_cast<unsigned>(result.txn),
                 result.txn == txnNone ? " = none" : "", static_cast<unsigned>(result.flag), balance);
    logForNotify(b);
    return b;
}

// Cash out of the wallet (2026-12-19, for the built-in mods' purchases): the game's own pay-out, the call it makes when
// it uses up an item, with that reason. Method, address and reason from ViceHook 0.14-0.16's moneyAdd with a negative
// amount (MIT): game+0x11FC840 (transactions = inventory+0x190, u32* transaction, item, i64 amount, reason, flags), it
// takes only five reasons. Code bytes are checked around the one jump that moves; the wallet must hold the amount.
constexpr uint64_t kRvaInvPayOut = 0x011FC840;
constexpr uint32_t kUseUpReason = 0x518E5C1Cu;
constexpr uint8_t kPayOutHead[] = {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x4D, 0x85, 0xC9, 0x0F, 0x84};
constexpr uint8_t kPayOutTail[] = {0x8B, 0xAC, 0x24, 0xA0, 0x00, 0x00, 0x00, 0x44, 0x89, 0xC6, 0x48, 0x89, 0xCF, 0x81, 0xFD};
using PayOutFn = void (*)(uint64_t transactions, uint32_t* transaction, uint32_t item, int64_t amount, uint32_t reason,
                          const uint8_t* flags);
int sehPayOut(PayOutFn fn, uint64_t transactions, uint32_t* transaction, int64_t amount) {
    __try {
        fn(transactions, transaction, vhwallet::kCurrencyCash, amount, kUseUpReason, nullptr);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}

std::string walletTakeCash(int64_t amount) {
    using namespace vhwallet;
    if (amount < 1 || amount > 20000) return "Wallet: an amount from $1 to $20,000";
    if (g_walletBooking.until && GetTickCount64() < g_walletBooking.until)
        return "Wallet: the last booking is still being processed - try again in a few seconds";
    uint64_t base = 0, inventory = 0;
    {
        const std::string why = localInventory("Wallet", base, inventory);
        if (!why.empty()) return why;
    }
    if (!gameCodeMatches(base + kRvaInvPayOut, kPayOutHead, sizeof(kPayOutHead)) ||
        !gameCodeMatches(base + kRvaInvPayOut + 19, kPayOutTail, sizeof(kPayOutTail)))
        return "Wallet: game code differs from build 1794606036 - nothing taken";
    const int64_t before = readWalletBalance(base, inventory);
    const int64_t cashGetter = readCashGetter(base);
    if (before < 0 || (cashGetter >= 0 && cashGetter != before)) return "Wallet: balance not readable right now - nothing taken";
    if (before < amount) return "Wallet: not enough cash ($" + std::to_string(before) + " of $" + std::to_string(amount) + ")";
    uint32_t none = 0;
    if (!readGame(base + kRvaTxnNone, none)) return "Wallet: game value not readable";
    uint32_t transaction = none;
    const int fault = sehPayOut(reinterpret_cast<PayOutFn>(base + kRvaInvPayOut), inventory + 0x190, &transaction, amount);
    char b[200];
    if (fault) snprintf(b, sizeof(b), "Wallet: taking cash faulted (0x%08X) - check the wallet", static_cast<unsigned>(fault));
    else if (transaction == none) snprintf(b, sizeof(b), "Wallet: the game made no transaction - nothing taken");
    else {
        const ULONGLONG now = GetTickCount64();
        g_walletBooking.due = now + 1500;
        g_walletBooking.until = now + 4000;
        g_walletBooking.before = before;
        g_walletBooking.amount = -amount;
        snprintf(b, sizeof(b), "Wallet: took $%lld (transaction 0x%08X; balance was $%lld, read back in 1.5 s)",
                 static_cast<long long>(amount), static_cast<unsigned>(transaction), static_cast<long long>(before));
    }
    logForNotify(b);
    return b;
}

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

// Raw call so the return cells (NativeDB: "no return value", unverified) and the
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
// Template: Cookie Trainer 1.x / Kerosene 0.10 (MIT) NPC Inspector, Riot and Bodyguards - the same natives with the
// same arguments; Freeze, Flee, Attack and Hands up are marked "checked in game" there, the rest is experimental.
// The scan is ours: GET_PED_NEARBY_PEDS through the guarded buffer and the layout the Discovery Logger validated,
// plus one hop (the lists of the people found), because the game's own list holds only about 16 entries.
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
    // Not IS_PED_DEAD_OR_DYING: asked of every person nearby each tick it hung the game (Kerosene's finding), and killed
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
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t most = 3) {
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
std::string personLine(const Ped& p) {
    if (!alivePed(p)) return "Selected: nobody (scan or aim)";
    const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(me(), FALSE));
    char b[160];
    snprintf(b, sizeof(b), "Selected: %s, %.0f m%s", personName(p).c_str(), d, isGuard(p) ? " (bodyguard)" : "");
    return b;
}
bool needPerson() {
    if (alivePed(g_peopleSel)) return true;
    notify("People: select a person first (Scan, Next or the person you aim at)");
    return false;
}
// Commands stick: the person ignores fear events (they come back with Clear tasks).
void holdPerson(const Ped& p) {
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
void peopleSelectAimed() {
    Entity target;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) ||
        !alivePed(target) || PED::IS_PED_A_PLAYER(target) || target == otherCharacter())
        return notify("People: aim at a person (right mouse button), then click this row");
    g_peopleSel = target;
    g_peopleDirty = true;
    notify("Selected " + personName(target));
}
bool deletePerson(Ped p) {
    if (!p.valid() || p == me() || p == otherCharacter()) return false;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    Entity ref = p;  // DELETE_PED takes the address of a reference and clears it
    PED::DELETE_PED(reinterpret_cast<Any>(&ref));
    if (ENTITY::DOES_ENTITY_EXIST(p)) {
        ref = p;
        ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&ref));
    }
    return !ENTITY::DOES_ENTITY_EXIST(p);
}
void crowd(const char* what, const std::function<void(const Ped&)>& f) {
    int n = 0;
    for (const Ped& p : peopleNearby(kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)], 32))
        if (!isGuard(p)) { f(p); ++n; }
    notify(std::string(what) + ": " + std::to_string(n) + " people");
}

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
    const bool peopleShown = rdShowsRowsOf(activePage, PEOPLE_P) || rdShowsRowsOf(activePage, SQUAD_P);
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
    auto info = [](std::string label, std::string d) { Item i; i.label = std::move(label); i.description = std::move(d); return i; };
    auto act = [](std::string label, std::function<void(const Ped&)> f, std::string d) {
        const std::string name = label;
        return described(action(std::move(label), [f, name] {
            if (g_peopleSelectAll) return crowd(name.c_str(), f);  // everyone in the scan radius, never bodyguards
            if (needPerson()) f(g_peopleSel);
        }), std::move(d));
    };
    std::vector<Item> rows;
    rows.push_back(section("Who"));
    rows.push_back(info(g_peopleSelectAll ? std::string("Everyone in the scan radius (") + std::to_string(g_peopleList.size()) + " found)"
                                          : personLine(g_peopleSel),
        "The person the commands below go to."));
    rows.push_back(described(toggle("Select everyone nearby", &g_peopleSelectAll, [](bool on) {
            if (on) peopleScan();
            g_peopleDirty = true;
        }),
        "ON: every command for the selected person goes to everyone in the scan radius instead (at most 32 people, "
        "never you, the other character or your bodyguards) - freeze a whole crowd at once. OFF: back to one person."));
    rows.push_back(described(choice("Scan radius", &g_peopleRadius, {"15 m", "30 m", "60 m", "120 m"}),
        "How far Scan, the crowd actions and Recruit look. Beyond about 20 m the lists of the three nearest people are "
        "read too (the game's own list is short)."));
    rows.push_back(described(action("Scan people near me", [] { peopleScan(); }),
        "GET_PED_NEARBY_PEDS through the guarded buffer (the layout the Discovery Logger uses), nearest first. You, the "
        "other story character and players are never in the list."));
    rows.push_back(described(action("Next person", [] { peopleStep(1); }), "Selects the next person of the scan."));
    rows.push_back(described(action("Previous person", [] { peopleStep(-1); }), "Selects the previous person of the scan."));
    rows.push_back(described(action("Select the person I aim at", [] { peopleSelectAimed(); }),
        "GET_ENTITY_PLAYER_IS_FREE_AIMING_AT: aim at someone, then click this row."));
    rows.push_back(section("Commands for the selected person"));
    rows.push_back(act("Freeze", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); }, "FREEZE_ENTITY_POSITION(person, TRUE)."));
    rows.push_back(act("Unfreeze", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); }, "FREEZE_ENTITY_POSITION(person, FALSE)."));
    rows.push_back(act("Bring to me", [](const Ped& p) {
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(me());
        ENTITY::SET_ENTITY_COORDS(p, vec(a.x + f.x * 2.f, a.y + f.y * 2.f, a.z), FALSE, FALSE, FALSE, FALSE, -1.0f);
    }, "Puts the person 2 m in front of you."));
    rows.push_back(act("Go to them", [](const Ped& p) {
        const Vector3 a = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        teleport(mover(), vec(a.x + 1.5f, a.y, a.z));
    }, "Teleports you next to the person (Undo last teleport brings you back)."));
    rows.push_back(act("Give weapons", [](const Ped& p) { peopleGiveWeapons(p); },
        "A gun from the set chosen under INVENTORY > Weapons > Weapon set, given through the game's own item give and drawn. The result "
        "is in the log a second later."));
    rows.push_back(act("Flee from me", [](const Ped& p) { holdPerson(p); TASK::TASK_FLEE_PED(p, me(), 0, 0); },
        "TASK_FLEE_PED(person, you, 0, 0) - checked in game by Cookie Trainer."));
    rows.push_back(act("Attack me", [](const Ped& p) { holdPerson(p); TASK::TASK_COMBAT_PED(p, me(), 0, 0, 0, 0); },
        "TASK_COMBAT_PED(person, you, 0, 0, 0, 0) - checked in game by Cookie Trainer."));
    rows.push_back(act("Attack the nearest person", [](const Ped& p) {
        Ped target;
        for (const Ped& o : peopleNearby(60.f, 16))
            if (o != p) { target = o; break; }
        if (!target.valid()) return notify("No other person nearby");
        holdPerson(p);
        TASK::TASK_COMBAT_PED(p, target, 0, 0, 0, 0);
    }, "TASK_COMBAT_PED against the person closest to you."));
    rows.push_back(act("Hands up", [](const Ped& p) { holdPerson(p); TASK::TASK_HANDS_UP(p, 10000, me(), -1, 0); },
        "TASK_HANDS_UP(person, 10000 ms, you, -1, 0) - checked in game by Cookie Trainer."));
    rows.push_back(act("Cower", [](const Ped& p) { holdPerson(p); TASK::TASK_COWER(p, 10000, me(), 0); },
        "TASK_COWER(person, 10000 ms, you, 0). Experimental in Cookie Trainer too."));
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
    }, "SET_ENTITY_AS_MISSION_ENTITY, then DELETE_PED with the address of a reference (Cookie Trainer's tested path)."),
        "Remove the selected person from the world?", true));
    rows.push_back(info("--- Everyone near me ---", "Crowd actions on everyone in the scan radius (not your bodyguards)."));
    rows.push_back(section("Everyone in the radius"));
    rows.push_back(risky(described(toggle("Freeze world AI", &g_freezeAi, [](bool on) {
            g_nextFreezeAi = 0;
            if (on) notify("Freeze world AI: ON");
            else freezeAiRelease();
        }),
        "Every second the people around you stand still and stop reacting (no fleeing, no fighting back); cars with a "
        "driver, race opponents too, are frozen in place. FREEZE_ENTITY_POSITION + SET_BLOCKING_OF_NON_TEMPORARY_EVENTS "
        "+ TASK_STAND_STILL. Never you, your car, the other character or your bodyguards. OFF releases everyone it "
        "pinned. Stops neither mission timers nor shots already fired. Confirmed in game 2026-12-20."),
        "A mission that waits for a person or car to arrive somewhere can stall while this is ON; switch it OFF and the "
        "mission goes on.",
        "Freeze the people and cars around you? Missions that wait for them can stall until you switch it OFF."));
    rows.push_back(described(choice("Freeze world AI radius", &g_freezeAiRadius, {"15 m", "30 m", "60 m", "120 m"}),
        "How far Freeze world AI reaches. Beyond about 20 m the lists of the three nearest people are read too."));
    rows.push_back(section("Riot and war"));
    rows.push_back(info(fightState(), "Who is fighting right now. Riot and Civil war exclude each other: switching one on ends the other."));
    rows.push_back(described(toggle("Riot", &g_riot, [](bool on) { setRiot(on); }),
        "People near you take up weapons and fight each other. It starts next to you and spreads; everybody goes for somebody "
        "close and stays on them until they are down, and who does not join runs away. OFF: guns away, they walk on."));
    rows.push_back(described(choice("Intensity (riot and war)", &g_riotLevel, names(kRiotLevelNames, 4), [](int i) { riotLevelPicked(i); }),
        "Works at once, for Riot and for Civil war. Brawl: fists, 40 m, 6 of 10 join. Armed: mixed guns, 60 m, 7 of 10. Heavy "
        "weapons: assault rifles, 90 m, drivers get out too. Total chaos: 120 m, everybody, better aim. In a Civil war fists "
        "count as Armed."));
    rows.push_back(described(choice("Crowd (riot and war)", &g_riotCrowd, {"As the game has it", "More people (x1.5)", "Crowded (x2)", "Packed (x3)", "Packed + traffic"}),
        "While Riot or Civil war is on, the game is asked for more people around you (walking and sitting ones), so more "
        "join and the fight goes on longer; in a war twice as many again (x1.5 = 3 times the people, x3 = 6 times). "
        "'Packed + traffic' also asks for 1.5 times the cars. Works at once; ends with the fight. Multiplied "
        "with the Pedestrians and Traffic rows (0 there stays 0). More people cost frame rate."));
    rows.push_back(described(toggle("Fighters may attack me", &g_riotMe),
        "For Riot and Civil war: now and then somebody picks you as the target. OFF: they only fight each other (a stray "
        "shot can still hit you)."));
    rows.push_back(risky(lab(toggle("Civil war", &g_war, [](bool on) { setWar(on); }),
        "Two sides fight around you: the state (police and tactical units) against armed rebels from the people around you. "
        "Squads of three to five arrive out of your view, 35 to 70 m away, always for the weaker side, until the size below "
        "is reached; the fallen are replaced. Three times the pedestrians is asked of the game as well. OFF removes the "
        "troops and calms the rest. Nobody new comes while you are inside a building or below about 18 fps."),
        "People a mission needs can die, and missions near you can fail. Do not save during it.",
        "Start a civil war around you? Mission people near you can be killed."));
    rows.push_back(lab(choice("Civil war size", &g_warSize, {"Skirmish (10 troops)", "Battle (20 troops)", "War (32 troops)", "All-out war (48 troops)", "Apocalypse (60 troops)"}),
        "How many troops the menu keeps alive around you, on top of the people of the game. From All-out war on, squads "
        "of four to seven arrive every 1.5 s. At most 100 people take part, the troops included: with 72 troops and 60 "
        "more the game crashed (2026-12-19). More people cost frame rate."));
    rows.push_back(lab(choice("Civil war shelling", &g_warShells, {"Off", "Rare", "Often", "Heavy", "Barrage"}, [](int) { g_nextShell = 0; }),
        "Salvos of real shells (tank shells, rockets, now and then a dynamite stack; explosion tags of 1.0.2.1 from VISE's "
        "notes, MIT - before 2026-12-19 the Molotov was used, which only burns) where the fighting is, 25 to 90 m from you: 1-2 impacts every 10-18 s (Rare), 2-3 every 4-8 s, "
        "3-5 every 1.5-3.5 s (Heavy), 4-6 every 0.7-1.6 s (Barrage). About one salvo in three blows up a car there. Never "
        "within 20 m of you, near the other character, your bodyguards or the car you came in. The 20-second war line in "
        "the log counts salvos, impacts and cars."));
    rows.push_back(described(action("Everyone: hands up", [] {
        crowd("Hands up", [](const Ped& p) { holdPerson(p); TASK::TASK_HANDS_UP(p, 10000, me(), -1, 0); });
    }), "TASK_HANDS_UP for everyone in the radius, 10 s."));
    rows.push_back(described(action("Everyone: flee from me", [] {
        crowd("Flee", [](const Ped& p) { holdPerson(p); TASK::TASK_FLEE_PED(p, me(), 0, 0); });
    }), "TASK_FLEE_PED for everyone in the radius."));
    rows.push_back(described(action("Everyone: freeze", [] { crowd("Frozen", [](const Ped& p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); }); }),
        "FREEZE_ENTITY_POSITION(TRUE) for everyone in the radius."));
    rows.push_back(described(action("Everyone: unfreeze and calm", [] {
        crowd("Released", [](const Ped& p) {
            ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, FALSE);
            TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
        });
    }), "Undoes freeze and commands for everyone in the radius."));
    rows.push_back(section("Saved people"));
    rows.push_back(described(action("Save the selected person", [] { savedPersonSaveSelected(); }),
        "Saves the model of the selected person (or of the person you aimed at in the last 30 s) by name to "
        "ViceMenu_People.txt beside the menu: type a name, Enter saves. Only people of the world - never you or the other "
        "character. What is saved is the model; the game picks the clothes of a model afresh at every spawn, so the exact "
        "outfit is not kept. In testing."));
    rows.push_back(described(choice("Saved person", &g_savedPersonIndex, savedPeopleNames()),
        "The saved person the three rows below use."));
    rows.push_back(described(action("Spawn the saved person", [] { savedPersonSpawn(); }),
        "Spawns the saved person 4 m in front of you, the same way as the people catalogue (needs SETTINGS > Labs > "
        "experimental spawning). In testing."));
    rows.push_back(risky(described(action("Become the saved person", [] { savedPersonBecome(); }),
        "You take the saved person's body, the same way as 'Become the person you aim at' (ME > Look); 'Back to my "
        "character' returns. In testing."),
        "Missions, the save and the phone expect Jason or Lucia: never open the phone, go back before you save or start a mission.",
        "Take the saved person's body? Never open the phone while borrowed; go back before you save."));
    rows.push_back(confirmed(action("Forget the saved person", [] { savedPersonForget(); }),
        "Forget the chosen saved person?", true));
    rows.push_back(section("Map"));
    rows.push_back(described(toggle("Mark the selected person on the map", &g_markSelected),
        "A pink blip (blip_style_objective) pinned to the selected person (BLIP_ADD_FOR_COORDS, then "
        "_BLIP_SET_ATTACHED_ENTITY): the game moves it and removes it when the person is gone. Cookie Trainer's blips."));
    rows.push_back(described(toggle("Mark bodyguards on the map", &g_markGuards),
        "A teal blip (blip_style_companion) on every bodyguard; refreshed every second, at most 24 blips."));
    g_pages[PEOPLE_P] = {"People Nearby", rows};

    std::vector<Item> squad;
    squad.push_back(info("Bodyguards: " + std::to_string(g_guards.size()) + " of " + std::to_string(kMaxGuards),
        "On your side, armed, and set to stand and fight. They shoot whoever fights you or them."));
    squad.push_back(described(choice("How many", &g_guardCount, {"1", "2", "3", "5", "7", "10", "15", "20"}),
        "How many people Recruit and Hire add. At most 20 bodyguards at once. The game's own group has room for seven; the "
        "others follow you by order. Only as many as your vehicle has seats ride with you."));
    squad.push_back(described(action("Hire security guards", [] {
        const int room = static_cast<int>(kMaxGuards) - static_cast<int>(g_guards.size());
        if (room <= 0) return notify("Bodyguards: " + std::to_string(kMaxGuards) + " is the most");
        g_guardsToHire = std::min(guardCountChoice(), room);
        notify("Hiring " + std::to_string(g_guardsToHire) + " security guard(s)");
    }), "Creates private security people next to you and recruits them. Use this when only police or nobody is around."));
    squad.push_back(described(action("Recruit the nearest people", [] { recruitNearest(); }),
        "People near you join you. Police are skipped: the game never lets a police model fight police."));
    squad.push_back(described(action("Recruit the selected person", [] { if (needPerson()) { recruitGuard(g_peopleSel); g_peopleDirty = true; } }),
        "The person selected under People Nearby."));
    squad.push_back(described(choice("Weapon set", &g_loadout, names(kLoadoutNames, 4)),
        "What new guards carry: Basic an SMG, Gunslinger a revolver, Heavy an assault rifle, Stealth a tactical rifle. "
        "The same choice as under Weapons."));
    squad.push_back(described(choice("Guard health", &g_guardHealth, names(kGuardHealthNames, 4),
                                     [](int) { for (const Ped& g : g_guards) if (alivePed(g)) guardApplyHealth(g); }),
        "Normal 200, Tough 400, Tank 800, or invincible. Changes the guards you already have too."));
    squad.push_back(described(toggle("Follow me", &g_guardsFollow),
        "They walk in formation behind you. A guard more than 40 m away (after a teleport) is moved to you."));
    squad.push_back(described(toggle("Ride with me", &g_guardsRide),
        "Guards outside your vehicle are seated in free seats 0-7 (SET_PED_INTO_VEHICLE), and leave when you do."));
    squad.push_back(described(toggle("Defend me", &g_guardsDefend),
        "They fight anyone within 70 m who fights you or them, police included, and whoever you shoot at."));
    squad.push_back(described(action("Attack what I aim at", [] {
        Entity target;
        if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) || !alivePed(target))
            return notify("Aim at a person first");
        guardsAttack(target);
        notify("Guards attack " + personName(target));
    }), "Every guard goes for this person first, until they are down."));
    squad.push_back(described(toggle("Stand your ground (no fleeing)", &g_guardsStand, [](bool on) {
            if (on) for (const Ped& g : g_guards) guardHoldGround(g);
        }),
        "This game's own combat settings: always fight, never flee, no cover, not overwhelmed by numbers. Set again after "
        "every fight order, because the order loads the model's own settings."));
    squad.push_back(described(action("Give guards weapons again", [] { for (const Ped& g : g_guards) if (alivePed(g)) peopleGiveWeapons(g); }),
        "One gun of the weapon set above for each guard, drawn at once."));
    squad.push_back(described(action("Dismiss all bodyguards", [] { dismissGuards(); }),
        "Out of your group, tasks cleared, they wander off and the game may remove them again."));
    g_pages[SQUAD_P] = {"Bodyguards", squad};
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

void undoTeleport() {
    if (!g_undoValid) return notify("No teleport to undo yet");
    const Vector3 back = g_undoSpot;
    teleport(mover(), back);  // remembers the spot left, so a second click goes back again
    notify("Back to where you were");
}

// Impact effects (Weapons > Impact effect): line probe from the gameplay camera along its aim, Cookie Trainer's aimHit.
int g_rotUnits = 0, g_degVotes = 0, g_radVotes = 0;  // 0 unknown, 1 degrees, 2 radians
ULONGLONG g_nextImpact = 0;
Vector3 dirFromRot(Vector3 rot, bool degrees) {
    const float k = degrees ? 0.01745329252f : 1.0f;
    const float px = rot.x * k, yz = rot.z * k;
    return vec(-std::sin(yz) * std::cos(px), std::cos(yz) * std::cos(px), std::sin(px));
}
// Degrees or radians: the camera looks at you in third person, so the reading that points at you wins (Cookie Trainer).
void learnRotationUnits() {
    if (g_rotUnits) return;
    const Vector3 cam = CAM::GET_GAMEPLAY_CAM_COORD(), rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    Vector3 t = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    t.z += 0.4f;
    Vector3 d = vec(t.x - cam.x, t.y - cam.y, t.z - cam.z);
    const float l = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (l < 0.5f) return;
    d = vec(d.x / l, d.y / l, d.z / l);
    const Vector3 a = dirFromRot(rot, true), b = dirFromRot(rot, false);
    const float dd = a.x * d.x + a.y * d.y + a.z * d.z, dr = b.x * d.x + b.y * d.y + b.z * d.z;
    if (std::fabs(dd - dr) < 0.4f) return;
    if (dd > 0.8f && dd > dr) ++g_degVotes;
    if (dr > 0.8f && dr > dd) ++g_radVotes;
    if (g_degVotes >= 12 && g_degVotes > g_radVotes * 4) { g_rotUnits = 1; logLine("ViceMenu: camera rotations are degrees"); }
    if (g_radVotes >= 12 && g_radVotes > g_degVotes * 4) { g_rotUnits = 2; logLine("ViceMenu: camera rotations are radians"); }
}
bool aimHit(Vector3* at, Entity* hitEntity) {
    const Vector3 from = CAM::GET_GAMEPLAY_CAM_COORD();
    const Vector3 d = dirFromRot(CAM::GET_GAMEPLAY_CAM_ROT(2), g_rotUnits != 2);
    const Vector3 to = vec(from.x + d.x * 1000.f, from.y + d.y * 1000.f, from.z + d.z * 1000.f);
    const int handle = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, me(), 7);
    alignas(16) uint64_t hit[2] = {}, end[2] = {}, normal[2] = {}, entity[2] = {};
    const uint32_t status = vh::invoke<uint32_t>(0xAEF704E212175383ull, handle, hit, end, normal, entity, FALSE);  // GET_SHAPE_TEST_RESULT
    if (status != 2 || !(hit[0] & 0xFF)) return false;
    memcpy(at, end, sizeof(Vector3));
    memcpy(hitEntity, entity, sizeof(Entity));
    return true;
}
void lightningStrike() {
    const Ped p = me();
    if (!p.valid()) return;
    if (!nativeExists(0x2E86A683986BCAC8ull)) return notify("Lightning: not in this game build");
    const Vector3 mine = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    Vector3 at{};
    Entity hit;
    if (!aimHit(&at, &hit)) at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0.f, 30.f, 0.f));
    if (distanceBetween(at, mine) < 15.f) return notify("Lightning: look at something at least 15 m away");
    MISC::_FORCE_LIGHTNING_FLASH_AT_COORDS(at);
    char b[96];
    snprintf(b, sizeof(b), "Lightning strike %.0f m away", distanceBetween(at, mine));
    notify(b);
}
void tickImpact() {
    if (!g_impactMode) return;  // confirmed in game 2026-12-11: no longer behind Labs
    const Ped p = me();
    if (!p.valid()) return;
    learnRotationUnits();
    const ULONGLONG now = GetTickCount64();
    if (now < g_nextImpact || !PED::IS_PED_SHOOTING(p)) return;
    g_nextImpact = now + 80;
    Vector3 at{};
    Entity e;
    if (!aimHit(&at, &e)) return;
    const Vector3 mc = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const bool tooClose = distanceBetween(at, mc) < 3.f;
    switch (g_impactMode) {
        case 1: if (!tooClose) FIRE::ADD_EXPLOSION(at, 0, 1.0f, TRUE, FALSE, 1.0f); break;  // grenade, not the Molotov (2)
        case 2: if (!tooClose) FIRE::START_SCRIPT_FIRE(at, 25.f, Any(0), 1.0f, 0); break;
        case 3: teleport(mover(), vec(at.x, at.y, at.z + 1.0f)); break;
        case 4:
            if (e.valid() && e != p && e != myVehicle() && e != otherCharacter() && ENTITY::DOES_ENTITY_EXIST(e)) {
                if (ENTITY::IS_ENTITY_A_PED(e) && PED::IS_PED_A_PLAYER(e)) break;
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
                Entity ref = e;
                ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&ref));
            }
            break;
        case 5:
            if (e.valid() && e != p && ENTITY::DOES_ENTITY_EXIST(e)) {
                const Vector3 from = CAM::GET_GAMEPLAY_CAM_COORD();
                const float dx = at.x - from.x, dy = at.y - from.y, dz = at.z - from.z, l = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (l > 0.01f) {
                    const float f = 60.f / l;
                    ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, vec(dx * f, dy * f, dz * f + 10.f), vec(0, 0, 0), 0, FALSE, TRUE, TRUE, FALSE, TRUE);
                }
            }
            break;
        default: break;
    }
}

// ===================================================================== Round 20 (2026-12-11): rows seen in other trainers
// Templates, read as source (MIT): Cookie Trainer 1.x - freecam, Ghost Observer, Field of View, Auto-Drive, map blips,
// Body Shape (the method is KLVS and Z-ROX's, published in Modmee; Cookie Trainer credits it) and the player-ped
// change; Riptide - Hulk Mode, Superhuman throws and Keep Professional Profile (natives and bands from WorldSmith
// Trainer VI's research). Every native here is in the build's NativeDB (ragetools vi-natives) with the cell count
// used, the arguments are the templates'. All rows are [Lab]: locked until System > Labs is ON; Labs OFF (or
// "Reset all values") calls round20LabsOff(), which puts everything back.

// ---- Camera: freecam, Ghost Observer, wide field of view (Display page) -------------------------------------
// The script camera is created with CREATE_CAMERA(type, FALSE), made active and rendered
// (RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0)); after 0.4 s it must be rendering (IS_CAM_RENDERING or the
// final rendered camera within 2 m), otherwise the next camera type is tried and finally no-clip is used (you fly
// with your character, which goes back to where it was on exit). Look follows the gameplay camera's changes (mouse),
// so no extra input path is needed; the keyboard goes to the menu only while the panel is open.
enum CamMode { CAM_OFF, CAM_SCRIPT, CAM_NOCLIP };
int g_camMode = CAM_OFF, g_camHandle = -1, g_fovHandle = -1, g_camCandidate = 0;
bool g_ghostActive = false, g_camVerified = false, g_haveGpRot = false;
Vector3 g_camPos{}, g_camStart{}, g_lastGpRot{};
float g_camYaw = 0.f, g_camPitch = 0.f, g_camFov = 60.f;
ULONGLONG g_camVerifyAt = 0;
struct GhostSaved { bool freeze, invisible, everyone, police; } g_preGhost{};
const int kWideFovPct[] = {100, 110, 125, 140, 160};  // lens scale: 100 = the game's own

float rotToDeg(float v) { return g_rotUnits == 2 ? v * 57.2957795f : v; }
float degToRot(float d) { return g_rotUnits == 2 ? d * 0.01745329252f : d; }
float wrap180(float a) {
    while (a > 180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}
// A lens that shows `scale` times as much: the half angle's tangent grows by scale (Cookie Trainer's widenBy).
float widenFov(float degrees, float scale) {
    const double half = degrees * 3.14159265358979 / 360.0;
    return static_cast<float>(std::atan(std::tan(half) * scale) * 360.0 / 3.14159265358979);
}
void releaseCam(int& cam) {
    if (cam < 0) return;
    CAM::SET_CAM_ACTIVE(cam, FALSE);
    CAM::DESTROY_CAM(cam, FALSE);
    cam = -1;
}
void fovRelease() {
    if (g_fovHandle < 0) return;
    releaseCam(g_fovHandle);
    if (g_camMode != CAM_SCRIPT) CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
}
void freecamApply() {
    if (g_camHandle < 0) return;
    CAM::SET_CAM_COORD(g_camHandle, g_camPos, FALSE);
    CAM::SET_CAM_ROT(g_camHandle, vec(degToRot(g_camPitch), 0.f, degToRot(g_camYaw)), 2, FALSE);
    CAM::SET_CAM_FOV(g_camHandle, g_camFov);
}
bool freecamTryNext() {
    const Hash types[] = {joaat("DEFAULT_SCRIPTED_CAMERA"), joaat("DEFAULT_SCRIPTED_FLY_CAMERA")};
    while (g_camCandidate < 2) {
        const Hash type = types[g_camCandidate++];
        const int cam = CAM::CREATE_CAMERA(type, FALSE);
        if (cam < 0) continue;
        g_camHandle = cam;
        CAM::SET_CAM_ACTIVE(cam, TRUE);
        freecamApply();
        CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
        g_camVerifyAt = GetTickCount64() + 400;
        g_camVerified = false;
        char b[96];
        snprintf(b, sizeof(b), "ViceMenu: freecam trying camera type 0x%08X (handle %d)", type, cam);
        logLine(b);
        return true;
    }
    return false;
}
void freecamNoclip() {
    g_camMode = CAM_NOCLIP;
    const Ped p = me();
    g_camPos = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    ENTITY::SET_ENTITY_COLLISION(p, FALSE, FALSE, FALSE);
    notify("Freecam: the script camera did not render - flying with your character (it goes back on exit)");
}
void freecamStart() {
    const Ped p = me();
    if (!p.valid()) { g_freecam = false; return; }
    if (S.noclip) { S.noclip = false; stopNoclip(); }
    fovRelease();
    g_camStart = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    g_camPos = CAM::GET_GAMEPLAY_CAM_COORD();
    const Vector3 r = CAM::GET_GAMEPLAY_CAM_ROT(2);
    g_camYaw = rotToDeg(r.z);
    g_camPitch = std::clamp(rotToDeg(r.x), -89.f, 89.f);
    g_camFov = std::clamp(CAM::GET_GAMEPLAY_CAM_FOV(), 20.f, 100.f);
    g_haveGpRot = false;
    g_camCandidate = 0;
    g_camMode = CAM_SCRIPT;
    g_freecam = true;
    if (!freecamTryNext()) freecamNoclip();
    else notify("Freecam on: W/A/S/D, Space/E up, Ctrl/Q down, Shift fast, Alt slow, Z/X zoom (menu closed)");
}
void freecamStop(const char* why) {
    g_freecam = false;
    if (g_camMode == CAM_OFF) return;
    const Ped p = me();
    if (g_camMode == CAM_SCRIPT) {
        releaseCam(g_camHandle);
        CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
        STREAMING::CLEAR_FOCUS();
    } else if (p.valid()) {
        ENTITY::SET_ENTITY_COLLISION(p, TRUE, TRUE, FALSE);
        placeAt(p, g_camStart);
    }
    if (p.valid()) {
        if (!S.freeze) ENTITY::FREEZE_ENTITY_POSITION(p, FALSE);
        if (!S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
    }
    g_camMode = CAM_OFF;
    if (why) notify(std::string("Freecam: ") + why);
}
// Ghost Observer: frozen, invisible, ignored by everyone and the police, freecam on; OFF gives each back as it was.
void ghostSet(bool on) {
    g_ghost = on;
    if (on == g_ghostActive) return;
    const Ped p = me();
    if (on) {
        g_preGhost = {S.freeze, S.invisible, S.everyoneIgnore, S.policeIgnore};
        S.freeze = S.invisible = S.everyoneIgnore = S.policeIgnore = true;
        g_ghostActive = true;
        if (g_camMode == CAM_OFF) freecamStart();
        notify("Ghost Observer on: frozen, invisible, ignored, freecam");
        return;
    }
    S.freeze = g_preGhost.freeze;
    S.invisible = g_preGhost.invisible;
    S.everyoneIgnore = g_preGhost.everyone;
    S.policeIgnore = g_preGhost.police;
    g_ghostActive = false;
    if (p.valid()) {
        if (!S.everyoneIgnore) setIgnore(kIgnoreEveryone, p, false);
        if (!S.policeIgnore) setIgnore(kIgnorePolice, p, false);
    }
    freecamStop("off");  // also unfreezes and shows you unless those rows are ON on their own
}
void freecamMove(float dt) {
    const Vector3 gr = CAM::GET_GAMEPLAY_CAM_ROT(2);
    if (g_haveGpRot) {
        g_camYaw += wrap180(rotToDeg(gr.z) - rotToDeg(g_lastGpRot.z));
        g_camPitch += rotToDeg(gr.x) - rotToDeg(g_lastGpRot.x);
    }
    g_lastGpRot = gr;
    g_haveGpRot = true;
    g_camYaw = wrap180(g_camYaw);
    g_camPitch = std::clamp(g_camPitch, -89.f, 89.f);
    if (g_open) return;  // the keyboard belongs to the menu while it is open
    const float fwd = (keyHeld('W') ? 1.f : 0.f) - (keyHeld('S') ? 1.f : 0.f);
    const float side = (keyHeld('D') ? 1.f : 0.f) - (keyHeld('A') ? 1.f : 0.f);
    const float up = ((keyHeld(VK_SPACE) || keyHeld('E')) ? 1.f : 0.f) - ((keyHeld(VK_CONTROL) || keyHeld('Q')) ? 1.f : 0.f);
    if (keyHeld('Z')) g_camFov = std::max(10.f, g_camFov - 40.f * dt);
    if (keyHeld('X')) g_camFov = std::min(120.f, g_camFov + 40.f * dt);
    const float v = 10.f * (keyHeld(VK_SHIFT) ? 4.f : 1.f) * (keyHeld(VK_MENU) ? 0.25f : 1.f) * dt;
    const float k = 0.01745329252f, y = g_camYaw * k, pt = g_camPitch * k;
    const Vector3 f = vec(-std::sin(y) * std::cos(pt), std::cos(y) * std::cos(pt), std::sin(pt));
    const Vector3 r = vec(std::cos(y), std::sin(y), 0.f);
    g_camPos.x += (f.x * fwd + r.x * side) * v;
    g_camPos.y += (f.y * fwd + r.y * side) * v;
    g_camPos.z += (f.z * fwd + up) * v;
}
void tickCamera() {
    if (!g_labsEnabled || (g_camMode == CAM_OFF && !g_wideFov)) return;
    const Ped p = me();
    if (!p.valid()) return;
    if (g_camMode == CAM_OFF) learnRotationUnits();
    if (g_camMode != CAM_OFF) {
        const float dt = std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);
        freecamMove(dt);
        if (g_camMode == CAM_SCRIPT) {
            if (!g_camVerified && GetTickCount64() >= g_camVerifyAt) {
                const Vector3 seen = CAM::GET_FINAL_RENDERED_CAM_COORD();
                g_camVerified = CAM::IS_CAM_RENDERING(g_camHandle) || distanceBetween(seen, g_camPos) < 2.f;
                logLine(g_camVerified ? "ViceMenu: freecam camera renders" : "ViceMenu: freecam camera does not render");
                if (!g_camVerified) {
                    releaseCam(g_camHandle);
                    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
                    if (!freecamTryNext()) freecamNoclip();
                }
            }
            if (g_camMode == CAM_SCRIPT) {
                freecamApply();
                STREAMING::SET_FOCUS_POS_AND_VEL(g_camPos, vec(0.f, 0.f, 0.f));
                ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
            }
        }
        if (g_camMode == CAM_NOCLIP) {
            ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
            ENTITY::SET_ENTITY_COLLISION(p, FALSE, FALSE, FALSE);
            placeAt(p, g_camPos);
        }
        if (!g_open) blockGameInput(VH_BLOCK_KEYBOARD);
        return;
    }
    // Wide field of view: a script camera on the gameplay camera, every frame, with the wider lens.
    if (g_fovHandle >= 0 && !CAM::DOES_CAM_EXIST(g_fovHandle)) g_fovHandle = -1;  // the game took it back
    if (g_fovHandle < 0) {
        g_fovHandle = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
        if (g_fovHandle < 0) {
            g_wideFov = 0;
            return notify("Wide field of view: the game gave no camera - switched off");
        }
        CAM::SET_CAM_ACTIVE(g_fovHandle, TRUE);
        CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    }
    CAM::SET_CAM_COORD(g_fovHandle, CAM::GET_GAMEPLAY_CAM_COORD(), FALSE);
    CAM::SET_CAM_ROT(g_fovHandle, CAM::GET_GAMEPLAY_CAM_ROT(2), 2, FALSE);
    const int pct = kWideFovPct[std::clamp(g_wideFov, 0, 4)];
    CAM::SET_CAM_FOV(g_fovHandle, widenFov(CAM::GET_GAMEPLAY_CAM_FOV(), pct / 100.f));
}

// ---- Auto-Drive (Driving page) -----------------------------------------------------------------------------------
// TASK_VEHICLE_DRIVE_TO_COORD(me, car, waypoint, m/s, style, 0, 0, 15.0, 0.0) and TASK_VEHICLE_DRIVE_WANDER(me, car,
// m/s, style, FALSE), GTA V's driving-style flags, as Cookie Trainer's Auto-Drive. Stops on W or S (after 1 s), when
// you leave the car or the driver's seat, at the waypoint (15 m) or when the waypoint is gone; CLEAR_PED_TASKS then.
const int kDriveStyles[] = {786468, 786603, 1074528293, 2883621};
int g_driveMode = 0;  // 0 off, 1 waypoint, 2 wander
Vehicle g_driveCar;
Vector3 g_driveTo{};
ULONGLONG g_driveSince = 0, g_driveNext = 0;
// Round 41, from Kerosene 0.13's Auto Drive (akarakalp's PR #94, MIT): the car heads for the road node nearest the
// waypoint (a point off the road left the task circling), slows to 25 mph on the last 80 m, and a car standing still
// far from the goal gets its task again (up to 5 times) instead of waiting for ever.
Vector3 g_driveDest{};
bool g_driveSlow = false;
ULONGLONG g_driveStill = 0;
int g_driveRetries = 0;
// 2026-12-20, from Kerosene 0.14's Auto Drive (MIT; D-E-N-U's #229, recovery idea from chendaleiQ's #181): to a waypoint
// the car follows the game's GPS route, the line the map draws, turns included: the cruise task with driving flag
// 0x4000000 drives along the player's GPS route (the game's own auto drive). When there is no route (a pin no road
// reaches) or the car drives past the route's end, it keeps moving without getting closer: then it goes to the road
// node by the waypoint the old way for the rest of the trip. Only time spent moving counts (queues and red lights don't).
constexpr int kDriveGpsFlag = 0x4000000;
bool g_driveGpsOff = false;
float g_driveClosest = 1e9f;
ULONGLONG g_driveProgressAt = 0, g_driveMovingMs = 0, g_driveLastTick = 0;
Vector3 driveRoadNear(const Vector3& wp, float carZ) {
    if (!nativeExists(0x34DBCCABDC3002B3ull)) return wp;
    Vector3 best = wp;
    float bestD = 120.f;
    for (float z : {wp.z, carZ}) {
        alignas(16) float pos[8] = {};
        alignas(16) float hdg[4] = {};
        if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(vec(wp.x, wp.y, z), reinterpret_cast<Any>(pos), reinterpret_cast<Any>(hdg), 1, 3.0f, FALSE))
            continue;
        if (!std::isfinite(pos[0]) || !std::isfinite(pos[1]) || !std::isfinite(pos[2])) continue;
        const float d = std::hypot(pos[0] - wp.x, pos[1] - wp.y);
        if (d < bestD) bestD = d, best = vec(pos[0], pos[1], pos[2]);
    }
    return best;
}

void driveIssue(const Vehicle& v) {
    const int mph = g_driveSlow ? std::min(25, kDriveMph[std::clamp(g_driveSpeed, 0, 4)]) : kDriveMph[std::clamp(g_driveSpeed, 0, 4)];
    const float mps = mph * 0.44704f;
    const int style = kDriveStyles[std::clamp(g_driveStyle, 0, 3)];
    if (g_driveMode == 1 && !g_driveGpsOff && !g_driveSlow) {  // along the GPS route (the last 80 m by the old way, to stop)
        const int flags = style | kDriveGpsFlag;
        TASK::TASK_VEHICLE_DRIVE_WANDER(me(), v, mps, static_cast<Hash>(flags), TRUE);
        TASK::SET_DRIVE_TASK_DRIVING_STYLE(me(), static_cast<Hash>(flags));
        TASK::SET_DRIVE_TASK_CRUISE_SPEED(me(), mps);
    } else if (g_driveMode == 1) {
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), v, g_driveDest, mps, style, 0, 0, 15.f, 0.f);
    } else {
        TASK::TASK_VEHICLE_DRIVE_WANDER(me(), v, mps, static_cast<Hash>(style), FALSE);
    }
}
// Style or speed changed on the menu: the running auto-drive gets the same task again with the new values.
void driveRetune() {
    const Vehicle v = myVehicle();
    if (g_driveMode && v.valid() && v == g_driveCar) driveIssue(v);
}
void driveStop(const char* why) {
    if (!g_driveMode) return;
    g_driveMode = 0;
    if (me().valid()) TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
    if (why) notify(std::string("Auto-drive: ") + why);
}
void driveStart(int mode) {
    const Vehicle v = myVehicle();
    if (!v.valid()) return notify("Auto-drive: sit in a vehicle first");
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) return notify("Auto-drive: sit in the driver's seat");
    if (mode == 1) {
        if (!HUD::IS_WAYPOINT_ACTIVE()) return notify("Auto-drive: set a waypoint on the map first");
        g_driveTo = MAP::_GET_WAYPOINT_COORDS();
        g_driveDest = driveRoadNear(g_driveTo, ENTITY::GET_ENTITY_COORDS(v, FALSE).z);
    }
    g_driveSlow = false;
    g_driveStill = 0;
    g_driveRetries = 0;
    g_driveGpsOff = false;
    g_driveClosest = 1e9f;
    g_driveProgressAt = g_driveMovingMs = 0;
    g_driveLastTick = GetTickCount64();
    g_driveMode = mode;
    g_driveCar = v;
    g_driveSince = GetTickCount64();
    driveIssue(v);
    char b[128];
    snprintf(b, sizeof(b), "ViceMenu: auto-drive %s at %d mph, %s", mode == 1 ? "to the waypoint along the GPS route" : "wander",
             kDriveMph[std::clamp(g_driveSpeed, 0, 4)], kDriveStyleNames[std::clamp(g_driveStyle, 0, 3)]);
    logLine(b);
    notify(mode == 1 ? "Auto-drive: on the way to your waypoint (W or S takes over)" : "Auto-drive: cruising (W or S takes over)");
}
void tickAutoDrive() {
    if (!g_driveMode) return;
    if (g_driveMode == 2 && !g_labsEnabled) return driveStop(nullptr);  // only cruising is still a Lab row
    const ULONGLONG now = GetTickCount64();
    if (now < g_driveNext) return;
    g_driveNext = now + 250;
    const Vehicle v = myVehicle();
    if (!v.valid() || v != g_driveCar || VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) return driveStop("stopped, you left the wheel");
    if (now - g_driveSince > 1000 && !g_open && (keyDown('W') || keyDown('S'))) return driveStop("you took the wheel");
    if (g_driveMode != 1) return;
    if (!HUD::IS_WAYPOINT_ACTIVE()) return driveStop("stopped, the waypoint is gone");
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(v, FALSE), w = MAP::_GET_WAYPOINT_COORDS();
    const float left = std::min(std::hypot(at.x - g_driveTo.x, at.y - g_driveTo.y), std::hypot(at.x - g_driveDest.x, at.y - g_driveDest.y));
    if (left < 15.f) return driveStop("you have arrived");
    if (std::hypot(w.x - g_driveTo.x, w.y - g_driveTo.y) > 30.f) {  // the waypoint moved: head for the new one
        g_driveTo = w;
        g_driveDest = driveRoadNear(w, at.z);
        g_driveSlow = false;
        g_driveGpsOff = false;
        g_driveClosest = 1e9f;
        g_driveMovingMs = g_driveProgressAt = 0;
        driveIssue(v);
        return;
    }
    // GPS route progress: 45 s of driving without getting 25 m closer, or 40 m further again than the closest it came
    // on the last 150 m: no route to follow from here, the road node by the waypoint instead.
    {
        const ULONGLONG step = now - g_driveLastTick;
        g_driveLastTick = now;
        if (ENTITY::GET_ENTITY_SPEED(v) > 3.f) g_driveMovingMs += step;
        if (left < g_driveClosest - 25.f || g_driveClosest > 1e8f) { g_driveClosest = left; g_driveMovingMs = 0; }
        else if (left < g_driveClosest) g_driveClosest = left;
        const bool stalled = g_driveMovingMs > 45000, past = g_driveClosest < 150.f && left > g_driveClosest + 40.f;
        if (!g_driveGpsOff && !g_driveSlow && (stalled || past)) {
            g_driveGpsOff = true;
            logLine(stalled ? "ViceMenu: auto-drive: the GPS route is not taking the car closer - to the road by the waypoint instead"
                            : "ViceMenu: auto-drive: past the end of the GPS route - to the road by the waypoint instead");
            driveIssue(v);
            return;
        }
    }
    if (!g_driveSlow && left < 80.f) {  // the last stretch: slow down so it can stop
        g_driveSlow = true;
        driveIssue(v);
    }
    // Standing still far from the goal: after 8 s (25 s when careful: red lights) the task is given again, 5 times at most.
    if (ENTITY::GET_ENTITY_SPEED(v) < 0.5f) {
        if (!g_driveStill) g_driveStill = now;
        const ULONGLONG wait = g_driveStyle == 0 ? 25000 : 8000;
        if (now - g_driveStill > wait) {
            if (++g_driveRetries > 5) return driveStop("stopped, the car is stuck");
            g_driveStill = 0;
            char b[96];
            snprintf(b, sizeof(b), "ViceMenu: auto-drive: standing still, task given again (%d of 5)", g_driveRetries);
            logLine(b);
            driveIssue(v);
        }
    } else {
        g_driveStill = 0;
    }
}

// ---- Story: force mission fail, hold the criminal status --------------------------------------------------------
// Mission fail as Cookie Trainer: god mode and the damage locks off, then SET_ENTITY_HEALTH(player, 0). In a mission
// the game's own fail and retry screen follows; outside one it is simply a death (hospital).
void forceMissionFail() {
    const Ped p = me();
    if (!p.valid()) return;
    if (S.god) { S.god = false; ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, TRUE); }
    if (g_more.zeroDamage) { g_more.zeroDamage = false; moreSetZeroDamage(false); }
    if (g_labs.proofs) { g_labs.proofs = false; labsRestoreProofs(); }
    ENTITY::SET_ENTITY_HEALTH(p, 0, Entity{}, FALSE, FALSE);
    logLine("ViceMenu: force mission fail - SET_ENTITY_HEALTH(player, 0)");
    notify("Mission fail: your character was killed - the game's fail / retry screen follows in a mission");
}
// Hold: every 3 s each story character's temperament level and condition are read
// (0x6FD083FFCF8D1155 / 0x8E7E5529D775CC9F, condition 1-2 cracked, 3 irredeemable); when either differs from the
// target, the one-time apply runs (condition 0, then the score search). The first time, score and condition are kept
// and written back when the row goes OFF (Riptide's Keep Professional Profile, any target here).
constexpr uint64_t kNativeTemperCondition = 0x8E7E5529D775CC9Full;  // _GET_STORY_CHARACTER_TEMPERAMENT_CONDITION(Hash)
ULONGLONG g_nextCrimHold = 0;
struct CrimSaved { bool saved = false; Hash hash = 0; float score = 0.f; int condition = 0; } g_crimSaved[2];
void tickCriminalHold() {
    if (!g_crimHold) return;  // confirmed in game 2026-12-11: no longer behind Labs
    const ULONGLONG now = GetTickCount64();
    if (now < g_nextCrimHold) return;
    g_nextCrimHold = now + 3000;
    for (int c = 0; c < 2; ++c) {
        int tier = 0;
        const Hash hash = storyCharacterHash(c, &tier);
        if (!hash) continue;
        const int target = std::clamp(g_crimTarget[c], 0, 3);
        const int condition = vh::invoke<int>(kNativeTemperCondition, hash);
        if (criminalFromGameTier(tier) == target && condition == 0) continue;
        if (!g_crimSaved[c].saved)
            g_crimSaved[c] = {true, hash, PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(hash)), condition};
        const bool ok = storyApplyCriminal(hash, target);
        char b[160];
        snprintf(b, sizeof(b), "ViceMenu: criminal hold %s: tier %d condition %d -> %s (%s)", kStoryCharacters[c].name,
                 tier, condition, kCriminalTiers[target], ok ? "held" : "not reached");
        logLine(b);
    }
}
void criminalHoldRelease() {
    for (CrimSaved& s : g_crimSaved) {
        if (!s.saved) continue;
        PLAYER::_0x4FA3A918D3A62600(s.hash, s.score);
        PLAYER::_0xB99BA0E3611EFFBB(static_cast<int>(s.hash), s.condition);
        s = {};
    }
}

// ---- Body and powers (Player page) ----------------------------------------------------------------------------
// Throws (Riptide's Superhuman and Hulk Mode): a person is knocked out first (TASK_KNOCKED_OUT, Riptide passes 1.0
// in the second cell; the NativeDB calls it int), so the body goes loose, then gets its speed for up to 3 frames;
// a car is made dynamic, woken and pushed at once. Never you, your car, the other story character, a player, a
// bodyguard, a rider (they move with their car) or an animal (Riptide: knocking out animals crashed the game).
constexpr uint64_t kNativeTaskKnockedOut = 0xF5B6A5D706FBD80Full;  // TASK_KNOCKED_OUT(ped, 1.0, FALSE) as Riptide
struct Throw { Entity e; Vector3 v; ULONGLONG until; bool ped; int frames; };
std::vector<Throw> g_throws;
bool g_wasInAir = false;
ULONGLONG g_airSince = 0;

bool throwable(const Entity& e) {
    if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || e == me() || e == myVehicle() || e == otherCharacter()) return false;
    if (ENTITY::IS_ENTITY_A_PED(e)) return !PED::IS_PED_A_PLAYER(e) && !isGuard(e) && PED::IS_PED_HUMAN(e);
    for (int seat = -1; seat < 8; ++seat) {  // a car someone you protect sits in stays
        const Ped rider = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, seat);
        if (rider.valid() && (rider == me() || rider == otherCharacter() || PED::IS_PED_A_PLAYER(rider) || isGuard(rider)))
            return false;
    }
    return true;
}
void throwEntity(const Entity& e, Vector3 v) {
    if (!throwable(e) || g_throws.size() >= 160) return;
    const bool ped = ENTITY::IS_ENTITY_A_PED(e) != FALSE;
    if (ped && PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) return;
    if (ped) {
        PED::SET_PED_CAN_RAGDOLL(e, TRUE);
        if (!ENTITY::IS_ENTITY_DEAD(e)) {
            TASK::CLEAR_PED_TASKS_IMMEDIATELY(e, FALSE, FALSE);
            vh::invoke<void>(kNativeTaskKnockedOut, e, 1.0f, FALSE);
        }
    } else {
        ENTITY::SET_ENTITY_DYNAMIC(e, TRUE);
        PHYSICS::ACTIVATE_PHYSICS(e);
    }
    g_throws.push_back({e, v, GetTickCount64() + 600, ped, 0});
}
void tickThrows() {
    const ULONGLONG now = GetTickCount64();
    for (std::size_t i = 0; i < g_throws.size();) {
        Throw& t = g_throws[i];
        if (now > t.until || t.frames >= 3 || !ENTITY::DOES_ENTITY_EXIST(t.e)) {
            g_throws.erase(g_throws.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (!t.ped || PED::IS_PED_RAGDOLL(t.e) || ENTITY::IS_ENTITY_DEAD(t.e)) {
            if (!t.ped) PHYSICS::ACTIVATE_PHYSICS(t.e);
            ENTITY::SET_ENTITY_VELOCITY(t.e, t.v);
            ++t.frames;
        }
        ++i;
    }
}
// Everything within `radius` of you is thrown out and up, harder the closer it is (Riptide's blast).
int g_shockPeople = 0, g_shockCars = 0, g_shockInRange = 0;  // last shockwave: what the scans found
int shockwave() {
    const float radius = kShockRadii[std::clamp(g_shockRadius, 0, 6)];
    const float force = 18.f * kShockStrengths[std::clamp(g_shockStrength, 0, 3)];
    const bool wide = radius > 20.f;
    g_shockPeople = g_shockCars = g_shockInRange = 0;
    const Ped p = me();
    if (!p.valid()) return 0;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    std::vector<Entity> found;
    for (const Ped& q : peopleNearby(radius, wide ? 80 : 32, wide ? 8 : 3)) found.push_back(q);
    std::vector<Entity> cars;
    nearbyListOf(p, cars, false);
    if (wide) {  // cars around the people found, each once
        std::vector<Entity> more;
        for (std::size_t i = 0; i < found.size() && i < 24; i += 3) {
            more.clear();
            nearbyListOf(found[i], more, false);
            for (const Entity& c : more)
                if (std::find(cars.begin(), cars.end(), c) == cars.end()) cars.push_back(c);
        }
    }
    for (const Entity& c : cars) found.push_back(c);
    g_shockPeople = static_cast<int>(found.size() - cars.size());
    g_shockCars = static_cast<int>(cars.size());
    int n = 0;
    for (const Entity& e : found) {
        if (!throwable(e)) continue;
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        Vector3 out = vec(c.x - at.x, c.y - at.y, 0.f);
        const float d = std::sqrt(out.x * out.x + out.y * out.y);
        if (d > radius || std::fabs(c.z - at.z) > radius * 0.6f + 3.f) continue;
        ++g_shockInRange;
        if (d > 0.01f) out = vec(out.x / d, out.y / d, 0.f);
        else out = vec(0.f, 1.f, 0.f);
        const float k = force * std::clamp(1.15f - d / radius, 0.4f, 1.f);
        throwEntity(e, vec(out.x * k, out.y * k, k * 0.5f));
        ++n;
    }
    CAM::SHAKE_GAMEPLAY_CAM(static_cast<int>(joaat("LARGE_EXPLOSION_SHAKE")), 0.6f);
    return n;
}
void shockwaveNow() {
    const int n = shockwave();
    // 2026-12-11: "0 thrown" three times in game; the counts say whether the scan saw nobody or nobody was in range.
    char b[200];
    snprintf(b, sizeof(b), "Shockwave: %d thrown (scan found %d people, %d vehicles; %d in range)%s", n, g_shockPeople,
             g_shockCars, g_shockInRange,
             g_shockPeople + g_shockCars == 0 ? " - the nearby scan returned nothing (details in the ViceHook log)" : "");
    notify(b);
}

// Playing as another ped (Cookie Trainer's model change; Riptide's Hulk Mode uses it for cs_kyle_monster): a ped of
// the model is created next to you, control moves to it with _CHANGE_PLAYER_TO_PED(player, ped, TRUE, FALSE, FALSE),
// and your story character is kept hidden (invisible, no collision, frozen, invincible) 25 m below you. "Back to my
// character" moves control back and deletes the borrowed ped; so does its death (after 2.5 s). Save only as your own
// character: missions and the save expect Jason or Lucia.
constexpr uint64_t kNativeChangePlayerToPed = 0x0AB768C90340657Cull;  // _CHANGE_PLAYER_TO_PED (int, Ped, BOOL, BOOL, BOOL)
Ped g_bodyOriginal, g_bodyFrom, g_bodyTo;
int g_bodyPending = 0;  // 1 moving into the new ped, 2 moving back to the story character
bool g_bodyFirst = false;
Vector3 g_bodyAt{};
float g_bodyHeading = 0.f;
ULONGLONG g_bodyDue = 0, g_bodyDeadSince = 0, g_bodyNextFollow = 0, g_bodyShowUntil = 0, g_bodyArrestEnd = 0;
bool g_bodyArrested = false;
bool g_bodyAutoReturn = true;
bool g_bodyGameFlags = false;  // 2026-12-13: CHANGE_PLAYER_PED with the game's own flags (FALSE, TRUE, FALSE), as ViceHook 0.9.0  // option (2026-12-11): back to the story character on arrest or death

bool transformed() { return g_bodyOriginal.valid() && me() != g_bodyOriginal; }
void hideStoryPed(const Ped& p, bool hide) {
    ENTITY::SET_ENTITY_VISIBLE(p, hide ? FALSE : TRUE);
    ENTITY::SET_ENTITY_COLLISION(p, hide ? FALSE : TRUE, hide ? FALSE : TRUE, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(p, hide ? TRUE : FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(p, hide ? TRUE : FALSE);
}
void deletePed(Ped p) {
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || p == me() || p == g_bodyOriginal) return;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&p));
}
void becomeModel(uint64_t key, const char* what) {
    if (g_bodyPending) return notify("Body change: still switching, try again in a moment");
    const Ped cur = me();
    if (!cur.valid() || !key) return;
    if (myVehicle().valid()) return notify("Body change: get out of the vehicle first");
    if (ENTITY::GET_ENTITY_MODEL(cur) == key) return notify("Body change: you already are that model");
    if (g_camMode != CAM_OFF) freecamStop(nullptr);
    g_bodyAt = ENTITY::GET_ENTITY_COORDS(cur, FALSE);
    g_bodyHeading = ENTITY::GET_ENTITY_HEADING(cur);
    Ped np{};
    if (!spawnPed(key, vec(g_bodyAt.x, g_bodyAt.y, g_bodyAt.z + 0.5f), g_bodyHeading, &np) || !np.valid())
        return notify("Body change: the game did not create the ped (see the ViceHook log)");
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(np, TRUE, TRUE);
    g_bodyFirst = !g_bodyOriginal.valid() || !ENTITY::DOES_ENTITY_EXIST(g_bodyOriginal);
    if (g_bodyFirst) g_bodyOriginal = cur;
    g_bodyFrom = cur;
    g_bodyTo = np;
    g_bodyPending = 1;
    g_bodyDue = GetTickCount64() + 1500;
    vh::invoke<BOOL>(kNativeChangePlayerToPed, PLAYER::GET_PLAYER_INDEX(), np, g_bodyGameFlags ? FALSE : TRUE,
                     g_bodyGameFlags ? TRUE : FALSE, FALSE);
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: body change (%s) to %016llX requested", what, static_cast<unsigned long long>(key));
    logLine(b);
}
// The last person aimed at (2026-12-11: with the menu open nobody can be aimed at). tickAimMemory looks every 100 ms.
Entity g_lastAimed{};
ULONGLONG g_lastAimedAt = 0, g_aimNextLook = 0;
bool aimablePerson(const Entity& target) {
    return target.valid() && ENTITY::DOES_ENTITY_EXIST(target) && ENTITY::IS_ENTITY_A_PED(target) &&
           !PED::IS_PED_A_PLAYER(target) && PED::IS_PED_HUMAN(target);
}
void tickAimMemory() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_aimNextLook || g_open) return;
    g_aimNextLook = now + 100;
    Entity target;
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) &&
        aimablePerson(target)) {
        g_lastAimed = target;
        g_lastAimedAt = now;
    }
}
void becomeAimed() {
    Entity target;
    const ULONGLONG now = GetTickCount64();
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) &&
        aimablePerson(target))
        return becomeModel(ENTITY::GET_ENTITY_MODEL(target), "copy aimed");
    if (g_lastAimedAt && now - g_lastAimedAt <= 30000 && aimablePerson(g_lastAimed) && !ENTITY::IS_ENTITY_DEAD(g_lastAimed)) {
        notify("Body change: the person you aimed at " + std::to_string((now - g_lastAimedAt) / 1000) + " s ago");
        return becomeModel(ENTITY::GET_ENTITY_MODEL(g_lastAimed), "copy last aimed");
    }
    notify("Body change: aim at a person (no animal, no player) - the menu remembers it for 30 s");
}
void backToStoryCharacter(bool quiet) {
    if (g_bodyPending) return;
    const Ped cur = me();
    if (!g_bodyOriginal.valid()) { if (!quiet) notify("Body change: you are your own character"); return; }
    if (cur == g_bodyOriginal) { hideStoryPed(g_bodyOriginal, false); g_bodyOriginal = Ped{}; return; }
    if (!ENTITY::DOES_ENTITY_EXIST(g_bodyOriginal)) {
        g_bodyOriginal = Ped{};
        return notify("Body change: your story character is gone - load the last save");
    }
    g_bodyAt = ENTITY::GET_ENTITY_COORDS(cur, FALSE);
    g_bodyHeading = ENTITY::GET_ENTITY_HEADING(cur);
    hideStoryPed(g_bodyOriginal, false);
    placeAt(g_bodyOriginal, g_bodyAt);
    ENTITY::SET_ENTITY_HEADING(g_bodyOriginal, g_bodyHeading);
    g_bodyFrom = cur;
    g_bodyTo = g_bodyOriginal;
    g_bodyPending = 2;
    g_bodyDue = GetTickCount64() + 1500;
    vh::invoke<BOOL>(kNativeChangePlayerToPed, PLAYER::GET_PLAYER_INDEX(), g_bodyOriginal, g_bodyGameFlags ? FALSE : TRUE,
                     g_bodyGameFlags ? TRUE : FALSE, FALSE);
}
// Phone guard (2026-12-11): opening the phone on a borrowed ped crashed the game (crashes.log 19:27, null read in
// the game's own code). The phone is on the pad's d-pad up; larp maps keys to it in controls.ini (DpadUp = Up, 1).
bool g_phoneGuard = true;
std::vector<int> g_phoneKeys;
bool g_phoneKeysRead = false;
// True when the game runs under VODKA (vodka.exe), the layer VINCØ is developed on since 2026-12-19.
bool runsOnVodka() {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return _wcsicmp(std::filesystem::path(exe).filename().c_str(), L"vodka.exe") == 0;
}
int vkFromName(std::string n) {
    while (!n.empty() && (n.front() == ' ' || n.front() == '\t')) n.erase(n.begin());
    while (!n.empty() && (n.back() == ' ' || n.back() == '\t' || n.back() == '\r')) n.pop_back();
    for (char& c : n) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (n.size() == 1 && ((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= '0' && n[0] <= '9'))) return std::toupper(n[0]);
    static const std::pair<const char*, int> kNames[] = {
        {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT}, {"right", VK_RIGHT}, {"space", VK_SPACE}, {"tab", VK_TAB},
        {"enter", VK_RETURN}, {"return", VK_RETURN}, {"backspace", VK_BACK}, {"home", VK_HOME}, {"end", VK_END},
        {"pageup", VK_PRIOR}, {"pagedown", VK_NEXT}, {"insert", VK_INSERT}, {"delete", VK_DELETE},
        {"numpad8", VK_NUMPAD8}, {"num8", VK_NUMPAD8}, {"mouse4", VK_XBUTTON1}, {"mouse5", VK_XBUTTON2},
        {"mouse3", VK_MBUTTON}, {"middle", VK_MBUTTON}};
    for (const auto& [name, vk] : kNames)
        if (n == name) return vk;
    // VODKA's bindings.ini writes the number pad as Num0..Num9 (NumPad0..NumPad9 is read as well).
    for (const char* prefix : {"numpad", "num"}) {
        const size_t len = std::strlen(prefix);
        if (n.size() == len + 1 && n.compare(0, len, prefix) == 0 && n[len] >= '0' && n[len] <= '9')
            return VK_NUMPAD0 + (n[len] - '0');
    }
    if (n.size() >= 2 && n[0] == 'f') {
        const int f = std::atoi(n.c_str() + 1);
        if (f >= 1 && f <= 12) return VK_F1 + f - 1;
    }
    return 0;
}
void readPhoneKeys() {
    g_phoneKeysRead = true;
    g_phoneKeys.clear();
    // VODKA: the launcher hands the game the path of its key file (bindings.ini) in LARP_MNK_BINDINGS.
    // Larp: controls.ini sits in the game folder, one level above mods\ (the menu's folder).
    // Both write the phone's key as "DpadUp = ...".
    wchar_t envPath[MAX_PATH * 2] = {};
    const DWORD envLen = GetEnvironmentVariableW(L"LARP_MNK_BINDINGS", envPath, static_cast<DWORD>(std::size(envPath)));
    const bool vodka = (envLen > 0 && envLen < std::size(envPath)) || runsOnVodka();
    std::filesystem::path file = menuFile(L"ViceMenu_Settings.ini").parent_path().parent_path() / L"controls.ini";
    std::string source = "controls.ini";
    if (envLen > 0 && envLen < std::size(envPath)) { file = envPath; source = "VODKA bindings.ini"; }
    std::ifstream in(file);
    std::string line, keys;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string name = line.substr(0, eq);
        name.erase(std::remove_if(name.begin(), name.end(), [](char c) { return c == ' ' || c == '\t'; }), name.end());
        for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name == "dpadup") keys = line.substr(eq + 1);
    }
    std::string why = source + " DpadUp";
    // The layers' own defaults when the file has no DpadUp line (VODKA: Up; Larp: Up and 1).
    if (keys.empty()) { keys = vodka ? "Up" : "Up, 1"; why = "default (no DpadUp line in " + source + ")"; }
    std::string names;
    size_t start = 0;
    while (start <= keys.size()) {
        const size_t comma = keys.find(',', start);
        const std::string part = keys.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (const int vk = vkFromName(part)) { g_phoneKeys.push_back(vk); names += (names.empty() ? "" : ", ") + part; }
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    logLine(("ViceMenu: phone guard keys from " + why + ": " + (names.empty() ? "none recognised" : names) +
             " + pad d-pad up").c_str());
}
bool transformed();
void tickPhoneGuard() {
    if (!g_phoneGuard || !transformed()) return;
    if (!g_phoneKeysRead) readPhoneKeys();
    for (int vk : g_phoneKeys) blockGameKey(vk);
    blockGameInput(VH_BLOCK_PAD_DPAD_UP);
}

// Character replacer [Lab] (2026-12-11, "Lucia gegen Mandy dauerhaft"): there is no known native that swaps the
// story character's model (the NativeDB's SET_PLAYER_MODEL is not one, see round 20). It reuses the body change above: whenever
// you are Jason or Lucia with a replacement chosen, after 5 calm seconds the replacement body is taken again - so it
// comes back after a save load, a cutscene, an arrest or a death. Spawn keys = MurmurHash3 x64 low64 of the name
// (the same rule that gives kKyleMonsterKey); names from the nothgm game_data list.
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
ULONGLONG g_replaceCalmSince = 0, g_replaceBlockedUntil = 0;
int g_replaceFails = 0;
int bodyWho();
void tickCharacterReplace() {
    const ULONGLONG now = GetTickCount64();
    if (g_bodyPending) { g_replaceCalmSince = 0; return; }
    const Ped p = me();
    if (transformed() && p.valid()) g_lastBorrowedKey = ENTITY::GET_ENTITY_MODEL(p);
    const int who = bodyWho();
    if (who < 0 || !g_replaceWith[who] || now < g_replaceBlockedUntil) { g_replaceCalmSince = 0; return; }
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
    logLine((std::string("ViceMenu: character replacer: ") + (who ? "Lucia" : "Jason") + " -> " +
             (idx == kReplaceCount - 1 ? "last borrowed body" : kReplaceModels[idx].name)).c_str());
    becomeModel(key, "character replacer");
    // A model that never loads would retry forever: after 3 tries in a row, pause for 60 s.
    if (++g_replaceFails >= 3) { g_replaceFails = 0; g_replaceBlockedUntil = now + 60000; }
}
std::vector<std::string> replaceNames() {
    std::vector<std::string> v;
    for (const auto& m : kReplaceModels) v.push_back(m.label);
    return v;
}

void tickBodyChange() {
    const ULONGLONG now = GetTickCount64();
    const Ped p = me();
    if (g_bodyPending) {
        if (p == g_bodyTo) {
            if (g_bodyPending == 1) {
                if (g_bodyFrom == g_bodyOriginal) hideStoryPed(g_bodyOriginal, true);
                else deletePed(g_bodyFrom);
                placeAt(g_bodyTo, g_bodyAt);
                ENTITY::SET_ENTITY_HEADING(g_bodyTo, g_bodyHeading);
                ENTITY::SET_ENTITY_VISIBLE(g_bodyTo, TRUE);
                g_bodyShowUntil = now + 2000;
                notify("Body change done - use 'Back to my character' before you save");
                g_replaceFails = 0;
            } else {
                deletePed(g_bodyFrom);
                g_bodyOriginal = Ped{};
                notify("Back to your story character");
            }
            g_bodyPending = 0;
        } else if (now > g_bodyDue) {
            if (g_bodyPending == 1) {
                deletePed(g_bodyTo);
                if (g_bodyFirst) g_bodyOriginal = Ped{};
                notify("Body change: control did not move to the new ped - nothing changed");
            } else {
                hideStoryPed(g_bodyOriginal, true);
                notify("Body change: control did not come back - try again");
            }
            logLine("ViceMenu: body change timed out (_CHANGE_PLAYER_TO_PED did not move control in 1.5 s)");
            g_bodyPending = 0;
        }
        return;
    }
    if (!g_bodyOriginal.valid() || !p.valid()) return;
    if (p == g_bodyOriginal) {  // control came back another way (cutscene, the game's own switch)
        hideStoryPed(g_bodyOriginal, false);
        g_bodyOriginal = Ped{};
        return;
    }
    if (now < g_bodyShowUntil && !S.invisible && !g_ghostActive && !ENTITY::IS_ENTITY_VISIBLE(p)) ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
    if (now >= g_bodyNextFollow && ENTITY::DOES_ENTITY_EXIST(g_bodyOriginal)) {
        g_bodyNextFollow = now + 1000;
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, FALSE);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_bodyOriginal, vec(c.x, c.y, c.z - 25.f), TRUE, TRUE, FALSE, -1.0f);
        if (ENTITY::IS_ENTITY_VISIBLE(g_bodyOriginal)) hideStoryPed(g_bodyOriginal, true);
    }
    // Arrested while borrowed (2026-12-11: the borrowed body stayed after an arrest): TASK IS_PED_BEING_ARRESTED
    // 0xBA0129776F5F60C5 (corroborated, int). Once the arrest is over and 2 s have passed, back to the story character.
    if (g_bodyAutoReturn && vh::invoke<int>(0xBA0129776F5F60C5ull, p) != 0) {
        g_bodyArrested = true;
        g_bodyArrestEnd = 0;
    } else if (g_bodyArrested) {
        if (!g_bodyArrestEnd) g_bodyArrestEnd = now;
        if (now - g_bodyArrestEnd > 2000) {
            g_bodyArrested = false;
            g_bodyArrestEnd = 0;
            logLine("ViceMenu: borrowed ped was arrested - back to the story character");
            backToStoryCharacter(true);
            notify("Arrested as the borrowed ped: back to your story character");
            return;
        }
    }
    if (g_bodyAutoReturn && ENTITY::IS_ENTITY_DEAD(p)) {
        if (!g_bodyDeadSince) g_bodyDeadSince = now;
        if (now - g_bodyDeadSince > 2500) {
            g_bodyDeadSince = 0;
            backToStoryCharacter(true);
            notify("The borrowed ped died: back to your story character");
        }
    } else {
        g_bodyDeadSince = 0;
    }
}

// Landing stomp: after 0.6 s or more in the air, the landing throws everything round you (Riptide's ground wave).
void tickStomp() {
    const Ped p = me();
    if (!g_stompLanding || !p.valid() || myVehicle().valid()) { g_wasInAir = false; return; }
    const bool air = ENTITY::IS_ENTITY_IN_AIR(p) != FALSE;
    const ULONGLONG now = GetTickCount64();
    if (air && !g_wasInAir) g_airSince = now;
    if (!air && g_wasInAir && now - g_airSince >= 600) {
        const int n = shockwave();
        if (n) notify("Stomp: " + std::to_string(n) + " thrown");
    }
    g_wasInAir = air;
}

// ---- Body shape (Player page) -----------------------------------------------------------------------------------
// Game build 1.0.2.1 only (version and the first bytes of three routines are checked, else nothing is called).
// The ped object comes from the handle (0x0526E340, the routine Cookie Trainer's metaped uses), its ECS id is at +0x9C;
// 0x04D9FA40 gives the ECS entity; three type indices (globals 0x0ABC3B18 / 0x099A9FE8 / 0x0A95DF30) lead through
// the component slots to the animation store: +0x20 a list of 12-byte entries {id, type, -, slot u16 at +0xA},
// +0x50 its count, +0x68 the current values (float per slot). Body controls have type 0x2DEEFADD; 0x04F95310(store,
// id, value) sets one. The game resets them, so they are written again every frame while a slider is not "Own";
// a control the game keeps setting back (animation-driven) is left alone after 45 fights in 3 s.
// Method: KLVS and Z-ROX (Modmee); ids and layout from Cookie Trainer's bodyshape.cpp (MIT). Jason and Lucia only,
// never while playing another ped. Not ported: Cookie's pose hooks (they patch game code and suspend threads).
namespace bodyraw {
constexpr uint64_t kResolveRva = 0x0526E340, kEntityRva = 0x04D9FA40, kSetRva = 0x04F95310;
constexpr uint64_t kType3Rva = 0x0ABC3B18, kType1Rva = 0x099A9FE8, kType2Rva = 0x0A95DF30;
constexpr uint32_t kBodyDof = 0x2DEEFADDu;
const uint8_t kResolveSig[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8};
const uint8_t kEntitySig[] = {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x09, 0x48, 0x8B};
const uint8_t kSetSig[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x58};
using EntityFn = uint64_t(__fastcall*)(uint32_t);
using SetFn = void(__fastcall*)(uint64_t, uint32_t, float);
int g_state = 0;  // 0 not checked, 1 usable, -1 not usable (build, bytes or a fault)
std::string g_why;
}  // namespace bodyraw
int sehBodyEntity(uint64_t fn, uint32_t ecs, uint64_t* out) {
    __try { *out = reinterpret_cast<bodyraw::EntityFn>(fn)(ecs); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
int sehBodySet(uint64_t fn, uint64_t store, uint32_t id, float value) {
    __try { reinterpret_cast<bodyraw::SetFn>(fn)(store, id, value); return 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return static_cast<int>(GetExceptionCode()); }
}
struct BodyControl { uint32_t more, less; int group, kind; };  // kind 0 shape, 1 fat, 2 muscle
const BodyControl kBodyControls[] = {
    {0xFBC18785u, 0x47164EB7u, 0, 1}, {0xF8CA1901u, 0, 0, 2}, {0x377B0101u, 0x48F90678u, 0, 0}, {0xF9BC636Eu, 0x12B6DD5Fu, 0, 0},
    {0xB3E7142Fu, 0x36C800C8u, 0, 0}, {0x8A7D0C78u, 0xB2EFCB7Fu, 0, 0}, {0xF9DC7B4Cu, 0xC7717EDFu, 0, 0}, {0xA064C82Bu, 0x9B89A2B0u, 0, 0},
    {0xEFC858C0u, 0x74A5940Eu, 1, 1}, {0x860A629Au, 0, 1, 2}, {0xA1AEDE2Au, 0, 1, 0}, {0xB0C81E7Fu, 0x9FFEC641u, 1, 1},
    {0x3F088CD7u, 0, 1, 2}, {0x0978BF99u, 0x596B89F1u, 2, 1}, {0xFC1AAED3u, 0, 2, 2}, {0x6C83D62Bu, 0, 2, 0},
    {0xA64A2B22u, 0xEE16A69Cu, 2, 0}, {0xB65F7951u, 0x1D70BFC2u, 2, 1}, {0x2267FEEBu, 0, 2, 2}, {0x5A502AE2u, 0, 2, 0},
    {0x525A6395u, 0x7636CA63u, 3, 1}, {0x9E37DC2Eu, 0, 3, 2}, {0x4C92B04Au, 0xB3925C52u, 3, 1}, {0x798AA11Fu, 0, 3, 2},
    {0x6D8264CAu, 0xFB039566u, 4, 1}, {0xAB82DA7Bu, 0, 4, 2}, {0xC8A41369u, 0x5A7029E5u, 4, 1}, {0x37657A6Bu, 0, 4, 2},
    {0xC0FD5915u, 0, 4, 2}, {0xA981E727u, 0, 4, 2}, {0x7E5F130Bu, 0x49C5AC98u, 4, 1}, {0x33C4E1EAu, 0, 4, 2},
    {0x722B3991u, 0xE79422CFu, 5, 1}, {0x083E8443u, 0, 5, 2}, {0x334633C1u, 0xEFC4DBFFu, 5, 1}, {0x97D111CFu, 0, 5, 2},
};
const int kBodyStepPct[] = {-50, -25, 0, 25, 50, 75, 100};
constexpr float kBodyMin = -0.5f, kBodyMax = 1.5f;
std::map<uint32_t, float> g_bodyBase[2];           // the character's own values (Jason, Lucia), read once
std::map<uint32_t, float> g_bodyWritten;           // what was written last
std::map<uint32_t, std::pair<int, ULONGLONG>> g_bodyFights;
std::set<uint32_t> g_bodyLetGo;
Ped g_bodyWhoPed;
int g_bodyWho = -1;
ULONGLONG g_bodyWhoAt = 0;

// Read under SEH, not through copyGameMemory: that asks the system about the memory region first, about a hundred times a
// frame here, which is slow on the game's huge heap (lag report 2026-12-16; Kerosene reads this way too).
bool sehPeek(uint64_t address, void* out, std::size_t bytes) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(static_cast<uintptr_t>(address)), bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool bodyPeek(uint64_t address, void* out, std::size_t bytes) {
    return address > 0x10000 && !(address >> 47) && sehPeek(address, out, bytes);
}
template <typename T> bool bodyRead(uint64_t address, T& out) { return bodyPeek(address, &out, sizeof(T)); }
bool bodyUsable() {
    if (bodyraw::g_state) return bodyraw::g_state > 0;
    bodyraw::g_state = -1;
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!vhcompat::known()) bodyraw::g_why = "needs game build 1.0.2.1";
    else if (!base || !gameCodeMatches(base + bodyraw::kResolveRva, bodyraw::kResolveSig, sizeof(bodyraw::kResolveSig)) ||
             !gameCodeMatches(base + bodyraw::kEntityRva, bodyraw::kEntitySig, sizeof(bodyraw::kEntitySig)) ||
             !gameCodeMatches(base + bodyraw::kSetRva, bodyraw::kSetSig, sizeof(bodyraw::kSetSig)))
        bodyraw::g_why = "the game's body routines differ from 1.0.2.1";
    else bodyraw::g_state = 1;
    logLine(bodyraw::g_state > 0 ? "ViceMenu: body shape bound (1.0.2.1 routines found)"
                                 : ("ViceMenu: body shape locked: " + bodyraw::g_why).c_str());
    return bodyraw::g_state > 0;
}
void bodyFault(const char* where, int code) {
    bodyraw::g_state = -1;
    bodyraw::g_why = std::string("a fault in ") + where + " - switched off for this session";
    char b[160];
    snprintf(b, sizeof(b), "ViceMenu: body shape fault 0x%08X in %s - off for this session", static_cast<unsigned>(code), where);
    logLine(b);
}
uint64_t bodyComponent(uint64_t obj, uint64_t type) {
    for (int k = 0; k < 6; ++k) {
        uint8_t slot = 0;
        if (!bodyRead(obj + 0x18 + type * 6 + k, slot)) return 0;
        if (slot != 0x1E) {
            uint64_t v = 0;
            return bodyRead(obj + 0xA0 + uint64_t(slot) * 8, v) ? v : 0;
        }
    }
    return 0;
}
uint64_t bodyStore(const Ped& p) {
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    alignas(16) uint64_t guid[2] = {p.a, p.b};
    uint64_t ped = 0, ent = 0, obj = 0, comp = 0, store = 0;
    int code = sehWsResolve(base + bodyraw::kResolveRva, guid, &ped);
    if (code) { bodyFault("the ped lookup", code); return 0; }
    uint32_t ecs = 0;
    if (!bodyRead(ped + 0x9C, ecs) || !ecs) return 0;
    code = sehBodyEntity(base + bodyraw::kEntityRva, ecs, &ent);
    if (code) { bodyFault("the entity lookup", code); return 0; }
    uint8_t t3 = 0, t1 = 0, t2 = 0, index = 0xFF;
    if (!ent || !bodyRead(base + bodyraw::kType3Rva, t3) || !bodyRead(base + bodyraw::kType1Rva, t1) ||
        !bodyRead(base + bodyraw::kType2Rva, t2))
        return 0;
    const uint64_t x = bodyComponent(ent, t3);
    if (!x || !bodyRead(x + 8, obj) || !obj) return 0;
    const uint64_t a = bodyComponent(obj, t1);
    if (!a || !bodyRead(a + 0x18, comp) || !comp || !bodyRead(comp + 0xC0 + t2, index) || index == 0xFF ||
        !bodyRead(comp + 0x10 + uint64_t(index) * 8, store))
        return 0;
    return store;
}
// The body controls the store holds now: id -> current value (NaN when unreadable). Where a control sits in the store is
// looked up once per store (and every 5 s); per frame only the values of our own controls are read.
struct BodySlot { uint32_t id; uint16_t slot; };
std::vector<BodySlot> g_bodySlots;
struct { uint64_t store = 0, list = 0; uint32_t n = 0; ULONGLONG at = 0; } g_bodySlotsOf;
bool bodyKnownControl(uint32_t id) {
    for (const BodyControl& c : kBodyControls)
        if (id == c.more || (c.less && id == c.less)) return true;
    return false;
}
bool bodyControls(uint64_t store, std::map<uint32_t, float>& out) {
    out.clear();
    uint64_t list = 0, frame = 0;
    uint32_t n = 0;
    if (!bodyRead(store + 0x20, list) || !bodyRead(store + 0x50, n) || !n || n > 4096) return false;
    bodyRead(store + 0x68, frame);
    const ULONGLONG t = GetTickCount64();
    if (g_bodySlotsOf.store != store || g_bodySlotsOf.list != list || g_bodySlotsOf.n != n || t - g_bodySlotsOf.at > 5000) {
        std::vector<uint8_t> raw(static_cast<std::size_t>(n) * 12);
        if (!bodyPeek(list, raw.data(), raw.size())) return false;
        g_bodySlots.clear();
        for (uint32_t k = 0; k < n; ++k) {
            uint32_t id = 0, type = 0;
            uint16_t slot = 0;
            memcpy(&id, &raw[k * 12], 4);
            memcpy(&type, &raw[k * 12 + 4], 4);
            memcpy(&slot, &raw[k * 12 + 0xA], 2);
            if (type == bodyraw::kBodyDof && bodyKnownControl(id)) g_bodySlots.push_back({id, slot});
        }
        g_bodySlotsOf.store = store;
        g_bodySlotsOf.list = list;
        g_bodySlotsOf.n = n;
        g_bodySlotsOf.at = t;
    }
    for (const BodySlot& s : g_bodySlots) {
        float v = std::numeric_limits<float>::quiet_NaN();
        if (frame && !bodyRead(frame + uint64_t(s.slot) * 4, v)) v = std::numeric_limits<float>::quiet_NaN();
        out[s.id] = v;
    }
    return true;
}
// Jason 0, Lucia 1, anyone else -1 (asked every 2 s; VI_GET_PERSCHAR_CHARACTER_HASH often answers 0 for the live
// ped, so Jason's and Lucia's persistent records are asked which ped is theirs, as Cookie Trainer does).
int bodyWho() {
    const Ped p = me();
    if (!p.valid() || transformed()) return -1;
    const ULONGLONG now = GetTickCount64();
    if (p == g_bodyWhoPed && now - g_bodyWhoAt < 2000) return g_bodyWho;
    const Hash ids[2] = {0x072B3FF4u, 0xD058819Fu};
    int who = -1;
    const Hash h = static_cast<Hash>(PERSCHAR::VI_GET_PERSCHAR_CHARACTER_HASH(p));
    for (int w = 0; w < 2 && who < 0; ++w)
        if (h == ids[w]) who = w;
    // The two records are asked for once and kept (again after 30 s without an answer), not created every 2 s.
    static Entity s_records[2];
    static ULONGLONG s_recordsAt = 0;
    for (int pass = 0; pass < 2 && who < 0; ++pass) {
        for (int w = 0; w < 2 && who < 0; ++w)
            if (s_records[w].valid() && PERSCHAR::_GET_PERSCHAR_PED_INDEX(s_records[w]) == p) who = w;
        if (who >= 0 || (s_recordsAt && now - s_recordsAt < 30000)) break;
        s_recordsAt = now;
        for (int w = 0; w < 2; ++w) s_records[w] = PERSCHAR::_CREATE_PERSISTENT_CHARACTER(ids[w]);
    }
    g_bodyWhoPed = p;
    g_bodyWho = who;
    g_bodyWhoAt = now;
    return who;
}
bool bodyAnySet() {
    if (g_bodyFat != 2 || g_bodyMuscle != 2) return true;
    for (int g : g_bodyGroup)
        if (g != 2) return true;
    return false;
}
void bodyShapePass() {
    const int who = bodyWho();
    if (who < 0 || !bodyUsable()) return;
    const uint64_t store = bodyStore(me());
    if (!store) return;
    std::map<uint32_t, float> now;
    if (!bodyControls(store, now)) return;
    std::map<uint32_t, float>& base = g_bodyBase[who];
    for (const auto& c : now)
        if (!base.count(c.first) && std::isfinite(c.second)) base[c.first] = std::clamp(c.second, kBodyMin, kBodyMax);
    std::map<uint32_t, float> want;
    for (const BodyControl& c : kBodyControls) {
        const int pct = kBodyStepPct[std::clamp(g_bodyGroup[c.group], 0, 6)] +
                        (c.kind == 1 ? kBodyStepPct[std::clamp(g_bodyFat, 0, 6)] : c.kind == 2 ? kBodyStepPct[std::clamp(g_bodyMuscle, 0, 6)] : 0);
        if (!pct || !now.count(c.more)) continue;
        const float s = std::clamp(pct, -100, 100) / 100.f;
        const bool pair = c.less && now.count(c.less);
        auto baseOf = [&](uint32_t id) { auto it = base.find(id); return it != base.end() ? it->second : 0.f; };
        want[c.more] = std::clamp(baseOf(c.more) + (pair ? std::max(s, 0.f) : s), kBodyMin, kBodyMax);
        if (pair) want[c.less] = std::clamp(baseOf(c.less) + std::max(-s, 0.f), kBodyMin, kBodyMax);
    }
    const uint64_t setFn = reinterpret_cast<uintptr_t>(getGameBase()) + bodyraw::kSetRva;
    for (auto it = g_bodyWritten.begin(); it != g_bodyWritten.end();) {  // back at "Own": the character's value once
        if (want.count(it->first)) { ++it; continue; }
        auto b = base.find(it->first);
        if (b != base.end()) {
            const int code = sehBodySet(setFn, store, it->first, b->second);
            if (code) return bodyFault("the body setter", code);
        }
        it = g_bodyWritten.erase(it);
    }
    const ULONGLONG t = GetTickCount64();
    for (const auto& w : want) {
        if (g_bodyLetGo.count(w.first)) continue;
        const float cur = now[w.first];
        if (std::isfinite(cur) && std::fabs(cur - w.second) <= 1e-4f) continue;
        auto& fight = g_bodyFights[w.first];
        if (t - fight.second > 3000) fight = {0, t};
        if (++fight.first > 45) {
            g_bodyLetGo.insert(w.first);
            char b[128];
            snprintf(b, sizeof(b), "ViceMenu: body control %08X keeps being set back by the game - left to the game", w.first);
            logLine(b);
            continue;
        }
        const int code = sehBodySet(setFn, store, w.first, w.second);
        if (code) return bodyFault("the body setter", code);
        g_bodyWritten[w.first] = w.second;
    }
}
// One pass a frame at most, and never more than 5 % of the time: a pass that took 2 ms is followed by a 40 ms break.
void tickBodyShape(bool force = false) {
    if ((!bodyAnySet() && g_bodyWritten.empty()) || bodyraw::g_state < 0) return;
    static LARGE_INTEGER s_hz{}, s_next{};
    static double s_sum = 0, s_worst = 0;
    static int s_count = 0;
    if (!s_hz.QuadPart) QueryPerformanceFrequency(&s_hz);
    LARGE_INTEGER from{}, to{};
    QueryPerformanceCounter(&from);
    if (!force && from.QuadPart < s_next.QuadPart) return;
    bodyShapePass();
    QueryPerformanceCounter(&to);
    const LONGLONG took = to.QuadPart - from.QuadPart;
    s_next.QuadPart = to.QuadPart + std::min<LONGLONG>(took * 20, s_hz.QuadPart / 2);
    const double ms = 1000.0 * static_cast<double>(took) / static_cast<double>(s_hz.QuadPart);
    s_sum += ms;
    s_worst = std::max(s_worst, ms);
    if (++s_count == 300) {  // once a session: what the sliders cost
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: body shape costs %.3f ms a pass (worst %.2f ms, %zu controls)", s_sum / s_count, s_worst,
                 g_bodySlots.size());
        logLine(b);
    }
}
void bodyShapeReset() {
    g_bodyFat = g_bodyMuscle = 2;
    for (int& g : g_bodyGroup) g = 2;
    g_bodyLetGo.clear();
    g_bodyFights.clear();
}

// ---- Map blips (People page) -----------------------------------------------------------------------------------
// BLIP_ADD_FOR_COORDS(style, where), then _BLIP_SET_ATTACHED_ENTITY(blip, entity, 0x48C76438, 0, TRUE) pins it so the
// game moves it (and removes it when the entity goes); REMOVE_BLIP takes the blip by pointer (a 16-byte cell), as
// Cookie Trainer's engine does. Styles seen drawing there: companion (teal) for guards, objective (pink) for the pick.
struct MapMark { Entity e; int blip; bool guard; };
std::vector<MapMark> g_marks;
ULONGLONG g_nextMarks = 0;

void removeBlip(int& blip) {
    if (!blip) return;
    if (HUD::DOES_BLIP_EXIST(blip)) {
        alignas(16) uint64_t cell[2] = {static_cast<uint64_t>(static_cast<uint32_t>(blip)), 0};
        HUD::REMOVE_BLIP(static_cast<Any>(reinterpret_cast<uintptr_t>(cell)));
    }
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
        const Hash style = joaat(w.second ? "blip_style_companion" : "blip_style_objective");
        int blip = MAP::BLIP_ADD_FOR_COORDS(style, ENTITY::GET_ENTITY_COORDS(w.first, FALSE));
        if (!blip) continue;
        const int got = _UNNAMED::_0x62918CED7CBC0752(blip, w.first, static_cast<int>(0x48C76438u), 0, TRUE);
        if (got != 0 && got != -1) blip = got;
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
    if (g_driveMode == 2) driveStop(nullptr);  // the waypoint drive and the body sliders are no Lab rows: they stay
    backToStoryCharacter(true);  // map marks stay: they left Labs with People Nearby (2026-12-12)
}
// The state line on the Player page: whether the body rows can work here.
std::string bodyShapeState() {
    if (transformed()) return "Body shape: only as Jason or Lucia (you play another ped)";
    if (!bodyUsable()) return "Body shape: locked - " + bodyraw::g_why;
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

// Prop sweep (2026-12-14). The nearby natives only return peds and vehicles, and no verified object iterator
// exists, so props used to come from the aimed-at entity only: in-game play found about 100 times more cars and
// people than props. The sweep casts a fan of line probes around the player each scan with the probe that Impact
// effect uses (START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE + GET_SHAPE_TEST_RESULT with the hit entity in two
// cells, confirmed in game 2026-12-11 by the delete gun) and hands every hit entity to the normal pipeline.
// The world itself (buildings, terrain) is no entity and is skipped. 24 rays per scan, at most 40 m.
bool sweepHit(Vector3 from, Vector3 to, Entity* hitEntity) {
    const int handle = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, me(), 7);
    alignas(16) uint64_t hit[2] = {}, end[2] = {}, normal[2] = {}, entity[2] = {};
    const uint32_t status = vh::invoke<uint32_t>(0xAEF704E212175383ull, handle, hit, end, normal, entity, FALSE);  // GET_SHAPE_TEST_RESULT
    if (status != 2 || !(hit[0] & 0xFF)) return false;
    memcpy(hitEntity, entity, sizeof(Entity));
    return hitEntity->valid();
}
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
    g_lastPlayerModel = g_swapOriginalModel ? g_swapOriginalModel : ENTITY::GET_ENTITY_MODEL(ctx.player);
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
    Entity target{};
    if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&target)) &&
        target.valid()) {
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

void refreshCandidateView(bool force) {
    const ULONGLONG now = GetTickCount64();
    if (!force && now - g_candidateViewAt < 1000) return;
    if (force) refreshCandidateNames();
    g_candidateViewAt = now;
    auto all = g_candidates.Snapshot(g_candidateCategoryFilter);
    g_candidateView.clear();
    for (auto& c : all)
        if (candidatePassesStatusFilter(c)) g_candidateView.push_back(std::move(c));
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
// Library stayed empty. This user action adds the dictionary's named props (ViceHook_ModelNames.tsv, entity type
// "object", 64-bit spawn keys = MurmurHash3 low64 of the name) to the Prop Library. Existing records stay unchanged.
void importDictionaryProps() {
    if (!g_catalogLogger) return notify("Logger unavailable");
    const auto props = g_catalogLogger->DictionaryEntries("object", "spawn_key64");
    if (props.empty()) return notify("The model-name dictionary has no props (ViceHook_ModelNames.tsv beside the menu)");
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

std::string shorten(const std::string& value, size_t maxChars) {
    if (value.size() <= maxChars) return value;
    if (maxChars <= 3) return value.substr(0, maxChars);
    return value.substr(0, maxChars - 3) + "...";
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
        return {{"CLICK", "Select"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"}, {"NUM 7/9", "Class"},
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
enum Key { K_NONE, K_OPEN, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_SELECT, K_BACK, K_PREV, K_NEXT, K_ALT,
           K_TAB_PREV, K_TAB_NEXT, K_HUB, K_SEARCH, K_PIN, K_COUNT };
volatile LONG g_pressed[K_COUNT];
volatile LONG g_held[K_COUNT];

Key keyOfPrimary(DWORD vk) {
    switch (vk) {
        case VK_F4: return K_OPEN;
        case VK_NUMPAD8: return K_UP;
        case VK_NUMPAD2: return K_DOWN;
        case VK_NUMPAD4: return K_LEFT;
        case VK_NUMPAD6: return K_RIGHT;
        case VK_NUMPAD5: return K_SELECT;
        case VK_NUMPAD0: return K_BACK;
        case VK_ESCAPE: return K_BACK;  // search and the name dialog use Esc first (onKey)
        case VK_PRIOR: return K_PREV; // Page Up: previous group
        case VK_NEXT: return K_NEXT;  // Page Down: next group
        case VK_NUMPAD7: return K_TAB_PREV;  // previous page inside the group
        case VK_NUMPAD9: return K_TAB_NEXT;  // next page inside the group
        case VK_DECIMAL: return K_ALT; // Numpad . : secondary action (name a model / reject a candidate)
        case VK_MULTIPLY: return K_HUB;  // Numpad * : workspace launcher
        case VK_DIVIDE: return K_SEARCH; // Numpad / : global search
        case VK_ADD: return K_PIN;       // Numpad + : pin the row to Home / take it off (menu redesign 2026-12-19)
        default: return K_NONE;  // keyboard and mouse only: pad buttons are not menu keys
    }
}
// Second keys (ViceHook 0.7.0, Menu Keys page): the arrows, Enter and Backspace by default.
int g_secondKey[K_COUNT] = {};
Key keyOf(DWORD vk) {
    const Key k = keyOfPrimary(vk);
    if (k != K_NONE) return k;
    for (int i = 1; i < K_COUNT; ++i)
        if (g_secondKey[i] && g_secondKey[i] == static_cast<int>(vk)) return static_cast<Key>(i);
    // The numpad with NumLock off, or with Shift held (nitro, sprint): Windows reports other keys. 8/2/4/6 are the arrows
    // then, which are second keys; 9 and 3 are Page Up and Page Down (report 2026-12-17: NUM 5 did nothing).
    switch (vk) {
        case VK_CLEAR: return K_SELECT;    // NUM 5
        case VK_HOME: return K_TAB_PREV;   // NUM 7
        case VK_INSERT: return K_BACK;     // NUM 0
        case VK_DELETE: return K_ALT;      // NUM .
        default: return K_NONE;
    }
}

// "Identify model" dialog: user name + class for one library model. The text is typed on the
// keyboard thread (onKey) and drawn on the script fiber, so it is guarded by g_nameTextLock;
// saving happens on the fiber (handleNameDialogInput).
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

// Characters for the layout in use (umlauts, AltGr), from the raw key state: the menu blocks game
// input, so the hooked GetAsyncKeyState may report modifiers as released.
std::string typedUtf8(DWORD vk, BYTE scanCode) {
    const bool typable = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') || vk == VK_SPACE ||
                         (vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_8) || vk == VK_OEM_102;
    if (!typable) return {};
    BYTE state[256] = {};
    for (int k : {VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_MENU, VK_LMENU, VK_RMENU})
        if (keyDownRaw(k)) state[k] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 0x01;
    wchar_t buffer[4] = {};
    // Flag 4: do not change the keyboard state (dead keys stay intact for the game).
    const int n = ToUnicodeEx(vk, scanCode, state, buffer, 4, 0x4, GetKeyboardLayout(0));
    if (n != 1 || buffer[0] < 0x20) return {};
    char out[8];
    const int len = WideCharToMultiByte(CP_UTF8, 0, buffer, 1, out, sizeof(out), nullptr, nullptr);
    return len > 0 ? std::string(out, static_cast<size_t>(len)) : std::string();
}

void popUtf8(std::string& text) {
    while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
    if (!text.empty()) text.pop_back();
}

// Keyboard thread. Returns true when the key was used by the dialog.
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

// Keyboard thread: the custom trace pattern. Returns true when the key was used.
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

// Keyboard thread: typing into the header search. Returns true when the key was used.
bool globalSearchKey(DWORD vk) {
    std::lock_guard<std::mutex> lock(g_globalSearchLock);
    std::string& text = g_globalSearchText;
    if (vk == VK_BACK) { if (!text.empty()) text.pop_back(); return true; }
    if (vk == VK_RETURN) { g_globalSearchActive = false; return true; }
    if (vk == VK_ESCAPE) { text.clear(); g_globalSearchActive = false; return true; }
    const bool letter = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    if (text.size() >= 48) return letter || vk == VK_SPACE;
    if (letter) { text.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(vk)))); return true; }
    if (vk == VK_SPACE) { text.push_back(' '); return true; }
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { text.push_back('-'); return true; }
    if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL) { text.push_back('.'); return true; }  // feature ids: vehicle.repair
    return false;
}

// Game pad (0.8.3, opt-in): RB + d-pad left opens and closes; with the menu open the d-pad, A, B, LB, RB and Y are menu
// keys (the menu keeps them from the game). Pad buttons reach here as VK_GAMEPAD_* from ViceHook (XInput and SDL pads).
volatile LONG g_padRb = 0;
Key padKeyOf(DWORD vk, bool up) {
    if (vk == VK_GAMEPAD_RIGHT_SHOULDER) InterlockedExchange(&g_padRb, up ? 0 : 1);
    if (vk == VK_GAMEPAD_DPAD_LEFT && g_padRb) return K_OPEN;  // RB + d-pad left, open or not
    if (!g_open) return K_NONE;  // closed: the pad is the game's
    switch (vk) {
        case VK_GAMEPAD_DPAD_UP: return K_UP;
        case VK_GAMEPAD_DPAD_DOWN: return K_DOWN;
        case VK_GAMEPAD_DPAD_LEFT: return K_LEFT;
        case VK_GAMEPAD_DPAD_RIGHT: return K_RIGHT;
        case VK_GAMEPAD_A: return K_SELECT;
        case VK_GAMEPAD_B: return K_BACK;
        case VK_GAMEPAD_LEFT_SHOULDER: return K_TAB_PREV;
        case VK_GAMEPAD_RIGHT_SHOULDER: return K_TAB_NEXT;
        case VK_GAMEPAD_Y: return K_PIN;
        default: return K_NONE;
    }
}

std::string vkName(int vk);  // upstream_features.inc
void onKey(DWORD vk, WORD, BYTE scanCode, BOOL, BOOL, BOOL, BOOL isUpNow) {
    if (!isUpNow && g_open && g_keyCaptureFor >= 0 && vk != VK_F4) { g_keyCaptureGot = static_cast<int>(vk); return; }
    if (!isUpNow && g_open && g_textEdit && textEditKey(vk, scanCode)) return;
    const bool openKey = vk == VK_F4 || (g_secondKey[K_OPEN] && static_cast<int>(vk) == g_secondKey[K_OPEN]);
    if (!isUpNow && !g_open && !openKey) luaQueueKey(vk);  // Lua mods' hotkeys run on the script tick
    if (!isUpNow && g_open && g_sigPatternEdit && signalPatternKey(vk, scanCode)) return;
    if (!isUpNow && g_open && g_nameDialog.open && nameDialogKey(vk, scanCode)) return;
    if (!isUpNow && g_open && g_confirm.open && vk == VK_RETURN) { InterlockedExchange(&g_confirmEnter, 1); return; }
    if (!isUpNow && g_open && g_globalSearchActive && vk != VK_F4 && globalSearchKey(vk)) return;
    if (!isUpNow && g_open && g_searchActive && vk != VK_F4) {
        const int page = g_stack.empty() ? MAIN : g_stack.back();
        std::string* search = page == WEAPON_LIBRARY_P ? &g_weaponSearchText
                              : page == CLOTHING_LIBRARY_P ? &g_clothSearchText : &g_librarySearchText;
        if (vk == VK_BACK) {
            if (!search->empty()) search->pop_back();
            rebuildSearchFilter(page);
            return;
        }
        if (vk == VK_RETURN) { g_searchActive = false; return; }
        if (vk == VK_ESCAPE) { search->clear(); g_searchActive = false; rebuildSearchFilter(page); return; }
        if (search->size() >= 48) return;
        if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
            search->push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(vk))));
            rebuildSearchFilter(page);
            return;
        }
        if (vk == VK_SPACE) { search->push_back(' '); rebuildSearchFilter(page); return; }
        if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { search->push_back('-'); rebuildSearchFilter(page); return; }
        if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL) { search->push_back('.'); rebuildSearchFilter(page); return; }
    }
    Key k = keyOf(vk);
    if (k == K_NONE && g_padMenu) k = padKeyOf(vk, isUpNow != FALSE);
    if (k == K_NONE) return;
    g_held[k] = !isUpNow;
    if (!isUpNow) InterlockedIncrement(&g_pressed[k]);
}

ULONGLONG g_repeatAt[K_COUNT];
bool take(Key k) {
    if (InterlockedExchange(&g_pressed[k], 0)) {
        g_repeatAt[k] = GetTickCount64() + 350;
        return true;
    }
    // Auto-repeat for held navigation keys.
    if (g_held[k] && k >= K_UP && k <= K_RIGHT && GetTickCount64() >= g_repeatAt[k]) {
        g_repeatAt[k] = GetTickCount64() + 70;
        return true;
    }
    return false;
}

std::string lowerCopy(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool containsInsensitive(const std::string& value, const std::string& query) {
    if (query.empty()) return true;
    return lowerCopy(value).find(lowerCopy(query)) != std::string::npos;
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

std::vector<int>& filteredWeaponIndices() { return g_visibleWeapons; }

// Weapon categories in catalogue order (Weapon Library workspace column).
const std::vector<std::string>& weaponCategories() {
    static const std::vector<std::string> categories = [] {
        std::vector<std::string> list;
        for (size_t i = 0; i < vhweapons::kWeaponCount; ++i) {
            const std::string category = vhweapons::kWeapons[i].category;
            if (std::find(list.begin(), list.end(), category) == list.end()) list.push_back(category);
        }
        return list;
    }();
    return categories;
}

void rebuildWeaponFilter() {
    g_visibleWeapons.clear();
    g_visibleWeapons.reserve(vhweapons::kWeaponCount);
    const auto& categories = weaponCategories();
    g_weaponCategory = std::clamp(g_weaponCategory, 0, static_cast<int>(categories.size()));
    for (size_t i = 0; i < vhweapons::kWeaponCount; ++i) {
        const auto& weapon = vhweapons::kWeapons[i];
        if (g_weaponCategory > 0 && categories[static_cast<size_t>(g_weaponCategory - 1)] != weapon.category) continue;
        if (containsInsensitive(weapon.modelName, g_weaponSearchText) ||
            containsInsensitive(weapon.category, g_weaponSearchText)) g_visibleWeapons.push_back(static_cast<int>(i));
    }
    const int maxIndex = g_visibleWeapons.empty() ? 0 : static_cast<int>(g_visibleWeapons.size() - 1);
    g_weaponSelection = std::clamp(g_weaponSelection, 0, maxIndex);
}

// ---- Clothing Library (2026-12-11) -------------------------------------------------------------------------------
// ViceHook_Clothing.tsv beside the menu (tools/build_clothing_catalog.py from the local vi-data items.json): read once
// at the first visit, never compiled in. ADD TO WARDROBE [Lab] uses the build-checked add-items call (see below).
struct ClothingItem { uint32_t hash = 0; std::string category, base, variant, who, price, swatch; };
std::vector<ClothingItem> g_clothes;
std::vector<std::string> g_clothCategories;  // by size, largest first
std::vector<int> g_visibleClothes;
bool g_clothesLoaded = false;

// ---- Add to wardrobe [Lab] (2026-12-12) ----------------------------------------------------------------------------
// The game's own "add items" function that Wallet cash uses (vhwallet::kRvaInvAddItems, build-checked byte by byte,
// argument meaning from the gta6_v6.5 table) with the clothing item id instead of CURRENCY_CASH, amount 1, the same
// ITEM_ADD_REASON. Only for the character the item is tagged for, never twice: the owned count is read first and
// 1.5 s later with _INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID (SDK signature). Saving keeps what was added.
struct WardrobeCheck { bool pending = false; ULONGLONG due = 0; uint32_t item = 0; int before = 0; std::string name; } g_wardrobeCheck;
uint32_t g_wardrobeArmed = 0;  // item id of the first click (a second click within 4 s adds)
ULONGLONG g_wardrobeArmedAt = 0;
std::string localInventory(const char* who, uint64_t& base, uint64_t& inventory);
int sehInvAddItem(vhwallet::InvAddItemsFn fn, uint64_t inner, vhwallet::AddResult* result, uint32_t item, uint64_t amount);
int bodyWho();
int wardrobeCount(uint32_t item) {
    constexpr uint64_t kCountWithItemId = 0x0368842118780FA2ull;
    if (!nativeExists(kCountWithItemId) || !me().valid()) return -1;
    const int inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me());
    return INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID(inv, static_cast<Hash>(item), FALSE);
}
void wardrobeAdd(const ClothingItem& c) {
    using namespace vhwallet;
    const std::string name = c.base + (c.variant.empty() ? "" : " (" + c.variant + ")");
    const int who = bodyWho();
    if (who < 0) return notify("Wardrobe: only as Jason or Lucia (not in a borrowed body)");
    const char* me_ = who ? "Lucia" : "Jason";
    if (c.who != "-" && c.who != me_) return notify("Wardrobe: " + name + " is for " + c.who + " - you play " + me_);
    if (g_wardrobeCheck.pending) return notify("Wardrobe: the last item is still being checked - try again in a moment");
    const int before = wardrobeCount(c.hash);
    if (before > 0) return notify("Wardrobe: you already own " + name);
    uint64_t base = 0, inventory = 0;
    const std::string why = localInventory("Wardrobe", base, inventory);
    if (!why.empty()) return notify(why);
    if (!gameCodeMatches(base + kRvaInvAddItems, kInvAddItemsBytes, sizeof(kInvAddItemsBytes)))
        return notify("Wardrobe: game code differs from build 1794606036 - nothing called");
    uint64_t inner = 0;
    if (!readGame(inventory + kInventoryInnerOffset, inner) || !plausiblePointer(inner))
        return notify("Wardrobe: player inventory not available (load a save first)");
    AddResult result{};
    if (!readGame(base + kRvaTxnNone, result.txn)) return notify("Wardrobe: game value not readable");
    const uint32_t txnNone = result.txn;
    const int fault = sehInvAddItem(reinterpret_cast<InvAddItemsFn>(base + kRvaInvAddItems), inner, &result, c.hash, 1);
    char b[256];
    snprintf(b, sizeof(b), "Wardrobe: add %s 0x%08X -> %s (txn 0x%08X%s, owned before %d)", name.c_str(), c.hash,
             fault ? "faulted" : "called", static_cast<unsigned>(result.txn), result.txn == txnNone ? " = none" : "", before);
    logLine((std::string("ViceMenu: ") + b).c_str());
    if (fault) return notify("Wardrobe: adding faulted - nothing changed");
    g_wardrobeCheck = {true, GetTickCount64() + 1500, c.hash, before, name};
    notify("Wardrobe: " + name + " sent - checking in 1.5 s");
}
// Add all shown [Lab] (2026-12-13, requested as an "add all" function): every item of the current filter that is for the
// character you play and not owned yet, through the same add-items call, 6 per script tick (no per-item notify; one
// summary at the end, every call in the log). Esc-free: "Stop adding" on the same button.
std::vector<int> g_wardrobeQueue;  // indices into g_clothes
size_t g_wardrobeQueueAt = 0;
int g_wardrobeAdded = 0, g_wardrobeSkipped = 0, g_wardrobeFailed = 0;
bool g_wardrobeAllArmed = false;
ULONGLONG g_wardrobeAllArmedAt = 0;
// 1 added, 0 skipped (other character, already owned), -1 could not call (stops the run)
int wardrobeAddQuiet(const ClothingItem& c, std::string* why) {
    using namespace vhwallet;
    const int who = bodyWho();
    if (who < 0) return *why = "Wardrobe: only as Jason or Lucia (not in a borrowed body)", -1;
    if (c.who != "-" && c.who != (who ? "Lucia" : "Jason")) return 0;
    if (wardrobeCount(c.hash) > 0) return 0;
    uint64_t base = 0, inventory = 0;
    *why = localInventory("Wardrobe", base, inventory);
    if (!why->empty()) return -1;
    if (!gameCodeMatches(base + kRvaInvAddItems, kInvAddItemsBytes, sizeof(kInvAddItemsBytes)))
        return *why = "Wardrobe: game code differs from build 1794606036 - nothing called", -1;
    uint64_t inner = 0;
    if (!readGame(inventory + kInventoryInnerOffset, inner) || !plausiblePointer(inner))
        return *why = "Wardrobe: player inventory not available (load a save first)", -1;
    AddResult result{};
    if (!readGame(base + kRvaTxnNone, result.txn)) return *why = "Wardrobe: game value not readable", -1;
    const int fault = sehInvAddItem(reinterpret_cast<InvAddItemsFn>(base + kRvaInvAddItems), inner, &result, c.hash, 1);
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: Wardrobe (all): add 0x%08X %s -> %s (txn 0x%08X)", c.hash, c.base.c_str(),
             fault ? "faulted" : "called", static_cast<unsigned>(result.txn));
    logLine(b);
    if (fault) return *why = "Wardrobe: adding faulted - stopped", -1;
    return 1;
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
    notify("Wardrobe: adding up to " + std::to_string(g_wardrobeQueue.size()) + " items (only those for you, not owned)...");
}
void tickWardrobeQueue() {
    if (g_wardrobeQueue.empty()) return;
    for (int n = 0; n < 6 && g_wardrobeQueueAt < g_wardrobeQueue.size(); ++n, ++g_wardrobeQueueAt) {
        const int index = g_wardrobeQueue[g_wardrobeQueueAt];
        if (index < 0 || static_cast<size_t>(index) >= g_clothes.size()) continue;
        std::string why;
        const int r = wardrobeAddQuiet(g_clothes[static_cast<size_t>(index)], &why);
        if (r < 0) {
            g_wardrobeQueue.clear();
            logForNotify(why);
            return notify(why + " (" + std::to_string(g_wardrobeAdded) + " added before)");
        }
        (r ? g_wardrobeAdded : g_wardrobeSkipped)++;
    }
    if (g_wardrobeQueueAt < g_wardrobeQueue.size()) return;
    g_wardrobeQueue.clear();
    const std::string text = "Wardrobe: " + std::to_string(g_wardrobeAdded) + " items added, " +
                             std::to_string(g_wardrobeSkipped) + " skipped (other character or already yours) - save to keep them";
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
#include "training.inc"
#include "kerosene_ports.inc"

void loadClothing() {
    g_clothesLoaded = true;
    g_clothes.clear();
    std::ifstream in(menuFile(L"ViceHook_Clothing.tsv"), std::ios::binary);
    std::string line;
    std::unordered_map<std::string, int> counts;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        size_t a = 0;
        for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1) f.push_back(line.substr(a, b - a));
        f.push_back(line.substr(a));
        if (f.size() < 7) continue;
        ClothingItem c;
        c.hash = static_cast<uint32_t>(std::strtoul(f[0].c_str(), nullptr, 16));
        if (!c.hash) continue;
        c.category = f[1]; c.base = f[2]; c.variant = f[3]; c.who = f[4]; c.price = f[5]; c.swatch = f[6];
        ++counts[c.category];
        g_clothes.push_back(std::move(c));
    }
    g_clothCategories.clear();
    for (const auto& [name, n] : counts) g_clothCategories.push_back(name);
    std::sort(g_clothCategories.begin(), g_clothCategories.end(),
              [&](const std::string& x, const std::string& y) { return counts[x] != counts[y] ? counts[x] > counts[y] : x < y; });
    logLine(("ViceMenu: Clothing Library: " + std::to_string(g_clothes.size()) + " items in " +
             std::to_string(g_clothCategories.size()) + " categories from ViceHook_Clothing.tsv").c_str());
}
int clothCategoryCount(const std::string& category) {
    int n = 0;
    for (const auto& c : g_clothes) n += c.category == category;
    return n;
}
void rebuildClothingFilter() {
    if (!g_clothesLoaded) loadClothing();
    g_visibleClothes.clear();
    g_clothCategory = std::clamp(g_clothCategory, 0, static_cast<int>(g_clothCategories.size()));
    const std::string* only = g_clothCategory > 0 ? &g_clothCategories[static_cast<size_t>(g_clothCategory - 1)] : nullptr;
    for (size_t i = 0; i < g_clothes.size(); ++i) {
        const auto& c = g_clothes[i];
        if (only && c.category != *only) continue;
        if (g_clothSearchText.empty() || containsInsensitive(c.base, g_clothSearchText) ||
            containsInsensitive(c.variant, g_clothSearchText) || containsInsensitive(c.category, g_clothSearchText) ||
            containsInsensitive(c.who, g_clothSearchText))
            g_visibleClothes.push_back(static_cast<int>(i));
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

void refreshSearchResults() {
    const std::string query = globalSearchQuery();
    if (query == g_searchBuiltFor) return;
    g_searchBuiltFor = query;
    g_searchResults.clear();
    g_searchCursor = 0;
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
    return g_secondKey[K_OPEN] && keyDownRaw(g_secondKey[K_OPEN]);  // the second open key (Menu Keys) closes it too
}

void setMenuOpen(bool open) {
    if (g_open == open) return;
    g_open = open;
    if (open) rdCheckLayout();  // once: rows that point at nothing, storage rows no tab shows (log)
    g_sigPatternEdit = false;
    sig(vhsignals::kMenu, open ? "menu opened" : "menu closed");
    g_holdBlockAfterClose = !open;
    g_searchActive = false;
    g_nameDialog.open = false;
    g_hubOpen = false;
    g_confirm.open = false;
    g_globalSearchActive = false;
    g_mouseWasDown = false;
    g_scrollDrag = {};
    overlaySetMouseMode(open && !(g_panelStyle == 1 && g_miniPlay));
    if (!open) {
        g_hitRegions.clear();
        g_thumbPages.ReleaseAll();  // closed menu: no decoded preview pages
    }
}

int currentPageForSignals() { return g_stack.empty() ? MAIN : g_stack.back(); }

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
    if (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P || page == PROP_LIBRARY_P) g_modelDbPage = page;
    clearGlobalSearch();
    if (page != currentPageForSignals()) sig(vhsignals::kMenu, std::string("page ") + pageTabLabel(page));
    g_groups.remember(rdNavTab(page));
    g_stack.clear();
    g_stack.push_back(MAIN);
    if (page != MAIN) {  // a sub-page sits on its tab: Esc goes back to the tab
        if (const int parent = rdParentTab(page); parent >= 0) g_stack.push_back(parent);
        g_stack.push_back(page);
    } else {
        rdRebuildHome();
    }
}

int currentPage() { return g_stack.empty() ? MAIN : g_stack.back(); }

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
    if (g_stack.size() > 2 && !isWorkspacePage(g_stack[g_stack.size() - 2])) selectMenuPage(g_stack[g_stack.size() - 2]);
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

// Round 11: peds and animals were reported as spawned but nobody saw them. Every spawn is now logged with what the
// game says about the new entity right away and again 2 s later (exists, visible, distance, model), and the entity is
// marked as a mission entity (SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE), corroborated) so the population cleanup
// does not remove it at once.
struct SpawnCheck { Entity e; std::string what; uint64_t key = 0; int at = 0; };
std::vector<SpawnCheck> g_spawnChecks;

void logSpawnState(const Entity& e, const std::string& what, uint64_t key, const char* when) {
    const bool exists = e.valid() && ENTITY::DOES_ENTITY_EXIST(e);
    char b[300];
    if (!exists) {
        snprintf(b, sizeof(b), "ViceMenu: spawn %s %016llX %s: entity %016llX:%016llX does not exist", what.c_str(),
                 static_cast<unsigned long long>(key), when, static_cast<unsigned long long>(e.a),
                 static_cast<unsigned long long>(e.b));
    } else {
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(e, FALSE), mine = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        const float dx = at.x - mine.x, dy = at.y - mine.y, dz = at.z - mine.z;
        snprintf(b, sizeof(b),
                 "ViceMenu: spawn %s %016llX %s: exists, visible %s, model %016llX, %.1f m away (dz %.1f), at %.1f %.1f %.1f",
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
        if (!ENTITY::DOES_ENTITY_EXIST(it->e)) notify("Spawned " + it->what + " is gone again (see the ViceHook log (ViceLogs))");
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
    logLine((std::string("ViceMenu: spawn and get in: ") + what + " - put at the wheel").c_str());
}
void rememberSpawn(const Entity& e, std::string what, uint64_t key = 0) {
    if (!e.valid()) return;
    if (ENTITY::DOES_ENTITY_EXIST(e)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
        if (what == "vehicle") noKeyWatch(e);
        // Round 13: spawned peds and animals existed, moved and had the right model, but IS_ENTITY_VISIBLE said no
        // (log 21:55-21:57). SET_ENTITY_VISIBLE(entity, toggle), 3 slots per hexm; scripts pass 1 (x1276) or 0.
        if (!ENTITY::IS_ENTITY_VISIBLE(e)) {
            ENTITY::SET_ENTITY_VISIBLE(e, TRUE);
            logLine(("ViceMenu: spawn " + what + ": was invisible, SET_ENTITY_VISIBLE(TRUE) -> visible " +
                     (ENTITY::IS_ENTITY_VISIBLE(e) ? "yes" : "no")).c_str());
        }
    }
    logSpawnState(e, what, key, "right away");
    if (g_spawnChecks.size() < 16) g_spawnChecks.push_back({e, what, key, MISC::GET_GAME_TIMER() + 2000});
    if (g_spawned.size() >= 64) g_spawned.erase(g_spawned.begin());
    g_spawned.push_back({e, std::move(what)});
}

std::string mySpawnsText() {
    if (g_spawned.empty()) return "No spawned entities this session";
    int alive = 0;
    for (const auto& s : g_spawned) alive += ENTITY::DOES_ENTITY_EXIST(s.e) ? 1 : 0;
    std::string text = "Spawned: " + std::to_string(g_spawned.size()) + ", still existing: " + std::to_string(alive);
    logLine(("ViceMenu: " + text + " (" + readEntityPools() + ")").c_str());
    return text;
}

void deleteMySpawns() {
    int gone = 0, kept = 0;
    for (auto& s : g_spawned) {
        if (!ENTITY::DOES_ENTITY_EXIST(s.e)) { ++gone; continue; }
        Entity copy = s.e;
        ENTITY::DELETE_ENTITY(static_cast<Any>(reinterpret_cast<uintptr_t>(&copy)));
        const bool still = ENTITY::DOES_ENTITY_EXIST(s.e) != FALSE;
        (still ? kept : gone)++;
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: delete %s %016llX:%016llX -> %s", s.what.c_str(),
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
    if (ok) rememberSpawn(created, "vehicle", key);
    char b[96];
    snprintf(b, sizeof(b), "%016llX", static_cast<unsigned long long>(key));
    logLine(("ViceMenu: spawn copy " + std::string(b) + (ok ? " ok" : " failed") + "; before " + before + "; after " +
             readEntityPools()).c_str());
    notify(ok ? "Vehicle copy spawned" : "Spawn failed; see the ViceHook log (ViceLogs) (experimental path)");
}

// ---- My vehicles ------------------------------------------------------------------------------------------------
struct MyVehicle { uint64_t key = 0; std::string name, source, added; };
std::vector<MyVehicle> g_myVehicles;
Vehicle g_myVehLast{};
std::filesystem::path myVehiclesPath() { return menuFile(L"ViceMenu_MyVehicles.tsv"); }
void myVehiclesSave() {
    std::ofstream out(myVehiclesPath(), std::ios::binary | std::ios::trunc);
    out << "# ViceMenu My vehicles: spawn_key64\tname\tsource\tadded (UTC)\n";
    for (const auto& v : g_myVehicles) {
        char k[24];
        snprintf(k, sizeof(k), "%016llX", static_cast<unsigned long long>(v.key));
        out << k << '\t' << v.name << '\t' << v.source << '\t' << v.added << '\n';
    }
}
void myVehiclesLoad() {
    g_myVehicles.clear();
    std::ifstream in(myVehiclesPath(), std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        size_t a = 0;
        for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1) f.push_back(line.substr(a, b - a));
        f.push_back(line.substr(a));
        MyVehicle v;
        v.key = std::strtoull(f[0].c_str(), nullptr, 16);
        if (!v.key) continue;
        v.name = f.size() > 1 ? f[1] : "";
        v.source = f.size() > 2 ? f[2] : "";
        v.added = f.size() > 3 ? f[3] : "";
        g_myVehicles.push_back(std::move(v));
    }
    myVehiclesRefreshRow();
}
void myVehiclesRefreshRow() {
    Item* row = pageRow(DRIVING_P, "My vehicle");
    if (!row) return;
    std::vector<std::string> o;
    for (const auto& v : g_myVehicles) o.push_back(v.name);
    if (o.empty()) o.push_back("(list is empty)");
    row->options = std::move(o);
    g_myVehIndex = std::clamp(g_myVehIndex, 0, static_cast<int>(row->options.size()) - 1);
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
    if (!key) return;
    for (const auto& m : g_myVehicles)
        if (m.key == key) { if (!quiet) notify("My vehicles: " + m.name + " is already on the list"); return; }
    g_myVehicles.push_back({key, vehicleModelName(key), source, utcNow()});
    myVehiclesSave();
    myVehiclesRefreshRow();
    g_myVehIndex = static_cast<int>(g_myVehicles.size()) - 1;
    logLine(("ViceMenu: My vehicles: added " + g_myVehicles.back().name + " (" + source + ")").c_str());
    // A police car on this list comes back as a plain car (model only) and the game does not know it (2026-12-19 test).
    if (!quiet && svc::trackerCount(v) > 0)
        return notify("My vehicles: " + g_myVehicles.back().name + " added - model only, it comes back as a plain car. To "
                      "keep this police car with siren and look: 'Make this police car mine' just below");
    notify("My vehicles: " + g_myVehicles.back().name + " added");
}
void myVehiclesSpawnSelected() {
    if (g_myVehicles.empty()) return notify("My vehicles: the list is empty");
    if (!g_allowLibrarySpawn) return notify("Experimental spawning is OFF; enable it in Settings first");
    const MyVehicle& m = g_myVehicles[std::clamp(g_myVehIndex, 0, static_cast<int>(g_myVehicles.size()) - 1)];
    const Vector3 position = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0.f, 6.f, 0.f));
    Vehicle created{};
    const BOOL ok = spawnVehicle(m.key, position, ENTITY::GET_ENTITY_HEADING(me()), &created);
    if (ok && created.valid()) {
        rememberSpawn(created, "vehicle", m.key);
        VEHICLE::SET_VEHICLE_IS_STOLEN(created, FALSE);
        VEHICLE::SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(created, TRUE);
        seatIfAsked(created, m.name.c_str());
    }
    logLine(("ViceMenu: My vehicles: spawn " + m.name + (ok ? " ok" : " failed")).c_str());
    notify(ok ? "My vehicles: " + m.name + " spawned" : "My vehicles: spawn failed (see the ViceHook log)");
}
void myVehiclesRemoveSelected() {
    if (g_myVehicles.empty()) return notify("My vehicles: the list is empty");
    const int i = std::clamp(g_myVehIndex, 0, static_cast<int>(g_myVehicles.size()) - 1);
    const std::string name = g_myVehicles[i].name;
    g_myVehicles.erase(g_myVehicles.begin() + i);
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

// Garages (2026-12-14 to 17, docs/GARAGE-RESEARCH.md). No native puts an item into a given slot under a given parent, so
// copying a car uses the game's own inventory transaction (begin, build an add op, add, submit) as worldsmith by
// worldsmithh found it (used in Raxu14/palmline, GPL-3.0): the addresses, the op's argument order and the item layout are
// taken from there, the code is ours (NOTICE.md). Build 1.0.2.1 only; every function's first 12 bytes are checked against
// game_scarlett_master.exe 1794606036 before anything is called. The save folder is copied before every write.
namespace vhgaragegame {
constexpr uintptr_t kRvaTxnBegin = 0x02EC2410, kRvaOpInit = 0x02EBA520, kRvaOpAdd = 0x015A4F20,
                    kRvaOpDrop = 0x00BFE920, kRvaTxnSubmit = 0x00DAABA0, kRvaRemoveAdd = 0x01D82990;
constexpr uint8_t kTxnBeginBytes[] = {0x48, 0x83, 0xEC, 0x28, 0x89, 0xD0, 0x48, 0x8D, 0x54, 0x24, 0x27, 0x44};
constexpr uint8_t kOpInitBytes[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x48};
constexpr uint8_t kOpAddBytes[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00};
constexpr uint8_t kOpDropBytes[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48};
constexpr uint8_t kTxnSubmitBytes[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6, 0x49, 0x8B};
constexpr uint8_t kRemoveAddBytes[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x68, 0x48, 0x8D, 0x44};
constexpr uint32_t kReasonAdd = 0xBC9403C8u, kReasonRemove = 0x3B8F078Au;
// Item layout: +0x18 count, +0x20 guid (16 bytes), +0x30 parent item, +0x38 definition (+0x08 item hash), +0x40 slot,
// +0x50 a car's 0x38-byte record (+0x0C serial, +0x1C placement mark, +0x20 property).
constexpr uint64_t kItemCount = 0x18, kItemGuid = 0x20, kItemParent = 0x30, kItemDef = 0x38, kItemSlot = 0x40,
                   kCarRecord = 0x50, kCarRecordSize = 0x38;
using TxnBeginFn = uint64_t (*)(uint64_t inventory, uint32_t reason, uint8_t, uint64_t);
using OpInitFn = void (*)(void* op, uint32_t hash, int64_t count, const uint64_t* parentGuid, uint32_t slot, uint8_t,
                          uint32_t reason, const uint64_t* zeroGuid, uint64_t, uint8_t);
using OpAddFn = uint8_t (*)(uint64_t txn, void* op, uint8_t);
using OpDropFn = void (*)(void* op);
using TxnSubmitFn = void (*)(uint64_t inventory, uint32_t* outId, uint64_t* txn);

// 0 ok, 1 transaction refused, 2 op refused, else the exception code. No C++ objects in these frames.
int sehAddItem(uint64_t base, uint64_t inventory, const uint64_t* parentGuid, uint32_t slot, uint32_t hash) {
    __try {
        uint64_t txn = reinterpret_cast<TxnBeginFn>(base + kRvaTxnBegin)(inventory, kReasonAdd, 0, 0);
        if (!txn) return 1;
        alignas(16) uint8_t op[0x240];
        memset(op, 0, sizeof(op));
        const uint64_t zero[2] = {0, 0};
        reinterpret_cast<OpInitFn>(base + kRvaOpInit)(op, hash, 1, parentGuid, slot, 0, kReasonAdd, zero, 0, 1);
        const uint8_t ok = reinterpret_cast<OpAddFn>(base + kRvaOpAdd)(txn, op, 0);
        reinterpret_cast<OpDropFn>(base + kRvaOpDrop)(op);
        uint32_t id = 0;
        reinterpret_cast<TxnSubmitFn>(base + kRvaTxnSubmit)(inventory, &id, &txn);
        return ok ? 0 : 2;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}
int sehRemoveItem(uint64_t base, uint64_t inventory, const uint64_t* guid, int64_t count, uint32_t hash) {
    __try {
        uint64_t txn = reinterpret_cast<TxnBeginFn>(base + kRvaTxnBegin)(inventory, kReasonRemove, 0, 0);
        if (!txn) return 1;
        alignas(16) uint8_t op[0x40];
        memset(op, 0, sizeof(op));
        memcpy(op + 0x10, &kReasonRemove, 4);
        memcpy(op + 0x18, guid, 16);
        memcpy(op + 0x28, &count, 8);
        memcpy(op + 0x30, &hash, 4);
        const uint8_t ok = reinterpret_cast<OpAddFn>(base + kRvaRemoveAdd)(txn, op, 0);
        uint32_t id = 0;
        reinterpret_cast<TxnSubmitFn>(base + kRvaTxnSubmit)(inventory, &id, &txn);
        return ok ? 0 : 2;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return static_cast<int>(GetExceptionCode());
    }
}


// Plain copy under SEH, no C++ objects here. copyGameMemory asks the system about the memory region before every read,
// which costs about 0.2 ms in the game's large heap: 13,000 reads held the game for 2.4 s a scan (log of 2026-12-17).
bool sehCopyBytes(uint64_t address, void* out, std::size_t bytes) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(static_cast<uintptr_t>(address)), bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Every item of the inventory: its item map at [inventory+0x10] (+0x60 group count, +0x68 groups of 400 bytes:
// 16 control bytes, then 16 entries of 24 bytes with the item pointer at +16; a control byte < 0x80 marks a used entry).
// Each group and each item is read once as a block.
std::vector<vhgarage::InvItem> items(uint64_t inventory) {
    std::vector<vhgarage::InvItem> out;
    uint64_t map = 0, groups = 0;
    uint32_t count = 0;
    if (!readGame(inventory + 0x10, map) || !vhwallet::plausiblePointer(map) || !readGame(map + 0x60, count) ||
        !readGame(map + 0x68, groups) || !vhwallet::plausiblePointer(groups))
        return out;
    for (uint64_t g = 0; g < std::min<uint32_t>(count, 4096); ++g) {
        uint8_t group[400];
        if (!sehCopyBytes(groups + g * sizeof(group), group, sizeof(group))) break;
        for (std::size_t k = 0; k < 16; ++k) {
            if (group[k] >= 0x80) continue;
            vhgarage::InvItem i;
            uint64_t def = 0;
            uint8_t item[kItemSlot + 4];
            memcpy(&i.ptr, group + 16 + k * 24 + 16, 8);
            if (!vhwallet::plausiblePointer(i.ptr) || !sehCopyBytes(i.ptr, item, sizeof(item))) continue;
            memcpy(&i.parent, item + kItemParent, 8);
            memcpy(&def, item + kItemDef, 8);
            memcpy(&i.slot, item + kItemSlot, 4);
            if (vhwallet::plausiblePointer(def) && !sehCopyBytes(def + 0x08, &i.hash, 4)) i.hash = 0;
            out.push_back(i);
        }
    }
    return out;
}

// Stutter fix (perf log 2026-12-19: 46-124 ms menu ticks in the garage guard and the 10-spot switch): under the layer a
// VirtualQuery plus WriteProcessMemory costs milliseconds, and the garage lists are swapped at every pause menu. Each
// memory region is now checked once (committed, writable, no guard page) and remembered; later writes into it are a
// plain copy under SEH, which also catches a region that went away or became read-only meanwhile.
bool sehWriteBytes(uint64_t address, const void* data, std::size_t size) {
    __try {
        memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(address)), data, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
struct WritableRegion { uint64_t from = 0, to = 0; };
std::vector<WritableRegion> g_writable;
bool writeGameBytes(uint64_t address, const void* data, std::size_t size) {
    for (const WritableRegion& r : g_writable)
        if (address >= r.from && address + size <= r.to) return sehWriteBytes(address, data, size);
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<LPCVOID>(static_cast<uintptr_t>(address)), &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) || !(mbi.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))
        return false;
    const uint64_t from = reinterpret_cast<uintptr_t>(mbi.BaseAddress), to = from + mbi.RegionSize;
    if (address + size > to) {  // spans into the next region: the slow, checked way
        SIZE_T done = 0;
        return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<LPVOID>(static_cast<uintptr_t>(address)), data, size,
                                  &done) && done == size;
    }
    if (g_writable.size() >= 64) g_writable.erase(g_writable.begin());
    g_writable.push_back({from, to});
    return sehWriteBytes(address, data, size);
}

// Build, code bytes, live local ped and inventory (localInventory), plus the transaction functions. Empty = ok.
std::string ready(const char* who, uint64_t& base, uint64_t& inventory, bool forRemove) {
    std::string why = localInventory(who, base, inventory);
    if (!why.empty()) return why;
    struct { uintptr_t rva; const uint8_t* b; } sigs[] = {
        {kRvaTxnBegin, kTxnBeginBytes}, {kRvaTxnSubmit, kTxnSubmitBytes},
        {forRemove ? kRvaRemoveAdd : kRvaOpInit, forRemove ? kRemoveAddBytes : kOpInitBytes},
        {kRvaOpAdd, kOpAddBytes}, {kRvaOpDrop, kOpDropBytes}};
    for (const auto& sg : sigs)
        if (!gameCodeMatches(base + sg.rva, sg.b, 12)) {
            char b[120];
            snprintf(b, sizeof(b), "%s: game code at RVA %08llX differs from build 1794606036 - nothing changed", who,
                     static_cast<unsigned long long>(sg.rva));
            return b;
        }
    return {};
}

// Copies <game>\data\<title>\saves to saves.before-vinco-<what>-<time> beside it. Empty = ok.
std::string backUpSaves(std::string* where, const wchar_t* what) {
    std::error_code ec;
    const std::filesystem::path data = moduleDirectory().parent_path() / L"data";
    std::filesystem::path saves;
    for (const auto& title : std::filesystem::directory_iterator(data, ec))
        if (title.is_directory(ec) && std::filesystem::is_directory(title.path() / L"saves", ec)) {
            saves = title.path() / L"saves";
            break;
        }
    if (saves.empty()) return "no save folder found under <game>\\data\\<title>\\saves - nothing changed";
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[32];
    swprintf(stamp, 32, L"%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    const std::filesystem::path copy = saves.parent_path() / (std::wstring(L"saves.before-vinco-") + what + L"-" + stamp);
    std::filesystem::copy(saves, copy, std::filesystem::copy_options::recursive, ec);
    if (ec) return "save backup failed (" + ec.message() + ") - nothing changed";
    *where = utf8Path(copy.filename());
    return {};
}

struct Copy {
    int stage = 0;  // 0 idle, 1 wait for the new car item, 2 parts and record
    ULONGLONG due = 0;
    int tries = 0;
    vhgarage::Plan plan;
    uint32_t extraSlot = 0;
    std::vector<uint64_t> before;
    uint64_t root = 0;
} g_copy;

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
struct GarageCard { int number = 0, spots = 0; bool real = false; std::vector<std::pair<std::string, int>> cars; };
std::vector<GarageCard> g_garageCards;
std::string g_garageCardsNote = "not read yet";
void refreshPick() {
    Item* carRow = pageRow(DRIVING_P, "Garage: car");
    Item* garageRow = pageRow(DRIVING_P, "Garage: garage");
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
        for (const auto& g : vhgarage::listGarages(items(inventory))) {
            ++number;
            GarageCard gc{number, g.spots, g.real, {}};
            for (const auto& c : g.cars) gc.cars.push_back({carName(c.hash), c.spot});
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
    }
    carRow->options = std::move(cars);
    garageRow->options = std::move(garages);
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
struct LotsPatch {
    uint64_t header = 0, oldList = 0, newList = 0;
    uint32_t oldCounts = 0, newCounts = 0;
    float x = 0.f, y = 0.f;
    bool active = false;
};
std::vector<LotsPatch> g_lotsPatches;

// Reads the place list whose {pointer, counts} stand at `header`.
bool readLots(uint64_t header, uint64_t& list, uint32_t& counts, std::vector<vhgarage::Lot>& lots) {
    lots.clear();
    if (!sehCopyBytes(header, &list, 8) || !sehCopyBytes(header + 8, &counts, 4)) return false;
    const uint32_t n = counts & 0xFFFF;
    if (!n || n > 64 || !vhwallet::plausiblePointer(list)) return false;
    lots.resize(n);
    return sehCopyBytes(list, lots.data(), n * sizeof(vhgarage::Lot));
}

// Puts the longer or the game's own list in place. The count is never larger than the list that is there.
void useLots(LotsPatch& p, bool longer) {
    uint64_t now = 0;
    if (p.active == longer || !sehCopyBytes(p.header, &now, 8) || now != (longer ? p.oldList : p.newList)) return;
    if (longer) {
        if (!writeGameBytes(p.header, &p.newList, 8)) return;
        if (!writeGameBytes(p.header + 8, &p.newCounts, 4)) {
            writeGameBytes(p.header, &p.oldList, 8);
            return;
        }
    } else {
        writeGameBytes(p.header + 8, &p.oldCounts, 4);
        writeGameBytes(p.header, &p.oldList, 8);
    }
    p.active = longer;
}

void restoreLots() {
    for (LotsPatch& p : g_lotsPatches) useLots(p, false);
    g_lotsPatches.clear();
}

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
        return logLine("ViceMenu: garages: the game's property table is not readable - the count stays");
    count &= 0xFFFF;
    std::vector<uint64_t> seen;  // a property can have two garages but has one place list
    for (const auto& g : garages)
        for (uint32_t i = 0; i < count; ++i) {
            const uint64_t header = table + i * kEstateSize + kEstateLots;
            uint32_t key = 0, counts = 0;
            uint64_t list = 0;
            std::vector<vhgarage::Lot> lots;
            if (!sehCopyBytes(table + i * kEstateSize + kEstateKey, &key, 4)) break;
            if (key != g.property || !g.property || std::find(seen.begin(), seen.end(), header) != seen.end()) continue;
            if (!readLots(header, list, counts, lots)) continue;
            seen.push_back(header);
            const int had = vhgarage::parkingLots(lots);
            before += had;
            after += had;
            const std::vector<vhgarage::Lot> longer = g.real ? vhgarage::extendLots(lots, g.spots) : lots;
            if (longer.size() == lots.size()) continue;
            const std::size_t bytes = longer.size() * sizeof(vhgarage::Lot);
            void* memory = VirtualAlloc(nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);  // never freed: scripts may hold it
            if (!memory) continue;
            memcpy(memory, longer.data(), bytes);
            const uint32_t size = static_cast<uint32_t>(longer.size());
            LotsPatch p;
            p.header = header;
            p.oldList = list;
            p.newList = reinterpret_cast<uintptr_t>(memory);
            p.oldCounts = counts;
            p.newCounts = size | size << 16;
            p.x = longer[lots.size()].x;
            p.y = longer[lots.size()].y;
            g_lotsPatches.push_back(p);
            after += vhgarage::parkingLots(longer) - had;
        }
}

// Every garage you drive into gets the garage_10 definition: one pointer of the garage item, the cars under it stay. The
// game writes the item's hash into the save from that definition. quiet = after a load, only the log.
// False = the garages are not there yet, so it is worth another try.
bool makeTen(bool quiet) {
    const auto say = [quiet](const std::string& text) {
        if (quiet) logLine(("ViceMenu: after the load: " + text).c_str());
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
    else if (small) why = backUpSaves(&backup);
    if (!why.empty()) say("Garages: " + why + " - no garage changed");
    char b[240];
    for (auto& g : garages) {
        if (!why.empty() || !g.real || g.spots >= 10) continue;
        uint64_t now = 0, check = 0;
        const uint64_t own = itemInfo(base, vhgarage::garageHash(g.spots));
        // The item must point exactly where the database says: then the layout is the one this was made for.
        const bool ok = own && offeredSpots(own) == g.spots && sehCopyBytes(g.ptr + kItemDef, &now, 8) && now == own &&
                        writeGameBytes(g.ptr + kItemDef, &ten, 8) && sehCopyBytes(g.ptr + kItemDef, &check, 8) && check == ten;
        snprintf(b, sizeof(b), "ViceMenu: garages: property %08X garage_%02d -> garage_10: %s (%zu cars)", g.property, g.spots,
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
    return true;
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
        if (g_lotsHeldBack) logLine("ViceMenu: garages: the game runs again - the longer spot lists come back by distance");
        g_lotsHeldBack = false;
        return;
    }
    VH_PERF("garage.guardLists");
    bool any = false;
    for (LotsPatch& p : g_lotsPatches) any = any || p.active, useLots(p, false);
    if (any && !g_lotsHeldBack)
        logLine("ViceMenu: garages: pause menu, loading screen or fade - the game's own spot lists are back while it lasts");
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
        snprintf(b, sizeof(b), "ViceMenu: garage %d: garage_%02d item %016llX, property %08X%s", ++number, g.spots,
                 static_cast<unsigned long long>(g.ptr), g.property, g.real ? "" : " (safehouse parking)");
        logLine(b);
        spots += g.spots;
        if (!g.real) safehouse += g.spots;
        for (const auto& c : g.cars) {
            ++cars;
            snprintf(b, sizeof(b), "ViceMenu: garage %d:   spot %d%s %s %08X (%d parts)", number, c.spot,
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
        snprintf(b, sizeof(b), "ViceMenu: garage: not in a garage: %s %08X, slot %08X under %08X", carName(i.hash).c_str(), i.hash,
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

// Copies a car with its parts into the spot the plan names; tickGarageExperiment does the rest.
void garageCopyToFreeSpot() {
    using namespace vhgaragegame;
    if (g_copy.stage) return notify("Garage: the last step is still running");
    uint64_t base = 0, inventory = 0;
    std::string why = ready("Garage", base, inventory, false);
    if (!why.empty()) return notify(why);
    const auto all = items(inventory);
    uint64_t car = 0, garage = 0;
    if (!chosenItems(all, car, garage)) {
        g_pickDirty = true;
        return notify("Garage: the chosen car or garage is not there any more - choose again");
    }
    vhgarage::Plan plan = vhgarage::planFreeSpot(all, car, garage);
    if (!plan.ok) return notify("Garage: " + plan.why + " - nothing changed");
    uint64_t guid[2] = {};
    if (copyGameMemory(plan.garage + kItemGuid, guid, sizeof(guid)) != sizeof(guid))
        return notify("Garage: garage item not readable - nothing changed");
    std::string backup;
    why = backUpSaves(&backup);
    if (!why.empty()) return notify("Garage: " + why);
    const uint32_t slot = vhgarage::spotSlot(plan.extraSpot);
    const int r = sehAddItem(base, inventory, guid, slot, plan.sourceHash);
    char b[240];
    g_pickDirty = true;
    snprintf(b, sizeof(b), "ViceMenu: garage experiment: add car %08X to spot %d of garage_%02d, property %08X, "
             "%zu parts, result %d, save backup %s", plan.sourceHash, plan.extraSpot, plan.spots,
             plan.property, plan.parts.size(), r,
             backup.c_str());
    logLine(b);
    if (r) return notify(r == 1 || r == 2 ? "Garage: the game refused the car (see log)"
                                          : "Garage: the add faulted (see log)");
    g_copy = {};
    g_copy.stage = 1;
    g_copy.due = GetTickCount64() + 100;
    g_copy.plan = plan;
    g_copy.extraSlot = slot;
    for (const auto& i : all) g_copy.before.push_back(i.ptr);
    std::sort(g_copy.before.begin(), g_copy.before.end());
    notify("Garage: " + carName(plan.sourceHash) + " sent to spot " + std::to_string(plan.extraSpot + 1) + " of a " +
           std::to_string(plan.spots) + "-car garage - checking whether the game keeps it (save backup: " + backup + ")");
}
void tickGarageExperiment() {
    VH_PERF_CALL("garage.tickTen", vhgaragegame::tickTen());
    // The selection rows: read once when the page opens (about 15 ms) and again after a change, never every frame.
    static bool shown = false;
    const bool show = g_open && rdShowsRowsOf(currentPage(), DRIVING_P);  // menu redesign: VEHICLE > Garage shows them
    if (show && (!shown || vhgaragegame::g_pickDirty) && !vhgaragegame::g_copy.stage) {
        vhgaragegame::g_pickDirty = false;
        VH_PERF_CALL("garage.refreshPick", vhgaragegame::refreshPick());
    }
    shown = show;
    using namespace vhgaragegame;
    if (!g_copy.stage || GetTickCount64() < g_copy.due) return;
    uint64_t base = 0, inventory = 0;
    if (!ready("Garage", base, inventory, false).empty()) {
        g_copy.stage = 0;
        return notify("Garage: inventory gone before the parts were copied - check the garage");
    }
    const ULONGLONG scanStart = GetTickCount64();
    const auto all = items(inventory);
    const ULONGLONG scanMs = GetTickCount64() - scanStart;
    if (g_copy.stage == 1) {
        g_copy.root = 0;
        for (const auto& i : all)  // the spot was free in the plan, so any car in it is the new one
            if (i.parent == g_copy.plan.garage && i.slot == g_copy.extraSlot && i.hash) g_copy.root = i.ptr;
        if (!g_copy.root) {
            // 2 s in all; after two slow scans it stops at once, the game must not stutter for this.
            g_copy.tries += scanMs > 50 ? 10 : 1;
            if (g_copy.tries < 20) {
                g_copy.due = GetTickCount64() + 100;
                return;
            }
            g_copy.stage = 0;
            char b[200];
            int fresh = 0;
            for (const auto& i : all) {
                if (std::binary_search(g_copy.before.begin(), g_copy.before.end(), i.ptr)) continue;
                if (++fresh > 20) continue;
                const vhgarage::InvItem* parent = vhgarage::byPtr(all, i.parent);
                snprintf(b, sizeof(b), "ViceMenu: garage experiment:   new item %08X in slot %08X under %08X", i.hash, i.slot,
                         parent ? parent->hash : 0);
                logLine(b);
            }
            snprintf(b, sizeof(b), "ViceMenu: garage experiment: NOT KEPT - no car in spot %d of garage_%02d after the add "
                     "(%d new items elsewhere, %zu items before, %zu now, last scan %llu ms)", g_copy.plan.extraSpot,
                     g_copy.plan.spots, fresh, g_copy.before.size(), all.size(), static_cast<unsigned long long>(scanMs));
            logLine(b);
            return notify("Garage: the game did not keep the car in spot " + std::to_string(g_copy.plan.extraSpot) +
                          " - no car there");
        }
        g_copy.stage = 2;
        g_copy.due = GetTickCount64() + 500;
        return;
    }
    // Stage 2: the parts the game did not add by itself, then the car record with a new serial.
    uint64_t guid[2] = {};
    int made = 0, failed = 0;
    if (copyGameMemory(g_copy.root + kItemGuid, guid, sizeof(guid)) == sizeof(guid))
        for (const auto& [slot, hash] : g_copy.plan.parts) {
            bool present = false;
            for (const auto& i : all) present = present || (i.parent == g_copy.root && i.slot == slot);
            if (present) continue;
            if (sehAddItem(base, inventory, guid, slot, hash)) ++failed;
            else ++made;
        }
    uint8_t record[kCarRecordSize];
    bool recordOk = copyGameMemory(g_copy.plan.source + kCarRecord, record, sizeof(record)) == sizeof(record);
    if (recordOk) {
        const uint32_t serial = static_cast<uint32_t>(GetTickCount64()) | 1u;
        memcpy(record + 0x0C, &serial, 4);
        record[0x1C] = 0x30;
        memcpy(record + 0x20, &g_copy.plan.property, 4);
        recordOk = writeGameBytes(g_copy.root + kCarRecord, record, sizeof(record));
    }
    char b[200];
    snprintf(b, sizeof(b), "ViceMenu: garage experiment: car item %016llX in spot %d, parts made %d failed %d, record %s",
             static_cast<unsigned long long>(g_copy.root), g_copy.plan.extraSpot, made, failed, recordOk ? "copied" : "NOT copied");
    logLine(b);
    g_pickDirty = true;
    notify("Garage: " + carName(g_copy.plan.sourceHash) + " is in the garage (" + std::to_string(made) + " parts" +
           (recordOk ? "" : ", car record NOT copied") + "). Save, reload and look in the garage; report what you see");
    g_copy.stage = 0;
}

// Takes the chosen car out of its garage, only while an exact copy of it is parked elsewhere.
void garageRemoveChosen() {
    using namespace vhgaragegame;
    if (g_copy.stage) return notify("Garage: the last step is still running");
    uint64_t base = 0, inventory = 0;
    std::string why = ready("Garage", base, inventory, true);
    if (!why.empty()) return notify(why);
    const auto all = items(inventory);
    uint64_t car = 0, garage = 0;
    const bool found = chosenItems(all, car, garage);
    if (g_garageCarIndex <= 0) return notify("Garage: choose the car in the row 'Garage: car' first");
    if (!car && !found) g_pickDirty = true;
    const std::vector<uint64_t> remove = vhgarage::planRemoveCopy(all, car, why);
    if (remove.empty()) return notify("Garage: " + why + " - nothing changed");
    const std::string name = carName(vhgarage::byPtr(all, car)->hash);
    std::string backup;
    why = backUpSaves(&backup);
    if (!why.empty()) return notify("Garage: " + why);
    int done = 0;
    for (uint64_t item : remove) {
        uint64_t guid[2] = {};
        int64_t count = 0;
        const vhgarage::InvItem* i = vhgarage::byPtr(all, item);
        if (!i || copyGameMemory(item + kItemGuid, guid, sizeof(guid)) != sizeof(guid) || !readGame(item + kItemCount, count) ||
            sehRemoveItem(base, inventory, guid, count, i->hash))
            break;
        ++done;
    }
    const bool ok = done == static_cast<int>(remove.size());
    char b[240];
    snprintf(b, sizeof(b), "ViceMenu: garage: removed the copy %s, %d of %zu items, save backup %s", name.c_str(), done,
             remove.size(), backup.c_str());
    logLine(b);
    g_pickDirty = true;
    notify(ok ? "Garage: the copy of " + name + " is gone (save backup: " + backup + ")"
              : "Garage: the copy could not be taken out completely. Do not save; load your last save");
}

void garageTenChanged(bool on) {
    const auto path = menuFile(L"ViceMenu_Garage.ini");  // kept at once, like the colours
    if (!path.empty()) std::ofstream(path, std::ios::trunc) << "ten=" << (on ? 1 : 0) << "\n";
    if (on) vhgaragegame::g_tenPending = !vhgaragegame::makeTen(false);
    else {
        vhgaragegame::restoreLots();
        notify("Garages: the game's own count of spots is back; changed garages keep their 10 spots");
    }
}

void loadGarageTenAtStart() {
    std::ifstream in(menuFile(L"ViceMenu_Garage.ini"));
    std::string line;
    if (in && std::getline(in, line)) g_garageTen = line.rfind("ten=1", 0) == 0;
}

struct LibraryPedSpawn {
    uint32_t ticket;
    uint64_t key;
    bool animal;
    std::string hash;
    ULONGLONG since;
};
std::vector<LibraryPedSpawn> g_libraryPeds;
// A person or animal from the library is there, failed, or did not come within 20 s (the model never loaded).
void tickPendingLibrarySpawns() {
    for (size_t i = 0; i < g_libraryPeds.size();) {
        LibraryPedSpawn& s = g_libraryPeds[i];
        Ped created{};
        const int state = spawnPersonState(s.ticket, &created);
        const bool late = GetTickCount64() - s.since > 20000;
        if (state == 1 && !late) { ++i; continue; }
        const bool ok = state == 2 && created.valid();
        if (ok) rememberSpawn(created, s.animal ? "animal" : "ped", s.key);
        char b[200];
        snprintf(b, sizeof(b), "ViceMenu: spawn %s %s %s", s.animal ? "animal" : "ped", s.hash.c_str(),
                 ok ? "done" : late ? "not there after 20 s (the game did not load the model)" : "failed (details from ViceHook above)");
        logLine(b);
        notify(ok ? std::string(s.animal ? "Animal" : "Person") + " spawned"
                  : std::string("Spawn failed: ") + (late ? "the game did not load this model" : "see the ViceHook log (ViceLogs)"));
        sig(vhsignals::kEntities, std::string(ok ? "spawn done " : "spawn failed ") + (s.animal ? "animal " : "ped ") + s.hash);
        g_libraryPeds.erase(g_libraryPeds.begin() + static_cast<long long>(i));
    }
}

// ---- Saved people (2026-12-20) ----
// ViceMenu_People.txt beside the menu: "name|0xMODEL" per line, at most 200. Read once, written whole (atomic).
struct SavedPerson { std::string name; uint64_t model; };
std::vector<SavedPerson> g_savedPeople;
bool g_savedPeopleRead = false;
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // upstream_features.inc
std::string cleanTypedName(std::string s);                                         // upstream_features.inc
void readSavedPeople() {
    g_savedPeopleRead = true;
    g_savedPeople.clear();
    std::ifstream in(menuFile(L"ViceMenu_People.txt"), std::ios::binary);
    std::string line;
    while (in && std::getline(in, line) && g_savedPeople.size() < 200) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const size_t bar = line.rfind('|');
        if (bar == std::string::npos || bar == 0) continue;
        const uint64_t key = std::strtoull(line.c_str() + bar + 1, nullptr, 16);
        if (key) g_savedPeople.push_back({line.substr(0, bar), key});
    }
}
bool writeSavedPeople() {
    std::string text = "# VINCO saved people: name|0xMODEL (64-bit model key)\n";
    char b[32];
    for (const auto& p : g_savedPeople) {
        snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(p.model));
        text += p.name + "|" + b + "\n";
    }
    return writeFileAtomic(menuFile(L"ViceMenu_People.txt"), text);
}
std::vector<std::string> savedPeopleNames() {
    if (!g_savedPeopleRead) readSavedPeople();
    std::vector<std::string> o;
    for (const auto& p : g_savedPeople) o.push_back(p.name);
    if (o.empty()) o.push_back("(nobody saved yet)");
    return o;
}
void savedPeopleRefreshRow() {
    if (Item* row = pageRow(PEOPLE_P, "Saved person")) {
        row->options = savedPeopleNames();
        g_savedPersonIndex = std::clamp(g_savedPersonIndex, 0, static_cast<int>(row->options.size()) - 1);
    }
}
const SavedPerson* chosenSavedPerson() {
    if (!g_savedPeopleRead) readSavedPeople();
    if (g_savedPersonIndex < 0 || static_cast<size_t>(g_savedPersonIndex) >= g_savedPeople.size()) {
        notify("Saved people: nobody saved yet - select a person and use 'Save the selected person'");
        return nullptr;
    }
    return &g_savedPeople[static_cast<size_t>(g_savedPersonIndex)];
}
void savedPersonSaveSelected() {
    Ped p = g_peopleSel;
    if (!alivePed(p) || !aimablePerson(p)) {  // else the person aimed at in the last 30 s
        if (g_lastAimedAt && GetTickCount64() - g_lastAimedAt <= 30000 && aimablePerson(g_lastAimed)) p = g_lastAimed;
        else return notify("Saved people: select a person first (Scan, Next or aim at them)");
    }
    if (!aimablePerson(p) || p == otherCharacter()) return notify("Saved people: only people of the world can be saved");
    const uint64_t key = ENTITY::GET_ENTITY_MODEL(p);
    if (!key) return notify("Saved people: the model of this person is not readable");
    const std::string suggested = personName(p);
    startTextEdit(PEOPLE_P, "Save the selected person", [key, suggested](std::string name) {
        if (!g_savedPeopleRead) readSavedPeople();
        if (g_savedPeople.size() >= 200) return notify("Saved people: 200 is the limit - forget someone first");
        name = cleanTypedName(name);
        if (name.empty()) name = suggested;
        g_savedPeople.push_back({name, key});
        notify(writeSavedPeople() ? "Saved person " + name : std::string("Saved people: writing failed"));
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
    if (const uint32_t ticket = spawnPersonSoon(sp->model, position, heading)) {
        if (g_libraryPeds.size() >= 8) return notify("Spawn: eight people are still on their way, wait a moment");
        g_libraryPeds.push_back({ticket, sp->model, false, hex, GetTickCount64()});
        return notify("Spawn requested: " + sp->name + " appears in a moment");
    }
    Ped created{};
    const bool ok = spawnPed(sp->model, position, heading, &created);
    if (ok) rememberSpawn(created, "ped", sp->model);
    logLine((std::string("ViceMenu: saved person ") + sp->name + " " + hex + (ok ? " spawned" : " failed")).c_str());
    notify(ok ? sp->name + " is here" : std::string("Spawn failed; see the ViceHook log (ViceLogs)"));
}
void savedPersonBecome() {
    if (const SavedPerson* sp = chosenSavedPerson()) becomeModel(sp->model, "saved person");
}
void savedPersonForget() {
    if (!chosenSavedPerson()) return;
    const std::string name = g_savedPeople[static_cast<size_t>(g_savedPersonIndex)].name;
    g_savedPeople.erase(g_savedPeople.begin() + g_savedPersonIndex);
    notify(writeSavedPeople() ? "Forgot " + name : std::string("Saved people: writing failed"));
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
    const float heading = ENTITY::GET_ENTITY_HEADING(me());
    BOOL ok = FALSE;
    if (page == VEHICLE_HANGAR_P) {
        Vehicle created{};
        ok = spawnVehicle(key, position, heading, &created);
        if (ok) rememberSpawn(created, "vehicle", key);
        if (ok) seatIfAsked(created, record.model_hash.c_str());
    } else if (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P) {
        // 2026-12-19 log: the waiting call held the menu (and the game's script thread) 15.6 s for a model that never
        // loaded. The request now goes over without waiting; tickPendingLibrarySpawns reports it (older ViceHook.dll:
        // the waiting call as before).
        if (const uint32_t ticket = spawnPersonSoon(key, position, heading)) {
            if (g_libraryPeds.size() >= 8) return notify("Spawn: eight people are still on their way, wait a moment");
            g_libraryPeds.push_back({ticket, key, page == ANIMAL_LIBRARY_P, record.model_hash, GetTickCount64()});
            return notify("Spawn requested: the person appears in a moment");
        }
        Ped created{};
        ok = spawnPed(key, position, heading, &created);
        if (ok) rememberSpawn(created, page == ANIMAL_LIBRARY_P ? "animal" : "ped", key);
    } else if (page == PROP_LIBRARY_P) {
        Object created{};
        ok = spawnObject(key, position, &created);
        if (ok) rememberSpawn(created, "object", key);
    }
    if (!ok) {
        char b[160];
        snprintf(b, sizeof(b), "ViceMenu: spawn %s %s failed (details from ViceHook above)", record.entity_type.c_str(),
                 record.model_hash.c_str());
        logLine(b);
    }
    if (!ok && page == PROP_LIBRARY_P)  // 2026-12-16 log: three of three were building and map parts (ma_..., fh_...)
        return notify("Spawn failed: the game did not load this model as a prop (fixed map and building parts cannot be spawned)");
    notify(ok ? "Experimental spawn requested" : "Spawn failed; see the ViceHook log (ViceLogs) (experimental path)");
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

void equipWeaponIfOwned(int weaponIndex) {
    if (weaponIndex < 0 || static_cast<size_t>(weaponIndex) >= vhweapons::kWeaponCount) return;
    const auto& weapon = vhweapons::kWeapons[static_cast<size_t>(weaponIndex)];
    // Owned items are listed under the WEAPONSPEC item key, not the weapon type's hash.
    const uint32_t item = weaponItemKey(weapon.modelName);
    const Hash hash = item ? item : static_cast<Hash>(weapon.hash);
    if (!item && !WEAPON::IS_WEAPON_VALID(hash)) return notify("Weapon hash is not valid on this game build");
    Ped player = me();
    if (!hasPedGotWeaponCompat(&WEAPON::HAS_PED_GOT_WEAPON, player, hash))
        return notify(std::string("You don't own ") + weapon.modelName + " yet: use GIVE first");
    if (!setCurrentPedWeaponCompat(&WEAPON::SET_CURRENT_PED_WEAPON, player, hash))
        return notify("Equip signature is not recognised in this SDK build");
    notify(std::string("Equipped ") + weapon.modelName);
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
    notify(result == NR::Cleared ? "User name and class removed" : "Saved to ViceHook_UserNames.tsv");
    g_nameDialog.open = false;
    refreshCatalogPages(g_nameDialog.page);
}

// Fiber: navigation and buttons of the open dialog. Page input is paused meanwhile.
void handleNameDialogInput() {
    for (Key k : {K_PREV, K_NEXT, K_TAB_PREV, K_TAB_NEXT, K_HUB, K_SEARCH}) take(k);
    (void)overlayTakeMouseWheel();  // no list scrolling behind the dialog
    if (InterlockedExchange(&g_nameDialogEscape, 0) || take(K_BACK) || take(K_ALT)) {
        g_nameDialog.open = false;
        return;
    }
    if (InterlockedExchange(&g_nameDialogEnter, 0)) return finishNameDialog(false);
    int& field = g_nameDialog.field;
    if (take(K_UP)) field = field >= 2 ? 1 : std::max(0, field - 1);
    if (take(K_DOWN)) field = std::min(field + 1, 2);
    const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
    if (direction && field == 1) stepNameDialogClass(direction);
    else if (direction && field >= 2) field = std::clamp(field + direction, 2, 4);
    if (take(K_SELECT)) {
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

void vhCrumb(const std::string& what);  // upstream_features.inc
void activateOption(int pageIndex, int itemIndex, int direction = 0, bool confirmedByUser = false) {
    if (pageIndex < 0 || static_cast<size_t>(pageIndex) >= g_pages.size()) return;
    Page& page = g_pages[static_cast<size_t>(pageIndex)];
    if (itemIndex < 0 || static_cast<size_t>(itemIndex) >= page.items.size()) return;
    Item& item = page.items[static_cast<size_t>(itemIndex)];
    // A row of a new tab (or of Home) runs the row it points at, with that row's question, Lab lock and log line.
    if (item.refPage >= 0 || !item.parts.empty()) return rdActivate(pageIndex, itemIndex, direction, confirmedByUser);
    if (item.disabled) return;
    if (item.flag && *item.flag) confirmedByUser = true;  // switching a risky row OFF needs no question
    if (!confirmedByUser && !item.confirm.empty()) {  // ask first; CANCEL has the focus
        g_confirm = {true, pageIndex, itemIndex, direction, 0};
        InterlockedExchange(&g_confirmEnter, 0);
        return;
    }
    if (item.page >= 0) return isWorkspacePage(item.page) ? openWorkspace(item.page) : selectMenuPage(item.page);
    rdNoteUse(pageIndex, itemIndex);  // Home > Recent (rows of sub-pages; tab rows note themselves)
    vhCrumb(page.title + " > " + item.label);  // into a crash report, if the game crashes now (0.8.2)
    if (item.flag) {
        *item.flag = !*item.flag;
        if (item.onToggle) item.onToggle(*item.flag);
    } else if (item.value && !item.options.empty()) {
        const int count = static_cast<int>(item.options.size());
        if (direction == 0) direction = 1;
        *item.value = (*item.value + direction + count) % count;
        if (item.onChoice) item.onChoice(*item.value);
    } else if (item.action) {
        const ULONGLONG started = GetTickCount64();
        item.action();
        // ViceHook 0.9.0 (#18): presses made while a long action ran (Give every weapon) must not run it again.
        if (GetTickCount64() - started > 100)
            for (auto& pressed : g_pressed) InterlockedExchange(&pressed, 0);
    }
    if (sigWants(vhsignals::kMenu)) {
        std::string text = page.title + " > " + item.label;
        if (item.flag) text += *item.flag ? " = ON" : " = OFF";
        else if (item.value && !item.options.empty())
            text += " = " + item.options[static_cast<size_t>(std::clamp(*item.value, 0, static_cast<int>(item.options.size()) - 1))];
        sig(vhsignals::kMenu, text);
    }
}

// Confirm dialog: CANCEL (0) or CONFIRM (1); the backdrop (-1) swallows clicks.
void acceptConfirm() {
    const ConfirmState c = g_confirm;
    g_confirm.open = false;
    activateOption(c.page, c.item, c.direction, true);
}

void confirmClick(int arg) {
    if (arg < 0) return;
    g_confirm.focus = arg;
    if (arg == 1) acceptConfirm();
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
const HomeToggle kHomeToggles[] = {{"God mode", "Player", &S.god}, {"Never wanted", "Player", &S.neverWanted},
                                   {"Indestructible", "Current vehicle", &S.vehGod},
                                   {"Auto repair", "Current vehicle", &S.vehAutoRepair},
                                   {"Freeze clock", "World time", &S.clockFrozen}};
constexpr int kHomeTileCount = vhui::kHomeCount;
static_assert(std::size(kHomeQuick) == vhui::kQuickCount && std::size(kHomeToggles) == vhui::kToggleCount,
              "dashboard rows must be full");

// The page/item that owns a flag, so a quick toggle behaves exactly like its menu row.
bool findFlagItem(const bool* flag, int& pageOut, int& itemOut) {
    for (size_t p = 0; p < g_pages.size(); ++p)
        for (size_t i = 0; i < g_pages[p].items.size(); ++i)
            if (g_pages[p].items[i].flag == flag) {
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
        if (page < 0 || static_cast<size_t>(page) >= g_pages.size() || page != (g_stack.empty() ? MAIN : g_stack.back()))
            return;
        count = static_cast<int>(g_pages[static_cast<size_t>(page)].items.size());
        cur = &g_cursor[static_cast<size_t>(page)];
    } else {
        return;
    }
    const int shown = std::min(count, vhui::kRowsVisible);
    if (count <= shown) return;
    *cur = vhui::cursorForFirst(vhui::scrollFirstAt(y * vhhub::kRefH, shown, count), shown, count);
}

int itemRightKind(const Item& it);
std::string itemValueText(const Item& it);
std::string selectedItemDescription(int pageIndex, const Item& item);
void addHit(float x, float y, float w, float h, int kind, int arg);
int wheelSteps();
#include "mini_bar.inc"

void dispatchMouseClick(float x, float y) {
    for (auto it = g_hitRegions.rbegin(); it != g_hitRegions.rend(); ++it) {
        if (x < it->x || y < it->y || x > it->x + it->w || y > it->y + it->h) continue;
        const int page = g_stack.empty() ? MAIN : g_stack.back();
        switch (it->kind) {
            case HIT_NAV: selectMenuPage(it->arg); return;
            case HIT_OPTION: {
                int direction = 0;
                if (page >= 0 && static_cast<size_t>(page) < g_pages.size() &&
                    it->arg >= 0 && static_cast<size_t>(it->arg) < g_pages[page].items.size()) {
                    const Item& item = g_pages[page].items[static_cast<size_t>(it->arg)];
                    const Item* leaf = rdLeaf(item);  // a tab row: the value of the row it points at
                    if (item.value || (leaf && leaf->value)) direction = x < it->x + it->w * 0.55f ? -1 : 1;
                }
                activateOption(page, it->arg, direction);
                return;
            }
            case HIT_OPTION_SELECT:  // click on a row outside its control: select it (details), change nothing
                if (page >= 0 && static_cast<size_t>(page) < g_pages.size() && it->arg >= 0 &&
                    static_cast<size_t>(it->arg) < g_pages[page].items.size())
                    g_cursor[page] = it->arg;
                return;
            case HIT_WEAPON_GIVE: {
                g_searchActive = false;
                const auto& visible = filteredWeaponIndices();
                if (g_weaponSelection >= 0 && static_cast<size_t>(g_weaponSelection) < visible.size()) {
                    const auto& weapon = vhweapons::kWeapons[static_cast<size_t>(visible[static_cast<size_t>(g_weaponSelection)])];
                    giveLibraryWeapon(static_cast<Hash>(weapon.hash), weapon.modelName);
                }
                return;
            }
            case HIT_LIBRARY_CARD:
                if (isLibraryPage(page)) g_cursor[page] = it->arg; // position in the cached filtered index list
                return;
            case HIT_LIBRARY_SEARCH:
                g_searchActive = true;
                return;
            case HIT_LIBRARY_REFRESH:
                g_searchActive = false;
                refreshCatalogPages(page);
                g_cursor[page] = 0;
                notify("Library snapshot refreshed");
                return;
            case HIT_LIBRARY_FILTER:
                g_libraryFilter = it->arg;
                rebuildAllLibraryFilters();
                return;
            case HIT_LIBRARY_ACTION: {
                if (!isLibraryPage(page)) return;
                const auto& visible = filteredLibraryIndices(page);
                if (g_cursor[page] < 0 || static_cast<size_t>(g_cursor[page]) >= visible.size()) return;
                const int recordIndex = visible[static_cast<size_t>(g_cursor[page])];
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
                    logLine(("ViceMenu: Clothing Library: " + c.base + " (" + c.variant + ") " + clothHash(c.hash)).c_str());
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
                const Item& item = g_pages[static_cast<size_t>(result.first)].items[static_cast<size_t>(result.second)];
                activateOption(result.first, result.second, item.value ? (x < it->x + it->w * 0.55f ? -1 : 1) : 0);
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
            case HIT_GARAGE_CARD:  // VEHICLE > Garage: a car card (my vehicles, then saved cars)
            case HIT_GARAGE_ACT:   // the buttons under the cards
            case HIT_GARAGE_PICK:  // a garage chip: the garage the copy goes into
            case HIT_GARAGE_SPOT:  // a parked car: the car to copy
                rdGarageClick(it->kind, it->arg);
                return;
            case HIT_VEHICLE_CLASS:  // Hangar class filter: +1 next, -1 previous, 0 all
                g_vehicleClassFilter = it->arg == 0 ? 0 : vhhub::wrap(g_vehicleClassFilter + it->arg, kVehicleClassGroupCount);
                rebuildLibraryFilter(VEHICLE_HANGAR_P);
                g_cursor[VEHICLE_HANGAR_P] = 0;
                return;
            case HIT_PROP_CATEGORY:  // Prop Library category filter: +1 next, -1 previous, 0 all
                g_propCategoryFilter = it->arg == 0 ? 0 : vhhub::wrap(g_propCategoryFilter + it->arg, kPropCategoryCount);
                rebuildLibraryFilter(PROP_LIBRARY_P);
                g_cursor[PROP_LIBRARY_P] = 0;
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

// Function list of one page: NUM 8/2 move (wrap), wheel scroll, NUM 4/6 change a value, NUM 5 apply.
// The nearest row from `cur` in direction `dir` that is not a heading (wraps; the page itself if all are headings).
int skipHeadings(const Page& page, int cur, int dir) {
    const int n = static_cast<int>(page.items.size());
    for (int k = 0; k < n; ++k) {
        const int i = ((cur + dir * k) % n + n) % n;
        if (!page.items[static_cast<size_t>(i)].header) return i;
    }
    return cur;
}
void genericListInput(int activePage) {
    Page& page = g_pages[activePage];
    int& cur = g_cursor[activePage];
    int n = static_cast<int>(page.items.size());
    if (n == 0) (void)overlayTakeMouseWheel();
    if (n > 0) {
        int dir = 0;
        if (take(K_UP)) { cur = (cur + n - 1) % n; dir = -1; }
        if (take(K_DOWN)) { cur = (cur + 1) % n; dir = 1; }
        const int steps = wheelSteps();  // no wrap-around on the wheel
        if (steps) { cur = vhui::wheelCursor(cur, steps, std::min(n, vhui::kRowsVisible), n); dir = steps > 0 ? 1 : -1; }
        cur = skipHeadings(page, cur, dir ? dir : 1);
        Item& item = page.items[static_cast<size_t>(cur)];
        const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
        if (direction && item.value && !item.disabled) {
            const int count = static_cast<int>(item.options.size());
            if (count > 0) {
                *item.value = (*item.value + direction + count) % count;
                if (item.onChoice) item.onChoice(*item.value);
            }
        }
        if (take(K_SELECT)) activateOption(activePage, cur);
    }
}

// Global search results: the same controls as on their pages.
void searchResultsInput() {
    const int n = static_cast<int>(g_searchResults.size());
    if (n == 0) {
        (void)overlayTakeMouseWheel();
        for (Key k : {K_UP, K_DOWN, K_LEFT, K_RIGHT, K_SELECT}) take(k);
        return;
    }
    int& cur = g_searchCursor;
    cur = std::clamp(cur, 0, n - 1);
    if (take(K_UP)) cur = (cur + n - 1) % n;
    if (take(K_DOWN)) cur = (cur + 1) % n;
    const int steps = wheelSteps();
    if (steps) cur = vhui::wheelCursor(cur, steps, std::min(n, vhui::kRowsVisible), n);
    const std::pair<int, int> result = g_searchResults[static_cast<size_t>(cur)];
    const Item& item = g_pages[static_cast<size_t>(result.first)].items[static_cast<size_t>(result.second)];
    const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
    if (direction && item.value && !item.disabled) activateOption(result.first, result.second, direction);
    if (take(K_SELECT)) activateOption(result.first, result.second);
}

void handlePageInput() {
    if (take(K_PREV)) cycleMenuGroup(-1);
    if (take(K_NEXT)) cycleMenuGroup(1);
    if (take(K_TAB_PREV)) cycleMenuPage(-1);
    if (take(K_TAB_NEXT)) cycleMenuPage(1);

    const int activePage = g_stack.empty() ? MAIN : g_stack.back();
    if (globalSearchShown()) {
        take(K_ALT);
        take(K_PIN);
        return searchResultsInput();
    }
    // Menu redesign: Home and the tabs (merged rows: NUM . picks the control, NUM + pins).
    if (rdUsesView(activePage)) return rdListInput(activePage);
    // Numpad . only acts inside a workspace (name a model / reject a candidate); never let a press from
    // the control center wait in the queue and act on arrival.
    take(K_ALT);
    take(K_PIN);
    if (activePage == MAIN) {
        // Dashboard: 2D focus over status cards, quick toggles and shortcuts.
        const int dx = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
        const int dy = take(K_DOWN) ? 1 : take(K_UP) ? -1 : 0;
        if (dx || dy) g_homeFocus = vhui::homeMove(g_homeFocus, dx, dy);
        (void)overlayTakeMouseWheel();  // nothing to scroll on the dashboard
        if (take(K_SELECT)) activateHomeTile(g_homeFocus);
    } else if (isWorkspacePage(activePage)) {
        // Preview card of a workspace: NUM 5 opens it.
        for (Key k : {K_UP, K_DOWN, K_LEFT, K_RIGHT}) take(k);
        (void)overlayTakeMouseWheel();
        if (take(K_SELECT)) openWorkspace(activePage);
    } else {
        genericListInput(activePage);
    }
}

// Catalog grids: NUM 4/6 one card, NUM 8/2 and the wheel one row.
int catalogMove() {
    int d = 0;
    if (take(K_LEFT)) d -= 1;
    if (take(K_RIGHT)) d += 1;
    if (take(K_UP)) d -= vhui::kCardCols;
    if (take(K_DOWN)) d += vhui::kCardCols;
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
    const int category = take(K_NEXT) ? 1 : take(K_PREV) ? -1 : 0;
    const int filter = take(K_TAB_NEXT) ? 1 : take(K_TAB_PREV) ? -1 : 0;
    if (isLibraryPage(page)) {  // menu redesign: PgUp/PgDn the families (left), NUM 7/9 the class chips
        if (category) return catStepFamily(page, category);
        if (filter) return catStepChip(page, filter);
        const auto& visible = filteredLibraryIndices(page);
        int& selected = g_cursor[page];  // index in cached visible list
        moveSelection(selected, static_cast<int>(visible.size()), catalogMove());
        if (take(K_SELECT) && !visible.empty()) spawnLibraryRecord(page, visible[static_cast<size_t>(selected)]);
        if (take(K_ALT) && !visible.empty()) openNameDialog(page, visible[static_cast<size_t>(selected)]);
    } else if (page == CLOTHING_LIBRARY_P) {
        take(K_ALT);
        if (!g_clothesLoaded) rebuildClothingFilter();
        const int step = category ? category : filter;
        if (step) {
            g_clothCategory = vhhub::wrap(g_clothCategory + step, static_cast<int>(g_clothCategories.size()) + 1);
            g_clothSelection = 0;
            rebuildClothingFilter();
        }
        moveSelection(g_clothSelection, static_cast<int>(g_visibleClothes.size()), catalogMove());
        if (take(K_SELECT) && !g_visibleClothes.empty()) {
            const auto& c = g_clothes[static_cast<size_t>(g_visibleClothes[static_cast<size_t>(g_clothSelection)])];
            notify("Item id " + clothHash(c.hash) + ": " + c.base + (c.variant.empty() ? "" : " (" + c.variant + ")"));
        }
    } else if (page == WEAPON_LIBRARY_P) {
        take(K_ALT);
        const int step = category ? category : filter;
        if (step) {
            g_weaponCategory = vhhub::wrap(g_weaponCategory + step, static_cast<int>(weaponCategories().size()) + 1);
            g_weaponSelection = 0;
            rebuildWeaponFilter();
        }
        const auto& visible = filteredWeaponIndices();
        moveSelection(g_weaponSelection, static_cast<int>(visible.size()), catalogMove());
        if (take(K_SELECT) && !visible.empty()) equipWeaponIfOwned(visible[static_cast<size_t>(g_weaponSelection)]);
    } else if (page == CANDIDATES_P) {
        refreshCandidateView(false);
        if (category) {
            g_candidateStatusFilter = vhhub::wrap(g_candidateStatusFilter + category, 5);
            g_candidateSelection = 0;
            refreshCandidateView(true);
        }
        const int n = static_cast<int>(g_candidateView.size());
        if (take(K_UP) && n) g_candidateSelection = std::max(0, g_candidateSelection - 1);
        if (take(K_DOWN) && n) g_candidateSelection = std::min(n - 1, g_candidateSelection + 1);
        const int steps = wheelSteps();
        if (steps && n) g_candidateSelection = vhui::wheelCursor(g_candidateSelection, steps, 12, n);  // 12 rows shown
        const int direction = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
        if (direction) {
            g_candidateCategoryFilter = (g_candidateCategoryFilter + 1 + direction + 5) % 5 - 1;
            g_candidateSelection = 0;
            refreshCandidateView(true);
        }
        if (take(K_SELECT)) candidateAction(0);
        if (take(K_ALT)) candidateAction(1);
    } else {
        take(K_ALT);
        genericListInput(page);  // Discovery Logger, Signal Recorder: their switch lists
    }
}

// Workspace launcher: 3 x 2 tiles.
void handleHubInput() {
    for (Key k : {K_PREV, K_NEXT, K_TAB_PREV, K_TAB_NEXT, K_ALT}) take(k);
    (void)overlayTakeMouseWheel();
    const int dx = take(K_RIGHT) ? 1 : take(K_LEFT) ? -1 : 0;
    const int dy = take(K_DOWN) ? 1 : take(K_UP) ? -1 : 0;
    if (dx || dy) g_hubFocus = vhhub::gridMove(g_hubFocus, kHubTileCount, 4, dx, dy);
    if (take(K_SELECT)) openWorkspace(hubTilePage(g_hubFocus));
}

// Confirm dialog: NUM 4/6 choose, NUM 5 / Enter press, ESC / NUM 0 cancel.
void handleConfirmInput() {
    for (Key k : {K_PREV, K_NEXT, K_TAB_PREV, K_TAB_NEXT, K_UP, K_DOWN, K_ALT, K_HUB, K_SEARCH}) take(k);
    (void)overlayTakeMouseWheel();
    if (take(K_BACK)) {
        g_confirm.open = false;
        return;
    }
    if (take(K_LEFT)) g_confirm.focus = 0;
    if (take(K_RIGHT)) g_confirm.focus = 1;
    const bool enter = InterlockedExchange(&g_confirmEnter, 0) != 0;
    if (take(K_SELECT) || enter) confirmClick(g_confirm.focus);
}

bool gameWindowFocused() {
    // Lost only when it stays lost for half a second: a compositor that moves the focus for a moment while the
    // overlay takes the mouse no longer closes the menu (issue #5).
    static ULONGLONG lostAt = 0;
    if (gameInFront()) { lostAt = 0; return true; }
    const ULONGLONG now = GetTickCount64();
    if (!lostAt) lostAt = now;
    return now - lostAt < 500;
}

// ---- Arrange widgets (2026-12-19): the menu stays open for its mouse cursor and input block, but instead of the panel
// the widgets are shown with frames (game_state.inc drawArrange); drag them with the left button.
bool g_arrange = false;
int g_arrangeHeld = -1, g_arrangeHot = -1;
float g_arrangeGrabX = 0.f, g_arrangeGrabY = 0.f;
bool g_arrangeMouse = false, g_arrangeEnter = false, g_arrangeR = false, g_arrangePlus = false, g_arrangeMinus = false;
void arrangeStart() {
    vhgs::arrangeBegin();
    g_arrange = true;
    g_arrangeHeld = -1;
    g_arrangeMouse = keyDownRaw(VK_LBUTTON);  // the click on the row itself is no grab
    g_arrangeEnter = keyDownRaw(VK_RETURN);
    logLine("ViceMenu: arrange widgets: started");
}
void arrangeEnd(bool keep) {
    if (!g_arrange) return;
    g_arrange = false;
    g_arrangeHeld = -1;
    if (keep) vhgs::savePlaces();
    else vhgs::arrangeCancel();
    logLine(keep ? "ViceMenu: arrange widgets: kept (ViceMenu_Widgets.ini)" : "ViceMenu: arrange widgets: cancelled");
    notify(keep ? "Widgets: places kept" : "Widgets: back where they were");
}
void handleArrangeInput() {
    if (take(K_BACK)) return arrangeEnd(false);
    const bool enter = keyDownRaw(VK_RETURN);
    if ((enter && !g_arrangeEnter) || take(K_SELECT)) { g_arrangeEnter = enter; return arrangeEnd(true); }
    g_arrangeEnter = enter;
    float mx = 0.f, my = 0.f;
    const bool have = overlayMousePosition(&mx, &my);
    g_arrangeHot = have ? vhgs::widgetAt(mx, my) : -1;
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
    if (down && !g_arrangeMouse && have && g_arrangeHot >= 0) {
        float x, y, w, h;
        vhgs::widgetBox(g_arrangeHot, x, y, w, h);
        g_arrangeHeld = g_arrangeHot;
        g_arrangeGrabX = mx - x;
        g_arrangeGrabY = my - y;
    }
    if (down && have && g_arrangeHeld >= 0) vhgs::moveWidget(g_arrangeHeld, mx - g_arrangeGrabX, my - g_arrangeGrabY);
    if (!down) g_arrangeHeld = -1;
    g_arrangeMouse = down;
    for (auto& p : g_pressed) InterlockedExchange(&p, 0);  // no other menu key acts while arranging
}

void handleInput() {
    if (take(K_OPEN)) setMenuOpen(!g_open);
    if (!g_open && g_arrange) arrangeEnd(true);  // F4 keeps the places and closes the menu
    if (!g_open) {
        for (auto& p : g_pressed) InterlockedExchange(&p, 0);
        return;
    }
    if (!gameWindowFocused()) {
        if (g_arrange) arrangeEnd(true);
        setMenuOpen(false);
        return;
    }
    if (g_arrange) return handleArrangeInput();
    if (g_nameDialog.open) handleNameDialogInput();
    else if (g_confirm.open) handleConfirmInput();
    else if (miniShown()) handleMiniInput();
    else {
        if (take(K_HUB)) {
            g_searchActive = false;
            g_hubOpen = !g_hubOpen;
        }
        if (take(K_SEARCH) && !g_hubOpen) {  // NUM /: the workspace's own search field, else the global search
            g_searchActive = g_workspaceOpen && workspaceHasSearch(currentPage());
            if (!g_workspaceOpen) g_globalSearchActive = true;
        }
        if (g_hubOpen) handleHubInput();
        else if (g_workspaceOpen) handleWorkspaceInput();
        else handlePageInput();
    }

    // Mouse clicks are read through the original GetAsyncKeyState so the game
    // input hook can simultaneously suppress the same click from firing in-game.
    const bool mouseDown = keyDownRaw(VK_LBUTTON) && !miniPlayThrough();
    if (mouseDown && !g_mouseWasDown) {
        float x = 0.f, y = 0.f;
        if (overlayMousePosition(&x, &y)) dispatchMouseClick(x, y);
    } else if (mouseDown && g_scrollDrag.list != SCROLL_NONE) {
        float x = 0.f, y = 0.f;
        if (overlayMousePosition(&x, &y)) scrollListTo(g_scrollDrag.list, g_scrollDrag.page, y);
    }
    if (!mouseDown) g_scrollDrag = {};
    g_mouseWasDown = mouseDown;
    if (!miniShown() && !g_confirm.open && !g_nameDialog.open) rdRightClick();  // right click pins a row to Home

    // Back: field typing, launcher, workspace, search results, page, then close.
    if (take(K_BACK)) {
        if (g_searchActive) g_searchActive = false;
        else if (g_hubOpen) g_hubOpen = false;
        else if (g_workspaceOpen) leaveWorkspace();
        else if (globalSearchShown()) clearGlobalSearch();
        else if (g_stack.size() > 2) selectMenuPage(g_stack[g_stack.size() - 2]);  // a sub-page: back to its tab
        else if (g_stack.size() > 1) selectMenuPage(MAIN);
        else setMenuOpen(false);
    }
}

// ---------------------------------------------------------------------------
// Control Center overlay (layout in vice_ui.h): header with launcher, global search and logger state,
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

std::string selectedItemDescription(int pageIndex, const Item& item) {
    if (pageIndex == WEAPONS_P && (item.value == &g_loadout || item.label == "Give selected weapon set")) {
        const int index = std::clamp(g_loadout, 0, 3);
        return std::string(kLoadoutNames[index]) + " — " + kLoadoutDescriptions[index];
    }
    if (!item.description.empty()) return item.description;
    if (item.disabled) return "This operation has no verified backend in the current game-build SDK. It is intentionally disabled instead of calling an unknown native.";
    if (item.flag) return "Toggle this option on or off. Its value is applied by the plugin while the feature is active.";
    if (item.value) return "Use left/right to change the value. The selected value is shown on the right of this row.";
    if (item.page >= 0) return "Open this category to see its dedicated controls and content.";
    if (item.action) return "Run this action once. The result is reported in the ViceHook notification area.";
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
    }
}

std::string countText(uint64_t value) { return std::to_string(static_cast<unsigned long long>(value)); }

// vhui draws in reference pixels; hit regions and thumbnails take window fractions.
void hitRect(const vhhub::Rect& r, int kind, int arg) {
    addHit(vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h), kind, arg);
}

// Labs block (sidebar): switched-on [Lab] toggles and the number of [Lab] rows.
int labsActiveCount() {
    int n = 0;
    for (const Page& page : g_pages)
        for (const Item& item : page.items)
            if (item.lab && item.flag && *item.flag) ++n;
    return n;
}

int labRowCount() {
    int n = 0;
    for (const Page& page : g_pages)
        for (const Item& item : page.items) n += item.lab ? 1 : 0;
    return n;
}

int itemRightKind(const Item& it) {
    if (it.header) return 0;
    if (it.disabled) return 5;
    if (it.page >= 0) return 4;
    if (it.infoOnly) return 0;
    if (it.flag) return 1;
    if (it.value && !it.options.empty()) return 2;
    return it.action ? 3 : 0;
}

std::string itemValueText(const Item& it) {
    if (!it.value || it.options.empty()) return {};
    return it.options[static_cast<size_t>(std::clamp(*it.value, 0, static_cast<int>(it.options.size()) - 1))];
}

vhui::RowView rowViewFor(const Item& item, bool selected, bool compact) {
    vhui::RowView v;
    v.label = vhui::stripLab(item.label);
    v.kind = itemRightKind(item);
    v.value = itemValueText(item);
    v.on = item.flag && *item.flag;
    v.selected = selected;
    v.disabled = item.disabled;
    v.lab = item.lab;
    v.info = item.infoOnly;
    v.confirm = !item.confirm.empty();
    v.destructive = item.destructive;
    v.header = item.header;
    // Lab rows carry the LAB badge; the sub line only says what to do while they are locked (round 20: less noise).
    if (item.lab && item.disabled && !compact) v.sub = "Locked  \xC2\xB7  turn on SETTINGS > Labs to use it";
    if (!item.risk.empty() && !compact) {
        v.risk = true;
        v.sub = std::string(item.lab ? "[Lab]  \xC2\xB7  " : "") + "Can change the rest of the game - back up the save";
    }
    return v;
}

// One function row, drawn by vhui; the clicks are registered on the same rectangles. A click on the row
// only selects it (inspector on the right); only the control itself acts: the switch, the value arrows,
// the RUN button. Links and info rows open from anywhere on the row.
void drawItemRow(const vhhub::Rect& row, const Item& item, bool selected, int rowKind, int controlKind, int arg,
                 const char* path = nullptr, bool compact = false) {
    vhui::RowView view = rowViewFor(item, selected, compact);
    if (path) view.path = path;
    vhui::drawRow(row, view);
    if (item.header) return;  // a heading has no hit region
    const int kind = view.kind;
    const float controlW = vhui::listRowControlWidth(kind);
    const bool wholeRowActs = kind == 4 || (kind == 0 && item.infoOnly);
    hitRect(row, wholeRowActs ? controlKind : rowKind, arg);
    if (!wholeRowActs && controlW > 0.f)  // value control: left half steps back, right half forward
        hitRect(vhui::rowControlRect(row, kind), controlKind, arg);
}

vhui::InspectorView inspectorFor(int pageIndex, const Item& item, int position, int count) {
    vhui::InspectorView v;
    v.title = vhui::stripLab(item.label);
    v.description = selectedItemDescription(pageIndex, item);
    v.lab = item.lab;
    v.labsOn = g_labsEnabled;
    v.confirm = !item.confirm.empty();
    v.destructive = item.destructive;
    v.risk = item.risk;
    switch (itemRightKind(item)) {
        case 1:
            v.state = *item.flag ? "STATUS ON" : "STATUS OFF";
            v.stateColour = *item.flag ? vhui::kMint : vhui::kMuted;
            break;
        case 2:
            v.state = "READY";
            v.stateColour = vhui::kGreen;
            v.value = itemValueText(item);
            break;
        case 3: v.state = "READY"; v.stateColour = vhui::kGreen; break;
        case 4: v.state = "OPENS PAGE"; v.stateColour = vhui::kBlue; break;
        case 5:
            v.state = item.lab ? "EXPERIMENTAL \xC2\xB7 LOCKED" : "UNAVAILABLE";
            v.stateColour = vhui::kAmber;
            break;
        default: v.state = item.infoOnly ? "INFO" : "READ ONLY"; break;
    }
    v.interaction.push_back("Click the control on the right to apply; click the row to inspect.");
    v.interaction.push_back(item.value ? "NUM 4/6 change the value  \xC2\xB7  NUM 5 next value"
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
    Page& page = g_pages[static_cast<size_t>(activePage)];
    const int count = static_cast<int>(page.items.size());
    int& cur = g_cursor[activePage];
    cur = std::clamp(cur, 0, std::max(0, count - 1));
    if (count > 0) cur = skipHeadings(page, cur, 1);
    const int shown = std::min(count, vhui::kRowsVisible);
    const int first = std::max(0, std::min(cur - shown / 2, count - shown));
    vhui::drawListPanel("Functions", listFooter(first, shown, count));
    for (int slot = 0; slot < shown; ++slot) {
        const int i = first + slot;
        drawItemRow(vhui::rowRect(slot), page.items[static_cast<size_t>(i)], i == cur, HIT_OPTION_SELECT, HIT_OPTION, i);
    }
    vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_PAGE);
    if (count > 0)
        vhui::drawInspector(vhui::inspectorPanel(), inspectorFor(activePage, page.items[static_cast<size_t>(cur)], cur, count));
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
        const Item& item = g_pages[static_cast<size_t>(result.first)].items[static_cast<size_t>(result.second)];
        drawItemRow(vhui::rowRect(slot), item, index == cur, HIT_SEARCH_ROW, HIT_SEARCH_OPTION, index,
                    static_cast<size_t>(index) < g_searchPaths.size() ? g_searchPaths[static_cast<size_t>(index)].c_str()
                                                                     : pageTabLabel(result.first));
    }
    vhui::drawScrollBar(first, shown, count, addHit, HIT_SCROLLBAR, SCROLL_SEARCH);
    const std::pair<int, int> selected = g_searchResults[static_cast<size_t>(cur)];
    const Item& item = g_pages[static_cast<size_t>(selected.first)].items[static_cast<size_t>(selected.second)];
    const vhhub::Rect panel = vhui::inspectorPanel();
    vhui::drawInspector(panel, inspectorFor(selected.first, item, selected.second,
                                            static_cast<int>(g_pages[static_cast<size_t>(selected.first)].items.size())));
    const vhhub::Rect go{panel.x + panel.w - 24 - 180, panel.y + panel.h - 64, 180, 40};
    vhui::button(go, "GO TO PAGE  \xE2\x80\xBA", vhui::kOutline, 12.5f);
    hitRect(go, HIT_NAV, selected.first);
}

// Compact switch list inside the Logger and Signal Recorder workspaces (window fractions).
void drawCompactList(int activePage, float x, float y, float w, float h, int maxRows) {
    Page& page = g_pages[static_cast<size_t>(activePage)];
    const int count = static_cast<int>(page.items.size());
    if (count <= 0) return;
    int& cur = g_cursor[activePage];
    cur = std::clamp(cur, 0, count - 1);
    const float X = x * vhhub::kRefW, Y = y * vhhub::kRefH, W = w * vhhub::kRefW, H = h * vhhub::kRefH;
    const float pitch = std::min(54.f, (H - 30.f) / static_cast<float>(std::max(1, maxRows)));
    const int shown = std::min(count, maxRows);
    const int first = std::max(0, std::min(cur - shown / 2, count - shown));
    for (int i = first; i < first + shown; ++i) {
        const vhhub::Rect row{X, Y + (i - first) * pitch, W - (count > shown ? 12.f : 0.f), pitch - 6.f};
        drawItemRow(row, page.items[static_cast<size_t>(i)], i == cur, HIT_OPTION_SELECT, HIT_OPTION, i, nullptr, true);
    }
    if (count > shown) {
        const float trackH = shown * pitch - 6.f, thumbH = std::max(20.f, trackH * shown / count);
        vhhub::softR({X + W - 6, Y, 4, trackH}, vhui::kTrack, 2);
        vhhub::softR({X + W - 6, Y + (trackH - thumbH) * first / std::max(1, count - shown), 4, thumbH}, vhui::kMuted, 2);
    }
    const Item& selected = page.items[static_cast<size_t>(cur)];
    vhhub::T(shorten(selectedItemDescription(activePage, selected), 170), X + 4, Y + shown * pitch + 2, 13,
             selected.disabled ? vhui::kAmber : vhui::kMuted);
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
    m[2] = {"Vehicle", c.inVehicle ? shorten(c.vehicleName, 22) : "On foot", c.inVehicle ? std::string(line) : "no vehicle",
            vhui::kBlue};
    m[3] = {"Libraries", countText(c.vehicles + c.peds + c.animals + c.objects) + " models",
            "veh " + countText(c.vehicles) + "  npc " + countText(c.peds) + "  ani " + countText(c.animals) + "  prop " +
                countText(c.objects),
            vhui::kMint};
    m[4] = {"Candidates", countText(c.candidatesValidated) + " ready", countText(c.candidatesPending) + " pending",
            c.candidatesValidated ? vhui::kAmber : vhui::kMuted};
    const unsigned build = getGameVersion();
    m[5] = {"Game build", vhcompat::find(build) ? "Scarlett 1.0.2.1" : std::to_string(build),
            vhcompat::find(build) ? "verified build  \xC2\xB7  ViceHook 0.3.4" : "unknown build: checks refuse writes",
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
                                                    countText(g_pages[static_cast<size_t>(link.page)].items.size()) + " functions";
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
    std::string title = g_pages[static_cast<size_t>(page)].title, desc;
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
               "search and an inspector (colour, price, for whom). Catalogue only: wearing needs inventory natives that "
               "are not verified yet.";
        facts = {countText(g_clothes.size()) + " clothing items", countText(g_clothCategories.size()) + " categories",
                 "Pictures: atlas type 'clothing'", "Source: ViceHook_Clothing.tsv"};
    } else if (page == WEAPON_LIBRARY_P) {
        desc = "All weapon entries by category, with search and an inspector. Equip works for weapons you own; a single "
               "grant is a [Lab] feature.";
        facts = {countText(vhweapons::kWeaponCount) + " weapon entries", countText(weaponCategories().size()) + " categories",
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

// One atlas tile, if the index has one for this model and its page is loaded; false otherwise (nothing drawn).
bool drawAtlasTile(const std::string& type, const std::string& kind, const std::string& hash, float x, float y, float w,
                   float h) {
    vhthumbs::TileRef ref;
    if (!g_thumbIndex.Find(type, kind, hash, ref)) return false;
    const int texture = g_thumbPages.Acquire(utf8Path(g_thumbDirectory / vhthumbs::AtlasIndex::PageFile(type, ref.page)));
    if (texture < 0) return false;
    const vhthumbs::SourceRect src = vhthumbs::tileRect(ref.tile);
    drawImageRegion(texture, x, y, w, h, src.x, src.y, src.w, src.h, 1.f);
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
    return (page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P) && key && (key == g_lastPlayerModel || key == g_lastSecondaryModel);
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
    vhtheme::text(shorten(line, 150).c_str(), left, py + 0.032f, 0.0090f, kMuted, 0);
    // Custom pattern field (typing: keyboard, Enter keeps, Esc restores).
    const float fieldY = py + 0.052f, fieldW = 0.22f;
    vhtheme::rect(left, fieldY, fieldW, 0.026f, editing ? 0x1C3342F4 : 0x182437F4);
    if (editing) vhtheme::rect(left, fieldY + 0.024f, fieldW, 0.002f, kCyan);
    vhtheme::text(pattern.empty() && !editing ? "custom pattern (empty)" : (pattern + (editing ? "|" : "")).c_str(),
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
        vhtheme::text(shorten(e.text, 140).c_str(), left + 0.098f, ly, 0.0085f, kText, 0);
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
        vhtheme::text(shorten(shown.name, 44).c_str(), x + 0.135f, ry + 0.008f, 0.0092f, selected ? kText : kMuted, 0);
        snprintf(text, sizeof(text), "%llu passes  %llu seen  %u ind  %d%%", static_cast<unsigned long long>(c.passes),
                 static_cast<unsigned long long>(c.sightings), c.distinctEntities, c.confidence(thresholds));
        vhtheme::text(text, x + w - 0.020f, ry + 0.008f, 0.0088f, c.conflicts ? kAmber : kMuted, 2);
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
    const float tx = imgX + imgW + 0.012f;
    vhtheme::text(shorten(shown.name, 48).c_str(), tx, detailY + 0.012f, 0.0125f, kText, 0);
    snprintf(text, sizeof(text), "%s  |  %s  |  library type '%s'", vhcandidates::formatKey(c->modelKey).c_str(),
             vhcandidates::categoryName(c->category), libraryType);
    vhtheme::text(text, tx, detailY + 0.040f, 0.0092f, kCyan, 0);
    snprintf(text, sizeof(text), "%s  |  confidence %d%%  |  conflicts %u  |  source %s", vhcandidates::statusName(c->status),
             c->confidence(thresholds), c->conflicts, c->source.c_str());
    vhtheme::text(text, tx, detailY + 0.062f, 0.0090f, kMuted, 0);
    snprintf(text, sizeof(text), "%s%sfirst %s  last %s", shown.traits.empty() ? "" : "Traits (auto): ",
             shown.traits.empty() ? "" : (shown.traits + "  |  ").c_str(), c->firstSeenUtc.c_str(), c->lastSeenUtc.c_str());
    vhtheme::text(shorten(text, 96).c_str(), tx, detailY + 0.084f, 0.0085f, kMuted, 0);
    snprintf(text, sizeof(text), "Validated after %u passes, %u individual(s). %s", thresholds.validatedPasses,
             thresholds.validatedDistinctEntities, c->note.empty() ? "" : ("Note: " + c->note).c_str());
    vhtheme::text(shorten(text, 80).c_str(), tx, detailY + 0.106f, 0.0085f, c->note.empty() ? kMuted : kAmber, 0);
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
        card.title = shorten(c.base, 30);
        card.sub = shorten(c.variant.empty() ? hash : c.variant, 34);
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
        vhhub::T(g_clothes.empty() ? "NO CLOTHING LIST (ViceHook_Clothing.tsv missing)" : "NO MATCHING ITEMS", g.x + 24,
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
                {"Price", c.price.empty() ? "-" : "$" + c.price}, {"Colour", c.swatch.empty() ? "-" : c.swatch}};
    iv.description = "From the game's item database (vi-data items.json, local copy). The item id is the 32-bit hash "
                     "the inventory uses.";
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
    const auto& categories = weaponCategories();
    std::vector<vhui::Category> cats{{"Category", "", 0, 0, false},
                                     {"All weapons", countText(vhweapons::kWeaponCount), HIT_CATEGORY, 0, g_weaponCategory == 0}};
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
        const auto& weapon = vhweapons::kWeapons[static_cast<size_t>(visible[static_cast<size_t>(pos)])];
        char hash[24];
        snprintf(hash, sizeof(hash), "0x%08X", weapon.hash);
        vhui::CardView card;
        card.title = weapon.modelName;
        card.sub = std::string(hash) + "  \xC2\xB7  joaat32";
        card.badge = vhui::upper(weapon.category);
        card.selected = pos == g_weaponSelection;
        vhui::drawCard(r, card);
        if (!drawAtlasTile("weapon", "native_hash32", hash, vhui::cardImageRect(r)))
            vhui::drawImageStub(vhui::cardImageRect(r), vhui::upper(std::string(weapon.category).substr(0, 3)), vhui::kMint);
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
    const auto& weapon = vhweapons::kWeapons[static_cast<size_t>(visible[static_cast<size_t>(g_weaponSelection)])];
    char hash[24];
    snprintf(hash, sizeof(hash), "0x%08X", weapon.hash);
    iv.title = weapon.modelName;
    iv.sub = weapon.category;
    iv.facts = {{"Hash", hash}, {"Kind", "joaat32 weapon hash"}, {"Entry", countText(visible[static_cast<size_t>(g_weaponSelection)] + 1) + " of " + countText(vhweapons::kWeaponCount)}};
    iv.description = "Equip selects the weapon when you already own it (read with HAS_PED_GOT_WEAPON first).";
    iv.note = g_labsEnabled ? "Single-item grant: [Lab] game inventory request, owner check for 5 s"
                            : "Single-item grant: [Lab] - turn on SETTINGS > Labs first";
    iv.buttons.push_back({"EQUIP IF OWNED", vhui::kPrimary, HIT_WEAPON_EQUIP, 0, true});
    vhui::CatalogButton give{g_labsEnabled ? "GIVE [LAB]" : "GIVE: LABS OFF", vhui::kLocked, HIT_WEAPON_GIVE, 0, true};
    give.clickable = g_labsEnabled;  // GIVE [LAB] only registers its hit region while Labs is ON
    iv.buttons.push_back(give);
    vhui::drawCatalogInspector(iv, addHit);
    if (!drawAtlasTile("weapon", "native_hash32", hash, vhui::catalogImageRect()))
        vhui::drawImageStub(vhui::catalogImageRect(), vhui::upper(weapon.category), vhui::kMint);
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

// Header (launcher, global search, logger, build), group sidebar with the Labs block, footer key hints,
// page title + sub-page tabs of the active group.
void drawHubChrome(int activePage) {
    vhui::FrameView frame;
    frame.groups = &g_groups.names;
    frame.captions = kGroupCaptions;
    frame.activeGroup = g_groups.groupOf(rdNavTab(activePage));
    frame.pulse = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount64() % 1400) / 1400.f * 6.2832f));
    frame.loggerState = !g_loggerReady ? 0 : g_loggerToggle ? 2 : 1;
    frame.build = std::string("BUILD 1.0.2.1  \xC2\xB7  ") + vhui::kBrandName + " 0.10.0";
    const int logo = brandLogoTexture();
    frame.logo = logo >= 0;
    frame.searchText = globalSearchQuery();
    frame.searchActive = g_globalSearchActive;
    frame.caret = caretOn();
    frame.labsOn = g_labsEnabled;
    frame.labsActive = labsActiveCount();
    frame.labRows = labRowCount();
    if (g_workspaceOpen && isWorkspacePage(activePage))
        frame.hints = workspaceHints(activePage);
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
    vhui::drawFrame(frame, kinds, addHit);
    if (logo >= 0) {
        const vhhub::Rect r = vhui::brandLogoRect();
        drawImage(logo, vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h), 1.f);
    }

    vhui::PageHeader header;
    if (globalSearchShown()) {
        const std::string query = globalSearchQuery();
        header.title = "Search";
        header.subtitle = query.empty() ? "Type a word: every function on every page is searched."
                                        : countText(g_searchResults.size()) + " functions match \"" + query + "\"";
    } else {
        header.title = isLibraryPage(activePage) ? std::string(catName(activePage))  // the catalogue's name, not the page key
                                                 : g_pages[static_cast<size_t>(activePage)].title;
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
    return g_pages[static_cast<size_t>(page)].title;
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
         countText(vhweapons::kWeaponCount) + " weapons", 0xB6E05AFF},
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
    if (g_confirm.page < 0 || static_cast<size_t>(g_confirm.page) >= g_pages.size() || g_confirm.item < 0 ||
        static_cast<size_t>(g_confirm.item) >= g_pages[static_cast<size_t>(g_confirm.page)].items.size()) {
        g_confirm.open = false;
        return;
    }
    const Item& item = g_pages[static_cast<size_t>(g_confirm.page)].items[static_cast<size_t>(g_confirm.item)];
    vhui::ConfirmView view;
    view.title = vhui::stripLab(item.label);
    view.question = item.confirm;
    view.detail = item.lab ? "[Lab] feature: experimental, not verified in game. Details in the inspector." : "";
    view.destructive = item.destructive;
    view.risk = item.risk;
    view.focus = g_confirm.focus;
    vhui::drawConfirm(view, addHit, HIT_CONFIRM);
}

#include "redesign_view.inc"

void draw() {
    g_hitRegions.clear();
    if (g_arrange) return vhgs::drawArrange(g_arrangeHot, g_arrangeHeld);  // Arrange widgets: no panel
    if (g_stack.empty()) selectMenuPage(MAIN);
    if (miniShown()) {
        drawMiniBar();
        if (g_confirm.open) drawConfirmDialog();
        return;
    }
    const int activePage = g_stack.back();
    const bool workspace = g_workspaceOpen && isWorkspacePage(activePage);
    if ((workspace && isLibraryPage(activePage)) || activePage == VEH_GARAGE_P) g_thumbPages.BeginFrame();  // car cards
    else if (g_thumbPages.Resident()) g_thumbPages.ReleaseAll();  // no previews on screen: free decoded pages
    refreshSearchResults();
    drawHubChrome(activePage);
    if (globalSearchShown()) drawSearchResults();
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

void drawHud() {
    vhgs::tick();
    vhgs::drawWidget();
    vhstats::tick();  // Home: session stats (session_stats.inc), once a second
    if (g_cleanMode) return;  // clean recording mode: nothing of ours on screen (the Lua shapes are cleared each frame)
    if (S.showCoords) {
        Entity e = mover();
        Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        char b[96];
        snprintf(b, sizeof(b), "X %.1f  Y %.1f  Z %.1f", p.x, p.y, p.z);
        vhtheme::rect(0.40f, 0.005f, 0.20f, 0.03f, 0x0E1118D0);
        vhtheme::text(b, 0.50f, 0.009f, 0.018f, kText, 1);
    }
    vhgs::drawSpeedo(S.showSpeed);  // 2026-12-19: a round gauge while driving (game_state.inc); cruise control shows there
    vhgs::drawNav(S.showSpeed, false);  // 2026-12-19: the navigation widget, only with a waypoint
    vhgs::drawMeters(false);            // 2026-12-20: story meters (relationship, criminal profiles)
    drawLuaShapes();                    // 2026-12-20: shapes of the Lua mods (Route arrows)
}

// With ViceMenu.selftest beside the .asi: once in the world, check reads and
// writes by reading them back, open the menu for a while, log PASS/FAIL.
bool selftestAsked() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(g_module, path, MAX_PATH);
    std::wstring p = path;
    p = p.substr(0, p.find_last_of(L"\\/")) + L"\\ViceMenu.selftest";
    return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void check(const char* what, bool ok, const char* detail) {
    char b[256];
    snprintf(b, sizeof(b), "selftest %s: %s (%s)", ok ? "PASS" : "FAIL", what, detail);
    logLine(b);
}

void selftest() {
    logLine("selftest: waiting for the player ped");
    for (int i = 0; !me().valid(); i++) {
        if (i % 20 == 0) logLine("selftest: no player ped yet");
        WAIT(500);
    }
    logLine("selftest: player ped found, checking in 15 s");
    WAIT(15000);  // let the world settle after loading
    char d[160];
    Ped p = me();
    Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    snprintf(d, sizeof(d), "ped %016llx:%016llx at %.1f %.1f %.1f", (unsigned long long)p.a, (unsigned long long)p.b,
             pos.x, pos.y, pos.z);
    check("player ped and position", p.valid() && (pos.x != 0 || pos.y != 0), d);
    int hp = ENTITY::GET_ENTITY_HEALTH(p), max = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
    snprintf(d, sizeof(d), "health %d / %d", hp, max);
    check("health", max > 0, d);
    int h0 = CLOCK::GET_CLOCK_HOURS();
    addHours(1);
    WAIT(100);
    int h1 = CLOCK::GET_CLOCK_HOURS();
    snprintf(d, sizeof(d), "%d -> %d", h0, h1);
    check("clock +1 hour", h1 == (h0 + 1) % 24, d);
    Entity m = mover();
    Vector3 a = ENTITY::GET_ENTITY_COORDS(m, FALSE);
    step(0, 5);
    WAIT(50);
    Vector3 b = ENTITY::GET_ENTITY_COORDS(m, FALSE);
    snprintf(d, sizeof(d), "z %.2f -> %.2f", a.z, b.z);
    check("teleport up 5 m", b.z - a.z > 4.f && b.z - a.z < 7.f, d);  // the offset native measures from the entity root
    S.god = true;
    heal();
    snprintf(d, sizeof(d), "health %d / %d", ENTITY::GET_ENTITY_HEALTH(p), ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE));
    check("heal", ENTITY::GET_ENTITY_HEALTH(p) >= hp, d);
    S.god = false;  // round 14: the selftest no longer leaves god mode on
    snprintf(d, sizeof(d), "%d", PLAYER::GET_MAX_WANTED_LEVEL());
    check("max wanted level read", true, d);
    snprintf(d, sizeof(d), "%s", HUD::IS_WAYPOINT_ACTIVE() ? "set" : "not set");
    check("waypoint query", true, d);
    g_open = true;
    g_stack = {0, PLAYER_P};
    logLine("selftest: menu open on the Player page for 60 s");
    ULONGLONG until = GetTickCount64() + 60000;
    while (GetTickCount64() < until) {
        tickHeld();
        draw();
        drawHud();
        WAIT(0);
    }
    g_open = false;
    logLine("selftest: done");
}

// This run's log file in ViceLogs (ViceHook's getRunLogPath); empty if ViceHook cannot say.
std::filesystem::path runLogPath(const char* base) {
    char path[MAX_PATH * 3] = {};
    if (!getRunLogPath(base, path, sizeof(path))) return {};
    return std::filesystem::u8path(path);
}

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
        snprintf(b, sizeof(b), "ViceMenu: menu frames %.1f per s, longest gap %llu ms, draw %.1f ms avg",
                 st.frames * 1000.0 / static_cast<double>(now - st.since), static_cast<unsigned long long>(st.longestGap),
                 static_cast<double>(st.drawMs) / st.frames);
        logLine(b);
        st.since = now;
        st.frames = 0;
        st.longestGap = st.drawMs = 0;
    }
}

void scriptMainImpl() {
    build();
    loadGarageTenAtStart();
    loadThemeAtStart();
    captureStartValues();
    loadUnlockAtStart();
    loadSettingsAtStart();
    g_hitRegions.reserve(160);
    rebuildWeaponFilter();
    g_catalogLogger = new (std::nothrow) vhcatalog::CatalogLogger();
    const auto logDirectory = moduleDirectory();
    g_thumbDirectory = logDirectory;
    logLine(("ViceMenu: " + loadThumbIndex()).c_str());
    // Logs of this run go to ViceLogs\<name>_<date>_<time>.log beside ViceHook.dll (one file per game start, round 12);
    // the catalog, candidates and other data files stay beside the menu.
    const std::filesystem::path signalsLog = runLogPath("ViceHook_Signals"), discoveryLog = runLogPath("ViceHook_Discovery");
    if (!logDirectory.empty()) {
        vhsignals::Options options;
        options.rotateBytes = 32ull << 20;  // 32 MB per file in one run, then <name>.1.log
        if (!signalsLog.empty()) {
            options.fileName = signalsLog.filename().string();
            auto old = signalsLog.filename();
            options.oldFileName = old.replace_extension(".1.log").string();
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
            "ViceHook_Candidates.tsv", [](const std::string& text) { g_candidates.Deserialize(text); },
            [] { return g_candidates.Serialize(); });
    }
    if (!g_catalogLogger || logDirectory.empty() || !g_catalogLogger->Start(logDirectory)) {
        delete g_catalogLogger;
        g_catalogLogger = nullptr;
        g_loggerReady = false;
        logLine("ViceMenu: Discovery Logger could not start; menu remains available");
    } else {
        g_loggerReady = true;
        logLine("ViceMenu: Discovery Logger worker ready (default OFF)");
    }
    g_loggerToggle = false;
    if (selftestAsked()) selftest();
    char hello[192];
    const std::string secondOpen = g_secondKey[K_OPEN] ? " or " + vkName(g_secondKey[K_OPEN]) : std::string();
    snprintf(hello, sizeof(hello), "ViceMenu ready on game build %u: F4%s opens unified control (mouse + keyboard)",
             getGameVersion(), secondOpen.c_str());
    notify(hello);
    for (;;) {
        vhperf::tickBegin();
        VH_PERF_CALL("handleInput", handleInput());
        VH_PERF_CALL("tickHeld", tickHeld());
        VH_PERF_CALL("tickRestoreSettings", tickRestoreSettings());
        VH_PERF_CALL("tickWorkshop", tickWorkshop(g_stack.empty() ? MAIN : g_stack.back()));
        VH_PERF_CALL("tickPeople", tickPeople(g_stack.empty() ? MAIN : g_stack.back()));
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
            if (closingInputHeld()) blockGameInput(VH_BLOCK_KEYBOARD | VH_BLOCK_MOUSE);
            else g_holdBlockAfterClose = false;  // all released: the game has its input back
        } else if (g_noLeftClickGas && !keyDownRaw(VK_RBUTTON) && myVehicle().valid()) {
            VH_PERF_CALL("blockGameInput", blockGameInput(VH_BLOCK_LEFT_CLICK));
        }
        VH_PERF_CALL("drawHud", drawHud());
        vhperf::tickEnd();
        WAIT(0);
    }
}

void shutdownMenuPlugin();

void scriptMain() {
    try {
        scriptMainImpl();
    } catch (...) {
        logLine("ViceMenu: script exception; shutting down Discovery Logger");
        shutdownMenuPlugin();
    }
}

void shutdownMenuPlugin() {
    setMenuOpen(false);
    overlaySetMouseMode(false);
    // Registered with ViceHook's unload lifecycle, so this runs outside DllMain
    // after the menu fiber stops but before the plugin image is unmapped.
    if (g_catalogLogger) {
        if (!g_catalogLogger->Stop())
            logLine("ViceMenu: Discovery Logger final persistence failed; check disk space and folder permissions");
        delete g_catalogLogger;
        g_catalogLogger = nullptr;
    }
    g_loggerReady = false;
    g_loggerToggle = false;
    g_nearbyBuffer.release();
    // A trace started from the Signals page keeps running in ViceHook (the tracer belongs to the
    // script thread, this may not be it); the recorder itself writes what is pending and stops.
    if (g_signals) {
        g_signals->Stop();
        delete g_signals;
        g_signals = nullptr;
    }
    g_signalsEnabled = false;
}

#include "session_stats.inc"
#include "upstream_features.inc"

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        scriptRegister(module, scriptMain);
        scriptSetUnloadCallback(module, shutdownMenuPlugin);
        keyboardHandlerRegister(onKey);
    } else if (reason == DLL_PROCESS_DETACH) {
        // Worker shutdown/join is handled by shutdownMenuPlugin before FreeLibrary.
        scriptUnregister(module);
        keyboardHandlerUnregister(onKey);
    }
    return TRUE;
}
