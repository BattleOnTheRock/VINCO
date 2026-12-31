// The "Status" widget (2026-12-21): the character's state in one place - health, stamina, focus, then the bars Lua
// mods set with vh.meter (hunger, thirst and rest from Needs), and a line of small marks for what is good or bad right
// now. It is meant to stand in for the game's own HUD once that is hidden (ME > View > Hide the game's HUD).
// Same card, designs, size, opacity and Arrange handling as the other widgets (widget 5). Three layouts: rows with
// names and numbers, compact (symbol and bar, two columns), rings. Included by game_state.inc inside vhgs, after
// mod_meters.inc. Read twice a second: health (GET_ENTITY_HEALTH / GET_ENTITY_MAX_HEALTH), stamina (_GET_PED_STAMINA /
// _GET_PED_MAX_STAMINA), focus (VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT, the slot of ME > Player's focus row), and since 2026-12-26
// armour while you wear a vest (VI_GET_PED_VITAL and VI_GET_PED_VITAL_MAX with 1, as features/armour.cpp reads it: the game gives it a
// maximum only with a vest on; not seen in the game yet in this widget). A value the game does not give (no native, not a number) leaves
// its bar out. Nothing is written.
bool g_status = false;   // the widget's switch (off by default)
int g_statusLayout = 0;  // 0 rows, 1 compact, 2 rings, 3 icon row (no card: small rings in a row, as roleplay servers show needs), 4 slim bars (no card: symbol and bar)
bool g_statusHideFull = false;  // values that are full are left out (all layouts)
constexpr float kStIcon = 0.034f;
constexpr float kStW = 0.128f, kStRow = 0.0255f, kStPad = 0.0060f, kStMarks = 0.0195f, kStRing = 0.046f;
struct StBar { const char* label; float value; int icon; uint32_t tone; };
struct StState {
    bool ok = false, stamina = false, focus = false;
    float health = 1.f, staminaV = 1.f, focusV = 1.f;
    int wanted = 0;
    bool armour = false;  // a vest is worn: the game's own HUD shows its bar then, and this widget stands in for that HUD
    float armourV = 0.f;
    ULONGLONG at = 0;
} g_st;

void statusRead() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_st.at < 500) return;
    g_st.at = now;
    const Ped p = meNow();
    g_st.ok = p.valid() && ENTITY::DOES_ENTITY_EXIST(p);
    if (!g_st.ok) return;
    static const bool hasStamina = nativeExists(0x76C5574A88A5E358ull) != FALSE && nativeExists(0x49EC11AA34BD501Dull) != FALSE;
    static const bool hasFocus = nativeExists(0xCB46515410D66217ull) != FALSE;
    const float hp = static_cast<float>(ENTITY::GET_ENTITY_HEALTH(p)), max = static_cast<float>(ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE));
    g_st.health = max > 1.f ? std::clamp(hp / max, 0.f, 1.f) : 1.f;
    g_st.stamina = false;
    if (hasStamina) {
        const float s = vh::invoke<float>(0x76C5574A88A5E358ull, p), m = vh::invoke<float>(0x49EC11AA34BD501Dull, p);
        if (std::isfinite(s) && std::isfinite(m) && m > 0.01f) { g_st.staminaV = std::clamp(s / m, 0.f, 1.f); g_st.stamina = true; }
    }
    g_st.focus = false;
    if (hasFocus) {
        float f = vh::invoke<float>(0xCB46515410D66217ull, p, std::clamp(g_focusSlot, 0, 3));
        if (std::isfinite(f) && f >= 0.f) { if (f > 1.5f) f /= 100.f; g_st.focusV = std::clamp(f, 0.f, 1.f); g_st.focus = true; }
    }
    g_st.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(p);
    static const bool hasVital = nativeExists(0x8A0D044446E8FB87ull) != FALSE && nativeExists(0x9B2B5774602469A3ull) != FALSE;
    g_st.armour = false;
    if (hasVital) {
        const float most = vh::invoke<float>(0x9B2B5774602469A3ull, p, 1);  // 0 without a vest
        const float a = most > 0.5f ? vh::invoke<float>(0x8A0D044446E8FB87ull, p, 1) : 0.f;
        if (std::isfinite(most) && std::isfinite(a) && most > 0.5f && most < 100000.f) g_st.armourV = std::clamp(a / most, 0.f, 1.f), g_st.armour = true;
    }
    static bool logged = false;
    if (!logged) {
        logged = true;
        char b[200];
        snprintf(b, sizeof(b), "VINCO: status widget: health %.0f of %.0f, stamina %s %.2f, focus %s %.2f (slot %d)", hp, max,
                 g_st.stamina ? "ok" : "none", g_st.staminaV, g_st.focus ? "ok" : "none", g_st.focusV, std::clamp(g_focusSlot, 0, 3));
        logLine(b);
    }
}
uint32_t statusTone(float v, uint32_t normal) { return v < 0.10f ? 0xFF6B6BFF : v < 0.25f ? 0xFFC45AFF : normal; }
// The bars to show now; the preview (Arrange) shows a full sample.
int statusBars(bool preview, StBar* out, int cap) {
    static const StBar kSample[6] = {{"Health", 0.86f, ST_HEART, 0x7CF0B4FF}, {"Stamina", 0.55f, ST_BOLT, 0x6FB7FFFF}, {"Focus", 0.30f, ST_EYE, 0xC9A0FFFF},
                                     {"Hunger", 0.72f, vhmeter::Food, 0xFFC45AFF}, {"Thirst", 0.18f, vhmeter::Drink, 0x6FD8F0FF}, {"Rest", 0.60f, vhmeter::Sleep, 0xB8BEE8FF}};
    int n = 0;
    if (preview && !g_st.ok) {
        for (const StBar& b : kSample) if (n < cap) out[n++] = b;
        return n;
    }
    const bool ours = preview || !gameHasIt();  // else the game shows them itself
    if (ours && n < cap) out[n++] = {"Health", g_st.health, ST_HEART, 0x7CF0B4FF};
    if (ours && g_st.stamina && n < cap) out[n++] = {"Stamina", g_st.staminaV, ST_BOLT, 0x6FB7FFFF};
    if (ours && g_st.focus && n < cap) out[n++] = {"Focus", g_st.focusV, ST_EYE, 0xC9A0FFFF};
    if (ours && g_st.armour && n < cap) out[n++] = {"Armour", g_st.armourV, ST_SHIELD, 0x9FC2E8FF};
    static const uint32_t kNeedTone[4] = {0xDDE4ECFF, 0xFFC45AFF, 0x6FD8F0FF, 0xB8BEE8FF};
    for (const vhmeter::ModMeter& m : vhmeter::all())
        if (n < cap) out[n++] = {m.label, m.value, m.icon, kNeedTone[std::clamp(m.icon, 0, 3)]};
    if (preview && vhmeter::all().empty())
        for (int i = 3; i < 6; ++i) if (n < cap) out[n++] = kSample[i];
    if (g_statusHideFull && !preview) {  // full values say nothing: leave them out
        int kept = 0;
        for (int i = 0; i < n; ++i) if (out[i].value < 0.98f) out[kept++] = out[i];
        n = kept;
    }
    return n;
}
// The marks under the bars (2026-12-21, reported: the small symbols could hardly be told apart): each is a chip with
// its symbol and a word, red for what costs you, green for what helps. As many lines as they need, at most two.
struct StMark { const char* word; int icon; bool good; };
void statusIcon(int icon, float x, float y, float s, uint32_t c);
float g_stMarksH = kStMarks;
int statusMarkList(const StBar* bars, int n, StMark* out, int cap) {
    int c = 0;
    const auto add = [&](const char* word, int icon, bool good) { if (c < cap) out[c++] = {word, icon, good}; };
    bool allGood = n > 0 && g_st.health >= 0.80f;  // also while the game shows your health and we do not
    for (int i = 0; i < n; ++i) {
        const StBar& b = bars[i];
        if (b.icon == ST_SHIELD) continue;  // a worn vest says nothing about your body: no mark, and it does not stand against "In top form"
        allGood = allGood && b.value >= 0.80f;
        if (b.value >= 0.25f) continue;
        const bool empty = b.value < 0.10f;
        switch (b.icon) {
        case ST_HEART: add(empty ? "Badly hurt" : "Hurt", ST_HEART, false); break;
        case ST_BOLT: add("Out of breath", ST_BOLT, false); break;
        case ST_EYE: add("No focus", ST_EYE, false); break;
        case vhmeter::Food: add(empty ? "Starving" : "Hungry", vhmeter::Food, false); break;
        case vhmeter::Drink: add(empty ? "Parched" : "Thirsty", vhmeter::Drink, false); break;
        case vhmeter::Sleep: add(empty ? "Exhausted" : "Tired", vhmeter::Sleep, false); break;
        default: add(b.label, ST_DOWN, false); break;
        }
    }
    if (g_st.wanted > 0 && g_st.ok && homes().starsInStatus && !gameHasIt()) add("Wanted", ST_STAR, false);
    if (allGood) add("In top form", ST_HEART, true);
    else
        for (int i = 0; i < n; ++i) {
            if (bars[i].value < 0.80f) continue;
            if (bars[i].icon == vhmeter::Food) add("Well fed", vhmeter::Food, true);
            else if (bars[i].icon == vhmeter::Drink) add("Hydrated", vhmeter::Drink, true);
            else if (bars[i].icon == vhmeter::Sleep) add("Rested", vhmeter::Sleep, true);
        }
    return c;
}
constexpr float kChipH = 0.0165f, kChipText = 0.0105f, kChipGap = 0.0030f;
float chipWidth(const StMark& m) {  // Modern's words are a little larger; asked for before the look is set, too
    if (designOf(5) == D_MODERN) return md::chipWide(vhlang::tr(std::string(m.word)));
    return 0.0050f + 0.0115f * 9.f / 16.f + 0.0030f + vhlaunchui::textWidth(vhlang::tr(m.word), kChipText) + 0.0055f;  // as wide as the word in the player's language
}
// Lays the chips out in lines of width W; draws them when DRAW. Returns the lines used.
int statusChips(const StMark* marks, int count, float x, float y, float w, bool draw) {
    float at = 0.f;
    int line = 0;
    for (int i = 0; i < count; ++i) {
        const float cw = chipWidth(marks[i]);
        if (at > 0.f && at + cw > w) { at = 0.f; ++line; }
        if (line >= 2) break;
        if (draw && modern()) md::chip(x + at, y + static_cast<float>(line) * (kChipH + kChipGap), cw, marks[i].word, marks[i].icon, marks[i].good);
        else if (draw) {
            const float cx = x + at, cy = y + static_cast<float>(line) * (kChipH + kChipGap);
            const bool good = marks[i].good;
            wRound(cx, cy, cw, kChipH, kChipH / 2, good ? 0x14503CD0 : 0x6E1C1CD8);
            const int look = g_style.design;  // its own colours on its own ground, also in the light design
            if (look == D_GAME_LIGHT) g_style.design = D_GAME_DARK;
            statusIcon(marks[i].icon, cx + 0.0050f, cy + (kChipH - 0.0115f) / 2, 0.0115f, good ? 0x8CF5C4FF : 0xFFB0B0FF);
            g_style.design = look;
            wTextRaw(marks[i].word, cx + 0.0050f + 0.0115f * 9.f / 16.f + 0.0030f, cy + (kChipH - kChipText) / 2 - 0.0012f, kChipText, 0xFFFFFFFF, 0);
        }
        at += cw + kChipGap * 9.f / 16.f;
    }
    return count ? std::min(line + 1, 2) : 0;
}
float statusInnerWidth(int bars) {
    if (g_statusLayout == 2) return kStRing * 9.f / 16.f * static_cast<float>(std::max(bars, 1));
    return kStW - 2 * 0.0065f;
}
void statusPrepare(const StBar* bars, int n) {  // before statusSize: how high the chips are right now
    StMark marks[8];
    const int lines = statusChips(marks, statusMarkList(bars, n, marks, 8), 0.f, 0.f, statusInnerWidth(n), false);
    g_stMarksH = lines ? 0.0050f + static_cast<float>(lines) * (kChipH + kChipGap) : 0.0020f;
}
void statusSize(int bars, float& w, float& h) {
    if (g_statusLayout == 3) { w = kStIcon * 9.f / 16.f * static_cast<float>(std::max(bars, 1)); h = kStIcon; return; }
    if (g_statusLayout == 4) { w = 0.082f; h = 0.0172f * static_cast<float>(std::max(bars, 1)); return; }
    if (g_statusLayout == 1) { w = kStW; h = kStPad * 2 + 0.019f * static_cast<float>((bars + 1) / 2) + g_stMarksH; return; }
    if (g_statusLayout == 2) { w = kStPad * 2 * 9.f / 16.f + kStRing * 9.f / 16.f * static_cast<float>(std::max(bars, 1)); h = kStPad * 2 + kStRing + g_stMarksH; return; }
    w = kStW; h = kStPad * 2 + kStRow * static_cast<float>(std::max(bars, 1)) + g_stMarksH - 0.004f;
}
void statusBox(bool preview, float& x, float& y, float& w, float& h) {
    StBar bars[10];  // health, stamina, focus, armour and six of the mods
    const float s = widgetScale(5);
    const int count = statusBars(preview, bars, 10);
    statusPrepare(bars, count);
    statusSize(count, w, h);
    w *= s, h *= s;
    standAt(5, w, h, x, y);
}
// Symbols as polygons in a square of S screen heights at X, Y (points 0..1). The needs' symbols are mod_meters.inc's.
void statusIcon(int icon, float x, float y, float s, uint32_t c) {
    if (g_style.design == D_CLEAR && (c >> 8) != 0) {  // no card behind it: a dark edge, as the words have (2026-12-26: pale on a bright street)
        const float o = 0.0011f;
        for (const float d : {-o, o}) statusIcon(icon, x + d * 9.f / 16.f, y + d, s, 0x000000B0), statusIcon(icon, x + d * 9.f / 16.f, y - d, s, 0x000000B0);
    }
    if (icon >= vhmeter::Food && icon <= vhmeter::Sleep) return modMeterIcon(icon, x, y, s, c);
    const WidgetPolyFn poly = widgetPoly();
    if (!poly || icon == vhmeter::None) return;
    const auto shape = [&](std::initializer_list<float> p) {
        float pts[40];
        int n = 0;
        for (const float v : p) {
            if (n >= 40) break;
            pts[n] = n % 2 ? xfY(y) + xfL(s) * v : xfX(x) + xfL(s) * v * 9.f / 16.f;
            ++n;
        }
        poly(pts, n / 2, fade(styleColour(c), g_style.op));
    };
    switch (icon) {
    case ST_HEART:
        shape({0.50f, 0.92f, 0.12f, 0.52f, 0.06f, 0.36f, 0.12f, 0.20f, 0.26f, 0.12f, 0.40f, 0.16f, 0.50f, 0.28f, 0.60f, 0.16f, 0.74f, 0.12f,
               0.88f, 0.20f, 0.94f, 0.36f, 0.88f, 0.52f});
        break;
    case ST_BOLT:
        shape({0.60f, 0.04f, 0.20f, 0.56f, 0.46f, 0.56f, 0.36f, 0.96f, 0.82f, 0.40f, 0.54f, 0.40f});
        break;
    case ST_EYE:  // an eye: the outline and the pupil's two halves left open by the colour of the pupil
        shape({0.04f, 0.50f, 0.22f, 0.30f, 0.50f, 0.20f, 0.78f, 0.30f, 0.96f, 0.50f, 0.78f, 0.70f, 0.50f, 0.80f, 0.22f, 0.70f});
        // 2026-12-22: a pupil, without it the eye looked like a mouth
        wArc(x + s * 9.f / 32.f, y + s * 0.5f, s * 0.205f, 0.f, 90.f, 360.f, g_style.design == D_GAME_LIGHT ? 0xEEEEF3FF : 0x10141CFF);
        wArc(x + s * 9.f / 32.f + s * 0.035f, y + s * 0.44f, s * 0.070f, 0.f, 90.f, 360.f, styleColour(c));
        break;
    case ST_STAR:
        shape({0.50f, 0.04f, 0.62f, 0.36f, 0.96f, 0.38f, 0.69f, 0.60f, 0.79f, 0.94f, 0.50f, 0.74f, 0.21f, 0.94f, 0.31f, 0.60f, 0.04f, 0.38f, 0.38f, 0.36f});
        break;
    case ST_FACE:  // a head and shoulders
        wArc(x + s * 9.f / 32.f, y + s * 0.30f, s * 0.22f, 0.f, 90.f, 360.f, styleColour(c));
        shape({0.10f, 0.94f, 0.14f, 0.72f, 0.30f, 0.60f, 0.70f, 0.60f, 0.86f, 0.72f, 0.90f, 0.94f});
        break;
    case ST_SHIRT:
        shape({0.28f, 0.10f, 0.72f, 0.10f, 0.74f, 0.92f, 0.26f, 0.92f});
        shape({0.30f, 0.10f, 0.30f, 0.44f, 0.12f, 0.52f, 0.02f, 0.32f});
        shape({0.70f, 0.10f, 0.98f, 0.32f, 0.88f, 0.52f, 0.70f, 0.44f});
        break;
    case ST_CAR:
        shape({0.26f, 0.24f, 0.74f, 0.24f, 0.86f, 0.52f, 0.14f, 0.52f});
        shape({0.06f, 0.50f, 0.94f, 0.50f, 0.94f, 0.76f, 0.06f, 0.76f});
        shape({0.12f, 0.74f, 0.30f, 0.74f, 0.30f, 0.90f, 0.12f, 0.90f});
        shape({0.70f, 0.74f, 0.88f, 0.74f, 0.88f, 0.90f, 0.70f, 0.90f});
        break;
    case ST_CAMERA:
        shape({0.04f, 0.28f, 0.64f, 0.28f, 0.64f, 0.76f, 0.04f, 0.76f});
        shape({0.68f, 0.46f, 0.96f, 0.28f, 0.96f, 0.76f, 0.68f, 0.58f});
        break;
    case ST_SHIELD:
        shape({0.50f, 0.04f, 0.90f, 0.18f, 0.88f, 0.56f, 0.72f, 0.80f, 0.50f, 0.96f, 0.28f, 0.80f, 0.12f, 0.56f, 0.10f, 0.18f});
        break;
    case ST_UP:
        shape({0.50f, 0.14f, 0.92f, 0.82f, 0.08f, 0.82f});
        break;
    case ST_DOWN:
        shape({0.08f, 0.18f, 0.92f, 0.18f, 0.50f, 0.86f});
        break;
    default: break;
    }
}
// The story values as a part of this widget (2026-12-22): a slim card folded out to the side that was chosen. Whether it is
// seen follows "Story meters widget" (always, or six seconds when a value moved). False: nothing is folded out.
constexpr float kStoryW = 0.112f, kStoryRow = 0.0235f;
bool storyBox(bool preview, float& x, float& y, float& w, float& h) {
    if (g_statusStory == STORY_HIDDEN || g_statusStory == STORY_OWN) return false;
    if (!preview && (!g_meters || !g_mt.ok || (g_meters == 1 && GetTickCount64() - g_mt.changedAt > 6000))) return false;
    float sx, sy, sw, sh;
    statusBox(preview, sx, sy, sw, sh);
    const float k = widgetScale(5);
    const bool level = g_statusStory == STORY_RIGHT || g_statusStory == STORY_LEFT;
    w = kStoryW * k, h = (kStPad * 2 + kStoryRow * 3 - 0.004f) * k;
    if (!level) w = std::max(w, std::min(sw, 0.150f * k));
    if (level) {
        x = g_statusStory == STORY_RIGHT ? sx + sw + kGapX : sx - w - kGapX;
        if (x + w > 1.f) x = sx - w - kGapX;       // no room there: the other side
        if (x < 0.f) x = sx + sw + kGapX;
        y = std::clamp(sy, 0.f, 1.f - h);
    } else {
        y = g_statusStory == STORY_BELOW ? sy + sh + kGapY : sy - h - kGapY;
        if (y + h > 1.f) y = sy - h - kGapY;
        if (y < 0.f) y = sy + sh + kGapY;
        x = std::clamp(sx, 0.f, 1.f - w);
    }
    return true;
}
void drawStory(bool preview) {
    float x, y, w, h;
    if (!storyBox(preview, x, y, w, h)) return;
    const float k = widgetScale(5);
    WidgetScale scaled(x, y, k, 5);
    w /= k, h /= k;
    const Meters m = preview && !g_mt.ok ? Meters{true, 72.f, {-18.f, 4.f}, {true, true}, 0, {0, 1, 0}} : g_mt;
    const bool bare = g_statusLayout >= 3;  // the layouts without a card stay without one
    if (!bare) { if (styled()) wCard(x, y, w, h, 0.012f); else wGlass(x, y, w, h, 0); }
    const float in = 0.0065f;
    static const char* const kNames[3] = {"Together", "Jason", "Lucia"};
    static const uint32_t kTones[3] = {0xFF9EC4FF, 0x6FB7FFFF, 0xC9A0FFFF};
    for (int i = 0; i < 3; ++i) {
        const bool have = i == 0 ? m.rel >= 0.f : m.crimOk[i - 1];
        const float v = i == 0 ? m.rel : m.crim[i - 1], ry = y + kStPad + kStoryRow * static_cast<float>(i);
        const float frac = !have ? 0.f : std::clamp(i == 0 ? v / 100.f : (v + 100.f) / 110.f, 0.f, 1.f);
        const uint32_t moved = m.flash[i] > 0 ? 0x7CF0B4FF : m.flash[i] < 0 ? 0xFF7A7AFF : 0;
        if (!modern()) wText(kNames[i], x + in, ry - 0.0005f, 0.0120f, moved ? moved : 0xF2F5F8FF, 0);
        char val[40];
        if (!have) snprintf(val, sizeof(val), "-");
        else if (i == 0) snprintf(val, sizeof(val), "%d", static_cast<int>(std::lround(v)));
        else snprintf(val, sizeof(val), "%s", crimBand(v));
        if (modern()) {
            md::lineOf(x + 0.0075f, ry - 0.0010f, w - 0.0150f, {kNames[i], val, frac, i && have ? v : NAN, m.flash[i], glideKey(kNames[i], 13)}, 0.0122f, 0.0160f);
            continue;
        }
        wText(val, x + w - in, ry, 0.0110f, moved ? moved : 0xAEB6C2FF, 2);
        const float barW = w - 2 * in;
        valueBar(glideKey(kNames[i], 13), x + in, ry + 0.0150f, barW, 0.0040f, frac, kTones[i], g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : bare ? 0x00000080 : 0xFFFFFF26);
    }
}
void drawStatus(bool preview) {
    if (preview) drawStory(true);
    if (!preview && (!g_status || g_open || screen() || g_widgetsHidden || !playing())) return;
    if (!preview) drawStory(false);
    if (!preview || !g_st.ok) statusRead();
    StBar bars[10];  // health, stamina, focus, armour and six of the mods
    const int n = statusBars(preview, bars, 10);
    if (!n) return;
    if (!appear(5, true)) return;
    double total = 0.0;
    for (int i = 0; i < n; ++i) { total += bars[i].value; if (bars[i].value < 0.25f) stir(5); }  // a low value never steps back
    stirOn(5, 5, total, 0.02);
    const auto slot = [&](int i) { return glideKey(bars[i].label, 5); };
    float x, y, w, h;
    statusBox(preview, x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(5), 5);
    statusPrepare(bars, n);
    statusSize(n, w, h);
    if (g_statusLayout == 3) {  // icon row: a dark disc, the ring round it as full as the value, the symbol inside
        const float breath = breathing(2400, 0.35f);
        for (int i = 0; i < n; ++i) {
            const StBar& b = bars[i];
            const float cx = x + kStIcon * 9.f / 16.f * (static_cast<float>(i) + 0.5f), cy = y + kStIcon / 2, r = kStIcon * 0.44f;
            const uint32_t tone = statusTone(b.value, b.tone);
            if (pulse()) pRound(cx - r * 9.f / 16.f, cy - r, r * 9.f / 8.f, r * 2, r, 0x241E3ED0, 0x080B14E8, false);
            else if (g_style.design != D_CLEAR) wArc(cx, cy, r * 0.80f, 0.f, 90.f, 360.f, g_style.design == D_GAME_LIGHT ? 0xEEEEF3B8 : modern() ? md::groundNow() : 0x080B1190);
            valueRing(slot(i), cx, cy, r, r * 0.80f, b.value, fade(tone, b.value < 0.10f ? breath : 1.f), g_style.design == D_GAME_LIGHT ? 0x2B283850 : 0xFFFFFF22);
            const float is = kStIcon * 0.40f * (1.f + 0.35f * lossOf(slot(i)));
            statusIcon(b.icon, cx - is * 9.f / 16.f / 2, cy - is / 2, is, b.value < 0.25f ? tone : 0xE8EDF3FF);
        }
        return;
    }
    if (g_statusLayout == 4) {  // slim bars: no card, a symbol and a short bar with a dark edge for every value
        const float breath = breathing(2400, 0.35f);
        for (int i = 0; i < n; ++i) {
            const StBar& b = bars[i];
            const float ry = y + 0.0172f * static_cast<float>(i), bx = x + 0.0125f, bw = w - 0.0125f;
            const uint32_t tone = statusTone(b.value, b.tone);
            statusIcon(b.icon, x, ry + 0.0010f, 0.0145f, fade(b.value < 0.25f ? tone : 0xE8EDF3FF, b.value < 0.10f ? breath : 1.f));
            if (pulse() || modern()) wRound(bx - 0.0006f, ry + 0.0048f, bw + 0.0012f, 0.0074f, 0.0037f, 0x00000080);
            else wRect(bx - 0.0006f, ry + 0.0048f, bw + 0.0012f, 0.0074f, 0x00000080);
            valueBar(slot(i), bx, ry + 0.0060f, bw, 0.0050f, b.value, tone, 0xFFFFFF22);
        }
        return;
    }
    float least = 1.f;
    for (int i = 0; i < n; ++i) least = std::min(least, bars[i].value);
    if (modern()) md::card(x, y, w, h, md::leastTone(least));
    else if (styled()) wCard(x, y, w, h, 0.012f, least < 0.10f ? 0xFF4B5AFF : least < 0.25f ? 0xFFA545FF : 0);
    else {  // the line on the left: red while something is very low, amber while low, else none
        wGlass(x, y, w, h, least < 0.10f ? 0xFF6B6BFF : least < 0.25f ? 0xFFC45AFF : 0);
    }
    const uint32_t track = g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : 0xFFFFFF26;
    const float in = 0.0065f;
    const float breathNow = breathing(2400, 0.35f);
    const float marksY = y + h - g_stMarksH + 0.0015f;
    if (g_statusLayout == 2) {  // rings: a ring per value, its symbol inside
        for (int i = 0; i < n; ++i) {
            const StBar& b = bars[i];
            const float cx = x + (kStPad + kStRing * (static_cast<float>(i) + 0.5f)) * 9.f / 16.f, cy = y + kStPad + kStRing / 2;
            const uint32_t tone = statusTone(b.value, b.tone);
            valueRing(slot(i), cx, cy, kStRing * 0.44f, kStRing * (pulse() ? 0.36f : 0.34f), b.value, tone, track);
            const float is = kStRing * 0.40f * (1.f + 0.30f * lossOf(slot(i)));
            statusIcon(b.icon, cx - is * 9.f / 16.f / 2, cy - is / 2, is, fade(b.value < 0.25f ? tone : 0xDDE4ECFF, b.value < 0.10f ? breathNow : 1.f));
        }
    } else if (g_statusLayout == 1) {  // compact: symbol and bar, two columns
        const float colW = (w - in * 3) / 2;
        for (int i = 0; i < n; ++i) {
            const StBar& b = bars[i];
            const float bx = x + in + (colW + in) * static_cast<float>(i % 2), by = y + kStPad + 0.019f * static_cast<float>(i / 2);
            const uint32_t tone = statusTone(b.value, b.tone);
            statusIcon(b.icon, bx, by, 0.0150f, fade(b.value < 0.25f ? tone : 0xDDE4ECFF, b.value < 0.10f ? breathNow : 1.f));
            const float tx = bx + 0.0112f, tw = colW - 0.0112f;
            valueBar(slot(i), tx, by + 0.0055f, tw, 0.0050f, b.value, tone, track);
        }
    } else {  // rows: symbol, name, number, bar
        for (int i = 0; i < n; ++i) {
            const StBar& b = bars[i];
            const float ry = y + kStPad + kStRow * static_cast<float>(i);
            if (modern()) {
                md::row(x, ry, w, {b.label, b.value, b.icon, b.tone, slot(i)});
                continue;
            }
            const bool low = b.value < 0.25f;
            const uint32_t tone = statusTone(b.value, b.tone);
            const float tx = in + 0.0125f;
            const float is = 0.0165f * (1.f + 0.30f * lossOf(slot(i)));
            statusIcon(b.icon, x + in - (is - 0.0165f) * 9.f / 32.f, ry + 0.0025f - (is - 0.0165f) / 2, is, fade(low ? tone : pulse() ? b.tone : 0xDDE4ECFF, b.value < 0.10f ? breathNow : 1.f));
            char v[8];
            snprintf(v, sizeof(v), "%d", static_cast<int>(std::lround(b.value * 100.f)));
            wBeside(b.label, x + tx, ry - 0.0005f, 0.0125f, 0xF2F5F8FF, 0, vhwords::roomBeside(w - tx - in, v, 0.0125f));
            wText(v, x + w - in, ry - 0.0005f, 0.0125f, low ? tone : 0xAEB6C2FF, 2);
            valueBar(slot(i), x + tx, ry + 0.0172f, w - tx - in, 0.0045f, b.value, tone, track);  // clear of the letters (2026-12-22)
        }
    }
    StMark marks[8];
    statusChips(marks, statusMarkList(bars, n, marks, 8), x + (g_statusLayout == 2 ? kStPad * 9.f / 16.f : modern() ? 0.0075f : in), marksY, statusInnerWidth(n), true);
}
