// The game's own words for a text hash, in the player's language: names of goods, parts, weapons.
// Script thread only: the game's function runs under the game's lock and moves files in its search order.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace vinco::texts {

// The words, or "" when there are none (yet): the game may not have the text, its file may not be loaded, names may be off after a
// fault, or this tick has asked enough already. In the last case the hash is noted and the words are there a tick or two later, however
// many texts wait in the background.
std::string words(uint32_t textHash);
bool waiting(uint32_t textHash);  // it is noted: ask again

void want(const std::vector<uint32_t>& textHashes);  // look these up in the background, a few each tick
// Once a tick: what pages wait for, then the background, and every 10 s whether the game's language changed. The menu calls it already
// (tickPorts in menu/forward/K1.ports.inc): who uses the words above calls nothing.
void tick(uint64_t now);
unsigned changes();  // goes up when the language changed: lists that keep words build themselves anew

bool available();  // this build has the function and it has not faulted
void startAnew();  // for tests

}  // namespace vinco::texts
