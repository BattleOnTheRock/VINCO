// The "Weapon" widget and VINCO's own crosshair (2026-12-21). Reported: with the game's HUD hidden (ME > View, Better
// Life) there was no crosshair any more, and no ammunition - the game draws both in the same layer as the rest of its HUD.
// Included by game_state.inc inside vhgs, after wanted_widget.inc. Only reads:
//   weapon      WEAPON::GET_CURRENT_PED_WEAPON; class, calibre and fire mode are the game's own words (menu/game/goods.h)
//   magazine    0xC498B5E24B6DE1D7 (GUID of the gun in hand), then 0x767F0AE99870FF7A (rounds in its magazine)
//   all rounds  0xDE0AE69BB7DC0EC5 (magazine and spare together, as the game keeps them); spare = all - magazine
//   aiming      PLAYER::IS_PLAYER_FREE_AIMING or CAM::IS_AIM_CAM_ACTIVE; the target PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT
#include "weapon_info.inc"
int g_weaponWidget = 0;     // 0 off, 1 while a gun is in hand, 2 always
int g_crosshair = 1;        // 0 off, 1 while the game's HUD is hidden, 2 always
int g_crosshairLook = 1;    // 0 dot, 1 cross, 2 cross and dot, 3 circle and dot
int g_crosshairSize = 1;    // 0 small, 1 medium, 2 large
bool g_gameHudUp = false;   // the hidden HUD is drawn right now (gamePhases): the game shows its own crosshair then

struct WeaponState {
    uint32_t key = 0;
    const GunInfo* info = nullptr;
    std::string name;
    int clip = -1, all = -1, size = 0;  // -1: not readable
    bool reloading = false;
    ULONGLONG at = 0;
} g_wp;
std::string weaponTitle(uint32_t key);  // platform_pages.inc: the name from the weapon list
int magazineSize(const Ped& p, uint32_t key) {  // of the gun in the hand, a longer magazine counts; 0: the game does not say
    static const bool can = nativeExists(0x15769D055C723003ull) != FALSE;
    const int s = can ? WEAPON::GET_MAX_AMMO_IN_CLIP(p, key) : 0;
    return s > 0 && s <= 1000 ? s : 0;
}
void weaponRead() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_wp.at < 100) return;
    g_wp.at = now;
    const Ped p = meNow();
    if (!p.valid()) return;
    alignas(16) uint64_t cell[2] = {};
    WEAPON::GET_CURRENT_PED_WEAPON(p, reinterpret_cast<Any>(cell), 0, FALSE);
    const uint32_t key = static_cast<uint32_t>(cell[0]);
    static unsigned listed = 0;  // the list of guns is there a second after the start, and made anew for another language
    const bool fresh = key != g_wp.key, anew = listed != vinco::goods::version();
    if (fresh || anew) {
        listed = vinco::goods::version();
        g_wp.key = key, g_wp.info = nullptr;
        for (const GunInfo& i : kGunInfo)
            if (i.key == key) g_wp.info = &i;
        g_wp.name = key ? weaponTitle(key) : std::string();
    }
    g_wp.clip = g_wp.all = -1, g_wp.reloading = false;
    if (!g_wp.info) return;  // no gun: nothing to count
    static const bool can = nativeExists(0xC498B5E24B6DE1D7ull) != FALSE && nativeExists(0x767F0AE99870FF7Aull) != FALSE && nativeExists(0xDE0AE69BB7DC0EC5ull) != FALSE;
    alignas(16) uint64_t guid[4] = {};
    if (can && vh::invoke<BOOL>(0xC498B5E24B6DE1D7ull, p, reinterpret_cast<Any>(guid)) != FALSE && (guid[0] || guid[1])) {
        alignas(16) uint64_t rounds[2] = {};
        if (vh::invoke<BOOL>(0x767F0AE99870FF7Aull, p, reinterpret_cast<Any>(rounds), reinterpret_cast<Any>(guid)) != FALSE) {
            const int c = static_cast<int>(static_cast<uint32_t>(rounds[0]));
            if (c >= 0 && c <= 1000) g_wp.clip = c;
        }
        const int all = vh::invoke<int>(0xDE0AE69BB7DC0EC5ull, p, reinterpret_cast<Any>(guid));
        if (all >= 0 && all <= 100000) g_wp.all = all;
    }
    if (fresh || anew || !g_wp.size) g_wp.size = magazineSize(p, key);
    g_wp.reloading = PED::IS_PED_RELOADING(p) != FALSE;
    static int logs = 0;
    if (fresh && logs < 25) {
        ++logs;
        char b[220];
        snprintf(b, sizeof(b), "VINCO: weapon widget: %s (0x%08X), %s, magazine %d of %d, all rounds %d, by type %d", g_wp.name.c_str(), key, g_wp.info->calibre,
                 g_wp.clip, g_wp.size, g_wp.all, WEAPON::GET_PED_AMMO_BY_TYPE(p, WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, key)));
        logLine(b);
    }
}
constexpr float kWpW = 0.132f, kWpH = 0.074f;
void weaponBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(7);
    w = kWpW * s, h = kWpH * s;
    standAt(7, w, h, x, y);
}
// A cartridge standing up, S screen heights tall: case and bullet.
void weaponRound(float x, float y, float s, uint32_t body, uint32_t tip) {
    const WidgetPolyFn poly = widgetPoly();
    if (!poly) return;
    const auto shape = [&](std::initializer_list<float> p, uint32_t c) {
        float pts[24];
        int n = 0;
        for (const float v : p) {
            if (n >= 24) break;
            pts[n] = n % 2 ? xfY(y) + xfL(s) * v : xfX(x) + xfL(s) * v * 9.f / 16.f;
            ++n;
        }
        poly(pts, n / 2, fade(styleColour(c), g_style.op));
    };
    shape({0.06f, 0.42f, 0.44f, 0.42f, 0.44f, 1.f, 0.06f, 1.f}, body);
    shape({0.08f, 0.37f, 0.10f, 0.20f, 0.17f, 0.08f, 0.25f, 0.f, 0.33f, 0.08f, 0.40f, 0.20f, 0.42f, 0.37f}, tip);
}
ULONGLONG weaponShot(const WeaponState& st, ULONGLONG swapAt, bool preview) {  // when the last round was fired
    static int lastClip = -1;
    static ULONGLONG shotAt = 0;
    if (!preview && st.clip != lastClip) { if (st.clip >= 0 && st.clip < lastClip && GetTickCount64() - swapAt > 200) shotAt = GetTickCount64(); lastClip = st.clip; }
    return shotAt;
}
void drawWeaponOnly(bool preview) {  // drawWeapon itself is in hud_widgets.inc: it draws the newer widgets as well
    if (!preview && (!g_weaponWidget || g_open || screen() || g_widgetsHidden || !playing())) return;
    if (!preview) weaponRead();
    WeaponState st = g_wp;
    if (preview) st.info = &kGunInfo[0], st.name = weaponTitle(kGunInfo[0].key), st.clip = 14, st.size = 20, st.all = 134, st.reloading = false;
    static WeaponState kept;  // what it showed last, for its way out
    const bool want = preview || (!gameHasIt() && (st.info || g_weaponWidget == 2));
    if (!appear(7, want)) return;
    if (!preview) { if (want) kept = st; else st = kept; }
    static uint32_t lastKey = 0;
    static ULONGLONG swapAt = 0;
    if (!preview && st.key != lastKey) lastKey = st.key, swapAt = GetTickCount64(), stir(7);
    if (!preview) stirOn(7, 7, static_cast<double>(st.clip) + (st.reloading ? 0.5 : 0.0), 0.4);
    const float slide = 0.0060f * after(swapAt, 320.f);  // another gun: its name comes in from the side
    float x, y, w, h;
    weaponBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(7), 7);
    w = kWpW, h = kWpH;
    const bool none = st.info && st.clip == 0 && !(g_wish.gun.neverEmpty && !preview);
    const bool few = st.info && st.size > 0 && st.clip > 0 && st.clip * 4 <= st.size && !(g_wish.gun.neverEmpty && !preview);
    if (modern()) {
        const bool endless = g_wish.gun.neverEmpty && !preview;
        md::Gun is;
        is.name = st.key || preview ? st.name : std::string("No weapon"), is.known = st.info != nullptr, is.slide = slide;
        if (st.info) {
            is.calibre = st.info->calibre, is.mode = st.info->mode, is.loads = st.reloading, is.endless = endless, is.clip = st.clip, is.size = st.size;
            is.part = st.size > 0 && st.clip >= 0 ? std::clamp(static_cast<float>(st.clip) / static_cast<float>(st.size), 0.f, 1.f) : 0.f;
            is.empty = none, is.low = !none && !endless && st.clip >= 0 && is.part <= 0.25f;
            is.mag = endless ? "\xE2\x88\x9E" : st.clip >= 0 ? std::to_string(st.clip) : st.all >= 0 ? std::to_string(st.all) : "-";
            if (!endless && st.clip >= 0 && st.all >= 0) is.spare = std::to_string(std::max(0, st.all - st.clip));
            const ULONGLONG shotAt = weaponShot(st, swapAt, preview);
            is.kick = std::max(0.f, 1.f - static_cast<float>(GetTickCount64() - shotAt) / 140.f), is.spent = after(shotAt, 300.f), is.slot = glideKey("magazine", 7);
            is.breath = is.low || is.empty ? breathing(900, 0.30f) : 1.f;
        }
        return md::weapon(x, y, w, h, is);
    }
    if (styled()) wCard(x, y, w, h, 0.012f, none ? 0xFF4B5AFF : few ? 0xFFA545FF : 0);
    else {  // the line on the left: amber when the magazine is low, red when it is empty
        wGlass(x, y, w, h, none ? 0xFF6B6BFF : few ? 0xFFC45AFF : 0);
    }
    const float in = 0.0070f, right = x + w - in;
    const uint32_t quiet = 0xAEB6C2FF;
    const std::string gun = st.key || preview ? st.name : std::string("No weapon");
    {
        const vhlang::AsItIs plain;
        wText(vhfont::cut(vhlang::tr(gun), 0.0135f * 9.f / 16.f, w - 2 * in).c_str(), x + in + slide, y + 0.0050f, 0.0135f, 0xF2F5F8FF, 0);
    }
    if (!st.info) return;
    wText(st.info->cls, x + in, y + 0.0205f, 0.0100f, quiet, 0);
    // The rounds: magazine large, the spare ones smaller behind it.
    const bool endless = g_wish.gun.neverEmpty && !preview;
    const float part = st.size > 0 && st.clip >= 0 ? std::clamp(static_cast<float>(st.clip) / static_cast<float>(st.size), 0.f, 1.f) : 0.f;
    const bool low = !endless && st.clip >= 0 && part <= 0.25f;
    const uint32_t tone = endless || !low ? 0x7CF0B4FF : st.clip == 0 ? 0xFF6B6BFF : 0xFFC45AFF;
    const std::string mag = endless ? "\xE2\x88\x9E" : st.clip >= 0 ? std::to_string(st.clip) : st.all >= 0 ? std::to_string(st.all) : "-";
    const std::string spare = endless || st.clip < 0 || st.all < 0 ? std::string() : "/ " + std::to_string(std::max(0, st.all - st.clip));
    weaponRound(x + in, y + 0.0365f, 0.0200f, 0xC9A24DFF, 0xD98C5FFF);
    const float back = spare.empty() ? 0.f : 0.0012f + 0.0046f * static_cast<float>(spare.size() - 1);  // as wide as it is (2026-12-22)
    const float room = vhwords::roomBeside(w - 2 * in - 0.0100f - back - (spare.empty() ? 0.f : 0.0035f), mag, 0.0285f);  // the rounds have the right of way
    wBeside(st.info->calibre, x + in + 0.0100f, y + 0.0345f, 0.0125f, 0xF2F5F8FF, 0, room);
    wBeside(st.reloading ? "Reloading" : st.info->mode, x + in + 0.0100f, y + 0.0480f, 0.0100f, st.reloading ? 0xFFC45AFF : quiet, 0, room);
    // Dynamic (2026-12-21): the number jumps a little with every shot and breathes while the magazine is low.
    const ULONGLONG shotAt = weaponShot(st, swapAt, preview);
    const float kick = std::max(0.f, 1.f - static_cast<float>(GetTickCount64() - shotAt) / 140.f);
    const float breath = low ? breathing(900, 0.30f) : 1.f;
    const float big = 0.0285f * (1.f + 0.10f * kick);
    wText(mag.c_str(), right - back - (spare.empty() ? 0.f : 0.0035f), y + 0.0290f - (big - 0.0285f), big, low ? fade(tone, breath) : 0xF2F5F8FF, 2);
    if (!spare.empty()) wText(spare.c_str(), right, y + 0.0410f, 0.0140f, quiet, 2);
    // The magazine as a bar
    // The magazine: one mark for every round up to 40 (larger ones as a bar); while reloading a light runs along it.
    const float by = y + h - 0.0095f, bw = w - 2 * in;
    const uint32_t track = g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : 0xFFFFFF26;  // wRect turns it dark in the light design
    const float fill = endless ? 1.f : part;
    if (st.reloading) {
        const float t = static_cast<float>(GetTickCount64() % 800) / 800.f;
        wRect(x + in, by, bw, 0.0040f, track);
        wRect(x + in + bw * 0.8f * t, by, bw * 0.2f, 0.0040f, 0xFFC45AFF);
    } else if (st.size > 0 && st.size <= 40 && st.clip >= 0 && !endless) {
        const float cell = bw / static_cast<float>(st.size), gap = std::min(cell * 0.28f, 0.0008f);
        const float spent = after(shotAt, 300.f);  // the round just fired glows and lifts off (2026-12-22)
        for (int i = 0; i < st.size; ++i) {
            const float mx = x + in + cell * static_cast<float>(i);
            if (pulse()) {  // slanted marks, pink to orange along the magazine
                const float sx0 = xfX(mx), sw = xfL(cell - gap), lean = xfL(0.0011f), y0 = xfY(by - 0.0012f), y1 = xfY(by + 0.0058f);
                const float p[8] = {sx0 + lean, y0, sx0 + lean + sw, y0, sx0 + sw, y1, sx0, y1};
                const uint32_t c = i >= st.clip ? 0xFFFFFF22 : low ? tone : blend(kPulsePink, kPulseOrange, static_cast<float>(i) / static_cast<float>(st.size));
                pPoly(p, 4, c, c, sx0, y0, sx0, y1);
            } else wRect(mx, by, cell - gap, 0.0048f, i < st.clip ? tone : track);
        }
        if (spent > 0.f && st.clip < st.size)
            wRect(x + in + cell * static_cast<float>(st.clip), by - 0.0060f * (1.f - spent), cell - gap, 0.0048f, fade(0xFFD08AFF, spent));
    } else {
        valueBar(glideKey("magazine", 7), x + in, by, bw, 0.0040f, fill, pulse() && !low ? kPulsePink : tone, track);
    }
}

// The crosshair: thin lines with a dark edge in the middle of the screen while you aim; red over someone who fights you.
void crosshairAt(float cx, float cy, uint32_t c, float opacity) {
    static const float kSizes[3] = {0.8f, 1.f, 1.4f};
    const float k = kSizes[std::clamp(g_crosshairSize, 0, 2)], px = 1.f / 1080.f, ax = 9.f / 16.f;
    const uint32_t line = fade(c, opacity), edge = fade(0x000000A0, opacity);
    const auto bar = [&](float dx, float dy, float w, float h) {  // centre offset and size in 1080ths of the height
        for (const bool shadow : {true, false}) {
            const float g = shadow ? 1.f : 0.f;
            vinco::draw::fill({cx + (dx - w / 2 - g) * px * ax, cy + (dy - h / 2 - g) * px, (w + 2 * g) * px * ax, (h + 2 * g) * px}, shadow ? edge : line);
        }
    };
    const int look = std::clamp(g_crosshairLook, 0, 3);
    if (look == 1 || look == 2) {
        const float gap = 6.f * k, len = 9.f * k;
        bar(-(gap + len / 2), 0.f, len, 2.f), bar(gap + len / 2, 0.f, len, 2.f);
        bar(0.f, -(gap + len / 2), 2.f, len), bar(0.f, gap + len / 2, 2.f, len);
    } else if (look == 3) {
        wArc(cx, cy, (13.f * k + 1.f) * px, (11.f * k - 1.f) * px, 90.f, 360.f, edge);
        wArc(cx, cy, 13.f * k * px, 11.f * k * px, 90.f, 360.f, line);
    }
    if (look != 1) bar(0.f, 0.f, 3.f * k, 3.f * k);
}
void drawCrosshair() {
    if (!g_crosshair || g_open || (g_crosshair == 1 && (!g_hideGameHud || g_gameHudUp)) || screen() || !playing()) return;
    const int player = PLAYER::GET_PLAYER_INDEX();
    if (!PLAYER::IS_PLAYER_FREE_AIMING(player) && !CAM::IS_AIM_CAM_ACTIVE()) return;
    static ULONGLONG at = 0;
    static bool enemy = false, logged = false;
    if (!logged) logged = true, logLine("VINCO: crosshair: drawn while aiming");
    const ULONGLONG now = GetTickCount64();
    if (now - at >= 100) {
        at = now, enemy = false;
        if (const Entity target = aimedAt(); target.valid() && ENTITY::IS_ENTITY_A_PED(target) && !ENTITY::IS_ENTITY_DEAD(target))
            enemy = PED::IS_PED_IN_COMBAT(target, me()) != FALSE;
    }
    crosshairAt(0.5f, 0.5f, enemy ? 0xFF4A4AFF : 0xF5F7FAFF, 0.92f);
}
