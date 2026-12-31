// Body armour. The game gives it a maximum only while a vest is worn, so without one a vest goes on first: on the body alone, which the
// save does not know, and only when that gives nothing through the wardrobe of Jason or Lucia, which is a booking and stays.
// The answer comes at once, how it ended a few seconds later as a notification. Script thread only.
#pragma once
#include <cstdint>
#include "small.h"

namespace vinco::armour {

Answer fill(bool quiet);  // quiet: how it ended is only in the log, unless somebody else asks aloud meanwhile
void keepFull();          // every tick while armour shall never run out
void forget();            // that wish was switched on or off: its tries begin anew
void tick();
bool busy();              // a vest is on its way
bool full();              // the game gives you armour right now, and all of it is there

struct Reading { float value = 0.f, most = 0.f; };
Reading reading();        // what the game says of you now. Changes nothing

constexpr uint32_t kVest[] = {0x63EEBFA8u, 0xAA9DECEFu};  // for a man's and a woman's body
constexpr uint32_t kLookMs = 100, kProfileMs = 750, kBodyMs = 4000, kAddMs = 3000, kWardrobeMs = 8000, kReadBackMs = 500, kTurnMs = 10000;
constexpr uint32_t kKeepMs = 500, kTryAgainMs = 60000;
constexpr int kTries = 3;

using Clock = uint64_t (*)();
void startAnew(Clock clock = nullptr);  // for tests

}  // namespace vinco::armour
