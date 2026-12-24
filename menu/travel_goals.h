// Goals of the row "Place" and of the release tests: picked by us, sorted from the city outwards.
// Positions: "Open GTA 6 Map" by fbritoferreira and contributors (https://github.com/fbritoferreira/gta6) and "GTA VI Landmarks Data" by
// gtadb.org and its contributors (https://map.gtadb.org), both CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/).
// Changed: places picked, some with a name of ours. The numbers are those of mods-builtin/scripts/better-life/parts/map-markers/places.txt;
// tests/travel_goals_test.py checks that. This file stays under CC BY 4.0.
#pragma once
struct TravelGoal { const char* name; float x, y, z; };  // z: the ground there, a few metres off at some: always go there with beginTeleport
inline constexpr TravelGoal kTravelGoals[] = {
    {"Downtown", -822.4f, 67.2f, 2.0f},
    {"NINE1NINE", -672.0f, 483.2f, 2.0f},
    {"Sahara Arena", -304.2f, 456.5f, 5.0f},
    {"Pay 'n' Spray, Downtown", -627.2f, -252.8f, 2.0f},
    {"Little Cuba, Calle Creativa", -1163.5f, 110.7f, 1.0f},
    {"Bayside Marina", -195.2f, 934.4f, 0.0f},
    {"Stockyard, Redford Gallery", -367.6f, 1839.7f, 2.0f},
    {"Port Vice City", 511.3f, -649.4f, 5.0f},
    {"Vice City International Airport", -2374.4f, -774.4f, 4.0f},
    {"Phil's Ammu-Nation", -1785.6f, -2473.6f, 4.0f},
    {"Vice City Casino", -113.9f, 3103.4f, 2.0f},
    {"Ocean Beach", 2010.0f, 605.3f, 2.0f},
    {"Muscle Sands", 2021.7f, 388.1f, 2.0f},
    {"Y Hotel", 1958.1f, 1590.8f, 4.0f},
    {"Waning Sands", -25.6f, 3923.2f, 5.0f},
    {"Hamlet", -2555.0f, -3426.5f, 9.0f},
    {"Boone Speedway", -3097.1f, -3362.1f, 3.0f},
    {"Watson Bay", -5009.3f, -3344.7f, 2.0f},
    {"Thorpe Adventures, Pelican Valley", -3709.8f, -3155.3f, 3.0f},
    {"Key Lento", -2123.9f, -5359.9f, 4.0f},
    {"Mile Zero Air Station", -7120.0f, -6600.0f, 3.0f},
    {"Capri Concert Hall", -6953.4f, 275.5f, 13.0f},
    {"Leonida State Prison", -5045.4f, 1822.2f, 29.0f},
    {"Coast Guard Station, Port Gellhorn", -7558.7f, 1962.2f, 2.0f},
    {"Gellhorn International Raceway", -6733.3f, 2325.4f, 18.0f},
    {"Port Gellhorn", -6239.5f, 3063.5f, 5.0f},
    {"Starlet Motel", -5313.2f, 3513.0f, 65.0f},
    {"Ambrosia", -3196.8f, 4275.2f, 27.0f},
    {"Allied Crystal Stadium", -2735.3f, 4693.6f, 22.0f},
    {"Abandoned Observatory", -4425.9f, 5357.0f, 169.0f},
    {"Mount Kalaga", -3430.5f, 6370.6f, 402.0f},
    {"Kalaga Reservoir", -2902.0f, 6720.9f, 106.0f},
    {"Grayson", -5488.0f, 6774.4f, 15.0f},
    {"Millport", -745.6f, 6204.8f, 18.0f},
    {"Presidential Bunker", 131.8f, 5297.0f, 3.0f},
};
