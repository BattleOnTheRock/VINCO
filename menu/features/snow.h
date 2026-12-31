// Snow: the cover the game sets up at every start and never shows, and its own share of snow in what falls. Read in the program of build
// 1794606036 and seen lying in the game on 2026-12-26. Everything is a value in memory that is put back; nothing is saved. Script thread only.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "snow_map.h"

namespace vinco::snow {

struct Wish {
    int ground = 0;   // 0 none, 1 thin (grass shows through), 2 thick
    int falling = 0;  // 0 as the weather has it, 1 a few flakes, 2 snow, 3 dense
    bool dry = false;  // nothing falls at all while `falling` is 0: under a rain cloud, when only the ground is wanted
};
// How the cover looks. As it stands here it is the look of 2026-12-26, almost pure white on tarmac at noon; the others are for the pictures of
// question 503, until one of them is chosen.
struct Look {  // (the last ones belong to questions 504 to 507)
    float amount = 1.f;       // 0 to 1: the game's own number for how much of it there is, else worked out from the temperature
    bool greyColour = false;  // the game's grey picture for the colour of the snow, where it has its white one
    bool greyMap = false;     // the grey picture for the map: half as much snow everywhere
    uint32_t flakes = 0;      // the name of one of the game's kinds of what falls, as its key; 0 the hail that belongs to the share of snow
    uint8_t turned = 0;       // which of the cover's own five switches stand the other way round: bits kTurn
    // Question 506. The game has thirteen numbers for the look of its snow, and a second thirteen (Number says what is known of them).
    bool blackColour = false;   // the game's black picture for the colour: shows how much the colour counts at all
    bool barePair = true;       // the numbers the game has for ground without snow: with them trees, signs and roofs get snow too (506, 508). Not together with `number`
    int number = -1;            // one of the thirteen, in both sets, -1 none
    float value = 0.f;          // what it is meanwhile
    // Question 507: the kind whose three pictures the flakes borrow, 0 their own. A picture the game does not find is replaced by its black one.
    uint32_t pictures = 0;
    // Question 508: a colour of our own, one byte each of red, green and blue from the lowest up; 0 none. The game makes a small picture of it, as it makes the map's.
    uint32_t tint = 0;
    uint8_t tintFourth = 0xFF;  // the fourth number of its points: above 0 the ground gets dark close by (726). What the game reads there is not known
    int tintSide = 4;    // question 703: that picture has so many points each way
    float slowest = 0.f, fastest = 0.f, box = 0.f;  // question 510: how fast they fall (snow 5 and 6), the box round the camera they are in (snow 15); 0 their own
    // Question 511: by daylight the flakes were darker than the ground (510).
    bool glow = false;   // their own picture also in the place of what shines by itself, which no kind of the game fills
    float light = 0.f;   // the weather's light for what falls, the same for red, green and blue; 0 leaves it alone (-1, the kind's own)
    bool unlit = false;  // without the second drawing the game does in the light
    float wet = 0.f;     // question 536: how wet the ground is while it lies, 0 dry to 1. The rows' owner sends it to the game (menu/snow.inc)
    float drops = 0.f;  // how many of them the game makes, in its own number: snow 0.3, hail 1.75, heavy rain 30; 0 leaves it alone
    bool cars = false;      // question 623: cars count as any other thing. Changes a byte of the game's code, only while the snow lies, and only for cars that appear meanwhile
    bool byWarmth = false;  // question 577: weighed with the real degrees by the game's own two numbers, all of it up to 2.5 and none from 4
};
// The thirteen, by their place. What they do is not known, only where they come from (0x145782540) and what they are for thick snow.
enum Number : int { kFirst = 0, kPointTwo = 6, kOneA = 7, kOneB = 8, kRelief = 9, kTiles = 10, kHalf = 11, kLast = 12 };  // 1, 0.2, 1, 1, 1.246, 1.168, 0.521, 0.7
// The game's kinds of what falls that are snow by name (read in the running game on 2026-12-26, 26 kinds in one table). What the share of snow
// brings is another one, "hail_drop": that is why it looked like hail.
constexpr uint32_t kHail = 0x62F8544C, kLightSnow = 0x79A000BC, kHeavySnow = 0x0B98D9AA, kClearSnow = 0x20D24586, kBlizzard = 0xFA37E4E2, kGroundBlizzard = 0x5F2D3EF0;
// The cover's switches, in the order they go to the graphics card. The first three and the last are off and nothing turns them on; what they do nobody knows.
enum Turn : uint8_t { kTurnA = 1, kTurnB = 2, kTurnC = 4, kTurnD = 8, kTurnE = 16 };
void look(Look how);
// How it snows for the player: real flakes, near and slow (507, 510, 511, 521). Everybody who tried another look goes back to this one. By day small ones that
// begin further away: in front of bright snow all flakes are dark, and the large near ones looked like hail (question 705, seen on 2026-12-27);
// fewer of them and further off still since 589, where they were dots on the ground.
Look rowsLook(bool day, bool rainSky = false);
Look rowsLook();                     // for the hour it is and the sky that is lent
void daylight(bool is);              // the hour, from the rows' owner. A look that a test asked for stays as it is
void underRainSky(bool is);          // the sky of heavy rain stands over it, lent by us. The same goes for the colour a test asked for
inline Look rowsLook(bool day, bool rainSky) {
    Look l;
    l.flakes = day ? kLightSnow : kHeavySnow, l.drops = day ? 18.f : 20.f, l.box = day ? 12.f : 5.5f, l.slowest = 1.5f, l.fastest = 2.5f;
    // Under the cloud of heavy rain the game's picture of snow is blue green: red 34 below blue. With this tone it is 24 (726, measured on 2026-12-27, twice in turn), and
    // the ground stays as bright close by, because the fourth number is 0: with 255 it went from 200 to 73 towards the camera (706). The rest is the light of that sky.
    // Under any other sky the game's own picture is the white one (727: red at most 9 below blue), and the tone, which is a little red, would be seen.
    if (rainSky) l.tint = 0xD2CADA, l.tintFourth = 0;
    return l;
}
// A map of our own in the place of the game's white picture: where snow lies, point by point (snow_map.h). Off unless somebody asks, and gone with the snow.
struct Map {
    std::vector<uint32_t> points;  // side * side of them, the first row in the north; none: the game's own picture again
    int side = 0;
    snowmap::Area area{};          // what it covers. Anything but the whole world is written into the cover's grid, and only when the grid is as we know it
    bool squareStays = false;      // the square over the city where it is, for the question whether it takes a map of ours along
    snowmap::Frame frame = snowmap::Frame::grid;  // square, turned: the square of the city goes over `area`, and the grid stays as it is
};
void map(Map how);                   // the game makes the picture with one of the next ticks
bool mapLies();                      // the one asked for last is what the game has now, over its area
bool mapWaits();                     // it is not made yet
const std::string& mapWhyNot();      // why there is none although it was asked for, "" when there is no reason
void tick(Wish wish, uint64_t now);  // each tick; a wish of nothing gives everything back
void stop();                         // everything as it was. Calls no native; again does no harm
std::string whyNot();                // "" when it can be done; reads only
std::string status();                // for the log and the tests
bool carsCount();                    // the byte for Look::cars is changed just now
// The game's picture from straight above of what keeps the rain off, made round the camera while something falls (0x140E4B120). For the log only: the snow
// cover is not known to look at it.
struct RainPicture { bool known = false, on = false, there = false; float top = 0.f, bottom = 0.f, across = 0.f; };  // the heights it reaches from and to, and its side in metres
RainPicture rainPicture();
float wet();                         // what Look::wet stands at
bool snows();                        // flakes of ours fall
bool lies();                         // our cover is on and the game draws it
void startAnew();                    // for tests

}  // namespace vinco::snow
