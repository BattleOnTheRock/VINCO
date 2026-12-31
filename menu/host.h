// What the menu gives to the parts that are compiled alone (menu/game, menu/features). The menu's side is host_side.inc, pulled in at
// the end of menu.cpp; a test writes its own versions of the functions it needs.
//
// Script thread only unless a line says otherwise. Rows and pages are not here: they are built in .inc files inside menu.cpp.
//
// Names our older code still calls stand in menu/forward/<package>.inc. Those are pulled in inside the menu's unnamed namespace, where no
// header may be opened; such a file therefore closes the namespace, includes what it needs and opens it again:
//     }  // namespace
//     #include "../features/viewing.h"
//     namespace {
// (in a named one inside it likewise). In a function of the menu these are reached with their full name: vinco::viewing::ray(...).
#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include "../sdk/vinco/values.h"
#include "features/small.h"  // Answer, money, angles, cutting a text

namespace host {

// ---- Telling the player and the log -----------------------------------------------------------------------------------
void notify(const std::string& text);         // on the screen (translated) and in the log; "" says nothing
void logLine(const std::string& text);        // log only; any thread
void logForNotify(const std::string& text);   // the log line a notification would leave, without showing it
void tell(const vinco::Answer& answer);       // its text as a notification, if it has one

// ---- You and yours ----------------------------------------------------------------------------------------------------
Ped me();
Vehicle myVehicle();      // the one you use, at the wheel or not; also while you get in
Entity mover();           // what has to be moved to move you: your vehicle or you
Ped otherCharacter();     // the other story person
bool ofStory(const Ped& who);  // somebody of the story, of a mission or in a scene of the game; never somebody a mod made or adopted
int bodyWho();            // 0 Jason, 1 Lucia, -1 another body
void placeAt(Entity thing, Vector3 at);   // sets a place, no test for collision
void teleport(Entity thing, Vector3 at);  // the same, and "back to where you were" knows the old place
struct OwnRows {          // the rows "Hold your position", "Invisible", "Police ignore you", "Everyone ignores you"
    bool still = false, unseen = false, police = false, everyone = false;
};
OwnRows ownRows();
void setOwnRows(const OwnRows& rows);     // also does at once what a row does when it goes on or off
bool flying();                            // the flying mode is on
void stopFlying();                        // off, and you are solid again

// ---- What is going on -------------------------------------------------------------------------------------------------
// The world is there and you act in it: no load, no switch of characters, no film. It says no in a studio as well, while the studio's own
// camera takes the picture: the widgets rest there. What a studio does (fitting a part) asks away() instead.
bool playing();
// Why you do not act in the world. no: you do, also in front of the camera of one of our studios (vehicle, weapon, character, wardrobe,
// inspector). scene: the game's own camera is away and it is not for us, or the picture is or goes dark.
enum class Away { no, loading, scene };
Away away();
struct Moment {           // what away() looks at; the rule itself needs no game (tests/gunsmithtest.cpp)
    bool loads = false;   // no body, a loading screen, a switch of characters
    bool dark = false;    // faded out, or on the way there
    bool plays = false;   // playing()
    bool studio = false;  // the camera of one of our studios takes the picture
    bool began = false;   // you have played since the last load
};
constexpr Away awayIn(const Moment& m) {
    if (m.loads) return Away::loading;
    if (!m.dark && (m.plays || m.studio)) return Away::no;
    return m.began ? Away::scene : Away::loading;
}
bool onlyFilmed();        // not playing(), but only because the idle or the cinema camera films you: the world goes on and you are in it
int mission();             // a mission or an activity runs: 1 yes, 0 no, -1 not known
bool worldStands();       // the game's own pause (its menu, its map): the keys are that screen's
bool menuOpen();
bool labsOn();
bool gameInFront();       // the game's window has the keyboard
bool gameIsSaving();
bool mapLine(const Vector3& to, std::vector<Vector3>* out);  // the line the map draws to that waypoint, from about where you are; false: not readable, or over 256 points
bool cameraTaken();       // a camera of a studio, of the reversing camera or of a test is on
bool weatherHeld();       // the menu has set a weather or holds one: it is not to be touched

// ---- Keys: only while the game's window is in front -------------------------------------------------------------------
bool keyDown(int vk);     // is down; "up" while the menu keeps the keys to itself
bool keyHeld(int vk);     // is down, also when we keep it from the game; VK_GAMEPAD_* too, the sticks as directions

// ---- Places and people ------------------------------------------------------------------------------------------------
Vector3 vec(float x, float y, float z);
float distanceBetween(const Vector3& a, const Vector3& b);
bool groundZ(Vector3 at, float* z);       // the topmost ground there
bool alivePed(const Ped& ped);            // there, a person or animal, and not dead
// People round you, nearest first, without you and the other story person. `most`: how many of the nearest are asked for whom they see.
std::vector<Ped> peopleNearby(float radius, std::size_t max, std::size_t most = 3, std::vector<float>* metres = nullptr);
void nearbyListOf(const Ped& ped, std::vector<Entity>& out, bool peds = true);  // added to out; false: vehicles
std::string personName(const Ped& ped);       // for the log
std::string shownPersonName(const Ped& ped);  // for the player: "Stranger" where the catalogue has no name
bool deletePerson(Ped ped);
uint32_t spawnPersonSoon(uint64_t model, const Vector3& at, float heading);  // a ticket, 0: refused
int spawnPersonState(uint32_t ticket, Entity* out);                          // 1 under way, 2 there, 3 failed
void rememberSpawn(const Entity& thing, const std::string& what, uint64_t key = 0);  // into the list "spawned by the menu"; "vehicle", "person", "object"
void moreRegisterVehicle();                   // makes your vehicle yours
bool modOwns(const Entity& thing);            // a Lua mod brought it

// ---- Files beside the menu, any thread --------------------------------------------------------------------------------
std::filesystem::path menuFile(const wchar_t* name);  // empty when the folder is not known
bool writeFileAtomic(const std::filesystem::path& path, const std::string& text);  // without waiting for the disk; the old file stays whole if it fails
std::string utf8Path(const std::filesystem::path& path);

// ---- The game ---------------------------------------------------------------------------------------------------------
bool nativeExists(uint64_t id);  // any thread

}  // namespace host
