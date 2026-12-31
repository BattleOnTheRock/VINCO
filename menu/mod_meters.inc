// The "Mod meters" widget (2026-12-21): up to six bars that Lua mods set with vh.meter (mod_meters.h), first of all
// hunger, thirst and rest from the built-in mod Needs. Same card, looks, size and opacity as the other widgets. Included
// by game_state.inc inside vhgs. Without a mod that sets a meter there is nothing on the screen.
// While the Status widget is on this one stays away: that one shows the same bars (reported 2026-12-21: hunger twice).
// 2026-12-24: off from the start. The status is the home of these values; a mod that sets some switches it on, once (interface.inc).
bool g_modMeters = false;  // the widget's switch; a mod's switch decides whether there is anything to show
constexpr float kModW = 0.128f, kModRow = 0.0255f, kModPad = 0.0060f;
std::size_t modMeterRows(bool preview) {
    const std::size_t n = vhmeter::all().size();
    return n ? std::min(n, vhmeter::kMost) : preview ? 3 : 0;
}
void modMetersBox(bool preview, float& x, float& y, float& w, float& h) {
    const float s = widgetScale(4);
    w = kModW * s;
    h = (kModPad * 2 + kModRow * static_cast<float>(std::max<std::size_t>(modMeterRows(preview), 1)) - 0.004f) * s;
    standAt(4, w, h, x, y);
}
// The small symbols, drawn as polygons in a square of S screen heights at X, Y (points 0..1).
void modMeterIcon(int icon, float x, float y, float s, uint32_t c) {
    const WidgetPolyFn poly = widgetPoly();
    if (!poly || icon == vhmeter::None) return;
    const auto shape = [&](std::initializer_list<float> p) {
        float pts[32];
        int n = 0;
        for (const float v : p) {
            if (n >= 32) break;
            pts[n] = n % 2 ? xfY(y) + xfL(s) * v : xfX(x) + xfL(s) * v * 9.f / 16.f;
            ++n;
        }
        poly(pts, n / 2, fade(styleColour(c), g_style.op));
    };
    if (icon == vhmeter::Food) {  // a burger: bun, filling, bun
        shape({0.06f, 0.44f, 0.12f, 0.26f, 0.28f, 0.14f, 0.50f, 0.10f, 0.72f, 0.14f, 0.88f, 0.26f, 0.94f, 0.44f});
        shape({0.03f, 0.52f, 0.97f, 0.52f, 0.97f, 0.63f, 0.03f, 0.63f});
        shape({0.07f, 0.71f, 0.93f, 0.71f, 0.90f, 0.84f, 0.80f, 0.90f, 0.20f, 0.90f, 0.10f, 0.84f});
    } else if (icon == vhmeter::Drink) {  // a drop
        shape({0.50f, 0.05f, 0.68f, 0.32f, 0.80f, 0.55f, 0.80f, 0.72f, 0.68f, 0.88f, 0.50f, 0.95f, 0.32f, 0.88f, 0.20f, 0.72f, 0.20f, 0.55f, 0.32f, 0.32f});
    } else {  // the moon: a crescent
        shape({0.58f, 0.06f, 0.42f, 0.24f, 0.36f, 0.46f, 0.46f, 0.64f, 0.66f, 0.74f, 0.92f, 0.72f, 0.80f, 0.86f, 0.62f, 0.94f,
               0.42f, 0.93f, 0.24f, 0.82f, 0.14f, 0.67f, 0.12f, 0.52f, 0.14f, 0.34f, 0.26f, 0.18f, 0.42f, 0.09f});
    }
}
void drawModMeters(bool preview) {
    const std::size_t rows = modMeterRows(preview);
    if (!rows || (!preview && (!g_modMeters || g_status || g_open || screen() || g_widgetsHidden || !playing()))) return;
    static const vhmeter::ModMeter kSample[3] = {{"", "", "Hunger", 0.72f, vhmeter::Food}, {"", "", "Thirst", 0.21f, vhmeter::Drink}, {"", "", "Rest", 0.55f, vhmeter::Sleep}};
    if (!appear(4, true)) return;
    float x, y, w, h;
    modMetersBox(preview, x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(4), 4);
    w = kModW; h = kModPad * 2 + kModRow * static_cast<float>(rows) - 0.004f;
    const auto& all = vhmeter::all();
    double total = 0.0;
    float least = 1.f;
    for (const vhmeter::ModMeter& m : all) least = std::min(least, m.value);
    if (modern()) md::card(x, y, w, h, least < 0.10f ? md::kBad : 0);
    else if (styled()) wCard(x, y, w, h, 0.012f);
    else wGlass(x, y, w, h, 0);  // wRound applies the opacity itself
    for (const vhmeter::ModMeter& m : all) { total += m.value; if (m.value < 0.25f) stir(4); }
    stirOn(4, 4, total, 0.02);
    for (std::size_t i = 0; i < rows; ++i) {
        const vhmeter::ModMeter& m = all.empty() ? kSample[i] : all[i];
        const float ry = y + kModPad + kModRow * static_cast<float>(i), in = 0.0065f;
        if (modern()) {
            md::row(x, ry, w, {m.label, m.value, m.icon, 0x7CF0B4FF, glideKey(m.label, 4)});
            continue;
        }
        const bool low = m.value < 0.25f, bad = m.value < 0.10f;
        // Very low: the symbol breathes, slow and soft (no blinking in the corner of the eye).
        const float breath = bad ? breathing(2400, 0.35f) : 1.f;
        const uint32_t tone = bad ? 0xFF6B6BFF : low ? 0xFFC45AFF : 0x7CF0B4FF;
        const float tx = m.icon ? in + 0.0125f : in;
        const uint32_t slot = glideKey(m.label, 4);
        const float is = 0.0165f * (1.f + 0.30f * lossOf(slot));
        modMeterIcon(m.icon, x + in - (is - 0.0165f) * 9.f / 32.f, ry + 0.0025f - (is - 0.0165f) / 2, is, fade(low ? tone : 0xDDE4ECFF, breath));
        char v[8];
        snprintf(v, sizeof(v), "%d", static_cast<int>(std::lround(m.value * 100.f)));
        wBeside(m.label, x + tx, ry - 0.0005f, 0.0125f, 0xF2F5F8FF, 0, vhwords::roomBeside(w - tx - in, v, 0.0125f));
        wText(v, x + w - in, ry - 0.0005f, 0.0125f, low ? tone : 0xAEB6C2FF, 2);
        valueBar(slot, x + tx, ry + 0.0172f, w - tx - in, 0.0045f, m.value, tone, g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : 0xFFFFFF26);
    }
}
