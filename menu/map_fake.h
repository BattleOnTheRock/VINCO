// A pretended world map for the rehearsal of the release test outside the game and for tests/cityprobetest.cpp: it opens, zooms and
// moves like the game's, shows coloured ground, and draws a marker at each place, a little off on purpose. So the way the test
// measures is tried before it meets the game. It says nothing about the game's own map.
#pragma once
#include "map_check.h"
#include "map_labels.h"

namespace vhmapfake {
struct Map {
    static constexpr int W = 1920, H = 1080;
    bool open = false;
    float x = 0, y = 0;            // the place in the middle
    float metres = 2.f;            // to a pixel
    std::vector<std::pair<float, float>> markers;
    float iconX = 0, iconY = -9;   // pixels from the place to the middle of the icon
    float east = 0, south = 0;     // metres the ground lies off from where the view says
    void wheel(int steps) { for (int i = 0; i < std::abs(steps); ++i) metres = std::clamp(metres * (steps > 0 ? 0.9f : 1.f / 0.9f), 0.5f, 60.f); }
    vhmaplabels::View view() const {
        vhmaplabels::View v;
        v.w = W, v.h = H;
        v.c[0][0] = 1.f / metres, v.c[1][1] = -1.f / metres, v.c[3][3] = 1.f;
        v.c[3][0] = W / 2.f - x / metres, v.c[3][1] = H / 2.f + y / metres;
        return v;
    }
    vhmapcheck::Image picture(bool withMarkers, unsigned noise = 0) const {
        vhmapcheck::Image p;
        p.w = W, p.h = H, p.stride = W * 3, p.px.resize(static_cast<std::size_t>(p.stride) * H);
        for (int py = 0; py < H; ++py)
            for (int px = 0; px < W; ++px) {
                const float wx = x + (static_cast<float>(px) - W / 2.f) * metres, wy = y - (static_cast<float>(py) - H / 2.f) * metres;
                const int block = (static_cast<int>(std::floor(wx / 90.f)) * 7 + static_cast<int>(std::floor(wy / 70.f)) * 13) & 31;
                const bool street = std::fabs(std::remainder(wx, 90.f)) < 5.f || std::fabs(std::remainder(wy, 70.f)) < 5.f;
                noise = noise * 1664525u + 1013904223u;
                const int n = static_cast<int>(noise >> 29);
                uint8_t* q = &p.px[static_cast<std::size_t>(py) * static_cast<std::size_t>(p.stride) + static_cast<std::size_t>(px) * 3];
                q[0] = static_cast<uint8_t>((street ? 96 : 40 + block) + n), q[1] = static_cast<uint8_t>((street ? 92 : 38 + block / 2) + n), q[2] = static_cast<uint8_t>((street ? 90 : 30 + block / 2) + n);
            }
        if (!withMarkers) return p;
        const vhmaplabels::View v = view();
        for (const auto& [mx, my] : markers) {
            float cx, cy;
            if (!v.project(mx + east, my - south, W, H, cx, cy)) continue;
            cx += iconX, cy += iconY;
            for (int dy = -11; dy <= 11; ++dy)
                for (int dx = -11; dx <= 11; ++dx) {
                    const int px = static_cast<int>(std::lround(cx)) + dx, py = static_cast<int>(std::lround(cy)) + dy;
                    if (dx * dx + dy * dy > 121 || px < 0 || py < 0 || px >= W || py >= H) continue;
                    uint8_t* q = &p.px[static_cast<std::size_t>(py) * static_cast<std::size_t>(p.stride) + static_cast<std::size_t>(px) * 3];
                    const bool sign = std::abs(dx) < 3 && dy > -7 && dy < 7;
                    q[0] = sign ? 250 : 40, q[1] = sign ? 250 : 150, q[2] = sign ? 250 : 235;
                }
        }
        return p;
    }
};
}  // namespace vhmapfake
