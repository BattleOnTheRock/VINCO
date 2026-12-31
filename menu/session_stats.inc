// Session stats (2026-12-19): what you did this session and in all sessions, as a card on Home. Read only: the game is
// asked once a second for your position, speed, cash, wanted level and whether you are alive; the menu adds it up.
// - Play time counts only in the world (not in the pause menu, a shop or a loading screen).
// - Distance: the moves between two reads, driven or on foot; a move of more than 350 m in a second is a teleport
//   (the menu's, a load, an arrest) and does not count.
// - Money: every rise of the cash is earned, every fall is spent (money the menu or a Lua mod pays in counts too); the
//   first read after a loading screen only syncs, so loading another save is no income.
// - Wanted levels shaken off: the stars went to zero while you were alive and not moved far (an arrest moves you to a
//   police station: that is no escape). A level the menu clears counts too.
// The all-time totals live in VINCO_Stats.ini beside the menu (written once a minute and when they are reset).
// Keep that file when you update, or the totals start again at zero.
namespace vhstats {

struct Totals {
    double playS = 0, driveM = 0, footM = 0, earned = 0, spent = 0;
    float topMs = 0;  // top speed in a vehicle, m/s
    int shaken = 0, deaths = 0;
};
Totals g_session, g_total;
KeptFile g_file;
bool g_dirty = false;
ULONGLONG g_nextRead = 0, g_nextSave = 0, g_lastAt = 0, g_jumpAt = 0;
Vector3 g_lastPos{};
bool g_havePos = false, g_wasDead = false;
int64_t g_lastCash = -1;
int g_lastWanted = 0;

std::filesystem::path statsPath() { return menuFile(L"VINCO_Stats.ini"); }

// While another program holds the file nothing is written, or the totals would start again. What was counted until it can be read is added.
void load() {
    const bool known = g_file.read(statsPath(), [](std::string_view line) {
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) return;
        const std::string_view key = line.substr(0, eq);
        const double v = std::atof(std::string(line.substr(eq + 1)).c_str());
        if (!std::isfinite(v) || v < 0) return;
        if (key == "play_seconds") g_total.playS += v;
        else if (key == "driven_m") g_total.driveM += v;
        else if (key == "on_foot_m") g_total.footM += v;
        else if (key == "earned") g_total.earned += v;
        else if (key == "spent") g_total.spent += v;
        else if (key == "top_speed_ms") g_total.topMs = std::max(g_total.topMs, static_cast<float>(v));
        else if (key == "wanted_shaken") g_total.shaken += static_cast<int>(v);
        else if (key == "deaths") g_total.deaths += static_cast<int>(v);
    });
    if (known) logLine("VINCO: session stats: all-time totals read from VINCO_Stats.ini");
}

void save() {
    char b[512];
    snprintf(b, sizeof(b),
             "; VINCO session stats, all sessions. Keep this file when you update, or the totals start again.\n"
             "[total]\nplay_seconds=%.0f\ndriven_m=%.0f\non_foot_m=%.0f\nearned=%.0f\nspent=%.0f\ntop_speed_ms=%.2f\n"
             "wanted_shaken=%d\ndeaths=%d\n",
             g_total.playS, g_total.driveM, g_total.footM, g_total.earned, g_total.spent, g_total.topMs,
             g_total.shaken, g_total.deaths);
    if (g_file.write(statsPath(), b)) g_dirty = false;
}

void resetAll() {
    if (!g_file.known()) return notify("Session stats: VINCO_Stats.ini is in use by another program, so nothing is changed");
    g_total = Totals{};
    g_session = Totals{};
    g_dirty = true;
    save();
    notify("Session stats: all-time totals reset");
}

template <class F> void both(F&& f) { f(g_session); f(g_total); }

void tick() {
    const ULONGLONG now = GetTickCount64();
    if (now < g_nextRead) return;
    g_nextRead = now + 1000;
    if (!g_file.known()) load();
    if (g_dirty && now >= g_nextSave) {
        g_nextSave = now + 60000;
        save();
    }
    const Entity p = me();
    if (vhgs::screen() || !ENTITY::DOES_ENTITY_EXIST(p)) {  // pause menu, shop, loading: nothing counts, cash re-syncs
        g_lastCash = -1;
        g_havePos = false;
        g_lastAt = 0;
        return;
    }
    const double dt = g_lastAt ? std::min(5.0, (now - g_lastAt) / 1000.0) : 0.0;
    g_lastAt = now;
    both([&](Totals& t) { t.playS += dt; });
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const Vehicle v = myVehicle();
    if (g_havePos) {
        const float dx = pos.x - g_lastPos.x, dy = pos.y - g_lastPos.y, dz = pos.z - g_lastPos.z;
        const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!std::isfinite(d) || d > 350.0) g_jumpAt = now;  // a teleport, a load or an arrest
        else if (d > 0.3) both([&](Totals& t) { (v.valid() ? t.driveM : t.footM) += d; });
    }
    g_lastPos = pos;
    g_havePos = true;
    if (v.valid()) {
        const float s = ENTITY::GET_ENTITY_SPEED(v);
        if (std::isfinite(s) && s < 150.f) both([&](Totals& t) { t.topMs = std::max(t.topMs, s); });
    }
    const int64_t cash = vinco::ledger::cash();
    if (cash >= 0 && g_lastCash >= 0 && cash != g_lastCash) {
        const double diff = static_cast<double>(cash - g_lastCash);
        both([&](Totals& t) { (diff > 0 ? t.earned : t.spent) += std::abs(diff); });
    }
    g_lastCash = cash;
    const bool dead = ENTITY::IS_ENTITY_DEAD(p);
    if (dead && !g_wasDead) both([](Totals& t) { ++t.deaths; });
    g_wasDead = dead;
    const int wanted = dead ? 0 : PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    if (g_lastWanted > 0 && wanted == 0 && !dead && now - g_jumpAt > 10000) both([](Totals& t) { ++t.shaken; });
    g_lastWanted = wanted;
    g_dirty = true;
}

std::string hours(double s) {
    const long m = static_cast<long>(s / 60.0);
    char b[32];
    if (m >= 60) snprintf(b, sizeof(b), "%ld h %02ld min", m / 60, m % 60);
    else snprintf(b, sizeof(b), "%ld min", m);
    return b;
}
std::string dist(double m) {
    char b[32];
    if (vhgs::g_unit) snprintf(b, sizeof(b), "%.1f mi", m / 1609.344);
    else snprintf(b, sizeof(b), "%.1f km", m / 1000.0);
    return b;
}
std::string speed(float ms) {
    char b[32];
    snprintf(b, sizeof(b), "%.0f %s", ms * (vhgs::g_unit ? 2.23694f : 3.6f), vhgs::g_unit ? "mph" : "kph");
    return b;
}
#include "forward/K1.stats.inc"

// Home, right column, under the weather card: label, this session, all sessions.
float drawHomeCard(float x, float y, float w) {
    if (!g_file.known() && !g_file.unread()) load();  // held: tick() asks again
    constexpr float row = 18.f;
    struct Line { const char* label; std::string now, all; };
    const Line lines[] = {
        {"Play time", hours(g_session.playS), hours(g_total.playS)},
        {"Driven", dist(g_session.driveM), dist(g_total.driveM)},
        {"On foot", dist(g_session.footM), dist(g_total.footM)},
        {"Top speed", speed(g_session.topMs), speed(g_total.topMs)},
        {"Money earned", money(g_session.earned), money(g_total.earned)},
        {"Money spent", money(g_session.spent), money(g_total.spent)},
        {"Wanted shaken off", std::to_string(g_session.shaken), std::to_string(g_total.shaken)},
        {"Deaths", std::to_string(g_session.deaths), std::to_string(g_total.deaths)},
    };
    const auto keep = vhhub::wrapTo("Keep this file when you update, or the totals start again.", 11.f, w - 6, 2);  // wider than the card in one line
    const float h = 36.f + row * (sizeof(lines) / sizeof(lines[0])) + 25.f + 15.f * static_cast<float>(keep.size());
    const vhhub::Rect card{x - 8, y, w + 16, h};
    if (vhtheme::modern()) vhdeck::plate(card, vhdeck::kRowFill, vhdeck::kEdge, vhdeck::kRadRow);
    else vhhub::softR(card, vhui::kSelected, vhui::kRadControl);
    const float c1 = x + w * 0.70f, c2 = x + w - 6;  // right edges of the two value columns
    vhui::kicker("Session stats", x + 6, y + 10, vhui::kSoft);
    vhhub::T("THIS SESSION", c1, y + 11, 10.f, vhui::kMuted, 2);
    vhhub::T("ALL TIME", c2, y + 11, 10.f, vhui::kMuted, 2);
    float ly = y + 34;
    for (const auto& l : lines) {
        vhhub::T(l.label, x + 6, ly, 12.f, vhui::kSoft);
        vhhub::T(l.now, c1, ly, 12.f, vhui::kText, 2);
        vhhub::T(l.all, c2, ly, 12.f, vhui::kText, 2);
        ly += row;
    }
    vhhub::TCin("Kept in VINCO_Stats.ini beside the menu.", x + 6, ly + 5, 14.f, 11.f, w - 6, vhui::kMuted, 0);
    float ky = ly + 20;
    for (const auto& l : keep) vhhub::TCin(l, x + 6, ky, 14.f, 11.f, w - 6, vhui::kMuted, 0), ky += 15.f;
    return h + 12.f;
}

}  // namespace vhstats
