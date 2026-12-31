// A picture with points of ours that the game makes itself, the way it makes its own pictures of a single colour (0x145BFE430, called at 0x145BFE700).
// Read in the program of build 1794606036; hook/own_pixels.cpp uses the same functions for a picture that is written again and again. This one is made
// once and never changed: in question 508 a changed point of a finished picture did not reach the graphics card.
// Script thread only. Each call into the game stands under a guard; after a fault no picture is made or given back any more in this run.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace vinco::ownpicture {

constexpr int kMostSide = 2048;           // points on each side; 16 MB then
constexpr uint64_t kRestMs = 1000;        // a picture is given back when nobody has been pointed to it for so long
constexpr uint32_t kRestTicks = 60;       // and for so many ticks, one for each picture on the screen: a game that stands still counts none
constexpr std::size_t kMostWaiting = 4;   // so many wait at most; then no new one is made until one has gone

std::string whyNot();                     // "" when the game's functions are the known ones; calls nothing
// `points`: side * side of them, red in the lowest byte, the first row first. The game copies them before it comes back. 0: not made, lastError() says why.
uint64_t make(const uint32_t* points, int side);
void giveBack(uint64_t picture, uint64_t now);  // from now on nobody is pointed to it. It waits, tick() lets it go. 0 does nothing
void tick(uint64_t now);                  // each tick of the menu, also when there is no snow
std::size_t waiting();
bool roomForAnother();                    // false: too many wait, or something went wrong before
double lastMs();                          // how long the game took for the last one
const std::string& lastError();
void startAnew();                         // for tests: forgets everything, gives nothing back

}  // namespace vinco::ownpicture
