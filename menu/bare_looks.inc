// Displays without a card (2026-12-26, in testing): the navigation as a bar at the top or as a small card, and the trip computer. The player's
// word: the ground must not cover the game. So words and signs stand on the game itself with a soft dark edge, in every design; of the design
// they take the colour and, but for "No background", a breath of shade that runs out to all sides. Included by game_state.inc inside vhgs,
// right after widget_same.inc. No game calls: who draws hands over what is shown.
namespace bare {
using same::kAcross;
constexpr uint32_t kInk = 0xFFFFFFFF, kQuiet = 0xEFF3F8FF;
uint32_t accent() { return slate() ? vhslate::kMint << 8 | 0xFFu : g_style.design == D_VINCO ? same::kMint : g_style.design == D_GAME_LIGHT ? kGameCyan : accentNow(); }  // on the game, never on a pale card
float wide(const std::string& s, float size) { return vhfont::width(vhlang::tr(s), size) * kAcross; }
// White words with a soft dark edge: close round them, wider and paler round that, and below large ones a little more.
void text(const std::string& s, float x, float y, float size, uint32_t c, int align) {
    const float o = std::max(xfL(size) * 0.042f, 0.00095f), k = g_style.text;  // never less than a pixel
    const auto put = [&](float dx, float dy, uint32_t tone) { vinco::draw::text(s.c_str(), xfX(x) + dx * o * kAcross, xfY(y) + dy * o, xfL(size), fade(tone, k), align); };
    const bool tiny = size < 0.020f;  // thin letters get lost on gravel first: a stronger edge
    const uint32_t wide = tiny ? 0x00000058 : 0x00000038, close = tiny ? 0x000000B0 : 0x00000080;
    for (const float d : {-2.2f, 2.2f}) put(d, 0.f, wide), put(0.f, d, wide);
    if (!tiny) put(0.f, 3.2f, 0x00000030);
    for (const float d : {-1.f, 1.f}) put(d, -1.f, close), put(d, 1.f, close);
    put(0.f, 0.f, c);
}
// As wide as MOST: a long sentence gets smaller, then shorter.
void fitted(const std::string& s, float x, float y, float size, float most, uint32_t c) {
    const std::string shown = vhlang::tr(s);
    const float room = most / kAcross, is = size * std::clamp(room / std::max(vhfont::width(shown, size), 0.001f), 0.82f, 1.f);
    const vhlang::AsItIs plain;
    text(vhfont::cut(shown, is, room * 1.005f), x, y + (size - is) * 0.6f, is, c, 0);
}
template <class Draw> void edged(float s, Draw draw) {  // DRAW(dx, dy, the edge's colour or 0): a sign and its edge
    const float o = std::max(s * 0.030f, 0.00095f);
    for (const float d : {-2.2f, 2.2f}) draw(d * o * kAcross, 0.f, 0x00000028), draw(0.f, d * o, 0x00000028);
    for (const float d : {-1.f, 1.f}) draw(d * o * kAcross, -o, 0x00000060), draw(d * o * kAcross, o, 0x00000060);
    draw(0.f, 0.f, 0);
}
void sign(const same::Banner& n, float cx, float cy, float s, uint32_t c) {
    edged(s, [&](float dx, float dy, uint32_t edge) {
        const uint32_t tone = edge ? edge : c;
        if (n.arrow) same::goalArrow(n.angle, cx + dx, cy + dy, s * 0.84f, tone);
        else same::turnSign(n.kind, cx + dx, cy + dy, s * n.swell, tone);
    });
}
void thenSign(int kind, float cx, float cy, float s, uint32_t c) {
    edged(s, [&](float dx, float dy, uint32_t edge) { same::turnSign(kind, cx + dx, cy + dy, s, edge ? edge : c); });
}
void line(const char* key, float x, float y, float w, float h, float share) {  // how close the turn is
    share = std::round(glideBar(glideKey(key, 2), std::clamp(share, 0.f, 1.f)) * 500.f) / 500.f;
    wRound(x - 0.0006f, y - 0.0011f, w + 0.0012f, h + 0.0022f, h / 2 + 0.0011f, 0x00000060);
    wRound(x, y, w, h, h / 2, 0xFFFFFF50);
    if (share > 0.004f) wRound(x, y, std::max(w * share, h * kAcross), h, h / 2, accent());
}
// The shade: a tenth of black behind the words, running out all round. Thin layers, each smaller than the last: a blend from
// nothing to so little has only a few steps, and on a white sky they showed as stripes.
void shade(float x, float y, float w, float h, float out) {
    if (g_style.design == D_CLEAR) return;
    constexpr int kLayers = 8;
    for (int i = 0; i < kLayers; ++i) {
        const float d = out * (1.f - 1.35f * static_cast<float>(i) / kLayers), tall = h + 2 * d;
        wRound(x - 1.6f * d * kAcross, y - d, w + 3.2f * d * kAcross, tall, std::min(tall / 2, 0.0295f), modern() ? 0x0A131C04 : 0x00000003);
    }
}

void bar(float x, float y, float w, float h, const same::Banner& n) {
    shade(x, y, w, h, 0.0160f);
    constexpr float in = 0.0050f, s = 0.0360f;
    const float right = x + w - in, mid = y + 0.0205f, tx = x + in + s * kAcross + 0.0080f;
    sign(n, x + in + s * kAcross / 2, mid, s, fade(accent(), n.dim ? 0.6f : 1.f));
    text(n.big, tx, mid - 0.0180f, 0.0290f, kInk, 0);
    float end = right;  // what is left for the words in the middle
    const bool two = !n.time.empty() && !n.left.empty();
    if (!n.time.empty()) text(n.time, right, two ? y + 0.0010f : mid - 0.0105f, 0.0165f, kInk, 2);
    if (!n.left.empty()) text(n.left, right, two ? y + 0.0225f : mid - 0.0085f, 0.0130f, kQuiet, 2);
    if (!n.time.empty() || !n.left.empty()) end -= std::max(wide(n.time, 0.0165f), wide(n.left, 0.0130f)) + 0.0140f;
    if (n.then >= 0) {
        constexpr float t = 0.0215f;
        thenSign(n.then, end - t * kAcross / 2, mid, t, kInk);
        end -= t * kAcross + 0.0040f;
        text("then", end, mid - 0.0085f, 0.0130f, kQuiet, 2);
        end -= wide("then", 0.0130f) + 0.0110f;
    }
    const float from = tx + wide(n.big, 0.0290f) + 0.0100f;
    fitted(n.line, from, mid - 0.0105f, 0.0165f, end - from, kInk);
    if (n.share >= 0.f) line("turn", x + in, y + h - 0.0060f, w - 2 * in, 0.0036f, n.share);
}
void card(float x, float y, float w, float h, const same::Banner& n) {
    shade(x, y, w, h, 0.0220f);
    constexpr float in = 0.0040f, s = 0.0500f;
    const float right = x + w - in, tx = x + in + s * kAcross + 0.0090f;
    sign(n, x + in + s * kAcross / 2, y + 0.0300f, s, fade(accent(), n.dim ? 0.6f : 1.f));
    text(n.big, tx, y + 0.0010f, 0.0320f, kInk, 0);
    if (n.then >= 0) {
        constexpr float t = 0.0215f;
        thenSign(n.then, right - t * kAcross / 2, y + 0.0205f, t, kInk);
        text("then", right - t * kAcross - 0.0040f, y + 0.0120f, 0.0130f, kQuiet, 2);
    }
    fitted(n.line, tx, y + 0.0405f, 0.0160f, right - tx, kInk);
    if (n.share >= 0.f) line("turn", x + in, y + 0.0665f, w - 2 * in, 0.0038f, n.share);
    const float foot = n.share >= 0.f ? y + 0.0755f : y + 0.0660f;
    if (!n.left.empty()) text(n.left, x + in, foot, 0.0145f, kQuiet, 0);
    if (!n.time.empty()) n.left.empty() ? text(n.time, tx, foot, 0.0145f, kQuiet, 0) : text(n.time, right, foot, 0.0145f, kInk, 2);
}

struct Trip {
    std::string name[4], value[4];  // distance, average, driving time, range
    std::string note;               // what NUM 3 does, or that a new trip has begun; for a moment
    int page = 0;                   // the one the small display shows
};
void tripSmall(float x, float y, float w, float h, const Trip& t) {
    const size_t i = static_cast<size_t>(std::clamp(t.page, 0, 3));
    shade(x, y, w, h, 0.0200f);
    text(t.note.empty() ? t.name[i] : t.note, x + w, y + 0.0010f, 0.0135f, t.note.empty() ? kQuiet : accent(), 2);
    text(t.value[i], x + w, y + 0.0180f, 0.0250f, kInk, 2);
}
void tripLarge(float x, float y, float w, float h, const Trip& t) {
    shade(x, y, w, h, 0.0200f);
    constexpr float row = 0.0255f;
    const float top = y + h - 4 * row;  // the note has the line above them
    if (modern()) {  // larger values, and fine lines between them
        if (!t.note.empty()) text(t.note, x + w, top - 0.0195f, 0.0130f, accent(), 2);
        for (size_t i = 0; i < 4; ++i) {
            const float at = top + row * static_cast<float>(i);
            text(t.name[i], x, at + 0.0030f, 0.0138f, 0xE4EBF2FF, 0), text(t.value[i], x + w, at + 0.0002f, 0.0182f, kInk, 2);
            if (i) wRect(x, at - 0.0010f, w, 0.0017f, 0x00000050), wRect(x, at - 0.0010f, w, 0.0009f, fade(accent(), 0.7f));
        }
        return;
    }
    if (!t.note.empty()) text(t.note, x + w, top - 0.0190f, 0.0125f, accent(), 2);
    for (size_t i = 0; i < 4; ++i) {
        const float at = top + row * static_cast<float>(i);
        text(t.name[i], x, at + 0.0030f, 0.0135f, kQuiet, 0);
        text(t.value[i], x + w, at + 0.0010f, 0.0165f, kInk, 2);
    }
}
}  // namespace bare
