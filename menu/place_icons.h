// The symbols of places: a cross for a hospital, a shield for the police, a pump for fuel ... drawn as lines and shapes, so they
// need no picture and stay sharp at every size. Ours: they do not depend on the icons of the game's map.
// Used by vh.draw_icon (docs/lua-api.md) and the release test. No game in here: tests/placeiconstest.cpp draws them all.
#pragma once
#include "launch_ui.h"

#include <cmath>
#include <initializer_list>
#include <string_view>

namespace vhplace {
using vhlaunchui::Canvas;
using vhlaunchui::kAspect;

inline constexpr const char* kIcons[] = {
    "pin", "cross", "pill", "shield", "flame", "bars", "scales", "anchor", "hall", "book", "bank", "card", "coins", "pump", "bolt", "wrench",
    "garage", "drop", "car", "key", "parking", "gun", "target", "shirt", "bag", "screen", "gem", "scissors", "needle", "dumbbell", "fork",
    "glass", "cup", "note", "ticket", "trophy", "star", "church", "bed", "gear", "bus", "train", "plane", "helicopter", "boat", "signpost",
    "mask", "home", "flag"};
inline int find(std::string_view name) {
    int i = 0;
    for (const char* k : kIcons) {
        if (name == k) return i;
        ++i;
    }
    return -1;
}

// One symbol in a square of SIZE (screen heights) around the centre. Shapes given to P must be convex: the overlay fills no others.
inline bool symbol(const Canvas& c, std::string_view name, float cx, float cy, float size, uint32_t ink) {
    if (find(name) < 0 || !c.poly) return false;
    const float h = size / 2, t = size * 0.085f;
    const auto L = [&](std::initializer_list<float> p, float k = 1.f) {  // a line through these points; K: how thick
        const float* q = p.begin();
        for (size_t i = 0; i + 3 < p.size(); i += 2)
            vhlaunchui::line(c, cx + q[i] * h * kAspect, cy + q[i + 1] * h, cx + q[i + 2] * h * kAspect, cy + q[i + 3] * h, t * k, ink);
    };
    const auto P = [&](std::initializer_list<float> p) {  // a filled convex shape
        float xy[32];
        int n = 0;
        for (const float* q = p.begin(); q + 1 < p.end() && n < 16; q += 2, ++n) xy[2 * n] = cx + q[0] * h * kAspect, xy[2 * n + 1] = cy + q[1] * h;
        c.poly(xy, n, ink);
    };
    const auto D = [&](float u, float v, float r) { vhlaunchui::disc(c, cx + u * h * kAspect, cy + v * h, r * h, ink); };
    const auto O = [&](float u, float v, float r, float k = 1.f, float from = 0.f, float to = 360.f) {  // a ring, or a part of one
        const int steps = static_cast<int>((to - from) / 24.f + 0.5f);
        for (int i = 0; i < steps; ++i) {
            const float a = (from + (to - from) * i / steps) * vhlaunchui::kRad, b = (from + (to - from) * (i + 1) / steps) * vhlaunchui::kRad;
            const float w = t * k / size, in = r - w, out = r + w;  // no line(): its ends reach further and would show as teeth
            P({u + std::cos(a) * in, v + std::sin(a) * in, u + std::cos(a) * out, v + std::sin(a) * out, u + std::cos(b) * out, v + std::sin(b) * out,
               u + std::cos(b) * in, v + std::sin(b) * in});
        }
    };
    if (name == "cross") P({-0.26f, -0.8f, 0.26f, -0.8f, 0.26f, 0.8f, -0.26f, 0.8f}), P({-0.8f, -0.26f, -0.26f, -0.26f, -0.26f, 0.26f, -0.8f, 0.26f}), P({0.26f, -0.26f, 0.8f, -0.26f, 0.8f, 0.26f, 0.26f, 0.26f});
    else if (name == "pill") {  // a mortar and its pestle
        P({-0.75f, -0.1f, 0.75f, -0.1f, 0.62f, 0.4f, 0.3f, 0.66f, -0.3f, 0.66f, -0.62f, 0.4f});
        L({-0.42f, 0.82f, 0.42f, 0.82f}, 1.4f), L({0.05f, -0.2f, 0.55f, -0.85f}, 1.8f);
    } else if (name == "shield") P({0.f, -0.92f, 0.78f, -0.62f, 0.76f, 0.f, 0.5f, 0.52f, 0.f, 0.92f, -0.5f, 0.52f, -0.76f, 0.f, -0.78f, -0.62f});
    else if (name == "flame") {
        P({-0.05f, -0.95f, 0.38f, -0.4f, 0.62f, 0.15f, 0.52f, 0.62f, 0.2f, 0.88f, -0.2f, 0.88f, -0.52f, 0.62f, -0.6f, 0.2f});
        P({-0.68f, -0.32f, -0.3f, -0.1f, -0.42f, 0.55f, -0.62f, 0.3f}), P({0.62f, -0.5f, 0.68f, 0.2f, 0.4f, 0.1f});
    } else if (name == "bars") {
        L({-0.8f, -0.75f, 0.8f, -0.75f}, 1.3f), L({-0.8f, 0.75f, 0.8f, 0.75f}, 1.3f);
        for (const float u : {-0.6f, -0.2f, 0.2f, 0.6f}) L({u, -0.7f, u, 0.7f}, 1.3f);
    } else if (name == "scales") {
        L({0.f, -0.85f, 0.f, 0.8f}, 1.2f), L({-0.4f, 0.82f, 0.4f, 0.82f}, 1.4f), L({-0.7f, -0.6f, 0.7f, -0.6f}, 1.2f);
        for (const float u : {-0.62f, 0.62f}) L({u - 0.3f, 0.12f, u, -0.58f, u + 0.3f, 0.12f}, 0.7f), P({u - 0.34f, 0.1f, u + 0.34f, 0.1f, u + 0.18f, 0.36f, u - 0.18f, 0.36f});
    } else if (name == "anchor") O(0.f, -0.68f, 0.18f), L({0.f, -0.48f, 0.f, 0.8f}, 1.4f), L({-0.4f, -0.25f, 0.4f, -0.25f}, 1.3f), O(0.f, 0.08f, 0.74f, 1.4f, 10.f, 170.f);
    else if (name == "hall") {
        P({0.f, -0.9f, 0.85f, -0.4f, -0.85f, -0.4f}), L({-0.8f, 0.78f, 0.8f, 0.78f}, 1.6f), L({0.f, -0.88f, 0.f, -1.f});
        for (const float u : {-0.6f, -0.2f, 0.2f, 0.6f}) L({u, -0.2f, u, 0.55f}, 1.3f);
    } else if (name == "bank") {
        P({0.f, -0.85f, 0.85f, -0.35f, -0.85f, -0.35f}), L({-0.8f, 0.78f, 0.8f, 0.78f}, 1.6f), L({-0.62f, -0.15f, -0.62f, 0.5f}, 1.6f), L({0.62f, -0.15f, 0.62f, 0.5f}, 1.6f);
        L({0.24f, -0.08f, -0.12f, -0.12f, -0.22f, 0.06f, 0.22f, 0.28f, 0.12f, 0.48f, -0.24f, 0.44f}, 0.9f), L({0.f, -0.22f, 0.f, 0.58f}, 0.7f);
    } else if (name == "book") P({-0.85f, -0.6f, -0.08f, -0.42f, -0.08f, 0.68f, -0.85f, 0.5f}), P({0.08f, -0.42f, 0.85f, -0.6f, 0.85f, 0.5f, 0.08f, 0.68f});
    else if (name == "card") {  // a cash machine: its slot and the note
        L({-0.8f, -0.62f, 0.8f, -0.62f}, 2.f), P({-0.5f, -0.45f, 0.5f, -0.45f, 0.5f, 0.05f, -0.5f, 0.05f});
        L({-0.5f, 0.2f, -0.5f, 0.75f, 0.5f, 0.75f, 0.5f, 0.2f}), O(0.f, 0.36f, 0.16f, 0.9f);
    } else if (name == "coins") {  // two piles
        for (const float v : {-0.6f, -0.2f, 0.2f, 0.6f}) L({-0.72f, v, -0.2f, v}, 1.6f);
        for (const float v : {0.2f, 0.6f}) L({0.3f, v, 0.76f, v}, 1.6f);
    } else if (name == "pump") {
        P({-0.68f, -0.8f, 0.2f, -0.8f, 0.2f, -0.6f, -0.68f, -0.6f}), P({-0.68f, -0.12f, 0.2f, -0.12f, 0.2f, 0.8f, -0.68f, 0.8f});
        L({-0.62f, -0.6f, -0.62f, -0.1f}), L({0.14f, -0.6f, 0.14f, -0.1f}), L({-0.82f, 0.82f, 0.34f, 0.82f}, 1.2f);
        L({0.2f, 0.05f, 0.45f, 0.05f, 0.45f, 0.5f, 0.75f, 0.5f, 0.75f, -0.3f, 0.45f, -0.65f});
    } else if (name == "bolt") P({0.2f, -0.92f, -0.55f, 0.14f, 0.02f, 0.14f}), P({-0.2f, 0.92f, 0.55f, -0.14f, -0.02f, -0.14f});
    else if (name == "wrench") L({-0.62f, 0.62f, 0.22f, -0.22f}, 3.f), O(0.42f, -0.42f, 0.36f, 2.f, 0.f, 270.f), D(-0.64f, 0.64f, 0.16f);
    else if (name == "garage") {
        L({-0.85f, 0.8f, -0.85f, -0.3f, 0.f, -0.8f, 0.85f, -0.3f, 0.85f, 0.8f}, 1.4f);
        for (const float v : {-0.1f, 0.2f, 0.5f, 0.8f}) L({-0.52f, v, 0.52f, v}, 1.2f);
    } else if (name == "drop") P({0.f, -0.92f, 0.4f, -0.2f, 0.58f, 0.25f, 0.45f, 0.66f, 0.f, 0.88f, -0.45f, 0.66f, -0.58f, 0.25f, -0.4f, -0.2f});
    else if (name == "car") {
        P({-0.92f, -0.05f, 0.92f, -0.05f, 0.92f, 0.42f, -0.92f, 0.42f}), L({-0.62f, -0.08f, -0.38f, -0.55f, 0.38f, -0.55f, 0.62f, -0.08f}, 1.4f);
        D(-0.52f, 0.5f, 0.22f), D(0.52f, 0.5f, 0.22f);
    } else if (name == "key") O(-0.45f, 0.f, 0.34f, 1.6f), L({-0.1f, 0.f, 0.85f, 0.f}, 1.8f), L({0.78f, 0.f, 0.78f, 0.38f}, 1.5f), L({0.45f, 0.f, 0.45f, 0.3f}, 1.5f);
    else if (name == "parking") L({-0.4f, 0.78f, -0.4f, -0.72f, 0.1f, -0.72f}, 2.4f), L({-0.4f, 0.16f, 0.1f, 0.16f}, 2.4f), O(0.1f, -0.28f, 0.44f, 2.4f, -90.f, 90.f);
    else if (name == "gun") {
        P({-0.88f, -0.5f, 0.85f, -0.5f, 0.85f, -0.08f, -0.88f, -0.08f}), P({-0.82f, -0.1f, -0.32f, -0.1f, -0.46f, 0.7f, -0.9f, 0.7f});
        L({-0.34f, 0.28f, 0.08f, 0.28f, 0.14f, -0.05f});
    } else if (name == "target") O(0.f, 0.f, 0.78f, 1.4f), O(0.f, 0.f, 0.4f, 1.2f), D(0.f, 0.f, 0.14f);
    else if (name == "shirt") P({-0.48f, -0.7f, 0.48f, -0.7f, 0.48f, 0.8f, -0.48f, 0.8f}), P({-0.46f, -0.7f, -0.46f, -0.1f, -0.72f, 0.05f, -0.95f, -0.35f}), P({0.46f, -0.7f, 0.95f, -0.35f, 0.72f, 0.05f, 0.46f, -0.1f});
    else if (name == "bag") P({-0.66f, -0.3f, 0.66f, -0.3f, 0.8f, 0.82f, -0.8f, 0.82f}), O(0.f, -0.38f, 0.36f, 1.2f, 180.f, 360.f);
    else if (name == "screen") L({-0.85f, -0.65f, 0.85f, -0.65f, 0.85f, 0.4f, -0.85f, 0.4f, -0.85f, -0.65f}, 1.4f), L({0.f, 0.4f, 0.f, 0.75f}, 1.4f), L({-0.42f, 0.78f, 0.42f, 0.78f}, 1.4f);
    else if (name == "gem") L({-0.46f, -0.64f, 0.46f, -0.64f, 0.86f, -0.14f, 0.f, 0.8f, -0.86f, -0.14f, -0.46f, -0.64f}, 1.2f), L({-0.86f, -0.14f, 0.86f, -0.14f}), L({-0.28f, -0.14f, 0.f, 0.72f, 0.28f, -0.14f});
    else if (name == "scissors") L({-0.5f, -0.82f, 0.3f, 0.36f}, 1.4f), L({0.5f, -0.82f, -0.3f, 0.36f}, 1.4f), O(-0.45f, 0.58f, 0.24f, 1.2f), O(0.45f, 0.58f, 0.24f, 1.2f);
    else if (name == "needle") L({-0.8f, 0.8f, -0.42f, 0.42f}, 0.7f), L({-0.42f, 0.42f, 0.4f, -0.4f}, 3.2f), L({0.3f, -0.72f, 0.72f, -0.3f}, 1.4f), L({0.5f, -0.5f, 0.82f, -0.82f}, 1.4f);
    else if (name == "dumbbell") {
        L({-0.5f, 0.f, 0.5f, 0.f}, 1.8f);
        for (const float s : {-1.f, 1.f}) L({s * 0.5f, -0.55f, s * 0.5f, 0.55f}, 2.4f), L({s * 0.8f, -0.32f, s * 0.8f, 0.32f}, 2.f);
    } else if (name == "fork") {
        L({-0.4f, -0.2f, -0.4f, 0.85f}, 1.6f), L({-0.66f, -0.85f, -0.66f, -0.36f, -0.4f, -0.15f, -0.14f, -0.36f, -0.14f, -0.85f}), L({-0.4f, -0.85f, -0.4f, -0.2f});
        L({0.42f, 0.f, 0.42f, 0.85f}, 1.6f), P({0.34f, -0.88f, 0.58f, -0.66f, 0.68f, -0.2f, 0.58f, 0.1f, 0.34f, 0.1f});
    } else if (name == "glass") P({-0.72f, -0.72f, 0.72f, -0.72f, 0.f, 0.12f}), L({0.f, 0.f, 0.f, 0.78f}, 1.2f), L({-0.42f, 0.8f, 0.42f, 0.8f}, 1.3f);
    else if (name == "cup") P({-0.52f, -0.4f, 0.52f, -0.4f, 0.36f, 0.86f, -0.36f, 0.86f}), L({-0.66f, -0.52f, 0.66f, -0.52f}, 1.6f), L({0.05f, -0.55f, 0.25f, -0.95f}, 1.1f);
    else if (name == "note") L({-0.3f, 0.55f, -0.3f, -0.62f, 0.62f, -0.8f, 0.62f, 0.38f}, 1.3f), L({-0.3f, -0.45f, 0.62f, -0.63f}, 1.6f), D(-0.5f, 0.58f, 0.25f), D(0.42f, 0.4f, 0.25f);
    else if (name == "ticket") L({-0.88f, -0.48f, 0.88f, -0.48f, 0.88f, -0.16f, 0.72f, 0.f, 0.88f, 0.16f, 0.88f, 0.48f, -0.88f, 0.48f, -0.88f, 0.16f, -0.72f, 0.f, -0.88f, -0.16f, -0.88f, -0.48f}, 1.2f), L({0.3f, -0.4f, 0.3f, -0.14f}), L({0.3f, 0.14f, 0.3f, 0.4f}), L({-0.45f, 0.f, 0.02f, 0.f}, 1.4f);
    else if (name == "trophy") {
        P({-0.46f, -0.8f, 0.46f, -0.8f, 0.4f, -0.12f, 0.16f, 0.2f, -0.16f, 0.2f, -0.4f, -0.12f}), L({0.f, 0.15f, 0.f, 0.62f}, 1.6f), L({-0.42f, 0.75f, 0.42f, 0.75f}, 2.f);
        L({-0.46f, -0.62f, -0.82f, -0.62f, -0.74f, -0.2f, -0.38f, -0.1f}), L({0.46f, -0.62f, 0.82f, -0.62f, 0.74f, -0.2f, 0.38f, -0.1f});
    } else if (name == "star") {  // a pentagon and five points: each convex
        float in[10], out[10];
        for (int k = 0; k < 5; ++k) {
            const float a = (-90.f + k * 72.f) * vhlaunchui::kRad, b = a + 36.f * vhlaunchui::kRad;
            out[2 * k] = std::cos(a) * 0.95f, out[2 * k + 1] = std::sin(a) * 0.95f + 0.05f, in[2 * k] = std::cos(b) * 0.4f, in[2 * k + 1] = std::sin(b) * 0.4f + 0.05f;
        }
        P({in[0], in[1], in[2], in[3], in[4], in[5], in[6], in[7], in[8], in[9]});
        for (int k = 0; k < 5; ++k) P({out[2 * k], out[2 * k + 1], in[2 * k], in[2 * k + 1], in[2 * ((k + 4) % 5)], in[2 * ((k + 4) % 5) + 1]});
    } else if (name == "church") L({0.f, -0.95f, 0.f, -0.42f}, 1.2f), L({-0.2f, -0.74f, 0.2f, -0.74f}, 1.2f), P({0.f, -0.45f, 0.62f, 0.1f, 0.62f, 0.85f, -0.62f, 0.85f, -0.62f, 0.1f});
    else if (name == "bed") L({-0.88f, -0.55f, -0.88f, 0.65f}, 1.5f), P({-0.88f, 0.08f, 0.88f, 0.08f, 0.88f, 0.4f, -0.88f, 0.4f}), L({0.88f, 0.1f, 0.88f, 0.65f}, 1.5f), P({-0.2f, -0.28f, 0.7f, -0.28f, 0.86f, -0.1f, 0.86f, 0.f, -0.2f, 0.f}), D(-0.52f, -0.18f, 0.2f);
    else if (name == "gear") {
        O(0.f, 0.f, 0.46f, 2.4f);
        for (int k = 0; k < 8; ++k) {
            const float a = k * 45.f * vhlaunchui::kRad;
            L({std::cos(a) * 0.62f, std::sin(a) * 0.62f, std::cos(a) * 0.86f, std::sin(a) * 0.86f}, 2.2f);
        }
    } else if (name == "bus" || name == "train") {
        const bool train = name == "train";
        L({-0.64f, -0.82f, 0.64f, -0.82f, 0.64f, 0.5f, -0.64f, 0.5f, -0.64f, -0.82f}, 1.5f), P({-0.64f, 0.f, 0.64f, 0.f, 0.64f, 0.5f, -0.64f, 0.5f});
        if (train) L({0.f, -0.8f, 0.f, 0.f}, 1.1f), L({-0.35f, 0.58f, -0.62f, 0.92f}, 1.3f), L({0.35f, 0.58f, 0.62f, 0.92f}, 1.3f);
        else D(-0.4f, 0.66f, 0.19f), D(0.4f, 0.66f, 0.19f), L({-0.86f, -0.45f, -0.86f, -0.1f}, 1.4f), L({0.86f, -0.45f, 0.86f, -0.1f}, 1.4f);
    } else if (name == "plane") {
        P({0.f, -0.95f, 0.14f, -0.7f, 0.14f, 0.75f, 0.f, 0.9f, -0.14f, 0.75f, -0.14f, -0.7f});
        for (const float s : {-1.f, 1.f}) P({s * 0.12f, -0.25f, s * 0.92f, 0.22f, s * 0.92f, 0.42f, s * 0.12f, 0.2f}), P({s * 0.1f, 0.52f, s * 0.42f, 0.74f, s * 0.42f, 0.88f, s * 0.1f, 0.78f});
    } else if (name == "helicopter") L({-0.72f, -0.62f, 0.72f, -0.62f}, 1.2f), L({0.f, -0.6f, 0.f, -0.3f}, 1.2f), P({-0.3f, -0.3f, 0.2f, -0.32f, 0.5f, 0.f, 0.46f, 0.32f, -0.3f, 0.32f, -0.44f, 0.f}), L({-0.4f, -0.02f, -0.95f, -0.12f}, 1.5f), L({-0.95f, -0.38f, -0.95f, 0.12f}), L({-0.45f, 0.62f, 0.6f, 0.62f}, 1.2f), L({-0.12f, 0.3f, -0.12f, 0.6f}), L({0.3f, 0.3f, 0.3f, 0.6f});
    else if (name == "boat") P({-0.9f, 0.3f, 0.9f, 0.3f, 0.55f, 0.8f, -0.6f, 0.8f}), P({0.06f, -0.9f, 0.7f, 0.12f, 0.06f, 0.12f}), P({-0.08f, -0.6f, -0.08f, 0.12f, -0.58f, 0.12f});
    else if (name == "signpost") L({0.f, -0.9f, 0.f, 0.9f}, 1.4f), P({-0.55f, -0.72f, 0.5f, -0.72f, 0.82f, -0.5f, 0.5f, -0.28f, -0.55f, -0.28f}), P({0.55f, -0.08f, 0.55f, 0.36f, -0.5f, 0.36f, -0.82f, 0.14f, -0.5f, -0.08f});
    else if (name == "mask") {
        P({-0.95f, -0.4f, 0.f, -0.3f, 0.f, 0.02f, -0.88f, -0.1f}), P({0.95f, -0.4f, 0.88f, -0.1f, 0.f, 0.02f, 0.f, -0.3f});
        P({-0.88f, -0.1f, -0.7f, -0.08f, -0.7f, 0.42f}), P({0.88f, -0.1f, 0.7f, -0.08f, 0.7f, 0.42f}), P({-0.12f, 0.f, 0.12f, 0.f, 0.22f, 0.36f, -0.22f, 0.36f});
        L({-0.7f, 0.4f, -0.2f, 0.32f}, 1.4f), L({0.7f, 0.4f, 0.2f, 0.32f}, 1.4f);
    } else if (name == "home") P({0.f, -0.85f, 0.92f, 0.02f, -0.92f, 0.02f}), P({-0.62f, 0.f, -0.18f, 0.f, -0.18f, 0.8f, -0.62f, 0.8f}), P({0.18f, 0.f, 0.62f, 0.f, 0.62f, 0.8f, 0.18f, 0.8f}), P({-0.2f, 0.f, 0.2f, 0.f, 0.2f, 0.28f, -0.2f, 0.28f});
    else if (name == "flag") L({-0.55f, -0.9f, -0.55f, 0.9f}, 1.6f), P({-0.5f, -0.85f, 0.8f, -0.42f, -0.5f, 0.05f});
    else O(0.f, -0.28f, 0.42f, 2.6f), P({-0.52f, -0.02f, 0.52f, -0.02f, 0.f, 0.9f});  // pin
    return true;
}

// With a PLATE (0xRRGGBBAA, alpha 0 for none) the symbol lies on a round plate of that colour with a dark rim, readable on every sky.
inline bool draw(const Canvas& c, std::string_view name, float cx, float cy, float size, uint32_t ink, uint32_t plate = 0) {
    if (find(name) < 0 || !c.poly || !std::isfinite(cx) || !std::isfinite(cy) || !(size > 0.f) || size > 0.5f) return false;
    if (!(plate & 0xFF)) return symbol(c, name, cx, cy, size, ink);
    vhlaunchui::disc(c, cx, cy, size * 0.5f, 0x0B0F1400u | ((plate & 0xFF) * 3 / 4));
    vhlaunchui::disc(c, cx, cy, size * 0.455f, plate);
    return symbol(c, name, cx, cy, size * 0.58f, ink);
}
}  // namespace vhplace
