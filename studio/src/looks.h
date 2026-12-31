// What the surface of a triangle looks like: one of a few looks, decided once when a model is loaded.
#pragma once
#include <cstdint>
#include <vector>

#include "model.h"

namespace studio {

// "Paint" takes its colour from the request, so a new paint needs no new load.
enum Look : uint8_t {
    kPaint, kTyre, kRim, kWindow, kLampClear, kLampRed, kLampAmber, kChrome, kBrightMetal, kMetal, kMirror, kGrille, kPlastic, kInside, kFloor, kBlack,
    kItemPlain, kItemPlastic, kItemBright, kItemDark, kLookCount  // the four tones of the index, in its order
};
struct Surface { uint32_t colour; float gloss, metal, opacity; };  // colour: RRGGBB
constexpr int kMostOwn = 255 - kLookCount;  // surfaces of a model's own: their looks follow kLookCount
constexpr uint8_t kGone = 255;              // a triangle that is not drawn
const Surface& surface(int look);

// One look per triangle.
std::vector<uint8_t> evenLook(const Geometry& g, uint8_t look);
// By the zone of the triangle's first vertex: the look of each zone.
std::vector<uint8_t> zoneLook(const Geometry& g, const uint8_t (&looks)[8]);
// A body or a bed: by the shader, the part number and the bone of the triangle's first vertex. guards: see lensesAreGuards.
std::vector<uint8_t> bodyLooks(const Geometry& g, const std::vector<Bone>& bones, bool guards);
// One drone has guards of the material lamps are made of: more than 30 % of its triangles are "lenses" on bones that have no lamp.
bool lensesAreGuards(const Drawable& body);

}  // namespace studio
