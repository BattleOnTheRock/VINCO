// The "Wanted" widget (2026-12-21): the police stars, how far it is to the next one, and what the police know right now.
// It stands in for the game's own stars once its HUD is hidden (ME > View > Hide the game's HUD, Better Life). Same card,
// designs, size, opacity and Arrange handling as the other widgets (widget 6). Included by game_state.inc inside vhgs,
// after status_widget.inc. Read four times a second, nothing is written:
//   stars        PLAYER::GET_PLAYER_WANTED_LEVEL, the most possible PLAYER::GET_MAX_WANTED_LEVEL
//   next star    LAW::GET_WANTED_SCORE between two PLAYER::GET_WANTED_LEVEL_THRESHOLD values (1, 400, 1000, 5000, 9500, 17011)
//   noticed      0xCCDE4ED762A365A5(ped): a police officer is after the ped right now (read from the program; in testing)
//   witnesses    LAW::ARE_WITNESSES_ACTIVE
//   in view      0x336FF3B161B9577A(ped, 0, false), only while wanted: 1 an officer has you in view, 0 none has. Measured in the game on
//                2026-12-24 at nine places (5 to 60 m, turned away, a wall between): right at all nine, half a second behind.
// Police sight (2026-12-22, a row of its own, in testing): the same card also while no star is up, as soon as an officer is
// near: does one see you. Without a star it is reckoned by the menu: a clear line (HAS_ENTITY_CLEAR_LOS_TO_ENTITY) and you in
// front of them. With a star the game's own answer counts ("in view" above). What the game itself holds is written to the log
// beside it ("police-sight:"), with the ten seconds before each first star: that shows which of its values moves first, for the
// time without a star.
// What they know (2026-12-26, in testing): under the stars a row of four symbols, face, clothes, car, camera, as soon as a mod says something
// about it (vh.shown("known_face", ...), widget_spots.inc). It stands there without a star, without a pursuit, and also while the game itself
// shows the stars: then only the row. Faint: they do not know it. Amber: they know it. Red with a line under it: and it fits you right now.
int g_wantedWidget = 0;  // 0 off, 1 while wanted, 2 always
constexpr float kWaW = 0.118f, kWaH = 0.058f, kWaPad = 0.0065f, kWaRow = 0.0215f, kWaOnly = 0.0275f;
bool g_waStars = true, g_waRow = false;  // what the card holds now: the stars, the row of symbols
struct WantedState {
    int stars = 0, most = 5, score = 0;
    float next = 0.f;  // 0..1 on the way to the next star
    bool noticed = false, witnesses = false;
    int inView = -1;    // the game's own answer: 1 an officer sees you, 0 none does, -1 it has none (no star)
    ULONGLONG at = 0, until = 0;  // until: the card stays a moment after the last star is gone
} g_wa;
int g_policeSight = 0;  // the row
constexpr float kSightFar = 55.f;
struct PoliceSight {
    int near_ = 0, seeing = 0;  // officers within reach, and those with you in view
    float metres = 0.f;         // to the nearest one
    float held = 0.f;           // 0..1: how long in view, full after four seconds
    ULONGLONG at = 0, seenAt = 0;
} g_ps;
extern std::vector<Entity> g_sightOf;  // minimap_widget.inc: those who have you in view
bool officerSees() { return g_wa.stars > 0 && g_wa.inView >= 0 ? g_wa.inView == 1 : g_ps.seeing > 0; }
void nearbyPeopleShared(float radius, int max, std::vector<Entity>* out);  // platform_pages.inc: one scan for the mods and this
void sightLog(const Ped& p, const Ped& officer) {
    struct Sample { ULONGLONG at; int stars, score, incident, evasion, pursuers, threat, after, witness, near_, seeing; unsigned cached; float last, metres; };
    static std::deque<Sample> before;
    static Sample was{};
    static int lines = 0;
    static const bool ok = nativeExists(0xB7E09B7422A029FEull) && nativeExists(0xC6083B9EAAA46238ull) && nativeExists(0x336FF3B161B9577Aull) && nativeExists(0x6CD3654A4EA32D06ull) &&
                           nativeExists(0xD12B57E626BBC4B2ull) && nativeExists(0xCCDE4ED762A365A5ull) && nativeExists(0xE206F7AA8E825DD7ull) && nativeExists(0x7D27C5CF626B8C34ull);
    if (!ok || lines > 400) return;
    Sample s{};
    s.at = GetTickCount64(), s.stars = PLAYER::GET_PLAYER_WANTED_LEVEL(p), s.score = LAW::GET_WANTED_SCORE(p);
    s.incident = vh::invoke<int>(0xC6083B9EAAA46238ull, p, 0, FALSE);
    s.evasion = s.incident >= 0 ? vh::invoke<int>(0x336FF3B161B9577Aull, p, 0, FALSE) : -1;
    s.last = s.incident >= 0 ? LAW::_GET_TIME_SINCE_LAST_SEEN_BY_LAW(p, 0, FALSE) : -1.f;
    s.pursuers = static_cast<int>(vh::invoke<Hash>(0x6CD3654A4EA32D06ull, p)), s.threat = vh::invoke<int>(0xD12B57E626BBC4B2ull, p);
    s.after = vh::invoke<BOOL>(0xCCDE4ED762A365A5ull, p) != FALSE, s.witness = LAW::ARE_WITNESSES_ACTIVE(p) != FALSE;
    s.near_ = g_ps.near_, s.seeing = g_ps.seeing, s.metres = g_ps.metres;
    s.cached = officer.valid() ? static_cast<unsigned>(PED::CAN_PED_SEE_PED_CACHED(officer, p)) : 0u;
    const auto write = [](const char* what, const Sample& x) {
        char b[330];
        snprintf(b, sizeof(b), "VINCO: police-sight: %s: %d stars, score %d, incident %d, evasion %d, last seen %.1f s, pursuers %d, threat %d, after you %d, witnesses %d | "
                 "officers %d, seeing you %d, nearest %.0f m, the nearest one's cached sight 0x%X", what, x.stars, x.score, x.incident, x.evasion, x.last, x.pursuers, x.threat, x.after,
                 x.witness, x.near_, x.seeing, x.metres, x.cached);
        logLine(b);
    };
    if (was.at && !was.stars && s.stars) {  // the first star: what moved before it
        char t[48];
        for (const Sample& x : before) snprintf(t, sizeof(t), "%.1f s before the star", static_cast<float>(s.at - x.at) / 1000.f), write(t, x), ++lines;
        write("the first star", s), ++lines;
    } else if (!was.at || s.stars != was.stars || s.score != was.score || s.incident != was.incident || s.evasion != was.evasion || s.pursuers != was.pursuers || s.threat != was.threat ||
               s.after != was.after || s.witness != was.witness || s.cached != was.cached || (s.seeing > 0) != (was.seeing > 0)) write("changed", s), ++lines;
    was = s;
    before.push_back(s);
    if (before.size() > 20) before.pop_front();
}
void sightRead() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_ps.at < 500) return;
    g_ps.at = now;
    const Ped p = meNow();
    if (!p.valid() || ENTITY::IS_ENTITY_DEAD(p)) { g_ps.near_ = g_ps.seeing = 0, g_ps.held = 0.f; return; }
    static std::vector<Entity> people;
    static ULONGLONG listed = 0;
    if (now - listed >= 1000) listed = now, people.clear(), nearbyPeopleShared(kSightFar, 32, &people);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    int near_ = 0, seeing = 0;
    g_sightOf.clear();
    float best = 999.f;
    Ped nearest{};
    for (const Entity& e : people) {
        if (near_ >= 6) break;
        if (!ENTITY::DOES_ENTITY_EXIST(e) || ENTITY::IS_ENTITY_DEAD(e) || !policePed(e) || isGuard(e)) continue;
        ++near_;
        const Vector3 o = ENTITY::GET_ENTITY_COORDS(e, FALSE), f = ENTITY::GET_ENTITY_FORWARD_VECTOR(e);
        const float dx = at.x - o.x, dy = at.y - o.y, d = std::sqrt(dx * dx + dy * dy);
        if (d < best) best = d, nearest = e;
        const bool front = d < 3.f || dx * f.x + dy * f.y > 0.26f * d;  // 75 degrees to either side; next to them they notice you
        if (front && ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(e, p, TRUE, FALSE)) ++seeing, g_sightOf.push_back(e);
    }
    g_ps.near_ = near_, g_ps.seeing = seeing, g_ps.metres = best;
    const bool seen = officerSees();
    if (seen) g_ps.seenAt = now;
    g_ps.held = std::clamp(g_ps.held + (seen ? 0.125f : -0.10f), 0.f, 1.f);
    if (near_ || g_wa.stars) sightLog(p, nearest);
}
void wantedRead() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_wa.at < 250) return;
    g_wa.at = now;
    const Ped p = meNow();
    if (!p.valid()) return;
    static const bool hasScore = nativeExists(0xB7E09B7422A029FEull) != FALSE && nativeExists(0x708270F8E4E5C4CAull) != FALSE;
    static const bool hasNoticed = nativeExists(0xCCDE4ED762A365A5ull) != FALSE, hasWitness = nativeExists(0xD7790B74961E7E88ull) != FALSE;
    const WantedState was = g_wa;
    g_wa.stars = std::clamp(PLAYER::GET_PLAYER_WANTED_LEVEL(p), 0, 6);
    g_wa.most = std::max({5, g_wa.stars, std::min(PLAYER::GET_MAX_WANTED_LEVEL(), 6)});
    g_wa.next = 0.f;
    if (hasScore) {
        g_wa.score = LAW::GET_WANTED_SCORE(p);
        if (g_wa.stars < g_wa.most) {
            const int low = g_wa.stars ? PLAYER::GET_WANTED_LEVEL_THRESHOLD(g_wa.stars) : 0, high = PLAYER::GET_WANTED_LEVEL_THRESHOLD(g_wa.stars + 1);
            if (high > low) g_wa.next = std::clamp(static_cast<float>(g_wa.score - low) / static_cast<float>(high - low), 0.f, 1.f);
        }
    }
    static const bool hasView = nativeExists(0xC6083B9EAAA46238ull) != FALSE && nativeExists(0x336FF3B161B9577Aull) != FALSE;
    g_wa.inView = hasView && g_wa.stars > 0 && vh::invoke<int>(0xC6083B9EAAA46238ull, p, 0, FALSE) >= 0 ? vh::invoke<int>(0x336FF3B161B9577Aull, p, 0, FALSE) : -1;
    g_wa.noticed = g_wa.stars > 0 && (g_wa.inView == 1 || (hasNoticed && vh::invoke<BOOL>(0xCCDE4ED762A365A5ull, p) != FALSE));
    g_wa.witnesses = hasWitness && LAW::ARE_WITNESSES_ACTIVE(p) != FALSE;
    if (g_wa.stars > 0 || g_wa.witnesses) g_wa.until = now + 4000;
    static int logs = 0;
    if (logs < 60 && (was.stars != g_wa.stars || was.noticed != g_wa.noticed || was.witnesses != g_wa.witnesses)) {
        ++logs;
        char b[160];
        snprintf(b, sizeof(b), "VINCO: wanted widget: %d of %d stars, score %d, next star %.0f %%, police after you %d, witnesses %d", g_wa.stars,
                 g_wa.most, g_wa.score, g_wa.next * 100.f, g_wa.noticed ? 1 : 0, g_wa.witnesses ? 1 : 0);
        logLine(b);
    }
}
void wantedBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(6);
    w = kWaW * s, h = (g_waStars ? kWaH + (g_waRow ? kWaRow : 0.f) : kWaOnly) * s;
    standAt(6, w, h, x, y);
}
void wantedRow(float x, float y, float w, bool preview) {  // Y: where the symbols begin
    constexpr int kIcon[4] = {ST_FACE, ST_SHIRT, ST_CAR, ST_CAMERA};
    const float size = 0.0165f, step = w / 4.f;
    for (int i = 0; i < 4; ++i) {
        const bool known = preview ? i < 2 : g_knows.known[i].now(), fits = preview ? i == 0 : known && g_knows.fits[i].now();
        const float cx = x + step * (static_cast<float>(i) + 0.5f);
        const uint32_t c = fits ? 0xFF6B6BFF : known ? 0xFFC45AFF : g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : 0xFFFFFF30;
        statusIcon(kIcon[i], cx - size * 9.f / 32.f, y, size, c);
        if (fits) wRound(cx - size * 9.f / 32.f, y + size + 0.0014f, size * 9.f / 16.f, 0.0018f, 0.0009f, c);
    }
}
std::string wantedSays(const WantedState& st, bool sight) {
    if (sight && !st.witnesses && (!st.stars || !st.noticed) && (g_ps.near_ || g_ps.held > 0.f)) {
        if (officerSees()) return g_ps.seeing > 1 ? "Officers see you" : "An officer sees you";
        if (!g_ps.near_) return "Out of their sight";
        char seen[64];
        snprintf(seen, sizeof(seen), "%s %.0f m", vhlang::tr("Police near:"), g_ps.metres);
        return seen;
    }
    return st.stars && st.noticed ? "Police are after you" : st.stars ? "They are looking for you" : st.witnesses ? "Someone saw you" : "Not wanted";
}
float wantedGrows(const WantedState& st, bool preview) {  // 1 when a star is new, 0 after 0.6 s
    static int last = 0;
    static ULONGLONG gotAt = 0;
    if (!preview && st.stars != last) { if (st.stars > last) gotAt = GetTickCount64(); last = st.stars; }
    return std::max(0.f, 1.f - static_cast<float>(GetTickCount64() - gotAt) / 600.f);
}
void drawWanted(bool preview) {
    if (!preview && ((!g_wantedWidget && !g_policeSight) || g_open || screen() || g_widgetsHidden || !playing())) return;
    if (!preview) wantedRead();
    const bool sight = g_policeSight && !preview;
    if (sight) sightRead();
    const bool stars = !gameHasIt();  // else the game shows them
    const bool row = preview || (g_wantedWidget && g_knows.told());
    const bool top = preview || (stars && g_wantedWidget == 2) || (stars && g_wantedWidget == 1 && GetTickCount64() < g_wa.until) || (sight && (g_ps.near_ || g_ps.held > 0.f));
    const bool shows = appear(6, top || row);
    if (top || row) g_waStars = top, g_waRow = row;  // while it fades out it keeps its shape
    if (!shows) return;
    if (g_wa.stars || g_wa.witnesses || (row && g_knows.any())) stir(6);
    WantedState st = g_wa;
    if (!preview) st.next = glideBar(glideKey("next", 6), st.next);
    if (preview) st.stars = 3, st.most = 5, st.next = 0.6f, st.noticed = true, st.witnesses = false;
    float x, y, w, h;
    wantedBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(6), 6);
    w = kWaW, h = g_waStars ? kWaH + (g_waRow ? kWaRow : 0.f) : kWaOnly;
    if (modern()) {
        md::Wanted is;
        is.stars = st.stars, is.most = st.most, is.next = st.next, is.chased = st.noticed, is.seen = st.witnesses, is.top = g_waStars, is.row = g_waRow;
        for (int i = 0; i < 4; ++i) is.know[i] = preview ? (i == 0 ? 2 : i == 1 ? 1 : 0) : !g_knows.known[i].now() ? 0 : g_knows.fits[i].now() ? 2 : 1;
        is.say = wantedSays(st, sight), is.grow = wantedGrows(st, preview);
        if (sight && (g_ps.near_ || g_ps.held > 0.f)) is.eye = true, is.eyeLit = officerSees(), is.held = glideBar(glideKey("sight", 6), g_ps.held);
        else is.eye = st.stars && st.witnesses;
        return md::wanted(x, y, w, h, is);
    }
    if (pulse() && st.noticed) {  // their lights: red from one side, blue from the other, changing places
        const float turn = g_motion ? 0.5f + 0.5f * std::sin(static_cast<float>(GetTickCount64() % 1100) / 1100.f * 6.2831853f) : 1.f;
        wCard(x, y, w, h, 0.012f, fade(0xFF3B52FF, 0.35f + 1.05f * turn));
        pRound(x, y, w, h, 0.012f, 0x3B7BFF00, fade(0x3B7BFF66, 1.30f - 0.95f * turn), true);
    } else if (styled()) wCard(x, y, w, h, 0.012f, st.stars || st.witnesses ? 0xFFA545FF : 0);
    else {  // while the police are after you the line on the left flashes red and blue, like their lights
        const bool blue = st.noticed && blinking(380);
        wGlass(x, y, w, h, st.noticed ? (blue ? 0x4C8DFFFF : 0xFF4B4BFF) : st.stars ? 0xFFC45AFF : st.witnesses ? 0xFFC45A90 : 0);
        if (st.noticed) wRound(x, y, w, h, 0.007f, blue ? 0x1E3A8A26 : 0x8A1E1E26);  // and the glass takes their colour
    }
    if (g_waRow) wantedRow(x + 0.0075f, y + (g_waStars ? kWaH - 0.0010f : 0.0050f), w - 0.0150f, preview);
    if (!g_waStars) return;
    h = kWaH;
    const uint32_t track = g_style.design == D_GAME_LIGHT ? 0xFFFFFF50 : 0xFFFFFF26;  // statusIcon turns it dark in the light design
    const float wave = breathing(1400, 0.24f);
    // The stars: filled ones amber, red while the police are after you (then they breathe slowly), the rest as shadows.
    const uint32_t hot = st.noticed ? 0xFF6B6BFF : 0xFFC45AFF;
    // Dynamic (2026-12-21): the stars you have are large and the newest one swells for a moment; the next one fills up
    // as the score climbs towards it (no separate bar); the ones beyond stay small shadows.
    const float grow = wantedGrows(st, preview);
    const float in = 0.0075f, size = 0.0235f, step = (w - 2 * in) / static_cast<float>(st.most);
    for (int i = 0; i < st.most; ++i) {
        const bool have = i < st.stars, coming = i == st.stars && st.next > 0.004f;
        float k = have ? 1.f : coming ? 0.62f + 0.30f * st.next : 0.55f;
        if (have && i == st.stars - 1) k *= 1.f + 0.45f * grow;
        const float sz = size * k, cx = x + in + step * (static_cast<float>(i) + 0.5f), cy = y + kWaPad + size / 2;
        const uint32_t c = have ? fade(hot, st.noticed ? wave : 1.f) : coming ? fade(hot, 0.22f + 0.70f * st.next) : track;
        if (pulse() && have) statusIcon(ST_STAR, cx - sz * 1.32f * 9.f / 32.f, cy - sz * 1.32f / 2, sz * 1.32f, fade(hot, 0.22f));  // its glow
        statusIcon(ST_STAR, cx - sz * 9.f / 32.f, cy - sz / 2, sz, c);
    }
    wText(wantedSays(st, sight).c_str(), x + in, y + 0.0370f, 0.0120f, st.stars ? hot : st.witnesses || (sight && officerSees()) ? 0xFFC45AFF : 0xAEB6C2FF, 0);
    if (sight && (g_ps.near_ || g_ps.held > 0.f)) {  // the eye: grey while nobody looks, filling with colour the longer one does
        const float full = glideBar(glideKey("sight", 6), g_ps.held);
        const uint32_t tone = st.stars ? hot : full >= 0.98f ? 0xFF8A5CFF : 0xFFC45AFF;
        const float ex = x + w - in - 0.0075f, ey = y + 0.0355f;
        statusIcon(ST_EYE, ex, ey, 0.0150f, officerSees() ? fade(tone, wave) : 0x8E97A6FF);
        wRound(x + in, y + h - 0.0050f, w - 2 * in, 0.0024f, 0.0012f, track);
        if (full > 0.01f) wRound(x + in, y + h - 0.0050f, (w - 2 * in) * full, 0.0024f, 0.0012f, tone);
    } else if (st.stars && st.witnesses) statusIcon(ST_EYE, x + w - in - 0.0075f, y + 0.0375f, 0.0130f, 0xFFC45AFF);  // someone saw it as well
}
