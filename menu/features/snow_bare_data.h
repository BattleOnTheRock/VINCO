// Petrol stations: the middle of the shop, read out of the names and places of the game's buildings with rooms (2026-12-25). Where the roof over the pumps
// stands beside it is not in that list, so snow_cover.h keeps a round piece of ground free that reaches over both. Open halls are not in the list: none here.
#pragma once
#include "snow_map.h"

namespace vinco::snowcover {

inline constexpr snowmap::Spot kPetrolStations[] = {
    {-6850.f, 543.f}, {-6533.f, -188.f}, {-6384.f, -6400.f}, {-6228.f, -777.f}, {-5760.f, 6616.f}, {-5309.f, 1098.f}, {-5281.f, 3579.f}, {-4846.f, -3381.f},
    {-4484.f, 231.f}, {-4097.f, -2373.f}, {-4042.f, 7179.f}, {-3627.f, 741.f}, {-3560.f, 831.f}, {-3371.f, 2815.f}, {-3275.f, -2962.f}, {-3153.f, 6973.f},
    {-2817.f, -3422.f}, {-2750.f, 918.f}, {-2662.f, 4156.f}, {-2584.f, -3048.f}, {-2068.f, 1145.f}, {-2005.f, -5354.f}, {-1980.f, 177.f}, {-1798.f, 2702.f},
    {-1709.f, -1773.f}, {-1671.f, -2185.f}, {-1572.f, -87.f}, {-1426.f, 6359.f}, {-1424.f, 2517.f}, {-1296.f, 1004.f}, {-1276.f, 6351.f}, {-1108.f, -887.f},
    {-1095.f, 733.f}, {-1053.f, 212.f}, {-884.f, 890.f}, {-794.f, 2938.f}, {-763.f, 663.f}, {-708.f, 1150.f}, {-626.f, 1914.f}, {-305.f, 4237.f},
    {-75.f, 1937.f}, {160.f, 4034.f}, {936.f, 2908.f}, {1608.f, 125.f}, {1644.f, 1733.f},
};

}  // namespace vinco::snowcover
