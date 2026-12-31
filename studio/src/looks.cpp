#include "looks.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace studio {
namespace {

constexpr Surface kSurfaces[kLookCount] = {
    {0xFFFFFF, 0.80f, 0.00f, 1.00f},  // paint: the colour comes from the request
    {0x17181A, 0.12f, 0.00f, 1.00f},  // tyre
    {0xA9ADB3, 0.55f, 0.70f, 1.00f},  // rim
    {0x10151A, 1.00f, 0.00f, 0.80f},  // window
    {0xC4CDD6, 0.95f, 0.25f, 1.00f},  // lamp, clear
    {0xA01018, 0.90f, 0.00f, 1.00f},  // lamp, red
    {0xD07818, 0.90f, 0.00f, 1.00f},  // lamp, amber
    {0xD0D4DA, 0.95f, 1.00f, 1.00f},  // chrome
    {0x9A9DA2, 0.70f, 0.80f, 1.00f},  // bright metal
    {0x5A5E64, 0.50f, 0.50f, 1.00f},  // metal
    {0xAAB6BE, 1.00f, 1.00f, 1.00f},  // mirror
    {0x3A3D42, 0.60f, 0.30f, 1.00f},  // grille
    {0x222427, 0.30f, 0.00f, 1.00f},  // plastic
    {0x33353A, 0.30f, 0.00f, 1.00f},  // inside
    {0x2C2E31, 0.15f, 0.00f, 1.00f},  // floor
    {0x161719, 0.20f, 0.00f, 1.00f},  // black
    {0x8A9098, 0.40f, 0.25f, 1.00f},  // item, plain
    {0x44484E, 0.25f, 0.00f, 1.00f},  // item, plastic
    {0x8B9098, 0.60f, 0.70f, 1.00f},  // item, bright metal
    {0x5A5F66, 0.50f, 0.50f, 1.00f},  // item, dark metal
};

constexpr uint32_t kLensShader = 0x389206D1;

bool contains(std::string_view text, std::string_view word) { return text.find(word) != std::string_view::npos; }

// A window that is drawn with the lens shader says so by the name of its bone.
bool isPane(std::string_view bone) {
    for (const std::string_view word : {"softtop", "window", "windscreen", "roof"})
        if (bone.substr(0, word.size()) == word) return true;
    return false;
}

bool isLampBone(std::string_view bone) {
    for (const std::string_view word : {"light", "indicator", "glass", "lens", "lamp", "reverse", "strobe", "beacon", "siren"})
        if (contains(bone, word)) return true;
    return false;
}

uint8_t lensLook(std::string_view bone, bool guards) {
    if (isPane(bone)) return kWindow;
    if (guards && !isLampBone(bone)) return kPlastic;
    if (contains(bone, "taillight") || contains(bone, "brakelight")) return kLampRed;
    return contains(bone, "indicator") ? kLampAmber : kLampClear;
}

// The part numbers are one list for all vehicles.
constexpr std::array<uint8_t, 256> makePartLooks() {
    std::array<uint8_t, 256> out{};
    for (uint8_t& look : out) look = kPlastic;
    struct Range { int from, to; uint8_t look; };
    for (const Range r : {Range{0, 5, kPaint},     {59, 64, kPaint},   {67, 67, kPaint},   {69, 69, kPaint},   {71, 71, kPaint},   {73, 79, kPaint},   {81, 81, kPaint},
                          {83, 83, kPaint},        {85, 91, kPaint},   {105, 107, kPaint}, {110, 111, kPaint}, {113, 113, kPaint}, {119, 119, kPaint}, {122, 123, kPaint},
                          {126, 126, kPaint},      {129, 129, kPaint}, {131, 132, kPaint}, {221, 221, kPaint}, {226, 226, kPaint}, {13, 17, kMetal},   {22, 31, kMetal},
                          {33, 33, kMetal},        {99, 99, kMetal},   {139, 140, kMetal}, {208, 210, kMetal}, {212, 212, kMetal}, {34, 34, kMirror},  {94, 95, kGrille}})
        for (int i = r.from; i <= r.to; ++i) out[static_cast<size_t>(i)] = r.look;
    return out;
}
constexpr std::array<uint8_t, 256> kPartLooks = makePartLooks();

// What `find` says of a bone's name, once for each bone, and at the end for none: names are slow to compare, and some vehicles have tens of thousands of triangles on lamps.
template <class Find> std::vector<uint8_t> perBone(const std::vector<Bone>& bones, const Find& find) {
    std::vector<uint8_t> out(bones.size() + 1);
    for (size_t i = 0; i < out.size(); ++i) out[i] = find(i < bones.size() ? std::string_view(bones[i].name) : std::string_view());
    return out;
}
uint8_t atBoneOf(const Geometry& g, const std::vector<uint8_t>& perBone, size_t triangle) { return perBone[std::min<size_t>(g.bone[g.index[3 * triangle]], perBone.size() - 1)]; }

}  // namespace

const Surface& surface(int look) { return kSurfaces[look >= 0 && look < kLookCount ? look : static_cast<int>(kPlastic)]; }

std::vector<uint8_t> evenLook(const Geometry& g, uint8_t look) { return std::vector<uint8_t>(g.index.size() / 3, look); }

std::vector<uint8_t> zoneLook(const Geometry& g, const uint8_t (&looks)[8]) {
    std::vector<uint8_t> out(g.index.size() / 3);
    for (size_t t = 0; t < out.size(); ++t) out[t] = looks[g.zone[g.index[3 * t]] & 7];
    return out;
}

bool lensesAreGuards(const Drawable& body) {
    size_t all = 0, odd = 0;
    const std::vector<uint8_t> strange = perBone(body.bones, [](std::string_view bone) { return static_cast<uint8_t>(!isPane(bone) && !isLampBone(bone)); });
    for (const Geometry& g : body.geometries) {
        const size_t triangles = g.index.size() / 3;
        all += triangles;
        if (g.shader != kLensShader) continue;
        for (size_t t = 0; t < triangles; ++t) odd += atBoneOf(g, strange, t);
    }
    return odd * 10 > all * 3;
}

std::vector<uint8_t> bodyLooks(const Geometry& g, const std::vector<Bone>& bones, bool guards) {
    switch (g.shader) {
        case 0xBD71BDBF: case 0xFA9CC069: case 0x4917C9A9: case 0x886E660C: case 0x4DC0AC6A: return evenLook(g, kWindow);
        case 0x03B27476: return evenLook(g, kChrome);
        case 0x29648098: case 0x5A693BBE: return evenLook(g, kBrightMetal);
        case 0x4D2B05E7: return evenLook(g, kBlack);
        case 0xFC34F08B: return evenLook(g, kFloor);
        case kLensShader: case 0x4AA38282: case 0x476AC73A: break;
        default: return evenLook(g, kInside);
    }
    std::vector<uint8_t> out(g.index.size() / 3);
    if (g.shader == kLensShader) {
        const std::vector<uint8_t> lens = perBone(bones, [guards](std::string_view bone) { return lensLook(bone, guards); });
        for (size_t t = 0; t < out.size(); ++t) out[t] = atBoneOf(g, lens, t);
    } else {
        for (size_t t = 0; t < out.size(); ++t) out[t] = kPartLooks[g.part[g.index[3 * t]]];
    }
    return out;
}

}  // namespace studio
