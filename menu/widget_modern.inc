// The look "Modern" of the displays (2026-12-31): night blue and cyan, a fine rim, larger numbers and signs for the values. The owner saw it as a
// picture first and chose it as it is. In here: what all of them draw with; the displays themselves stand in modern_widgets.inc, colours and
// rules in widget_looks.h and widget_base.h. Included by game_state.inc inside vhgs, right after widget_slate.inc, with whose tools it draws.
// The parts that have no drawing of their own (the other status layouts, the simple line of the speedometer, the navigation's bar and card) take
// its colours, card, words and bars through wText, wRect, wCard, wBar, valueBar and valueRing, as they do with the other looks.
bool modern() { return g_style.design == D_MODERN; }
namespace md {
using vhwlook::modern::kText, vhwlook::modern::kQuiet, vhwlook::modern::kAccent, vhwlook::modern::kGood, vhwlook::modern::kWarn, vhwlook::modern::kBad, vhwlook::modern::kInfo, vhwlook::modern::kLine,
      vhwlook::modern::kMoon, vhwlook::modern::kTrack, vhwlook::modern::kPlate, vhwlook::modern::kNight, vhwlook::modern::kChase, vhwlook::modern::named, vhwlook::modern::valueTone, vhwlook::modern::ground;
constexpr float kAcross = 9.f / 16.f;
bool strong() { return vhtheme::mode() == vhtheme::HIGH_CONTRAST; }
uint32_t groundNow() { return ground(daylight(), strong()); }
constexpr uint32_t plate(uint32_t alpha) { return (kPlate & 0xFFFFFF00u) | alpha; }

// ---- Words
// The soft edge is one darker copy below, and only for small words: four round every word, as in Slate, made two and a half times the calls of
// the VINCO look (counted on 2026-12-31: 312 against 125 at the wheel; so it is about one and a half times).
void put(const char* s, float x, float y, float size, uint32_t c, int align) {
    if (strong() && c >> 8 == kQuiet >> 8) c = (kText & 0xFFFFFF00u) | (c & 0xFFu);
    if (size < vhwbase::kSmall && vhwbase::bright(c)) {
        const float o = std::max(xfL(size) * 0.055f, 0.00095f);
        vinco::draw::text(s, xfX(x) + o * kAcross, xfY(y) + o, xfL(size), fade(0x000000A8, g_style.text * static_cast<float>(c & 0xFFu) / 255.f), align);
    }
    vinco::draw::text(s, xfX(x), xfY(y), xfL(size), fade(c, g_style.text), align);
}
void word(const char* s, float x, float y, float size, uint32_t c, int align) {  // never too small to be read
    const vhwbase::Line is = vhwbase::readable(y, size);
    put(s, x, is.y, is.size, c, align);
}
float wide(const std::string& shown, float size) { return vhfont::width(shown, size) * kAcross; }
// SHOWN, in the player's language already, in ROOM: smaller first, then shorter. Gives back how wide it became.
float fitShown(const std::string& shown, float x, float y, float size, float room, uint32_t c, int align = 0) {
    if (room <= 0.f || shown.empty()) return 0.f;
    const vhwbase::Line at = vhwbase::readable(y, size);
    const float is = wide(shown, at.size), small = vhwbase::fitted(at.size, is, room);
    const vhlang::AsItIs plain;
    put(vhfont::cut(shown, small * kAcross, room * 1.004f).c_str(), x, at.y + (at.size - small) * 0.6f, small, c, align);
    return std::min(room, is * small / at.size);
}
float fit(const std::string& english, float x, float y, float size, float room, uint32_t c, int align = 0) { return fitShown(vhlang::tr(english), x, y, size, room, c, align); }
// A number that does not move sideways while it changes: a 1 gets the room of the other digits. Gives back its width.
float number(const std::string& english, float x, float y, float size, uint32_t c, int align = 0) {
    float all = 0.f;
    const std::string shown = vhlang::tr(english);
    const auto pieces = vhwbase::piecesOf(shown, size * kAcross, [](const std::string& s, float is) { return vhfont::width(s, is); }, &all);
    const float from = x - all * (align == 2 ? 1.f : align == 1 ? 0.5f : 0.f);
    const vhlang::AsItIs plain;
    for (const vhwbase::Piece& p : pieces) word(p.text.c_str(), from + p.at + (p.one ? p.wide / 2 : 0.f), y, size, c, p.one ? 1 : 0);
    return all;
}
std::string still(std::string s) { return std::replace(s.begin(), s.end(), '1', '0'), s; }  // as wide as the number can become
std::string percent(float share) { return std::to_string(static_cast<int>(std::lround(share * 100.f))) + " %"; }

// ---- Shapes
void disc(float cx, float cy, float r, uint32_t c) { wRound(cx - r * kAcross, cy - r, 2 * r * kAcross, 2 * r, r, c); }
void shape(const float* p, int points, float x, float y, float s, uint32_t c) {  // points from 0 to 1 in a square of S screen heights
    float xy[2 * VINCO_MOST_CORNERS];
    if (points < VINCO_FEWEST_CORNERS || points > VINCO_MOST_CORNERS || !widgetPoly()) return;
    for (int i = 0; i < points; ++i) xy[i * 2] = xfX(x) + xfL(s) * p[i * 2] * kAcross, xy[i * 2 + 1] = xfY(y) + xfL(s) * p[i * 2 + 1];
    widgetPoly()(xy, points, fade(c, g_style.op));
}
void shape(std::initializer_list<float> p, float x, float y, float s, uint32_t c) { shape(p.begin(), static_cast<int>(p.size()) / 2, x, y, s, c); }
void line(float x, float y, float w) { wRect(x, y, w, 0.0010f, fade(kLine, 0.8f)); }
// The card. TONE: what has to be heeded now colours its rim, 0: nothing. TONE2: a second one at its foot.
void card(float x, float y, float w, float h, uint32_t tone = 0, uint32_t tone2 = 0) {
    wRound(x - 0.0006f, y + 0.0010f, w + 0.0012f, h + 0.0016f, 0.0125f, 0x00000038);
    wRound(x, y, w, h, 0.0115f, groundNow());
    const float more = strong() ? 1.8f : 1.f;
    pRim(x, y, w, h, 0.0115f, 0.0013f, tone ? fade(tone, 0.95f) : fade(kAccent, 0.55f * more), tone2 ? fade(tone2, 0.95f) : tone ? fade(tone, 0.45f * more) : fade(strong() ? kAccent : kLine, 0.75f));
    if (!widgetPoly()) return;
    const float a = x + 0.0095f, b = a + 0.0125f, low = y + 0.0026f;  // the small slanted tab at its top
    const float p[8] = {xfX(a + 0.0009f), xfY(y), xfX(b + 0.0009f), xfY(y), xfX(b - 0.0003f), xfY(low), xfX(a - 0.0003f), xfY(low)};
    widgetPoly()(p, 4, fade(tone ? tone : kAccent, g_style.op));
}
// What the other looks call their card. Mint is the colour of all is well, and the rim is cyan then.
void cardOf(float x, float y, float w, float h, uint32_t tint) { card(x, y, w, h, tint && tint >> 8 != 0x7CF0B4 && tint >> 8 != kAccent >> 8 ? named(tint) : 0); }
// A bar: round ends, darker where it begins; what was just lost stays pale for a moment. VALUE and TRAIL as they glide.
void barOf(float x, float y, float w, float h, float value, float trail, uint32_t tone) {
    const float least = h * kAcross;
    wRound(x, y, w, h, h / 2, strong() ? 0xF2F6FA60 : kTrack);
    if (trail > value + 0.004f) wRound(x, y, std::max(w * trail, least), h, h / 2, fade(kText, 0.55f));
    if (value > 0.004f) pRound(x, y, std::max(w * value, least), h, h / 2, shapecore::blend(tone, (kNight & 0xFFFFFF00u) | (tone & 0xFFu), 0.28f), tone, true);
}
void bar(uint32_t slot, float x, float y, float w, float h, float value, uint32_t tone) {
    const float v = glideBar(slot, value);
    barOf(x, y, w, h, v, trailOf(slot, v), tone);
}

// ---- Signs the other looks have not
void sun(float x, float y, float s, uint32_t c) {
    disc(x + s * kAcross / 2, y + s / 2, s / 4, c);
    for (int i = 0; i < 8; ++i) {
        const float a = static_cast<float>(i) * 0.7853982f, q = std::cos(a), z = std::sin(a);
        shape({0.5f + q * 0.34f - z * 0.04f, 0.5f + z * 0.34f + q * 0.04f, 0.5f + q * 0.49f - z * 0.03f, 0.5f + z * 0.49f + q * 0.03f, 0.5f + q * 0.49f + z * 0.03f, 0.5f + z * 0.49f - q * 0.03f,
               0.5f + q * 0.34f + z * 0.04f, 0.5f + z * 0.34f - q * 0.04f}, x, y, s, c);
    }
}
void moon(float x, float y, float s, uint32_t c) {
    shape({0.58f, 0.06f, 0.42f, 0.24f, 0.36f, 0.46f, 0.46f, 0.64f, 0.66f, 0.74f, 0.92f, 0.72f, 0.80f, 0.86f, 0.62f, 0.94f, 0.42f, 0.93f, 0.24f, 0.82f, 0.14f, 0.67f, 0.12f, 0.52f, 0.14f, 0.34f, 0.26f, 0.18f,
           0.42f, 0.09f}, x, y, s, c);
}
void cloud(float x, float y, float s, uint32_t c) {
    disc(x + s * kAcross * 0.30f, y + s * 0.60f, s * 0.20f, c), disc(x + s * kAcross * 0.52f, y + s * 0.44f, s * 0.26f, c), disc(x + s * kAcross * 0.74f, y + s * 0.60f, s * 0.19f, c);
    wRound(x + s * kAcross * 0.28f, y + s * 0.60f, s * kAcross * 0.48f, s * 0.20f, s * 0.10f, c);
}
// The sky in a square of S screen heights. KIND: vinco::skies, below 0: not known.
void sky(int kind, bool night, float x, float y, float s) {
    const auto light = [&](float lx, float ly, float ls) { night ? moon(lx, ly, ls, kMoon) : sun(lx, ly, ls, kWarn); };
    const auto drops = [&](std::initializer_list<float> at) { for (const float a : at) shape({a, 0.78f, a + 0.05f, 0.78f, a - 0.03f, 1.04f, a - 0.08f, 1.04f}, x, y, s, kInfo); };
    const auto lines = [&](uint32_t c) {  // three of them, each begins elsewhere
        const struct { float from, to, y; } all[] = {{0.12f, 0.80f, 0.26f}, {0.24f, 0.96f, 0.48f}, {0.06f, 0.70f, 0.70f}};
        for (const auto& l : all) wRound(x + s * kAcross * l.from, y + s * l.y, s * kAcross * (l.to - l.from), s * 0.095f, s * 0.047f, c);
    };
    const float high = y - s * 0.10f;
    switch (kind) {
        case CLEAR: return light(x, y, s);
        case PARTLY: return light(x + s * kAcross * 0.28f, y - s * 0.08f, s * 0.74f), cloud(x - s * kAcross * 0.04f, y + s * 0.14f, s * 0.92f, kText);
        case HAZE: case FOG: return lines(kQuiet);
        case SAND: return lines(kWarn);
        case SUNSHOWER: return light(x + s * kAcross * 0.32f, y - s * 0.16f, s * 0.70f), cloud(x, high, s, kText), drops({0.30f, 0.50f, 0.70f});
        case DRIZZLE: return cloud(x, high, s, kQuiet), drops({0.38f, 0.62f});
        case RAIN: return cloud(x, high, s, kQuiet), drops({0.30f, 0.50f, 0.70f});
        case HEAVY: return cloud(x, high, s, kQuiet), drops({0.24f, 0.38f, 0.52f, 0.66f, 0.80f});
        case STORM: return cloud(x, high, s, kQuiet), shape({0.55f, 0.50f, 0.30f, 0.84f, 0.47f, 0.84f, 0.40f, 1.12f, 0.70f, 0.72f, 0.52f, 0.72f}, x, y, s, kWarn);
        case HAIL:
            cloud(x, high, s, kQuiet);
            for (const float a : {0.28f, 0.50f, 0.72f}) disc(x + s * kAcross * a, y + s * (a == 0.50f ? 1.00f : 0.88f), s * 0.055f, kText);
            return;
        case HURRICANE: {
            const float cx = x + s * kAcross / 2, cy = y + s / 2;
            disc(cx, cy, s * 0.10f, kInfo), wArc(cx, cy, s * 0.30f, s * 0.20f, 0.f, 230.f, kInfo), wArc(cx, cy, s * 0.48f, s * 0.38f, 180.f, 200.f, kInfo);
            return;
        }
        default: return cloud(x, y, s, kQuiet);
    }
}
void pump(float x, float y, float s, uint32_t c) {
    shape({0.10f, 0.08f, 0.58f, 0.08f, 0.58f, 0.92f, 0.10f, 0.92f}, x, y, s, c);
    shape({0.64f, 0.22f, 0.74f, 0.14f, 0.92f, 0.34f, 0.92f, 0.76f, 0.84f, 0.84f, 0.74f, 0.80f, 0.70f, 0.62f, 0.64f, 0.60f, 0.64f, 0.50f, 0.78f, 0.52f, 0.80f, 0.72f, 0.84f, 0.72f, 0.84f, 0.38f}, x, y, s, c);
}
void wallet(float x, float y, float s, uint32_t c) {
    shape({0.06f, 0.24f, 0.80f, 0.14f, 0.80f, 0.24f, 0.94f, 0.24f, 0.94f, 0.44f, 0.62f, 0.44f, 0.56f, 0.56f, 0.62f, 0.68f, 0.94f, 0.68f, 0.94f, 0.88f, 0.06f, 0.88f}, x, y, s, c);
}
void bank(float x, float y, float s, uint32_t c) {
    shape({0.50f, 0.06f, 0.96f, 0.32f, 0.04f, 0.32f}, x, y, s, c);
    for (const float a : {0.12f, 0.43f, 0.74f}) shape({a, 0.40f, a + 0.14f, 0.40f, a + 0.14f, 0.74f, a, 0.74f}, x, y, s, c);
    shape({0.04f, 0.80f, 0.96f, 0.80f, 0.96f, 0.92f, 0.04f, 0.92f}, x, y, s, c);
}
void bag(float x, float y, float s, uint32_t c) {
    shape({0.12f, 0.34f, 0.88f, 0.34f, 0.80f, 0.92f, 0.20f, 0.92f}, x, y, s, c);
    shape({0.30f, 0.30f, 0.34f, 0.12f, 0.66f, 0.12f, 0.70f, 0.30f, 0.60f, 0.30f, 0.58f, 0.22f, 0.42f, 0.22f, 0.40f, 0.30f}, x, y, s, c);
}
// A star that is full from its foot up to SHARE.
void starTo(float cx, float cy, float s, float share, uint32_t c) {
    static constexpr float kStar[20] = {0.50f, 0.04f, 0.62f, 0.36f, 0.96f, 0.38f, 0.69f, 0.60f, 0.79f, 0.94f, 0.50f, 0.74f, 0.21f, 0.94f, 0.31f, 0.60f, 0.04f, 0.38f, 0.38f, 0.36f};
    float part[2 * 22];
    if (const int n = vhwbase::below(kStar, 10, 1.f - std::clamp(share, 0.f, 1.f), part)) shape(part, n, cx - s * kAcross / 2, cy - s / 2, s, c);
}
}  // namespace md
