// Release test, part "homes": the places it goes to (tests/estatetest.cpp compares them with the lists of the mod).
#pragma once
#include <cmath>
#include <cstdint>

namespace vhestate {
// Where the release test tries a real door. Until 2026-12-27 it stood at four motels and trailers, each somewhere else than homes.txt has it by now,
// and at none of the four does the game have a door it knows (question 119 four times, "0 doors"). These were walked through in the game: there
// is a door with a lock between the two points. x, y, z: where you stand before it; ix, iy: a step behind it. home: the agency has it for sale.
// tests/estatetest.cpp compares both lists with homes.txt and rooms.txt of Home and sleep.
struct DoorPlace { const char *id, *name; float x, y, z, ix, iy; bool home; };
constexpr DoorPlace kDoorPlaces[] = {{"sandbar", "Sandbar House", -2681.55f, -5940.43f, 5.9f, -2682.33f, -5941.82f, true},
                                     {"ambrosiarow", "Ambrosia Row House", -3244.3f, 4040.1f, 28.6f, -3247.4f, 4040.1f, false},
                                     {"cabinlow", "Lower Tallaloko Cabin", -2007.5f, 7049.5f, 41.2f, -2008.1f, 7046.4f, false}};
constexpr float kDoorReach = 3.5f;  // from where you stand: the front door, not one of the rooms behind it
// What is bought and sold again: cheap, because the money has to come back to the dollar. None of them has such a door.
struct BuyPlace { const char *id, *name; float x, y, z; };
constexpr int64_t kBuyMost = 20000;
constexpr BuyPlace kBuyPlaces[] = {{"manatee", "Manatee Motel room", -2695.7f, -4720.5f, 2.9f}, {"kingfisher", "Kingfishers Trailer", -2850.2f, -4819.2f, 1.5f}, {"sunrise", "Sunrise Motel room", -959.7f, -884.9f, 3.1f}};
inline float wayOut(const DoorPlace& p) { return std::atan2(p.y - p.iy, p.x - p.ix); }  // the angle that leads out, in radians from east
}  // namespace vhestate
