// Snow that comes and goes in patches: it grows out of islands, melts back into them, has an uneven edge and leaves petrol stations bare. Works out the points
// of a map of ours (snow_map.h) for features/snow. Calls no native and touches no memory of the game.
// How large the map is, how fine, and from which value on snow lies are measured values; as long as they are missing nothing here does anything.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "snow_map.h"
#include "snow_roofs.h"
#include "snow_tracks.h"
#include "snow_wear.h"

namespace vinco::snowcover {

using snowmap::Area;
using snowmap::Measured;
using snowmap::Spot;

// ---- How much lies where ------------------------------------------------------------------------------------------------
// A piece of ground has a height between 0 and 1 at which it turns white; it is the same at every visit. `lying` runs from 0 to 1 while snow falls.
float heightAt(float x, float y, float patch);  // patch: how large the islands are, in metres
// -1 bare, 0 the edge, 1 as thick as it gets. `finest`: metres between two points; islands never get smaller than a few of them.
float coverAt(float x, float y, float lying, float finest);
struct Bare { float x = 0.f, y = 0.f, radius = 0.f; };  // a round piece that stays free, with an uneven rim
float keepFree(const Bare& b, float x, float y, float cover);
float valueOf(float cover, const Measured& m);          // for the map: the edge lies exactly at the threshold

// The area for somebody at a place: small round him when the game lets us, else the whole world. `now` stays as long as he is near its middle.
struct Plan { Area area{}; int points = 0; };
Plan planFor(const Measured& m, float x, float y, const Plan& now, bool fine = false, bool close = false);  // fine: as many points for each metre as there are, for tracks. close: half as wide, for prints of feet
std::vector<Bare> bareIn(const Plan& p);                 // the petrol stations in it; none when the points are too coarse to show one

// ---- Painting, a few rows in each tick: a million points at once would be a jolt -------------------------------------------------
class Painter {
public:
    void begin(const Plan& p, float lying, const Measured& m, const snowroofs::Roofs* roofs = nullptr);  // they stay where they are until it is done
    bool work(int points);              // so many at most, but a row at least. true: done, or there was nothing to do
    bool even() const { return lying_ <= 0.f || (lying_ >= 1.f && !roofs_); }  // the same everywhere: quick to paint
    int row() const { return row_; }    // the next one
    bool busy() const { return row_ < plan_.points; }
    const Plan& plan() const { return plan_; }
    std::vector<uint8_t>& points() { return out_; }
private:
    Plan plan_{};
    Measured measured_{};
    float lying_ = 0.f;
    int row_ = 0;
    std::vector<Bare> bare_;
    const snowroofs::Roofs* roofs_ = nullptr;
    std::vector<uint8_t> out_;
};

// ---- The course of it ---------------------------------------------------------------------------------------------------------
constexpr float kGrowSeconds = 240.f, kThawSeconds = 360.f;
constexpr uint64_t kLeastBetween = 2000;    // ms between two pictures while it grows
constexpr int kPointsATick = 10000;         // with islands in them, and
constexpr int kEvenPointsATick = 90000;     // where the snow is the same everywhere; fewer when there are a lot of tracks to paint
constexpr int kSquaresATick = 3;            // of a road that got thinner (snow_wear.h)
constexpr uint64_t kTracksBetween = 700;    // ms between two pictures that only have new tracks of yours
constexpr uint64_t kOthersBetween = 2500;   // the same when only others have moved
constexpr uint64_t kRoofsBetween = 4000;    // ms between two pictures that only have new roofs
constexpr float kShare = 0.02f;             // the game gets no more of the time than this for making them
struct In {
    bool on = false;      // a map of ours is wanted at all
    bool ground = false;  // the row: true grows, false melts
    float x = 0.f, y = 0.f;
    uint64_t now = 0;
    float speed = 1.f;    // for a test: so many times faster
    bool tracks = false;  // tracks are wanted too
    bool close = false;   // you are on foot: a smaller area with finer points
    bool falls = false;   // snow falls: they fill up faster
    bool grows = true;    // false: no islands, all of it is there at once and gone at once
    bool waits = false;   // the picture before is not made yet: no new one now
    double makes = 0.;    // ms the game took for the last one
    const snowroofs::Roofs* roofs = nullptr;  // the ground under these stays bare
};
class Course {
public:
    explicit Course(const Measured& m = snowmap::kMeasured) : measured_(m) {}
    bool open() const { return snowmap::mayPatch(measured_); }
    bool openForTracks() const { return snowmap::mayTrack(measured_); }
    bool openForFeet() const { return openForTracks() && snowmap::metresPerPoint(shown_.area, shown_.points) <= snowtracks::kFeetNeed; }
    snowtracks::Tracks& tracks() { return tracks_; }  // whoever moves lays them here
    snowwear::Wear& wear() { return wear_; }          // and here the cars what they take off the road
    bool tick(const In& in);                    // true: a new picture is ready, picture() and plan() belong to it
    bool lies() const { return lying_ > 0.f; }  // the cover has to stay on, also while it melts
    float lying() const { return lying_; }
    bool ready() const { return ready_; }       // there was a picture since it began: before that the ground stays as it is
    const Plan& plan() const { return plan_; }
    const std::vector<uint8_t>& points() const { return points_; }
    std::vector<uint32_t> picture() const { return snowmap::greys(points_); }
    int pictures() const { return pictures_; }  // so many since it was begun, for the log
    void rest();                        // a mission, a load: no picture and no tracks meanwhile, but as much snow as before when it goes on
    void forget();                      // off: begins anew with bare ground
private:
    Measured measured_;
    Painter painter_;                     // the next picture, a few rows in each tick
    float lying_ = 0.f, painted_ = -1.f;  // the last picture stands for this one
    uint64_t last_ = 0, begun_ = 0, given_ = 0;
    uint32_t roofs_ = 0;                  // so many covered squares were known at the last picture
    snowtracks::Tracks tracks_;
    snowwear::Wear wear_;
    std::vector<uint8_t> points_;         // the picture that is shown, with everything in it
    Plan plan_{}, shown_{};               // what it covers, and what the painter is at
    int pictures_ = 0;
    bool ready_ = false;
    bool whole_ = false;    // painted anew and not given out yet
    bool worn_ = false;     // a road in it got thinner since it was given out
    bool stained_ = false;  // there are tracks in it: it has to be painted anew when they are gone
    void paint();
    bool give(const In& in);
};

}  // namespace vinco::snowcover
