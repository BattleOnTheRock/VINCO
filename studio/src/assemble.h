// Whole vehicles and whole weapons out of their parts: wheels on their hubs, a bed on its pickup, a barrel in its socket.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game_files.h"
#include "model.h"
#include "model_index.h"
#include "together.h"

namespace studio {

struct Placed { int geometry = 0; Frame frame; };
struct Assembled {
    std::vector<Geometry> geometries;
    std::vector<std::vector<uint8_t>> look;  // per geometry: one Look per triangle
    std::vector<Placed> placed;              // a wheel's geometries stand here once per wheel
    Vec3 least, most;                        // the corners of the box of all placed triangles
    int wheels = 0, parts = 0;               // hubs that got a wheel; models an item consists of, the root counted
};

// bed, rim and tyre may be null. When `stop` says so, here and below, what comes back is not whole: give it one that stays at its yes and ask it afterwards.
Assembled assembleVehicle(Drawable body, Drawable* bed, Drawable* rim, Drawable* tyre, const Stop& stop = {});

struct ItemPart { Drawable drawable; uint8_t tone = 0; };
// The first part is the root. Items lie so that the muzzle points to +x and their right side to -y.
Assembled assembleItem(std::vector<ItemPart> parts, const Stop& stop = {});

// Reads and assembles model number `model` of the index. False: `why`, or empty when `stop` said so.
bool loadModel(const Archives& archives, const Index& index, int model, Helpers& crew, Assembled& out, const Stop& stop, std::string& why);

}  // namespace studio
