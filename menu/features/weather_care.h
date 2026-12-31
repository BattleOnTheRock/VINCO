// The weather: setting and keeping one, the rain, and the care that mends three faults of the game - the season that stays where a save
// began, weather a mission left behind, weather "for N seconds" that stays. The decisions are in weather_rules, the names in weather_names.
// Script thread only.
#pragma once
#include <cstdint>
#include <string>
#include "small.h"
#include "weather_names.h"
#include "weather_rules.h"

namespace vinco::weather {

// ---- Setting a weather ------------------------------------------------------------------------------------------------
bool set(uint32_t hash, uint64_t now);   // at once, and it stays
void keep(uint32_t hash, uint64_t now);  // each tick while it is to be kept: set again when the game holds something else
bool once(uint32_t hash, uint64_t now);  // at once, and from there the game goes on as it likes
void letGoOn();                          // one that was kept is kept no longer: it is there still, and the game goes on from it
void back(uint64_t now);                 // everything as the game has it: weather, rain, wind
bool owned();                            // set here and not given back
// A weather that belongs to something else and goes with it (the dense sky of the snow). The player comes first: a weather that is held already, one that is set
// meanwhile, and "let the game choose" while it is here all take its place, until lendBack(). Each tick; false: the player's own has it.
bool lend(uint32_t hash, uint64_t now, bool playerHolds);
void lendBack();                         // the weather that was there before goes on from here. Only when ours is still there; again does no harm
bool lent();
uint32_t held();                         // what the game made of the last one (it maps some kinds to others); 0 none, or not named yet

constexpr int kRainKinds = 6;
extern const char* const kRainNames[kRainKinds];
void rain(int kind, uint64_t now);                // 0 by the weather, 1 none ... 5 heavy
void tickRain(int nightVisionLook, uint64_t now);  // each tick; the number of the night vision's look, -1 unknown

// ---- The care ---------------------------------------------------------------------------------------------------------
// The menu keeps the switches. Both give back what is true: a switch goes off when the care is not possible, with one notification.
Rows changed(Rows rows, uint64_t now);  // the row "Fix game weather" was pressed
Rows tick(Rows rows, uint64_t now);     // each tick
std::string status(const Rows& rows, uint64_t now);
// Its first part alone, for where the rest has no room: the season and the story's, or why they are not known. Asks the game for far less
// than status(), which looks at the mission, the layer and the counts for words nobody reads there.
std::string seasonText(uint64_t now);
constexpr const char* kStatusDot = "  \xC2\xB7  ";  // between its parts; the first one is the season
bool ready();                           // the game's weather is where we know it; reads only

int missionNow();    // a mission or an activity runs: 1 yes, 0 no, -1 not known
int activityNow();   // an activity and no mission
int seasonNow();     // its rank 0..7, early winter to late autumn, -1 not known
int stuckNow();      // a weather is forced, overridden or frozen: 1 yes, 0 no, -1 not known

void stop();         // the three bytes of code as they were. Calls no native; again does no harm. At the latest when the DLL goes
void startAnew();    // for tests

}  // namespace vinco::weather
