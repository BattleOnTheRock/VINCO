// What the speedometer shows beside the speed, in every look (2026-12-22): the NOS badge, warning lights and the road's
// speed limit; and the dial of the Pulse look. Included by game_state.inc inside vhgs, right before drawSpeedo.

// Small lights as polygons in a square of S screen heights at X, Y (points 0 to 1). 0 engine, 1 tyre, 2 handbrake, 3 belt.
void speedoLight(int which, float x, float y, float s, uint32_t c) {
    const WidgetPolyFn poly = widgetPoly();
    if (!poly) return;
    const auto shape = [&](std::initializer_list<float> p) {
        float pts[40];
        int n = 0;
        for (const float v : p) {
            if (n >= 40) break;
            pts[n] = n % 2 ? xfY(y) + xfL(s) * v : xfX(x) + xfL(s) * v * 9.f / 16.f;
            ++n;
        }
        poly(pts, n / 2, fade(c, g_style.op));
    };
    const float cx = x + s * 9.f / 32.f, cy = y + s / 2;
    if (which == 0) {  // an engine block with its intake, shaft and fan
        shape({0.34f, 0.16f, 0.66f, 0.16f, 0.66f, 0.25f, 0.55f, 0.25f, 0.55f, 0.33f, 0.45f, 0.33f, 0.45f, 0.25f, 0.34f, 0.25f});
        shape({0.22f, 0.33f, 0.64f, 0.33f, 0.76f, 0.46f, 0.76f, 0.80f, 0.46f, 0.80f, 0.36f, 0.70f, 0.22f, 0.70f});
        shape({0.02f, 0.36f, 0.12f, 0.36f, 0.12f, 0.48f, 0.22f, 0.48f, 0.22f, 0.57f, 0.12f, 0.57f, 0.12f, 0.70f, 0.02f, 0.70f});
        shape({0.76f, 0.54f, 0.84f, 0.54f, 0.84f, 0.44f, 0.96f, 0.44f, 0.96f, 0.84f, 0.84f, 0.84f, 0.84f, 0.72f, 0.76f, 0.72f});
    } else if (which == 1) {  // a flat tyre from the front, with a mark in it
        shape({0.24f, 0.10f, 0.36f, 0.16f, 0.27f, 0.36f, 0.25f, 0.56f, 0.32f, 0.78f, 0.68f, 0.78f, 0.75f, 0.56f, 0.73f, 0.36f, 0.64f, 0.16f, 0.76f, 0.10f,
               0.86f, 0.32f, 0.88f, 0.58f, 0.80f, 0.88f, 0.20f, 0.88f, 0.12f, 0.58f, 0.14f, 0.32f});
        shape({0.45f, 0.18f, 0.55f, 0.18f, 0.53f, 0.52f, 0.47f, 0.52f});
        shape({0.45f, 0.59f, 0.55f, 0.59f, 0.55f, 0.69f, 0.45f, 0.69f});
    } else if (which == 3) {  // somebody in a seat, the strap across the chest left open
        wRound(cx - s * 0.13f * 9.f / 16.f, y + s * 0.03f, s * 0.26f * 9.f / 16.f, s * 0.26f, s * 0.13f, c);
        shape({0.28f, 0.36f, 0.60f, 0.36f, 0.20f, 0.76f, 0.20f, 0.48f});
        shape({0.70f, 0.40f, 0.80f, 0.50f, 0.80f, 0.94f, 0.20f, 0.94f, 0.20f, 0.90f});
    } else {
        wArc(cx, cy, s * 0.42f, s * 0.32f, 90.f, 360.f, c);
        wText("P", cx, cy - s * 0.41f, s * 0.60f, c, 1);
    }
}

// The road's limit as the plain white sign of an American road, in the corner the round dial leaves free. Over the limit
// (more than a tenth) its rim and number turn red and it swells for a moment.
void limitSign(float x, float y, float limitMs, float speed) {
    if (limitMs <= 0.f) return;
    const float raw = limitMs * unitPerMs();
    const int limit = static_cast<int>(std::lround(raw / 5.f)) * 5;  // the road's own mph number, or the nearest 5 kph
    const bool over = speed > static_cast<float>(limit) * 1.1f;
    static int shown = 0;
    static bool was = false;
    static ULONGLONG at = 0;
    if (!g_still && (limit != shown || (over && !was))) at = GetTickCount64();
    if (!g_still) shown = limit, was = over;
    const float grow = 1.f + 0.22f * after(at, 420.f), h = 0.0370f * grow, w = 0.0290f * grow * 9.f / 16.f;
    x -= (w - 0.0290f * 9.f / 16.f) / 2, y -= (h - 0.0370f) / 2;
    const uint32_t ink = over ? 0xD7263DFF : 0x14181FFF, face = 0xF4F6F8F2;
    const float t = 0.0014f, tx = t * 9.f / 16.f;
    wRound(x - tx * 0.6f, y - t * 0.6f, w + tx * 1.2f, h + t * 1.2f, 0.0058f, 0x00000060);
    wRound(x, y, w, h, 0.0052f, face);
    wRound(x + tx, y + t, w - 2 * tx, h - 2 * t, 0.0042f, ink);
    wRound(x + 2 * tx, y + 2 * t, w - 4 * tx, h - 4 * t, 0.0032f, face);
    const auto word = [&](const char* s, float ty, float size) {
        const uint32_t c = fade(ink, g_style.text);
        const int font = limit >= 100 ? VINCO_FONT_NARROWER : VINCO_FONT_NARROW;
        vinco::draw::text(s, xfX(x + w / 2), xfY(ty), vinco::draw::Look(xfL(size), c).centred().font(font, 700));
    };
    word("LIMIT", y + 0.0046f * grow, 0.0068f * grow);
    char b[8];
    snprintf(b, sizeof(b), "%d", limit);
    word(b, y + (limit >= 100 ? 0.0124f : 0.0112f) * grow, (limit >= 100 ? 0.0165f : 0.0185f) * grow);
}

void speedoExtras(float boxX, float boxY, float cx, float cy, float speed, int tex) {
    const SpeedoCar& car = g_speedoCar;
    // One row above the speed: the lights that are on, and the NOS badge between them.
    constexpr float D = 0.215f, k = D / vhspeedo::kDial, kx = k * 9.f / 16.f;
    const float wave = g_motion ? 0.72f + 0.28f * std::sin(static_cast<float>(GetTickCount64() % 1200) / 1200.f * 6.2831853f) : 1.f, s = 0.0150f, sw = s * 9.f / 16.f;
    const float rowY = cy - (pulse() ? 0.0605f : 0.0560f);
    int lights[2], n = 0;
    if (g_warnLights && (car.engine || car.engineOff)) lights[n++] = 0;
    if (g_warnLights && car.tyre) lights[n++] = 1;
    const auto draw = [&](int which, float x) {
        const bool light = g_style.design == D_GAME_LIGHT;
        const uint32_t red = light ? 0xC62828FF : 0xFF5A5AFF, amber = light ? 0xB26A00FF : 0xFFB347FF;
        speedoLight(which, x, rowY + 0.0009f, s, which == 0 && car.engine ? fade(red, wave) : which == 0 ? amber : fade(amber, wave));
    };
    if (car.nos) {
        const int* p = car.nosOn ? vhspeedo::kNosActive : vhspeedo::kNosFitted;
        const float bw = p[2] * kx, bh = p[3] * k;
        wImg(tex, cx - bw / 2, rowY, bw, bh, p[0], p[1], p[2], p[3], 1.f);
        wText("NOS", cx, rowY + bh * 0.5f - 0.0058f, 0.0095f, car.nosOn ? 0xFFFFFFFF : 0xAEB6C2FF, 1);
        if (n > 0) draw(lights[0], cx - bw / 2 - sw - 0.0010f);
        if (n > 1) draw(lights[1], cx + bw / 2 + 0.0010f);
    } else {
        const float gap = 0.0045f, all = sw * static_cast<float>(n) + gap * static_cast<float>(std::max(0, n - 1));
        for (int i = 0; i < n; ++i) draw(lights[i], cx - all / 2 + (sw + gap) * static_cast<float>(i));
    }
    if (g_warnLights && car.brake) speedoLight(2, cx - 0.0260f, cy + (pulse() ? 0.0195f : 0.0130f), 0.0145f, 0xFF5A5AFF);
    if (g_warnLights && g_beltOpen.now()) speedoLight(3, cx + 0.0260f - 0.0145f * 9.f / 16.f, cy + (pulse() ? 0.0195f : 0.0130f), 0.0145f, 0xFF5A5AFF);  // a mod says so
    limitSign(boxX, boxY, car.limit, speed);
}

// ---- The dial of the Pulse look ------------------------------------------------------------------------------------
uint32_t dialColour(float f) {  // along the scale: cyan, violet, pink, orange - a sunset over the water
    if (f < 0.34f) return blend(kPulseCyan, kPulseViolet, f / 0.34f);
    if (f < 0.68f) return blend(kPulseViolet, kPulsePink, (f - 0.34f) / 0.34f);
    return blend(kPulsePink, kPulseOrange, (f - 0.68f) / 0.32f);
}
void pulseDial(float cx, float cy, float speed, float share, float fuel, float repair) {
    constexpr float D = 0.215f, Dw = D * 9.f / 16.f, from = vhspeedo::kMainFrom, sweep = vhspeedo::kMainSweep;
    pRound(cx - Dw / 2, cy - D / 2 + 0.0015f, Dw, D, D / 2, 0x00000038, 0x00000060, false);
    pRound(cx - Dw / 2, cy - D / 2, Dw, D, D / 2, 0x241E3EC4, 0x080B14E2, false);
    pArc(cx, cy, D * 0.5f, D * 0.5f - 0.0013f, 180.f, 180.f, 0xFFFFFF18, 0xFFFFFF18);
    pArc(cx, cy, D * 0.5f, D * 0.5f - 0.0013f, 350.f, 160.f, 0xFFFFFF10, 0xFFFFFF10);
    const float outer = D * 0.466f, inner = D * 0.420f, tickOut = D * 0.405f;
    wArc(cx, cy, outer, inner, from, sweep, 0xFFFFFF1A);
    // Ticks and numbers; the part driven through is lit, the last eighth of the scale is red.
    for (int i = 0; i <= 24; ++i) {
        const float f = static_cast<float>(i) / 24.f;
        const bool main = i % 3 == 0, lit = f <= share + 0.002f, hot = f > 0.874f;
        const float half = main ? 0.55f : 0.32f, len = D * (main ? 0.030f : 0.016f);
        wArc(cx, cy, tickOut, tickOut - len, from - sweep * f + half, half * 2, lit ? 0xFFFFFFE8 : hot ? 0xFF5A6BA0 : main ? 0xFFFFFF70 : 0xFFFFFF38);
        if (!main) continue;
        const float a = (from - sweep * f) * 0.01745329f, rr = D * 0.322f;
        char n[8];
        snprintf(n, sizeof(n), "%.0f", g_speedoCar.scale * f);
        pText(n, cx + std::cos(a) * rr * 9.f / 16.f, cy - std::sin(a) * rr - 0.0066f, 0.0110f, lit ? 0xF6F7FBFF : hot ? 0xFF8A96FF : 0x8F97A8FF, 1, 600);
    }
    if (share > 0.004f) {
        for (int i = 0; i < 6; ++i) {  // six blended pieces; the ones not reached are left out
            const float f0 = static_cast<float>(i) / 6.f, f1 = std::min(share, static_cast<float>(i + 1) / 6.f);
            if (f1 <= f0) break;
            const float lap = i ? 0.4f : 0.f;
            pArc(cx, cy, outer, inner, from - sweep * f0 + lap, sweep * (f1 - f0) + lap, dialColour(f0), dialColour(f1));
        }
        const float head = from - sweep * share, back = std::min(26.f, sweep * share);  // the light at the tip
        pArc(cx, cy, outer + 0.0042f, inner - 0.0042f, head + back, back, dialColour(share) & 0xFFFFFF00, fade(dialColour(share), 0.42f));
        wArc(cx, cy, outer + 0.0016f, inner - 0.0016f, head + 1.0f, 2.0f, 0xFFFFFFFF);
    }
    // Fuel on the left, the car's state on the right, in the gap at the bottom.
    const auto small = [&](float a0, float a1, float f, bool warn, uint32_t c) {
        const float in = inner + 0.0030f, b = a0 + (a1 - a0) * std::clamp(f, 0.f, 1.f);
        wArc(cx, cy, outer, in, std::max(a0, a1), std::fabs(a1 - a0), 0xFFFFFF1A);
        if (f <= 0.02f) return;
        const uint32_t tone = warn ? 0xFF5A5AFF : c, end = lighter(tone);
        pArc(cx, cy, outer, in, std::max(a0, b), std::fabs(b - a0), a0 > a1 ? tone : end, a0 > a1 ? end : tone);
    };
    char b[24];
    if (fuel >= 0.f) {
        small(264.f, 216.f, fuel, g_speedoCar.fuel < 0.2f, kPulseCyan);
        snprintf(b, sizeof(b), "FUEL %.0f%%", g_speedoCar.fuel * 100.f);
        pText(b, cx - Dw * 0.165f, cy + D * 0.302f, 0.0092f, g_speedoCar.fuel < 0.2f ? 0xFF7A7AFF : 0xA9B1C2FF, 1, 600);
    }
    if (repair >= 0.f) {
        small(276.f, 324.f, repair, g_speedoCar.repair < 0.3f, 0x4FF0C0FF);
        snprintf(b, sizeof(b), "CAR %.0f%%", g_speedoCar.repair * 100.f);
        pText(b, cx + Dw * 0.165f, cy + D * 0.302f, 0.0092f, g_speedoCar.repair < 0.3f ? 0xFF7A7AFF : 0xA9B1C2FF, 1, 600);
    }
    snprintf(b, sizeof(b), "%.0f", speed);
    pText(b, cx, cy - 0.0440f, 0.0600f, 0xFFFFFFFF, 1, 600);
    pText(unitName(), cx, cy + 0.0205f, 0.0120f, 0xFF9AC4FF, 1, 600);
}
