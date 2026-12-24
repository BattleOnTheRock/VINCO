#include "viewing.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "../../sdk/vinco/invoke.h"
#include "../compat.h"
#include "../game/image.h"
#include "../host.h"
#include "../text_core.h"

namespace vinco::viewing {
namespace {

// ---- The game's functions used here, each once ------------------------------------------------------------------------
// A yes or no is asked for as bool: the game fills only the lowest byte of such an answer.
constexpr uint32_t kCameraTypes[] = {textcore::nameHash("DEFAULT_SCRIPTED_CAMERA"), textcore::nameHash("DEFAULT_SCRIPTED_FLY_CAMERA")};
constexpr int kTypes = 2;

Vector3 gameEye() { return vh::invoke<Vector3>(0xF467A691A6ACDFDFull); }           // GET_GAMEPLAY_CAM_COORD
Vector3 gameTurn() { return vh::invoke<Vector3>(0xA7D6A859FDAD2D4Aull, 2); }       // GET_GAMEPLAY_CAM_ROT
float gameLens() { return vh::invoke<float>(0x311391AF095691A5ull); }              // GET_GAMEPLAY_CAM_FOV
Vector3 pictureEye() { return vh::invoke<Vector3>(0x13D4BE90ACAD1FDAull); }        // GET_FINAL_RENDERED_CAM_COORD
float pictureLens() { return vh::invoke<float>(0xE1AF7095FB508868ull); }           // GET_FINAL_RENDERED_CAM_FOV
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }         // GET_ENTITY_COORDS
bool exists(Entity e) { return e.valid() && vh::invoke<bool>(0xD1F0E9882BD42914ull, e); }           // DOES_ENTITY_EXIST
bool dead(Entity e) { return vh::invoke<bool>(0x18AFB44582A4E077ull, e); }                          // IS_ENTITY_DEAD
void freeze(Entity e, bool on) { vh::invoke<void>(0x294E68AB82610485ull, e, on ? TRUE : FALSE); }   // FREEZE_ENTITY_POSITION
void show(Entity e, bool on) { vh::invoke<void>(0x37B27ED0E86B4B03ull, e, on ? TRUE : FALSE); }     // SET_ENTITY_VISIBLE
void solid(Entity e, bool on) { vh::invoke<void>(0xF6BAC47309907DF6ull, e, on ? TRUE : FALSE, FALSE, FALSE); }  // SET_ENTITY_COLLISION
void scriptCameras(bool on) { vh::invoke<void>(0x1B6BD1B0CCD7EE98ull, on ? TRUE : FALSE, FALSE, 0, TRUE, FALSE, 0); }  // RENDER_SCRIPT_CAMS
bool cameraThere(int c) { return vh::invoke<bool>(0x89B028FBEAC52BA8ull, c); }                      // DOES_CAM_EXIST
bool cameraShown(int c) { return vh::invoke<bool>(0x3AC92C60BBEA0759ull, c); }                      // IS_CAM_RENDERING
void cameraAt(int c, Vector3 at) { vh::invoke<void>(0x611B6219061182BEull, c, at, FALSE); }         // SET_CAM_COORD
void cameraTurned(int c, Vector3 r) { vh::invoke<void>(0xF52878E69C20597Eull, c, r, 2, FALSE); }    // SET_CAM_ROT
void cameraLens(int c, float lens) { vh::invoke<void>(0x77262BD6D89991A6ull, c, lens); }            // SET_CAM_FOV
void focusOn(Vector3 at) { vh::invoke<void>(0x99BABF1DDA091077ull, at, Vector3{0.f, 0.f, 0.f, 0.f}); }  // SET_FOCUS_POS_AND_VEL
void focusBack() { vh::invoke<void>(0x1B6C104179335083ull); }                      // CLEAR_FOCUS

bool faulted() { return vinco::lastCall == VINCO_CALL_FAULT; }

void say(const char* format, ...) {  // one line of the log
    char line[320];
    va_list list;
    va_start(list, format);
    std::vsnprintf(line, sizeof line, format, list);
    va_end(list);
    host::logLine(line);
}

bool usable(Vector3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
Vector3 moved(Vector3 at, Vector3 way, float metres) { return Vector3{at.x + way.x * metres, at.y + way.y * metres, at.z + way.z * metres, 0.f}; }
float between(Vector3 a, Vector3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// A script camera of one of the two types, active, placed, and shown. -1: the game gives none.
int newCamera(int type, const Eye& eye) {
    int c = vh::invoke<int>(0x15B993B9A8320786ull, kCameraTypes[type], FALSE);     // CREATE_CAMERA
    if (vinco::lastCall != VINCO_CALL_DONE || c < 0) return -1;
    vh::invoke<void>(0x9EC7FF3778D6A435ull, c, TRUE);                              // SET_CAM_ACTIVE
    cameraAt(c, eye.at), cameraTurned(c, Vector3{eye.pitch, 0.f, eye.yaw, 0.f}), cameraLens(c, eye.lens);
    scriptCameras(true);
    return c;
}
// Is this camera the one that is seen? The game says so, or the picture is taken from its place or through its lens - which proves
// nothing while the game's own camera has the same place and lens.
enum class Seen { no, yes, cannotTell };
Seen inPicture(int c, const Eye& eye) {
    if (cameraShown(c)) return Seen::yes;
    if (between(gameEye(), eye.at) > 3.f) return between(pictureEye(), eye.at) <= 2.f ? Seen::yes : Seen::no;
    if (std::fabs(gameLens() - eye.lens) > 2.f) return std::fabs(pictureLens() - eye.lens) < 1.f ? Seen::yes : Seen::no;
    return Seen::cannotTell;
}

constexpr uint64_t kTrial = 400;  // ms after which a new camera must be the one that is seen

}  // namespace

void endCamera(int& handle) {
    if (handle >= 0 && cameraThere(handle)) {
        vh::invoke<void>(0x9EC7FF3778D6A435ull, handle, FALSE);                    // SET_CAM_ACTIVE
        vh::invoke<void>(0x2802AEBAB1981F49ull, handle, FALSE);                    // DESTROY_CAM
    }
    handle = -1;
}

// ---- The ray ----------------------------------------------------------------------------------------------------------
Hit ray(Vector3 from, Vector3 to, Entity ignore, int what, int options) {
    Hit h;
    if (!usable(from) || !usable(to)) return h;
    const int number = vh::invoke<int>(0x5CE1AA79C886F927ull, from, to, what, ignore, options);  // START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE
    if (vinco::lastCall != VINCO_CALL_DONE) return h;
    // The game writes whole vectors into all four, with an instruction that faults unless the address divides by 16.
    struct alignas(16) Cell { uint8_t byte[16]; } hit{}, at{}, normal{}, thing{};
    const auto cell = [](Cell& c) { return reinterpret_cast<Any>(&c); };
    const int answer = vh::invoke<int>(0xAEF704E212175383ull, number, cell(hit), cell(at), cell(normal), cell(thing), FALSE);  // GET_SHAPE_TEST_RESULT
    if (vinco::lastCall != VINCO_CALL_DONE || answer != 2 || hit.byte[0] == 0) return h;
    std::memcpy(&h.at, &at, sizeof h.at), std::memcpy(&h.normal, &normal, sizeof h.normal), std::memcpy(&h.thing, &thing, sizeof h.thing);
    if (!usable(h.at)) return Hit{};
    h.any = true, h.distance = between(from, h.at);
    return h;
}
Hit ahead(float metres) {
    if (cameraTurn() == Turn::neither) return {};
    const Vector3 eye = gameEye(), way = forwardOf(gameTurn());
    const Entity you = host::me(), carrier = host::mover();
    Vector3 from = eye;
    for (int tries = 0; tries < 3; ++tries) {  // the ray leaves out one thing: in a vehicle it can still meet you in it
        Hit h = ray(from, moved(eye, way, metres), carrier);
        h.distance = h.any ? between(eye, h.at) : 0.f;
        if (!h.any || !h.thing.valid() || (h.thing != you && h.thing != carrier)) return h;
        from = moved(h.at, way, 0.7f);
        if (between(eye, from) >= metres) break;
    }
    return {};
}

// ---- Which way the camera looks ---------------------------------------------------------------------------------------
void TurnCheck::look(Vector3 camera, Vector3 rotation, Vector3 you, bool inVehicle) {
    if (state_ == Turn::radians || !usable(camera) || !usable(rotation) || !usable(you)) return;
    const float gap = between(camera, you);
    if (gap < 1.f || gap > 15.f) return;  // in first person, or a camera that does not follow you
    const Vector3 way = forwardOf(rotation);
    const float fit = ((you.x - camera.x) * way.x + (you.y - camera.y) * way.y + (you.z - camera.z) * way.z) / gap;
    if (fit > 0.8f) {
        ++fits_;
    } else {  // at most 200 of each: a wrong verdict is put right within half a minute
        misses_ = std::min(misses_ + 1, 200);
        // A camera on the bonnet has you at its back, or beside it while you look round, for as long as you like: no proof of anything.
        if (!inVehicle && fit > -0.5f) against_ = std::min(against_ + 1, 200);
    }
    state_ = fits_ >= 5 && fits_ > misses_ ? Turn::radians : against_ >= 60 && against_ > fits_ * 2 ? Turn::neither : Turn::unknown;
}
namespace {
TurnCheck g_turn;
uint64_t g_nextTurnLook = 0;
}  // namespace
Turn cameraTurn() { return g_turn.state(); }
void checkCameraTurn(uint64_t now) {
    if (g_turn.state() == Turn::radians || now < g_nextTurnLook) return;
    g_nextTurnLook = now + 100;
    const Ped you = host::me();
    if (!you.valid()) return;
    const Turn was = g_turn.state();
    g_turn.look(gameEye(), gameTurn(), coordsOf(you), host::myVehicle().valid());
    if (g_turn.state() == was) return;
    if (g_turn.state() == Turn::radians) host::logLine("VINCO: camera rotations are radians (the camera behind you looks at you)");
    if (g_turn.state() == Turn::neither) host::logLine("VINCO: camera rotations fit neither way - freecam, impact effects and lightning say so");
}

// ---- What a shot does -------------------------------------------------------------------------------------------------
namespace {
uint64_t g_nextImpact = 0;
bool g_impactTold = false, g_impactOff = false;

// Never you, your vehicle, the other story person or what they sit in, a player. Where the game gives no answer the thing stays, too.
bool mayGo(Entity thing) {
    const auto answered = [] { return vinco::lastCall == VINCO_CALL_DONE; };
    const Ped other = host::otherCharacter();
    if (thing == host::me() || thing == host::myVehicle() || thing == host::mover() || thing == other) return false;
    if (other.valid() && (vh::invoke<Entity>(0xE5D157829F6B52FEull, other, FALSE) == thing || !answered())) return false;  // GET_VEHICLE_PED_IS_USING
    const bool person = vh::invoke<bool>(0xD225B15A307E896Eull, thing);                                                   // IS_ENTITY_A_PED
    if (!answered() || !person) return answered();
    return !vh::invoke<bool>(0x73934974EDACB3CBull, thing) && answered();                                                 // IS_PED_A_PLAYER
}
void removeThing(Entity thing) {
    vh::invoke<void>(0xF7D1A79123E63D77ull, thing, TRUE, TRUE);  // SET_ENTITY_AS_MISSION_ENTITY: only a script's own thing may be deleted
    if (faulted()) return;
    Out<Entity> out(thing);
    vh::invoke<void>(0x42E65B68B32C7387ull, out.cell());         // DELETE_ENTITY takes the address of a reference and clears it
}
}  // namespace

void tickImpact(Impact what, uint64_t now) {
    if (what == Impact::off || g_impactOff || now < g_nextImpact) return;
    const Ped you = host::me();
    if (!you.valid() || !vh::invoke<bool>(0x32F80E5ECB9E97D7ull, you)) return;  // IS_PED_SHOOTING
    g_nextImpact = now + 80;
    if (cameraTurn() == Turn::neither) {
        if (!g_impactTold) host::notify("Impact effect: not on this version of the game");
        g_impactTold = true;
        return;
    }
    const Hit h = ahead();
    if (!h.any) return;
    const float away = between(coordsOf(you), h.at);
    const bool thing = exists(h.thing);
    switch (what) {
    case Impact::explosion:
        if (away >= 3.f) vh::invoke<void>(0x6256DACF8290A709ull, h.at, 0, 1.f, TRUE, FALSE, 0.5f);         // ADD_EXPLOSION
        break;
    case Impact::fire:
        if (away >= 3.f) vh::invoke<int>(0xFBAFC777947C9E81ull, h.at, 25.f, static_cast<Any>(0), 1.f, 0);  // START_SCRIPT_FIRE
        break;
    case Impact::goThere: host::teleport(host::mover(), Vector3{h.at.x, h.at.y, h.at.z + 1.f, 0.f}); break;
    case Impact::remove:
        if (thing && mayGo(h.thing)) removeThing(h.thing);
        break;
    case Impact::push:
        if (thing) {
            const Vector3 way = forwardOf(gameTurn());
            vh::invoke<void>(0xCCC0F63B0EA170A2ull, h.thing, 1, Vector3{way.x * 60.f, way.y * 60.f, way.z * 60.f + 10.f, 0.f}, Vector3{0.f, 0.f, 0.f, 0.f}, 0, FALSE, TRUE,
                             TRUE, FALSE, TRUE);  // APPLY_FORCE_TO_ENTITY, in the directions of the world
        }
        break;
    case Impact::off: break;
    }
    if (!faulted()) return;  // no line for each shot, but for the one that went wrong
    g_impactOff = true;
    say("VINCO: impact effect %d: fault 0x%08X, %.1f m away at %.1f %.1f %.1f - off for this session", static_cast<int>(what), vinco::lastFault, away, h.at.x, h.at.y, h.at.z);
    host::notify("Impact effect: switched off for this session after a fault (see the VINCOHook log)");
}

namespace {
bool g_lightningOff = false;
}  // namespace
Answer lightning() {
    constexpr uint64_t kBolt = 0x2E86A683986BCAC8ull;  // _FORCE_LIGHTNING_FLASH_AT_COORDS
    constexpr const char* kLightningOff = "Lightning: switched off for this session after a fault (see the VINCOHook log)";
    const Ped you = host::me();
    if (g_lightningOff) return {Outcome::fault, 0, kLightningOff};
    if (!host::nativeExists(kBolt) || cameraTurn() == Turn::neither) return {Outcome::notHere, 0, "Lightning: not in this game build"};
    if (!you.valid()) return {};
    const Vector3 here = coordsOf(you), level = forwardOf(Vector3{0.f, 0.f, gameTurn().z, 0.f});
    const Hit h = ahead();
    const Vector3 at = h.any ? h.at : moved(here, level, 30.f);
    const float away = between(here, at);
    if (away < 15.f) return {Outcome::refused, 0, "Lightning: look at something at least 15 m away"};
    vh::invoke<void>(0x2E86A683986BCAC8ull, at);
    say("VINCO: lightning: asked for %.1f %.1f %.1f, %.1f m from you at %.1f %.1f %.1f, %s; answer %d, fault 0x%08X", at.x, at.y, at.z, away, here.x, here.y, here.z,
        !h.any ? "nothing ahead" : h.thing.valid() ? "a thing ahead" : "house or ground ahead", vinco::lastCall, vinco::lastFault);
    if (faulted()) return g_lightningOff = true, Answer{Outcome::fault, 0, kLightningOff};
    if (vinco::lastCall != VINCO_CALL_DONE) return {Outcome::failed, 0, "Lightning: not in this game build"};
    const int64_t metres = static_cast<int64_t>(away);
    return {Outcome::done, metres, "Lightning strike " + std::to_string(metres) + " m away"};
}

// ---- Free camera and wide view: the arithmetic ------------------------------------------------------------------------
Eye steered(Eye eye, const Steer& s, float seconds) {
    constexpr float kSteepest = 89.f * kDegree, kSpeed = 10.f, kLensSpeed = 40.f, kRound = 360.f * kDegree;
    const float dt = std::isfinite(seconds) ? std::clamp(seconds, 0.f, 0.1f) : 0.f;  // a stutter is no leap
    if (std::isfinite(s.yaw)) eye.yaw = std::remainder(eye.yaw + s.yaw, kRound);
    if (std::isfinite(s.pitch)) eye.pitch = std::clamp(eye.pitch + s.pitch, -kSteepest, kSteepest);
    eye.lens = std::clamp(eye.lens + s.lens * kLensSpeed * dt, 10.f, 120.f);
    const Vector3 front = forwardOf(Vector3{eye.pitch, 0.f, eye.yaw, 0.f}), side{std::cos(eye.yaw), std::sin(eye.yaw), 0.f, 0.f};
    Vector3 way{front.x * s.ahead + side.x * s.right, front.y * s.ahead + side.y * s.right, front.z * s.ahead + s.up, 0.f};
    const float length = between(way, Vector3{0.f, 0.f, 0.f, 0.f});
    if (length < 0.001f) return eye;
    const float speed = kSpeed * (s.fast ? 4.f : 1.f) * (s.slow ? 0.25f : 1.f);
    eye.at = moved(eye.at, way, speed * dt / std::max(1.f, length));  // two directions at once are not faster
    return eye;
}
float widerLens(float degrees, float share) {
    if (!(degrees > 1.f && degrees < 170.f) || !(share > 0.f)) return degrees;
    return std::clamp(2.f * std::atan(std::tan(degrees * 0.5f * kDegree) * share) / kDegree, 1.f, 130.f);
}

// ---- Free camera and ghost --------------------------------------------------------------------------------------------
namespace {
struct FreeCamera {
    bool on = false, byYou = false, seen = false, shotsAnyway = false;
    int handle = -1, type = 0, tried = 0;  // tried: a bit for each type
    uint64_t madeAt = 0, nextHold = 0;
    Eye eye;
    bool looked = false;
    float pitch = 0.f, yaw = 0.f;  // of the game's camera, a tick ago
    Ped who{};
    Entity held{};                 // you or your vehicle: stands still meanwhile
    Vector3 home{};                // where it goes back to when it flew itself
} g_free;
int g_goodType = 0;  // the type that was seen before in this session comes first

struct Ghost {
    bool on = false, cameraBefore = false;
    host::OwnRows before;
} g_ghost;

int nextType(const FreeCamera& f) {
    for (const int type : {g_goodType, 0, 1})
        if (!(f.tried >> type & 1)) return type;
    return -1;
}
bool openCamera(uint64_t now) {  // the next type that the game makes a camera of
    FreeCamera& f = g_free;
    for (int type; (type = nextType(f)) >= 0;) {
        f.tried |= 1 << type;
        f.handle = newCamera(type, f.eye);
        if (f.handle >= 0) return f.type = type, f.madeAt = now, f.seen = false, true;
        host::logLine("VINCO: freecam: the game makes no camera of type " + std::to_string(type));
    }
    return false;
}
void flyYourself() {
    FreeCamera& f = g_free;
    f.byYou = true;
    f.home = f.eye.at = coordsOf(f.held);
    solid(f.held, false);
    host::logLine("VINCO: freecam: no script camera is shown - you fly yourself");
    host::notify("Freecam: the script camera did not render - flying with your character (it goes back on exit)");
}
Steer keysAndPad() {
    const auto held = [](int a, int b, int c) { return host::keyHeld(a) || (b && host::keyHeld(b)) || (c && host::keyHeld(c)); };
    const auto both = [](bool plus, bool minus) { return static_cast<float>(plus) - static_cast<float>(minus); };
    Steer s;
    // The left stick, or the d-pad (keepFromGame holds that one back).
    s.ahead = both(held('W', VK_GAMEPAD_LEFT_THUMBSTICK_UP, VK_GAMEPAD_DPAD_UP), held('S', VK_GAMEPAD_LEFT_THUMBSTICK_DOWN, VK_GAMEPAD_DPAD_DOWN));
    s.right = both(held('D', VK_GAMEPAD_LEFT_THUMBSTICK_RIGHT, VK_GAMEPAD_DPAD_RIGHT), held('A', VK_GAMEPAD_LEFT_THUMBSTICK_LEFT, VK_GAMEPAD_DPAD_LEFT));
    s.up = both(held(VK_SPACE, 'E', VK_GAMEPAD_RIGHT_TRIGGER), held(VK_CONTROL, 'Q', VK_GAMEPAD_LEFT_TRIGGER));
    s.lens = both(held('X', 0, 0), held('Z', 0, 0));
    s.fast = held(VK_SHIFT, 0, 0), s.slow = held(VK_MENU, 0, 0);
    return s;
}
// What steers the camera must not steer the game: no jump, no shot, no weapon wheel.
void keepFromGame() {
    vinco::hook->blockInput(VINCO_BLOCK_KEYBOARD | VINCO_BLOCK_LEFT_CLICK | VINCO_BLOCK_PAD_NAV);
    if (g_free.shotsAnyway || !(host::keyHeld(VK_GAMEPAD_RIGHT_TRIGGER) || host::keyHeld(VK_GAMEPAD_LEFT_TRIGGER))) return;
    // The pad's triggers always reach the game. What this native takes for "player" is not proven: one answer that is not "done" ends it.
    const int player = vh::invoke<int>(0x26A8372BB81C7A4Full);                     // GET_PLAYER_INDEX
    vh::invoke<void>(0x2A060376D68F6D60ull, player, TRUE);                         // DISABLE_PLAYER_FIRING, for this picture
    g_free.shotsAnyway = vinco::lastCall != VINCO_CALL_DONE;
}
void tickFreeCamera(uint64_t now, float seconds) {
    FreeCamera& f = g_free;
    const Ped you = host::me();
    if (!you.valid() || you != f.who || dead(you)) return freeCameraOff("ended");
    if (f.handle >= 0 && !f.seen && now - f.madeAt >= kTrial) {
        const Seen seen = inPicture(f.handle, f.eye);
        if (seen == Seen::yes) {
            f.seen = true, g_goodType = f.type;
            host::logLine("VINCO: freecam: camera renders (type " + std::to_string(f.type) + ")");
            host::notify("Freecam on: W/A/S/D, Space/E up, Ctrl/Q down, Shift fast, Alt slow, Z/X zoom (menu closed)");
        } else if (seen == Seen::no) {
            host::logLine("VINCO: freecam: camera of type " + std::to_string(f.type) + " is not shown");
            endCamera(f.handle);
            if (!openCamera(now)) scriptCameras(false), focusBack(), flyYourself();
        }
    } else if (f.seen && !cameraThere(f.handle)) {
        return freeCameraOff("the game took the camera away");
    }
    const bool steering = !host::menuOpen();
    Steer s = steering ? keysAndPad() : Steer{};
    const Vector3 turn = gameTurn();  // mouse and stick turn the game's camera; what it turns, this one turns
    if (f.looked && usable(turn)) s.pitch = turn.x - f.pitch, s.yaw = std::remainder(turn.z - f.yaw, 360.f * kDegree);
    if (usable(turn)) f.looked = true, f.pitch = turn.x, f.yaw = turn.z;
    const float lens = f.eye.lens;
    f.eye = steered(f.eye, s, seconds);
    if (now >= f.nextHold) {  // the game's scripts free you now and then, and a camera of ours that ends takes this one with it
        f.nextHold = now + 200;
        freeze(f.held, true);
        if (f.handle >= 0 && now != f.madeAt && inPicture(f.handle, f.eye) == Seen::no) scriptCameras(true);
    }
    if (f.byYou) {
        host::placeAt(f.held, f.eye.at);
    } else {
        cameraAt(f.handle, f.eye.at), cameraTurned(f.handle, Vector3{f.eye.pitch, 0.f, f.eye.yaw, 0.f});
        if (f.eye.lens != lens) cameraLens(f.handle, f.eye.lens);
        focusOn(f.eye.at);  // the world loads round the camera, not round you
    }
    if (steering) keepFromGame();
}
}  // namespace

Answer freeCameraOn(uint64_t now) {
    if (g_free.on) return {};
    const Ped you = host::me();
    if (cameraTurn() == Turn::neither) return {Outcome::notHere, 0, "Freecam: not on this version of the game"};
    if (!you.valid() || dead(you)) return {Outcome::refused, 0, "Freecam: only while you play"};
    host::stopFlying();
    wideViewOff();
    FreeCamera f;
    const Vector3 turn = gameTurn();
    f.on = true, f.who = you, f.held = host::mover();
    f.eye = {gameEye(), std::clamp(turn.x, -89.f * kDegree, 89.f * kDegree), turn.z, std::clamp(gameLens(), 20.f, 100.f)};
    if (!usable(f.eye.at) || !usable(turn) || !std::isfinite(f.eye.lens)) return {Outcome::unreadable, 0, "Freecam: only while you play"};
    g_free = f;
    freeze(f.held, true);
    if (!openCamera(now)) flyYourself();
    return {Outcome::waiting, 0, {}};
}
void freeCameraOff(const char* why) {
    if (!g_free.on) return;
    const FreeCamera f = g_free;
    g_free = {};
    if (g_ghost.on) g_ghost.on = false, host::setOwnRows(g_ghost.before);
    int handle = f.handle;
    if (f.byYou) {
        if (exists(f.held)) host::placeAt(f.held, f.home), solid(f.held, true);
    } else {
        scriptCameras(false);
        endCamera(handle);
        focusBack();
    }
    const host::OwnRows own = host::ownRows();
    if (exists(f.held) && !(own.still && f.held == host::me())) freeze(f.held, false);
    if (exists(f.who) && !(own.unseen && f.who == host::me())) show(f.who, true);  // a body you left is seen again in any case
    host::logLine(std::string("VINCO: freecam: off - ") + (why ? why : "another part of the menu"));
    if (why) host::notify(std::string("Freecam: ") + why);
}
bool freeCameraRuns() { return g_free.on; }
bool freeCameraByYou() { return g_free.on && g_free.byYou; }
int freeCameraHandle() { return g_free.handle; }

Answer ghostOn(uint64_t now) {
    if (g_ghost.on) return {};
    const bool camera = g_free.on;
    const host::OwnRows before = host::ownRows();
    if (!camera) {
        const Answer a = freeCameraOn(now);
        if (!a.ok()) return a;  // nothing was switched yet
    }
    g_ghost.on = true, g_ghost.cameraBefore = camera, g_ghost.before = before;
    host::setOwnRows({true, true, true, true});
    host::logLine("VINCO: ghost: on");
    return {Outcome::done, 0, "Ghost: you stand still, unseen and left alone. Look around with the free camera."};
}
void ghostOff() {
    if (!g_ghost.on) return;
    g_ghost.on = false;
    host::setOwnRows(g_ghost.before);
    host::logLine("VINCO: ghost: off, freeze, invisible and both ignore rows as before");
    if (g_ghost.cameraBefore) g_free.nextHold = 0;  // the camera was on before and stays: you are held again at once
    else freeCameraOff("off");
}
bool ghostRuns() { return g_ghost.on; }
host::OwnRows rowsWithoutGhost() { return g_ghost.on ? g_ghost.before : host::ownRows(); }
Held held() { return g_free.on ? Held{g_free.held, g_free.byYou, g_free.home} : Held{}; }

// ---- Wide view with a script camera -----------------------------------------------------------------------------------
namespace {
struct WideView {
    int handle = -1, type = 0;
    int told = 0;                                      // the step the log knows
    bool seen = false;                                 // this camera passed a look
    int none = 0;                                      // tries in a row that brought no picture
    uint64_t madeAt = 0, nextTry = 0, nextLook = 0, wait = 500;
} g_wide;

// Every other camera of ours ends this one before it goes on. So while there is a handle, the picture is this one's to give back.
void dropWide(const char* why) {
    if (g_wide.handle < 0) return;
    if (why) say("VINCO: wide view: camera %d given back - %s", g_wide.handle, why);
    scriptCameras(false);
    endCamera(g_wide.handle);
}
int percentOf(float share) { return static_cast<int>(std::lround(share * 100.f)); }
// False: the game gives no camera, the row goes off.
bool tickWide(int step, uint64_t now) {  // step: 0 to 4
    WideView& w = g_wide;
    if (step != w.told) say("VINCO: wide view: %d %% asked for, %d %% before", percentOf(kWideShares[step]), percentOf(kWideShares[w.told])), w.told = step;
    if (step == 0 || g_free.on || host::cameraTaken() || !host::playing()) {
        dropWide(step == 0 ? "its row is off" : g_free.on || host::cameraTaken() ? "another camera is on" : "you do not play now");
        if (step == 0) w = WideView{};
        return true;
    }
    const Vector3 turn = gameTurn();
    const Eye eye{gameEye(), turn.x, turn.z, widerLens(gameLens(), kWideShares[step])};
    if (!usable(eye.at) || !usable(turn)) return true;
    if (w.handle < 0) {
        if (now < w.nextTry) return true;
        for (int i = 0; i < kTypes && w.handle < 0; ++i) w.type = (g_goodType + w.none + i) % kTypes, w.handle = newCamera(w.type, eye);
        w.seen = false;
        w.madeAt = now, w.nextLook = now + kTrial;
        if (w.handle < 0) {
            w.nextTry = now + 500;
            return ++w.none < 3;
        }
    }
    if (now >= w.nextLook) {
        w.nextLook = now + 250;
        const Seen seen = inPicture(w.handle, eye);
        if (seen != Seen::no) {
            if (!w.seen) say("VINCO: wide view: camera %d of type %d %s, lens %.1f instead of %.1f", w.handle, w.type, seen == Seen::yes ? "is seen" : "is on", eye.lens, gameLens());
            w.seen = true;
            if (w.none == 0 && now - w.madeAt > 10000) w.wait = 500;
            w.none = 0;
        } else {  // never seen: three tries. Taken away later: made again, each time a little later
            host::logLine(w.seen ? "VINCO: wide view: the game took the camera away - made again" : "VINCO: wide view: the camera is not shown - made again");
            dropWide(nullptr);
            w.nextTry = now + w.wait, w.wait = std::min<uint64_t>(w.wait * 2, 5000);
            w.none = w.seen ? 0 : w.none + 1;
            return w.none < 3;
        }
    }
    cameraAt(w.handle, eye.at), cameraTurned(w.handle, Vector3{turn.x, turn.y, turn.z, 0.f}), cameraLens(w.handle, eye.lens);
    return true;
}
}  // namespace
void wideViewOff() { dropWide("another camera goes on, or the row off"); }
int wideViewHandle() { return g_wide.handle; }

CameraRows tickCameras(const CameraRows& rows, uint64_t now, float seconds) {
    if (g_free.on) tickFreeCamera(now, seconds);
    CameraRows out{g_free.on, g_ghost.on, std::clamp(rows.wide, 0, 4)};
    if (!tickWide(out.wide, now)) {
        out.wide = 0;
        dropWide(nullptr), g_wide = WideView{};
        host::notify("Wide field of view: the game gave no camera - switched off");
    }
    return out;
}

// ---- The lens of the game's own camera --------------------------------------------------------------------------------
namespace {
constexpr uint32_t kLensStore = 0x53AFAC5, kLensOfPicture = 0x53D3CD0;  // stores the lens into a camera record; returns that of the picture
constexpr uint32_t kLensInRecord = 0x50;
constexpr image::Code kStore = image::code("C5 FA 11 41 50");
image::Patch g_lens;
std::atomic<float>* g_share = nullptr;
uint8_t* g_page = nullptr;  // where the game's jump leads
uint64_t g_behind = 0;      // where the game goes on
bool g_pageOurs = false;    // the page leads on to our code
int g_lensTold = 0;         // the step the log knows

// The first bytes of the page, all 16 in one step: a camera thread may be on it.
bool setPage(uint8_t* page, const uint8_t* bytes, std::size_t count) {
    for (int tries = 0; tries < 20; ++tries) {
        image::Code now, next;
        if (!image::copyOut(reinterpret_cast<uint64_t>(page), now.byte, 16)) return false;
        now.size = 16, next = now;
        std::memcpy(next.byte, bytes, count);
        const image::PatchResult r = image::patchAt(reinterpret_cast<uint64_t>(page), now, next);
        if (r == image::PatchResult::done || r == image::PatchResult::already) return true;
        if (r != image::PatchResult::changed) return false;
    }
    return false;
}
bool leadPage(uint8_t* page, void (*stub)()) {  // to our code: a jump with a full address
    uint8_t jump[14] = {0xFF, 0x25};
    const uint64_t target = reinterpret_cast<uint64_t>(stub);
    std::memcpy(jump + 6, &target, 8);
    return g_pageOurs = setPage(page, jump, sizeof jump);
}
// The page does the game's own store and goes back. Then no way leads into this DLL, even if the jump to the page is still there or
// somebody who changed the same code after us calls it.
void leavePage() {
    uint8_t own[10] = {};
    const int64_t way = static_cast<int64_t>(g_behind) - reinterpret_cast<int64_t>(g_page + sizeof own);
    const int32_t near32 = static_cast<int32_t>(way);
    if (way != near32) return;
    std::memcpy(own, kStore.byte, kStore.size);
    own[kStore.size] = 0xE9;
    std::memcpy(own + kStore.size + 1, &near32, 4);
    if (setPage(g_page, own, sizeof own)) g_pageOurs = false;
}

std::string placeJump(const LensGear& g) {  // "" done, else why not
    if (!image::known()) return "only for game build " + vhcompat::supportedList();
    const uint64_t store = image::atNow(kLensStore), getter = image::atNow(kLensOfPicture);
    if (!store) return "the camera code differs (another mod or layer changed it)";
    int32_t distance = 0;
    if (!getter || !image::read(getter + 4, distance)) return "the final-view getter differs";
    if (!g.page || !g.stub || !g.back || !g.share || !g.record) return "no memory near the game image";
    const uint64_t behind = store + kStore.size;
    const int64_t way = reinterpret_cast<int64_t>(g.page) - static_cast<int64_t>(behind);
    if (way != static_cast<int32_t>(way)) return "the stub is too far from the game code";
    image::Code jump = kStore;  // a short jump to the page
    const int32_t near32 = static_cast<int32_t>(way);
    jump.byte[0] = 0xE9;
    std::memcpy(jump.byte + 1, &near32, 4);
    g.share->store(1.f, std::memory_order_relaxed);
    *g.back = behind;
    *g.record = static_cast<uintptr_t>(getter + 8 + static_cast<int64_t>(distance) - kLensInRecord);
    g_share = g.share, g_page = g.page, g_behind = behind;
    if (!leadPage(g.page, g.stub)) return "no memory near the game image";
    switch (g_lens.put(static_cast<uint32_t>(store - image::base()), 0, kStore, jump)) {
    case image::PatchResult::done: return {};
    case image::PatchResult::crosses: return "the store crosses a 16-byte line";
    case image::PatchResult::locked: return "the code page is protected";
    case image::PatchResult::already:  // compared a moment ago, so somebody was quicker; what is not ours is not steered
    case image::PatchResult::changed: return "the camera code changed while it was being patched";
    case image::PatchResult::notHere:
    case image::PatchResult::differs: break;
    }
    return "the camera code differs (another mod or layer changed it)";
}
struct AtTheEnd {
    ~AtTheEnd() { lensStop(); }
} g_atTheEnd;  // behind g_lens: goes first
}  // namespace

Answer lensChoose(int step, const LensGear& gear) {
    if (step <= 0 || (g_lens.ours() && g_pageOurs)) return {Outcome::done, step, {}};
    // Ours, but the page passes everything on: a stop did not get the jump out. That comes first now.
    const std::string why = g_lens.takeBack() ? placeJump(gear) : "the code page is protected";
    host::logLine("VINCO: field of view: " + (why.empty() ? std::string("the camera's lens goes through the menu now") : why));
    if (!why.empty()) return {Outcome::notHere, 0, "Field of view: " + why};
    return {Outcome::done, step, {}};
}
void lensTick(int step, const LensGear& gear) {
    if (!gear.share) return;
    const float share = gear.share->load(std::memory_order_relaxed);
    step = g_lens.ours() ? std::clamp(step, 0, 5) : 0;
    if (step != g_lensTold) say("VINCO: field of view: %d %% asked for, %d %% before", percentOf(kLensShares[step]), percentOf(kLensShares[g_lensTold])), g_lensTold = step;
    const float goal = kLensShares[step];
    if (share == goal) return;
    constexpr float kStep = 0.02f;
    gear.share->store(std::fabs(goal - share) <= kStep ? goal : share + (goal > share ? kStep : -kStep), std::memory_order_relaxed);
}
void lensStop() {
    if (!g_lens.ours()) return;
    if (g_share) g_share->store(1.f, std::memory_order_relaxed);
    if (!g_lens.takeBack()) leavePage();  // no line in the log: this also runs while the DLL goes
    Sleep(30);  // the camera's thread may be in our code at this moment; the DLL with it goes next. The page near the game stays
}

void startAnew() {
    lensStop();
    g_turn = TurnCheck{}, g_nextTurnLook = 0, g_nextImpact = 0, g_impactTold = g_impactOff = g_lightningOff = false;
    g_free = FreeCamera{}, g_goodType = 0, g_ghost = Ghost{}, g_wide = WideView{}, g_share = nullptr, g_lensTold = 0;
}

}  // namespace vinco::viewing
