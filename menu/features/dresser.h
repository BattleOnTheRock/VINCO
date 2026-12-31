// Clothes on your body: what a policeman, soldier or paramedic of the game wears, as a whole look or only the clothes; single pieces; saved
// sets; your own clothes back; and what anybody has on, for the studios and for mods.
//
// Nothing of it gets into the save: after a load the game dresses you itself, and tick(true) puts on again what was on. One thing at a
// time: whoever asks meanwhile gets Outcome::busy. The answer comes at once, how it ended a few seconds later as a notification (quiet:
// only in the log). "Only the clothes" works with a hidden person of the uniform's model behind you, who puts the look on, is read, and is
// deleted again whatever happens. Script thread only.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "dresser.game.h"
#include "dresser.rules.h"
#include "small.h"

namespace vinco::dresser {

struct Ours {  // a piece that was put on by itself
    uint32_t goods = 0, variant = 0;
    uint64_t model[2] = {};  // people who wear it: the game knows a piece of no shop only while their look is loaded. Usually one; 0: none
    std::string name;
};
struct On {  // the uniform you wear
    std::string name;
    uint64_t key = 0;
    int look = 0;
    bool whole = false;  // with face and body
    Job job = Job::other;
};

bool ready();     // this build of the game, and nothing has faulted
bool readable();  // ready, and what you wear can be read
bool busy();      // something goes on or comes off right now

std::optional<std::vector<Piece>> worn(const Ped& person);  // all of it; what has no cover is a part of the person

// ---- Putting on and taking off ----------------------------------------------------------------------------------------
Answer wearClothes(uint64_t model, int look, const std::string& name, bool quiet = false);  // only the clothes of a look
Answer wearLook(uint64_t model, int look, const std::string& name, bool quiet = false);     // face and body as well
// All other clothes come off. Pieces the game knows only with a uniform in memory: the look of modelWith() is asked for first, and without
// one the uniforms are gone through, for 45 s at most. What does not go on is told.
Answer wearSet(const std::vector<Piece>& pieces, const std::string& name);
Answer wearPieces(std::vector<Ours> pieces, bool quiet = false);                            // one after the other, over what you wear
Answer wearPiece(const Ours& piece, bool quiet = false);
Answer ownLook();  // what you wore before the first of all this
Answer takeOff(uint32_t goods);
Answer takeOffOurs();  // every single piece that was put on here

// ---- What is known ----------------------------------------------------------------------------------------------------
std::optional<On> uniformOn();
const std::vector<Ours>& ours();
void remember(const Ours& piece);  // into the list, without putting it on
void forget(uint32_t goods);
const std::vector<Piece>* ownClothes(uint64_t model);  // null: nothing remembered for this model. An empty list: you wore no clothes
void rememberOwn(uint64_t model, const std::vector<Piece>& pieces);
// For who keeps pieces that worn() gave in a file: a model whose look has the piece, 0: not known. What is known here stays when another
// one is noted.
uint64_t modelWith(uint32_t goods);
void noteModelWith(uint32_t goods, uint64_t model);
void noteOwn();  // remembers what you wear now, unless something from here is on. What was taken off from here still belongs to it

// ---- Uniforms of the game ---------------------------------------------------------------------------------------------
const std::vector<Uniform>& uniforms();  // empty for the first moments of a session, complete after a few seconds
unsigned version();                      // goes up when that list or the pieces below change
const Uniform* uniformOf(uint64_t model);
int looks(uint64_t model);  // how many looks a model has, 0: cannot be read now
Answer readPieces(uint64_t model, int look, const std::string& name, bool quiet = false);  // starts reading what belongs to a look; takes some seconds
const std::vector<Piece>* piecesOf(uint64_t model, int look);                 // those for your body; null: not read yet
std::string nameOf(const std::vector<Piece>& pieces, std::size_t which);      // the game's name, else what it is with a number
std::vector<uint32_t> forWardrobe(const std::vector<Piece>& pieces);          // those the game knows as clothes one can own
// "police", "tactical", "military", "fire", "ranger", "guard" or "": what somebody is taken for who wears this. The first question also
// lets the menu look at one uniform of the police, of a special unit and of the forces in the background.
std::string jobOf(const Ped& person, const std::vector<Piece>& worn);

void tick(bool keepAfterLoads);
std::vector<Ped> helpers();  // the hidden people it dresses. Calls no natives: for a reload in the middle of it (left_behind.h)

// ---- For tests --------------------------------------------------------------------------------------------------------
using Clock = uint64_t (*)();
void startAnew(game::Finder finder = nullptr, Clock clock = nullptr, bool lookForUniforms = true);
constexpr uint32_t kStepMs = 100, kPersonMs = 10000, kFirstReadMs = 700, kReadMs = 350, kReadLimitMs = 6000, kPutLimitMs = 9000, kSettleMs = 400, kWatchMs = 500,
                   kHoldMs = 3000, kAgainMs = 5000, kOneLookMs = 1500, kKnownMs = 200, kSearchMs = 45000;
constexpr int kWatchTimes = 5, kCleanLooks = 2, kLookupsPerTick = 200;  // after the build: five looks without a piece that came back, the job ends after two

}  // namespace vinco::dresser
