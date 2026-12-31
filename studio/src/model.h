// One resource of the game as geometry: triangles, bones and the discs of its collision data. Refuses what does not fit, never guesses.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "space.h"

namespace studio {

constexpr uint16_t kNoBone = 0xFFFF;

struct Geometry {
    std::vector<Vec3> at, normal;    // per vertex; a normal of length 0 means: use the triangle's own
    std::vector<uint8_t> part;       // per vertex: the part number (paint, bumper, glass ...)
    std::vector<uint8_t> zone;       // per vertex: the zone of a weapon's finish, 0 to 7
    std::vector<uint16_t> bone;      // per vertex: number of the bone, or kNoBone
    std::vector<uint32_t> index;     // three per triangle
    uint32_t shader = 0;             // hash of the shader's name
};
struct Bone { std::string name; int parent = -1; Frame place; };  // name in small letters, place in the model
struct Disc { Vec3 centre; float radius = 0, half = 0; };         // a wheel or a brake disc; half: half its width
struct Drawable {
    std::vector<Geometry> geometries;
    std::vector<Bone> bones;
    std::vector<Disc> discs;
    Vec3 least, most;  // the corners of the box the file states; stale for some models, right for tyres
};

// `system` holds the structures, `graphics` vertices and triangles. withGeometry false: only box, bones and discs.
// False: `why` says what does not fit, or stays empty when `stop` said so. A model without any triangle is no fault.
bool readDrawable(const uint8_t* system, size_t systemBytes, const uint8_t* graphics, size_t graphicsBytes, bool withGeometry, Drawable& out, const Stop& stop, std::string& why);

}  // namespace studio
