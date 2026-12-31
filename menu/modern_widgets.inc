// The displays in the look "Modern" (2026-12-31), each as the owner saw it in the picture and approved it. Their boxes are as large as in the
// other looks, so a place and a size somebody chose still fit. Who draws hands over what is shown, as with widget_same.inc: no game calls in
// here. What they draw with: widget_modern.inc. Included by game_state.inc inside vhgs, right after bare_looks.inc.
void statusIcon(int icon, float x, float y, float s, uint32_t c);  // status_widget.inc
std::string moneyText(int64_t v);  // forward/K1.money.inc

namespace md {
// ---- Weather ------------------------------------------------------------------------------------------------------------------
void weather(float x, float y, float w, float h, const WidgetText& t, const std::string& last) {
    card(x, y, w, h);
    const float left = x + 0.0090f, right = x + w - 0.0090f, room = right - left;
    number(t.temp, left - 0.0005f, y + 0.0065f, 0.0335f, kText);
    sky(t.kind, t.night, right - 0.0340f * kAcross, y + 0.0115f, 0.0340f);
    std::string next = vhlang::tr(t.next);
    const bool turns = next.rfind("\xE2\x86\x92 ", 0) == 0;  // it becomes another one: the arrow is drawn
    if (turns) next.erase(0, 4);
    fit(t.sky, left, y + 0.0465f + (next.empty() ? 0.0075f : 0.f), next.empty() ? 0.0165f : 0.0150f, room, kText);
    if (turns) shape({0.10f, 0.05f, 0.90f, 0.50f, 0.10f, 0.95f}, left, y + 0.0675f, 0.0105f, kAccent);
    if (!next.empty()) fitShown(next, left + (turns ? 0.0085f : 0.f), y + 0.0645f, 0.0125f, room - (turns ? 0.0085f : 0.f), kQuiet);
    line(left, y + 0.0838f, room);
    // Time on the left, wind on the right, where it is both.
    const std::string all = vhlang::tr(last), dot = "  \xC2\xB7  ";
    const std::size_t cut = all.find(dot);
    if (cut == std::string::npos) return void(fitShown(all, left, y + 0.0878f, 0.0120f, room, kQuiet));
    const float used = fitShown(all.substr(0, cut), left, y + 0.0878f, 0.0120f, room * 0.55f, kText);
    fitShown(all.substr(cut + dot.size()), right, y + 0.0878f, 0.0120f, room - used - 0.0050f, kQuiet, 2);
}

// ---- Speedometer ----------------------------------------------------------------------------------------------------------------
void dial(float x, float y, float w, float h, const same::Dial& d) {
    const bool over = d.limit > 0.f && d.speed > d.limit * unitPerMs() * 1.1f;
    const uint32_t tone = over ? kWarn : kAccent;
    card(x, y, w, h, over ? kWarn : 0);
    constexpr float from = same::kFrom, sweep = same::kSweep;
    const float cx = x + w / 2, cy = y + 0.0865f, outer = 0.0735f, inner = outer - 0.0068f;
    const float share = std::round(std::clamp(d.share, 0.f, 1.f) * sweep * 2.f) / (sweep * 2.f);
    wArc(cx, cy, outer, inner, from, sweep, 0xF2F6FA26);
    if (share > 0.004f) {
        wArc(cx, cy, outer + 0.0030f, inner - 0.0030f, from, sweep * share, fade(tone, 0.16f));
        wArc(cx, cy, outer, inner, from, sweep * share, tone);
        const float a = (from - sweep * share) * 0.0174533f, middle = (outer + inner) / 2;
        disc(cx + std::cos(a) * middle * kAcross, cy - std::sin(a) * middle, 0.0052f, 0xFFFFFFFF);
    }
    for (int i = 0; i <= 8; ++i) {
        const float f = static_cast<float>(i) / 8.f;
        wArc(cx, cy, inner - 0.0036f, inner - 0.0076f, from - sweep * f + 0.6f, 1.2f, fade(kText, f <= share + 0.001f ? 0.8f : 0.3f));
    }
    if (d.limit > 0.f && d.scale > 0.f)  // the road's limit on the ring
        wArc(cx, cy, outer + 0.0012f, inner - 0.0042f, from - sweep * std::clamp(d.limit * unitPerMs() / d.scale, 0.f, 1.f) + 1.1f, 2.2f, 0xFFFFFFFF);
    static int shown = 0;  // between two numbers it does not flicker
    shown = vhwbase::steady(shown, d.speed);
    number(std::to_string(shown), cx, y + 0.0475f, 0.0565f, kText, 1);
    word(d.unit, cx, y + 0.1085f, 0.0128f, kQuiet, 1);
    if (d.nos) {
        wRound(cx - 0.0115f, y + 0.0330f, 0.0230f, 0.0155f, 0.0048f, d.nosOn ? kAccent : plate(0xE0));
        put("NOS", cx, y + 0.0340f, 0.0118f, d.nosOn ? kNight : kText, 1);
    }
    if (!d.line.empty()) {
        const float size = 0.0122f, across = std::min(wide(vhlang::tr(d.line), size) + 0.0120f, w - 0.0200f);
        const uint32_t c = d.holds ? kAccent : d.lineTone == same::kSoft ? kQuiet : d.lineTone >> 8 == 0xF2C4A0 ? kWarn : kText;
        wRound(cx - across / 2, y + 0.1385f, across, 0.0205f, 0.0102f, plate(0xC8));
        if (d.holds) pRim(cx - across / 2, y + 0.1385f, across, 0.0205f, 0.0102f, 0.0011f, fade(kAccent, 0.55f), fade(kLine, 0.8f));
        fit(d.line, cx, y + 0.1412f, size, across - 0.0080f, c, 1);
    }
    const float gap = 0.0100f, column = (w - 0.0170f - gap) / 2;
    const struct { const char* slot; float value, low; } bars[2] = {{"Fuel", d.fuel, 0.2f}, {"Car", d.repair, 0.3f}};
    for (int i = 0; i < 2; ++i) {
        if (bars[i].value < 0.f) continue;
        const float bx = x + 0.0085f + static_cast<float>(i) * (column + gap);
        const bool low = bars[i].value < bars[i].low;
        if (i == 0) pump(bx, y + 0.1725f, 0.0155f, low ? kBad : kQuiet);
        else statusIcon(ST_CAR, bx, y + 0.1725f, 0.0155f, low ? kBad : kQuiet);
        number(percent(bars[i].value), bx + column, y + 0.1713f, 0.0135f, low ? kBad : kText, 2);
        bar(glideKey(bars[i].slot, 1), bx, y + 0.1930f, column, 0.0048f, std::round(bars[i].value * 200.f) / 200.f, low ? kBad : kAccent);
    }
    const float size = 0.0165f, lx = x + w - 0.0062f - size * kAcross;
    float ly = y + 0.0085f;
    const auto lamp = [&](bool on, int which, uint32_t c) { if (on) speedoLight(which, lx, ly, size, c), ly += 0.0205f; };
    if (d.lights) lamp(d.engine || d.engineOff, 0, d.engine ? kBad : kWarn), lamp(d.tyre, 1, kWarn), lamp(d.brake, 2, kBad), lamp(d.belt, 3, kBad);
    limitSign(x + 0.0055f, y + 0.0085f, d.limit, d.speed);
}

// ---- Navigation -------------------------------------------------------------------------------------------------------------------
void banner(float x, float y, float w, float h, const same::Banner& n) {
    card(x, y, w, h);
    const float q = h - 0.0200f, qx = x + 0.0072f, qw = q * kAcross, mx = qx + qw / 2, my = y + h / 2, tx = qx + qw + 0.0085f, right = x + w - 0.0090f;
    wRound(qx, y + 0.0100f, qw, q, 0.0095f, plate(0xD8));
    pRim(qx, y + 0.0100f, qw, q, 0.0095f, 0.0011f, fade(kAccent, 0.55f), fade(kLine, 0.8f));
    const uint32_t sign = fade(kAccent, n.dim ? 0.5f : 1.f);
    if (n.arrow) same::goalArrow(n.angle, mx, my, q * 0.66f, sign);
    else same::turnSign(n.kind, mx, my, q * 0.78f * n.swell, sign);
    number(n.big, tx, y + 0.0045f, 0.0295f, kText);
    if (n.then >= 0) {
        word("then", right - 0.0140f, y + 0.0140f, 0.0122f, kQuiet, 2);
        same::turnSign(n.then, right - 0.0055f, y + 0.0215f, 0.0200f, kText);
    } else if (!n.time.empty()) word(n.time.c_str(), right, y + 0.0125f, 0.0155f, kText, 2);
    fit(n.line, tx, y + 0.0375f, 0.0142f, right - tx, kQuiet);
    if (n.share >= 0.f) bar(glideKey("turn", 2), tx, y + h - 0.0145f, right - tx, 0.0048f, std::round(std::clamp(n.share, 0.f, 1.f) * 500.f) / 500.f, kAccent);
}

// ---- Values one under the other: status, mod meters, story ----------------------------------------------------------------------------
struct Row { const char* name; float value; int icon; uint32_t tone, slot; };
uint32_t leastTone(float least) { return least < 0.10f ? kBad : least < 0.25f ? kWarn : 0; }
void row(float x, float y, float w, const Row& r) {
    const bool low = r.value < 0.25f;
    const float tx = x + (r.icon ? 0.0205f : 0.0075f), right = x + w - 0.0080f, more = 0.0162f * 0.30f * lossOf(r.slot);
    const uint32_t c = valueTone(r.value, r.tone);
    if (r.icon) statusIcon(r.icon, x + 0.0075f - more * kAcross / 2, y + 0.0036f - more / 2, 0.0162f + more, fade(c, r.value < 0.10f ? breathing(2400, 0.35f) : 1.f));
    const float used = number(std::to_string(static_cast<int>(std::lround(r.value * 100.f))), right, y - 0.0012f, 0.0142f, low ? c : kText, 2);
    fit(r.name, tx, y - 0.0004f, 0.0125f, right - tx - used - 0.0040f, low ? kText : kQuiet);
    bar(r.slot, tx, y + 0.0168f, right - tx, 0.0052f, r.value, c);
}
constexpr float kChipWord = 0.0118f, kChipSign = 0.0120f;
float chipWide(const std::string& shown) { return 0.0050f + kChipSign * kAcross + 0.0030f + wide(shown, kChipWord) + 0.0055f; }
void chip(float x, float y, float w, const char* say, int icon, bool good) {
    const uint32_t c = good ? kGood : kWarn;
    wRound(x, y, w, 0.0172f, 0.0086f, good ? 0x123C2FD8 : 0x3A2C12E0);
    pRim(x, y, w, 0.0172f, 0.0086f, 0.0010f, fade(c, 0.6f), fade(c, 0.35f));
    statusIcon(icon, x + 0.0050f, y + 0.0026f, kChipSign, c);
    word(say, x + 0.0050f + kChipSign * kAcross + 0.0030f, y + 0.0011f, kChipWord, kText, 0);
}
struct Line { const char* name; std::string value; float share, scale; int moved; uint32_t slot; };  // SCALE: a criminal value; NAN: none
uint32_t bandTone(float v) { return !std::isfinite(v) || v > -11.f ? kAccent : v > -41.f ? kWarn : kBad; }
void lineOf(float x, float y, float w, const Line& l, float size, float barAt) {  // X, W: between the insets
    const uint32_t moved = l.moved > 0 ? kGood : l.moved < 0 ? kBad : 0;
    fit(l.name, x, y, size, w * 0.50f, moved ? moved : kQuiet);
    fit(l.value, x + w, y - 0.0004f, size * 1.055f, w * 0.48f, moved ? moved : kText, 2);
    bar(l.slot, x, y + barAt, w, 0.0052f, std::clamp(l.share, 0.f, 1.f), bandTone(l.scale));
}

// ---- Wanted level ----------------------------------------------------------------------------------------------------------------
struct Wanted {
    int stars = 0, most = 5;
    float next = 0.f, grow = 0.f;           // on the way to the next one; how much the newest one swells
    bool chased = false, seen = false;      // the police are after you; a witness
    bool top = true, row = false;           // the stars; what they know
    int know[4] = {0, 0, 0, 0};             // face, clothes, car, camera: 0 not, 1 known, 2 and it fits you
    std::string say;
    bool eye = false, eyeLit = false;       // the eye beside the words
    float held = -1.f;                      // how long an officer has had you in view, below 0: no bar
};
void wanted(float x, float y, float w, float h, const Wanted& s) {
    const bool blue = s.chased && blinking(380);
    constexpr uint32_t kRedLight = 0xFF5F6CFF, kBlueLight = 0x4C8DFFFF;
    card(x, y, w, h, s.chased ? (blue ? kBlueLight : kRedLight) : s.stars || s.seen ? kWarn : 0, s.chased ? (blue ? kRedLight : kBlueLight) : 0);
    const float in = 0.0078f, room = w - 2 * in;
    const uint32_t hot = s.chased ? kChase : kWarn;
    if (s.row) {
        static constexpr int kSigns[4] = {ST_FACE, ST_SHIRT, ST_CAR, ST_CAMERA};
        const float at = y + (s.top ? 0.0555f : 0.0040f);
        for (int i = 0; i < 4; ++i) {
            const float cx = x + in + room / 4 * (static_cast<float>(i) + 0.5f);
            const uint32_t c = s.know[i] == 2 ? kChase : s.know[i] ? kWarn : fade(kText, 0.42f);
            wRound(cx - 0.0195f * kAcross, at, 0.0390f * kAcross, 0.0195f, 0.0065f, s.know[i] ? fade(c, 0.20f) : 0xF2F6FA12);
            if (s.know[i] == 2) pRim(cx - 0.0195f * kAcross, at, 0.0390f * kAcross, 0.0195f, 0.0065f, 0.0011f, fade(c, 0.8f), fade(c, 0.5f));  // not by its colour alone
            statusIcon(kSigns[i], cx - 0.0155f * kAcross / 2, at + 0.0020f, 0.0155f, c);
        }
    }
    if (!s.top) return;
    const float step = room / static_cast<float>(s.most), wave = s.chased ? breathing(1400, 0.24f) : 1.f, small = s.most > 5 ? 0.92f : 1.f;
    for (int i = 0; i < s.most; ++i) {
        const bool have = i < s.stars;
        const float size = 0.0235f * small * (have ? 1.04f * (i == s.stars - 1 ? 1.f + 0.45f * s.grow : 1.f) : 0.84f), cx = x + in + step * (static_cast<float>(i) + 0.5f), cy = y + 0.0195f;
        starTo(cx, cy, size, 1.f, have ? fade(hot, wave) : fade(kText, 0.20f));
        if (i == s.stars && s.next > 0.004f) starTo(cx, cy, size, s.next, fade(hot, 0.62f));  // the next one fills up from its foot
    }
    const float aside = s.eye ? 0.0120f : 0.f;
    fit(s.say, x + w / 2 - aside / 2, y + 0.0358f, 0.0132f, room - aside, s.stars || s.seen || s.eyeLit ? kText : kQuiet, 1);
    if (s.eye) statusIcon(ST_EYE, x + w - in - 0.0150f * kAcross, y + 0.0362f, 0.0150f, s.eyeLit || s.held < 0.f ? fade(hot, wave) : kQuiet);
    if (s.held >= 0.f) barOf(x + in, y + 0.0522f, room, 0.0026f, s.held, 0.f, s.held >= 0.98f ? kBad : hot);
}

// ---- Weapon ------------------------------------------------------------------------------------------------------------------------
struct Gun {
    std::string name, calibre, mode, mag, spare;  // SPARE: without a stroke, empty: not known
    bool known = false, empty = false, low = false, loads = false, endless = false;
    int clip = -1, size = 0;
    float part = 0.f, slide = 0.f, kick = 0.f, breath = 1.f, spent = 0.f;
    uint32_t slot = 0;
};
void weapon(float x, float y, float w, float h, const Gun& g) {
    const uint32_t c = g.empty ? kBad : g.low ? kWarn : kAccent;
    card(x, y, w, h, g.known && (g.low || g.empty) ? c : 0);
    const float left = x + 0.0085f, right = x + w - 0.0085f, room = right - left;
    if (!g.known) return void(fit(g.name, left + g.slide, y + h / 2 - 0.0092f, 0.0145f, room, kQuiet));
    fit(g.name, left + g.slide, y + 0.0045f, 0.0145f, room, kText);
    const float spare = g.spare.empty() ? 0.f : number(g.spare, right, y + 0.0360f, 0.0158f, kQuiet, 2), aside = g.spare.empty() ? 0.f : spare + 0.0062f;
    const float big = 0.0345f * (1.f + 0.10f * g.kick);
    const float mag = number(g.mag, right - aside, y + 0.0215f - (big - 0.0345f), big, g.low || g.empty ? fade(c, g.breath) : kText, 2);
    if (!g.spare.empty()) wRect(right - spare - 0.0036f, y + 0.0365f, 0.0006f, 0.0155f, kLine);
    const float rest = room - aside - std::max(mag / (1.f + 0.10f * g.kick), wide(still(g.mag), 0.0345f)) - 0.0068f;
    fit(g.calibre, left, y + 0.0268f, 0.0132f, rest, kText);
    fit(g.loads ? "Reloading" : g.mode, left, y + 0.0428f, 0.0118f, rest, g.loads ? kWarn : kQuiet);
    const float at = y + h - 0.0118f;
    if (g.loads) {  // a light runs along the magazine
        const float t = g_motion ? static_cast<float>(GetTickCount64() % 800) / 800.f : 0.5f;
        wRound(left, at, room, 0.0052f, 0.0026f, kTrack), wRound(left + room * 0.8f * t, at, room * 0.2f, 0.0052f, 0.0026f, kWarn);
    } else if (g.size > 0 && g.size <= 40 && g.clip >= 0 && !g.endless) {
        const float cell = room / static_cast<float>(g.size), gap = std::min(cell * 0.30f, 0.0010f);
        for (int i = 0; i < g.size; ++i) wRound(left + cell * static_cast<float>(i), at, cell - gap, 0.0056f, 0.0016f, i < g.clip ? c : kTrack);
        if (g.spent > 0.f && g.clip < g.size) wRound(left + cell * static_cast<float>(g.clip), at - 0.0060f * (1.f - g.spent), cell - gap, 0.0056f, 0.0016f, fade(kText, g.spent));
    } else bar(g.slot, left, at, room, 0.0052f, g.endless ? 1.f : g.part, c);
}

// ---- Money --------------------------------------------------------------------------------------------------------------------------
struct Money {
    std::string cash, most, account, loot;  // MOST: the cash it goes to, so nothing beside it moves while it counts
    int64_t change = 0;                     // just paid or earned, 0: nothing
    const char* lootWord = "Loot";
    bool safe = false;
    float push = 0.f;                       // 1 at the moment it moves
};
void money(float x, float y, float w, float h, const Money& m) {
    const uint32_t c = m.change > 0 ? kGood : m.change < 0 ? kBad : 0;
    card(x, y, w, h, c);
    const float left = x + 0.0080f, right = x + w - 0.0080f, all = right - left - 0.0165f, full = std::max(wide(still(m.cash), 0.0218f), wide(still(m.most), 0.0218f));
    wallet(left, y + 0.0085f, 0.0158f, c ? c : kAccent);
    std::string change;
    if (m.change) {  // whole where it has room, else in short: +$12K
        const int64_t amount = m.change > 0 ? m.change : -m.change;
        const std::string sign = m.change > 0 ? "+" : "-";
        change = sign + moneyText(amount);
        if (amount >= 1000 && wide(change, vhwbase::kLeast) + full > all) change = vhwbase::shortAmount(sign + "$", amount);
    }
    const float size = 0.0218f * std::clamp((all - (change.empty() ? 0.f : wide(change, vhwbase::kLeast))) / std::max(full, 0.001f), 0.5f, 1.f), now = size * (1.f + 0.06f * m.push);
    number(m.cash, right, y + 0.0035f + (0.0218f - now) * 0.7f, now, m.push > 0.f ? shapecore::blend(kText, c, m.push) : kText, 2);
    if (!change.empty()) fitShown(change, left + 0.0118f - 0.0060f * m.push, y + 0.0088f, 0.0128f, all - full * size / 0.0218f + 0.0010f, fade(c, 1.f - 0.8f * m.push));
    bank(left + 0.0008f, y + 0.0318f, 0.0138f, kQuiet);
    number(m.account, right, y + 0.0292f, 0.0142f, kQuiet, 2);
    if (m.loot.empty()) return;
    const uint32_t tone = m.safe ? kGood : kWarn;
    bag(left + 0.0008f, y + 0.0502f, 0.0140f, tone);
    fit(m.lootWord, left + 0.0118f, y + 0.0488f, 0.0125f, right - left - 0.0118f - wide(still(m.loot), 0.0142f) - 0.0040f, tone);
    number(m.loot, right, y + 0.0480f, 0.0142f, tone, 2);
}

// ---- Compass and street ----------------------------------------------------------------------------------------------------------------
// A band without a box: it runs out to both sides over EDGE of its width.
void band(float x, float y, float w, float h, float edge, uint32_t c) {
    const float out = w * std::clamp(edge, 0.f, 0.5f);
    pRound(x, y, out, h, 0.f, c & 0xFFFFFF00, c, true);
    wRound(x + out, y, w - 2 * out, h, 0.f, c);
    pRound(x + w - out, y, out, h, 0.f, c, c & 0xFFFFFF00, true);
}
void street(float cx, float y, const std::string& top, const std::string& below, bool alone, float swell) {
    const float is = 0.0175f * (1.f + 0.14f * swell), most = 0.2820f, w = std::min(0.3000f, std::max(wide(top, is), wide(below, 0.0125f)) + 0.0500f), lift = alone ? 0.f : -0.0039f;
    band(cx - w / 2, y + lift, w, below.empty() ? 0.0235f : alone ? 0.0345f : 0.0384f, 0.0220f / w, groundNow());
    fitShown(top, cx, y + lift + 0.0014f - (is - 0.0175f) * 0.7f, is, most, kText, 1);
    if (!below.empty()) fitShown(below, cx, y + lift + (alone ? 0.0190f : 0.0207f), 0.0125f, most, kQuiet, 1);
}
struct Compass {
    float bearing = 0.f, mark = 0.f;
    bool marked = false;
    std::string far_, clock;     // how far to the mark; the time, where the compass has it
};
void compass(float x, float y, float w, const Compass& s) {
    band(x, y, w, 0.0385f, 0.07f, groundNow());
    band(x, y + 0.0378f, w, 0.0013f, 0.30f, 0x2EE6DCB0);
    const auto wrap = [](float a) { return std::fmod(a + 540.f, 360.f) - 180.f; };
    constexpr float side = 0.0340f, span = 65.f;
    const float half = (w - 2 * side) / 2, cx = x + w / 2;
    static const char* const kNames[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int d = 0; d < 360; d += 15) {
        const float off = wrap(static_cast<float>(d) - s.bearing);
        if (std::fabs(off) > span) continue;
        const float k = std::clamp(1.25f - std::fabs(off) / span * 1.15f, 0.f, 1.f), px = cx + off / span * half;
        const bool named = d % 45 == 0, main = d % 90 == 0;
        wRect(px - 0.00035f, y + 0.0045f, 0.0007f, main ? 0.0075f : named ? 0.0055f : 0.0035f, fade(d ? kText : kBad, k * (named ? 1.f : 0.55f)));
        if (!named) continue;
        const std::string point = vhwords::point(kNames[d / 45], [](const std::string& is) { return vhlang::tr(is); });
        const vhlang::AsItIs plain;
        word(point.c_str(), px, y + 0.0125f, main ? 0.0150f : 0.0125f, fade(d == 0 ? kBad : main ? kText : kQuiet, k), 1);
    }
    if (!widgetPoly()) return;
    if (s.marked) {
        const float px = cx + std::clamp(wrap(s.mark - s.bearing), -span, span) / span * half, my = y + 0.0072f;
        for (const float g : {1.35f, 1.f}) {
            const float r = 0.0062f * g, p[8] = {xfX(px), xfY(my - r), xfX(px + r * kAcross), xfY(my), xfX(px), xfY(my + r), xfX(px - r * kAcross), xfY(my)};
            widgetPoly()(p, 4, fade(g > 1.f ? 0x000000A0 : kAccent, g_style.op));
        }
    }
    const float tip[6] = {xfX(cx - 0.0030f), xfY(y + 0.0004f), xfX(cx + 0.0030f), xfY(y + 0.0004f), xfX(cx), xfY(y + 0.0072f)};
    widgetPoly()(tip, 3, fade(kAccent, g_style.op));
    char b[24];
    snprintf(b, sizeof b, "%03.0f\xC2\xB0", s.bearing >= 359.5f ? 0.f : s.bearing);
    number(b, x + w - side, y + (s.marked ? 0.0035f : 0.0105f), 0.0152f, kText);
    if (s.marked) fit(s.far_, x + w - side, y + 0.0195f, 0.0122f, side - 0.0010f, kAccent);
    if (!s.clock.empty()) number(s.clock, x + side, y + 0.0105f, 0.0152f, kQuiet, 2);
}

// ---- Flight and boat -------------------------------------------------------------------------------------------------------------------
struct Flight {
    std::string label, bearing, big, climb, first, second;  // BEARING: empty where BIG is it. FIRST, SECOND: the two lines, in the player's language
    uint32_t warn = 0;                                      // the colour of LABEL's warning
    int way = 0;                                            // up 1, down -1
    uint32_t climbTone = 0, secondTone = 0;
    float engine = 1.f, hull = 1.f;
    uint32_t slots[2] = {0, 0};
};
template <class Picture> void flight(float x, float y, float w, float h, const Flight& f, Picture&& horizonAt) {
    card(x, y, w, h, f.warn ? f.warn : std::min(f.engine, f.hull) < 0.30f ? kWarn : 0);
    const float r = 0.0440f, cx = x + 0.0075f + r * kAcross, tx = cx + r * kAcross + 0.0085f, right = x + w - 0.0085f, room = right - tx;
    horizonAt(cx, y + h / 2, r);
    float used = 0.f;
    if (!f.bearing.empty()) used = fitShown(f.bearing, right, y + 0.0060f, 0.0122f, room * 0.5f, kQuiet, 2) + 0.0050f;
    fitShown(f.label, tx, y + 0.0060f, 0.0122f, room - used, f.warn ? f.warn : kQuiet);
    const float aside = f.climb.empty() ? 0.f : wide(f.climb, 0.0140f), left = room - (aside > 0.f ? aside + 0.0135f : 0.f);
    const float size = 0.0285f * std::clamp(left / std::max(wide(still(f.big), 0.0285f), 0.001f), 0.5f, 1.f);
    number(f.big, tx, y + 0.0158f + (0.0285f - size) * 0.75f, size, f.warn == kBad ? kBad : kText);
    if (aside > 0.f) {
        if (f.way) statusIcon(f.way > 0 ? ST_UP : ST_DOWN, right - aside - 0.0085f, y + 0.0312f, 0.0105f, f.climbTone);
        fitShown(f.climb, right, y + 0.0272f, 0.0140f, aside * 1.01f, f.climbTone, 2);
    }
    if (!f.first.empty()) fitShown(f.first, tx, y + 0.0498f, 0.0118f, room, kQuiet);
    if (!f.second.empty()) fitShown(f.second, tx, y + 0.0638f, 0.0118f, room, f.secondTone ? f.secondTone : kQuiet);
    const float column = (room - 0.0080f) / 2;
    for (int i = 0; i < 2; ++i) {
        const float value = i ? f.hull : f.engine, bx = tx + static_cast<float>(i) * (column + 0.0080f);
        const uint32_t c = value < 0.15f ? kBad : value < 0.30f ? kWarn : kAccent;
        if (i) statusIcon(ST_SHIELD, bx, y + 0.0803f, 0.0142f, value < 0.30f ? c : kQuiet);
        else speedoLight(0, bx, y + 0.0803f, 0.0142f, value < 0.30f ? c : kQuiet);
        number(percent(value), bx + column, y + 0.0792f, 0.0126f, value < 0.30f ? c : kText, 2);
        bar(f.slots[i], bx, y + 0.0973f, column, 0.0046f, value, c);
    }
}

// ---- Swim, climb and fall ----------------------------------------------------------------------------------------------------------------
struct Body {
    const char* name = "";
    std::string value, below;     // BELOW: in the player's language
    float share = 0.f, breathe = 1.f;
    uint32_t tone = 0, warn = 0;  // its usual colour, and what has to be heeded
    bool loud = false;            // the line below is the warning
    uint32_t slot = 0;
};
template <class Sign> void body(float x, float y, float w, float h, const Body& b, Sign&& signAt) {
    const uint32_t c = b.warn ? b.warn : b.tone;
    card(x, y, w, h, b.warn);
    const float q = 0.0310f, size = 0.0220f, tx = x + 0.0065f + q * kAcross + 0.0065f, right = x + w - 0.0080f;
    wRound(x + 0.0065f, y + (h - q) / 2, q * kAcross, q, 0.0088f, plate(0xC0));
    signAt(x + 0.0065f + (q - size) * kAcross / 2, y + (h - size) / 2, size, fade(c, b.breathe));
    const float used = number(b.value, right, y + 0.0022f, 0.0192f, b.warn ? fade(b.warn, b.breathe) : kText, 2);
    fit(b.name, tx, y + 0.0052f, 0.0135f, right - tx - used - 0.0040f, kText);
    bar(b.slot, tx, y + 0.0238f, right - tx, 0.0048f, b.share, c);
    fitShown(b.below, tx, y + 0.0292f, 0.0118f, right - tx, b.loud && b.warn ? b.warn : kQuiet);
}

// ---- Cabin ---------------------------------------------------------------------------------------------------------------------------------
void cabin(float x, float y, float w, float textX, int taken, int seats, const std::vector<std::pair<const char*, std::string>>& rows, float rowsAt, float step) {
    const float right = x + w - 0.0085f, used = number(std::to_string(taken), textX, y + 0.0035f, 0.0235f, kText);
    fit("of " + std::to_string(seats), textX + used + 0.0030f, y + 0.0115f, 0.0135f, right - textX - used - 0.0030f, kQuiet);
    fit(taken >= seats ? "Every seat is taken" : "Seats taken", textX, y + 0.0288f, 0.0122f, right - textX, kQuiet);
    if (rows.empty()) return;
    line(x + 0.0085f, rowsAt - 0.0010f, w - 0.0170f);
    for (const auto& [name, value] : rows) {
        const float is = fit(name, x + 0.0085f, rowsAt + 0.0015f, 0.0122f, 0.0500f, kQuiet);
        fitShown(value, right, rowsAt + 0.0008f, 0.0130f, right - x - 0.0085f - is - 0.0060f, kText, 2);
        rowsAt += step;
    }
}

// ---- Carried weapons, clock, finds -----------------------------------------------------------------------------------------------------------
void arm(float x, float y, float w, const std::string& name, const std::string& rounds, bool held, bool none) {
    const float right = x + w - 0.0090f;
    if (held) wRound(x + 0.0032f, y, w - 0.0064f, 0.0215f, 0.0068f, plate(0xC8)), wRound(x + 0.0048f, y + 0.0046f, 0.0017f, 0.0123f, 0.0014f, kAccent);
    const float used = rounds.empty() ? 0.f : number(rounds, right, y + 0.0024f, 0.0136f, none ? kBad : held ? kText : kQuiet, 2);
    fitShown(name, x + 0.0098f, y + 0.0026f, 0.0132f, right - x - 0.0098f - used - 0.0050f, held ? kText : kQuiet);
}
void clock(float x, float y, float w, float h, const std::string& time, const char* day, const std::string& own, bool light, float share) {
    card(x, y, w, h);
    const uint32_t c = light ? kWarn : kMoon;
    const float left = x + 0.0080f, right = x + w - 0.0085f, tx = left + 0.0195f * kAcross + 0.0055f;
    if (light) sun(left, y + 0.0065f, 0.0195f, c);
    else moon(left, y + 0.0065f, 0.0195f, c);
    const float room = right - tx - number(time, tx, y + 0.0018f, 0.0252f, kText) - 0.0050f;
    if (day) fit(day, right, y + (own.empty() ? 0.0085f : 0.0035f), 0.0122f, room, kQuiet, 2);
    if (!own.empty()) fitShown(vhlang::tr(std::string("Real")) + " " + own, right, y + 0.0172f, 0.0118f, room, kQuiet, 2);
    barOf(left, y + h - 0.0072f, right - left, 0.0032f, share, 0.f, c);  // how far the day or the night has come
}
void find(float x, float y, float w, const std::string& count, const std::string& name, bool more, float fresh) {
    const uint32_t c = more ? kGood : kWarn;
    const float across = std::max(0.0205f, wide(count, 0.0135f) + 0.0085f), at = x + 0.0075f + 0.0060f * fresh;
    wRound(at, y + 0.0036f, across, 0.0178f, 0.0062f, fade(c, 0.20f + 0.35f * fresh));
    word(count.c_str(), at + across / 2, y + 0.0032f, 0.0135f, c, 1);
    fitShown(name, at + across + 0.0060f, y + 0.0028f, 0.0138f, w - 0.0215f - across - 0.0060f * fresh, kText);
}

// ---- Radio --------------------------------------------------------------------------------------------------------------------------------------
struct Song { std::string head, title, artist, time; float share = -1.f; bool stands = false, says = false; float bars[4] = {}; };  // names of others: never translated
void radio(float x, float y, float w, float h, const Song& s) {
    card(x, y, w, h);
    const float z = 0.0465f, sx = x + 0.0068f, sy = y + (h - z) / 2, across = z * kAcross;
    pRound(sx, sy, across, z, 0.0105f, 0x145560E0, 0x0B2630E0, false);
    pRim(sx, sy, across, z, 0.0105f, 0.0011f, fade(kAccent, 0.55f), fade(kLine, 0.8f));
    if (s.stands) for (const float at : {0.34f, 0.55f}) wRound(sx + across * at, sy + z * 0.30f, across * 0.11f, z * 0.40f, z * 0.03f, kAccent);
    else for (int i = 0; i < 4; ++i) pRound(sx + across * (0.215f + 0.155f * static_cast<float>(i)), sy + z * 0.79f - z * 0.56f * s.bars[i], across * 0.10f, z * 0.56f * s.bars[i], z * 0.03f, 0xBDFBF5FF, kAccent, false);
    const float left = sx + across + 0.0075f, right = x + w - 0.0085f, room = right - left, top = y + (s.share >= 0.f ? 0.f : 0.0050f);
    fitShown(s.head, left, top + 0.0072f, 0.0122f, room - (s.time.empty() ? 0.f : wide(s.time, 0.0120f) + 0.0060f), s.says ? kAccent : kQuiet);
    if (!s.time.empty()) number(s.time, right, top + 0.0072f, 0.0120f, kQuiet, 2);
    fitShown(s.title, left, top + (s.artist.empty() ? 0.0275f : 0.0208f), 0.0185f, room, kText);
    if (!s.artist.empty()) fitShown(s.artist, left, top + 0.0418f, 0.0135f, room, kQuiet);
    if (s.share >= 0.f) barOf(left, y + h - 0.0125f, room, 0.0042f, s.share, 0.f, kAccent);
}

// ---- Rear view -----------------------------------------------------------------------------------------------------------------------------------
// The rim of the drawn mirror and, while a siren is behind you, their two lamps at its foot. The real mirror has none of it.
constexpr uint32_t kHousing = 0x101C27FF;
void mirrorRim(float x, float y, float w, float h, float radius, bool siren, bool blue) {
    pRim(x, y, w, h, radius, 0.0016f, 0x2EE6DCB0, kLine);
    if (!siren) return;
    wRound(x + w / 2 - 0.0340f, y + h - 0.0088f, 0.0340f, 0.0035f, 0.0017f, fade(0xFF5F6CFF, blue ? 0.35f : 1.f));
    wRound(x + w / 2, y + h - 0.0088f, 0.0340f, 0.0035f, 0.0017f, fade(0x4C8DFFFF, blue ? 1.f : 0.35f));
}
void mirrorFar(float right, float y, const std::string& metres, uint32_t tone) {
    const float across = wide(vhlang::tr(metres), 0.0132f) + 0.0100f;
    wRound(right - across, y, across, 0.0195f, 0.0065f, 0x0A131CD0);
    word(metres.c_str(), right - across / 2, y + 0.0008f, 0.0132f, tone, 1);
}
}  // namespace md
