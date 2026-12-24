// Where things stand on the "Arrange widgets" screen, without a game (2026-12-22): do two boxes overlap, and which spot
// beside its widget is free for a name. Screen fractions, x of the width and y of the height, so a wider screen changes
// nothing: only the letters get narrower there.
#pragma once
#include <cmath>
#include <limits>
#include <vector>

namespace vhplaces {
struct Box { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; };
inline bool meet(const Box& a, const Box& b, float air = 0.f) {
    return a.x < b.x + b.w + air && b.x < a.x + a.w + air && a.y < b.y + b.h + air && b.y < a.y + a.h + air;
}
inline bool onScreen(const Box& b) { return b.x >= 0.f && b.y >= 0.f && b.x + b.w <= 1.f && b.y + b.h <= 1.f; }
// The place under ABOVE (a widget that stands there or not) with room for the lower one's name between them.
constexpr float kNameH = 0.014f, kNameGap = 0.0265f;
inline float below(bool above, float top, float height, float else_) {
    const float y = top + height + kNameGap;
    return above && y > else_ ? y : else_;
}
// The middle of the road beside a car, in metres (right is positive), from two points of it in the car's own frame (x to the
// right, y ahead); *BEND: how much further right it is for every metre back. NaN: it runs across, or it is too far away.
inline float roadBeside(float ax, float ay, float bx, float by, float* bend) {
    const float nan = std::numeric_limits<float>::quiet_NaN(), along = by - ay, across = bx - ax, len = std::sqrt(along * along + across * across);
    if (!(len > 0.1f) || std::fabs(along) < len * 0.80f) return nan;  // more than 37 degrees to the side
    const float slope = across / along, mid = ax - ay * slope;
    if (std::fabs(mid) > 14.f) return nan;
    *bend = -slope;
    return mid;
}
// The name's box for the widget ME of BOXES: above it, beside it, below it, inside it. FULL and SHORT are the widths of
// the long and the short text; *useShort says which one fits. TAKEN: other things that must stay free.
inline Box nameSpot(const std::vector<Box>& boxes, size_t me, const std::vector<Box>& taken, float full, float shortW, bool* useShort) {
    const Box b = boxes[me];
    for (int pass = 0; pass < 2; ++pass) {
        const float w = pass ? shortW : full;
        const Box spots[] = {{b.x, b.y - 0.022f, w, kNameH},
                             {b.x + b.w - w, b.y - 0.022f, w, kNameH},
                             {b.x + b.w + 0.005f, b.y + b.h / 2 - kNameH / 2, w, kNameH},
                             {b.x - w - 0.005f, b.y + b.h / 2 - kNameH / 2, w, kNameH},
                             {b.x, b.y + b.h + 0.006f, w, kNameH},  // last: there it could be the next widget's name
                             {b.x + b.w - w, b.y + b.h + 0.006f, w, kNameH}};
        for (const Box& s : spots) {
            if (!onScreen(s)) continue;
            bool free = true;
            for (size_t i = 0; i < boxes.size() && free; ++i) free = i == me || !meet(s, boxes[i]);
            for (size_t i = 0; i < taken.size() && free; ++i) free = !meet(s, taken[i], 0.002f);
            if (free) { *useShort = pass == 1; return s; }
        }
    }
    *useShort = true;
    return {b.x + 0.003f, b.y + 0.003f, shortW, kNameH};
}
}  // namespace vhplaces
