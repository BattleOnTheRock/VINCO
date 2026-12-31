// The Radio widget (2026-12-24, in testing): what your own radio station plays, or the program on this PC that it follows: station,
// title and artist, how far the song is. It comes up for some seconds when the song or the station changes, or stays. radio.inc fills
// g_ra; nothing is asked here. Same card, designs, size, opacity and Arrange handling as the other widgets (W_RADIO). Not only for
// whoever drives: a passenger hears the music too. Included by game_state.inc inside vhgs, after hud_widgets.inc.
int g_radioWidget = 1;  // 0 off, 1 when the song changes, 2 always while the radio is on
constexpr float kRaW = 0.190f, kRaH = 0.0740f;
struct RadioShown {
    bool on = false;       // the radio is switched on
    bool program = false;  // another program plays, not we
    bool stands = false;   // paused, by you or for a break
    bool spoken = false;   // an announcement
    std::string station, title, artist;  // names of others: never translated
    double at = 0.0, length = 0.0;       // seconds, length 0: not known
    float bars[4] = {};
    vinco::radio::Card card;
} g_ra;
bool radioUp() { return g_radioWidget != 0 && g_ra.on; }

void radioBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_RADIO);
    w = kRaW * s, h = kRaH * s;
    standAt(W_RADIO, w, h, x, y);
}
// The picture on the left: four bars that move with the music. For a program they stand still, what it plays never comes in here. Two
// strokes while the song stands.
void radioSign(float x, float y, float size, const RadioShown& r, bool dance) {
    const float wide = size * 9.f / 16.f;
    const uint32_t soft = pulse() ? 0xFFFFFF1A : pale() ? 0x2B283820 : 0xFFFFFF1A;
    wRound(x, y, wide, size, size * 0.24f, soft);
    const uint32_t tone = pulse() ? kPulsePink : slate() ? accentNow() : 0x7CF0B4FF;
    if (r.stands) {
        for (const float at : {0.34f, 0.56f}) wRound(x + wide * at, y + size * 0.30f, wide * 0.11f, size * 0.40f, size * 0.03f, tone);
        return;
    }
    constexpr float kRest[4] = {0.38f, 0.72f, 0.54f, 0.30f};
    for (int i = 0; i < 4; ++i) {
        const float tall = size * 0.58f * (dance ? 0.14f + 0.86f * std::clamp(r.bars[i], 0.f, 1.f) : kRest[i]);
        const float bx = x + wide * (0.215f + 0.155f * static_cast<float>(i)), by = y + size * 0.80f - tall;
        if (pulse()) pRound(bx, by, wide * 0.10f, tall, size * 0.03f, kPulseOrange, kPulsePink, false);
        else wRound(bx, by, wide * 0.10f, tall, size * 0.03f, styled() ? accentNow() : tone);
    }
}
void drawRadio(bool preview) {
    if (!preview && (!radioUp() || g_open || screen() || g_widgetsHidden || !playing())) return;
    const ULONGLONG now = GetTickCount64();
    const bool card = g_ra.card.up(now);
    if (!appear(W_RADIO, preview || (!g_ra.title.empty() && (card || g_radioWidget == 2)))) return;
    if (card) stir(W_RADIO);
    RadioShown sample;
    if (preview) {
        sample.station = "Night Drive", sample.title = "Neon Causeway", sample.artist = "The Palm Lines", sample.at = 83, sample.length = 225;
        constexpr float kBars[4] = {0.45f, 0.95f, 0.70f, 0.30f};
        std::copy(std::begin(kBars), std::end(kBars), sample.bars);
    }
    const RadioShown& r = preview ? sample : g_ra;
    float x, y, w, h;
    radioBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_RADIO), W_RADIO);
    w = kRaW, h = kRaH;
    if (modern()) {
        const bool dance = preview || (card && motionFull() && !r.program);
        constexpr float kStill[4] = {0.38f, 0.72f, 0.54f, 0.30f};
        md::Song is;
        is.head = r.stands ? vhlang::tr(std::string("Paused")) : r.spoken ? vhlang::tr(std::string("Announcement")) : r.station, is.title = r.title, is.artist = r.artist;
        is.stands = r.stands, is.says = r.spoken && !r.stands;
        if (r.length > 1.0) {
            is.share = static_cast<float>(std::clamp(r.at / r.length, 0.0, 1.0));
            if (!r.spoken) is.time = vinco::radio::clockText(r.at) + " / " + vinco::radio::clockText(r.length);
        }
        for (int i = 0; i < 4; ++i) is.bars[i] = dance ? 0.14f + 0.86f * std::clamp(r.bars[i], 0.f, 1.f) : kStill[i];
        return md::radio(x, y, w, h, is);
    }
    if (styled()) wCard(x, y, w, h, 0.011f, 0x7CF0B4FF);
    else wGlass(x, y, w, h, 0x7CF0B4FF);
    constexpr float in = 0.0060f, sign = 0.0420f;
    radioSign(x + in, y + (h - sign) * 0.5f, sign, r, preview || (card && motionFull() && !r.program));
    const float left = x + in + sign * 9.f / 16.f + 0.0065f, room = x + w - in - left;
    const bool runs = r.length > 1.0;
    const float top = y + (runs ? 0.f : 0.0050f);  // without the line below the words stand in the middle
    const std::string clock = runs && !r.spoken ? vinco::radio::clockText(r.at) + " / " + vinco::radio::clockText(r.length) : std::string();
    const std::string head = r.stands ? vhlang::tr(std::string("Paused")) : r.spoken ? vhlang::tr(std::string("Announcement")) : r.station;
    const auto cut = [](const std::string& s, float size, float most) { return vhfont::cut(s, size * 9.f / 16.f, most); };
    const vhlang::AsItIs plain;  // names of songs are no words of the menu
    const float aside = clock.empty() ? 0.f : vhfont::width(clock, 0.0115f) * 9.f / 16.f;
    wText(cut(head, 0.0115f, room - aside - (aside > 0.f ? 0.006f : 0.f)).c_str(), left, top + 0.0080f, 0.0115f, 0xC9D1DBFF, 0);
    if (!clock.empty()) wText(clock.c_str(), x + w - in, top + 0.0080f, 0.0115f, 0xC9D1DBFF, 2);
    const bool alone = r.artist.empty();
    wText(cut(r.title, 0.0170f, room).c_str(), left, top + (alone ? 0.0300f : 0.0232f), 0.0170f, 0xF2F5F8FF, 0);
    if (!alone) wText(cut(r.artist, 0.0130f, room).c_str(), left, top + 0.0432f, 0.0130f, 0xC9D1DBFF, 0);
    if (runs) wBar(-1, left, y + h - 0.0110f, room, 0.0026f, static_cast<float>(std::clamp(r.at / r.length, 0.0, 1.0)));
}
