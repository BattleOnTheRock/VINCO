// Weather, speedometer and navigation in the design of the other widgets, in every look (2026-12-25): the same card, the same inset, the same
// sizes of text, the same slim bars. Their boxes are as large as before, so a place and a size somebody chose still fit. What they looked like
// until then (the art of VINCO_Speedo.png, the round plate, the banner) stays a choice of each: Arrange widgets, click it, "As it looked before".
// Included by game_state.inc inside vhgs, after the drawing helpers. No game calls but the hour: who draws hands over what is shown.
void moreCard(float x, float y, float w, float h, uint32_t tone);  // more_widgets.inc
uint32_t trackColour();
void speedoLight(int which, float x, float y, float s, uint32_t c);  // speedo_extras.inc
void limitSign(float x, float y, float limitMs, float speed);
float unitPerMs();

namespace same {
constexpr float kAcross = 9.f / 16.f, kIn = 0.0075f;  // kIn: from the card's edge to what stands on it, a share of the width
constexpr uint32_t kText = 0xF2F5F8FF, kSoft = 0xAEB6C2FF, kMint = 0x7CF0B4FF, kAmber = 0xFFC45AFF, kRed = 0xFF6B6BFF, kBlue = 0x6FB7FFFF;
uint32_t tone(uint32_t c) { return pulse() && c == kMint ? kPulsePink : c; }
uint32_t accent() { return styled() ? accentNow() : kMint; }
// A filled shape round CX, CY: points from -0.5 to 0.5 of a square of S screen heights, exactly in this colour.
void unitPolygon(std::initializer_list<float> p, float cx, float cy, float s, uint32_t c) {
    float pts[2 * 8];
    const int n = std::min(static_cast<int>(p.size()) / 2, 8);
    if (n < 3 || !widgetPoly()) return;
    for (int i = 0; i < n; ++i) pts[i * 2] = xfX(cx + p.begin()[i * 2] * s * kAcross), pts[i * 2 + 1] = xfY(cy + p.begin()[i * 2 + 1] * s);
    widgetPoly()(pts, n, fade(c, g_style.op));
}

// ---- Weather ------------------------------------------------------------------------------------------------------------------
void weather(float x, float y, float w, float h, const WidgetText& t, const std::string& last) {
    moreCard(x, y, w, h, t.iconColour);
    const float left = x + kIn + 0.0010f, right = x + w - kIn;
    wText(t.icon.c_str(), left, y + 0.0075f, 0.0310f, t.iconColour, 0);
    wText(t.temp.c_str(), right, y + 0.0095f, 0.0290f, kText, 2);
    wText(t.sky.c_str(), left, y + 0.0475f, 0.0150f, kText, 0);
    if (!t.next.empty()) wText(t.next.c_str(), left, y + 0.0650f, 0.0120f, kSoft, 0);
    wRect(left, y + 0.0838f, right - left, 0.0010f, trackColour());
    wText(last.c_str(), left, y + 0.0885f, 0.0115f, kSoft, 0);
}

// ---- Speedometer ----------------------------------------------------------------------------------------------------------------
struct Dial {
    float speed = 0.f, share = 0.f, scale = 240.f;  // SHARE: of the scale, on its way
    float fuel = -1.f, repair = -1.f;               // 0 to 1, below 0: not known
    float limit = -1.f;                             // metres a second
    const char* unit = "";
    bool nos = false, nosOn = false, lights = false, engine = false, engineOff = false, tyre = false, brake = false, belt = false;
    std::string line;                               // cruise control or trip, one line in the gap of the ring
    uint32_t lineTone = 0;
    bool holds = false;                             // the line is a speed that is held
};
constexpr float kFrom = 225.f, kSweep = 270.f;
void dial(float x, float y, float w, float h, const Dial& d) {
    const bool light = g_style.design == D_GAME_LIGHT, over = d.limit > 0.f && d.speed > d.limit * unitPerMs() * 1.1f;
    moreCard(x, y, w, h, over ? kAmber : 0);
    const float cx = x + w / 2, cy = y + 0.0865f, outer = 0.0735f, inner = outer - 0.0062f, dim = light ? 0.9f : 1.f;
    // Half a degree is less than a pixel: a finer step would only have the ring painted again for nothing.
    const float share = std::round(std::clamp(d.share, 0.f, 1.f) * kSweep * 2.f) / (kSweep * 2.f);
    if (g_style.design == D_CLEAR) wArc(cx, cy, outer + 0.0011f, inner - 0.0011f, kFrom, kSweep, 0x00000070);
    wArc(cx, cy, outer, inner, kFrom, kSweep, light ? 0x2B283840 : 0xFFFFFF30);
    for (int i = 0; i <= 8; ++i) {  // eight parts of the scale, those you have reached are lit
        const float f = static_cast<float>(i) / 8.f;
        wArc(cx, cy, inner - 0.0030f, inner - 0.0078f, kFrom - kSweep * f + 0.7f, 1.4f, f <= share + 0.001f ? (light ? 0x2B2838FF : 0xFFFFFFD8) : light ? 0x2B283870 : 0xFFFFFF60);
    }
    if (share > 0.004f) {
        if (pulse()) pArc(cx, cy, outer, inner, kFrom, kSweep * share, kPulsePink, kPulseOrange);
        else wArc(cx, cy, outer, inner, kFrom, kSweep * share, accent());
    }
    char b[32];
    snprintf(b, sizeof b, "%.0f", d.speed);
    wText(b, cx, y + 0.0520f, 0.0500f, kText, 1);
    wText(d.unit, cx, y + 0.1090f, 0.0125f, kSoft, 1);
    snprintf(b, sizeof b, "%.0f", d.scale);
    const float foot = y + 0.1420f, side = 0.0355f;
    if (d.line.empty()) wText("0", cx - side, foot, 0.0100f, kSoft, 1), wText(b, cx + side, foot, 0.0100f, kSoft, 1);
    if (d.nos) {
        wRound(cx - 0.0110f, y + 0.0365f, 0.0220f, 0.0150f, 0.0045f, d.nosOn ? 0x4FA0FFFF : light ? 0x2B283830 : 0xFFFFFF28);
        wText("NOS", cx, y + 0.0377f, 0.0100f, d.nosOn && !light ? 0x0A1420FF : kText, 1);
    }
    if (!d.line.empty()) {
        const float size = 0.0115f, wide = std::min(vhfont::width(vhlang::tr(d.line), size) * kAcross + 0.0100f, w - 0.0060f), high = 0.0195f, top = y + 0.1390f;
        if (g_style.design != D_CLEAR) wRound(cx - wide / 2, top, wide, high, high / 2, d.holds ? fade(accent(), light ? 0.30f : 0.26f) : light ? 0xFFFFFF90 : 0x0A0E1590);
        wBeside(d.line, cx, top + high / 2 - size * 0.60f, size, d.lineTone, 1, w - 0.0100f);
    }
    // Fuel and car as the flight widget has engine and hull. In steps of half a percent: fuel falls in every frame, and less is no pixel.
    const float gap = 0.0080f, column = (w - 2 * kIn - gap) / 2;
    const struct { const char* name; float value, low; } bars[2] = {{"Fuel", d.fuel, 0.2f}, {"Car", d.repair, 0.3f}};
    for (int i = 0; i < 2; ++i) {
        if (bars[i].value < 0.f) continue;
        const float bx = x + kIn + static_cast<float>(i) * (column + gap);
        const bool low = bars[i].value < bars[i].low;
        snprintf(b, sizeof b, "%.0f %%", bars[i].value * 100.f);
        wBeside(bars[i].name, bx, y + 0.1735f, 0.0110f, kSoft, 0, vhwords::roomBeside(column, b, 0.0110f));
        wText(b, bx + column, y + 0.1735f, 0.0110f, low ? kRed : kText, 2);
        valueBar(glideKey(bars[i].name, 1), bx, y + 0.1925f, column, 0.0042f, std::round(bars[i].value * 200.f) / 200.f, low ? kRed : i == 0 && pulse() ? kPulseCyan : tone(kMint), trackColour());
    }
    // Warning lights in the corner at the top right, one below the other: only those that are on.
    const float size = 0.0150f * dim, lx = x + w - 0.0050f - size * kAcross;
    float ly = y + 0.0095f;
    const uint32_t red = light ? 0xC62828FF : 0xFF5A5AFF, amber = light ? 0xB26A00FF : 0xFFB347FF;
    const auto lamp = [&](bool on, int which, uint32_t c) { if (on) speedoLight(which, lx, ly, size, c), ly += size + 0.0040f; };
    if (d.lights) lamp(d.engine || d.engineOff, 0, d.engine ? red : amber), lamp(d.tyre, 1, amber), lamp(d.brake, 2, red), lamp(d.belt, 3, red);
    limitSign(x + 0.0045f, y + 0.0080f, d.limit, d.speed);
}

// ---- Navigation -------------------------------------------------------------------------------------------------------------------
struct Banner {
    int kind = 0, then = -1;        // of the turns, as NavTurnKind
    std::string big, line, time;    // the distance, what to do, how long yet
    std::string left;               // how far to the goal, where LINE does not say so (bare_looks.inc)
    float share = -1.f;             // how close the turn is, below 0: no bar
    bool dim = false, arrow = false;  // the route is still being found; no route: the arrow points at the goal
    float angle = 0.f, swell = 1.f;   // of that arrow, clockwise from up
};
// The turn as a line with a head, in a square of S screen heights round CX, CY. Nothing out of a picture, so it is there without one, too.
void turnSign(int kind, float cx, float cy, float s, uint32_t c) {
    const auto quad = [&](float x0, float y0, float x1, float y1, float half) {
        const float dx = x1 - x0, dy = y1 - y0, l = std::max(1e-4f, std::sqrt(dx * dx + dy * dy)), nx = -dy / l * half, ny = dx / l * half;
        unitPolygon({x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny}, cx, cy, s, c);
    };
    const auto head = [&](float hx, float hy, float ux, float uy) {
        unitPolygon({hx + ux * 0.27f, hy + uy * 0.27f, hx - uy * 0.23f, hy + ux * 0.23f, hx + uy * 0.23f, hy - ux * 0.23f}, cx, cy, s, c);
    };
    constexpr float t = 0.075f;
    if (kind == 8) {  // there: a flag
        quad(-0.24f, -0.42f, -0.24f, 0.44f, 0.05f);
        return unitPolygon({-0.19f, -0.42f, 0.36f, -0.22f, -0.19f, -0.02f}, cx, cy, s, c);
    }
    if (kind == 4) {  // back
        quad(0.20f, 0.42f, 0.20f, -0.20f, t), quad(0.255f, -0.24f, -0.255f, -0.24f, t), quad(-0.20f, -0.20f, -0.20f, 0.12f, t);
        return head(-0.20f, 0.12f, 0.f, 1.f);
    }
    static constexpr float kAngle[9] = {0.f, 38.f, 90.f, 135.f, 180.f, -38.f, -90.f, -135.f, 0.f};
    const float a = kAngle[std::clamp(kind, 0, 8)] * 0.0174533f, ux = std::sin(a), uy = -std::cos(a);
    const float bx = kind == 0 ? 0.f : ux > 0.f ? -0.16f : 0.16f, by = kind == 0 ? -0.16f : kind == 3 || kind == 7 ? -0.18f : -0.06f, reach = kind == 0 ? 0.f : 0.20f;
    quad(bx, 0.44f, bx, by - (kind == 0 ? 0.f : t), t);
    if (kind != 0) quad(bx, by, bx + ux * reach, by + uy * reach, t);
    head(bx + ux * reach, by + uy * reach, ux, uy);
}
void goalArrow(float angle, float cx, float cy, float s, uint32_t c) {  // ANGLE: clockwise from up
    const float a = angle * 0.0174533f, ca = std::cos(a), sa = std::sin(a);
    const auto at = [&](float u, float v) { return std::pair{u * ca - v * sa, u * sa + v * ca}; };
    const auto [ax, ay] = at(0.f, -0.44f);
    const auto [bx, by] = at(0.30f, 0.36f);
    const auto [ox, oy] = at(0.f, 0.18f);
    const auto [ex, ey] = at(-0.30f, 0.36f);
    unitPolygon({ax, ay, bx, by, ox, oy, ex, ey}, cx, cy, s, c);
}
void banner(float x, float y, float w, float h, const Banner& n) {
    const bool light = g_style.design == D_GAME_LIGHT;
    moreCard(x, y, w, h, tone(kMint));
    // The sign on a plate of its own, as the radio widget has its cover.
    const float in = 0.0085f, q = (h - 2 * in), qx = x + kIn, qw = q * kAcross, mx = qx + qw / 2, my = y + h / 2;
    if (pulse()) pRound(qx, y + in, qw, q, 0.010f, kPulsePink, kPulseOrange, false);
    else if (g_style.design != D_CLEAR) wRound(qx, y + in, qw, q, 0.0085f, slate() ? vhwlook::trackOf(slateNow()) : light ? 0x1597BEFF : g_style.design == D_GAME_DARK ? kGameCyan : 0xFFFFFF1E);
    const uint32_t sign = fade(light || pulse() ? 0xFFFFFFFF : g_style.design == D_GAME_DARK ? 0x101820FF : accent(), n.dim ? 0.55f : 1.f);
    if (n.arrow) goalArrow(n.angle, mx, my, q * 0.62f, sign);
    else turnSign(n.kind, mx, my, q * 0.74f * n.swell, sign);
    const float tx = qx + qw + 0.0080f, right = x + w - kIn;
    wText(n.big.c_str(), tx, y + 0.0070f, 0.0265f, kText, 0);
    if (n.then >= 0) {
        wText("then", right - 0.0135f, y + 0.0150f, 0.0110f, kSoft, 2);
        turnSign(n.then, right - 0.0055f, y + 0.0215f, 0.0190f, slate() ? slateColour(kText) : kText);
    } else if (!n.time.empty()) wText(n.time.c_str(), right, y + 0.0135f, 0.0140f, kText, 2);
    {  // a long sentence gets smaller, then shorter
        const std::string shown = vhlang::tr(n.line);
        const float most = (right - tx) / kAcross, wide = vhfont::width(shown, 0.0135f), size = 0.0135f * std::clamp(most / std::max(wide, 0.001f), 0.82f, 1.f);
        const vhlang::AsItIs plain;
        wText(vhfont::cut(shown, size, most * 1.005f).c_str(), tx, y + 0.0385f, size, kSoft, 0);
    }
    if (n.share >= 0.f) {  // it fills as the turn comes closer; in steps of a fifth of a pixel or so
        const float share = std::round(std::clamp(n.share, 0.f, 1.f) * 500.f) / 500.f;
        valueBar(glideKey("turn", 2), tx, y + h - 0.0165f, right - tx, 0.0042f, share, tone(kMint), trackColour());
    }
}
}  // namespace same
