// What the menu may give along with a request: the models a weapon or a vehicle is made of right now. Plain data, the same on both sides.
#pragma once
#include <cstdint>

enum VsKind : uint8_t {
    kVsRoot,      // weapon: the part everything hangs on
    kVsPart,      // weapon: goes with its aap_ bone on `bone` of another part, or without one into the wap_ bone of the same name
    kVsBody,      // vehicle: sits on `bone` of the body
    kVsRim, kVsTyre, kVsRimRear, kVsTyreRear,  // vehicle: in place of the wheels of the index
    kVsHide,      // vehicle: no model; what the body has on `bone` is not drawn
};

struct VsPiece {
    uint64_t key;         // of the model's name: the module compares it with the name inside the file
    uint32_t page, packed, system, graphics;  // where and how much, as in the module's own index
    uint32_t bone;        // hash of the bone's name in small letters, 0: the middle of the model; for the part of a weapon see kVsPart
    uint8_t kind;         // VsKind
    uint8_t archive;      // 0 levels.rpf, 1 data.rpf
    uint16_t spare;
    uint32_t zone[8];     // colours of the eight zones of a finish: gloss and metal as sixteenths in the top byte, RRGGBB below. 0: not known. A rim uses the first one
};
static_assert(sizeof(VsPiece) == 64);

constexpr int kVsMostPieces = 256;
