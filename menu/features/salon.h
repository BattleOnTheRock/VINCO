// Hair, beards, make-up and tattoos on your body, for the pages "Hair" and "Tattoos" of the wardrobe. One good goes on the way a piece of
// clothing does (dresser.game.h); what was on before is noted first and can be put back, one step at a time or all of it.
//
// NOT SEEN IN THE GAME YET. allow(true) is called by the release test alone (the word "hair"), so nobody finds a page that may leave you
// without hair. Nothing here writes into the save itself. Whether the game keeps such a part when it saves has not been measured either.
// What is on goes off again when the pages are closed (allow(false)); after a load the game dresses you itself, and with KEEP it is put on
// once more. While the dresser works this waits. Script thread only.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "dresser.h"
#include "salon.rules.h"
#include "small.h"

namespace vinco::salon {

void allow(bool on);  // false: what is on from here goes off with the next ticks
bool allowed();
bool busy();     // something goes on or off right now
bool changed();  // something from here is on you

std::optional<std::vector<Piece>> now();  // hair, make-up and tattoos you have; nothing: cannot be read
bool ownKnown();                          // the game knows the parts you have now, so they can be put on again

// The answer comes at once, how it ended a moment later as a notification (quiet: only in the log).
Answer wear(uint32_t goods, const std::string& name, bool quiet = false);
Answer takeOff(uint32_t goods, const std::string& name, bool quiet = false);
Answer undo(bool quiet = false);     // the step before the last change
Answer ownAgain(bool quiet = false);  // what you had before the first change
Answer wearAll(const std::vector<Piece>& parts, const std::string& name, bool quiet = false);  // of a saved set: these and no others
const std::vector<Piece>& own();     // that look; empty: nothing was changed
// The look from before a start of the game (look_before.h): with the next ticks it is put back, whether the pages are open or not.
void giveBack(uint64_t model, const std::vector<Piece>& parts);
int steps();                         // how many undo() can go back
const std::string& last();           // how the last one ended

void tick(bool keepAfterLoads);

// ---- For tests --------------------------------------------------------------------------------------------------------
using Clock = uint64_t (*)();
void startAnew(Clock clock = nullptr);  // the routines of the game are the dresser's
constexpr uint32_t kSettleMs = 1200, kReadAgainMs = 500, kWaitMs = 60000, kAgainMs = 7000;
constexpr int kReadTimes = 5;
constexpr std::size_t kMostSteps = 20;

}  // namespace vinco::salon
