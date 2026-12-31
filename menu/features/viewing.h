// Seeing: the ray that says what lies ahead, the free camera, the ghost, the two wider views, and what a shot does where it lands.
// Script thread only. The menu's rows stay where they are: they call these functions, and tickCameras tells them what is really on.
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include "../../sdk/vinco/values.h"
#include "../film_core.h"
#include "../host.h"
#include "small.h"

namespace vinco::viewing {

// ---- The ray ----------------------------------------------------------------------------------------------------------
constexpr int kEverything = -1, kWorld = 1, kVehicles = 2, kThings = 16, kGlass = 64;  // kinds that stop a ray, may be added up
struct Hit {
    bool any = false;
    Vector3 at{}, normal{};  // where, and which way the surface looks
    Entity thing{};          // none: a house or the ground
    float distance = 0.f;    // from the start of the ray
};
Hit ray(Vector3 from, Vector3 to, Entity ignore, int what = kEverything, int options = 7);
Hit ahead(float metres = 1000.f);  // from the game's camera the way it looks, past you and your vehicle

// ---- Which way the camera looks ---------------------------------------------------------------------------------------
// The game gives a camera's rotation in radians. That is checked once a session: the camera behind you must look at you. Until it is
// decided radians are taken for true; only a proven misfit switches the features of this file off. In a vehicle nothing is proven against
// them: its camera may stand on the bonnet and look away from you.
enum class Turn { unknown, radians, neither };
class TurnCheck {  // pure
public:
    Turn state() const { return state_; }
    void look(Vector3 camera, Vector3 rotation, Vector3 you, bool inVehicle = false);  // one look; too near or too far away says nothing
private:
    Turn state_ = Turn::unknown;
    int fits_ = 0, misses_ = 0, against_ = 0;  // against_: the misses that prove something
};
Turn cameraTurn();
void checkCameraTurn(uint64_t now);  // call it each tick until it is decided; looks ten times a second

// ---- What a shot does -------------------------------------------------------------------------------------------------
enum class Impact { off, explosion, fire, goThere, remove, push };
void tickImpact(Impact what, uint64_t now);  // each tick
Answer lightning();                          // on the place ahead, else 30 m in front of you

// ---- Free camera, ghost, wide view with a script camera ---------------------------------------------------------------
struct Eye {
    Vector3 at{};
    float pitch = 0.f, yaw = 0.f;  // radians
    float lens = 50.f;             // degrees
};
struct Steer {  // what the keys, the pad and the mouse ask for in one tick
    float ahead = 0.f, right = 0.f, up = 0.f;  // -1 to 1
    float lens = 0.f;                          // 1: wider, -1: closer
    bool fast = false, slow = false;
    float pitch = 0.f, yaw = 0.f;              // turned by this much, radians
};
Eye steered(Eye eye, const Steer& steer, float seconds);  // pure
float widerLens(float degrees, float share);              // pure: the picture `share` times as wide

Answer freeCameraOn(uint64_t now);
void freeCameraOff(const char* why);  // null: without a word. A ghost ends with it
bool freeCameraRuns();
bool freeCameraByYou();               // no script camera: you fly yourself
int freeCameraHandle();               // -1: none

// The same camera, lent to a mod (vh.hold_camera, 2026-12-27). It starts where the mod says, stays within `reach` of `middle`, and is given
// back by itself when the mod does not ask again in time. Without a camera of the game's it does not run: nobody flies themselves for a mod.
struct Lend {
    std::string whose;             // one at a time
    Eye from;                      // counts only when it starts
    Vector3 middle{};
    float reach = 30.f;            // metres
    float speed = 3.f;             // metres a second, 10 at most; Shift four times that, Alt a quarter
    bool move = true, turn = true; // the keys and the left stick move it; mouse and right stick turn it
    bool jump = false;             // `from` counts now as well: it leaps there
};
struct Lent {
    Eye eye;
    float turnedPitch = 0.f, turnedYaw = 0.f;  // what mouse and right stick asked for since the last call, also while `turn` is off
    bool shown = false;                        // it was seen that the picture comes from it
};
Answer lendCamera(const Lend& lend, uint64_t now, uint32_t ms, Lent* out);  // starts it, or goes on with it
void lentCameraBack(const std::string& whose);                              // "" for whoever has it
bool cameraLent();
Eye keptNear(Eye eye, Vector3 middle, float reach);                         // pure

// The same camera goes along a ride by itself (vh.play_camera, 2026-12-27): the way is worked out here in every tick and by the real time, so a
// mod that is called late makes no leap. At the last point it stands until it is given back, asked for no more, or steered by its mod again
// (lendCamera goes on from where it is). It ends with a mission, a load, another character, and when you die.
struct Play {
    std::string whose;
    film::Ride ride;      // nothing further than kRideReach from you
    int from = 0;         // it starts at this point, counted from 0
    int wait = 0;         // ms it stands there first
    float bars = 0.f;     // black bars for a picture of so many to 1; 0: none
    film::Shows shows = film::Shows::asItIs;  // what is on the screen meanwhile
};
struct Playing {
    Eye eye;
    int at = 0, total = 0;               // ms along the ride
    bool shown = false, done = false;    // its time runs only while the picture comes from it
};
constexpr float kRideReach = 200.f;                   // as lh::Game::kRideReach
Answer playCamera(const Play& play, uint64_t now, uint32_t ms, Playing* out);              // starts it, also in the middle of another of the same mod
Answer playOn(const std::string& whose, uint64_t now, uint32_t ms, Playing* out);          // goes on; refused with the reason why it ended
film::Shows rideShows();              // asItIs without a ride. These four on any thread
bool quietRide();                     // nothing of ours is on the screen
float rideBars();
bool worldPaced();                    // it sets the pace of the world: whoever else does lets go

Answer ghostOn(uint64_t now);
void ghostOff();
bool ghostRuns();
host::OwnRows rowsWithoutGhost();     // the four rows as the player set them
struct Held {
    Entity thing;         // held by the free camera; none: it is off
    bool flown = false;   // you fly yourself: it touches nothing and belongs back to `home`
    Vector3 home;
};
Held held();  // calls no natives: for a reload in the middle of it (left_behind.h)

constexpr float kWideShares[] = {1.f, 1.10f, 1.25f, 1.40f, 1.60f};  // of the row "Wide field of view"
void wideViewOff();  // gives the camera back; the row may stay on, the view then comes back by itself when no other camera is on
int wideViewHandle();

struct CameraRows {
    bool freeCamera = false, ghost = false;
    int wide = 0;
};
// Each tick. Gets what the rows show and says what is true: a camera that ended by itself puts its row off.
CameraRows tickCameras(const CameraRows& rows, uint64_t now, float seconds);

void endCamera(int& handle);  // a script camera goes, its handle becomes -1; for every camera of ours

// ---- The lens of the game's own camera --------------------------------------------------------------------------------
constexpr float kLensShares[] = {1.f, 1.1f, 1.2f, 1.3f, 1.4f, 1.6f};  // of the row "Field of view (game camera)"
struct LensGear {               // what the menu keeps for the small piece of code in fov_stub.asm
    void (*stub)() = nullptr;   // that code
    uint64_t* back = nullptr;   // where it goes on afterwards
    uint8_t* page = nullptr;    // 16 bytes that may run, at a multiple of 16 within 2 GB of the game; null: there are none
    std::atomic<float>* share = nullptr;  // read on the camera's thread; 1 lets every value pass
    uintptr_t* record = nullptr;          // the only camera record that is changed
};
Answer lensChoose(int step, const LensGear& gear);  // step 0: the game's own. Not possible: refused, with the reason
void lensTick(int step, const LensGear& gear);      // the share follows in small steps
void lensStop();                                    // the game's own code again; at the latest when the DLL goes

void startAnew();  // for tests

}  // namespace vinco::viewing
