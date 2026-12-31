// The page "Street clothes" of the wardrobe: pieces that no shop has, read from the looks of passers-by and of people at work, for the body
// you have. Nothing is read before somebody asks (more()). Then one person after the other: the dresser puts somebody of that model out of
// sight behind you, reads the look and deletes the person, and the next one begins only when the last is gone. A piece you wear keeps the
// look it came from in memory (dresser.cpp, holdKits), nothing else does.
//
// NOT SEEN IN THE GAME YET. allow(true) is called by the release test alone (the word "streetclothes"). allow(false) stops the reading and
// takes off what is on from here. Body armour is a look and nothing more: protection is features/armour, which asks for none of this.
// Script thread only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "dresser.h"
#include "small.h"
#include "street.rules.h"

namespace vinco::street {

void allow(bool on);
bool allowed();

// The library's people, once a session: by model and name. SKIP: the wardrobe has the piece already.
void know(std::vector<Known> library, bool (*skip)(uint32_t goods), std::string (*words)(uint32_t goods));
bool knows();

void more(int people);  // so many looks are read, one after the other
void stop();            // after the one that is under way
bool reading();
std::string readingWho();        // "Golfer", "": nobody right now
int readSoFar(), people();       // for the body you have
const Found& found();            // for the body you have
unsigned version();              // goes up with each look

Answer wear(const Item& item, bool quiet = true);  // how it ended: dresser::ours() has it, or not
bool isOurs(uint32_t goods);     // on you and from here

void tick();  // after dresser::tick

// ---- For tests --------------------------------------------------------------------------------------------------------
using Clock = uint64_t (*)();
void startAnew(Clock clock = nullptr);
constexpr uint32_t kPauseMs = 400, kCloseMs = 1000, kTellMs = 5000;

}  // namespace vinco::street
