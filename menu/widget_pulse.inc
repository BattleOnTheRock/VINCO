// The "Pulse" look of the widgets (2026-12-22): deep glass that is a little lighter at the top, a fine rim that catches
// the light, blends from pink to orange, large narrow figures (Bahnschrift, part of Windows since 10). Included by
// game_state.inc inside vhgs, right before the bars. In here: the tools every widget uses; what only one widget needs
// stands with that widget.
constexpr uint32_t kPulsePink = 0xFF3E9AFF, kPulseOrange = 0xFF9A4DFF, kPulseViolet = 0x8B6BFFFF, kPulseCyan = 0x46D9EEFF;
bool pulse() { return g_style.design == D_PULSE; }
uint32_t blend(uint32_t a, uint32_t b, float t) { return shapecore::blend(a, b, t); }
uint32_t lighter(uint32_t c) { return blend(c, 0xFFFFFF00 | (c & 0xFF), 0.38f); }
// Points on the screen already; the colours get the widget's opacity here.
void pPoly(const float* p, int n, uint32_t a, uint32_t b, float x0, float y0, float x1, float y1) {
    a = fade(a, g_style.op), b = fade(b, g_style.op);
    vinco::draw::polygonBlend(p, n, a, b, x0, y0, x1, y1);
}
int roundPath(float* p, float x, float y, float w, float h, float ry, int steps) { return shapecore::roundPath(p, x, y, w, h, ry, steps); }
// A filled rectangle with round corners, blended from A to B: down, or to the right.
void pRound(float x, float y, float w, float h, float radius, uint32_t a, uint32_t b, bool toRight) {
    x = xfX(x), y = xfY(y), w = xfL(w), h = xfL(h);
    if (w <= 0.f || h <= 0.f) return;
    const float ry = std::min({xfL(radius), h / 2, w * 16.f / 9.f / 2});
    float p[128];
    const int steps = ry > 0.03f ? 16 : 8, n = roundPath(p, x, y, w, h, ry, steps);
    pPoly(p, n, a, b, x, y, toRight ? x + w : x, toRight ? y : y + h);
}
// wRound's large corners: 16 points each, on the screen already, the colour with its opacity.
bool roundLarge(float x, float y, float w, float h, float ry, uint32_t c) {
    float p[128];
    vinco::draw::polygonBlend(p, roundPath(p, x, y, w, h, ry, 16), c, c, x, y, x, y + h);
    return true;
}
// The fine rim: a closed strip along the edge, from A at the top to B at the bottom.
void pRim(float x, float y, float w, float h, float radius, float thick, uint32_t a, uint32_t b) {
    x = xfX(x), y = xfY(y), w = xfL(w), h = xfL(h);
    const float ry = std::min({xfL(radius), h / 2, w * 16.f / 9.f / 2}), tx = thick * 9.f / 16.f;
    if (w <= tx * 3 || h <= thick * 3) return;
    float outer[64], inner[64], p[128];
    const int n = roundPath(outer, x, y, w, h, ry, 7);
    roundPath(inner, x + tx, y + thick, w - 2 * tx, h - 2 * thick, std::max(ry - thick, 0.0001f), 7);
    int m = 0;
    for (int i = 0; i <= n; ++i) p[m++] = outer[(i % n) * 2], p[m++] = outer[(i % n) * 2 + 1];
    for (int i = n; i >= 0; --i) p[m++] = inner[(i % n) * 2], p[m++] = inner[(i % n) * 2 + 1];
    pPoly(p, m / 2, a, b, x, y, x, y + h);
}
// A piece of a ring (as wArc) whose colour runs from A at its start to B at its end.
void pArc(float cx, float cy, float outer, float inner, float from, float sweep, uint32_t a, uint32_t b) {
    if (sweep <= 0.2f) return;
    cx = xfX(cx), cy = xfY(cy), outer = xfL(outer), inner = xfL(inner);
    const int parts = std::max(1, static_cast<int>(std::ceil(sweep / 45.f)));
    for (int k = 0; k < parts; ++k) {
        const float lap = k && (a & 0xFF) == 0xFF ? 0.5f : 0.f;  // over the piece before it, so no seam shows
        const float a0 = from - sweep * static_cast<float>(k) / static_cast<float>(parts) + lap, step = (sweep / static_cast<float>(parts) + lap) / 15.f;
        float p[64];
        for (int i = 0; i < 16; ++i) {
            const float t = (a0 - step * static_cast<float>(i)) * 0.01745329f, ca = std::cos(t), sa = std::sin(t);
            p[i * 2] = cx + ca * outer * 9.f / 16.f, p[i * 2 + 1] = cy - sa * outer;
            p[62 - i * 2] = cx + ca * inner * 9.f / 16.f, p[63 - i * 2] = cy - sa * inner;
        }
        const float f0 = static_cast<float>(k) / static_cast<float>(parts), f1 = static_cast<float>(k + 1) / static_cast<float>(parts);
        pPoly(p, 32, blend(a, b, f0), blend(a, b, f1), p[0], p[1], p[30], p[31]);
    }
}
void pText(const char* s, float x, float y, float size, uint32_t c, int align, int weight) {
    c = fade(c, g_style.text);
    vinco::draw::text(s, xfX(x), xfY(y), vinco::draw::Look(xfL(size), c).at(align).font(VINCO_FONT_NARROW, weight));
}
// The card. TINT: the colour of what matters right now, a light from the left (0: none).
void pCard(float x, float y, float w, float h, float radius, uint32_t tint) {
    pRound(x - 0.0006f, y + 0.0012f, w + 0.0012f, h + 0.0012f, radius, 0x00000030, 0x00000058, false);
    pRound(x, y, w, h, radius, 0x221D3AC8, 0x090C16DC, false);
    if (tint) pRound(x, y, w, h, radius, fade(tint, 0.30f), tint & 0xFFFFFF00, true);
    pRim(x, y, w, h, radius, 0.0013f, 0xFFFFFF58, 0xFFFFFF0C);
}
// A bar: track, what was just lost, the filled part from A to B with a bright end.
void pBar(float x, float y, float w, float h, float frac, float trail, uint32_t a, uint32_t b) {
    pRound(x, y, w, h, h / 2, 0xFFFFFF14, 0xFFFFFF26, false);
    const float least = h * 9.f / 16.f;
    if (trail > frac + 0.004f) pRound(x, y, std::max(w * trail, least), h, h / 2, 0xFFFFFF50, 0xFFFFFFA0, true);
    if (frac <= 0.004f) return;
    const float fw = std::max(w * frac, least);
    pRound(x, y, fw, h, h / 2, a, b, true);
    const float gw = std::min(h * 2.2f * 9.f / 16.f, fw);
    pRound(x + fw - gw, y, gw, h, h / 2, 0xFFFFFF00, 0xFFFFFFC0, true);
}
// A ring with a value: track, what was just lost, the filled part.
void pRing(float cx, float cy, float outer, float inner, float frac, float trail, uint32_t a, uint32_t b) {
    wArc(cx, cy, outer, inner, 90.f, 360.f, 0xFFFFFF1E);
    if (trail > frac + 0.004f) wArc(cx, cy, outer, inner, 90.f - 360.f * frac, 360.f * (trail - frac), 0xFFFFFF90);
    if (frac > 0.01f) pArc(cx, cy, outer, inner, 90.f, 360.f * frac, a, b);
}
// One value as a bar or a ring, in every look. SLOT keeps its movement (widget_motion.inc): it glides, and what it just
// lost stays pale for a moment before it goes.
void valueBar(uint32_t slot, float x, float y, float w, float h, float value, uint32_t tone, uint32_t track) {
    const float v = glideBar(slot, value), t = trailOf(slot, v);
    if (pulse()) return pBar(x, y, w, h, v, t, tone, lighter(tone));
    if (slate()) return slateBar(x, y, w, h, v, t, tone);
    if (modern()) return md::barOf(x, y, w, h, v, t, vhwlook::modern::named(tone));
    if (g_style.design == D_CLEAR) wRect(x - 0.0005f, y - 0.0009f, w + 0.0010f, h + 0.0018f, 0x00000070);  // no card: an edge of its own
    wRect(x, y, w, h, track);
    if (t > v + 0.004f) wRect(x + w * v, y, w * (t - v), h, g_style.design == D_GAME_LIGHT ? 0x7A3B3BA0 : 0xFFFFFF98);
    if (v > 0.004f) wRect(x, y, w * v, h, tone);
}
void valueRing(uint32_t slot, float cx, float cy, float outer, float inner, float value, uint32_t tone, uint32_t track) {
    const float v = glideBar(slot, value), t = trailOf(slot, v);
    if (pulse()) return pRing(cx, cy, outer, inner, v, t, tone, lighter(tone));
    if (modern()) track = vhwlook::modern::kTrack, tone = vhwlook::modern::named(tone);
    wArc(cx, cy, outer, inner, 90.f, 360.f, track);
    if (t > v + 0.004f) wArc(cx, cy, outer, inner, 90.f - 360.f * v, 360.f * (t - v), g_style.design == D_GAME_LIGHT ? 0x7A3B3BA0 : 0xFFFFFF98);
    if (v > 0.01f) wArc(cx, cy, outer, inner, 90.f, 360.f * v, tone);
}
float lossOf(uint32_t slot) {  // 1 right after this value dropped, falling to 0: its symbol swells
    if (!motionFull()) return 0.f;
    for (const Glide& g : g_glides)
        if (g.key == slot && g.holdUntil > 450) return after(g.holdUntil - 450, 420.f);
    return 0.f;
}
