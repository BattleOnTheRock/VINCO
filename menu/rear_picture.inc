// ---- The reversing camera's small picture and its parking lines ------------------------------------------------------
// 2026-12-22, asked for: not the view that turns, but a screen with what a camera at the tail sees, and the usual lines.
//   the picture  the game renders one mirror a frame. Its glass (real_mirror.inc) hangs square in front of the view here, and
//                VINCOHook.dll gives the second camera a place at the tail of the car (mirrorView, hook/mirror.cpp)
//   the lines    drawn by the overlay on top of it. The camera is fixed to the car, so they stand still in the picture; only
//                the steered path moves. The same lines go over the whole screen when the view itself turns.
// Included by hud_widgets.inc after real_mirror.inc.
bool rearPicCovers() { return g_rearPic && g_rearPlace < 2; }
void rearPicBox(float& x, float& y, float& w, float& h) {
    constexpr float kWide[3] = {0.20f, 0.27f, 0.35f}, kMost[3] = {0.22f, 0.29f, 0.37f};
    const int size = std::clamp(g_rearSize, 0, 2);
    w = kWide[size], h = realMirrorShape() > 0.f ? std::max(w * realMirrorShape(), 0.030f) : w * 0.8f;
    if (h > kMost[size]) w *= kMost[size] / h, h = kMost[size];
    x = 0.5f - w / 2, y = 0.054f;
    if (g_rearPlace == 0) {
        float mx, my, mw, mh;
        mirrorBox(mx, my, mw, mh);
        x = std::clamp(mx + mw / 2 - w / 2, 0.f, 1.f - w), y = std::clamp(my, 0.f, 1.f - h);
    } else if (g_rearPlace == 2) y = 0.94f - h;
    else if (g_rearPlace == 3) x = 0.985f - w, y = 0.5f - h / 2;
}
// A ray from outside towards a point inside the car, both in its own frame and REACH apart: how far the body stands out from that
// point. 0: the ray met something else first, or nothing.
float rearProbe(const Vehicle& mine, const Vector3& from, const Vector3& to, float reach) {
    const vinco::viewing::Hit hit = vinco::viewing::ray(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, from),
                                                        ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, to), me());
    return hit.any && hit.thing == mine ? reach - hit.distance : 0.f;
}
void rearMeasure(const Vehicle& mine) {
    // where the car ends: one ray from behind against its own tail (a van is longer than a small car), one from the side
    const float tail = rearProbe(mine, vec(0.f, -9.f, 0.35f), vec(0.f, 0.f, 0.35f), 9.f);
    g_rearTail = tail > 0.f ? std::clamp(tail + 0.15f, 1.2f, 8.f) : 2.4f;
    const float half = rearProbe(mine, vec(4.f, -g_rearTail * 0.55f, 0.20f), vec(0.f, -g_rearTail * 0.55f, 0.20f), 4.f);
    g_rearHalf = half > 0.f ? std::clamp(half, 0.6f, 1.6f) : 0.95f;
    g_rearCurve = 0.f, g_rearGround = -0.55f;
}
// How the car turns: from its own motion, or while it stands from the key that is held. TURN: radians a second to the left.
void rearSteer(const Vehicle& mine, float turn, float speed) {
    if (std::fabs(speed) > 0.6f) g_rearCurve += (std::clamp(-turn / speed, -0.22f, 0.22f) - g_rearCurve) * 0.3f;
    else g_rearCurve += ((keyHeld('D') ? 0.15f : keyHeld('A') ? -0.15f : 0.f) - g_rearCurve) * 0.2f;
    if (!std::isfinite(g_rearCurve)) g_rearCurve = 0.f;
    const float high = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(mine, FALSE);  // its middle above the road
    if (high > 0.15f && high < 2.2f) g_rearGround += (-high - g_rearGround) * 0.2f;
}
// At the bumper, just under a metre above the road, looking down. ASPECT: the picture's width against its height.
void rearEyeSet(float aspect) {
    constexpr float down = 28.f * 0.0174533f;
    float tx = 1.60f, ty = tx / std::clamp(aspect, 0.4f, 6.f);
    if (ty > 0.95f) ty = 0.95f, tx = ty * aspect;
    if (ty < 0.45f) ty = 0.45f, tx = std::min(ty * aspect, 2.4f);
    g_rearEye = {{0.f, -(g_rearTail + 0.06f), g_rearGround + 0.95f}, {0.f, -std::cos(down), -std::sin(down)}, {0.f, -std::sin(down), std::cos(down)}, tx, ty};
}
void rearLinesDraw(float x, float y, float w, float h, bool mirrored, float op) {
    const WidgetPolyFn poly = widgetPoly();
    if (!g_rearLines || !poly || !(g_rearEye.tx > 0.05f)) return;
    using vhmirror::V3;
    const float ground = g_rearGround + 0.01f, end = -g_rearTail, half = g_rearHalf + 0.08f, axle = end * 0.55f;
    const auto strip = [&](const V3& a, const V3& b, float wide, uint32_t c) {  // a painted line on the road
        const float dx = b.x - a.x, dy = b.y - a.y, n = std::sqrt(dx * dx + dy * dy);
        if (n < 1e-4f) return;
        const float px = -dy / n * wide / 2, py = dx / n * wide / 2;
        const V3 q[4] = {{a.x - px, a.y - py, a.z}, {b.x - px, b.y - py, b.z}, {b.x + px, b.y + py, b.z}, {a.x + px, a.y + py, a.z}};
        float xy[20];
        const int count = vhmirror::seen(g_rearEye, q, mirrored, xy);
        for (int i = 0; i < count; ++i) xy[2 * i] = x + xy[2 * i] * w, xy[2 * i + 1] = y + xy[2 * i + 1] * h;
        if (count >= 3) poly(xy, count, fade(c, op));
    };
    if (g_rearLines == 2) {
        const float curve = std::round(g_rearCurve * 200.f) / 200.f;  // in small steps, so a straight car paints nothing anew
        constexpr float from = 0.25f, step = 0.375f;
        for (const float side : {-half, half})
            for (int i = 0; i < 10; ++i)
                strip(vhmirror::track(side, end, axle, curve, from + step * static_cast<float>(i), ground), vhmirror::track(side, end, axle, curve, from + step * static_cast<float>(i + 1), ground), 0.055f, 0x5CB8FFE6);
        strip(vhmirror::track(-half, end, axle, curve, 4.f, ground), vhmirror::track(half, end, axle, curve, 4.f, ground), 0.055f, 0x5CB8FFE6);
    }
    constexpr struct { float from, to; uint32_t colour; } kParts[3] = {{0.25f, 0.8f, 0xFF4438F0}, {0.8f, 2.f, 0xFFC83AF0}, {2.f, 4.f, 0x4CD97BF0}};
    for (const auto& part : kParts) {
        for (const float s : {-1.f, 1.f}) {
            strip({s * half, end - part.from, ground}, {s * half, end - part.to, ground}, 0.07f, part.colour);
            strip({s * (half - 0.035f), end - part.to, ground}, {s * (half - 0.45f), end - part.to, ground}, 0.07f, part.colour);  // how far it is to here
        }
    }
    strip({-half + 0.035f, end - 0.25f, ground}, {half - 0.035f, end - 0.25f, ground}, 0.07f, 0xFF4438F0);
}
void drawRear() {
    if (!rearOn() || g_open || g_widgetsHidden || screen() || !playing()) return;
    if (g_rearHandle >= 0) {  // the whole view turned: once it has arrived
        static int of = -1;
        static ULONGLONG since = 0;
        if (of != g_rearHandle) of = g_rearHandle, since = GetTickCount64();
        if (GetTickCount64() - since > (g_rearSoft ? 420u : 60u)) rearLinesDraw(0.f, 0.f, 1.f, 1.f, false, 0.8f);
        return;
    }
    if (!g_rm.pic || !g_rm.shown || !g_rm.glass.valid() || g_rm.own < 2) return;
    rearLinesDraw(g_rm.x, g_rm.y, g_rm.w, g_rm.h, true, 0.95f);
}
