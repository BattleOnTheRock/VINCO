// Care for the vehicle you drive: its parts read and changed, stance, tyres, grip, when a repair is due, and a part fitted without the
// question whether the vehicle's kit has it. The first half are rules that need no game (tests/carcaretest.cpp).
//
// No table of parts ships. The number of a stance part is the hash of its name, and the names follow a pattern; whether the game has
// it, and in which place it goes, says the live list (menu/game/carparts.h). Script thread only.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../game/carparts.h"
#include "small.h"

namespace vinco::carcare {

// For a row that finds the game's list of parts empty: why it will stay so, else that it is being read. goodsToo: the names are needed as well.
std::string noListYet(bool goodsToo = false);

// ---- The parts of a vehicle -------------------------------------------------------------------------------------------
using Parts = std::vector<uint32_t>;  // by number, each once
Parts lacking(const Parts& all, const Parts& has);  // what of `all` is not in `has`
bool holds(const Parts& parts, uint32_t part);

bool partsOf(const Vehicle& v, Parts& out);  // false: cannot be read
uint32_t placeOf(uint32_t part);             // out of the live list, else the game's own answer; 0: none known
void put(const Vehicle& v, uint32_t part);   // both show one picture later: read back
void take(const Vehicle& v, uint32_t part);
bool neverOn(uint64_t model, uint32_t part, uint32_t place);  // a boost on these models ends the game as soon as it is used

// What went although it should not have: its place carries wheels or body, is empty now, and nothing that came stands in for it.
// `meant`: places that were changed on purpose. A part without a known place may be a wheel: `nameless` of them may be gone.
enum class Look {
    fit,     // after a part was fitted: also the sizes of wheels and rims count
    version  // after a whole version was put on: it may bring its own sizes, a body it needs
};
using PlaceFn = uint32_t (*)(uint32_t part);
constexpr int kAnyNumber = 1 << 20;
Parts thrownOff(const Parts& before, const Parts& now, PlaceFn place, Look look, const std::vector<uint32_t>& meant = {}, int nameless = kAnyNumber);
// The same after one part was fitted: not empty means that it does not fit this vehicle. Its own place may change, a rim may bring other tyres and
// caps, colours and trims may go. `ofWheels`: it is known to sit on the wheels, though not in a place that carries them.
Parts thrownOffBy(uint32_t part, const Parts& before, const Parts& now, PlaceFn place, bool ofWheels = false);

// ---- Stance -----------------------------------------------------------------------------------------------------------
enum class Row { height, camber, wheelWidth, trackWidth, wheelSize, rimSize };  // as the row "Stance" counts them
constexpr int kRows = 6;
enum class Where { all, front, rear };  // as the row "Stance: where" counts them; `rear` is for the ride height only
enum class Kind { car, motorbike, bicycle, other };  // other: boats, aircraft, trains, trailers
const char* titleOf(Row row);
uint32_t firstPlace(Row row);  // for a look from outside; a fit asks the place of its part

struct Step {
    int step;       // 0: standard; more is higher, wider, larger
    uint32_t part;  // 0: nothing in the place
};
struct Steps {
    std::vector<Step> list;  // in order, 0 among them. A step the game does not have ends the row there
    uint32_t standard = 0;   // the game has a part of its own for "standard"
    uint32_t place = 0;
};
uint32_t stepPart(Row row, Where end, Kind kind, int step);  // computed; 0: there is no such name. Not for the wheel size
Steps stepsOf(Row row, Where end, Kind kind);                // what of them the running game has
const Step* onCar(const Steps& steps, const Parts& parts);   // the step whose part the vehicle has; null: none
const Step* next(const Steps& steps, int from, int direction);  // null: the row ends
std::string stepText(Row row, int step);                     // "Ride height: 3 lower", "Ride height: standard"

void stance(Row row, Where where, int direction, uint64_t now);
void stanceBack(uint64_t now);  // each place as it was before the first change of this vehicle. What did not come back can be asked for again

// ---- Tyres ------------------------------------------------------------------------------------------------------------
struct Tyres {
    std::string name;
    uint32_t part;
};
std::vector<Tyres> tyreSets();           // the game's named sets, by name
std::vector<Tyres> tyreKinds(Kind kind);  // the first one is "as the game made it", part 0
int kindOn(const std::vector<Tyres>& kinds, const Parts& parts);  // which of them the vehicle has; 0: none
void fitTyres(const Tyres& set, uint64_t now);
void fitKind(const Tyres& kind, uint64_t now);
struct TyresTried {
    uint64_t model = 0;
    uint32_t part = 0;  // 0: none since the last question
    bool refused = false;
};
TyresTried tyresTried();  // how the last tyres did on this model, told once
void tick(uint64_t now);  // reads back what was fitted
bool busy();              // not read back yet, the old parts are being put on again, or quick presses are done one by one

// ---- Grip -------------------------------------------------------------------------------------------------------------
constexpr float kGrip[] = {1.f, 1.5f, 2.f, 3.f, 4.f, 5.f, 0.7f};  // as the row "Grip" counts them; the last one is no entry of it, but of the set "Drift"
float pressure(float level, float speed, int milliseconds);     // change of speed downwards in m/s, 0: do not press; below 0 for a level under 1
void pressDown(int level);                                      // each tick; 0: off
void useKinds(Kind (*kindOf)(uint64_t model));                  // the menu's own list of vehicles
Kind kindOf(const Vehicle& v, const Parts* parts = nullptr);

// ---- Repair -----------------------------------------------------------------------------------------------------------
struct Health {
    float engine = 1.f, body = 1.f, tank = 1.f;  // 1 is whole; this build also gives 1000 for it in places
    bool burst = false;
    float speed = 0.f;
};
bool worthRepair(const Health& h);
bool needsRepair(const Vehicle& v, uint64_t now);  // looks four times a second, for each vehicle

// ---- Its goods --------------------------------------------------------------------------------------------------------
// The number by which the game's list knows this vehicle's goods, for carparts::fitting(): it stands in the vehicle itself. No native
// gives it. (One that looks as if it did fills a list in the memory of the game's own scripts.)
struct Goods {
    uint32_t number = 0;
    std::string why;  // for the log, when the number is 0
};
Goods goodsOf(const Vehicle& v);

// ---- By force ---------------------------------------------------------------------------------------------------------
// The game's own add routine without its question about the kit. Only after the normal way was refused.
Answer fitByForce(const Vehicle& v, uint32_t part);
std::string forceText(const Answer& answer, bool on);  // for the player; on: the part is on the vehicle now
// One fit in the workshop, looked at until it is known how it ended. The car shows a change one picture later, so nothing is judged in the
// tick in which it was done, not after a fit by force either.
constexpr uint64_t kFitShows = 700;  // ms from a fit to the look
class FitWatch {
public:
    enum class Next { again, putBack, over };  // look once more after kFitShows; it does not fit, the old parts have to go on again; say how it went
    // on: 1 it is on the car, 0 it is not, -1 nobody can say. fell: wheels or a piece of the body went with it. force: only when the player allows it.
    template <class Force>
    Next look(int on, bool fell, bool mayForce, Force&& force) {
        if (fell) return Next::putBack;
        if (on == 0 && mayForce && !byForce_) {
            byForce_ = true, answer_ = force();
            if (answer_.ok()) return Next::again;
        }
        return Next::over;
    }
    std::string text(int on) const;

private:
    bool byForce_ = false;
    Answer answer_;
};

void startAnew();  // for tests

}  // namespace vinco::carcare
