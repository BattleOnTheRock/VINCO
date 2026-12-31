// The "Slate" look of the displays (2026-12-26, in testing): the look of the shop windows and conversations, an additional choice. What it is made
// of and which displays keep their own look: widget_looks.h. In here: how it is drawn. Included by game_state.inc inside vhgs, right after
// widget_pulse.inc, whose card and rim it draws with.
bool slate() { return g_style.design == D_SLATE; }
const vhwlook::Slate& slateNow() {  // reckoned again only when the menu's colours changed: Light takes some work
    static vhwlook::Slate is;
    static int of = -1;
    if (of != vhtheme::mode()) of = vhtheme::mode(), is = vhwlook::slateOf(of == vhtheme::DARK, vhtheme::colour);
    return is;
}
bool slatePale() { return slateNow().k.light; }
bool pale() { return g_style.design == D_GAME_LIGHT || (slate() && slateNow().k.light); }  // the card is a light one, the words are dark
uint32_t slateColour(uint32_t c) {
    const vhwlook::Slate& s = slateNow();
    uint32_t is = c;
    if (!vhwlook::named(s, c >> 8, &is)) return s.k.light ? vhtheme::detail::convert(vhtheme::LIGHT, c) : c;
    return (is & 0xFFFFFF00u) | (c & 0xFFu);
}
// Words with a soft edge: the game shines through the ground, and a bright street would swallow them.
void slateText(const char* s, float x, float y, float size, uint32_t c, int align) {
    const float k = g_style.text, o = std::max(xfL(size) * 0.045f, 0.00090f);
    if (!slateNow().strong) {
        const uint32_t edge = fade(slateNow().shadow, k * static_cast<float>(c & 0xFFu) / 255.f);
        for (const float d : {-o, o}) {
            vinco::draw::text(s, xfX(x) + d * 9.f / 16.f, xfY(y) + d, xfL(size), edge, align);
            vinco::draw::text(s, xfX(x) + d * 9.f / 16.f, xfY(y) - d, xfL(size), edge, align);
        }
    }
    vinco::draw::text(s, xfX(x), xfY(y), xfL(size), fade(c, k), align);
}
// The card: thin ground, a fine line round it. TINT: what matters now; only what has to be heeded colours the line.
void slateCard(float x, float y, float w, float h, float radius, uint32_t tint) {
    const vhwlook::Slate& s = slateNow();
    const uint32_t rgb = tint >> 8;
    const bool heed = tint && rgb != 0x7CF0B4;  // mint is the colour of all is well
    const uint32_t line = heed ? slateColour(tint) : (s.k.line & 0xFFFFFF00u) | (s.strong || s.k.light ? 0xFFu : 0xA0u);
    wRound(x, y, w, h, radius, vhwlook::groundOf(s, daylight()));
    pRim(x, y, w, h, radius, heed ? 0.0018f : 0.0012f, line, line);
}
void slateBar(float x, float y, float w, float h, float value, float trail, uint32_t tone) {
    const float least = h * 9.f / 16.f;
    wRound(x, y, w, h, h / 2, vhwlook::trackOf(slateNow()));
    if (trail > value + 0.004f) wRound(x, y, std::max(w * trail, least), h, h / 2, fade(slateNow().k.text, 0.55f));
    if (value > 0.004f) wRound(x, y, std::max(w * value, least), h, h / 2, slateColour(tone));
}
