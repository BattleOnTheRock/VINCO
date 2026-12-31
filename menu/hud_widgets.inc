// Three more widgets (2026-12-21, asked for by a player once the game's HUD could be hidden): money, a compass and a
// rear-view strip with a reversing camera. Same card, designs, size, opacity and Arrange handling as the other widgets
// (widgets 8, 9 and 10). Included by game_state.inc inside vhgs, after weapon_widget.inc. Their rows are put on the
// Display page from here (hudRows), so menu.cpp stays as it is; hudTick runs from the launch screen's tick.
//   money     the game's own balance getters (wallet and bank account), read twice a second, nothing is written
//   compass   CAM::GET_GAMEPLAY_CAM_ROT: where you look, not where the car points; the waypoint as a mark on the tape
//   mirror    the game's nearby-vehicle list, five times a second: what drives behind you, where and how close
//   camera    a script camera at the back of the car while it rolls backwards (in testing, off by default)
int g_moneyWidget = 0;   // 0 off, 1 when the amount changes, 2 always
int g_compassWidget = 0; // 0 off, 1 on
int g_streetNames = 1;   // the road and the part of town under the compass: 0 off, 1 when they change, 2 always (2026-12-22)
int g_mirrorWidget = 0;  // 0 off, 1 in a vehicle
int g_rearCam = 0;       // 0 off, 1 while reversing
int g_toastPlace = 0;    // notifications: 0 bottom left, 1 top left, 2 top centre, 3 top right, 4 bottom right
constexpr int W_MONEY = 8, W_COMPASS = 9, W_MIRROR = 10;
constexpr float kStH = 0.0345f, kStGap = 0.0030f;  // the street line
constexpr float kMoW = 0.108f, kMoH = 0.050f, kMoLoot = 0.0185f, kCoW = 0.300f, kCoH = 0.040f, kMiW = 0.200f, kMiH = 0.040f;

// ---- Money -----------------------------------------------------------------------------------------------------------
// Loot (2026-12-22, asked for): what you made since the raid began and what is in the bag you carry. The game has no
// getter for a running total, so it is counted here: the wallet's gains while you are wanted, with the minute before the
// first star. It stays for a moment after the stars are gone and is lost when you die. The bag: the thing you carry, with
// the cash the game keeps on it.
struct MoneyState { int64_t cash = -1, bank = -1, delta = 0; ULONGLONG at = 0, until = 0, deltaUntil = 0; int64_t raid = 0, bag = 0; bool wanted = false, safe = false; ULONGLONG raidUntil = 0; } g_mo;
int64_t moneyLoot(const MoneyState& m) { return m.raid + m.bag; }
#include "forward/K1.money.inc"
void moneyRead() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_mo.at < 500) return;
    g_mo.at = now;
    const int64_t cash = vinco::ledger::cash(), bank = vinco::ledger::accountAndSavings();
    if (g_mo.cash >= 0 && cash >= 0 && cash != g_mo.cash) {
        g_mo.delta = (now < g_mo.deltaUntil ? g_mo.delta : 0) + (cash - g_mo.cash);  // several small payments add up
        g_mo.deltaUntil = now + 4000, g_mo.until = now + 6000;
    }
    if (g_mo.bank >= 0 && bank >= 0 && bank != g_mo.bank) g_mo.until = now + 6000;
    static std::deque<std::pair<ULONGLONG, int64_t>> gains;  // of the last minute
    static Ped who;
    const Ped p = meNow();
    const int64_t gain = g_mo.cash >= 0 && cash > g_mo.cash ? cash - g_mo.cash : 0;
    while (!gains.empty() && now - gains.front().first > 60000) gains.pop_front();
    if (gain) gains.push_back({now, gain});
    const bool wanted = p.valid() && PLAYER::GET_PLAYER_WANTED_LEVEL(p) > 0;
    if (!(p == who) || (p.valid() && ENTITY::IS_ENTITY_DEAD(p))) {
        who = p, gains.clear(), g_mo.raid = 0, g_mo.wanted = g_mo.safe = false;
    } else if (wanted) {
        if (!g_mo.wanted) {
            if (!g_mo.safe) g_mo.raid = 0;
            if (!g_mo.raid) for (const auto& g : gains) g_mo.raid += g.second;
            else g_mo.raid += gain;
        } else g_mo.raid += gain;
        g_mo.wanted = true, g_mo.safe = false;
    } else if (g_mo.wanted) {
        g_mo.wanted = false, g_mo.safe = true, g_mo.raidUntil = now + 15000, gains.clear();
    }
    if (g_mo.safe && now >= g_mo.raidUntil) g_mo.safe = false, g_mo.raid = 0;
    static const bool canBag = nativeExists(0xB0D3D66927F932D5ull) && nativeExists(0xFAEE8DE190FD4A1Aull);
    int64_t bag = 0;
    if (canBag && p.valid()) {
        const Entity held = PED::_GET_FIRST_ENTITY_PED_IS_CARRYING(p);
        if (held.valid() && ENTITY::DOES_ENTITY_EXIST(held)) bag = vh::invoke<int>(0xFAEE8DE190FD4A1Aull, held);  // -1: nothing on it
        static int64_t lastBag = 0;
        static int bagLogs = 0;
        if (held.valid() && bag != lastBag && bagLogs++ < 12) logLine(("VINCO: money widget: carrying something, cash on it " + std::to_string(bag)).c_str());
        lastBag = bag;
    }
    g_mo.bag = bag > 0 && bag < 100000000 ? bag : 0;
    if (moneyLoot(g_mo) > 0) g_mo.until = std::max(g_mo.until, now + 1500);
    static bool told = false;
    if (!told && cash >= 0) {
        told = true;
        logLine(("VINCO: money widget: wallet " + moneyText(cash) + ", bank " + moneyText(bank)).c_str());
    }
    g_mo.cash = cash, g_mo.bank = bank;
}
void moneyNow() { g_mo.until = std::max(g_mo.until, GetTickCount64() + 1500); }  // a mod shows what goes with it (vh.shown)
void moneyBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_MONEY);
    w = kMoW * s, h = (kMoH + (g_open || moneyLoot(g_mo) > 0 ? kMoLoot : 0.f)) * s;  // the arrange screen shows it with loot
    standAt(W_MONEY, w, h, x, y);
}
void drawMoney(bool preview) {
    if (!preview && (!g_moneyWidget || g_open || screen() || g_widgetsHidden || !playing())) return;
    if (!preview) moneyRead();
    const ULONGLONG now = GetTickCount64();
    if (!appear(W_MONEY, preview || g_moneyWidget != 1 || now < g_mo.until)) return;
    MoneyState st = g_mo;
    const int64_t cash = preview ? 12450 : st.cash;  // where the amount ends: on the way there the room beside it would change
    if (preview) st.cash = 12450, st.bank = 86300, st.delta = 250, st.deltaUntil = now + 1000, st.raid = 1840, st.bag = 0, st.safe = false;
    else {  // the amounts count up or down to the new ones (2026-12-22)
        stirOn(W_MONEY, W_MONEY, static_cast<double>(st.cash) + static_cast<double>(st.bank) * 0.5, 0.4);
        if (moneyLoot(st) > 0) stir(W_MONEY);
        if (st.cash >= 0) st.cash = std::llround(glide(glideKey("wallet", W_MONEY), static_cast<double>(st.cash), 5.0, 0.6));
        if (st.bank >= 0) st.bank = std::llround(glide(glideKey("bank", W_MONEY), static_cast<double>(st.bank), 5.0, 0.6));
        if (st.raid > 0) st.raid = std::llround(glide(glideKey("raid", W_MONEY), static_cast<double>(st.raid), 5.0, 0.6));
    }
    float x, y, w, h;
    moneyBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_MONEY), W_MONEY);
    const int64_t loot = moneyLoot(st);
    w = kMoW, h = kMoH + (loot > 0 ? kMoLoot : 0.f);
    const bool change = now < st.deltaUntil && st.delta != 0;
    const uint32_t tone = change ? (st.delta > 0 ? 0x7CF0B4FF : 0xFF6B6BFF) : 0;
    if (modern()) {
        md::Money is;
        is.cash = moneyText(st.cash), is.most = moneyText(std::max(cash, st.cash)), is.account = moneyText(st.bank), is.change = change ? st.delta : 0;
        is.push = preview || !change ? 0.f : after(st.deltaUntil - 4000, 420.f), is.safe = st.safe;
        if (loot > 0) is.loot = moneyText(loot), is.lootWord = st.safe ? "Loot, safe" : st.bag > 0 && !st.raid ? "In the bag" : "Loot";
        return md::money(x, y, w, h, is);
    }
    if (styled()) wCard(x, y, w, h, 0.010f, tone);
    else wGlass(x, y, w, h, tone);
    const float in = 0.0075f;
    // The amount swells a little when money moves, the change comes in from the left.
    const float push = preview || !change ? 0.f : after(st.deltaUntil - 4000, 420.f), size = 0.0205f * (1.f + 0.10f * push);
    wText(moneyText(st.cash).c_str(), x + w - in, y + 0.0050f - (size - 0.0205f) * 0.7f, size, push > 0.f ? blend(0xF2F5F8FF, tone, push) : 0xF2F5F8FF, 2);
    if (change) {  // for a few seconds what was just paid or earned, in the place of the word; the bank stays below
        const std::string d = (st.delta > 0 ? "+" : "-") + moneyText(st.delta > 0 ? st.delta : -st.delta);
        const float room = vhwords::roomBeside(w - 2 * in, moneyText(std::max(cash, st.cash)), 0.0205f * 1.10f);  // beside the amount at its largest, or it would change with it
        wBeside(d, x + in - 0.0080f * push, y + 0.0090f, 0.0125f, fade(tone, 1.f - 0.8f * push), 0, room, true);
    } else wBeside("Wallet", x + in, y + 0.0095f, 0.0115f, 0xAEB6C2FF, 0, vhwords::roomBeside(w - 2 * in, moneyText(st.cash), 0.0205f));
    wText(moneyText(st.bank).c_str(), x + w - in, y + 0.0300f, 0.0135f, 0xC9D1DBFF, 2);
    wBeside("Bank", x + in, y + 0.0310f, 0.0115f, 0xAEB6C2FF, 0, vhwords::roomBeside(w - 2 * in, moneyText(st.bank), 0.0135f));
    if (loot > 0) {  // amber while it can still be lost, mint once the stars are gone
        const uint32_t c = st.safe ? 0x7CF0B4FF : 0xFFC45AFF;
        wText(moneyText(loot).c_str(), x + w - in, y + 0.0300f + kMoLoot, 0.0135f, c, 2);
        wBeside(st.safe ? "Loot, safe" : st.bag > 0 && !st.raid ? "In the bag" : "Loot", x + in, y + 0.0310f + kMoLoot, 0.0115f, c, 0, vhwords::roomBeside(w - 2 * in, moneyText(loot), 0.0135f));
    }
}

#include "forward/K1.compass.inc"
// ---- Street names (2026-12-22, asked for) ----------------------------------------------------------------------------
// The road, the crossing road and the part of town, under the compass or in its place: one widget to arrange, size and skin.
// What the game gives and what it does not: street_names.h. Asked twice a second, on foot and at the wheel.
vhstreet::Line g_street;
bool compassTape() { return g_compassWidget != 0 || !g_streetNames; }  // else the line stands alone
float compassTall() { return (compassTape() ? kCoH + (g_streetNames ? kStGap : 0.f) : 0.f) + (g_streetNames ? kStH : 0.f); }
struct StreetCodes { uint32_t road = 0, crossing = 0; };  // 0: none there
// Nothing at all: this game has no such native, or the place is no place. The game writes four bytes into each target (street_names.h; the
// release test measures it), an Out has sixteen.
std::optional<StreetCodes> streetCodesAt(const Vector3& at) {
    static const bool there = nativeExists(vhstreet::kNative) != FALSE;
    if (!there || !vinco::finite(at)) return std::nullopt;
    Out<uint32_t> road, crossing;
    PATHFIND::GET_STREET_NAME_AT_COORD(at, road.cell(), crossing.cell());
    return StreetCodes{road.value(), crossing.value()};
}
void streetRead() {
    static ULONGLONG next = 0;
    static int logs = 0;
    const ULONGLONG now = GetTickCount64();
    const Ped p = meNow();
    if (now < next || !p.valid()) return;
    next = now + 500;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const auto [road, crossing] = streetCodesAt(at).value_or(StreetCodes{});
    const vhstreet::Answer a = vhstreet::answer(road, crossing);
    const uint64_t before = g_street.changed;
    g_street.feed(now, a, vhstreet::placeAt(at.x, at.y));
    char b[260];
    if (vhstreet::newUnknown(a.unknown)) {  // so it can be named later
        snprintf(b, sizeof(b), "VINCO: street names: no name for the code 0x%08X at %.1f %.1f %.1f (%s)", a.unknown, at.x, at.y, at.z, g_street.top().c_str());
        logLine(b);
    }
    if (g_street.changed != before && logs < 12) {
        ++logs;
        snprintf(b, sizeof(b), "VINCO: street names: %s | %s (codes 0x%08X 0x%08X) at %.1f %.1f %.1f", g_street.top().c_str(), g_street.below().c_str(), road, crossing, at.x, at.y, at.z);
        logLine(b);
    }
}
// How strongly the line shows, 0 to 1: always, or for six and a half seconds after a change, going softly.
float streetShows() {
    if (!g_streetNames || !g_street.any()) return 0.f;
    if (g_streetNames == 2) return 1.f;
    const ULONGLONG gone = GetTickCount64() - g_street.changed;
    if (!g_street.changed || gone >= 6500) return 0.f;
    return g_motion ? std::min(1.f, static_cast<float>(6500 - gone) / 600.f) : 1.f;
}
void drawStreetLine(float x, float y, float k, bool preview) {
    if (k <= 0.f) return;
    const std::string top = preview ? "Shore Dr  /  5th St" : g_street.top(), below = preview ? "Ocean Beach, Vice Beach" : g_street.below();
    const Style was = g_style;
    g_style.op *= k, g_style.text *= k;
    if (modern()) {
        md::street(x + kCoW / 2, y, vhlang::tr(top), vhlang::tr(below), !compassTape(), preview ? 0.f : after(g_street.changed, 900.f));
        g_style = was;
        return;
    }
    const float in = 0.0090f, most = kCoW - 2 * in, h = below.empty() ? 0.0215f : kStH;
    // The road is a little larger for a moment when it changes; two long names together get smaller instead of leaving the card.
    float size = 0.0165f * (1.f + (preview ? 0.f : 0.16f * after(g_street.changed, 900.f)));
    const float wide = vhlaunchui::textWidth(top.c_str(), size);
    if (wide > most) size *= most / wide;
    const float w = std::max({std::min(wide, most), vhlaunchui::textWidth(below.c_str(), 0.0118f), 0.060f}) + 2 * in, cx = x + kCoW / 2;
    if (styled()) wCard(cx - w / 2, y, w, h, 0.008f);
    else wGlass(cx - w / 2, y, w, h, 0);
    wText(top.c_str(), cx, y - 0.0012f - (size - 0.0165f) * 0.7f, size, 0xF2F5F8FF, 1);
    if (!below.empty()) wText(below.c_str(), cx, y + 0.0172f, 0.0118f, 0xAEB6C2FF, 1);
    g_style = was;
}
void compassBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_COMPASS);
    w = kCoW * s, h = compassTall() * s;
    standAt(W_COMPASS, w, h, x, y);
}
void drawCompass(bool preview) {
    if (!preview && ((!g_compassWidget && !g_streetNames) || g_open || screen() || g_widgetsHidden || !playing())) return;
    const bool tape = compassTape();
    if (g_streetNames && !preview) streetRead();
    const float line = preview ? (g_streetNames ? 1.f : 0.f) : streetShows();
    // The game counts headings from north to the left (west = 90); a compass counts to the right (east = 90).
    float bearing = 247.f, mark = 290.f;
    bool haveMark = preview;
    float wayTo = 740.f;  // metres to the waypoint, as the crow flies
    int hours = 14, minutes = 32;
    if (!preview && tape) {
        const float yaw = CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f);
        bearing = std::fmod(720.f - yaw, 360.f);
        if (homes().clockInCompass) hours = clockNow().hours, minutes = clockNow().minutes;  // drawn only then
        const Ped p = meNow();
        if (g_nav.on && p.valid()) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
            mark = std::fmod(std::atan2(g_nav.dest.x - at.x, g_nav.dest.y - at.y) * 57.29578f + 360.f, 360.f);
            haveMark = true;
            wayTo = vinco::mapDistance(at, g_nav.dest);
        }
        static ULONGLONG logAt = 0;
        static int logs = 0;
        if (logs < 6 && GetTickCount64() - logAt > 20000) {
            logAt = GetTickCount64(), ++logs;
            char b[140];
            snprintf(b, sizeof(b), "VINCO: compass widget: camera yaw %.1f, bearing %.0f, waypoint %s%.0f", yaw, bearing, haveMark ? "" : "none ", haveMark ? mark : 0.f);
            logLine(b);
        }
    }
    if (!appear(W_COMPASS, tape || line > 0.f)) return;
    if ((tape && haveMark) || (g_streetNames && GetTickCount64() - g_street.changed < 1000)) stir(W_COMPASS);
    else if (tape) stirOn(W_COMPASS, W_COMPASS, bearing, 12.0);
    float x, y, w, h;
    compassBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_COMPASS), W_COMPASS);
    drawStreetLine(x, tape ? y + kCoH + kStGap : y, line, preview);
    if (!tape) return;
    w = kCoW, h = kCoH;
    if (modern()) {
        md::Compass is;
        is.bearing = bearing, is.mark = mark, is.marked = haveMark;
        if (haveMark) is.far_ = navDistance(wayTo);
        if (homes().clockInCompass) {
            char at[8];
            snprintf(at, sizeof(at), "%02d:%02d", std::clamp(hours, 0, 23), std::clamp(minutes, 0, 59));
            is.clock = at;
        }
        return md::compass(x, y, w, is);
    }
    if (pulse()) {  // no box: a dark band that runs out to both sides, a fine line under it
        for (const bool right : {false, true}) {
            const float from = right ? x + w / 2 : x;
            pRound(from, y, w / 2, h * 0.86f, 0.f, right ? 0x120F22D0 : 0x120F2200, right ? 0x120F2200 : 0x120F22D0, true);
            pRound(from, y + h * 0.86f, w / 2, 0.0014f, 0.f, right ? kPulsePink : kPulsePink & 0xFFFFFF00, right ? kPulseOrange & 0xFFFFFF00 : kPulsePink, true);
        }
    } else if (styled()) wCard(x, y, w, h, 0.010f);
    else wGlass(x, y, w, h, 0);
    const uint32_t ink = 0xF2F5F8FF, soft = 0xAEB6C2FF;  // the light design turns them dark by itself (it did so twice: white on white)
    const float side = 0.034f, tapeW = w - 2 * side, cx = x + w / 2, span = 65.f;  // degrees to each side
    static const char* const kNames[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int d = 0; d < 360; d += 15) {
        const float off = compassWrap(static_cast<float>(d) - bearing);
        if (std::fabs(off) > span) continue;
        const float k = std::clamp(1.25f - std::fabs(off) / span * 1.15f, 0.f, 1.f), px = cx + off / span * tapeW / 2;
        const bool named = d % 45 == 0, main = d % 90 == 0;
        const float th = main ? 0.0075f : named ? 0.0055f : 0.0035f;
        wRect(px - 0.00035f, y + 0.0045f, 0.0007f, th, fade(d == 0 ? 0xFF6B6BFF : ink, k * (named ? 1.f : 0.55f)));
        if (named) {
            const std::string point = vhwords::point(kNames[d / 45], [](const std::string& s) { return vhlang::tr(s); });
            const vhlang::AsItIs plain;  // "NO" is north-east here, and no answer
            wText(point.c_str(), px, y + 0.0125f, main ? 0.0150f : 0.0115f, fade(d == 0 ? 0xFF6B6BFF : main ? ink : soft, k), 1);
        }
    }
    if (haveMark) {  // the waypoint: a mark on the tape, held at the edge while it is out of view (2026-12-22: larger)
        const float off = std::clamp(compassWrap(mark - bearing), -span, span), px = cx + off / span * tapeW / 2;
        const uint32_t c = pulse() ? kPulseOrange : styleColour(0x7CF0B4FF);
        const float r = 0.0062f, ax = r * 9.f / 16.f, my = y + 0.0072f;
        for (const float g : {1.35f, 1.f}) {
            const float p[8] = {xfX(px), xfY(my - r * g), xfX(px + ax * g), xfY(my), xfX(px), xfY(my + r * g), xfX(px - ax * g), xfY(my)};
            vinco::draw::polygon(p, 4, fade(g > 1.f ? (g_style.design == D_GAME_LIGHT ? 0xFFFFFFC0 : 0x000000A0) : c, g_style.op));
        }
    }
    const float tipW = 0.0030f;  // where you look: a small wedge at the top
    {
        const float p[6] = {xfX(cx - tipW), xfY(y + 0.0004f), xfX(cx + tipW), xfY(y + 0.0004f), xfX(cx), xfY(y + 0.0072f)};
        vinco::draw::polygon(p, 3, fade(!styled() ? 0x7CF0B4FF : accentNow(), g_style.op));
    }
    char b[24];
    snprintf(b, sizeof(b), "%03.0f\xC2\xB0", bearing >= 359.5f ? 0.f : bearing);
    wText(b, x + w - 0.0060f, y + (haveMark ? 0.0045f : 0.0120f), 0.0135f, ink, 2);
    if (haveMark) wText(navDistance(wayTo).c_str(), x + w - 0.0060f, y + 0.0205f, 0.0110f, pulse() ? kPulseOrange : 0x7CF0B4FF, 2);
    if (!homes().clockInCompass) return;  // the clock or the weather has the time
    snprintf(b, sizeof(b), "%02d:%02d", std::clamp(hours, 0, 23), std::clamp(minutes, 0, 59));
    wText(b, x + 0.0060f, y + 0.0120f, 0.0135f, soft, 0);
}

// ---- Rear-view mirror ------------------------------------------------------------------------------------------------
// The menu cannot draw a second picture of the world itself ("Real mirror" borrows the game's own mirrors for that, see
// real_mirror.inc). The other looks are drawn from what the game tells (2026-12-22, asked for:
// more detail, people, buildings and props): the nearby-vehicle and nearby-people lists five times a second, and a fan of
// rays from the car's tail, two directions a tick, each low and, where it meets something, once more at 5.5 m: a hit up
// there is a building, else a wall or a fence; an object is a post as high as the game says. All in the car's own frame,
// so a right thing is at the right as in a real mirror. "Simple blocks" is the first look (no rays, no people).
// The real mirror comes first since 2026-12-22 ("it is a drawn reflection and no mirror, as it should be"): a saved 0 is that now.
int g_mirrorLook = 0;  // 0 a real mirror, 1 drawn view, 2 simple blocks, 3 small cars on a road (no rays either)
bool realMirrorReady();   // real_mirror.inc
bool realMirrorFailed();  // no glass can be made here
float realMirrorShape();
void realMirrorSiren(bool blue, float middle, float under);
void realMirrorDistance(float metres, float left, float under);
std::string mirrorMetres(float metres) {
    char b[24];
    snprintf(b, sizeof(b), g_unit == 1 ? "%.0f ft" : "%.0f m", g_unit == 1 ? metres * 3.28084f : metres);
    return b;
}
uint32_t nearColour(float metres, uint32_t else_) { return metres < 6.f ? 0xFF6B6BFF : metres < 11.f ? 0xFFC45AFF : fade(else_, 0.85f); }
bool rmWide();                 // the wide mirror with the housing of an interior mirror
void housingIn(float& x, float& y, float& w, float& h, uint32_t rim);  // draws it into that box and gives back its opening; rim 0: only that
// What is drawn now: 3 the real mirror, 0 drawn view, 1 simple blocks, 2 small cars, -1 nothing. While the real one cannot hang for
// a moment (you look back, another camera) nothing is drawn: a drawing in its place passed for a bad mirror (reported 2026-12-22).
// Only where the game gives no glass at all the drawn view stands in.
bool rearPicCovers();  // rear_picture.inc
bool g_mirrorBare = false;  // the release test measures the glass: no distance on it, which would change with every car behind you
int mirrorLook() { return g_mirrorLook ? g_mirrorLook - 1 : realMirrorReady() ? 3 : realMirrorFailed() ? 0 : -1; }
uint32_t mirrorId(const Entity& e) { return static_cast<uint32_t>((e.a ^ e.b ^ (e.a >> 32)) * 2654435761u) | 1u; }
constexpr float kMvW = 0.236f, kMvH = 0.070f, kMvEye = 1.25f, kMvHalf = 37.f;  // eye height in metres, half the angle in degrees
constexpr float kMvAhead = 2.6f;  // metres
constexpr float kMvHoused = 0.195f;  // the interior mirror with its housing
constexpr int kMvRays = 19;
struct Behind { float side = 0.f, back = 0.f; bool siren = false; float high = 1.45f, turn = 0.f; bool bike = false; uint32_t id = 0; };
struct Someone { float side = 0.f, back = 0.f; uint32_t coat = 0, id = 0; };
struct Ray { int kind = 0; float dist = 0.f, high = 0.f, lit = 0.f; };  // kind: 0 nothing, 1 wall, 2 building, 3 post
struct MirrorState { std::vector<Behind> cars; std::vector<Someone> people; Ray rays[kMvRays]; ULONGLONG at = 0; int next = 0; float rolled = 0.f; bool road = false; float mid = 0.f, bend = 0.f; } g_mi;  // road: its middle beside your car in metres, and per metre back
void mirrorRays(const Vehicle& mine) {
    static ULONGLONG roundAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_mi.next == 0) {
        if (now - roundAt < 120) return;
        // While the car stands, the walls and posts behind it stay where they are: a round every 1.5 s then (a gate that opens, something
        // that loads late) instead of six a second, each of them twenty to forty rays the game has to follow through the world at once.
        if (now - roundAt < 1500 && ENTITY::GET_ENTITY_SPEED(mine) < 0.25f) return;
        roundAt = now;
    }
    // From a point 1.2 m behind the middle of the car, Z above it, backwards at ANGLE; rising a little, so that the road is no wall.
    // How far the first thing is that stands there, -1: nothing.
    const auto shoot = [&mine](float angle, float z, float reach, Vector3* at, Vector3* face, Entity* what) {
        const Vector3 from = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(0.f, -1.2f, z));
        const Vector3 to = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(std::sin(angle) * reach, -1.2f - std::cos(angle) * reach, z + 0.4f));
        const vinco::viewing::Hit hit = vinco::viewing::ray(from, to, mine);
        if (!hit.any) return -1.f;
        if (at) *at = hit.at;
        if (face) *face = hit.normal;
        if (what) *what = hit.thing;
        return hit.distance;
    };
    for (int k = 0; k < 2; ++k) {
        const int i = g_mi.next;
        const float angle = (-kMvHalf + 2.f * kMvHalf * (static_cast<float>(i) + 0.5f) / kMvRays) * 0.01745329f;
        Ray r;
        Vector3 at{}, face{};
        Entity what;
        const float d = shoot(angle, 1.1f, 62.f, &at, &face, &what);
        if (d > 0.5f && std::fabs(face.z) < 0.6f) {  // a slope of the ground is no wall
            const bool thing = what.valid() && ENTITY::DOES_ENTITY_EXIST(what);
            if (thing && (ENTITY::IS_ENTITY_A_VEHICLE(what) || ENTITY::IS_ENTITY_A_PED(what))) r.kind = 0;  // drawn from the lists
            else if (thing && ENTITY::IS_ENTITY_AN_OBJECT(what)) {
                const float up = ENTITY::GET_ENTITY_HEIGHT(what, at, TRUE, FALSE);
                r = {3, d * std::cos(angle) + 1.2f, std::isfinite(up) && up > 0.4f && up < 25.f ? std::min(up, 9.f) : 2.5f, 0.5f};
            } else {
                Vector3 at2{}, face2{};
                Entity what2;
                const float d2 = shoot(angle, 5.5f, 66.f, &at2, &face2, &what2);
                const bool tall = d2 > 0.f && std::fabs(d2 - d) < 7.f;
                const Vector3 side = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, vec(at.x + face.x, at.y + face.y, at.z));
                const Vector3 spot = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, at);
                r = {tall ? 2 : 1, d * std::cos(angle) + 1.2f, tall ? 14.f : 2.2f, std::clamp(0.5f + 0.5f * (side.y - spot.y), 0.f, 1.f)};
            }
        }
        g_mi.rays[i] = r;
        if (++g_mi.next >= kMvRays) { g_mi.next = 0; break; }
    }
}
// Where the road really runs: the game's road point behind you and its direction, in the car's own frame. Until 2026-12-22 the
// road was drawn with its middle under your car, so you seemed to drive on the line and the next lane lay beside the road.
void mirrorRoad(const Vehicle& mine) {
    alignas(16) float node[8] = {}, heading[8] = {};
    const Vector3 from = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(0.f, -9.f, 0.f));
    static const bool has = nativeExists(0x34DBCCABDC3002B3ull) != FALSE;  // GET_CLOSEST_VEHICLE_NODE_WITH_HEADING, as vh.road_near
    g_mi.road = false;
    if (!has || !vh::invoke<BOOL>(0x34DBCCABDC3002B3ull, from, node, heading, 1, 3.f, FALSE)) return;
    if (!std::isfinite(node[0]) || !std::isfinite(node[1]) || !std::isfinite(node[2]) || !std::isfinite(heading[0]) || (node[0] == 0.f && node[1] == 0.f)) return;
    const Vector3 a = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, vec(node[0], node[1], node[2]));
    const Vector3 b = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, vec(node[0] - std::sin(heading[0]) * 10.f, node[1] + std::cos(heading[0]) * 10.f, node[2]));
    float bend = 0.f;
    const float mid = vhplaces::roadBeside(a.x, a.y, b.x, b.y, &bend);
    if (!std::isfinite(mid) || std::fabs(a.z) > 6.f || std::fabs(a.y) > 60.f) return;
    g_mi.road = true, g_mi.mid = mid, g_mi.bend = bend;
}
// What you drive, unless it flies: up there a mirror shows nothing but sky, and a helicopter drifting backwards is no car reversing.
Vehicle roadVehicle() {
    static Vehicle last;
    static bool flies = false;
    const Vehicle v = wheelNow();
    if (!(v == last)) {
        last = v, flies = false;
        if (v.valid()) {
            const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
            const vhmore::Craft craft = vhmore::craftOf(model, g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", model).modelClass : std::string());
            flies = craft == vhmore::Craft::helicopter || craft == vhmore::Craft::plane;
        }
    }
    return flies ? Vehicle{} : v;
}
void mirrorRead(const Vehicle& mine) {
    const int look = mirrorLook();
    if (look == 0) mirrorRays(mine);
    const ULONGLONG now = GetTickCount64();
    if (now - g_mi.at < 200) return;
    g_mi.at = now;
    if (look == 0 || look == 2) mirrorRoad(mine);
    g_mi.cars.clear(), g_mi.people.clear();
    std::vector<Entity> raw;
    nearbyListOf(meNow(), raw, false);
    static const bool hasSiren = nativeExists(0x2BD8340A7E0612F6ull) != FALSE;
    const float heading = headingDeg(mine);
    for (const Entity& e : raw) {
        if (!e.valid() || e == mine || !ENTITY::DOES_ENTITY_EXIST(e) || !ENTITY::IS_ENTITY_A_VEHICLE(e)) continue;
        const Vector3 where = ENTITY::GET_ENTITY_COORDS(e, FALSE);
        const Vector3 off = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, where);
        if (off.y > -2.f || off.y < -70.f || std::fabs(off.x) > (look ? 9.f : 6.f - off.y * 0.75f) || std::fabs(off.z) > 6.f) continue;
        Behind b{off.x, -off.y, hasSiren && VEHICLE::IS_VEHICLE_SIREN_ON(e) != FALSE};
        b.id = mirrorId(e);
        if (look == 0) {
            b.turn = wrap180(headingDeg(e) - heading);
            const float up = ENTITY::GET_ENTITY_HEIGHT(e, where, TRUE, FALSE);
            if (std::isfinite(up) && up > 0.3f && up < 6.f) b.high = std::clamp(up + 0.6f, 1.1f, 4.2f);  // from its middle to the top, and down to the road
            const Ped driver = VEHICLE::GET_PED_IN_VEHICLE_SEAT(e, -1);
            b.bike = driver.valid() && PED::IS_PED_ON_ANY_BIKE(driver) != FALSE;
        }
        g_mi.cars.push_back(b);
        if (g_mi.cars.size() >= 10) break;
    }
    std::sort(g_mi.cars.begin(), g_mi.cars.end(), [](const Behind& a, const Behind& b) { return a.back > b.back; });  // the nearest drawn last
    if (look) return;
    raw.clear();
    nearbyListOf(meNow(), raw);
    static const uint32_t kCoats[6] = {0xB8604CFF, 0x4C6FB8FF, 0xC9B060FF, 0x5E9A72FF, 0x9A6FB0FF, 0xC8CCD4FF};
    for (const Entity& e : raw) {
        if (!e.valid() || !ENTITY::DOES_ENTITY_EXIST(e) || PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) continue;
        const Vector3 off = ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(mine, ENTITY::GET_ENTITY_COORDS(e, FALSE));
        if (off.y > -2.f || off.y < -40.f || std::fabs(off.x) > 3.f - off.y * 0.75f || std::fabs(off.z) > 5.f) continue;
        g_mi.people.push_back({off.x, -off.y, kCoats[(e.a ^ (e.a >> 7) ^ e.b) % 6], mirrorId(e)});
        if (g_mi.people.size() >= 10) break;
    }
}
#include "../hook/mirror_math.h"
// The real glass is an object in the world: where your own car stands before it, it cannot be seen. Then it hangs at the top
// centre until the widget gets another place (real_mirror.inc).
bool g_mirrorLifted = false;
Place g_mirrorLiftedFrom;
void mirrorBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_MIRROR);
    const bool flat = g_mirrorLook == 2 || g_mirrorLook == 3;
    w = (flat ? kMiW : kMvW) * s, h = (flat ? kMiH : kMvH) * s;
    if (g_mirrorLook == 0 && realMirrorShape() > 0.f) {  // as high as its glass is; a square one gets narrower instead of covering the road
        const float most = 0.21f * s;
        if (rmWide()) w = kMvHoused * s;
        h = std::max(w * realMirrorShape(), 0.030f);
        if (h > most) w *= most / h, h = most;
    }
    if (g_mirrorLifted && (g_mirrorLook != 0 || ::g_arrange || g_place[W_MIRROR].x != g_mirrorLiftedFrom.x || g_place[W_MIRROR].y != g_mirrorLiftedFrom.y)) g_mirrorLifted = false;
    // A place in the lower half: your own car hid the glass there or did not, so it hung below in one car and at the top in the next one
    // (reported on 2026-12-30). The real glass hangs at the top in all of them; the drawn ones stand where you put them.
    if (g_mirrorLook == 0 && !::g_arrange && placed(W_MIRROR) && vhmirror::belongsUp(g_place[W_MIRROR].y, h)) g_mirrorLifted = true, g_mirrorLiftedFrom = g_place[W_MIRROR];
    const vhlayout::Spot at = spotNow(W_MIRROR, w, h, !g_mirrorLifted);
    x = at.x, y = at.y;
    if (!g_mirrorLifted || g_measuring) return;
    // Up there it kept clear only of what stands by itself: a compass or a wanted widget with a place of its own was drawn right over the
    // glass, and its bar looked like a frame beside the mirror (pictures 004, 005 and 080 of 2026-12-24). And in the topmost strip the
    // game's lens blurs its picture: the upper rim was 2.4 to 3.5 pixels soft there, 1.2 where the glass begins at 0.06 (picture 614).
    constexpr float kClear = 0.055f;
    static float down = -1.f, forW = 0.f, forH = 0.f;
    static ULONGLONG looked = 0;
    const ULONGLONG now = GetTickCount64();
    if (down < 0.f || now - looked > 500 || forW != w || forH != h) looked = now, forW = w, forH = h, down = underWidgets(x, std::max(y, kClear), w, h, W_MIRROR);
    y = down < 0.30f ? down : std::max(y, kClear);  // half the screen full of widgets: then rather over one of them than before the road
}
// A car seen from the front, as a mirror shows it: S screen heights tall, its wheels at the height BOTTOM.
void mirrorCar(float cx, float bottom, float s, uint32_t body, uint32_t lamp, bool siren, bool blue) {
    const WidgetPolyFn poly = widgetPoly();
    const float w = s * 1.30f * 9.f / 16.f, x = cx - w / 2, y = bottom - s;
    if (!poly) return wRect(x, y, w, s, body);
    const auto shape = [&](std::initializer_list<float> p, uint32_t c) {
        float pts[24];
        int n = 0;
        for (const float v : p) {
            if (n >= 24) break;
            pts[n] = n % 2 ? xfY(y + s * v) : xfX(x + w * v);
            ++n;
        }
        poly(pts, n / 2, fade(c, g_style.op));
    };
    shape({0.07f, 0.82f, 0.25f, 0.82f, 0.25f, 1.f, 0.07f, 1.f}, 0x0A0D13FF);
    shape({0.75f, 0.82f, 0.93f, 0.82f, 0.93f, 1.f, 0.75f, 1.f}, 0x0A0D13FF);
    shape({0.24f, 0.08f, 0.76f, 0.08f, 0.88f, 0.44f, 0.97f, 0.52f, 1.f, 0.64f, 0.98f, 0.88f, 0.02f, 0.88f, 0.f, 0.64f, 0.03f, 0.52f, 0.12f, 0.44f}, body);
    shape({0.28f, 0.14f, 0.72f, 0.14f, 0.81f, 0.42f, 0.19f, 0.42f}, 0x0E131CE8);
    shape({0.30f, 0.64f, 0.70f, 0.64f, 0.67f, 0.78f, 0.33f, 0.78f}, 0x0E131CB0);
    shape({0.05f, 0.56f, 0.23f, 0.59f, 0.22f, 0.70f, 0.05f, 0.68f}, lamp);
    shape({0.95f, 0.56f, 0.77f, 0.59f, 0.78f, 0.70f, 0.95f, 0.68f}, lamp);
    if (!siren) return;
    shape({0.30f, -0.03f, 0.50f, -0.03f, 0.50f, 0.08f, 0.30f, 0.08f}, blue ? 0xFF4B4B60 : 0xFF4B4BFF);
    shape({0.50f, -0.03f, 0.70f, -0.03f, 0.70f, 0.08f, 0.50f, 0.08f}, blue ? 0x4C8DFFFF : 0x4C8DFF60);
}
uint32_t mixColour(uint32_t a, uint32_t b, float k) { return shapecore::mixColour(a, b, k); }
void mirrorView(const MirrorState& st, float x, float y, float w, float h, int hour, bool blue) {
    struct Picture {  // what is seen in the glass keeps its colours: a sky is no card
        int was = g_style.design;
        Picture() { if (slate()) g_style.design = D_GLASS; }
        ~Picture() { g_style.design = was; }
    } picture;
    const float gx = x + 0.0020f, gy = y + 0.0036f, gw = w - 0.0040f, gh = h - 0.0072f, ex = gx + gw, ey = gy + gh;  // the glass
    const float cx = gx + gw / 2, horizon = gy + gh * 0.40f;
    const float focus = gw / 2 / std::tan(kMvHalf * 0.01745329f), focusY = focus * 16.f / 9.f;
    const float day = hour >= 8 && hour < 18 ? 1.f : hour >= 6 && hour < 20 ? 0.45f : 0.f;
    const uint32_t sky = mixColour(mixColour(0x0C1424FF, 0xB8785CFF, day > 0.f && day < 1.f ? 1.f : 0.f), 0x7FA3C8FF, day);
    const uint32_t haze = mixColour(0x141B2AFF, 0xA9BACBFF, day), ground = mixColour(0x10140FFF, 0x5A6150FF, day), road = mixColour(0x14171CFF, 0x43474EFF, day);
    // The eye of what is drawn from the lists sits a little ahead of your tail, as with a real mirror: a car in the next lane
    // stays on the glass until it is beside you instead of sliding off to the side while it is still behind.
    float ahead = 0.f;
    const auto px = [&](float side, float back) { return cx + side / (back + ahead) * focus; };
    const auto py = [&](float high, float back) { return horizon + (kMvEye - high) / (back + ahead) * focusY; };
    const auto box = [&](float x0, float y0, float x1, float y1, uint32_t c) {  // cut to the glass
        x0 = std::max(x0, gx), y0 = std::max(y0, gy), x1 = std::min(x1, ex), y1 = std::min(y1, ey);
        if (x1 > x0 && y1 > y0) wRect(x0, y0, x1 - x0, y1 - y0, c);
    };
    const auto quad = [&](float x0, float top0, float low0, float x1, float top1, float low1, uint32_t c) {
        const WidgetPolyFn poly = widgetPoly();
        if (!poly) return box(x0, std::min(top0, top1), x1, std::max(low0, low1), c);
        const float p[8] = {xfX(std::clamp(x0, gx, ex)), xfY(std::clamp(top0, gy, ey)), xfX(std::clamp(x1, gx, ex)), xfY(std::clamp(top1, gy, ey)),
                            xfX(std::clamp(x1, gx, ex)), xfY(std::clamp(low1, gy, ey)), xfX(std::clamp(x0, gx, ex)), xfY(std::clamp(low0, gy, ey))};
        poly(p, 4, fade(c, g_style.op));
    };
    wRect(gx, gy, gw, horizon - gy, sky);
    wRect(gx, horizon - gh * 0.10f, gw, gh * 0.10f, fade(haze, 0.55f));
    wRect(gx, horizon, gw, ey - horizon, ground);
    // the road: 9 m wide, running away behind you, with moving dashes
    // where the game says it is; where it names none (a yard, a field, a crossing) there is only ground
    ahead = kMvAhead;
    const auto middle = [&](float back) { return st.mid + st.bend * back; };
    if (st.road && widgetPoly()) {
        float upY = py(0.f, 60.f), upBack = 60.f;
        for (int i = 1; i <= 16; ++i) {  // in strips, so what runs off the glass is cut there
            const float low = upY + (ey - upY) / static_cast<float>(17 - i), back = kMvEye * focusY / (low - horizon) - ahead;
            const float p[8] = {xfX(std::clamp(px(middle(upBack) - 4.5f, upBack), gx, ex)), xfY(upY), xfX(std::clamp(px(middle(upBack) + 4.5f, upBack), gx, ex)), xfY(upY),
                                xfX(std::clamp(px(middle(back) + 4.5f, back), gx, ex)), xfY(low), xfX(std::clamp(px(middle(back) - 4.5f, back), gx, ex)), xfY(low)};
            widgetPoly()(p, 4, fade(road, g_style.op));
            upY = low, upBack = back;
        }
        for (int i = 0; i < 9; ++i) {
            const float b0 = 4.2f + static_cast<float>(i) * 6.f + std::fmod(st.rolled, 6.f), b1 = b0 + 2.2f;
            if (py(0.f, b0) > ey || px(middle(b1), b1) < gx || px(middle(b1), b1) > ex) continue;
            quad(px(middle(b1) - 0.10f, b1), py(0.f, b1), py(0.f, b0), px(middle(b0) + 0.10f, b0), py(0.f, b1), py(0.f, b0), fade(0xE8E2C8FF, 0.75f * std::clamp(1.f - b0 / 50.f, 0.f, 1.f)));
        }
    }
    // everything by distance, the farthest first
    struct Thing { float back; int kind, i; };
    std::vector<Thing> things;
    for (int i = 0; i < kMvRays; ++i) if (st.rays[i].kind) things.push_back({st.rays[i].dist, 0, i});
    for (size_t i = 0; i < st.cars.size(); ++i) things.push_back({st.cars[i].back, 1, static_cast<int>(i)});
    for (size_t i = 0; i < st.people.size(); ++i) things.push_back({st.people[i].back, 2, static_cast<int>(i)});
    std::sort(things.begin(), things.end(), [](const Thing& a, const Thing& b) { return a.back > b.back; });
    const auto edge = [&](int k) { return cx + std::tan((-kMvHalf + 2.f * kMvHalf * static_cast<float>(k) / kMvRays) * 0.01745329f) * focus; };
    for (const Thing& t : things) {
        const float fog = std::clamp(t.back / 75.f, 0.f, 0.80f), d = std::max(t.back, 1.6f);
        ahead = t.kind ? kMvAhead : 0.f;  // the walls come from rays that start at your tail
        if (t.kind == 0) {
            const Ray& r = st.rays[t.i];
            const float x0 = edge(t.i), x1 = edge(t.i + 1);
            if (r.kind == 3) {  // a post, a sign, a tree
                const float mid = (x0 + x1) / 2, half = std::max(0.0005f, 0.13f / d * focus);
                box(mid - half, py(r.high, d), mid + half, py(0.f, d), mixColour(mixColour(0x1B1F22FF, 0x4B5A4AFF, day), haze, fog));
                box(mid - half * 3.f, py(r.high, d), mid + half * 3.f, py(r.high - std::min(1.2f, r.high * 0.35f), d), mixColour(mixColour(0x20292AFF, 0x5F7A5AFF, day), haze, fog));
                continue;
            }
            // joined to its neighbours when they are the same wall, so it runs in perspective
            const auto meet = [&](int j) {
                if (j < 0 || j >= kMvRays || st.rays[j].kind != r.kind || std::fabs(st.rays[j].dist - r.dist) > 5.f + r.dist * 0.18f) return d;
                return std::max(1.6f, (st.rays[j].dist + r.dist) / 2);
            };
            const float d0 = meet(t.i - 1), d1 = meet(t.i + 1);
            const uint32_t base = r.kind == 2 ? mixColour(0x232A38FF, 0x9C9588FF, day) : mixColour(0x1C2126FF, 0x77766CFF, day);
            const uint32_t c = mixColour(mixColour(base, 0x000000FF, 0.35f * (1.f - r.lit)), haze, fog);
            quad(x0, py(r.high, d0), py(0.f, d0), x1, py(r.high, d1), py(0.f, d1), c);
            if (r.kind == 2 && d < 45.f)  // rows of windows, lit here and there by night
                for (int f = 0; f < 4; ++f) {
                    const float low = 1.4f + 3.2f * static_cast<float>(f), up = low + 1.3f, in = (x1 - x0) * 0.20f;
                    const bool light = day < 0.5f && ((t.i * 7 + f * 5) % 3) == 0;
                    quad(x0 + in, py(up, d0), py(low, d0), x1 - in, py(up, d1), py(low, d1),
                         fade(light ? 0xFFD68AFF : mixColour(0x10151FFF, 0x4E6076FF, day), (light ? 0.85f : 0.55f) * (1.f - fog)));
                }
        } else if (t.kind == 1) {
            const Behind& b = st.cars[static_cast<size_t>(t.i)];
            const float across = std::fabs(std::sin(b.turn * 0.01745329f)), wide = (b.bike ? 0.8f : b.high > 2.3f ? 2.5f : 1.9f) * (1.f - across) + (b.bike ? 2.1f : b.high > 2.3f ? 7.f : 4.4f) * across;
            const float mid = px(b.side, d), half = std::max(0.0010f, wide / 2 / (d + ahead) * focus), low = py(0.f, d), top = py(b.high, d), tall = low - top;
            const uint32_t body = mixColour(b.siren ? 0xE6EAF0FF : mixColour(0x3A4250FF, 0xC4CBD6FF, 0.25f + 0.6f * day), haze, fog * 0.7f), dark = mixColour(0x0B0E13FF, haze, fog * 0.6f);
            box(mid - half * 1.05f, low - tall * 0.05f, mid + half * 1.05f, low + tall * 0.03f, 0x00000070);  // its shadow
            if (b.bike) {
                box(mid - half * 0.45f, low - tall * 0.62f, mid + half * 0.45f, low, dark);
                box(mid - half * 0.70f, top - tall * 0.10f, mid + half * 0.70f, low - tall * 0.50f, body);  // the rider
            } else {
                box(mid - half * 0.94f, low - tall * 0.16f, mid + half * 0.94f, low, dark);                     // wheels
                quad(mid - half * 0.78f, top, low - tall * 0.50f, mid + half * 0.78f, top, low - tall * 0.50f, body);
                box(mid - half, low - tall * 0.60f, mid + half, low - tall * 0.13f, body);
                box(mid - half * 0.68f, top + tall * 0.08f, mid + half * 0.68f, low - tall * 0.60f, dark);      // the windscreen
            }
            if (across < 0.75f) {  // the side that faces you: headlights of whoever follows, else tail lights
                const bool front = std::fabs(b.turn) < 90.f;
                const uint32_t lamp = front ? 0xFFF3CCFF : 0xFF3B30FF;
                const float lw = std::max(0.0009f, half * 0.24f), lh = std::max(0.0014f, tall * 0.13f), ly = low - tall * 0.42f;
                for (const float s : {-1.f, 1.f}) {
                    if (b.bike && s > 0.f) break;
                    const float lx = b.bike ? mid : mid + s * half * 0.76f;
                    if (day < 0.5f && front) wArc(std::clamp(lx, gx + 0.003f, ex - 0.003f), std::clamp(ly + lh / 2, gy + 0.005f, ey - 0.005f), std::min(lh * 1.7f, 0.0100f), 0.f, 90.f, 360.f, fade(lamp, 0.25f));
                    box(lx - lw / 2, ly, lx + lw / 2, ly + lh, fade(lamp, day < 0.5f ? 1.f : 0.80f));
                }
            }
            if (b.siren) {
                box(mid - half * 0.45f, top - tall * 0.10f, mid, top, blue ? 0x4C8DFFFF : 0x24324FFF);
                box(mid, top - tall * 0.10f, mid + half * 0.45f, top, blue ? 0x4F2424FF : 0xFF4B4BFF);
            }
        } else {
            const Someone& s = st.people[static_cast<size_t>(t.i)];
            const float mid = px(s.side, d), unit = focus / (d + ahead), low = py(0.f, d);
            const uint32_t coat = mixColour(mixColour(s.coat, 0x000000FF, 0.55f * (1.f - day)), haze, fog * 0.7f), skin = mixColour(mixColour(0xE0B08EFF, 0x000000FF, 0.45f * (1.f - day)), haze, fog * 0.7f);
            box(mid - 0.17f * unit, py(0.85f, d), mid - 0.03f * unit, low, mixColour(0x20242CFF, haze, fog * 0.7f));
            box(mid + 0.03f * unit, py(0.85f, d), mid + 0.17f * unit, low, mixColour(0x20242CFF, haze, fog * 0.7f));
            box(mid - 0.24f * unit, py(1.48f, d), mid + 0.24f * unit, py(0.80f, d), coat);
            box(mid - 0.10f * unit, py(1.78f, d), mid + 0.10f * unit, py(1.50f, d), skin);
        }
    }
    wRect(gx, gy, gw, gh * 0.07f, 0xFFFFFF14);  // a little shine on the glass
}
void drawMirror(bool preview) {
    if (!preview && (!g_mirrorWidget || g_open || screen() || g_widgetsHidden || !playing())) return;
    MirrorState st;
    int hour = 14;
    if (preview) {
        st.cars = {{-3.2f, 38.f, false}, {3.4f, 21.f, false, 1.45f, 180.f}, {0.4f, 11.f, true}};
        st.road = true, st.mid = -1.8f;
        st.people = {{5.6f, 12.f, 0xB8604CFF}, {-6.4f, 16.f, 0x4C6FB8FF}};
        for (int i = 0; i < kMvRays; ++i)
            if (i < 6 || i > 13) st.rays[i] = {i == 4 || i == 15 ? 3 : i < 6 ? 2 : 1, i < 6 ? 12.f + 3.2f * static_cast<float>(i) : 34.f - 1.4f * static_cast<float>(i), i == 4 || i == 15 ? 5.f : i < 6 ? 14.f : 2.2f, 0.7f};
    } else {
        const Vehicle mine = roadVehicle();
        if (!appear(W_MIRROR, mine.valid() && !rearPicCovers())) return;
        ++g_wheelDrawn;
        if (mine.valid()) mirrorRead(mine);  // else on its way out, with what it showed last
        static ULONGLONG last = 0;
        const ULONGLONG now = GetTickCount64();
        if (mine.valid() && last && now - last < 500) g_mi.rolled = std::fmod(g_mi.rolled + ENTITY::GET_ENTITY_SPEED(mine) * static_cast<float>(now - last) / 1000.f, 6.f);
        last = now;
        st = g_mi;
        hour = clockNow().hours;
        // Read five times a second: in between everything glides, or it moves in jerks (2026-12-22).
        for (Behind& c : st.cars) c.side = static_cast<float>(glide(c.id, c.side, 7.0, 0.02)), c.back = static_cast<float>(glide(c.id + 2, c.back, 7.0, 0.05));
        st.mid = static_cast<float>(glide(0x6D1D, st.mid, 4.0, 0.02)), st.bend = static_cast<float>(glide(0x6D1E, st.bend, 4.0, 0.001));
        for (Someone& c : st.people) c.side = static_cast<float>(glide(c.id, c.side, 7.0, 0.02)), c.back = static_cast<float>(glide(c.id + 2, c.back, 7.0, 0.05));
        if (!st.cars.empty()) stir(W_MIRROR);
    }
    float x, y, w, h;
    mirrorBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_MIRROR), W_MIRROR);
    w /= widgetScale(W_MIRROR), h /= widgetScale(W_MIRROR);
    const int look = preview && g_mirrorLook == 0 ? 0 : mirrorLook();
    if (look < 0) return;
    const bool blue = (GetTickCount64() / 300) % 2 != 0;
    const bool light = pale() && look;
    const uint32_t ink = light ? 0x2B2838FF : 0xF2F5F8FF, words = 0xF2F5F8FF;  // words: wText turns them dark in the light design
    bool anySiren = false;
    float nearest = 1e9f;
    for (const Behind& c : st.cars) anySiren = anySiren || c.siren, nearest = std::min(nearest, c.back);
    if (look == 3) {
        // The glass is a thing in the world with a rim of its own. Nothing is drawn on it or round it: the overlay has another rhythm than the
        // game, so whatever touches the glass slides beside it. The distance and the light of a siren stand below it, in a fixed place.
        if (anySiren) realMirrorSiren(blue, x + w / 2, y + h);
        if (!st.cars.empty() && !g_mirrorBare) realMirrorDistance(nearest, x, y + h);
        return;
    }
    if (look == 0 && g_mirrorLook == 0 && rmWide()) {  // in Arrange, or the glass cannot be made: the drawn view in the same housing
        float ix = x, iy = y, iw = w, ih = h;
        housingIn(ix, iy, iw, ih, 0);
        mirrorView(st, ix, iy, iw, ih, hour, blue);
        ix = x, iy = y, iw = w, ih = h;
        housingIn(ix, iy, iw, ih, modern() ? md::kHousing : anySiren ? (blue ? 0x2A56D8FF : 0xC22A2AFF) : 0x0B0F15FF);
        if (modern()) pRim(ix, iy, iw, ih, 0.0160f, 0.0011f, 0x00000090, 0x00000090), md::mirrorRim(x, y, w, h, 0.0285f, anySiren, blue);
    } else if (look == 0) {
        wRound(x, y, w, h, 0.012f, modern() ? md::kHousing : anySiren ? (blue ? 0x1E3A8AF0 : 0x8A1E1EF0) : slate() ? (slateNow().k.ground & 0xFFFFFF00) | 0xF0 : 0x080B11F0);  // the frame of the mirror
        mirrorView(st, x, y, w, h, hour, blue);
        if (slate()) pRim(x, y, w, h, 0.012f, 0.0012f, slateNow().k.line, slateNow().k.line);
        if (modern()) md::mirrorRim(x, y, w, h, 0.012f, anySiren, blue);
        if (pulse()) pRim(x, y, w, h, 0.012f, 0.0016f, anySiren ? (blue ? 0x4C8DFFFF : 0xFF4B4BFF) : fade(kPulsePink, 0.8f), anySiren ? (blue ? 0x4C8DFF60 : 0xFF4B4B60) : fade(kPulseOrange, 0.8f));
    } else if (look == 2) {
        if (pulse() || slate() || modern()) wCard(x, y, w, h, 0.012f, anySiren ? (blue ? 0x3B7BFFFF : 0xFF3B52FF) : 0);
        else if (g_style.design != D_CLEAR) {
            wRound(x, y, w, h, 0.012f, light ? 0xEEEEF3B8 : 0x080B11A0);
            wRound(x + 0.0012f, y + 0.0020f, w - 0.0024f, h - 0.0040f, 0.010f, anySiren ? (blue ? 0x1E3A8A50 : 0x8A1E1E50) : light ? 0xFFFFFF40 : 0x1A223080);
        }
        // The road behind you: two edges and a dashed middle line that meet far away.
        const float top = y + 0.0075f, floor = y + h - 0.0035f, mid = x + w / 2;
        if (const WidgetPolyFn poly = widgetPoly()) {
            const auto line = [&](float x0, float y0, float x1, float y1, float w0, float w1, uint32_t c) {
                const float p[8] = {xfX(x0 - w0), xfY(y0), xfX(x0 + w0), xfY(y0), xfX(x1 + w1), xfY(y1), xfX(x1 - w1), xfY(y1)};
                poly(p, 4, fade(c, g_style.op));
            };
            const uint32_t edge = fade(ink, 0.30f), dash = fade(ink, 0.22f);
            const float off = st.road ? std::clamp(st.mid / 6.f, -1.f, 1.f) : 0.f, far_ = off * w * 0.045f, near_ = off * w * 0.345f;  // its middle is where the game has it, not under you
            line(mid + far_ - w * 0.034f, top, mid + near_ - w * 0.260f, floor, 0.0002f, 0.0009f, edge);
            line(mid + far_ + w * 0.034f, top, mid + near_ + w * 0.260f, floor, 0.0002f, 0.0009f, edge);
            for (const float t : {0.10f, 0.32f, 0.66f}) {
                const float a = top + (floor - top) * t, b = top + (floor - top) * (t + 0.13f + 0.09f * t);
                line(mid + far_ + (near_ - far_) * t, a, mid + far_ + (near_ - far_) * (t + 0.13f + 0.09f * t), b, 0.0002f + 0.0004f * t, 0.0003f + 0.0005f * t, dash);
            }
        }
        for (const Behind& c : st.cars) {
            const float k = std::clamp(1.f - c.back / 70.f, 0.f, 1.f), deep = k * k, size = 0.0080f + 0.0210f * deep;
            const float bottom = top + (floor - top) * (0.22f + 0.78f * deep), spread = w * (0.045f + 0.300f * deep);
            const float px = mid + std::clamp(c.side / 6.f, -1.45f, 1.45f) * spread;
            const uint32_t tone = c.back < 6.f ? 0xFF6B6BFF : c.back < 11.f ? 0xFFC45AFF : light ? 0x4A5262FF : 0xAAB4C4FF;
            mirrorCar(px, bottom, size, fade(tone, 0.55f + 0.45f * k), fade(0xFFF3CFFF, 0.65f + 0.35f * k), c.siren, blue);
        }
        if (st.cars.empty()) return wText("Clear behind", x + w - 0.0070f, y + 0.0045f, 0.0105f, fade(words, 0.6f), 2);
    } else {
        if (slate() || modern()) wCard(x, y, w, h, 0.012f, anySiren ? (blue ? 0x3B7BFFFF : 0xFF3B52FF) : 0);
        else wRound(x, y, w, h, 0.012f, g_style.design == D_GAME_LIGHT ? 0xEEEEF3B8 : 0x080B11A0);
        if (!slate() && !modern()) wRound(x + 0.0012f, y + 0.0020f, w - 0.0024f, h - 0.0040f, 0.010f, anySiren ? (blue ? 0x1E3A8A50 : 0x8A1E1E50) : 0x1A223080);
        wRect(x + w / 2 - 0.0003f, y + h - 0.0100f, 0.0006f, 0.0060f, fade(ink, 0.35f));  // straight behind you
        for (const Behind& c : st.cars) {
            const float k = std::clamp(1.f - c.back / 70.f, 0.f, 1.f), size = 0.0075f + 0.0190f * k * k;
            const float cw = size * 1.25f * 9.f / 16.f, px = x + w / 2 + std::clamp(c.side / 9.f, -1.f, 1.f) * (w / 2 - cw / 2 - 0.004f);
            const float py = y + 0.0050f + (h - 0.0100f - size) * (0.25f + 0.75f * k);
            wRound(px - cw / 2, py, cw, size, 0.003f, c.siren ? (blue ? 0x4C8DFFFF : 0xFF4B4BFF) : fade(ink, 0.45f + 0.55f * k));
        }
        if (st.cars.empty()) return wText("Clear behind", x + w / 2, y + 0.0155f, 0.0120f, fade(words, 0.6f), 1);
    }
    if (st.cars.empty() || g_mirrorBare) return;
    const std::string b = mirrorMetres(nearest);
    if (look == 0 && g_mirrorLook == 0 && rmWide()) {  // within the opening, off its round corner
        housingIn(x, y, w, h, 0);
        x -= 0.0050f, y += 0.0040f;
    }
    if (look == 0 && modern()) return md::mirrorFar(x + w - 0.0060f, y + 0.0062f, b, nearest < 6.f ? md::kBad : nearest < 11.f ? md::kWarn : md::kText);
    if (look == 0) wRound(x + w - 0.0285f, y + 0.0060f, 0.0245f, 0.0150f, 0.004f, slate() ? vhwlook::groundOf(slateNow(), 1.f) : 0x080B1190);
    wText(b.c_str(), x + w - 0.0070f, y + (look == 1 || look == 2 ? 0.0045f : 0.0070f), 0.0115f, nearColour(nearest, words), 2);
}

// ---- Reversing camera ------------------------------------------------------------------------------------------------
// While the car rolls backwards a script camera looks back. 2026-12-22, reported: it came and went ten times a second (the
// widgets' check for scenes took it for one, see ownCamera) and could not be set. Now it starts only out of a standstill,
// so a crash that throws the car back is no reversing, and its start, place, stay and what keeps it away are rows.
int g_rearStart = 1, g_rearView = 0, g_rearStay = 1, g_rearNot = 1;
bool g_rearSoft = true;
int g_rearHandle = -1;
ULONGLONG g_rearSince = 0;
// 2026-12-22, asked for: a picture from behind the car as in a real one, with parking lines (rear_picture.inc).
int g_rearHow = 0, g_rearPlace = 0, g_rearSize = 1, g_rearLines = 2;  // the whole view, a small picture, or that one always
bool g_rearPic = false;                         // the small picture is wanted now
float g_rearTail = 2.4f, g_rearHalf = 0.95f, g_rearGround = -0.55f, g_rearCurve = 0.f;  // the car: its end, half its width, the ground under its middle, how it steers
vhmirror::Rear g_rearEye;                       // the camera of either kind, in the car's own frame
bool rearOn() { return g_rearHandle >= 0 || g_rearPic; }
int rearHow();  // real_mirror.inc: g_rearHow, or the whole view while no glass can show the small picture
void rearMeasure(const Vehicle& mine);
void rearSteer(const Vehicle& mine, float turn, float speed);
void rearCamOff(const char* why, bool soft = false) {
    if (!rearOn()) return;
    g_rearPic = false;
    if (g_rearHandle >= 0) {
        CAM::RENDER_SCRIPT_CAMS(FALSE, soft ? TRUE : FALSE, soft ? 350 : 0, TRUE, FALSE, 0);
        if (CAM::DOES_CAM_EXIST(g_rearHandle)) CAM::DESTROY_CAM(g_rearHandle, FALSE);
    }
    g_rearHandle = -1;
    static int logs = 0;
    if (logs++ < 20) logLine((std::string("VINCO: reversing camera: off (") + why + ")").c_str());
}
void rearCamTick() {
    const Vehicle mine = g_rearCam ? roadVehicle() : Vehicle{};
    static ULONGLONG blockedUntil = 0;  // looked around: not again before the car stood or drove forward
    static bool blocked = false;
    const int how = rearHow();
    static int asked = 0;  // the small picture was chosen, but no glass can show it: said once each time it is chosen
    if (g_rearCam && g_rearHow != asked && (asked = g_rearHow) > 0 && !how)
        notify("Reversing camera: no mirror glass shows the small picture yet, so the whole view turns instead");
    const bool pic = how > 0, steady = how == 2;  // the small picture leaves the view alone, so the menu and the wide view may stay
    if (!g_rearCam || !mine.valid() || (g_open && !steady) || g_freecam || (g_wideFov && !pic) || vstudio::g_open || screen() || !playing()) {
        g_rearSince = 0;
        return rearCamOff(!g_rearCam ? "switched off" : !mine.valid() ? "not at the wheel" : "another camera or screen");
    }
    // metres a second backwards: how far the car moved against its nose since the last tick
    static Vector3 last{};
    static ULONGLONG lastAt = 0, stoodAt = 0, stoodSince = 0;
    static float back = 0.f, heading0 = 0.f;
    const ULONGLONG now = GetTickCount64();
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(mine, FALSE), fwd = ENTITY::GET_ENTITY_FORWARD_VECTOR(mine);
    if (lastAt && now > lastAt && now - lastAt < 500) {
        const float dt = static_cast<float>(now - lastAt) / 1000.f;
        const float now_ = -((pos.x - last.x) * fwd.x + (pos.y - last.y) * fwd.y) / dt;
        back = 0.6f * back + 0.4f * now_;
        if (rearOn()) rearSteer(mine, compassWrap(headingDeg(mine) - heading0) * 0.0174533f / dt, -now_);
    } else if (!lastAt || now - lastAt >= 500) back = 0.f;
    if (now != lastAt) last = pos, lastAt = now, heading0 = headingDeg(mine);
    if (rearOn() && g_rearPic != pic) rearCamOff("another picture was chosen");
    if (steady) {
        static Vehicle measured{};
        if (PED::IS_PED_ON_ANY_BIKE(meNow())) return rearCamOff("a motorcycle");
        if (!g_rearPic || !(measured == mine)) {
            rearMeasure(mine), measured = mine;
            if (!g_rearPic) logLine("VINCO: reversing camera: small picture on, always");
            g_rearPic = true;
        }
        return;
    }
    if (std::fabs(back) < 0.7f) {  // standing: from here it may reverse
        if (!stoodSince) stoodSince = now;
        if (now - stoodSince >= 180) stoodAt = now;
    } else stoodSince = 0;
    if (back < -0.7f) stoodAt = 0;  // driving forward
    if (back < 0.3f && now > blockedUntil) blocked = false;
    const bool gas = keyHeld('W') || vhpad::gas();  // forward asked for: whatever the car does, that is no reversing
    const char* keep = nullptr;
    if (g_rearNot >= 1 && keyHeld(VK_RBUTTON)) keep = "aiming";
    else if (g_rearNot >= 2 && PLAYER::GET_PLAYER_WANTED_LEVEL(meNow()) > 0) keep = "wanted";
    static float lookAt = 0.f;
    static bool lookSet = false;
    if (g_rearNot >= 3) {  // the game's own camera turns with the mouse, also while ours is up
        const float yaw = CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f) - headingDeg(mine);
        if (!rearOn() || !lookSet) lookAt = yaw, lookSet = rearOn();
        else if (std::fabs(compassWrap(yaw - lookAt)) > 25.f) keep = "you look around", blocked = true, blockedUntil = now + 500;
    } else lookSet = false;
    constexpr float kFrom[3] = {0.8f, 1.1f, 2.2f};
    constexpr ULONGLONG kAfter[3] = {300, 700, 1200}, kStay[4] = {500, 1000, 2000, 4000};
    const int start = std::clamp(g_rearStart, 0, 2);
    if (!rearOn()) {
        if (keep || blocked || gas || back < kFrom[start] || !stoodAt || now - stoodAt > 6000 || PED::IS_PED_ON_ANY_BIKE(meNow())) { g_rearSince = 0; return; }
        if (!g_rearSince) g_rearSince = now;
        if (now - g_rearSince < kAfter[start]) return;
        rearMeasure(mine);
        if (pic) g_rearPic = true;
        else {
            g_rearHandle = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
            if (g_rearHandle < 0) { g_rearCam = 0, ::vhfault::guard(::vhfault::Guard::rearCamera); return notify("Reversing camera: the game gave no camera - switched off"); }
            CAM::SET_CAM_ACTIVE(g_rearHandle, TRUE);
        }
        g_rearSince = 0;
        static int logs = 0;
        char b[140];
        snprintf(b, sizeof(b), "VINCO: reversing camera: on (%.1f m/s back, tail %.1f m, half width %.2f m, %s %d)", back, g_rearTail, g_rearHalf, pic ? "small picture" : "view", g_rearView);
        if (logs++ < 20) logLine(b);
        lookSet = false;
    } else if (g_rearHandle >= 0 && !CAM::DOES_CAM_EXIST(g_rearHandle)) {
        g_rearHandle = -1;  // the game took it back
        return;
    } else if (keep || gas || back < -0.7f) {
        g_rearSince = 0;
        return rearCamOff(keep ? keep : "driving forward", g_rearSoft);
    } else if (back < 0.25f) {
        if (!g_rearSince) g_rearSince = now;
        if (now - g_rearSince > kStay[std::clamp(g_rearStay, 0, 3)]) { g_rearSince = 0; return rearCamOff("no longer rolling back", g_rearSoft); }
    } else g_rearSince = 0;
    if (g_rearHandle < 0) return;  // the small picture: placed with its glass, real_mirror.inc
    const float tail = g_rearTail;
    // placed every tick, no attach call needed: behind the car's middle, above it, how far down it looks, field of view
    const float kSpot[4][4] = {{tail + 0.10f, 0.35f, -14.f, 78.f}, {tail - 0.45f, 0.95f, -19.f, 80.f}, {tail * 0.35f, 2.60f, -33.f, 82.f}, {-(tail + 2.2f), 2.30f, -13.f, 62.f}};
    const float* spot = kSpot[std::clamp(g_rearView, 0, 3)];
    const float heading = headingDeg(mine);
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(mine, vec(0.f, -spot[0], spot[1]));
    CAM::SET_CAM_FOV(g_rearHandle, spot[3]);
    CAM::SET_CAM_COORD(g_rearHandle, at, FALSE);
    const float slope = std::asin(std::clamp(fwd.z, -1.f, 1.f)) * 57.29578f;  // nose up: what is behind lies lower
    CAM::SET_CAM_ROT(g_rearHandle, vec(degToRot(spot[2] - slope), 0.f, degToRot(wrap180(heading + 180.f))), 2, FALSE);
    const float down = -spot[2] * 0.0174533f, half = std::tan(spot[3] * 0.5f * 0.0174533f);
    g_rearEye = {{0.f, -spot[0], spot[1]}, {0.f, -std::cos(down), -std::sin(down)}, {0.f, -std::sin(down), std::cos(down)}, half * 16.f / 9.f, half};
    static int shown = -1;
    if (shown != g_rearHandle) {  // shown once it stands in its place, so nothing jumps
        shown = g_rearHandle;
        CAM::RENDER_SCRIPT_CAMS(TRUE, g_rearSoft ? TRUE : FALSE, g_rearSoft ? 350 : 0, TRUE, FALSE, 0);
    }
}

#include "real_mirror.inc"
#include "rear_picture.inc"

// ---- Rows and the tick -----------------------------------------------------------------------------------------------
extern int g_talk;  // talk_menu.inc
extern bool g_gameFirst;  // game_people.inc
void minimapRows(std::vector<MenuRow>& add);  // minimap_widget.inc
void hudRows() {
    auto& rows = g_book.sheets[MISC_P].rows;
    size_t at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].caption == "Money widget") return;  // already there
        if (rows[i].caption == "Weapon widget") at = i + 1;
    }
    std::vector<MenuRow> add;
    add.push_back(oneOf("Money widget", &g_moneyWidget, {"Off", "When the amount changes", "Always"}).explain(
                            "Wallet and bank account as the game keeps them, and for a few seconds what was just paid or earned, "
                            "green or red. With loot a third line: what you made since the raid began (while you are wanted) and the "
                            "cash in a bag you carry, amber until the stars are gone. Only reads. In testing."));
    add.push_back(oneOf("Compass widget", &g_compassWidget, {"Off", "On"}).explain(
                            "A slim compass at the top centre, where the game's own bar sits: the tape turns with the direction you "
                            "look in, with the heading in degrees, the game's time, and your waypoint as a mark with its distance. Only reads. In testing."));
    add.push_back(oneOf("Street names", &g_streetNames, {"Off", "When the street changes", "Always"}).explain(
                            "The road you are on, the crossing road and the part of town, under the compass or in its place at the top centre. "
                            "When the street changes: for a few seconds each time. The road comes from the game; the part of town is the nearest "
                            "one on our map, so it can be off by a block. Size, look and place as the Compass in Arrange. In testing."));
    add.push_back(oneOf("Rear-view widget", &g_mirrorWidget, {"Off", "In a vehicle"}).explain(
                            "A rear-view mirror on the screen: the vehicles and people behind you, where they are and how close, and "
                            "with the drawn view also buildings, walls and posts. The first picture is a real mirror of the game, the others are "
                            "drawn from what the game knows. In testing."));
    add.push_back(oneOf("Rear-view picture", &g_mirrorLook, {"Real mirror", "Drawn view", "Simple blocks", "Small cars"}).explain(
                            "Real mirror: a mirror object of the game hangs about five metres ahead of the camera and reflects what is "
                            "behind you. It is a ray-traced reflection: ray tracing has to be on, and its quality is the mirror's quality. "
                            "How sharp it is depends on your graphics settings: the resolution, the upscaling and the ray tracing. A low "
                            "setting makes it soft, above all while you drive, and this menu cannot change that. "
                            "As in any flat mirror things have their true size, so a car close behind your bumper is below its edge. It is away "
                            "while it cannot hang: you look back, another camera, or a low ceiling or a lorry is in the way. In the view "
                            "from inside there is none, the car has its own mirror. In testing. Drawn view: no mirror but a drawing, with the road, the sky by the time of day, vehicles by "
                            "their size with their lights, people, and the buildings, walls and posts that rays from your car meet. Simple blocks: the first look, one block for every "
                            "vehicle, a little lighter on the game. Small cars: as light, with a small car for every vehicle on a road, "
                            "amber and red when it is close."));
    std::vector<std::string> glasses;
    for (const GlassModel& g : kGlasses) glasses.push_back(g.name);
    add.push_back(oneOf("Real mirror: model", &g_rmGlass, glasses).explain(
                            "Which mirror of the game hangs there. Wide interior mirror: the shape of the one in a car, with a slim "
                            "rim. Hand mirror: small and almost square. Curved mirror: round, shows much more, but everything smaller. "
                            "All three have shown the road behind the camera in the game (2026-12-22)."));
    add.push_back(lab(oneOf("Real mirror: picture", &g_rmPhase, {"Reflection", "The game's mirror picture"}),
                      "What the wide interior mirror shows. Reflection: the ray-traced one, as before. The game's mirror picture: the scene is drawn a second time from the mirror, as the game does for its bathroom mirrors, with a picture point for every point on the screen. In the evening it showed the road behind you clearly and sharply (2026-12-25); at noon its colours turned blue and pink, and it costs frames. Only this mirror changes, no reflection elsewhere. If the game does not draw it, the reflection comes back by itself."));
    add.push_back(lab(oneOf("Real mirror: steadying", &g_rmHold, {"Reckoned ahead", "Set in every picture"}),
                      "How the mirror is kept in its place while you drive. Reckoned ahead: the menu works out where the camera will be at the next picture, as before; the faster you drive, the more the glass trembles. Set in every picture: VINCOHook puts the glass once more when the game knows the camera of that picture, so it should hang still, and its rim with it. In the game it was no calmer than the first way so far (2026-12-31). If it cannot be used here, the first way comes back by itself."));
    add.push_back(oneOf("Reversing camera", &g_rearCam, {"Off", "While reversing"}).explain(
                      "While the car rolls backwards, the view moves to its tail and looks back; it returns once the car no longer "
                      "rolls back. Only after the car stood for a moment, so not when a crash throws it back, and never on a "
                      "motorcycle. Uses a script camera, as Wide field of view does, and steps aside for free camera and wide view. Or a "
                      "small picture from the tail with parking lines: Reversing camera: picture."));
    add.push_back(oneOf("Reversing camera: picture", &g_rearHow, {"The whole view turns", "A small picture", "A small picture, always on"}).explain(
                            "A small picture: your view stays as it is, and a screen shows what a camera at the tail of your car sees, as "
                            "in a real car. No mirror glass of the game has shown that picture yet (tried on 2026-12-22, the frame stayed "
                            "empty). Until one does, the whole view turns instead, whichever of the three you choose."));
    add.push_back(oneOf("Reversing camera: place", &g_rearPlace, {"Where the mirror sits", "Top centre", "Bottom centre", "Right side"}).explain(
                            "Where the small picture hangs. Where the mirror sits: the Rear-view widget makes room for it while it is on."));
    add.push_back(oneOf("Reversing camera: size", &g_rearSize, {"Small", "Medium", "Large"}).explain(
                            "How wide the small picture is. Its height follows the glass."));
    add.push_back(oneOf("Reversing camera: parking lines", &g_rearLines, {"Off", "Fixed lines", "Fixed lines and your path"}).explain(
                            "Lines on the road behind your car, as wide as it is: red up to 0.8 m, amber up to 2 m, green up to 4 m. Your path, in "
                            "blue, bends with how the car turns. In the small picture and when the whole view turns. In testing."));
    add.push_back(oneOf("Reversing camera: starts", &g_rearStart, {"Quickly", "Normally", "Late"}).explain(
                            "Quickly: from 3 kph after 0.3 s. Normally: from 4 kph after 0.7 s. Late: from 8 kph after 1.2 s, so a "
                            "short push back does not switch the view."));
    add.push_back(oneOf("Reversing camera: view", &g_rearView, {"At the bumper", "On the boot", "From above", "Over the whole car"}).explain(
                            "Where the camera sits. Over the whole car: in front of it and above, so you see your car and what is behind it."));
    add.push_back(oneOf("Reversing camera: stays", &g_rearStay, {"0.5 seconds", "1 second", "2 seconds", "4 seconds"}).explain(
                            "How long the view stays after the car stopped rolling back. Driving forward always ends it at once."));
    add.push_back(oneOf("Reversing camera: not while", &g_rearNot, {"Always allowed", "Aiming", "Aiming or wanted", "Aiming, wanted or looking around"}).explain(
                            "What keeps the camera away or ends it: the right mouse button, stars, or turning the view with the mouse."));
    add.push_back(onOff("Reversing camera: soft change", &g_rearSoft).explain(
                            "The view glides to the back and returns in a third of a second. OFF: it cuts."));
    add.push_back(oneOf("Status widget: story values", &g_statusStory, {"Hidden", "Fold out to the right", "Fold out to the left", "Fold out below", "Fold out above", "Their own widget"}).explain(
                            "The relationship and the two criminal profiles as a part of the status widget: hidden, folded out to a "
                            "side, or as a widget of their own as before. When they are seen follows Story meters widget. Also in "
                            "Arrange: click the status widget. In testing."));
    add.push_back(onOff("Widget magnet", &g_magnet).explain(
                            "While you arrange, a widget catches on its neighbours, side by side or edge to edge, and on the margins "
                            "and the middle of the screen. Hold Alt to place it freely."));
    add.push_back(oneOf("Game prompts with the HUD hidden", &g_gamePrompts, {"Never", "While the game asks for a key"}).explain(
                            "The game draws its key prompts together with its HUD. While it asks for one (talk to somebody, break "
                            "free, open a door), its HUD is drawn for that moment, so the prompt is seen. In testing."));
    add.push_back(lab(oneOf("Games of one key", &g_keyGames, {"You press", "The menu presses"}),
                            "Cloning a car's key, breaking a lock, forcing a driver out: the game wants one key again and again. You press: with the "
                            "HUD hidden the game's display stands meanwhile, so you see what it wants. The menu presses: it goes on with the key "
                            "you began with, for eight seconds at most, and stops as soon as you sit in a vehicle or press another key. Not tried in the game yet."));
    add.push_back(onOff("Pickup hint in our look", &g_pickupLook).explain(
                            "The game's key hint for picking something up (cigarettes, a bottle) in the look of our own hints, beside you. The "
                            "game's own is hidden only while ours stands there: for some seconds while you stand still, else you see the game's. On foot, with keyboard and mouse, never in a mission. In testing."));
    add.push_back(oneOf("Tips of the game", &vhpanels::g_tips, {"Off", "In our look", "The game's own"}).explain(
                            "The boxes with advice that the game shows while you play. Off: none of them. In our look: as a note of ours, and the "
                            "game's box goes as soon as ours stands. What we cannot read stays the game's. In a mission they are always the game's, and "
                            "the texts that explain a control are never touched. The game's own settings stay as they are. In testing."));
    add.push_back(oneOf("Hints of VINCO and its mods", &vhpanels::g_boxes, {"In our look", "The game's own box"}).explain(
                            "Hints, tips and short messages of the mods: as a note of ours, or in the boxes of the game as before. In testing."));
    add.push_back(oneOf("Training results", &vhpanels::g_training, {"Also in our look", "Only the game's own"}).explain(
                            "Strength, cardio and focus: a note of ours with the level and a bar when a workout counts or a level comes or goes. The "
                            "game's own window at the bottom right stays, no way is known to hide it alone. In testing."));
    add.push_back(oneOf("Talk menu", &g_talk, {"Off", "Short right click", "Short right click, no hint on the screen"}).explain(
                            "On foot with empty hands: look at a person up to four metres away, with no wall or closed door between you, and click the right "
                            "button briefly. A small menu opens beside "
                            "them: greet, compliment, small talk, $20, come along, wait, apologise, insult, threaten, send away. "
                            "They react by how they feel about you. The game's own focus on them stays away meanwhile, except for people of the story or of an event. In testing."));
    add.push_back(onOff("The game's own talk comes first", &g_gameFirst).explain(
                            "Some people of the street bring an event of the game and wait for one of its two answers. Whoever the game wants something "
                            "of is left alone by our talk window and the mods, and an open window closes. The game's two answers also stand at "
                            "its end: choose one, and the person is the game's for a minute. In testing."));
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(std::min(at, rows.size())), add.begin(), add.end());
    // How the widgets move, and what the speedometer shows beside the speed (2026-12-22): under the skin of all widgets.
    add.clear();
    at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].caption == "Skin for all widgets") at = i + 1;
    add.push_back(oneOf("What is shown when", &g_sceneMode, {"As before", "Calm", "Little", "Everything"}).explain(
                            "Which displays stand on the screen in which situation. Calm: what you need now, the rest is faint or away, and news wait "
                            "until a fight, a chase or a talk is over. Little: only what matters at this moment. Everything: all of it, always. "
                            "As before: every widget by its own row alone. For a single widget: Arrange widgets, click it, Shown. In testing."));
    add.push_back(oneOf("Widget motion", &g_motion, {"Off", "Calm", "Full"}).explain(
                            "Calm: bars, rings and amounts glide to their new value, widgets fade in and out. Full: they also slide in "
                            "from their edge, a bar shows for a moment what it just lost, symbols swell when something drops, the round "
                            "just fired lights up. Off: everything changes at once. Costs nothing while nothing changes."));
    add.push_back(onOff("Widgets step back when idle", &g_stepBack).explain(
                            "A widget about which nothing has changed for six seconds fades to less than half and comes back at once when "
                            "something does. Low values, a wanted level, a waypoint and a moving car keep theirs at full strength."));
    add.push_back(oneOf("Notification place", &g_toastPlace, {"Bottom left", "Top left", "Top centre", "Top right", "Bottom right"},
                                   [](int) { if (::g_open) notify("Notifications appear here now"); }).explain(
                            "Where news and the cards appear, so they do not cover a widget you keep in that corner."));
    add.push_back(oneOf("Notification style", &vhpanels::g_cards, {"Panels", "Cards as before"},
                                   [](int) { notify("Notifications look like this now"); }).explain(
                            "Panels: results low in the middle, news in a corner, warnings at the top, each in its own place and clear of your "
                            "widgets. Cards: everything in one corner, as before. Questions, calls and jobs of the mods always use the panels. In testing."));
    add.push_back(oneOf("Talk and message windows", &vhpanels::g_look, {"Small and see-through", "As before"}).explain(
                            "How questions, calls, what somebody says, news, results, warnings, job lines and the guide card look. Small and "
                            "see-through: beside whom it is about, never over your own figure, and you see the game through it. As before: "
                            "larger and solid. The hint for a key is the same in both. Works at once. In testing: not yet seen in the game."));
    add.push_back(oneOf("Panel text size", &vhpanels::g_textSize, {"Small", "Normal", "Large", "Very large"},
                                   [](int) { notify("This is how large the text is now"); }).explain(
                            "The text of notifications, conversations, calls and prompts."));
    add.push_back(oneOf("Panel time", &vhpanels::g_timePick, {"Short", "Normal", "Long"}).explain(
                            "How long notifications stay. A question that waits for your answer keeps its own time."));
    add.push_back(oneOf("Amount of messages", &vhpanels::g_show, {"Everything", "Normal", "Little"}).explain(
                            "How much the menu and the mods tell you on the screen. Normal: two notes at a time, the others wait their turn, and what says "
                            "nothing new or comes too late is only kept. Little: dangers, money and the answers to your keys. Everything: three at a time, "
                            "nothing is left out. Questions, hints for a key, job lines, dangers and money always show. All of it can be read again on the "
                            "phone: Today > Past notes."));
    add.push_back(oneOf("Answer key: yes", &vhpanels::g_yes, vhpanels::kYesKeys).explain(
                            "Accepts a call or an offer of a mod. It belongs to the panel only while one is open; the game has it otherwise."));
    add.push_back(oneOf("Answer key: no", &vhpanels::g_no, vhpanels::kNoKeys).explain(
                            "Turns a call or an offer down."));
    add.push_back(oneOf("Use key at a prompt", &vhpanels::g_use, vhpanels::kUseKeys).explain(
                            "Uses what a mod's prompt offers, such as filling up. When the game asks for a key itself, its own goes first."));
    add.push_back(onOff("Phone apps", &vhphoneui::g_on).explain(
                            "Apps of the mods on the phone: the game's phone key opens them, and so does a tap on their own key. That key also changes "
                            "between them and the game's own phone, its calls and its apps. During a mission the game's key brings the game's phone. Only "
                            "one is on the screen at a time, and a call goes first. Not while you drive. In testing."));
    add.push_back(oneOf("Phone apps key", &vhphoneui::g_key, vhphoneui::kKeys).explain(
                            "Opens and closes the apps. With the phone in your pocket a short tap takes it out for them; held down, the key stays the game's."));
    add.push_back(oneOf("Phone size", &vhphoneui::g_look, {"Larger", "As before", "Larger, each app by itself"}).explain(
                            "The phone our apps are on. Larger: fifteen apps with tabs, big letters, and it follows Panel text size and your colours. As before: the "
                            "smaller one, as high as Phone apps size says. Each app by itself: the larger one without tabs. Works at once. In testing."));
    add.push_back(oneOf("Phone apps size", &vhphoneui::g_size, {"As the phone", "Larger", "Very large"}).explain(
                            "Only with Phone size on As before. As the phone: in its place and as high as it is."));
    add.push_back(onOff("Screens of the mods", &vhscreens::g_all).explain(
                            "Shops, cash machines and counters of the mods as windows of their own, with mouse, keyboard or pad. Never in a "
                            "mission, and gone at once when you are wanted, hurt or attacked. OFF: none of them opens, and what the game has of its "
                            "own shows as before. Works at once. In testing: not yet seen in the game."));
    add.push_back(onOff("Screens for shops", &vhscreens::g_on[vhscreen::SHOPS]).explain(
                            "Those that lie over a shop of the game. Leaving one leaves the shop. OFF: the game's own shop menu. In testing."));
    add.push_back(onOff("Screens for cash machines", &vhscreens::g_on[vhscreen::MACHINES]).explain(
                            "Those that lie over a cash machine of the game. OFF: the game's own display. In testing."));
    add.push_back(onOff("Screens for other places", &vhscreens::g_on[vhscreen::PLACES]).explain(
                            "Those that open where the game has no screen of its own, such as a counter or a workshop of a mod. In testing."));
    add.push_back(oneOf("Shop windows", &vhscreens::g_windows, {"As designed", "Card", "Strip", "Full page"}).explain(
                            "How large the windows of shops, counters and machines are. Card: at the right side, only as large as it needs. Strip: along "
                            "the bottom. In both you go on seeing the place. Full page: over the whole picture. As designed: a strip at the bank, a "
                            "card everywhere else. The panel text size counts for card and strip. Works at once. In testing: not yet seen in the game."));
    add.push_back(oneOf("How solid small windows are", &vhscreens::g_solid, {"0 %", "10 %", "20 %", "30 %", "40 %", "50 %", "60 %", "70 %", "80 %", "90 %", "100 %"}).explain(
                            "How dense the ground of the small windows is: shops as a card or a strip, and what is "
                            "said and reported while you play. The "
                            "less, the more you see of the game. Behind words it is always denser, so that they stay readable. Over a shop menu of the "
                            "game the window stays nearly solid, and High contrast keeps it dense. In testing."));
    add.push_back(onOff("Speed limit sign", &g_limitSign).explain(
                            "The limit of the road you are on as a small sign at the speedometer, in the unit of your widgets. It turns red "
                            "when you are more than a tenth over it, and is gone where a road has none. Read from the game."));
    add.push_back(onOff("Warning lights in the speedometer", &g_warnLights).explain(
                            "Small lights in the dial: the engine (amber when it is off, red when it is badly damaged), a burst tyre and the "
                            "handbrake. Only what is on is shown. In testing."));
    minimapRows(add);
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(std::min(at, rows.size())), add.begin(), add.end());
}
// VODKA's F5 switches "on foot" controls on and off, also in a car: W and S then no longer drive, and nothing on the
// screen says so (2026-12-22, seen in its log). A word about it when F5 is pressed at the wheel.
void footKeyHint() {
    static bool was = false;
    static ULONGLONG said = 0;
    const bool down = keyHeld(VK_F5);
    if (down && !was && GetTickCount64() - said > 20000 && playing() && myVehicle().valid() && runsOnVodka()) {
        said = GetTickCount64();
        notify("F5 is the game layer's on-foot switch: if W and S no longer drive, press F5 again");
    }
    was = down;
}
void talkTick();  // talk_menu.inc
void minimapHideTick();  // minimap_widget.inc
void talkStop();
void talkDraw(bool preview);
void moreRows();  // more_widgets.inc
void hudTick(uint32_t n) {
    if (n % 120 == 1) hudRows(), moreRows(), ::captureLateStartValues();  // again now and then: the pages may have been built anew
    static int place = 0;
    if (place != g_toastPlace) {
        place = g_toastPlace;
        overlaySetToastPlace(place);
    }
    rearCamTick();
    realMirrorTick();
    footKeyHint();
    talkTick();
    minimapHideTick();
}
void hudStop() { rearCamOff("the menu unloads"); realMirrorGone("the menu unloads"); talkStop(); }
void drawWeaponOnly(bool preview);  // weapon_widget.inc
void drawWeapon(bool preview) {     // called by the menu every frame, and by the arrange screen with preview
    drawWeaponOnly(preview);
    if (preview) return;
    drawMoney(false);
    drawMirror(false);
    drawCompass(false);  // over the mirror's mount
    drawRear();
    VH_PERF_CALL("gs.moreWidgets", drawMore(false));
    drawRadio(false);
    drawTrip(false);
    talkDraw(false);
}
