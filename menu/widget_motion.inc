// Motion of the widgets (2026-12-22): values glide instead of jumping, what was lost stays visible for a moment, widgets
// come and go softly, and - when asked for - step back while nothing happens. One switch for all of it (ME > View >
// Widget motion). Included by game_state.inc inside vhgs, before the drawing helpers.
// Everything follows the clock (GetTickCount64), not the frame count: the menu's tick is slow in a heavy scene and fast
// in a light one, and a movement takes the same time in both. A value that has arrived stops changing, so the overlay
// has nothing to repaint. No game calls in here.
vhscene::Director g_scene;  // what is shown when; hud_scene.inc tells it about the moment
int g_sceneMode = vhscene::CALM_MODE;  // ME > View > What is shown when
int g_motion = 2;         // 0 off (as before 2026-12-22), 1 calm (glide and fade), 2 full (also slides, swells and glints)
bool g_stepBack = false;  // widgets fade to less than half while nothing about them changes
bool g_still = false;     // the arrange screen: sample values, nothing moves
bool motionFull() { return g_motion >= 2 && !g_still; }

// ---- Gliding values -----------------------------------------------------------------------------------------------
struct Glide { uint32_t key = 0; double v = 0.0, trail = 0.0; ULONGLONG at = 0, holdUntil = 0; };
Glide g_glides[160];  // the rear view alone may take 40
uint32_t glideKey(const char* name, uint32_t salt) {  // FNV-1a
    uint32_t h = 2166136261u ^ salt;
    for (; name && *name; ++name) h = (h ^ static_cast<uint8_t>(*name)) * 16777619u;
    return h ? h : 1u;
}
Glide& glideOf(uint32_t key) {  // its slot, or the one that was not asked for longest
    Glide* oldest = &g_glides[0];
    for (Glide& g : g_glides) {
        if (g.key == key) return g;
        if (g.at < oldest->at) oldest = &g;
    }
    *oldest = Glide{};
    oldest->key = key;
    return *oldest;
}
// The value on its way to TARGET: RATE per second (about 1 / RATE seconds for two thirds of the way). CLOSE: near enough
// to be there. One that was not asked for for a while starts at its target.
double glide(uint32_t key, double target, double rate, double close) {
    if (!g_motion || g_still || !std::isfinite(target)) return target;
    Glide& g = glideOf(key);
    const ULONGLONG now = GetTickCount64();
    if (!g.at || now - g.at > 1200) {
        g.v = g.trail = target, g.at = now, g.holdUntil = 0;
        return target;
    }
    const double dt = static_cast<double>(now - g.at) / 1000.0;
    g.at = now;
    if (target < g.v - close * 4 && g.trail < g.v) g.trail = g.v;
    if (target < g.v - close * 4 && now >= g.holdUntil && g.trail <= g.v + close) g.trail = g.v, g.holdUntil = now + 450;
    g.v += (target - g.v) * (1.0 - std::exp(-dt * rate));
    if (std::fabs(target - g.v) <= close) g.v = target;
    if (g.trail <= g.v) g.trail = g.v;
    else if (now >= g.holdUntil) {
        g.trail += (g.v - g.trail) * (1.0 - std::exp(-dt * 5.0));
        if (g.trail - g.v <= close) g.trail = g.v;
    }
    return g.v;
}
float glideBar(uint32_t key, float target) { return static_cast<float>(glide(key, target, 9.0, 0.002)); }  // a share, 0 to 1
float trailOf(uint32_t key, float value) {  // where the bar was before it lost something (full motion only)
    if (!motionFull()) return value;
    for (const Glide& g : g_glides)
        if (g.key == key) return std::max(value, static_cast<float>(g.trail));
    return value;
}
// 1 right after something happened, 0 after MS milliseconds, falling smoothly. AT 0: never happened.
float after(ULONGLONG at, float ms) {
    if (!at || !motionFull()) return 0.f;
    const float t = static_cast<float>(GetTickCount64() - at) / ms;
    return t >= 1.f ? 0.f : (1.f - t) * (1.f - t);
}

// What breathes while a value is low, and the lights of the police, in one place: with "Widget motion: Off" the first stays at full strength and the
// second at its first colour. SWING: between 1 - 2 * SWING and 1, once in PERIOD milliseconds.
float breathing(ULONGLONG period, float swing) {
    if (!g_motion) return 1.f;
    return (1.f - swing) + swing * std::sin(static_cast<float>(GetTickCount64() % period) / static_cast<float>(period) * 6.2831853f);
}
bool blinking(ULONGLONG ms) { return g_motion && (GetTickCount64() / ms) % 2 != 0; }

// ---- Coming and going, stepping back ------------------------------------------------------------------------------
constexpr int kMotionWidgets = 20;
struct Presence { float v = 0.f, rest = 1.f; ULONGLONG at = 0, stirAt = 0; } g_here[kMotionWidgets];
// Called once a frame by the widget: WANT = it has something to show. True while it has to be drawn (also on its way
// out). A widget that was away for a while (menu, pause screen, a shop) comes in again.
bool appear(int i, bool want) {
    if (g_still) return want;
    const int kind = vhscene::kindOfWidget(i);
    want = g_scene.says(kind, want);
    Presence& p = g_here[i];
    const ULONGLONG now = GetTickCount64();
    if (!p.at || now - p.at > 400) p.v = 0.f, p.stirAt = now;
    if (p.v <= 0.f) p.rest = g_scene.level(kind) == vhscene::FAINT ? vhscene::kFaint : 1.f;  // it comes in as strong as it is to be
    const float dt = p.at && now - p.at <= 400 ? static_cast<float>(now - p.at) / 1000.f : 0.05f;
    p.at = now;
    if (!g_motion) p.v = want ? 1.f : 0.f;
    else p.v = std::clamp(p.v + (want ? dt / 0.24f : -dt / 0.30f), 0.f, 1.f);
    const bool quiet = (g_stepBack && now - p.stirAt > 6000) || g_scene.level(kind) == vhscene::FAINT;
    p.rest += ((quiet ? 0.42f : 1.f) - p.rest) * (1.f - std::exp(-dt * (quiet ? 2.5f : 10.f)));
    if (std::fabs((quiet ? 0.42f : 1.f) - p.rest) < 0.01f) p.rest = quiet ? 0.42f : 1.f;
    return want || p.v > 0.f;
}
// It is on the screen at this moment, or was in the frame before.
bool drawnNow(int i) { return g_here[i].v > 0.f && GetTickCount64() - g_here[i].at <= 400; }
// The room of a widget, for the hints and the windows with a question: they must neither lie on it nor jump when it comes. So its room is kept
// also while it is away, as long as it may come where you are now: the money after a purchase, the weapon when you draw it. What belongs into a
// vehicle cannot come on foot: until 2026-12-28 every hint made way there for a speedometer nobody saw. And what has just gone keeps its room while
// a hint is up (HINTS), so that this one stays where it is; half a minute at most.
bool belongsHere(int i, bool inCar, bool mapInCarOnly) {
    switch (i) {
        case vhlayout::SPEEDO: case vhlayout::MIRROR: case vhlayout::FLIGHT: case vhlayout::CABIN: case vhlayout::TRIP: return inCar;
        case vhlayout::MINIMAP: return inCar || !mapInCarOnly;
        case vhlayout::CARRIED: return !inCar;
        default: return true;
    }
}
ULONGLONG g_roomAt[kMotionWidgets] = {};  // when its room was last wanted, 0: not since
bool keepsRoom(int i, bool inCar, bool mapInCarOnly, bool hints) {
    const ULONGLONG now = GetTickCount64();
    if (drawnNow(i) || belongsHere(i, inCar, mapInCarOnly)) return g_roomAt[i] = now, true;
    if (hints && g_roomAt[i] && now - g_roomAt[i] < 30'000) return true;
    return g_roomAt[i] = 0, false;
}
void stir(int i) { g_here[i].stirAt = GetTickCount64(); }  // something about this widget changed: full strength again
void stirOn(int i, uint32_t key, double value, double least) {  // when VALUE moved by LEAST since it was last noted
    static struct { uint32_t key = 0; double v = 0.0; } seen[32];
    for (auto& s : seen) {
        if (s.key != key && s.key) continue;
        if (!s.key) s.key = key, s.v = value;
        if (std::fabs(s.v - value) >= least) s.v = value, stir(i);
        return;
    }
}
float presenceOf(int i) {  // 0 to 1, soft at the end
    if (g_still) return 1.f;
    const float left = 1.f - g_here[i].v;
    return 1.f - left * left * left;
}
