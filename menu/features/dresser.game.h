// What dresser.cpp and armour.cpp ask the game itself for: the key of a piece for a body, its files, putting it on, what somebody wears,
// a whole look, the look built anew. One step each, nothing here waits. Script thread only.
//
// The first bytes of all routines are compared once a session, before the first one is called. Each call is guarded: after a fault in the
// game's code ready() says no for the rest of the session. The look is built anew by routines of their own; without them clothes still
// go on and off, only the skin under them is not renewed.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../../sdk/vinco/values.h"
#include "dresser.rules.h"

namespace vinco::dresser::game {

struct alignas(16) Key {  // names a piece made for one kind of body, or a look of a model
    uint32_t id = 0, second = 0, third = 0, free = 0;
    friend bool operator==(const Key& l, const Key& r) { return l.id == r.id && l.second == r.second && l.third == r.third; }
};
struct Body {  // somebody in the game's memory, for this tick
    uint64_t at = 0, model = 0;  // model: its record; another one is another body
    uint32_t kind = 0;           // 0 a man's, 1 a woman's
};

bool ready();       // the routines are where we know them and nothing has faulted
bool buildReady();  // the same for building a look anew
bool resting();     // your clothes could not be read three times in a row: not asked again before wake()
void wake();        // after a load

std::optional<Body> bodyOf(const Ped& person);
// The key of a piece for a body of this kind. Nothing: the game has no such piece for it, or does not know the piece now.
std::optional<Key> keyOf(const Body& body, uint32_t goods, uint32_t variant);
std::optional<Key> keyOfLook(uint64_t model, uint32_t look);  // looks count from 0; nothing also when the model has no usable record now
std::optional<uint32_t> kindOfModel(uint64_t model);          // the kind of body a model has, nothing: cannot be read
bool knows(uint64_t model);                                   // the game has this model
int looksOf(uint64_t model);                                  // at most kMostLooks
bool here(const Key& key);   // its files are in memory
bool fetch(const Key& key);  // asks for them. false: the game did not take the request
bool wear(const Ped& person, const Key& key);  // files in memory. false: not taken
void takeOff(const Ped& person, uint32_t goods);

enum class Dressed { notYet, refused, done };
Dressed dress(const Body& body, const Key& look);  // face, body and clothes of a look
std::optional<std::vector<Piece>> worn(const Ped& person);  // everything, the parts of the person as well (cover 0)
std::optional<std::vector<Piece>> wornIn(uint64_t list, std::string* why = nullptr);  // the game's record of it; why: where the reading stopped, or what was left out
bool build(const Ped& person);  // starts it. false: not begun, the log says why

constexpr uint32_t kMostPieces = 512;
constexpr int kMostLooks = 32;

// One piece on its way: known to the game, files there, on. Asks once a second.
class Load {
public:
    enum class Step { waiting, on, noKey, noKit, refused, late };
    // models: the look of one of them makes the game know a piece that is in no shop; 0: none
    void begin(uint32_t goods, uint32_t variant, const uint64_t (&models)[2], uint64_t now);
    Step step(const Ped& person, uint64_t now);

private:
    uint32_t goods_ = 0, variant_ = 0;
    uint64_t models_[2] = {};
    bool known_ = false, taken_ = false;
    uint64_t since_ = 0, ask_ = 0;
};

// A look on its way onto a body: it goes on as soon as its files are there, and is tried after 750 ms in any case.
class Dress {
public:
    enum class Step { waiting, on, noFiles, refused };
    void begin(const Key& look, uint64_t now);
    Step step(const Body& body, uint64_t now);

private:
    Key look_;
    bool refused_ = false;
    uint64_t since_ = 0, next_ = 0, ask_ = 0;
};
constexpr uint32_t kFetchAgain = 1000, kPieceMs = 6000, kLookStep = 250, kLookFirst = 750, kLookMs = 10000;

// ---- For tests --------------------------------------------------------------------------------------------------------
using Finder = uint64_t (*)(uint32_t id);  // where a routine or a value of the game is
void startAnew(Finder finder = nullptr);   // forgets everything; null: in the game, compared

}  // namespace vinco::dresser::game
