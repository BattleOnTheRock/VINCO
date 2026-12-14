// GUI design templates for the ViceMenu redesign.
//
// Renders mock screens through the overlay's own paint code (Direct2D +
// DirectWrite, the same drawRect/drawText primitives the menu uses), so every
// template is implementable 1:1 in menu/menu.cpp. All values are SAMPLE DATA.
//   guimockup.exe <output directory>
#include "../src/overlay.cpp"

#include <cmath>
#include <cstdarg>
#include <cstring>
#include <string>

bool cursorPositionRaw(POINT* point) { return point && GetCursorPos(point) != FALSE; }
BOOL clipCursorRaw(const RECT* rect) { return ClipCursor(rect); }
BOOL setCursorPosRaw(int x, int y) { return SetCursorPos(x, y); }
int gameCursorWish() { return -1; }
int showCursorRaw(BOOL show) { return ShowCursor(show); }
void vhLog(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
const std::wstring& vhDir() {
    static std::wstring d = L".";
    return d;
}

namespace {

// ---------------------------------------------------------------- primitives
// Templates are laid out in 1920x1080 reference pixels; the overlay API takes
// window fractions, so these helpers only convert units.
constexpr float W = 1920.f, H = 1080.f;
void R(float x, float y, float w, float h, uint32_t c) { drawRect(x / W, y / H, w / W, h / H, c); }
void T(const char* s, float x, float y, float px, uint32_t c, int align = 0) { drawText(s, x / W, y / H, px / H, c, align); }
// Text vertically centred in the band [y, y + h] (Segoe UI line height ~1.33 em).
void TC(const char* s, float x, float y, float h, float px, uint32_t c, int align = 0) {
    T(s, x, y + (h - px * 1.33f) * 0.5f, px, c, align);
}
void frame(float x, float y, float w, float h, uint32_t c, float t = 1.f) {
    R(x, y, w, t, c);
    R(x, y + h - t, w, t, c);
    R(x, y + t, t, h - 2 * t, c);
    R(x + w - t, y + t, t, h - 2 * t, c);
}
uint32_t A(uint32_t c, uint32_t a) { return (c & 0xFFFFFF00u) | (a & 0xFF); }
uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t r = 0;
    for (int s = 0; s < 32; s += 8) {
        const float ca = static_cast<float>((a >> s) & 255), cb = static_cast<float>((b >> s) & 255);
        r |= static_cast<uint32_t>(ca + (cb - ca) * t + 0.5f) << s;
    }
    return r;
}
uint32_t g_seed = 1234567u;
float rnd() {
    g_seed = g_seed * 1664525u + 1013904223u;
    return static_cast<float>(g_seed >> 8) / 16777216.f;
}
// Diagonal strokes from small squares (the overlay has no lines/rotation).
void stroke(float x0, float y0, float x1, float y1, float t0, float t1, uint32_t c) {
    const float dx = x1 - x0, dy = y1 - y0;
    const int n = std::max(1, static_cast<int>(std::sqrt(dx * dx + dy * dy) / 2.f));
    for (int i = 0; i <= n; ++i) {
        const float k = static_cast<float>(i) / n, t = t0 + (t1 - t0) * k;
        R(x0 + dx * k - t / 2, y0 + dy * k - t / 2, t, t, c);
    }
}

// ---------------------------------------------------------------- game scene
// Stands in for the game behind the overlay: dusk sky, retro sun, skyline,
// water and palms. Only there so the templates are judged in context.
void palm(float bx, float by, float h, float lean) {
    const uint32_t c = 0x07040CFF;
    float px = bx, py = by;
    for (int i = 1; i <= 60; ++i) {
        const float t = i / 60.f;
        const float cx = bx + lean * 0.15f, cy = by - h * 0.5f;
        const float x = (1 - t) * (1 - t) * bx + 2 * (1 - t) * t * cx + t * t * (bx + lean);
        const float y = (1 - t) * (1 - t) * by + 2 * (1 - t) * t * cy + t * t * (by - h);
        stroke(px, py, x, y, 18 - 9 * t, 18 - 9 * t, c);
        px = x;
        py = y;
    }
    const float ox = bx + lean, oy = by - h;
    const float angles[] = {-2.9f, -2.5f, -2.05f, -1.5f, -1.05f, -0.6f, -0.2f, 2.8f, 0.25f};
    for (float a : angles) {
        const float L = 150 + 40 * rnd();
        const float ex = ox + std::cos(a) * L, ey = oy + std::sin(a) * L * 0.45f + 95;
        const float cx = ox + std::cos(a) * L * 0.55f, cy = oy - 55;
        float lx = ox, ly = oy;
        for (int i = 1; i <= 40; ++i) {
            const float t = i / 40.f;
            const float x = (1 - t) * (1 - t) * ox + 2 * (1 - t) * t * cx + t * t * ex;
            const float y = (1 - t) * (1 - t) * oy + 2 * (1 - t) * t * cy + t * t * ey;
            stroke(lx, ly, x, y, 9 - 6 * t, 9 - 6 * t, c);
            if (i % 3 == 0) {
                const float len = 30 * (1 - t) + 8;
                const float dir = std::cos(a) >= 0 ? 1.f : -1.f;
                stroke(x, y, x + dir * len * 0.35f, y + len, 3, 1.5f, c);
                stroke(x, y, x - dir * len * 0.25f, y + len * 0.8f, 3, 1.5f, c);
            }
            lx = x;
            ly = y;
        }
    }
}

void scene() {
    g_seed = 1234567u;
    const float horizon = 640;
    const uint32_t stop[] = {0x0D0826FF, 0x3B1456FF, 0x9C2F6EFF, 0xE8566AFF, 0xFFA25CFF};
    const float at[] = {0.f, 0.4f, 0.68f, 0.88f, 1.f};
    for (float y = 0; y < horizon; y += 4) {
        const float t = y / horizon;
        int k = 0;
        while (k < 3 && t > at[k + 1]) ++k;
        R(0, y, W, 4, mix(stop[k], stop[k + 1], (t - at[k]) / (at[k + 1] - at[k])));
    }
    for (int i = 0; i < 90; ++i) R(rnd() * W, rnd() * 260, 2, 2, A(0xFFFFFFFF, 40 + static_cast<uint32_t>(rnd() * 120)));
    // Retro sun with horizontal cuts.
    const float sx = 1380, sy = 540, r = 190;
    for (float dy = -r; dy < r; dy += 3) {
        const float y = sy + dy;
        if (y + 3 > horizon) break;
        bool cut = false;
        for (int g = 0; g < 6; ++g) {
            const float gy = sy - 10 + g * 18, gt = 2.f + g * 1.6f;
            if (y + 3 > gy && y < gy + gt) cut = true;
        }
        if (cut) continue;
        const float hw = std::sqrt(std::max(0.f, r * r - dy * dy));
        R(sx - hw, y, hw * 2, 3, mix(0xFFE27AFF, 0xFF4E8AFF, (dy + r) / (2 * r)));
    }
    // Skyline.
    for (float x = -20; x < W;) {
        const float w = 40 + rnd() * 90;
        const float tall = (x > 300 && x < 900) ? 1.6f : 1.f;
        const float h = (60 + rnd() * 200) * tall;
        R(x, horizon - h, w, h, 0x0C0716FF);
        if (rnd() < 0.3f) R(x + w / 2, horizon - h - 34, 2, 34, 0x0C0716FF);
        for (float wy = horizon - h + 10; wy < horizon - 8; wy += 14)
            for (float wx = x + 6; wx < x + w - 8; wx += 10)
                if (rnd() < 0.16f) R(wx, wy, 4, 6, 0xFFC98A90);
        x += w + 2 + rnd() * 6;
    }
    // Water + sun reflection.
    for (float y = horizon; y < H; y += 4) R(0, y, W, 4, mix(0x2A1140FF, 0x05040AFF, (y - horizon) / (H - horizon)));
    for (float y = horizon + 4; y < horizon + 300; y += 7) {
        const float t = (y - horizon) / 300.f;
        const float w = 260 * (1 - t) * (0.55f + 0.45f * rnd());
        R(sx - w / 2 + (rnd() - 0.5f) * 40, y, w, 2, A(mix(0xFFC27AFF, 0xFF4E8AFF, t), static_cast<uint32_t>(200 * (1 - t))));
    }
    R(0, 1010, W, 70, 0x040308FF);
    palm(1760, 1080, 600, -70);
    palm(1590, 1080, 440, 50);
    palm(980, 1080, 360, -40);
}

// ------------------------------------------------------------- shared data
struct Cand {
    const char* cat;
    const char* key;
    const char* status;
    int conf, passes, sightings, indiv;
    const char* seen;
};
const Cand kCands[] = {
    {"NPC", "0x8A31F0C2D4E57B19", "VALIDATED", 86, 7, 23, 5, "12 s"},
    {"VEH", "0x3D45E1E69EC09232", "VALIDATED", 92, 9, 31, 4, "4 s"},
    {"ANM", "0x74F3A9C0E15B2D68", "VALIDATED", 79, 5, 11, 3, "25 s"},
    {"ANM", "0x1F0B77A3C9E2D640", "REPEATED", 61, 3, 6, 2, "40 s"},
    {"PROP", "0xA0C5E8F2B4D61937", "REPEATED", 55, 3, 4, 2, "1 min"},
    {"VEH", "0x2B8D6F1A4C9E3075", "OBSERVED", 33, 2, 3, 2, "8 s"},
    {"PROP", "0x6C2E91D0B37A4F85", "OBSERVED", 38, 2, 2, 1, "1 min"},
    {"NPC", "0x52D8E4A1F07C3B96", "NEW", 14, 1, 1, 1, "5 s"},
    {"NPC", "0xC41A7E09D3B5F268", "NEW", 12, 1, 2, 1, "9 s"},
    {"VEH", "0x0E7A3C5B9D2F1864", "ACCEPTED", 100, 12, 44, 6, "2 min"},
    {"NPC", "0x9B4C1E7F2A6D8053", "REJECTED", 0, 4, 9, 1, "3 min"},
    {"NPC", "0x37E0B5D9A2C84F16", "VALIDATED", 81, 6, 17, 4, "30 s"},
};
uint32_t catColour(const char* c) {
    if (!strcmp(c, "VEH")) return 0x00E3DCFF;
    if (!strcmp(c, "NPC")) return 0xFF7AB8FF;
    if (!strcmp(c, "ANM")) return 0x9BE564FF;
    return 0xF2C56BFF;
}
uint32_t statusColour(const char* s) {
    if (!strcmp(s, "NEW")) return 0x8394AAFF;
    if (!strcmp(s, "OBSERVED")) return 0x6FA8FFFF;
    if (!strcmp(s, "REPEATED")) return 0xB98CFFFF;
    if (!strcmp(s, "VALIDATED")) return 0x57E2A5FF;
    if (!strcmp(s, "ACCEPTED")) return 0x00E3DCFF;
    return 0xFF5D6CFF;
}

// ============================================================ VARIANT A
// "Command Center": evolution of the 0.3.4 three-column layout. Top status
// bar, grouped navigation with badges, dense centre content, page-specific
// context rail instead of a global status column, key legend footer.
namespace va {
constexpr uint32_t BG = 0x0A0F19F2, BAR = 0x0F1724FA, NAV = 0x0C121DFA, CARD = 0x111B29F4, CARD2 = 0x16233AF4,
                   LINE = 0x22324AFF, CY = 0x00E3DCFF, TXT = 0xEAF1F8FF, MUT = 0x8394AAFF, DIM = 0x5D6E84FF,
                   GRN = 0x57E2A5FF, AMB = 0xF2C56BFF, RED = 0xFF5D6CFF, BLU = 0x6FA8FFFF;
constexpr float CX = 324, CW = 1144, RX = 1484, RW = 372;

void chip(float x, float y, float w, float h, uint32_t c, const char* s, float px = 11.5f) {
    R(x, y, w, h, A(c, 0x2E));
    TC(s, x + w / 2, y, h, px, c, 1);
}
void toggle(float xr, float cy, bool on) {
    const float w = 46, h = 24, x = xr - w, y = cy - h / 2;
    if (on) {
        R(x, y, w, h, CY);
        R(x + w - 21, y + 3, 18, 18, 0x06222AFF);
    } else {
        R(x, y, w, h, 0x243246FF);
        R(x + 3, y + 3, 18, 18, MUT);
    }
}
void choice(float xr, float cy, const char* v, float w = 170) {
    const float x = xr - w, y = cy - 14;
    R(x, y, w, 28, CARD2);
    TC("\xE2\x80\xB9", x + 12, y, 28, 18, MUT);
    TC(v, x + w / 2, y, 28, 13.5f, TXT, 1);
    TC("\xE2\x80\xBA", xr - 12, y, 28, 18, MUT, 2);
}
void action(float xr, float cy, const char* s = "RUN  \xE2\x80\xBA") {
    const float w = 78, x = xr - w, y = cy - 13;
    frame(x, y, w, 26, A(CY, 0x90));
    TC(s, x + w / 2, y, 26, 11.5f, CY, 1);
}
float key(float x, float cy, const char* k, const char* label, uint32_t kc = TXT) {
    const float w = 14 + static_cast<float>(strlen(k)) * 7.4f;
    R(x, cy - 11, w, 22, 0x1C2838FF);
    frame(x, cy - 11, w, 22, 0x2C3D54FF);
    TC(k, x + w / 2, cy - 11, 22, 11.5f, kc, 1);
    T(label, x + w + 8, cy - 8.5f, 12.5f, MUT);
    return x + w + 8 + static_cast<float>(strlen(label)) * 6.9f + 22;
}
void sep(float x, float y, float w) { R(x, y, w, 1, LINE); }

void chrome(const char* group, const char* page, int activeNav) {
    R(48, 44, 1824, 992, BG);
    // Top status bar.
    R(48, 44, 1824, 64, BAR);
    R(48, 106, 300, 2, CY);
    R(348, 106, 300, 2, A(CY, 0x70));
    R(648, 106, 1224, 2, LINE);
    TC("VICEHOOK", 76, 44, 62, 26, CY);
    chip(226, 64, 62, 22, MUT, "0.3.6");
    R(308, 60, 1, 32, LINE);
    TC(group, 330, 44, 62, 13, MUT);
    TC("\xE2\x80\xBA", 330 + static_cast<float>(strlen(group)) * 9.2f + 10, 44, 62, 16, DIM);
    TC(page, 330 + static_cast<float>(strlen(group)) * 9.2f + 30, 44, 62, 15, TXT);
    TC("BUILD 1794606036", 1848, 44, 62, 12, MUT, 2);
    R(1590, 62, 124, 26, A(GRN, 0x26));
    TC("\xE2\x97\x8F  LOGGER ON", 1652, 62, 26, 11.5f, GRN, 1);
    R(1466, 62, 112, 26, CARD2);
    TC("SCAN 2.1 ms", 1522, 62, 26, 11.5f, TXT, 1);

    // Navigation.
    R(48, 108, 260, 892, NAV);
    R(308, 108, 1, 892, LINE);
    struct N {
        const char* label;
        const char* badge;
        uint32_t badgeColour;
    };
    const char* groups[] = {"OVERVIEW", "PLAYER", "GARAGE", "DISCOVERY", "WORLD", "SYSTEM"};
    const N entries[6][6] = {
        {{"Dashboard", nullptr, 0}},
        {{"Player", "4", MUT}, {"Weapons / Loadouts", nullptr, 0}, {"Weapon Library", "86", DIM}},
        {{"Vehicle Controls", "2", MUT}, {"Vehicle Hangar", "128", DIM}},
        {{"NPC Library", "64", DIM}, {"Animal Library", "9", DIM}, {"Prop Library", "312", DIM},
         {"Candidates", "12", AMB}, {"Discovery Logger", "\xE2\x97\x8F", GRN}},
        {{"Teleport", nullptr, 0}, {"Time", nullptr, 0}, {"Weather", nullptr, 0}, {"World", nullptr, 0}, {"Misc", nullptr, 0}},
        {{"Cash / Account", nullptr, 0}, {"Settings", nullptr, 0}},
    };
    const int counts[] = {1, 3, 2, 5, 5, 2};
    float y = 122;
    int index = 0;
    for (int g = 0; g < 6; ++g) {
        TC(groups[g], 72, y, 26, 11, DIM);
        y += 28;
        for (int e = 0; e < counts[g]; ++e, ++index) {
            const N& n = entries[g][e];
            const bool active = index == activeNav;
            if (active) {
                R(56, y, 244, 34, A(CY, 0x1E));
                R(56, y, 3, 34, CY);
            }
            TC(n.label, 74, y, 34, 15, active ? CY : (index == 0 && activeNav != 0 ? TXT : 0xC5D0DCFF));
            if (n.badge) {
                if (n.badgeColour == AMB) {
                    R(256, y + 7, 34, 20, A(AMB, 0x30));
                    TC(n.badge, 273, y + 7, 20, 11.5f, AMB, 1);
                } else {
                    TC(n.badge, 290, y, 34, 12, n.badgeColour, 2);
                }
            }
            y += 35;
        }
        y += 8;
    }
    T("F4  \xC2\xB7  hide menu", 72, 968, 11.5f, DIM);

    // Footer.
    R(48, 1000, 1824, 36, BAR);
    R(48, 1000, 1824, 1, LINE);
    float x = 72;
    x = key(x, 1018, "NUM 8/2", "Navigate");
    x = key(x, 1018, "NUM 4/6", "Adjust");
    x = key(x, 1018, "NUM 5", "Select");
    x = key(x, 1018, "NUM 0", "Back");
    x = key(x, 1018, "F4", "Hide");
    R(x - 6, 1008, 1, 20, LINE);
    x += 16;
    x = key(x, 1018, "A", "Select", 0x6BD96BFF);
    x = key(x, 1018, "B", "Back", 0xFF6464FF);
    x = key(x, 1018, "LB/RB", "Group");
    TC("MOCKUP  \xC2\xB7  SAMPLE DATA", 1848, 1000, 36, 11.5f, DIM, 2);
}
void title(const char* t, const char* sub, const char* right = nullptr) {
    T(t, CX, 120, 28, TXT);
    T(sub, CX, 162, 13.5f, MUT);
    if (right) T(right, CX + CW, 134, 13, MUT, 2);
}
void rail(const char* heading) {
    R(RX, 124, RW, 860, 0x0E1522F4);
    R(RX, 124, RW, 2, A(CY, 0x60));
    T(heading, RX + 20, 142, 12, MUT);
}
void bar(float x, float y, float w, float h, float f, uint32_t c, uint32_t track = 0x1E2B3CFF) {
    R(x, y, w, h, track);
    R(x, y, w * std::clamp(f, 0.f, 1.f), h, c);
}
void label(const char* s, float y) { T(s, RX + 20, y, 11, DIM); }

// --- A1 Dashboard
void dashboard() {
    chrome("OVERVIEW", "Dashboard", 0);
    title("Dashboard", "Session overview  \xC2\xB7  story mode  \xC2\xB7  catalogue and discovery at a glance",
          "Last scan 4 s ago");
    struct Kpi {
        const char* label;
        const char* value;
        const char* delta;
        int named, total;
        uint32_t c;
    };
    const Kpi kpi[] = {{"VEHICLE HANGAR", "128", "+6 this session", 12, 128, CY},
                       {"NPC LIBRARY", "64", "+3 this session", 9, 64, 0xFF7AB8FF},
                       {"ANIMAL LIBRARY", "9", "new in 0.3.5", 2, 9, 0x9BE564FF},
                       {"PROP LIBRARY", "312", "+21 this session", 40, 312, AMB}};
    for (int i = 0; i < 4; ++i) {
        const float x = CX + i * 290.f, y = 196, w = 274, h = 128;
        R(x, y, w, h, CARD);
        R(x, y, w, 3, kpi[i].c);
        T(kpi[i].label, x + 18, y + 16, 11.5f, MUT);
        T(kpi[i].delta, x + w - 18, y + 17, 11.5f, GRN, 2);
        T(kpi[i].value, x + 18, y + 32, 40, TXT);
        char b[64];
        snprintf(b, sizeof b, "Named %d / %d", kpi[i].named, kpi[i].total);
        T(b, x + 18, y + 92, 12, MUT);
        bar(x + 18, y + 114, w - 36, 4, static_cast<float>(kpi[i].named) / kpi[i].total, kpi[i].c);
    }

    T("DISCOVERY PIPELINE", CX, 344, 12, MUT);
    T("peds H2/S2  \xC2\xB7  vehicles H2/S2  \xC2\xB7  2.1 ms", CX + CW, 344, 12, DIM, 2);
    struct Stage {
        const char* label;
        const char* value;
        const char* sub;
        uint32_t c;
    };
    const Stage st[] = {{"DISCOVERY", "96", "entities this pass", BLU},     {"VALIDATION", "71", "valid  \xC2\xB7  25 rejected", BLU},
                        {"MODEL ID", "71", "64-bit model keys", BLU},       {"CANDIDATES", "44", "tracked models", 0xB98CFFFF},
                        {"SCORING", "12", "validated, ready", GRN},          {"LIBRARY", "5", "imported (manual)", CY}};
    for (int i = 0; i < 6; ++i) {
        const float x = CX + i * 195.f, y = 370, w = 167, h = 104;
        R(x, y, w, h, CARD);
        R(x, y + h - 3, w, 3, st[i].c);
        T(st[i].label, x + 14, y + 12, 11, MUT);
        T(st[i].value, x + 14, y + 28, 30, TXT);
        T(st[i].sub, x + 14, y + 72, 11.5f, MUT);
        if (i < 5) TC("\xE2\x80\xBA", x + w + 14, y, h, 26, DIM, 1);
    }
    T("\xE2\x97\x8F", CX, 489, 12, GRN);
    T("Verdict OK  \xE2\x80\x94  peds: 13 NPC \xC2\xB7 2 animals \xC2\xB7 1 player skipped     vehicles: 9 valid     errors: 0",
      CX + 20, 486, 13, TXT);

    // Quick toggles.
    float x = CX, y = 526;
    R(x, y, 556, 458, CARD);
    T("QUICK TOGGLES", x + 18, y + 16, 12, MUT);
    T("pin any toggle with NUM 9", x + 538, y + 16, 11.5f, DIM, 2);
    struct Q {
        const char* label;
        const char* page;
        int on;  // -1 = action
    };
    const Q q[] = {{"God mode", "Player", 1},          {"Never wanted", "Player", 1},
                   {"Indestructible", "Vehicle", 0},   {"Auto repair", "Vehicle", 1},
                   {"Discovery Logger", "Discovery", 1}, {"Freeze time", "Time", 0},
                   {"Super jump", "Player", 0},        {"To waypoint", "Teleport", -1}};
    for (int i = 0; i < 8; ++i) {
        const float tx = x + 16 + (i % 2) * 270.f, ty = y + 48 + (i / 2) * 98.f;
        R(tx, ty, 254, 86, q[i].on == 1 ? A(CY, 0x14) : CARD2);
        if (q[i].on == 1) R(tx, ty, 3, 86, CY);
        T(q[i].label, tx + 16, ty + 18, 15, TXT);
        T(q[i].page, tx + 16, ty + 46, 12, MUT);
        if (q[i].on >= 0)
            toggle(tx + 254 - 16, ty + 43, q[i].on == 1);
        else
            action(tx + 254 - 16, ty + 43, "GO  \xE2\x80\xBA");
    }

    // Recent candidates.
    x = CX + 572;
    R(x, y, 572, 458, CARD);
    T("RECENT CANDIDATES", x + 18, y + 16, 12, MUT);
    T("Open Candidates  \xE2\x80\xBA", x + 554, y + 16, 12, CY, 2);
    T("TYPE", x + 18, y + 50, 10.5f, DIM);
    T("MODEL KEY", x + 92, y + 50, 10.5f, DIM);
    T("STATUS", x + 296, y + 50, 10.5f, DIM);
    T("CONF.", x + 420, y + 50, 10.5f, DIM);
    T("SEEN", x + 554, y + 50, 10.5f, DIM, 2);
    for (int i = 0; i < 9; ++i) {
        const Cand& c = kCands[i];
        const float ry = y + 74 + i * 42.f;
        if (i) R(x + 16, ry, 540, 1, 0x1A2638FF);
        chip(x + 18, ry + 10, 54, 22, catColour(c.cat), c.cat, 11);
        TC(c.key, x + 92, ry, 42, 13.5f, TXT);
        chip(x + 296, ry + 10, 104, 22, statusColour(c.status), c.status, 10.5f);
        bar(x + 420, ry + 19, 60, 4, c.conf / 100.f, statusColour(c.status));
        char b[16];
        snprintf(b, sizeof b, "%d%%", c.conf);
        TC(b, x + 488, ry, 42, 12, MUT);
        TC(c.seen, x + 554, ry, 42, 12, MUT, 2);
    }

    // Context rail.
    rail("LIVE STATUS");
    const float px = RX + 20, pr = RX + RW - 20;
    label("PLAYER", 176);
    T("Health", px, 196, 13, TXT);
    T("92%", pr, 196, 13, MUT, 2);
    bar(px, 220, RW - 40, 6, 0.92f, GRN);
    T("Armor", px, 236, 13, TXT);
    T("40%", pr, 236, 13, MUT, 2);
    bar(px, 260, RW - 40, 6, 0.40f, BLU);
    T("Wanted", px, 276, 13, TXT);
    T("\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86   locked", pr, 275, 13, AMB, 2);
    sep(px, 310, RW - 40);
    label("VEHICLE", 326);
    T("On foot", px, 346, 15, TXT);
    T("Last: Unresolved model 0x3D45E1E69EC09232", px, 372, 12, MUT);
    sep(px, 402, RW - 40);
    label("WORLD", 418);
    T("21:40   \xC2\xB7   Clear   \xC2\xB7   time running", px, 438, 13.5f, TXT);
    sep(px, 472, RW - 40);
    label("DISCOVERY LOGGER", 488);
    chip(pr - 52, 484, 52, 22, GRN, "ON", 11);
    T("Interval 5 s  \xC2\xB7  scan #148  \xC2\xB7  layout H2/S2", px, 514, 13, TXT);
    T("SCAN TIME, LAST 24 PASSES", px, 548, 10.5f, DIM);
    const float ms[] = {1.6f, 1.8f, 2.4f, 1.7f, 1.9f, 2.0f, 1.5f, 2.8f, 2.2f, 1.9f, 1.7f, 1.8f,
                        2.1f, 1.6f, 1.9f, 2.5f, 2.0f, 1.8f, 1.7f, 2.2f, 1.9f, 1.8f, 2.0f, 2.1f};
    for (int i = 0; i < 24; ++i) {
        const float h = ms[i] / 3.f * 60;
        R(px + i * 14.f, 630 - h, 10, h, i == 23 ? CY : A(CY, 0x70));
    }
    T("avg 1.9 ms  \xC2\xB7  max 2.8 ms  \xC2\xB7  budget 4 ms", px, 640, 12, MUT);
    sep(px, 672, RW - 40);
    label("FILES", 688);
    struct F {
        const char* n;
        const char* v;
        float f;
    };
    const F files[] = {{"ViceHook_Catalog.tsv", "513 models", -1},
                       {"ViceHook_Candidates.tsv", "44 rows", -1},
                       {"ViceHook_Discovery.log", "412 KB / 1 MB", 0.41f},
                       {"ViceHook_Discoveries.jsonl", "1.3 / 2 MB", 0.65f}};
    float fy = 710;
    for (const F& f : files) {
        T(f.n, px, fy, 12.5f, TXT);
        T(f.v, pr, fy, 12, MUT, 2);
        if (f.f >= 0) {
            bar(px, fy + 22, RW - 40, 3, f.f, f.f > 0.6f ? AMB : CY);
            fy += 40;
        } else {
            fy += 30;
        }
    }
    T("\xE2\x9C\x93  Saved by worker 4 s ago", px, 948, 12, GRN);
}

// --- A2 Player (list page, two columns + hints)
struct Row {
    const char* label;
    const char* hint;
    int kind;  // 0 toggle, 1 choice, 2 action, 3 link
    bool on;
    const char* value;
};
void rowA(float x, float y, float w, const Row& r, bool sel) {
    const float h = 56;
    if (sel) {
        R(x, y, w, h, A(CY, 0x1C));
        R(x, y, 3, h, CY);
    } else {
        R(x + 12, y + h - 1, w - 24, 1, 0x1A2638FF);
    }
    T(r.label, x + 20, y + 8, 15.5f, sel ? 0xFFFFFFFF : TXT);
    T(r.hint, x + 20, y + 31, 12, MUT);
    const float xr = x + w - 16, cy = y + h / 2;
    if (r.kind == 0) toggle(xr, cy, r.on);
    if (r.kind == 1) choice(xr, cy, r.value);
    if (r.kind == 2) action(xr, cy);
    if (r.kind == 3) TC("\xE2\x80\xBA", xr, y, h, 22, MUT, 2);
}
void section(float x, float y, float w, const char* s) {
    T(s, x + 4, y + 14, 11, DIM);
    R(x + 4, y + 34, w - 8, 1, LINE);
}

void player() {
    chrome("PLAYER", "Player", 1);
    title("Player", "17 controls  \xC2\xB7  4 active  \xC2\xB7  grouped by purpose", "NUM 9  pin to Quick Toggles");
    const Row left[] = {
        {"God mode", "Invincible, cannot be damaged", 0, true, nullptr},
        {"Never wanted", "Max wanted level locked to 0", 0, true, nullptr},
        {"Police ignore you", "Police do not react to crimes", 0, false, nullptr},
        {"Everyone ignores you", "Peds and police ignore the player", 0, false, nullptr},
        {"No ragdoll", "Stay on your feet after impacts", 0, true, nullptr},
        {"Invisible", "Player model hidden", 0, false, nullptr},
        {"Clear wanted level", "Removes the current stars", 2, false, nullptr},
        {"Wanted level to set", "Used by Set wanted level", 1, false, "3"},
        {"Set wanted level", "Apply the chosen level now", 2, false, nullptr},
    };
    const Row right[] = {
        {"Unlimited stamina", "Sprint and swim without limit", 0, true, nullptr},
        {"Fast run", "Overrides the move rate", 0, false, nullptr},
        {"Run speed", "Multiplier used by Fast run", 1, false, "x1.50"},
        {"Super jump", "Higher jumps every frame", 0, false, nullptr},
        {"Freeze in place", "Locks the player position", 0, false, nullptr},
        {"Heal and restore vitals", "Health, armor and vitals to full", 2, false, nullptr},
        {"Launch up", "Applies upward force", 2, false, nullptr},
        {"Bring the other character here", "Teleports the second protagonist", 2, false, nullptr},
    };
    const float w = 564;
    float y = 196;
    section(CX, y, w, "PROTECTION");
    y += 40;
    for (int i = 0; i < 6; ++i, y += 56) rowA(CX, y, w, left[i], i == 0);
    y += 8;
    section(CX, y, w, "WANTED LEVEL");
    y += 40;
    for (int i = 6; i < 9; ++i, y += 56) rowA(CX, y, w, left[i], false);
    y = 196;
    const float x2 = CX + w + 16;
    section(x2, y, w, "MOVEMENT");
    y += 40;
    for (int i = 0; i < 5; ++i, y += 56) rowA(x2, y, w, right[i], false);
    y += 8;
    section(x2, y, w, "ACTIONS");
    y += 40;
    for (int i = 5; i < 8; ++i, y += 56) rowA(x2, y, w, right[i], false);

    rail("SELECTED");
    const float px = RX + 20, pr = RX + RW - 20;
    T("God mode", px, 170, 24, TXT);
    chip(pr - 72, 176, 72, 24, GRN, "ACTIVE", 11);
    const char* desc[] = {"Makes the player invincible and immune",
                          "to damage. Turning it off restores normal",
                          "damage handling on the next frame."};
    for (int i = 0; i < 3; ++i) T(desc[i], px, 218 + i * 22.f, 13.5f, 0xC5D0DCFF);
    label("NATIVES", 300);
    T("SET_ENTITY_INVINCIBLE", px, 320, 12.5f, MUT);
    T("SET_ENTITY_CAN_BE_DAMAGED", px, 342, 12.5f, MUT);
    label("CONTROLS", 384);
    key(px, 414, "NUM 5", "Toggle");
    key(px + 150, 414, "NUM 9", "Pin");
    key(px, 448, "A", "Toggle", 0x6BD96BFF);
    sep(px, 482, RW - 40);
    label("ACTIVE ON THIS PAGE  \xC2\xB7  4", 498);
    const char* active[] = {"God mode", "Never wanted", "No ragdoll", "Unlimited stamina"};
    for (int i = 0; i < 4; ++i) {
        T("\xE2\x97\x8F", px, 524 + i * 30.f, 10, CY);
        T(active[i], px + 18, 520 + i * 30.f, 14, TXT);
    }
    sep(px, 650, RW - 40);
    label("PLAYER STATE", 666);
    T("Health", px, 688, 13, TXT);
    T("92%", pr, 688, 13, MUT, 2);
    bar(px, 712, RW - 40, 6, 0.92f, GRN);
    T("Armor", px, 728, 13, TXT);
    T("40%", pr, 728, 13, MUT, 2);
    bar(px, 752, RW - 40, 6, 0.40f, BLU);
    T("Wanted", px, 768, 13, TXT);
    T("0 / 5  \xC2\xB7  locked by Never wanted", pr, 768, 13, AMB, 2);
}

// --- A3 Discovery Logger
void logger() {
    chrome("DISCOVERY", "Discovery Logger", 10);
    title("Discovery Logger", "Background scanner  \xC2\xB7  OFF by default  \xC2\xB7  all file I/O on the worker thread",
          "Scan #148  \xC2\xB7  4 s ago");
    const float w = 480;
    struct L {
        const char* sec;
        Row r;
    };
    const L rows[] = {
        {"SCANNER", {"Background Discovery Logger", "", 0, true, nullptr}},
        {nullptr, {"Scan interval", "", 1, false, "5 s"}},
        {nullptr, {"Scan now", "", 2, false, nullptr}},
        {nullptr, {"Review discovery candidates", "", 3, false, nullptr}},
        {"DIAGNOSTICS", {"Raw native diagnostics", "", 0, false, nullptr}},
        {nullptr, {"Run nearby-native layout probe", "", 2, false, nullptr}},
        {nullptr, {"Nearby buffer layout", "", 1, false, "H2/S2 (0.3.4)"}},
        {"CLASSIFICATION", {"Separate animals (IS_PED_HUMAN)", "", 0, true, nullptr}},
        {nullptr, {"Max distance", "", 1, false, "250 m"}},
        {nullptr, {"Observed after", "", 1, false, "2 passes"}},
        {nullptr, {"Repeated after", "", 1, false, "3 passes"}},
        {nullptr, {"Validated after", "", 1, false, "5 passes"}},
    };
    float y = 196;
    for (int i = 0; i < 12; ++i) {
        if (rows[i].sec) {
            if (i) y += 6;
            section(CX, y, w, rows[i].sec);
            y += 40;
        }
        const bool sel = i == 5;
        const float h = 44;
        if (sel) {
            R(CX, y, w, h, A(CY, 0x1C));
            R(CX, y, 3, h, CY);
        } else {
            R(CX + 12, y + h - 1, w - 24, 1, 0x1A2638FF);
        }
        TC(rows[i].r.label, CX + 20, y, h, 14.5f, sel ? 0xFFFFFFFF : TXT);
        const float xr = CX + w - 16, cy = y + h / 2;
        const Row& r = rows[i].r;
        if (r.kind == 0) toggle(xr, cy, r.on);
        if (r.kind == 1) choice(xr, cy, r.value, 150);
        if (r.kind == 2) action(xr, cy);
        if (r.kind == 3) TC("\xE2\x80\xBA", xr, y, h, 22, MUT, 2);
        y += h;
    }

    // Diagnostics card.
    float x = CX + w + 16, cw = CW - w - 16;
    y = 196;
    R(x, y, cw, 486, CARD);
    T("LAST SCAN  \xC2\xB7  NATIVE DIAGNOSTICS", x + 18, y + 16, 12, MUT);
    T("2.1 ms", x + cw - 18, y + 16, 12, CY, 2);
    const float c1 = x + 430, c2 = x + cw - 18;
    T("PEDS", c1, y + 48, 11, DIM, 2);
    T("VEHICLES", c2, y + 48, 11, DIM, 2);
    struct D {
        const char* n;
        const char* a;
        const char* b;
    };
    const D d[] = {{"Native call", "ok", "ok"},
                   {"Return cell 0", "16", "9"},
                   {"Header cells 0 / 1", "16 / 0", "9 / 0"},
                   {"Changed cells", "34", "20"},
                   {"Written past capacity", "0", "0"},
                   {"Decoded slots", "16", "9"},
                   {"Valid handles", "16", "9"},
                   {"Players skipped", "1", "\xE2\x80\x94"},
                   {"NPC  /  animals", "13 / 2", "\xE2\x80\x94"},
                   {"Vehicles", "\xE2\x80\x94", "9"},
                   {"Out of range (> 250 m)", "0", "0"},
                   {"Errors / faults", "0", "0"}};
    float ry = y + 72;
    for (int i = 0; i < 12; ++i, ry += 30) {
        if (i % 2 == 0) R(x + 8, ry, cw - 16, 30, 0x16233A80);
        TC(d[i].n, x + 18, ry, 30, 13, MUT);
        const uint32_t vc = i == 0 ? GRN : TXT;
        TC(d[i].a, c1, ry, 30, 13.5f, vc, 2);
        TC(d[i].b, c2, ry, 30, 13.5f, vc, 2);
    }
    TC("Verdict", x + 18, ry + 8, 28, 13, TXT);
    chip(c1 - 60, ry + 10, 60, 24, GRN, "OK", 11.5f);
    chip(c2 - 60, ry + 10, 60, 24, GRN, "OK", 11.5f);

    // Probe card.
    y = 698;
    R(x, y, cw, 286, CARD);
    T("LAYOUT PROBE", x + 18, y + 16, 12, MUT);
    T("3 calls \xC3\x97 2 layouts  \xC2\xB7  2 min ago", x + cw - 18, y + 16, 12, DIM, 2);
    T("LAYOUT", x + 18, y + 52, 11, DIM);
    T("PEDS VALID", x + 250, y + 52, 11, DIM);
    T("VEHICLES VALID", x + 400, y + 52, 11, DIM);
    T("RESULT", c2, y + 52, 11, DIM, 2);
    struct P {
        const char* l;
        const char* p;
        const char* v;
        const char* res;
        uint32_t c;
    };
    const P pr[] = {{"H2/S2 (0.3.4)", "3/3  \xC2\xB7  14\xE2\x80\x93" "16", "3/3  \xC2\xB7  9", "MATCH", GRN},
                    {"H1/S2 (GTA V)", "0/3  \xC2\xB7  garbage", "0/3", "NO MATCH", RED}};
    for (int i = 0; i < 2; ++i) {
        const float py = y + 76 + i * 46.f;
        R(x + 8, py, cw - 16, 40, i == 0 ? A(GRN, 0x12) : 0x16233A80);
        TC(pr[i].l, x + 18, py, 40, 14, TXT);
        TC(pr[i].p, x + 250, py, 40, 13, MUT);
        TC(pr[i].v, x + 400, py, 40, 13, MUT);
        chip(c2 - 96, py + 8, 96, 24, pr[i].c, pr[i].res, 11);
    }
    T("\xE2\x9C\x93  Keep H2/S2 (0.3.4)  \xE2\x80\x94  switching the layout stays a manual choice", x + 18, y + 184, 13.5f, GRN);
    T("Sample values. Real numbers come from the in-game probe and", x + 18, y + 222, 12, DIM);
    T("are written to ViceHook_Discovery.log.", x + 18, y + 242, 12, DIM);

    rail("STORAGE & SESSION");
    const float px = RX + 20, pr2 = RX + RW - 20;
    label("SESSION TOTALS", 176);
    const D tot[] = {{"Scans", "148", nullptr},           {"Entities seen", "6 912", nullptr},
                     {"Valid handles", "5 104", nullptr}, {"Player sightings skipped", "148", nullptr},
                     {"Faults caught (SEH)", "0", nullptr}};
    for (int i = 0; i < 5; ++i) {
        T(tot[i].n, px, 198 + i * 28.f, 13.5f, TXT);
        T(tot[i].a, pr2, 198 + i * 28.f, 13.5f, i == 4 ? GRN : MUT, 2);
    }
    sep(px, 348, RW - 40);
    label("FILES", 364);
    struct F {
        const char* n;
        const char* v;
        float f;
    };
    const F files[] = {{"ViceHook_Discovery.log", "412 KB / 1 MB", 0.41f},
                       {"ViceHook_Discoveries.jsonl", "1.3 / 2 MB", 0.65f},
                       {"ViceHook_Candidates.tsv", "44 / 4096 rows", 0.011f},
                       {"Diagnostics queue", "3 / 512", 0.006f}};
    float fy = 388;
    for (const F& f : files) {
        T(f.n, px, fy, 12.5f, TXT);
        T(f.v, pr2, fy, 12, MUT, 2);
        bar(px, fy + 22, RW - 40, 3, f.f, f.f > 0.6f ? AMB : CY);
        fy += 44;
    }
    T("Rotation: log at 1 MB, journal at 2 MB", px, fy + 4, 12, DIM);
    sep(px, 590, RW - 40);
    label("WHAT THE VERDICTS MEAN", 606);
    const D v[] = {{"OK", "valid entities decoded", nullptr},
                   {"REPORTED 0", "native answered: none nearby", nullptr},
                   {"NO WRITE", "buffer untouched by native", nullptr},
                   {"UNDECODABLE", "wrote, but layout mismatch", nullptr},
                   {"FAULT", "native raised, caught by SEH", nullptr}};
    const uint32_t vc[] = {GRN, BLU, AMB, AMB, RED};
    for (int i = 0; i < 5; ++i) {
        chip(px, 630 + i * 34.f, 104, 22, vc[i], v[i].n, 10.5f);
        T(v[i].a, px + 116, 632 + i * 34.f, 12.5f, MUT);
    }
}

// --- A4 Candidates
void candidates() {
    chrome("DISCOVERY", "Candidates", 9);
    title("Discovery Candidates", "Review before import  \xC2\xB7  nothing is imported automatically  \xC2\xB7  player models are locked out",
          "44 tracked  \xC2\xB7  12 ready");
    struct F {
        const char* l;
        float w;
        uint32_t c;
    };
    const F st[] = {{"ALL  44", 86, CY},         {"NEW  11", 96, 0},       {"OBSERVED  8", 128, 0},
                    {"REPEATED  6", 126, 0},      {"VALIDATED  12", 138, 0}, {"ACCEPTED  5", 124, 0},
                    {"REJECTED  2", 122, 0}};
    float x = CX;
    for (int i = 0; i < 7; ++i) {
        if (i == 0) {
            R(x, 196, st[i].w, 34, A(CY, 0x30));
            frame(x, 196, st[i].w, 34, CY);
            TC(st[i].l, x + st[i].w / 2, 196, 34, 12, CY, 1);
        } else {
            R(x, 196, st[i].w, 34, CARD2);
            TC(st[i].l, x + st[i].w / 2, 196, 34, 12, MUT, 1);
        }
        x += st[i].w + 8;
    }
    const F cat[] = {{"ANY  44", 90, TXT}, {"NPC  18", 96, 0xFF7AB8FF}, {"ANIMAL  6", 112, 0x9BE564FF},
                     {"VEHICLE  13", 126, CY}, {"PROP  7", 96, AMB}};
    x = CX;
    for (int i = 0; i < 5; ++i) {
        R(x, 240, cat[i].w, 34, i == 0 ? 0x223349FF : CARD2);
        if (i) R(x + 12, 254, 6, 6, cat[i].c);
        TC(cat[i].l, x + cat[i].w / 2 + (i ? 6 : 0), 240, 34, 12, i == 0 ? TXT : MUT, 1);
        x += cat[i].w + 8;
    }
    R(CX + CW - 300, 240, 300, 34, CARD2);
    frame(CX + CW - 300, 240, 300, 34, LINE);
    TC("Search model key or name\xE2\x80\xA6", CX + CW - 286, 240, 34, 12.5f, DIM);

    // Table.
    const float ty = 290;
    R(CX, ty, CW, 32, CARD);
    const float cType = CX + 16, cKey = CX + 92, cSt = CX + 296, cConf = CX + 424, cPass = CX + 692, cSee = CX + 800,
                cInd = CX + 900, cLast = CX + CW - 16;
    TC("TYPE", cType, ty, 32, 10.5f, DIM);
    TC("MODEL KEY", cKey, ty, 32, 10.5f, DIM);
    TC("STATUS", cSt, ty, 32, 10.5f, DIM);
    TC("CONFIDENCE", cConf, ty, 32, 10.5f, DIM);
    TC("PASSES", cPass, ty, 32, 10.5f, DIM, 2);
    TC("SIGHTINGS", cSee, ty, 32, 10.5f, DIM, 2);
    TC("INDIV.", cInd, ty, 32, 10.5f, DIM, 2);
    TC("LAST SEEN  \xE2\x96\xBE", cLast, ty, 32, 10.5f, DIM, 2);
    for (int i = 0; i < 12; ++i) {
        const Cand& c = kCands[i];
        const float y = ty + 34 + i * 44.f;
        const bool sel = i == 0;
        R(CX, y, CW, 44, sel ? A(CY, 0x1C) : (i % 2 ? 0x0E1622F0 : 0x111B29F0));
        if (sel) R(CX, y, 3, 44, CY);
        chip(cType, y + 11, 56, 22, catColour(c.cat), c.cat, 11);
        TC(c.key, cKey, y, 44, 14, TXT);
        chip(cSt, y + 11, 108, 22, statusColour(c.status), c.status, 10.5f);
        char b[32];
        if (!strcmp(c.status, "REJECTED")) {
            TC("player model  \xC2\xB7  locked", cConf, y, 44, 12.5f, RED);
        } else {
            bar(cConf, y + 20, 150, 5, c.conf / 100.f, statusColour(c.status));
            snprintf(b, sizeof b, "%d%%", c.conf);
            TC(b, cConf + 200, y, 44, 13, TXT, 2);
        }
        snprintf(b, sizeof b, "%d", c.passes);
        TC(b, cPass, y, 44, 13.5f, TXT, 2);
        snprintf(b, sizeof b, "%d", c.sightings);
        TC(b, cSee, y, 44, 13.5f, TXT, 2);
        snprintf(b, sizeof b, "%d", c.indiv);
        TC(b, cInd, y, 44, 13.5f, TXT, 2);
        TC(c.seen, cLast, y, 44, 13, MUT, 2);
    }
    // Action bar.
    const float ay = 870;
    R(CX, ay, 210, 40, A(GRN, 0x30));
    frame(CX, ay, 210, 40, GRN);
    TC("ACCEPT  \xC2\xB7  NUM 5", CX + 105, ay, 40, 12.5f, GRN, 1);
    R(CX + 222, ay, 190, 40, A(RED, 0x1A));
    frame(CX + 222, ay, 190, 40, A(RED, 0xA0));
    TC("REJECT  \xC2\xB7  NUM .", CX + 317, ay, 40, 12.5f, RED, 1);
    frame(CX + 424, ay, 130, 40, LINE);
    TC("REOPEN", CX + 489, ay, 40, 12.5f, MUT, 1);
    frame(CX + 566, ay, 290, 40, A(CY, 0x90));
    TC("ACCEPT ALL VALIDATED  (12)", CX + 711, ay, 40, 12.5f, CY, 1);
    TC("Rows 1\xE2\x80\x93" "12 of 44   \xE2\x80\xB9 1 / 4 \xE2\x80\xBA", CX + CW, ay, 40, 13, MUT, 2);
    T("Accepted models go to the matching library (NPC, Animal, Vehicle, Prop). Existing entries are never overwritten.",
      CX, 930, 12.5f, DIM);

    // Detail rail.
    rail("CANDIDATE");
    const float px = RX + 20, pr = RX + RW - 20;
    chip(px, 170, 56, 24, 0xFF7AB8FF, "NPC", 11.5f);
    chip(px + 66, 170, 108, 24, GRN, "VALIDATED", 11);
    T("0x8A31F0C2D4E57B19", px, 206, 22, TXT);
    T("Name unresolved  \xC2\xB7  64-bit model key", px, 240, 12.5f, AMB);
    T("86", px, 272, 52, TXT);
    T("%  confidence", px + 66, 304, 14, MUT);
    bar(px, 346, RW - 40, 6, 0.86f, GRN);
    label("STATUS LADDER", 372);
    const char* ladder[] = {"NEW", "OBSERVED", "REPEATED", "VALIDATED", "ACCEPTED"};
    const float lw = (RW - 40 - 4 * 4) / 5.f;
    for (int i = 0; i < 5; ++i) {
        const float lx = px + i * (lw + 4);
        R(lx, 394, lw, 6, i <= 3 ? statusColour(ladder[i]) : 0x243246FF);
        T(ladder[i], lx + lw / 2, 406, 9.5f, i <= 3 ? MUT : DIM, 1);
    }
    sep(px, 440, RW - 40);
    struct KV {
        const char* k;
        const char* v;
        uint32_t c;
    };
    const KV kv[] = {{"Passes", "7  (threshold 5)", TXT},      {"Sightings", "23", TXT},
                     {"Distinct individuals", "5", TXT},       {"First seen", "21:12:04", TXT},
                     {"Last seen", "12 s ago", TXT},           {"Sources", "nearby peds, aimed", TXT},
                     {"Category conflicts", "none", GRN},      {"Player model", "no", GRN}};
    for (int i = 0; i < 8; ++i) {
        T(kv[i].k, px, 456 + i * 30.f, 13.5f, MUT);
        T(kv[i].v, pr, 456 + i * 30.f, 13.5f, kv[i].c, 2);
    }
    R(px, 718, RW - 40, 44, A(GRN, 0x30));
    frame(px, 718, RW - 40, 44, GRN);
    TC("ACCEPT INTO NPC LIBRARY", px + (RW - 40) / 2, 718, 44, 13, GRN, 1);
    frame(px, 772, (RW - 50) / 2, 40, A(RED, 0xA0));
    TC("REJECT", px + (RW - 50) / 4, 772, 40, 12.5f, RED, 1);
    frame(px + (RW - 50) / 2 + 10, 772, (RW - 50) / 2, 40, LINE);
    TC("RENAME", px + (RW - 50) * 0.75f + 10, 772, 40, 12.5f, MUT, 1);
    T("Import never overwrites an existing", px, 836, 12, DIM);
    T("library entry and never runs on its own.", px, 856, 12, DIM);
}
}  // namespace va

// ============================================================ VARIANT B
// "Side Panel": compact trainer-style column docked left, game stays visible.
// Group tabs (LB/RB), page chips, one list, description box, mini HUD.
namespace vb {
constexpr uint32_t BG = 0x111218F2, BG2 = 0x17181FF4, LINE = 0x26242FFF, PINK = 0xFF3E9AFF, ORG = 0xFF9A3EFF,
                   TXT = 0xF4F1F6FF, MUT = 0x9A95A8FF, DIM = 0x6A6578FF, GRN = 0x5BE3A0FF, AMB = 0xF2C56BFF,
                   RED = 0xFF5D6CFF;
constexpr float X = 56, Y = 72, PW = 600;

float key(float x, float cy, const char* k, const char* label) {
    const float w = 12 + static_cast<float>(strlen(k)) * 7.2f;
    R(x, cy - 10, w, 20, 0x24232DFF);
    TC(k, x + w / 2, cy - 10, 20, 11, TXT, 1);
    T(label, x + w + 6, cy - 8, 12, MUT);
    return x + w + 6 + static_cast<float>(strlen(label)) * 6.6f + 16;
}
void onoff(float xr, float cy, bool on) {
    if (on) {
        R(xr - 56, cy - 12, 56, 24, PINK);
        TC("ON", xr - 28, cy - 12, 24, 11.5f, 0xFFFFFFFF, 1);
    } else {
        frame(xr - 56, cy - 12, 56, 24, DIM);
        TC("OFF", xr - 28, cy - 12, 24, 11.5f, MUT, 1);
    }
}
void chooser(float xr, float cy, const char* v) {
    TC("\xE2\x80\xB9", xr - 140, cy - 14, 28, 20, PINK);
    TC(v, xr - 70, cy - 14, 28, 14.5f, TXT, 1);
    TC("\xE2\x80\xBA", xr, cy - 14, 28, 20, PINK, 2);
}
void chip(float x, float y, float w, float h, uint32_t c, const char* s, float px = 11) {
    R(x, y, w, h, A(c, 0x30));
    TC(s, x + w / 2, y, h, px, c, 1);
}

// Draws the panel chrome and returns the y where the list starts.
float chrome(int tab, const char* const* subs, const float* subW, int subCount, int subActive, const char* titleText,
             const char* counter, float listH, float infoH) {
    const float total = 96 + 48 + 44 + 56 + listH + infoH + 40;
    R(X, Y, PW, total, BG);
    for (int i = 0; i < 60; ++i) R(X + i * 10.f, Y, 10, 96, mix(PINK, ORG, i / 59.f));
    R(X, Y + 60, PW, 36, 0x00000022);
    T("VICEHOOK", X + 28, Y + 14, 34, 0xFFFFFFFF);
    T("UNIFIED CONTROL  \xC2\xB7  0.3.6", X + 30, Y + 64, 12, 0xFFFFFFDD);
    T("GTA VI  \xC2\xB7  STORY", X + PW - 24, Y + 64, 12, 0xFFFFFFDD, 2);
    // Group tabs.
    const float ty = Y + 96;
    R(X, ty, PW, 48, BG2);
    const char* tabs[] = {"PLAYER", "GARAGE", "DISCOVERY", "WORLD", "SYSTEM"};
    for (int i = 0; i < 5; ++i) {
        const float tx = X + i * 120.f;
        TC(tabs[i], tx + 60, ty, 48, 13, i == tab ? TXT : MUT, 1);
        if (i == tab) R(tx + 22, ty + 44, 76, 4, PINK);
    }
    // Page chips.
    const float sy = ty + 48;
    float sx = X + 16;
    for (int i = 0; i < subCount; ++i) {
        R(sx, sy + 8, subW[i], 28, i == subActive ? A(PINK, 0x38) : 0x1E1D27FF);
        TC(subs[i], sx + subW[i] / 2, sy + 8, 28, 12.5f, i == subActive ? TXT : MUT, 1);
        sx += subW[i] + 6;
    }
    // Title row.
    const float hy = sy + 44;
    T(titleText, X + 24, hy + 12, 22, TXT);
    T(counter, X + PW - 24, hy + 20, 13, MUT, 2);
    R(X, hy + 55, PW, 1, LINE);
    // Footer.
    const float fy = Y + total - 40;
    R(X, fy, PW, 40, BG2);
    float kx = X + 18;
    kx = key(kx, fy + 20, "8/2", "Move");
    kx = key(kx, fy + 20, "4/6", "Change");
    kx = key(kx, fy + 20, "5", "Select");
    kx = key(kx, fy + 20, "0", "Back");
    key(kx, fy + 20, "LB/RB", "Tab");
    return hy + 56;
}
void scrollbar(float top, float h, float first, float visible, float total) {
    R(X + PW - 8, top + 6, 3, h - 12, 0x2A2834FF);
    R(X + PW - 8, top + 6 + (h - 12) * first / total, 3, (h - 12) * visible / total, PINK);
}
void hud(const char* l1, const char* l2, const char* l3) {
    const float x = 1556, y = 72, w = 308;
    R(x, y, w, 104, 0x111218E6);
    for (int i = 0; i < 31; ++i) R(x + i * 10.f, y, 10, 3, mix(PINK, ORG, i / 30.f));
    T("\xE2\x97\x8F  LOGGER ON", x + 18, y + 16, 13, GRN);
    T("scan 2.1 ms", x + w - 18, y + 17, 12, MUT, 2);
    T(l1, x + 18, y + 44, 13.5f, TXT);
    T(l2, x + 18, y + 70, 12, MUT);
    (void)l3;
}
void toast(float y, const char* s, float w = 364) {
    R(1864 - w, y, w, 46, 0x111218F0);
    R(1864 - w, y, 4, 46, PINK);
    TC(s, 1884 - w, y, 46, 14.5f, TXT);
}

// --- B1 Player
void player() {
    const char* subs[] = {"Player", "Weapons", "Weapon Library"};
    const float subW[] = {92, 104, 150};
    struct Rw {
        const char* l;
        int k;
        bool on;
        const char* v;
    };
    const Rw rows[] = {{"God mode", 0, true, nullptr},          {"Heal and restore vitals", 2, false, nullptr},
                       {"Never wanted", 0, true, nullptr},      {"Clear wanted level", 2, false, nullptr},
                       {"Wanted level to set", 1, false, "3"},  {"Set wanted level", 2, false, nullptr},
                       {"Police ignore you", 0, false, nullptr}, {"Everyone ignores you", 0, false, nullptr},
                       {"No ragdoll", 0, true, nullptr},        {"Invisible", 0, false, nullptr}};
    const float listH = 10 * 46.f, infoH = 92;
    const float top = chrome(0, subs, subW, 3, 0, "Player", "3 / 17", listH, infoH);
    for (int i = 0; i < 10; ++i) {
        const float y = top + i * 46.f;
        const bool sel = i == 2;
        if (sel) {
            R(X, y, PW, 46, A(PINK, 0x2A));
            R(X, y, 4, 46, PINK);
        } else if (i) {
            R(X + 20, y, PW - 40, 1, 0x1F1E28FF);
        }
        TC(rows[i].l, X + 26, y, 46, 16, sel ? 0xFFFFFFFF : TXT);
        const float xr = X + PW - 24, cy = y + 23;
        if (rows[i].k == 0) onoff(xr, cy, rows[i].on);
        if (rows[i].k == 1) chooser(xr, cy, rows[i].v);
        if (rows[i].k == 2) TC("\xE2\x80\xBA", xr, y, 46, 22, MUT, 2);
    }
    scrollbar(top, listH, 0, 10, 17);
    const float iy = top + listH;
    R(X, iy, PW, infoH, BG2);
    T("NEVER WANTED", X + 24, iy + 14, 11.5f, PINK);
    T("Locks the maximum wanted level to 0 and clears stars.", X + 24, iy + 36, 13.5f, TXT);
    T("Turning it off restores the previous maximum (5).", X + 24, iy + 58, 13.5f, MUT);
    hud("Player: 4 active  \xC2\xB7  vehicle: on foot", "44 candidates  \xC2\xB7  12 ready to import", "");
    toast(920, "Never wanted ON");
    toast(970, "God mode ON");
}

// --- B2 Candidates
void candidates() {
    const char* subs[] = {"NPC", "Animals", "Props", "Candidates", "Logger"};
    const float subW[] = {64, 88, 74, 116, 80};
    const float listH = 2 * 46.f + 8 * 56.f, infoH = 96;
    const float top = chrome(2, subs, subW, 5, 3, "Candidates", "1 / 44  \xC2\xB7  12 ready", listH, infoH);
    // Filter rows (part of the list, keyboard reachable).
    TC("Status", X + 26, top, 46, 15, MUT);
    chooser(X + PW - 24, top + 23, "All statuses");
    TC("Category", X + 26, top + 46, 46, 15, MUT);
    chooser(X + PW - 24, top + 69, "All categories");
    R(X, top + 91, PW, 1, LINE);
    for (int i = 0; i < 8; ++i) {
        const Cand& c = kCands[i];
        const float y = top + 92 + i * 56.f;
        const bool sel = i == 0;
        if (sel) {
            R(X, y, PW, 56, A(PINK, 0x2A));
            R(X, y, 4, 56, PINK);
        } else if (i) {
            R(X + 20, y, PW - 40, 1, 0x1F1E28FF);
        }
        chip(X + 24, y + 9, 48, 20, catColour(c.cat), c.cat, 10.5f);
        T(c.key, X + 84, y + 7, 15.5f, sel ? 0xFFFFFFFF : TXT);
        char b[96];
        snprintf(b, sizeof b, "%d passes  \xC2\xB7  %d sightings  \xC2\xB7  %d individuals  \xC2\xB7  %s ago", c.passes,
                 c.sightings, c.indiv, c.seen);
        T(b, X + 84, y + 31, 12, MUT);
        const float xr = X + PW - 24;
        chip(xr - 100, y + 8, 100, 20, statusColour(c.status), c.status, 10.5f);
        R(xr - 100, y + 38, 60, 4, 0x2A2834FF);
        R(xr - 100, y + 38, 60 * c.conf / 100.f, 4, statusColour(c.status));
        snprintf(b, sizeof b, "%d%%", c.conf);
        T(b, xr, y + 31, 12, TXT, 2);
    }
    scrollbar(top + 92, 8 * 56.f, 0, 8, 44);
    const float iy = top + listH;
    R(X, iy, PW, infoH, BG2);
    T("NPC  \xC2\xB7  0x8A31F0C2D4E57B19  \xC2\xB7  name unresolved", X + 24, iy + 14, 12, PINK);
    float kx = X + 24;
    kx = key(kx, iy + 52, "5", "Accept into NPC Library");
    kx = key(kx, iy + 52, ".", "Reject");
    key(kx, iy + 52, "7", "Rename");
    T("Never automatic  \xC2\xB7  never overwrites  \xC2\xB7  player models locked", X + 24, iy + 70, 12, DIM);
    hud("Scan #148  \xC2\xB7  verdict OK", "13 NPC \xC2\xB7 2 animals \xC2\xB7 9 vehicles \xC2\xB7 1 player skipped", "");
    toast(970, "Accepted 0x0E7A3C5B9D2F1864 into Vehicle Hangar", 410);
}

// --- B3 Vehicle Hangar
void hangar() {
    const char* subs[] = {"Vehicle Controls", "Hangar"};
    const float subW[] = {156, 92};
    const float listH = 2 * 46.f + 7 * 56.f, infoH = 150;
    const float top = chrome(1, subs, subW, 2, 1, "Vehicle Hangar", "2 / 128", listH, infoH);
    R(X + 20, top + 8, PW - 40, 32, 0x1E1D27FF);
    frame(X + 20, top + 8, PW - 40, 32, A(PINK, 0x80));
    TC("Search name or model key\xE2\x80\xA6", X + 34, top + 8, 32, 13, DIM);
    TC("\xC3\x97", X + PW - 34, top + 8, 32, 16, MUT, 2);
    TC("Show", X + 26, top + 46, 46, 15, MUT);
    chooser(X + PW - 24, top + 69, "All models");
    R(X, top + 91, PW, 1, LINE);
    struct V {
        const char* n;
        const char* k;
        int seen;
        bool named;
    };
    const V v[] = {{"Coupe A (sample)", "0x0123456789ABCDEF", 12, true},
                   {"Coupe Sport (sample)", "0x0E7A3C5B9D2F1864", 44, true},
                   {"Unresolved model", "0x3D45E1E69EC09232", 31, false},
                   {"Coupe Classic (sample)", "0x1123456789ABCDEF", 9, true},
                   {"Unresolved model", "0x2B8D6F1A4C9E3075", 3, false},
                   {"Coupe GT (sample)", "0x4123456789ABCDEF", 6, true},
                   {"Unresolved model", "0x5D27C0A1E8B34F96", 2, false}};
    for (int i = 0; i < 7; ++i) {
        const float y = top + 92 + i * 56.f;
        const bool sel = i == 1;
        if (sel) {
            R(X, y, PW, 56, A(PINK, 0x2A));
            R(X, y, 4, 56, PINK);
        } else if (i) {
            R(X + 20, y, PW - 40, 1, 0x1F1E28FF);
        }
        T(v[i].n, X + 26, y + 7, 16, v[i].named ? (sel ? 0xFFFFFFFF : TXT) : AMB);
        T(v[i].k, X + 26, y + 31, 12, MUT);
        char b[32];
        snprintf(b, sizeof b, "%d seen", v[i].seen);
        TC(b, X + PW - 140, y, 56, 12.5f, MUT, 2);
        chip(X + PW - 124, y + 17, 100, 22, v[i].named ? GRN : AMB, v[i].named ? "NAMED" : "UNRESOLVED", 10.5f);
    }
    scrollbar(top + 92, 7 * 56.f, 7, 7, 128);
    const float iy = top + listH;
    R(X, iy, PW, infoH, BG2);
    R(X, iy, PW, 3, A(PINK, 0x80));
    T("Coupe Sport (sample)", X + 24, iy + 16, 20, TXT);
    T("0x0E7A3C5B9D2F1864  \xC2\xB7  spawn_key64  \xC2\xB7  name from dictionary", X + 24, iy + 48, 12.5f, MUT);
    T("44 observations  \xC2\xB7  first seen 20:51  \xC2\xB7  imported from Candidates", X + 24, iy + 72, 12.5f, MUT);
    chip(X + 24, iy + 104, 150, 28, AMB, "SPAWN LOCKED", 11.5f);
    T("no verified spawn path for this build", X + 188, iy + 110, 12.5f, DIM);
    hud("In vehicle: Unresolved model", "0x3D45E1E69EC09232  \xC2\xB7  indestructible OFF", "");
}
}  // namespace vb

// ============================================================ VARIANT C
// "Hub": controller-first, full-screen glass. Group tabs across the top
// (LB/RB), page tabs below, big focusable tiles, detail drawer.
namespace vc {
constexpr uint32_t MINT = 0x4FF0C0FF, TXT = 0xF2F5F8FF, MUT = 0x8C97A8FF, DIM = 0x5A6577FF, CARD = 0x121823E6,
                   CARD2 = 0x18202DEE, LINE = 0x232C3AFF, GRN = 0x57E2A5FF, AMB = 0xF2C56BFF, RED = 0xFF5D6CFF,
                   PINK = 0xFF7AB8FF;
constexpr float L = 64, CWD = 1792;

void focus(float x, float y, float w, float h) { frame(x - 3, y - 3, w + 6, h + 6, MINT, 3); }
void chip(float x, float y, float w, float h, uint32_t c, const char* s, float px = 11.5f) {
    R(x, y, w, h, A(c, 0x30));
    TC(s, x + w / 2, y, h, px, c, 1);
}
float pad(float x, float cy, const char* b, uint32_t c, const char* label) {
    const float w = 14 + static_cast<float>(strlen(b)) * 8.f;
    R(x, cy - 13, w, 26, 0x222B38FF);
    TC(b, x + w / 2, cy - 13, 26, 13, c, 1);
    T(label, x + w + 8, cy - 9, 13, MUT);
    return x + w + 8 + static_cast<float>(strlen(label)) * 7.2f + 26;
}
void chrome(int group, const char* const* pages, int pageCount, int activePage) {
    R(0, 0, W, H, 0x06080EC8);
    R(0, 0, W, 164, 0x06080E80);
    T("VICEHOOK", L, 34, 28, TXT);
    R(L, 80, 40, 3, MINT);
    const char* groups[] = {"HOME", "PLAYER", "GARAGE", "DISCOVERY", "WORLD", "SYSTEM"};
    const float tw = 140, tx0 = 960 - 3 * tw;
    R(tx0 - 56, 36, 44, 30, 0x222B38FF);
    TC("LB", tx0 - 34, 36, 30, 13, TXT, 1);
    R(tx0 + 6 * tw + 12, 36, 44, 30, 0x222B38FF);
    TC("RB", tx0 + 6 * tw + 34, 36, 30, 13, TXT, 1);
    for (int i = 0; i < 6; ++i) {
        const float x = tx0 + i * tw;
        if (i == group) R(x + 8, 32, tw - 16, 38, 0xF2F5F8FF);
        TC(groups[i], x + tw / 2, 32, 38, 14, i == group ? 0x0A0D12FF : MUT, 1);
    }
    T("21:40", L + CWD, 34, 22, TXT, 2);
    chip(L + CWD - 210, 38, 120, 26, GRN, "\xE2\x97\x8F  LOGGER ON", 11.5f);
    // Page tabs.
    float x = L;
    for (int i = 0; i < pageCount; ++i) {
        const float w = 30 + static_cast<float>(strlen(pages[i])) * 9.f;
        TC(pages[i], x + w / 2, 104, 40, 16, i == activePage ? TXT : MUT, 1);
        if (i == activePage) R(x + 10, 142, w - 20, 3, MINT);
        x += w + 8;
    }
    T("LT / RT  page", L + CWD, 116, 13, DIM, 2);
    R(L, 152, CWD, 1, LINE);
    // Footer.
    float fx = L;
    fx = pad(fx, 1036, "A", 0x6BD96BFF, "Select");
    fx = pad(fx, 1036, "B", 0xFF6464FF, "Back");
    fx = pad(fx, 1036, "X", 0x5AA9FFFF, "Toggle");
    fx = pad(fx, 1036, "Y", 0xFFD34DFF, "Filter");
    fx = pad(fx, 1036, "LB/RB", TXT, "Group");
    pad(fx, 1036, "F4", TXT, "Hide");
    T("MOCKUP  \xC2\xB7  SAMPLE DATA", L + CWD, 1028, 12, DIM, 2);
}
void bar(float x, float y, float w, float h, float f, uint32_t c) {
    R(x, y, w, h, 0x26303FFF);
    R(x, y, w * f, h, c);
}

// --- C1 Home
void home() {
    const char* pages[] = {"Overview", "Quick toggles", "Activity"};
    chrome(0, pages, 3, 0);
    // Hero: discovery.
    const float hx = L, hy = 184, hw = 880, hh = 340;
    R(hx, hy, hw, hh, 0x141C29F0);
    R(hx, hy, 6, hh, MINT);
    focus(hx, hy, hw, hh);
    T("DISCOVERY LOGGER", hx + 36, hy + 28, 13, MUT);
    T("Scanning the nearby world", hx + 36, hy + 50, 30, TXT);
    chip(hx + hw - 120, hy + 30, 84, 28, GRN, "ON", 12.5f);
    const char* nums[] = {"96", "71", "44", "12", "5"};
    const char* labs[] = {"entities", "valid", "candidates", "validated", "imported"};
    for (int i = 0; i < 5; ++i) {
        const float x = hx + 36 + i * 168.f;
        T(nums[i], x, hy + 124, 48, i == 3 ? MINT : TXT);
        T(labs[i], x, hy + 192, 13.5f, MUT);
        if (i < 4) T("\xE2\x86\x92", x + 128, hy + 140, 24, DIM);
    }
    T("Last scan 4 s ago  \xC2\xB7  2.1 ms  \xC2\xB7  verdict OK  \xC2\xB7  layout H2/S2", hx + 36, hy + 252, 13.5f, MUT);
    R(hx + 36, hy + 288, 196, 34, A(MINT, 0x26));
    TC("A   Review candidates", hx + 134, hy + 288, 34, 13, MINT, 1);
    // Library tiles.
    struct Lib {
        const char* n;
        const char* v;
        const char* d;
        float f;
        uint32_t c;
    };
    const Lib lib[] = {{"VEHICLES", "128", "+6 this session  \xC2\xB7  12 named", 12 / 128.f, 0x00E3DCFF},
                       {"NPC MODELS", "64", "+3 this session  \xC2\xB7  9 named", 9 / 64.f, PINK},
                       {"ANIMALS", "9", "new library  \xC2\xB7  2 named", 2 / 9.f, 0x9BE564FF},
                       {"PROPS", "312", "+21 this session  \xC2\xB7  40 named", 40 / 312.f, AMB}};
    for (int i = 0; i < 4; ++i) {
        const float x = 960 + (i % 2) * 456.f, y = hy + (i / 2) * 178.f, w = 440, h = 162;
        R(x, y, w, h, CARD);
        R(x, y, 4, h, lib[i].c);
        T(lib[i].n, x + 26, y + 20, 12.5f, MUT);
        T(lib[i].v, x + 26, y + 40, 48, TXT);
        T(lib[i].d, x + 26, y + 112, 12.5f, MUT);
        bar(x + 26, y + 140, w - 52, 4, lib[i].f, lib[i].c);
        T("\xE2\x80\xBA", x + w - 24, y + 52, 30, DIM, 2);
    }
    // Favourites.
    T("FAVOURITES", L, 548, 13, MUT);
    T("hold X on any toggle to pin it", L + CWD, 548, 12.5f, DIM, 2);
    struct Fav {
        const char* n;
        const char* p;
        int on;
    };
    const Fav fav[] = {{"God mode", "Player", 1},          {"Never wanted", "Player", 1},
                       {"Indestructible", "Vehicle", 0},   {"Auto repair", "Vehicle", 1},
                       {"Freeze time", "Time", 0},         {"To waypoint", "Teleport", -1}};
    for (int i = 0; i < 6; ++i) {
        const float x = L + i * 301.f, y = 576, w = 285, h = 150;
        R(x, y, w, h, fav[i].on == 1 ? 0x15302BF0 : CARD);
        if (fav[i].on == 1) R(x, y, w, 3, MINT);
        T(fav[i].n, x + 22, y + 22, 18, TXT);
        T(fav[i].p, x + 22, y + 52, 12.5f, MUT);
        if (fav[i].on >= 0) {
            T(fav[i].on ? "ON" : "OFF", x + 22, y + 96, 24, fav[i].on ? MINT : DIM);
            R(x + w - 74, y + 104, 52, 24, fav[i].on ? MINT : 0x2A3443FF);
            R(fav[i].on ? x + w - 45 : x + w - 71, y + 107, 20, 18, fav[i].on ? 0x0A2A23FF : MUT);
        } else {
            T("GO", x + 22, y + 96, 24, TXT);
            T("\xE2\x86\x92", x + w - 22, y + 96, 24, MUT, 2);
        }
    }
    // Activity strip.
    T("RECENT CANDIDATES", L, 750, 13, MUT);
    for (int i = 0; i < 4; ++i) {
        const Cand& c = kCands[i];
        const float x = L + i * 452.f, y = 778, w = 436, h = 132;
        R(x, y, w, h, CARD);
        chip(x + 22, y + 20, 56, 24, catColour(c.cat), c.cat, 11);
        chip(x + w - 130, y + 20, 108, 24, statusColour(c.status), c.status, 10.5f);
        T(c.key, x + 22, y + 56, 19, TXT);
        bar(x + 22, y + 102, 260, 5, c.conf / 100.f, statusColour(c.status));
        char b[48];
        snprintf(b, sizeof b, "%d%%  \xC2\xB7  %s ago", c.conf, c.seen);
        T(b, x + w - 22, y + 94, 12.5f, MUT, 2);
    }
}

// --- C2 Discovery pipeline
void pipeline() {
    const char* pages[] = {"NPC", "Animals", "Props", "Candidates", "Logger"};
    chrome(3, pages, 5, 4);
    struct S {
        const char* n;
        const char* v;
        const char* sub;
        const char* l1;
        const char* l2;
        uint32_t c;
    };
    const S s[] = {{"1  DISCOVERY", "96", "entities this pass", "peds 16  \xC2\xB7  vehicles 9", "aimed 1  \xC2\xB7  props 0", 0x6FA8FFFF},
                   {"2  VALIDATION", "71", "valid handles", "25 rejected (dead / gone)", "1 player skipped", 0x6FA8FFFF},
                   {"3  MODEL ID", "71", "64-bit model keys", "0 faults", "0 zero keys", 0x6FA8FFFF},
                   {"4  CANDIDATES", "44", "tracked models", "+3 new this scan", "0 category conflicts", 0xB98CFFFF},
                   {"5  SCORING", "12", "validated", "6 repeated  \xC2\xB7  8 observed", "thresholds 2 / 3 / 5", GRN},
                   {"6  LIBRARY", "5", "imported", "manual import only", "never overwrites", MINT}};
    const float w = 265, gap = 40;
    for (int i = 0; i < 6; ++i) {
        const float x = L + i * (w + gap), y = 184, h = 252;
        R(x, y, w, h, CARD);
        R(x, y, w, 4, s[i].c);
        T(s[i].n, x + 22, y + 22, 12.5f, MUT);
        T(s[i].v, x + 22, y + 46, 52, TXT);
        T(s[i].sub, x + 22, y + 120, 13.5f, MUT);
        R(x + 22, y + 156, w - 44, 1, LINE);
        T(s[i].l1, x + 22, y + 170, 13, TXT);
        T(s[i].l2, x + 22, y + 198, 13, i == 5 ? AMB : TXT);
        if (i < 5) TC("\xE2\x86\x92", x + w + gap / 2, y, h, 24, DIM, 1);
    }
    // Native cards.
    struct N {
        const char* name;
        const char* vals[6];
    };
    const N natives[] = {{"GET_PED_NEARBY_PEDS", {"16", "16 / 0", "34", "16", "16", "0"}},
                         {"GET_PED_NEARBY_VEHICLES", {"9", "9 / 0", "20", "9", "9", "0"}}};
    const char* keys[] = {"Return cell 0", "Header cells 0 / 1", "Changed cells", "Decoded", "Valid handles", "Errors"};
    for (int n = 0; n < 2; ++n) {
        const float x = L + n * 448.f, y = 468, cw = 432, ch = 300;
        R(x, y, cw, ch, CARD);
        T(natives[n].name, x + 22, y + 20, 14, TXT);
        chip(x + cw - 74, y + 18, 52, 24, GRN, "OK", 11.5f);
        T("layout H2/S2  \xC2\xB7  capacity 48", x + 22, y + 46, 12, DIM);
        for (int k = 0; k < 6; ++k) {
            const float ry = y + 80 + k * 34.f;
            if (k % 2 == 0) R(x + 10, ry, cw - 20, 34, 0x1A2230C0);
            TC(keys[k], x + 22, ry, 34, 13.5f, MUT);
            TC(natives[n].vals[k], x + cw - 22, ry, 34, 14.5f, TXT, 2);
        }
    }
    // Control tiles.
    struct Ct {
        const char* n;
        const char* v;
        int kind;  // 0 toggle on, 1 choice, 2 action
    };
    const Ct ct[] = {{"Discovery Logger", "ON", 0},     {"Scan interval", "5 s", 1},
                     {"Scan now", "A  run", 2},          {"Layout probe", "last: H2/S2 match", 2},
                     {"Buffer layout", "H2/S2 (0.3.4)", 1}, {"Separate animals", "ON", 0}};
    for (int i = 0; i < 6; ++i) {
        const float x = 960 + (i % 3) * 304.f, y = 468 + (i / 3) * 158.f, cw = 288, ch = 142;
        R(x, y, cw, ch, i == 3 ? 0x1A2533F2 : CARD);
        if (i == 3) focus(x, y, cw, ch);
        T(ct[i].n, x + 22, y + 20, 15.5f, TXT);
        if (ct[i].kind == 0) {
            T(ct[i].v, x + 22, y + 84, 24, MINT);
            R(x + cw - 74, y + 92, 52, 24, MINT);
            R(x + cw - 45, y + 95, 20, 18, 0x0A2A23FF);
        } else if (ct[i].kind == 1) {
            TC("\xE2\x80\xB9", x + 22, y + 84, 36, 22, MINT);
            TC(ct[i].v, x + cw / 2, y + 84, 36, 17, TXT, 1);
            TC("\xE2\x80\xBA", x + cw - 22, y + 84, 36, 22, MINT, 2);
        } else {
            T(ct[i].v, x + 22, y + 88, 14, i == 3 ? GRN : MUT);
            T("\xE2\x86\x92", x + cw - 22, y + 82, 24, MUT, 2);
        }
    }
    const float ty = 784;
    R(960, ty, 896, 90, CARD);
    T("THRESHOLDS & FILTERS", 982, ty + 16, 12, MUT);
    T("Observed 2  \xC2\xB7  Repeated 3  \xC2\xB7  Validated 5 passes  \xC2\xB7  max distance 250 m  \xC2\xB7  raw diagnostics OFF",
      982, ty + 44, 14, TXT);
    R(L, 784, 880, 90, CARD);
    R(L, 784, 4, 90, GRN);
    T("VERDICT  \xC2\xB7  SCAN #148", L + 24, 800, 12, MUT);
    T("OK  \xE2\x80\x94  13 NPC  \xC2\xB7  2 animals  \xC2\xB7  9 vehicles  \xC2\xB7  1 player skipped  \xC2\xB7  0 errors", L + 24, 828, 15, TXT);
    T("Layout probe: run it from the focused tile; results also go to ViceHook_Discovery.log.", L, 900, 13, DIM);
}

// --- C3 NPC Library grid
void library() {
    const char* pages[] = {"NPC", "Animals", "Props", "Candidates", "Logger"};
    chrome(3, pages, 5, 0);
    struct Fc {
        const char* l;
        float w;
    };
    const Fc f[] = {{"All  64", 104}, {"Named  9", 116}, {"Unresolved  55", 160}, {"Player models  2", 176}};
    float x = L;
    for (int i = 0; i < 4; ++i) {
        R(x, 180, f[i].w, 40, i == 0 ? 0xF2F5F8FF : CARD2);
        TC(f[i].l, x + f[i].w / 2, 180, 40, 14, i == 0 ? 0x0A0D12FF : MUT, 1);
        x += f[i].w + 10;
    }
    R(L + CWD - 360, 180, 360, 40, CARD2);
    TC("Y  Search model key or name\xE2\x80\xA6", L + CWD - 344, 180, 40, 13.5f, DIM);
    TC("Sort  \xE2\x80\xB9 Last seen \xE2\x80\xBA", L + CWD - 384, 180, 40, 14, MUT, 2);
    struct M {
        const char* n;
        const char* k;
        int seen;
        int tag;  // 0 named, 1 unresolved, 2 player model
    };
    const M m[] = {{"Beach Vendor (sample)", "0x0F31A2C4D5E6B798", 23, 0}, {"Unresolved model", "0x8A31F0C2D4E57B19", 23, 1},
                   {"Jogger (sample)", "0x1C2D3E4F5A6B7C8D", 17, 0},       {"Unresolved model", "0x37E0B5D9A2C84F16", 17, 1},
                   {"Player character", "0x9B4C1E7F2A6D8053", 9, 2},       {"Unresolved model", "0x52D8E4A1F07C3B96", 4, 1},
                   {"Dock Worker (sample)", "0x2E3F4A5B6C7D8E9F", 31, 0},  {"Unresolved model", "0xC41A7E09D3B5F268", 2, 1},
                   {"Tourist (sample)", "0x3A4B5C6D7E8F9012", 12, 0},      {"Unresolved model", "0x6D7E8F90A1B2C3D4", 8, 1},
                   {"Unresolved model", "0x7E8F90A1B2C3D4E5", 6, 1},       {"Security Guard (sample)", "0x4B5C6D7E8F901A2B", 14, 0},
                   {"Unresolved model", "0x8F90A1B2C3D4E5F6", 5, 1},       {"Unresolved model", "0x90A1B2C3D4E5F607", 3, 1},
                   {"Cyclist (sample)", "0x5C6D7E8F901A2B3C", 7, 0}};
    const float cw = 345, ch = 160;
    for (int i = 0; i < 15; ++i) {
        const float cx = L + (i % 5) * (cw + 16), cy = 240 + (i / 5) * (ch + 16);
        const bool player = m[i].tag == 2;
        R(cx, cy, cw, ch, player ? 0x0F131BE0 : (i == 1 ? 0x1A2533F2 : CARD));
        R(cx, cy, cw, 3, player ? RED : PINK);
        if (i == 1) focus(cx, cy, cw, ch);
        T(m[i].n, cx + 20, cy + 22, 17, player ? MUT : (m[i].tag == 1 ? AMB : TXT));
        T(m[i].k, cx + 20, cy + 52, 13.5f, MUT);
        char b[48];
        snprintf(b, sizeof b, "%d sightings", m[i].seen);
        T(b, cx + 20, cy + 80, 12.5f, DIM);
        if (m[i].tag == 0) chip(cx + 20, cy + 116, 84, 24, GRN, "NAMED", 11);
        if (m[i].tag == 1) chip(cx + 20, cy + 116, 116, 24, AMB, "UNRESOLVED", 11);
        if (m[i].tag == 2) chip(cx + 20, cy + 116, 190, 24, RED, "PLAYER MODEL  \xC2\xB7  EXCLUDED", 10.5f);
    }
    // Drawer.
    const float dy = 784;
    R(L, dy, CWD, 200, 0x141C29F4);
    R(L, dy, CWD, 3, MINT);
    T("Unresolved model", L + 32, dy + 26, 26, AMB);
    T("0x8A31F0C2D4E57B19  \xC2\xB7  NPC  \xC2\xB7  spawn_key64  \xC2\xB7  imported from Candidates (86% confidence)", L + 32, dy + 68,
      14, MUT);
    struct KV {
        const char* k;
        const char* v;
    };
    const KV kv[] = {{"OBSERVATIONS", "23"}, {"FIRST SEEN", "21:12"}, {"LAST SEEN", "12 s ago"}, {"NAME SOURCE", "fallback-hash"}};
    for (int i = 0; i < 4; ++i) {
        T(kv[i].k, L + 32 + i * 220.f, dy + 112, 11.5f, DIM);
        T(kv[i].v, L + 32 + i * 220.f, dy + 132, 20, TXT);
    }
    const float bx = L + CWD - 560;
    R(bx, dy + 116, 260, 48, A(MINT, 0x26));
    TC("A   Details", bx + 130, dy + 116, 48, 14, MINT, 1);
    R(bx + 276, dy + 116, 260, 48, CARD2);
    TC("Name via ViceHook_ModelNames.tsv", bx + 406, dy + 116, 48, 13, MUT, 1);
}
}  // namespace vc

// ------------------------------------------------------------- PNG output
bool savePng(IWICImagingFactory* wic, IWICBitmap* target, const std::wstring& path) {
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frm = nullptr;
    const bool ok = SUCCEEDED(wic->CreateStream(&stream)) &&
                    SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
                    SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                    SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
                    SUCCEEDED(enc->CreateNewFrame(&frm, nullptr)) && SUCCEEDED(frm->Initialize(nullptr)) &&
                    SUCCEEDED(frm->WriteSource(target, nullptr)) && SUCCEEDED(frm->Commit()) && SUCCEEDED(enc->Commit());
    if (frm) frm->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    return ok;
}

// ============================================================ THUMBNAIL ATLAS
// Format proposal: one PNG page of 1024x1024 per entity type and page, tiles of
// 240x135 (16:9) on a 244x139 grid (2 px gutter against bilinear bleeding),
// 4 columns x 7 rows = 28 tiles per page = 4 MB once decoded. Only pages that
// are on screen are decoded (createTexture is lazy, unloadTexture frees them).
// The art below is PLACEHOLDER silhouettes drawn with Direct2D; real previews
// come from in-game captures or user-supplied images packed into the same grid.
constexpr int kTileW = 240, kTileH = 135, kCellW = 244, kCellH = 139, kAtlasCols = 4, kAtlasRows = 7, kPage = 1024;
enum AtlasType { AT_VEHICLE, AT_NPC, AT_ANIMAL, AT_PROP, AT_COUNT };
const char* const kAtlasName[] = {"vehicle", "ped", "animal", "object"};
int g_atlasTex[AT_COUNT] = {-1, -1, -1, -1};

struct Painter {
    ID2D1Factory* f;
    ID2D1RenderTarget* rt;
    ID2D1SolidColorBrush* b;
    float ox, oy, s;  // design space is 192x108 per tile
    D2D1_POINT_2F P(float x, float y) const { return D2D1::Point2F(ox + x * s, oy + y * s); }
    void col(uint32_t c) { b->SetColor(colour(c)); }
    struct Pt {
        float x, y;
    };
    void poly(std::initializer_list<Pt> pts, uint32_t c) {
        ID2D1PathGeometry* g = nullptr;
        ID2D1GeometrySink* sink = nullptr;
        if (FAILED(f->CreatePathGeometry(&g)) || FAILED(g->Open(&sink))) return;
        bool first = true;
        for (auto& p : pts) {
            if (first) sink->BeginFigure(P(p.x, p.y), D2D1_FIGURE_BEGIN_FILLED);
            else sink->AddLine(P(p.x, p.y));
            first = false;
        }
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        col(c);
        rt->FillGeometry(g, b);
        sink->Release();
        g->Release();
    }
    void ell(float cx, float cy, float rx, float ry, uint32_t c) {
        col(c);
        rt->FillEllipse(D2D1::Ellipse(P(cx, cy), rx * s, ry * s), b);
    }
    void rect(float x, float y, float w, float h, uint32_t c) {
        col(c);
        const auto a = P(x, y), z = P(x + w, y + h);
        rt->FillRectangle(D2D1::RectF(a.x, a.y, z.x, z.y), b);
    }
    void line(float x0, float y0, float x1, float y1, float w, uint32_t c) {
        col(c);
        rt->DrawLine(P(x0, y0), P(x1, y1), b, w * s);
    }
};

void backdrop(Painter& p, uint32_t top, uint32_t bottom) {
    for (int i = 0; i < 27; ++i) p.rect(0, i * 4.f, 192, 4.2f, mix(top, bottom, i / 26.f));
    p.rect(0, 86, 192, 22, mix(bottom, 0x000000FF, 0.35f));
    p.ell(96, 88, 84, 7, 0x00000070);
}
void wheel(Painter& p, float x, float y, float r) {
    p.ell(x, y, r, r, 0x0B0C10FF);
    p.ell(x, y, r * 0.5f, r * 0.5f, 0x8A93A3FF);
    p.ell(x, y, r * 0.2f, r * 0.2f, 0x2A2F38FF);
}
void vehicle(Painter& p, int style, uint32_t body) {
    backdrop(p, 0x2B3546FF, 0x121721FF);
    const uint32_t glass = 0x1B2533F0, dark = mix(body, 0x000000FF, 0.45f);
    switch (style) {
    case 0:  // sedan
        p.poly({{14, 82}, {14, 66}, {24, 62}, {54, 58}, {72, 42}, {122, 40}, {144, 56}, {176, 60}, {180, 70}, {180, 82}}, body);
        p.poly({{76, 46}, {120, 44}, {136, 57}, {72, 58}}, glass);
        p.rect(97, 44, 3, 14, body);
        p.rect(14, 70, 166, 3, dark);
        wheel(p, 50, 82, 13);
        wheel(p, 152, 82, 13);
        break;
    case 1:  // coupe
        p.poly({{14, 82}, {14, 68}, {30, 63}, {62, 59}, {84, 45}, {120, 44}, {150, 58}, {180, 62}, {182, 82}}, body);
        p.poly({{88, 48}, {118, 47}, {140, 58}, {80, 59}}, glass);
        p.poly({{14, 64}, {22, 58}, {28, 63}}, dark);
        p.rect(14, 72, 168, 3, dark);
        wheel(p, 50, 82, 13);
        wheel(p, 154, 82, 13);
        break;
    case 2:  // SUV
        p.poly({{14, 84}, {14, 58}, {26, 54}, {44, 52}, {58, 32}, {138, 32}, {152, 50}, {178, 54}, {182, 84}}, body);
        p.poly({{62, 36}, {134, 36}, {146, 51}, {56, 51}}, glass);
        p.rect(96, 36, 3, 15, body);
        p.rect(14, 66, 168, 4, dark);
        wheel(p, 48, 84, 15);
        wheel(p, 152, 84, 15);
        break;
    case 3:  // van
        p.poly({{16, 84}, {16, 34}, {22, 28}, {136, 28}, {160, 46}, {180, 54}, {182, 84}}, body);
        p.poly({{140, 34}, {156, 48}, {138, 48}}, glass);
        p.rect(30, 36, 32, 14, glass);
        p.rect(70, 36, 32, 14, glass);
        p.rect(16, 68, 166, 3, dark);
        wheel(p, 46, 84, 14);
        wheel(p, 152, 84, 14);
        break;
    case 4:  // pickup
        p.poly({{14, 84}, {14, 58}, {96, 58}, {104, 36}, {140, 36}, {156, 54}, {180, 58}, {182, 84}}, body);
        p.poly({{108, 40}, {138, 40}, {150, 54}, {104, 54}}, glass);
        p.rect(14, 56, 84, 4, dark);
        p.rect(14, 70, 168, 3, dark);
        wheel(p, 48, 84, 15);
        wheel(p, 152, 84, 15);
        break;
    case 5:  // bike
        p.ell(52, 80, 18, 18, 0x0B0C10FF);
        p.ell(52, 80, 12, 12, 0x161B24FF);
        p.ell(140, 80, 18, 18, 0x0B0C10FF);
        p.ell(140, 80, 12, 12, 0x161B24FF);
        p.line(52, 80, 88, 60, 4, 0x8A93A3FF);
        p.line(88, 60, 140, 80, 4, 0x8A93A3FF);
        p.line(120, 52, 140, 80, 4, 0x8A93A3FF);
        p.poly({{80, 50}, {112, 44}, {122, 56}, {90, 62}}, body);
        p.poly({{58, 54}, {84, 50}, {86, 56}, {60, 58}}, 0x15171CFF);
        p.line(120, 52, 128, 38, 4, 0x2A2F38FF);
        p.line(122, 38, 136, 40, 3, 0x2A2F38FF);
        break;
    default:  // boat
        p.rect(0, 80, 192, 28, 0x173452FF);
        p.poly({{10, 64}, {184, 58}, {166, 86}, {38, 86}}, body);
        p.poly({{70, 60}, {80, 40}, {128, 40}, {140, 60}}, 0xE8ECF2FF);
        p.rect(84, 46, 40, 8, glass);
        p.rect(10, 70, 170, 3, dark);
        p.rect(20, 92, 150, 2, 0x5C86B0A0);
        break;
    }
}
void person(Painter& p, uint32_t skin, uint32_t shirt, uint32_t hair, int variant) {
    backdrop(p, 0x353046FF, 0x15131EFF);
    if (variant == 2) p.poly({{70, 30}, {122, 30}, {128, 74}, {64, 74}}, hair);  // long hair behind
    p.poly({{36, 108}, {42, 86}, {62, 76}, {84, 71}, {108, 71}, {130, 76}, {150, 86}, {156, 108}}, shirt);
    p.rect(87, 56, 18, 18, mix(skin, 0x000000FF, 0.15f));
    p.poly({{84, 71}, {96, 86}, {108, 71}}, mix(skin, 0x000000FF, 0.1f));
    p.ell(96, 42, 17, 21, skin);
    if (variant == 1) {  // cap
        p.ell(96, 28, 19, 10, shirt);
        p.rect(96, 30, 26, 4, mix(shirt, 0x000000FF, 0.3f));
    } else {
        p.ell(96, 28, 18, 10, hair);
    }
    if (variant == 3) {  // sunglasses
        p.ell(89, 40, 6, 4, 0x0D0F14FF);
        p.ell(103, 40, 6, 4, 0x0D0F14FF);
        p.rect(89, 39, 14, 2, 0x0D0F14FF);
    }
}
void animal(Painter& p, int kind, uint32_t fur) {
    backdrop(p, 0x2C3B2EFF, 0x111811FF);
    const uint32_t dark = mix(fur, 0x000000FF, 0.35f);
    if (kind == 1) {  // bird
        p.ell(96, 58, 30, 16, fur);
        p.ell(124, 44, 11, 11, fur);
        p.poly({{133, 42}, {148, 46}, {133, 49}}, 0xE8B04AFF);
        p.poly({{78, 52}, {114, 48}, {92, 72}}, dark);
        p.poly({{66, 56}, {48, 50}, {52, 62}}, dark);
        p.line(92, 72, 90, 86, 2, 0xE8B04AFF);
        p.line(102, 72, 104, 86, 2, 0xE8B04AFF);
        return;
    }
    const bool deer = kind == 2, cat = kind == 3;
    const float legH = deer ? 30.f : 18.f, by = deer ? 50.f : 62.f;
    p.ell(92, by, cat ? 30.f : 40.f, cat ? 12.f : 16.f, fur);
    p.ell(cat ? 124.f : 136.f, by - 16, cat ? 11.f : 13.f, cat ? 10.f : 12.f, fur);
    if (!cat) p.ell(149, by - 12, 8, 5, dark);
    p.poly({{cat ? 116.f : 128.f, by - 24}, {cat ? 118.f : 130.f, by - 36}, {cat ? 124.f : 136.f, by - 26}}, dark);
    if (cat) p.poly({{126, by - 24}, {132, by - 36}, {134, by - 24}}, dark);
    for (float lx : {cat ? 72.f : 62.f, cat ? 82.f : 76.f, cat ? 102.f : 106.f, cat ? 110.f : 120.f})
        p.rect(lx, by + 8, 7, legH, lx < 90 ? dark : fur);
    if (deer) {
        p.line(130, by - 26, 122, by - 48, 3, 0xC8B08AFF);
        p.line(124, by - 42, 114, by - 50, 3, 0xC8B08AFF);
        p.line(140, by - 26, 146, by - 48, 3, 0xC8B08AFF);
        p.line(145, by - 42, 156, by - 50, 3, 0xC8B08AFF);
    }
    p.line(cat ? 62.f : 52.f, by - 4, cat ? 50.f : 36.f, cat ? by - 30 : by - 16, 5, fur);
}
void prop(Painter& p, int kind) {
    backdrop(p, 0x3A3328FF, 0x16130EFF);
    switch (kind) {
    case 0:  // traffic cone
        p.poly({{80, 84}, {96, 26}, {112, 84}}, 0xF07A28FF);
        p.poly({{86, 62}, {106, 62}, {109, 72}, {83, 72}}, 0xF2F2F2FF);
        p.poly({{90, 44}, {102, 44}, {104, 52}, {88, 52}}, 0xF2F2F2FF);
        p.rect(68, 82, 56, 6, 0xC85E1CFF);
        break;
    case 1:  // barrel
        p.rect(74, 34, 44, 52, 0x2F6FB0FF);
        p.ell(96, 34, 22, 6, 0x4A8AD0FF);
        p.rect(74, 48, 44, 3, 0x1E4A78FF);
        p.rect(74, 70, 44, 3, 0x1E4A78FF);
        break;
    case 2:  // crate
        p.rect(64, 40, 64, 46, 0x9A6A3AFF);
        p.line(64, 40, 128, 86, 4, 0x6E4A26FF);
        p.line(128, 40, 64, 86, 4, 0x6E4A26FF);
        p.rect(64, 40, 64, 5, 0x6E4A26FF);
        p.rect(64, 81, 64, 5, 0x6E4A26FF);
        break;
    case 3:  // bench
        for (int i = 0; i < 3; ++i) p.rect(46, 34 + i * 9.f, 100, 5, 0x8A5A34FF);
        p.rect(46, 62, 100, 6, 0x8A5A34FF);
        p.rect(52, 66, 6, 20, 0x30343BFF);
        p.rect(134, 66, 6, 20, 0x30343BFF);
        break;
    case 4:  // hydrant
        p.rect(84, 44, 24, 42, 0xC8322EFF);
        p.ell(96, 42, 14, 8, 0xE04A44FF);
        p.rect(76, 54, 40, 9, 0xA82724FF);
        p.rect(78, 82, 36, 6, 0x8A1E1CFF);
        break;
    default:  // trash can
        p.poly({{74, 40}, {118, 40}, {114, 86}, {78, 86}}, 0x3F6B4AFF);
        p.rect(70, 34, 52, 7, 0x2E5238FF);
        p.rect(88, 28, 16, 6, 0x2E5238FF);
        break;
    }
}

// Paints one atlas page with `count` tiles; tile i gets painter(i).
template <class Fn>
bool buildAtlasPage(ID2D1Factory* d2d, IWICImagingFactory* wic, const std::wstring& path, int count, Fn tile) {
    IWICBitmap* bmp = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(wic->CreateBitmap(kPage, kPage, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(
            bmp, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &rt)))
        return false;
    ID2D1SolidColorBrush* brush = nullptr;
    rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &brush);
    rt->BeginDraw();
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    for (int i = 0; i < count && i < kAtlasCols * kAtlasRows; ++i) {
        const float x = static_cast<float>((i % kAtlasCols) * kCellW + 2), y = static_cast<float>((i / kAtlasCols) * kCellH + 2);
        rt->PushAxisAlignedClip(D2D1::RectF(x, y, x + kTileW, y + kTileH), D2D1_ANTIALIAS_MODE_ALIASED);
        Painter p{d2d, rt, brush, x, y, kTileW / 192.f};
        tile(p, i);
        rt->PopAxisAlignedClip();
    }
    const bool ok = SUCCEEDED(rt->EndDraw()) && savePng(wic, bmp, path);
    brush->Release();
    rt->Release();
    bmp->Release();
    return ok;
}

const uint32_t kBody[] = {0xC8323CFF, 0xDADDE2FF, 0x2F5FA8FF, 0xF2F2F2FF, 0x3A3F48FF, 0x1E7A52FF,
                          0xE0A020FF, 0x16181DFF, 0x7A3CA8FF, 0x5A6470FF};
bool buildAtlases(ID2D1Factory* d2d, IWICImagingFactory* wic, const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    bool ok = buildAtlasPage(d2d, wic, dir + L"\\vehicle_0.png", 20,
                             [](Painter& p, int i) { vehicle(p, i % 7, kBody[(i * 3 + (i / 7)) % 10]); });
    const uint32_t skin[] = {0xF1C7A5FF, 0xC68B62FF, 0x8D5A3BFF, 0xE8B48FFF, 0x5E3A26FF};
    const uint32_t shirt[] = {0xC8323CFF, 0x2F5FA8FF, 0xF2F2F2FF, 0x1E7A52FF, 0xE0A020FF, 0x26303DFF, 0x7A3CA8FF};
    const uint32_t hair[] = {0x2A1D14FF, 0x6B4A2BFF, 0xD8B46AFF, 0x101010FF, 0x8A8A8AFF};
    ok = buildAtlasPage(d2d, wic, dir + L"\\ped_0.png", 20, [&](Painter& p, int i) {
             person(p, skin[i % 5], shirt[(i * 2) % 7], hair[(i + 2) % 5], i % 4);
         }) && ok;
    const uint32_t fur[] = {0xB07A44FF, 0x6A6A6AFF, 0x9A6B3EFF, 0x2A2A2AFF, 0xD8D0C0FF, 0x4A6FA0FF};
    ok = buildAtlasPage(d2d, wic, dir + L"\\animal_0.png", 8, [&](Painter& p, int i) { animal(p, i % 4, fur[i % 6]); }) && ok;
    ok = buildAtlasPage(d2d, wic, dir + L"\\object_0.png", 12, [](Painter& p, int i) { prop(p, i % 6); }) && ok;
    return ok;
}

// Tile -> pixel rectangle; this is the whole lookup the menu needs at draw time.
void thumb(int type, int tile, float x, float y, float w, float h, float opacity = 1.f) {
    if (tile < 0 || g_atlasTex[type] < 0) return;
    drawImageRegion(g_atlasTex[type], x / W, y / H, w / W, h / H, (tile % kAtlasCols) * kCellW + 2,
                    (tile / kAtlasCols) * kCellH + 2, kTileW, kTileH, opacity);
}

// ============================================================ VARIANT D
// "Hub 2": variant C plus human-readable model names and atlas previews on
// every spawnable model. Name sources: USER (named in the menu), DICT
// (ViceHook_ModelNames.tsv), AUTO (traits from model natives, no name yet).
namespace vd {
using namespace vc;
constexpr uint32_t SRC_USER = 0x4FF0C0FF, SRC_DICT = 0x6FA8FFFF, SRC_AUTO = 0xF2C56BFF;

struct Model {
    const char* name;  // nullptr = unnamed
    const char* cls;
    const char* src;   // USER / DICT / AUTO
    const char* key;
    const char* traits;
    int tile;          // -1 = no preview yet
    int seen;
};
uint32_t srcColour(const char* s) {
    if (!strcmp(s, "USER")) return SRC_USER;
    if (!strcmp(s, "DICT")) return SRC_DICT;
    return SRC_AUTO;
}
void noPreview(float x, float y, float w, float h) {
    R(x, y, w, h, 0x0D1118FF);
    for (float i = 0; i < w; i += 24) R(x + i, y, 1, h, 0x141A24FF);
    TC("NO PREVIEW", x + w / 2, y + h / 2 - 22, 24, 13, DIM, 1);
    TC("Y  capture in game", x + w / 2, y + h / 2 + 2, 22, 12, 0x6C7A8EFF, 1);
}
void sourceBadge(float x, float y, const char* src) {
    const uint32_t c = srcColour(src);
    R(x, y, 50, 22, 0x0A0D12D8);
    R(x, y, 3, 22, c);
    TC(src, x + 27, y, 22, 10.5f, c, 1);
}
void filterChips(const char* const* labels, const float* widths, int n, int active, float y = 176) {
    float x = L;
    for (int i = 0; i < n; ++i) {
        R(x, y, widths[i], 40, i == active ? 0xF2F5F8FF : CARD2);
        TC(labels[i], x + widths[i] / 2, y, 40, 14, i == active ? 0x0A0D12FF : MUT, 1);
        x += widths[i] + 10;
    }
}
void button(float x, float y, float w, const char* k, uint32_t kc, const char* label, bool primary = false) {
    R(x, y, w, 44, primary ? A(MINT, 0x30) : CARD2);
    if (primary) frame(x, y, w, 44, A(MINT, 0xA0));
    R(x + 12, y + 10, 24, 24, 0x222B38FF);
    TC(k, x + 24, y + 10, 24, 12.5f, kc, 1);
    TC(label, x + 46, y, 44, 14, primary ? MINT : TXT);
}

const Model kVehicles[] = {
    {"Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler", "SPORTS", "USER", "0x3D45E1E69EC09232", "Vehicle \xC2\xB7 2 seats \xC2\xB7 4.5 m", 1, 31},
    {"Sample Sedan LX", "SEDAN", "DICT", "0x0123456789ABCDEF", "Vehicle \xC2\xB7 4 seats \xC2\xB7 4.9 m", 0, 12},
    {nullptr, nullptr, "AUTO", "0x2B8D6F1A4C9E3075", "Vehicle \xC2\xB7 5 seats \xC2\xB7 5.1 m", 2, 3},
    {"Lieferwagen grau", "VAN", "USER", "0x0E7A3C5B9D2F1864", "Vehicle \xC2\xB7 3 seats \xC2\xB7 5.6 m", 3, 44},
    {nullptr, nullptr, "AUTO", "0x5D27C0A1E8B34F96", "Boat \xC2\xB7 4 seats \xC2\xB7 7.2 m", 6, 2},
    {"Pickup Offroad grau", "TRUCK", "USER", "0x1123456789ABCDEF", "Vehicle \xC2\xB7 2 seats \xC2\xB7 5.3 m", 11, 9},
    {"Sample Sport Bike", "BIKE", "DICT", "0x4123456789ABCDEF", "Vehicle \xC2\xB7 2 seats \xC2\xB7 2.1 m", 5, 6},
    {nullptr, nullptr, "AUTO", "0x6A1F3C8E2D4B5970", "Vehicle \xC2\xB7 2 seats \xC2\xB7 4.3 m", -1, 4},
    {"Coup\xC3\xA9 gr\xC3\xBCn", "SPORTS", "USER", "0x7B2E4D9F1C3A5862", "Vehicle \xC2\xB7 2 seats \xC2\xB7 4.8 m", 8, 17},
    {nullptr, nullptr, "AUTO", "0x8C3F5EA02D4B6973", "Vehicle \xC2\xB7 4 seats \xC2\xB7 4.7 m", -1, 1},
};

void card(float x, float y, float w, const Model& m, int type, bool focused, const char* unnamed) {
    const float th = w * 135.f / 240.f, h = th + 92;
    R(x, y, w, h, focused ? 0x1A2533F2 : CARD);
    if (m.tile >= 0) thumb(type, m.tile, x, y, w, th);
    else noPreview(x, y, w, th);
    sourceBadge(x + 10, y + 10, m.src);
    if (focused) focus(x, y, w, h);
    T(m.name ? m.name : unnamed, x + 16, y + th + 10, 16.5f, m.name ? TXT : AMB);
    float cx = x + 16;
    if (m.cls) {
        const float cw = 14 + static_cast<float>(strlen(m.cls)) * 8.2f;
        chip(cx, y + th + 38, cw, 20, MINT, m.cls, 10);
        cx += cw + 10;
    }
    T(m.key, cx, y + th + 39, 12.5f, MUT);
    T(m.traits, x + 16, y + th + 64, 12, DIM);
}

// --- D1 Vehicle Hangar with previews and names
void hangar() {
    const char* pages[] = {"Vehicle controls", "Hangar"};
    chrome(2, pages, 2, 1);
    const char* f[] = {"All  128", "Named  41", "Unnamed  87", "With preview  64", "No preview  64"};
    const float fw[] = {110, 130, 146, 176, 160};
    filterChips(f, fw, 5, 0);
    R(L + CWD - 300, 176, 300, 40, CARD2);
    TC("Search name or model key\xE2\x80\xA6", L + CWD - 284, 176, 40, 13.5f, DIM);
    TC("Class  \xE2\x80\xB9 All classes \xE2\x80\xBA", L + CWD - 320, 176, 40, 14, MUT, 2);
    const float cw = 345;
    for (int i = 0; i < 10; ++i)
        card(L + (i % 5) * (cw + 16), 232 + (i / 5) * 302.f, cw, kVehicles[i], AT_VEHICLE, i == 0, "Unnamed vehicle");
    // Drawer.
    const float dy = 840;
    R(L, dy, CWD, 166, 0x141C29F4);
    R(L, dy, CWD, 3, MINT);
    thumb(AT_VEHICLE, 1, L + 16, dy + 16, 240, 135);  // native tile size: pixel exact
    const float tx = L + 284;
    T("Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler", tx, dy + 16, 26, TXT);
    chip(tx, dy + 58, 76, 24, MINT, "SPORTS", 11);
    sourceBadge(tx + 86, dy + 59, "USER");
    T("named in the menu  \xC2\xB7  saved to ViceHook_ModelNames.tsv", tx + 150, dy + 61, 12.5f, MUT);
    T("0x3D45E1E69EC09232  \xC2\xB7  spawn_key64  \xC2\xB7  seen 31\xC3\x97  \xC2\xB7  first seen 20:51", tx, dy + 94, 14, TXT);
    T("Auto traits: vehicle \xC2\xB7 2 seats \xC2\xB7 4.5 \xC3\x97 1.9 \xC3\x97 1.3 m (model dimensions)", tx, dy + 122, 12.5f, DIM);
    const float bx = L + CWD - 3 * 236 - 16;
    button(bx, dy + 24, 226, "A", 0x6BD96BFF, "Spawn", true);
    button(bx + 236, dy + 24, 226, "X", 0x5AA9FFFF, "Rename / identify");
    button(bx + 472, dy + 24, 226, "Y", 0xFFD34DFF, "Capture preview");
    T("Preview: vehicle_0.png  \xC2\xB7  tile 1  \xC2\xB7  240\xC3\x97" "135", bx, dy + 92, 12, DIM);
    T("Page 1 of 13  \xC2\xB7  LT / RT", L + CWD - 16, dy + 92, 12, DIM, 2);
}

// --- D2 Identify / rename dialog over the hangar
void identify() {
    hangar();
    R(0, 0, W, H, 0x000000B8);
    const float x = 300, y = 140, w = 1320, h = 810;
    R(x, y, w, h, 0x121823FC);
    R(x, y, w, 3, MINT);
    T("Identify model", x + 32, y + 26, 26, TXT);
    T("Vehicle  \xC2\xB7  0x3D45E1E69EC09232  \xC2\xB7  spawn_key64", x + 32, y + 66, 14, MUT);
    TC("B  close", x + w - 32, y + 24, 30, 13, DIM, 2);
    // Preview column.
    const float px = x + 32, py = y + 110;
    thumb(AT_VEHICLE, 1, px, py, 480, 270);
    frame(px, py, 480, 270, LINE);
    T("PREVIEW", px, py + 290, 12, DIM);
    T("captured 21:40  \xC2\xB7  vehicle_0.png  \xC2\xB7  tile 1", px, py + 310, 13, MUT);
    button(px, py + 344, 480, "Y", 0xFFD34DFF, "Recapture (menu hidden for one frame)");
    T("The capture is a 240\xC3\x97" "135 crop of the game image", px, py + 404, 12, DIM);
    T("around the model, packed into the atlas by the worker.", px, py + 422, 12, DIM);
    T("SEEN", px, py + 470, 12, DIM);
    T("31 sightings  \xC2\xB7  9 passes  \xC2\xB7  first seen 20:51", px, py + 490, 14, TXT);
    // Form column.
    const float fx = x + 560, fw = w - 560 - 32;
    T("DETECTED TRAITS  \xC2\xB7  automatic, from model natives (unverified)", fx, py, 12, DIM);
    const char* traits[] = {"Vehicle", "not a boat", "2 seats", "4.5 \xC3\x97 1.9 \xC3\x97 1.3 m"};
    const float tw[] = {90, 110, 84, 160};
    float cx = fx;
    for (int i = 0; i < 4; ++i) {
        R(cx, py + 24, tw[i], 30, 0x1C2533FF);
        TC(traits[i], cx + tw[i] / 2, py + 24, 30, 13, TXT, 1);
        cx += tw[i] + 8;
    }
    T("NAME", fx, py + 86, 12, DIM);
    R(fx, py + 108, fw, 52, 0x0C1017FF);
    frame(fx, py + 108, fw, 52, MINT, 2);
    TC("Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler|", fx + 18, py + 108, 52, 20, TXT);
    TC("22 / 48", fx + fw - 16, py + 108, 52, 12, DIM, 2);
    T("Keyboard: type directly   \xC2\xB7   Pad: X opens the on-screen keyboard", fx, py + 170, 12.5f, DIM);
    T("CLASS", fx, py + 214, 12, DIM);
    const char* cls[] = {"SPORTS", "MUSCLE", "SEDAN", "COMPACT", "SUV", "VAN", "TRUCK", "BIKE", "BOAT", "AIR", "SERVICE", "OTHER"};
    const float cwid = (fw - 3 * 10) / 4;
    for (int i = 0; i < 12; ++i) {
        const float bx = fx + (i % 4) * (cwid + 10), by = py + 236 + (i / 4) * 46.f;
        R(bx, by, cwid, 38, i == 0 ? 0xF2F5F8FF : CARD2);
        TC(cls[i], bx + cwid / 2, by, 38, 13.5f, i == 0 ? 0x0A0D12FF : MUT, 1);
    }
    T("SAVED AS", fx, py + 396, 12, DIM);
    T("vehicle   spawn_key64   0x3D45E1E69EC09232   Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler   sports", fx, py + 418, 13.5f, 0xC5D0DCFF);
    T("\xE2\x86\x92  ViceHook_ModelNames.tsv (name source: user). Dictionary names are never overwritten;", fx, py + 446, 12.5f, MUT);
    T("    a shared community dictionary can be merged in later.", fx, py + 466, 12.5f, MUT);
    button(fx, py + 530, 240, "A", 0x6BD96BFF, "Save name", true);
    button(fx + 252, py + 530, 200, "B", 0xFF6464FF, "Cancel");
    button(fx + 464, py + 530, fw - 464, "X", 0x5AA9FFFF, "Keyboard");
}

// --- D3 Candidates as a list with previews
void candidates() {
    const char* pages[] = {"NPC", "Animals", "Props", "Candidates", "Logger"};
    chrome(3, pages, 5, 3);
    const char* f[] = {"All  44", "Ready  12", "New  11", "Observed  8", "Repeated  6", "Rejected  2"};
    const float fw[] = {100, 120, 104, 136, 136, 130};
    filterChips(f, fw, 6, 1);
    TC("Category  \xE2\x80\xB9 All \xE2\x80\xBA", L + 1180, 176, 40, 14, MUT, 2);
    struct C {
        int type, tile;
        const char* name;
        const char* src;
        const char* traits;
        const char* key;
        const char* cat;
        const char* status;
        int conf;
        const char* seen;
    };
    const C rows[] = {
        {AT_NPC, 3, nullptr, "AUTO", "Human \xC2\xB7 male", "0x8A31F0C2D4E57B19", "NPC", "VALIDATED", 86, "12 s"},
        {AT_VEHICLE, 1, "Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler", "USER", "Vehicle \xC2\xB7 2 seats \xC2\xB7 4.5 m", "0x3D45E1E69EC09232", "VEH", "VALIDATED", 92, "4 s"},
        {AT_ANIMAL, 0, nullptr, "AUTO", "Non-human ped \xC2\xB7 quadruped?", "0x74F3A9C0E15B2D68", "ANM", "VALIDATED", 79, "25 s"},
        {AT_ANIMAL, 1, nullptr, "AUTO", "Non-human ped", "0x1F0B77A3C9E2D640", "ANM", "REPEATED", 61, "40 s"},
        {AT_PROP, 0, "Leitkegel orange", "USER", "Object \xC2\xB7 0.5 \xC3\x97 0.5 \xC3\x97 0.9 m", "0xA0C5E8F2B4D61937", "PROP", "REPEATED", 55, "1 min"},
        {AT_VEHICLE, -1, nullptr, "AUTO", "Vehicle \xC2\xB7 4 seats \xC2\xB7 4.7 m", "0x2B8D6F1A4C9E3075", "VEH", "OBSERVED", 33, "8 s"},
        {AT_PROP, 2, nullptr, "AUTO", "Object \xC2\xB7 1.2 \xC3\x97 1.2 \xC3\x97 1.0 m", "0x6C2E91D0B37A4F85", "PROP", "OBSERVED", 38, "1 min"},
        {AT_NPC, 6, nullptr, "AUTO", "Human \xC2\xB7 female", "0x52D8E4A1F07C3B96", "NPC", "NEW", 14, "5 s"},
    };
    const float lw = 1180, rh = 84;
    for (int i = 0; i < 8; ++i) {
        const C& c = rows[i];
        const float y = 232 + i * (rh + 6);
        const bool sel = i == 0;
        R(L, y, lw, rh, sel ? 0x1A2533F2 : CARD);
        if (sel) R(L, y, 4, rh, MINT);
        if (c.tile >= 0) thumb(c.type, c.tile, L + 10, y + 6, 128, 72);
        else {
            R(L + 10, y + 6, 128, 72, 0x0D1118FF);
            TC("NO PREVIEW", L + 74, y + 6, 72, 10.5f, DIM, 1);
        }
        const char* unnamed = c.type == AT_NPC ? "Unnamed NPC" : c.type == AT_ANIMAL ? "Unnamed animal" : c.type == AT_PROP ? "Unnamed prop" : "Unnamed vehicle";
        T(c.name ? c.name : unnamed, L + 156, y + 10, 16, c.name ? TXT : AMB);
        sourceBadge(L + 156, y + 36, c.src);
        T(c.traits, L + 216, y + 38, 12.5f, MUT);
        T(c.key, L + 156, y + 62, 12, DIM);
        chip(L + 560, y + 30, 56, 24, catColour(c.cat), c.cat, 11);
        chip(L + 636, y + 30, 112, 24, statusColour(c.status), c.status, 10.5f);
        bar(L + 772, y + 40, 150, 5, c.conf / 100.f, statusColour(c.status));
        char b[16];
        snprintf(b, sizeof b, "%d%%", c.conf);
        TC(b, L + 970, y, rh, 14, TXT, 2);
        TC(c.seen, L + lw - 20, y, rh, 13, MUT, 2);
    }
    // Detail panel.
    const float dx = L + lw + 16, dw = CWD - lw - 16;
    R(dx, 232, dw, 714, 0x141C29F4);
    R(dx, 232, dw, 3, MINT);
    thumb(AT_NPC, 3, dx + 16, 250, dw - 32, (dw - 32) * 135.f / 240.f);
    const float ty = 250 + (dw - 32) * 135.f / 240.f + 16;
    T("Unnamed NPC", dx + 16, ty, 24, AMB);
    sourceBadge(dx + 16, ty + 40, "AUTO");
    T("Human \xC2\xB7 male  (IS_PED_HUMAN, IS_PED_MALE)", dx + 76, ty + 42, 12.5f, MUT);
    T("0x8A31F0C2D4E57B19  \xC2\xB7  86% confidence  \xC2\xB7  23 sightings", dx + 16, ty + 74, 13.5f, TXT);
    button(dx + 16, ty + 112, dw - 32, "A", 0x6BD96BFF, "Accept into NPC Library", true);
    button(dx + 16, ty + 164, (dw - 42) / 2, "X", 0x5AA9FFFF, "Name it");
    button(dx + 26 + (dw - 42) / 2, ty + 164, (dw - 42) / 2, "Y", 0xFFD34DFF, "Recapture");
    T("NUM . / pad D-left: reject  \xC2\xB7  a name can be given before or after import", dx + 16, ty + 222, 12, DIM);
}

// --- D4 NPC Library dense grid
void npcs() {
    const char* pages[] = {"NPC", "Animals", "Props", "Candidates", "Logger"};
    chrome(3, pages, 5, 0);
    const char* f[] = {"All  64", "Named  21", "Unnamed  41", "Player models  2"};
    const float fw[] = {104, 126, 140, 176};
    filterChips(f, fw, 4, 0);
    TC("Density  \xE2\x80\xB9 6 per row \xE2\x80\xBA", L + CWD, 176, 40, 14, MUT, 2);
    const Model m[] = {
        {"Beach Vendor (sample)", nullptr, "DICT", "0x0F31A2C4D5E6B798", "", 0, 23},
        {"Jogger, blue shirt", nullptr, "USER", "0x1C2D3E4F5A6B7C8D", "", 4, 17},
        {nullptr, nullptr, "AUTO", "0x8A31F0C2D4E57B19", "", 3, 23},
        {"Security Guard (sample)", nullptr, "DICT", "0x4B5C6D7E8F901A2B", "", 5, 14},
        {"Tourist with cap", nullptr, "USER", "0x3A4B5C6D7E8F9012", "", 9, 12},
        {nullptr, nullptr, "AUTO", "0x52D8E4A1F07C3B96", "", 6, 4},
        {"Player model", nullptr, "DICT", "0x9B4C1E7F2A6D8053", "", 7, 9},
        {"Dock Worker (sample)", nullptr, "DICT", "0x2E3F4A5B6C7D8E9F", "", 2, 31},
        {nullptr, nullptr, "AUTO", "0xC41A7E09D3B5F268", "", -1, 2},
        {"Waiter, sunglasses", nullptr, "USER", "0x6D7E8F90A1B2C3D4", "", 11, 8},
        {nullptr, nullptr, "AUTO", "0x7E8F90A1B2C3D4E5", "", 8, 6},
        {"Cyclist (sample)", nullptr, "DICT", "0x5C6D7E8F901A2B3C", "", 13, 7},
        {nullptr, nullptr, "AUTO", "0x8F90A1B2C3D4E5F6", "", 10, 5},
        {"Builder", nullptr, "USER", "0x90A1B2C3D4E5F607", "", 14, 3},
        {nullptr, nullptr, "AUTO", "0xA1B2C3D4E5F60718", "", -1, 1},
        {"Lifeguard (sample)", nullptr, "DICT", "0xB2C3D4E5F6071829", "", 15, 11},
        {nullptr, nullptr, "AUTO", "0xC3D4E5F60718293A", "", 12, 2},
        {"Gardener", nullptr, "USER", "0xD4E5F60718293A4B", "", 17, 5},
    };
    const char* traits[] = {"Human \xC2\xB7 female", "Human \xC2\xB7 male", "Human \xC2\xB7 male", "Human \xC2\xB7 male",
                            "Human \xC2\xB7 female", "Human \xC2\xB7 female", "Player model \xC2\xB7 excluded", "Human \xC2\xB7 male",
                            "Human \xC2\xB7 male", "Human \xC2\xB7 male", "Human \xC2\xB7 female", "Human \xC2\xB7 male",
                            "Human \xC2\xB7 female", "Human \xC2\xB7 male", "Human \xC2\xB7 female", "Human \xC2\xB7 female",
                            "Human \xC2\xB7 male", "Human \xC2\xB7 male"};
    const float cw = (CWD - 5 * 12) / 6, th = cw * 135.f / 240.f, ch = th + 70;
    for (int i = 0; i < 18; ++i) {
        const float x = L + (i % 6) * (cw + 12), y = 232 + (i / 6) * (ch + 12);
        const bool player = i == 6, focused = i == 2;
        R(x, y, cw, ch, focused ? 0x1A2533F2 : CARD);
        if (m[i].tile >= 0) thumb(AT_NPC, m[i].tile, x, y, cw, th, player ? 0.35f : 1.f);
        else noPreview(x, y, cw, th);
        if (player) {
            R(x, y + th - 26, cw, 26, A(RED, 0x40));
            TC("PLAYER MODEL \xC2\xB7 EXCLUDED", x + cw / 2, y + th - 26, 26, 11, RED, 1);
        } else {
            sourceBadge(x + 8, y + 8, m[i].src);
        }
        if (focused) focus(x, y, cw, ch);
        T(m[i].name ? m[i].name : "Unnamed NPC", x + 14, y + th + 8, 15, player ? MUT : (m[i].name ? TXT : AMB));
        T(m[i].key, x + 14, y + th + 32, 12, MUT);
        T(traits[i], x + 14, y + th + 50, 11.5f, DIM);
    }
}
}  // namespace vd

namespace vd {
// --- D5 Labs: placeholder + roadmap for new functions (from the feasibility check)
void labs() {
    const char* pages[] = {"Cash / Account", "Settings", "Labs", "Debugger"};
    chrome(5, pages, 4, 2);
    T("Labs", L, 172, 26, TXT);
    T("New functions land here first: experimental, OFF by default, one switch per feature. Status from the native DB check.",
      L, 210, 13.5f, MUT);
    R(L + CWD - 260, 176, 260, 40, A(AMB, 0x22));
    TC("EXPERIMENTAL FEATURES  OFF", L + CWD - 130, 176, 40, 13, AMB, 1);
    struct F {
        const char* name;
        const char* area;
        const char* hint;
    };
    struct Col {
        const char* title;
        const char* sub;
        uint32_t c;
        std::vector<F> items;
    };
    const Col cols[] = {
        {"READY TO BUILD", "natives present (corroborated)", GRN,
         {{"Revive player", "PLAYER", "RESURRECT_PED \xC2\xB7 REVIVE_INJURED_PED"},
          {"Clean blood, dirt, wetness, sweat", "PLAYER", "CLEAR_PED_BLOOD_DAMAGE \xC2\xB7 CLEAR_PED_WETNESS"},
          {"All factions friendly", "PLAYER", "SET_RELATIONSHIP_BETWEEN_GROUPS"},
          {"Clear shocking events", "PLAYER", "REMOVE_ALL_SHOCKING_EVENTS"},
          {"No homing lock-on", "VEHICLE", "SET_VEHICLE_ALLOW_HOMING_MISSLE_LOCKON"},
          {"Reinforced vehicle / no explosion", "VEHICLE", "SET_VEHICLE_STRONG \xC2\xB7 SET_ENTITY_PROOFS"},
          {"Lightning strike", "WORLD", "FORCE_LIGHTNING_FLASH"},
          {"Reveal map", "WORLD", "SET_MINIMAP_FOW_REVEAL_COORDINATE"}}},
        {"NEEDS RESEARCH", "inferred natives or new subsystem", 0x6FA8FFFF,
         {{"Unlimited focus", "PLAYER", "VI_FILL_PLAYER_SPECIAL_ABILITY_PART (inferred)"},
          {"Freecam", "WORLD", "CREATE_CAMERA \xC2\xB7 RENDER_SCRIPT_CAMS"},
          {"Bodyguards", "PLAYER", "VI_CREATE_PED_ASYNC (inferred) \xC2\xB7 groups"},
          {"Animations / scenarios", "PLAYER", "REQUEST_ANIM_DICT \xC2\xB7 scenario natives"},
          {"Vehicle tuning", "VEHICLE", "SET_VEHICLE_MOD_KIT (inferred)"},
          {"Ped cash", "PLAYER", "SET_PED_MONEY (not the bank)"}}},
        {"BLOCKED", "no native in the DB yet", RED,
         {{"Armour for all slots", "PLAYER", "no ARMOUR native"},
          {"Player weapon damage x", "PLAYER", "only AI damage modifiers"},
          {"Skip cutscenes", "WORLD", "no cutscene control native"},
          {"Custom vehicle colours", "VEHICLE", "only GET_VEHICLE_COLOURS"},
          {"Give single weapons", "PLAYER", "only weapon collections"},
          {"Wardrobe / bank / ramp", "MISC", "no setter found"}}},
    };
    const float cw = (CWD - 2 * 16) / 3;
    for (int c = 0; c < 3; ++c) {
        const float x = L + c * (cw + 16), y = 250;
        R(x, y, cw, 52, CARD2);
        R(x, y, cw, 3, cols[c].c);
        T(cols[c].title, x + 18, y + 10, 14, cols[c].c);
        T(cols[c].sub, x + 18, y + 30, 11.5f, DIM);
        char n[8];
        snprintf(n, sizeof n, "%zu", cols[c].items.size());
        TC(n, x + cw - 18, y, 52, 20, TXT, 2);
        float iy = y + 62;
        for (size_t i = 0; i < cols[c].items.size(); ++i) {
            const F& f = cols[c].items[i];
            const bool focused = c == 0 && i == 0;
            R(x, iy, cw, 76, focused ? 0x1A2533F2 : CARD);
            if (focused) focus(x, iy, cw, 76);
            T(f.name, x + 18, iy + 12, 15.5f, c == 2 ? MUT : TXT);
            chip(x + 18, iy + 42, 78, 20, c == 0 ? GRN : c == 1 ? 0x6FA8FFFF : RED, f.area, 10);
            T(f.hint, x + 106, iy + 43, 11.5f, DIM);
            if (c == 0) {
                R(x + cw - 70, iy + 26, 52, 24, 0x2A3443FF);
                R(x + cw - 67, iy + 29, 20, 18, MUT);
            }
            iy += 84;
        }
    }
    T("Already in the menu: wanted reset, heal, auto repair, tyres, engine, time scale, traffic density, live coordinates, "
      "waypoint, saved positions, weather hold.",
      L, 988, 12.5f, DIM);
}

// --- D6 Debugger / signal recorder
void debugger() {
    const char* pages[] = {"Cash / Account", "Settings", "Labs", "Debugger"};
    chrome(5, pages, 4, 3);
    T("Signal recorder", L, 172, 26, TXT);
    T("Records what the game calls and what ViceHook observes. OFF by default; when OFF no hook is active and nothing is written.",
      L, 210, 13.5f, MUT);
    // Master switch.
    R(L + CWD - 330, 172, 330, 56, 0x15302BF0);
    focus(L + CWD - 330, 172, 330, 56);
    TC("Recording", L + CWD - 310, 172, 56, 17, TXT);
    TC("ON  \xC2\xB7  02:14", L + CWD - 100, 172, 56, 14, MINT, 2);
    R(L + CWD - 82, 188, 52, 24, MINT);
    R(L + CWD - 53, 191, 20, 18, 0x0A2A23FF);
    // Sources.
    const float lx = L, lw = 560;
    T("SOURCES", lx, 256, 12, DIM);
    struct S {
        const char* n;
        const char* d;
        bool on;
    };
    const S src[] = {{"Game native calls", "existing tracer: NAME, PREFIX* or 0xID", true},
                     {"Native call counts", "all natives for N seconds (hot list)", false},
                     {"Discovery diagnostics", "scan verdicts and buffer cells", true},
                     {"Entity events", "seen / lost / spawned / deleted", true},
                     {"Menu & input", "keys, pad, page changes", false},
                     {"Faults (SEH)", "native faults caught by ViceHook", true}};
    for (int i = 0; i < 6; ++i) {
        const float y = 280 + i * 78.f;
        R(lx, y, lw, 70, CARD);
        T(src[i].n, lx + 18, y + 12, 16, TXT);
        T(src[i].d, lx + 18, y + 40, 12.5f, MUT);
        R(lx + lw - 70, y + 23, 52, 24, src[i].on ? MINT : 0x2A3443FF);
        R(src[i].on ? lx + lw - 41 : lx + lw - 67, y + 26, 20, 18, src[i].on ? 0x0A2A23FF : MUT);
    }
    T("Ring buffer 4 MB  \xC2\xB7  written by the worker thread  \xC2\xB7  ViceHook_Signals.log rotates at 2 MB", lx, 758, 12, DIM);
    // Trace targets + rates.
    const float mx = L + lw + 16, mw = 520;
    T("TRACE TARGETS", mx, 256, 12, DIM);
    struct Tt {
        const char* n;
        const char* calls;
        float f;
    };
    const Tt tt[] = {{"GET_PED_NEARBY_PEDS", "1 240", 0.55f}, {"GET_ENTITY_MODEL", "9 812", 1.f},
                     {"SET_WEATHER_TYPE", "3", 0.02f},          {"VEHICLE::SET_VEHICLE_*", "418", 0.2f},
                     {"0x45D148872FEFFA2D", "0", 0.f}};
    for (int i = 0; i < 5; ++i) {
        const float y = 280 + i * 56.f;
        R(mx, y, mw, 48, CARD);
        TC(tt[i].n, mx + 16, y, 48, 14, TXT);
        TC(tt[i].calls, mx + mw - 16, y, 48, 14, MUT, 2);
        bar(mx + 16, y + 42, mw - 32, 3, tt[i].f, MINT);
    }
    button(mx, 568, (mw - 10) / 2, "A", 0x6BD96BFF, "Add target", true);
    button(mx + (mw + 10) / 2, 568, (mw - 10) / 2, "X", 0x5AA9FFFF, "Count all 10 s");
    T("STATUS", mx, 636, 12, DIM);
    const char* st[][2] = {{"Events / s", "412"}, {"Buffer", "1.3 / 4 MB"}, {"Dropped", "0"}, {"Log file", "884 KB / 2 MB"}};
    for (int i = 0; i < 4; ++i) {
        T(st[i][0], mx, 660 + i * 26.f, 14, MUT);
        T(st[i][1], mx + mw, 660 + i * 26.f, 14, i == 2 ? GRN : TXT, 2);
    }
    // Live tail.
    const float tx = mx + mw + 16, tw = L + CWD - tx;
    T("LIVE  \xC2\xB7  last events", tx, 256, 12, DIM);
    R(tx, 280, tw, 470, 0x0A0D13F2);
    struct Ln {
        const char* t;
        const char* src;
        const char* msg;
        uint32_t c;
    };
    const Ln ln[] = {{"21:40:12.418", "NAT", "GET_PED_NEARBY_PEDS(ped, buf) -> 16", MUT},
                     {"21:40:12.419", "DSC", "scan #148 peds OK 13 NPC 2 ANM 1 player", GRN},
                     {"21:40:12.420", "ENT", "seen NPC 0x8A31F0C2D4E57B19 d=18 m", TXT},
                     {"21:40:12.420", "ENT", "seen VEH 0x3D45E1E69EC09232 d=7 m", TXT},
                     {"21:40:12.512", "NAT", "SET_WEATHER_TYPE(0x8C2A..., 1, 0, 1) by script 0x1F", MUT},
                     {"21:40:13.006", "ENT", "lost NPC 0x52D8E4A1F07C3B96", DIM},
                     {"21:40:13.330", "FLT", "native 0x9E1C... faulted (caught), code 0xC0000005", RED},
                     {"21:40:14.002", "NAT", "GET_ENTITY_MODEL(veh) -> 0x3D45E1E69EC09232", MUT},
                     {"21:40:14.090", "DSC", "candidate 0x74F3... REPEATED -> VALIDATED", 0xB98CFFFF},
                     {"21:40:15.214", "MNU", "page Debugger, recording ON", DIM},
                     {"21:40:16.871", "NAT", "IS_WAYPOINT_ACTIVE() -> 1", MUT},
                     {"21:40:17.402", "ENT", "spawned VEH 0x0E7A3C5B9D2F1864 by ViceMenu", TXT}};
    for (int i = 0; i < 12; ++i) {
        const float y = 292 + i * 37.f;
        T(ln[i].t, tx + 14, y, 12, DIM);
        T(ln[i].src, tx + 112, y, 12, ln[i].c == RED ? RED : MINT);
        T(ln[i].msg, tx + 150, y, 12.5f, ln[i].c);
    }
    button(tx, 768, (tw - 20) / 3, "Y", 0xFFD34DFF, "Pause view");
    button(tx + (tw - 20) / 3 + 10, 768, (tw - 20) / 3, "B", 0xFF6464FF, "Clear");
    button(tx + 2 * ((tw - 20) / 3 + 10), 768, (tw - 20) / 3, "A", 0x6BD96BFF, "Flush to file");
    R(L, 836, CWD, 70, CARD);
    R(L, 836, 4, 70, AMB);
    T("Overhead: the tracer detours only the listed natives while recording; stopping disables every hook. Count mode touches all",
      L + 22, 850, 13, TXT);
    T("natives and is time-limited. Records stay local (no upload).", L + 22, 874, 13, TXT);
}
}  // namespace vd

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: guimockup <output directory>\n");
        return 2;
    }
    const int w = 1920, h = 1080;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw))) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
        FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(
            target, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                 D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &rt))) {
        fprintf(stderr, "no Direct2D/WIC\n");
        return 2;
    }
    struct Screen {
        const wchar_t* file;
        void (*fn)();
    };
    const Screen screens[] = {
        {L"A1-command-center-dashboard.png", va::dashboard}, {L"A2-command-center-player.png", va::player},
        {L"A3-command-center-logger.png", va::logger},       {L"A4-command-center-candidates.png", va::candidates},
        {L"B1-side-panel-player.png", vb::player},           {L"B2-side-panel-candidates.png", vb::candidates},
        {L"B3-side-panel-hangar.png", vb::hangar},           {L"C1-hub-home.png", vc::home},
        {L"C2-hub-discovery-pipeline.png", vc::pipeline},    {L"C3-hub-npc-library.png", vc::library},
        {L"D1-hub2-vehicle-hangar.png", vd::hangar},         {L"D2-hub2-identify-model.png", vd::identify},
        {L"D3-hub2-candidates.png", vd::candidates},         {L"D4-hub2-npc-library.png", vd::npcs},
        {L"D5-hub2-labs.png", vd::labs},                     {L"D6-hub2-signal-recorder.png", vd::debugger},
    };
    // Sample atlas pages (placeholder art) in the proposed format, then load them like the menu would.
    const std::wstring atlasDir = std::wstring(argv[1]) + L"\\atlas";
    if (!buildAtlases(d2d, wic, atlasDir)) {
        fprintf(stderr, "atlas generation failed\n");
        return 1;
    }
    for (int t = 0; t < AT_COUNT; ++t) {
        char path[MAX_PATH * 3];
        const std::wstring file = atlasDir + L"\\" + std::wstring(kAtlasName[t], kAtlasName[t] + strlen(kAtlasName[t])) + L"_0.png";
        WideCharToMultiByte(CP_UTF8, 0, file.c_str(), -1, path, sizeof(path), nullptr, nullptr);
        g_atlasTex[t] = createTexture(path);
    }
    int failed = 0;
    for (const Screen& s : screens) {
        overlayBeginFrame();
        scene();
        const size_t sceneItems = g_building.size();
        s.fn();
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        const bool ok = SUCCEEDED(rt->EndDraw()) && savePng(wic, target, std::wstring(argv[1]) + L"\\" + s.file);
        wprintf(L"%ls %ls (%zu UI primitives)\n", ok ? L"OK  " : L"FAIL", s.file, g_building.size() - sceneItems);
        failed += ok ? 0 : 1;
    }
    return failed ? 1 : 0;
}
