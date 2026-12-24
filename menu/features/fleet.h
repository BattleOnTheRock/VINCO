// Versions of the game's vehicles: which police, military and taxi versions and which standout vehicles there are, one of them in front of
// you, the look of a patrol car for your own car, the siren, trackers and locks. The lists come out of the running game
// (menu/game/carparts.h), none ships. The first half are rules that need no game (tests/fleettest.cpp). Script thread only.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "carcare.h"

namespace vinco::fleet {
using carcare::Parts;
using carcare::PlaceFn;

// ---- What a version is ------------------------------------------------------------------------------------------------
enum class Kind : uint8_t { police, military, taxi, other };  // police: everything with a siren
bool isTracker(uint32_t part, PlaceFn place = carcare::placeOf);
Kind kindOf(const std::vector<uint32_t>& presetParts, PlaceFn place = carcare::placeOf);  // never taxi: that is no preset
struct Version {
    uint64_t model = 0;
    Kind kind = Kind::other;
    std::string name;               // "Police Brigade"
    std::vector<uint32_t> choices;  // its presets; for a taxi the signs
};
struct Standout {
    uint32_t preset = 0;
    uint64_t model = 0;
    std::string name;
};
struct BodyCheck {
    Parts lost;      // to be put on again
    int places = 0;  // how many places of the body and the wheels they leave empty
};
constexpr int kNoBody = 4;  // so many empty places: this version has no body
BodyCheck bodyCheck(const Parts& before, const Parts& now, PlaceFn place = carcare::placeOf);

// ---- The lists --------------------------------------------------------------------------------------------------------
using ModelName = std::string (*)(uint64_t model);  // "'64 Coquette (coquette)"; without a bracket the name is not known
const std::vector<Version>& versions();    // police first, then military, then taxis, each by name. Empty until the game's lists are read
const std::vector<Standout>& standouts();  // those the game has a name for, by name, then all other versions by model
unsigned changes();                        // goes up when both were made anew
void tick(uint64_t now, ModelName modelName);

// ---- One in front of you ----------------------------------------------------------------------------------------------
void spawn(const Version& version, uint64_t now);  // again: the next preset of that version
void spawn(const Standout& standout, uint64_t now);
void taxiSign(const Vehicle& v, uint32_t sign);  // for the test scenes
bool signOn();                                   // that sign is on its car

// ---- The look of a patrol car on a normal one ---------------------------------------------------------------------------
void policeLook(uint64_t now);       // your car keeps its kit, so it stays a normal car
void policeCarToKeep(uint64_t now);  // a normal car with the parts of the police car you sit in takes its place
bool busy();                         // one job at a time
std::vector<Vehicle> helpers();      // the hidden cars of such a job. Calls no natives: for a reload in the middle of it (left_behind.h)

// ---- Siren, trackers, locks -------------------------------------------------------------------------------------------
void toggleSiren(uint64_t now);
int trackers(const Vehicle& v);  // -1: its parts cannot be read
void clean(const Vehicle& v);    // not stolen, yours, without a tracker
void prepareForWorkshop(uint64_t now);
void unlock(const Vehicle& v);
// For a vehicle the menu has just made: it is opened at once and, by tickOpen in every tick, several times more in its first seconds, because the
// game may lock it again. Any number may ask; of very many the latest are kept open. Asking again begins the time anew, a vehicle that is gone
// is forgotten.
void keepOpen(const Vehicle& v, uint64_t now);
void tickOpen(uint64_t now);

void startAnew();  // for tests

}  // namespace vinco::fleet
