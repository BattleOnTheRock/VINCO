// Six more widgets and the hit marker (2026-12-24): what was still missing once the game's own HUD is hidden (ME > View > Hide the game's
// HUD). Same card, designs, size, opacity, motion and Arrange handling as the other widgets; all of them are off until somebody switches
// them on, and what is off is asked for nothing. Included by game_state.inc inside vhgs, after hud_widgets.inc. Only reads. What is reckoned
// stands in more_widgets_core.h, which game_state.inc includes (tests/morewidgetstest.cpp); in here: the questions to the game, and the drawing.
//   flight and boat   at the controls of an aircraft or a boat: how it lies, height, climb, heading, engine and hull, the depth under a boat
//   swim, climb, fall the air left under water, stamina while you swim or climb, height while you fall or hang under a parachute
//   cabin             in a vehicle: who sits where, the station or the song, and what you tow
//   carried weapons   what you have with you, with its rounds: the weapon wheel in short
//   clock             time and day of the game, and your own clock
//   finds             what came into your bag, by the game's own names
//   hit marker        a cross at the middle of the screen when your shot hit somebody
int g_flightWidget = 0;   // 0 off, 1 on
int g_actionWidget = 0;   // 0 off, 1 on
int g_cabinWidget = 0;    // 0 off, 1 when something changes, 2 always in a vehicle
int g_carriedWidget = 0;  // 0 off, 1 when you change weapons, 2 always on foot
int g_clockWidget = 0;    // 0 off, 1 the game's time, 2 yours as well
int g_findsWidget = 0;    // 0 off, 1 what you get, 2 also what goes
int g_hitMark = 0;        // 0 off, 1 while the game's HUD is hidden, 2 always
constexpr int W_FLIGHT = kFirstMore, W_ACTION = kFirstMore + 1, W_CABIN = kFirstMore + 2, W_CARRIED = kFirstMore + 3, W_CLOCK = kFirstMore + 4, W_FINDS = kFirstMore + 5;
static_assert(W_FINDS < kWidgets, "each of them has its place among the widgets");
constexpr uint32_t kInk = 0xF2F5F8FF, kQuiet = 0xAEB6C2FF, kMintC = 0x7CF0B4FF, kAmberC = 0xFFC45AFF, kRedC = 0xFF6B6BFF, kBlueC = 0x6FB7FFFF, kAirC = 0x6FD8F0FF;
constexpr float kFlW = 0.176f, kFlH = 0.112f, kAcW = 0.150f, kAcH = 0.0455f, kCaW = 0.150f, kCaH = 0.0480f, kCaRow = 0.0175f, kArW = 0.150f, kArRow = 0.0215f, kArPad = 0.0055f,
                kClW = 0.116f, kClH = 0.0400f, kFiW = 0.150f, kFiRow = 0.0245f, kFiPad = 0.0045f;
constexpr int kArMost = 6, kFiMost = 3;
uint32_t trackColour() { return pale() ? 0xFFFFFF50 : 0xFFFFFF26; }  // wRect turns it dark in the light design

// ---- Small things all of them use ------------------------------------------------------------------------------------
bool moreMayShow() { return !g_open && !g_widgetsHidden && !screen() && playing(); }
void moreCard(float x, float y, float w, float h, uint32_t tone) {
    if (styled()) wCard(x, y, w, h, 0.010f, tone);
    else wGlass(x, y, w, h, tone);
}
// A shape out of points from 0 to 1 in a square of S screen heights. RAW: exactly this colour, whatever the design.
void unitShape(const float* p, int points, float x, float y, float s, uint32_t c, bool raw = false) {
    float pts[2 * VINCO_MOST_CORNERS];
    if (points < VINCO_FEWEST_CORNERS || points > VINCO_MOST_CORNERS || !widgetPoly()) return;
    for (int i = 0; i < points; ++i) pts[i * 2] = xfX(x) + xfL(s) * p[i * 2] * 9.f / 16.f, pts[i * 2 + 1] = xfY(y) + xfL(s) * p[i * 2 + 1];
    widgetPoly()(pts, points, fade(raw ? c : styleColour(c), g_style.op));
}
void unitShape(std::initializer_list<float> p, float x, float y, float s, uint32_t c, bool raw = false) { unitShape(p.begin(), static_cast<int>(p.size()) / 2, x, y, s, c, raw); }
std::string words(const char* text) { return vhlang::tr(text); }
// A text that is put together already: shown as it is, and cut where the room ends.
void wPlain(const std::string& s, float x, float y, float size, uint32_t c, int align, float room = 0.f) {
    const vhlang::AsItIs plain;
    wText((room > 0.f ? vhfont::cut(s, size * 9.f / 16.f, room) : s).c_str(), x, y, size, c, align);
}
// ---- Flight and boat --------------------------------------------------------------------------------------------------
struct FlightState {
    vhmore::Craft craft = vhmore::Craft::none;
    float height = NAN, sea = NAN, climb = 0.f, bearing = 0.f, depth = NAN, engine = 1.f, hull = 1.f;
    int gear = -1;  // -1 not asked or not known
    bool water = false, wet = false, air = false;  // over the sea; the hull is in the water; it flies
    vhmore::Tilt tilt;
} g_fl;
void flightRead(const Vehicle& v) {
    static ULONGLONG at = 0;
    static Vehicle last;
    static vhmore::Climb climb;
    const ULONGLONG now = GetTickCount64();
    const bool fresh = !(v == last);
    if (!fresh && now - at < 200) return;
    at = now;
    if (fresh) {
        last = v, climb = {};
        const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
        g_fl = {};
        g_fl.craft = v.valid() ? vhmore::craftOf(model, g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", model).modelClass : std::string()) : vhmore::Craft::none;
    }
    if (g_fl.craft == vhmore::Craft::none) return;
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(v, FALSE), ahead = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);
    const auto axis = [&v](float x, float z) {  // how much it points upwards
        return (ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(x, 0.f, z)).z - ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(v, vec(-x, 0.f, -z)).z) / 2.f;
    };
    g_fl.tilt = vhmore::tiltOf(ahead.z, axis(1.f, 0.f), axis(0.f, 1.f));
    g_fl.climb = climb.feed(now, pos.z);
    g_fl.bearing = std::fmod(720.f - headingDeg(v), 360.f);
    const auto norm = [](float h) { return std::isfinite(h) ? std::clamp(h > 1.5f ? h / 1000.f : h, 0.f, 1.f) : 1.f; };
    g_fl.engine = norm(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v)), g_fl.hull = norm(VEHICLE::GET_VEHICLE_BODY_HEALTH(v));
    g_fl.wet = ENTITY::IS_ENTITY_IN_WATER(v) != FALSE, g_fl.air = ENTITY::IS_ENTITY_IN_AIR(v) != FALSE;
    g_fl.depth = NAN;
    if (g_fl.craft == vhmore::Craft::boat) {
        Out<float> cell;
        float bottom = 0.f;
        static const bool can = nativeExists(0x5D9D3FC0230C96F5ull) != FALSE;
        const bool top = can && WATER::GET_WATER_HEIGHT_NO_WAVES(vec(pos.x, pos.y, pos.z + 4.f), cell.cell()) && std::isfinite(cell.value());
        if (top && groundUnder(vec(pos.x, pos.y, pos.z), &bottom) && cell.value() - bottom >= 0.f && cell.value() - bottom < 2000.f) g_fl.depth = cell.value() - bottom;
    } else {
        // The land's height counts from the sea at 0. Where the game measures more than that, the ground it means is the bottom of the sea.
        const float ground = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE);
        g_fl.sea = pos.z, g_fl.water = std::isfinite(ground) && ground > pos.z + 1.f;
        g_fl.height = std::max(0.f, std::isfinite(ground) && ground >= 0.f ? std::min(ground, std::max(pos.z, 0.f)) : pos.z);
        static const bool hasGear = nativeExists(0xE0A329F24C24000Full) != FALSE;
        g_fl.gear = hasGear && g_fl.craft == vhmore::Craft::plane ? VEHICLE::GET_LANDING_GEAR_STATE(v) : -1;
    }
    static int logs = 0;
    static ULONGLONG logAt = 0;
    if (logs < 12 && (fresh || now - logAt > 15000)) {
        ++logs, logAt = now;
        char b[300];
        snprintf(b, sizeof b, "VINCO: flight widget: %s, z %.1f, over ground %.1f, climb %.1f, pitch %.0f roll %.0f, bearing %.0f, depth %.1f, engine %.2f hull %.2f, gear %d, in water %d, in air %d",
                 g_fl.craft == vhmore::Craft::boat ? "boat" : g_fl.craft == vhmore::Craft::plane ? "plane" : "helicopter", pos.z, ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE), g_fl.climb,
                 g_fl.tilt.pitch, g_fl.tilt.roll, g_fl.bearing, g_fl.depth, g_fl.engine, g_fl.hull, g_fl.gear, g_fl.wet, g_fl.air);
        logLine(b);
    }
}
void flightBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_FLIGHT);
    w = kFlW * s, h = kFlH * s;
    standAt(W_FLIGHT, w, h, x, y);
}
// The picture of the horizon, as in a cockpit: the small craft stands still, the world behind it tips. Its colours are its own in every design.
void horizon(float cx, float cy, float r, vhmore::Tilt t, bool sea) {
    float circle[2 * 40], ground[2 * (vhmore::kHorizonSteps + 3)];
    for (int i = 0; i < 40; ++i) {
        const float a = static_cast<float>(i) * 6.2831853f / 40.f;
        circle[i * 2] = std::cos(a), circle[i * 2 + 1] = std::sin(a);
    }
    const int n = vhmore::horizonOf(t, ground);
    const auto fill = [&](float* p, int points, uint32_t a, uint32_t b) {
        for (int i = 0; i < points; ++i) p[i * 2] = xfX(cx) + xfL(r) * p[i * 2] * 9.f / 16.f, p[i * 2 + 1] = xfY(cy) + xfL(r) * p[i * 2 + 1];
        pPoly(p, points, a, b, xfX(cx), xfY(cy) - xfL(r), xfX(cx), xfY(cy) + xfL(r));
    };
    const bool neon = pulse(), blue = modern();
    fill(circle, 40, neon ? 0x3A2C86F0 : blue ? 0x123A5EF0 : 0x1F5C91F0, neon ? 0xA04FB8F0 : blue ? 0x3F8FB8F0 : 0x5FA8D8F0);
    if (n > 2) fill(ground, n, neon ? 0x2A1C4CFF : sea ? 0x176B86FF : blue ? 0x5A4636FF : 0x7A5B3CFF, neon ? 0x120C26FF : sea ? 0x0A3A4CFF : blue ? 0x231A14FF : 0x3C2A1BFF);
    const float roll = t.roll * 0.01745329f, d = std::clamp(t.pitch / vhmore::kHorizonSpan, -1.f, 1.f) * 0.94f;
    const auto line = [&](float mid, float half, float thick, uint32_t c) {  // along the horizon: MID radii below the middle, HALF to each side
        const float nx = std::sin(roll), ny = std::cos(roll);
        const float px = nx * mid, py = ny * mid;
        const float p[8] = {px - ny * half - nx * thick, py + nx * half - ny * thick, px + ny * half - nx * thick, py - nx * half - ny * thick,
                            px + ny * half + nx * thick, py - nx * half + ny * thick, px - ny * half + nx * thick, py + nx * half + ny * thick};
        float q[8];
        for (int i = 0; i < 8; ++i) q[i] = p[i] * 0.5f + 0.5f;
        unitShape(q, 4, cx - r * 9.f / 16.f, cy - r, r * 2.f, c, true);
    };
    line(d, std::sqrt(std::max(0.f, 1.f - d * d)), 0.018f, 0xFFFFFFE0);
    for (const float mark : {-20.f, -10.f, 10.f, 20.f}) {  // ten degrees apart, up and down
        const float at = d - mark / vhmore::kHorizonSpan * 0.94f, half = std::fabs(mark) > 15.f ? 0.26f : 0.17f;
        if (std::fabs(at) < 0.72f) line(at, half, 0.011f, 0xFFFFFF90);
    }
    // the craft: two wings and a point, with a dark edge so that it stands out from both halves
    const uint32_t own = neon ? kPulseOrange : blue ? 0xFFFFFFFF : 0xFFC45AFF;
    for (const bool edge : {true, false}) {
        const float g = edge ? 0.016f : 0.f;
        const uint32_t c = edge ? 0x00000090 : own;
        for (const float side : {-1.f, 1.f}) {
            const float a = 0.5f + side * (0.10f - g), b = 0.5f + side * (0.30f + g);
            unitShape({a, 0.488f - g, b, 0.488f - g, b, 0.512f + g, a, 0.512f + g}, cx - r * 9.f / 16.f, cy - r, r * 2.f, c, true);
        }
        unitShape({0.5f, 0.468f - g, 0.532f + g, 0.5f, 0.5f, 0.532f + g, 0.468f - g, 0.5f}, cx - r * 9.f / 16.f, cy - r, r * 2.f, c, true);
    }
    if (blue) wArc(cx, cy, r + 0.0010f, r - 0.0010f, 90.f, 360.f, fade(md::kAccent, 0.69f));
    else wArc(cx, cy, r + 0.0008f, r - 0.0014f, 90.f, 360.f, pale() ? 0x2B2838B0 : neon ? 0xFFFFFF60 : 0x0E1118C0);
}
const char* flightSays(const FlightState& st, vhmore::Danger danger, bool shallow) {
    if (danger == vhmore::Danger::pullUp) return "Pull up";
    if (danger == vhmore::Danger::sinking) return "Sinking fast";
    return shallow ? "Shallow water" : st.craft == vhmore::Craft::boat ? "Heading" : st.water ? "Above the water" : "Above the ground";
}
std::string flightBearing(float bearing) {
    char b[24];
    snprintf(b, sizeof b, "%03.0f\xC2\xB0 ", bearing >= 359.5f ? 0.f : bearing);
    return std::string(b) + vhwords::point(vhmore::bearingName(bearing), [](const std::string& s) { return vhlang::tr(s); });
}
void modernFlight(float x, float y, float w, float h, const FlightState& st, vhmore::Tilt shown, vhmore::Danger danger, uint32_t warn, bool shallow, bool preview) {
    const bool boat = st.craft == vhmore::Craft::boat, imperial = g_unit == 1;
    md::Flight is;
    is.label = words(flightSays(st, danger, shallow)), is.warn = warn, is.engine = st.engine, is.hull = st.hull, is.slots[0] = glideKey("Engine", W_FLIGHT), is.slots[1] = glideKey("Hull", W_FLIGHT);
    if (boat) {
        is.big = flightBearing(st.bearing), is.first = words("Depth") + "  " + vhmore::depthText(st.depth, imperial);
        is.second = words(st.air ? "In the air" : st.wet ? "On the water" : "On land");
    } else {
        is.bearing = flightBearing(st.bearing), is.climb = vhmore::climbText(st.climb, imperial), is.way = st.climb > 0.4f ? 1 : st.climb < -0.4f ? -1 : 0;
        is.big = vhmore::heightText(preview ? st.height : static_cast<float>(glide(glideKey("height", W_FLIGHT), st.height, 6.0, 0.4)), imperial);
        is.climbTone = warn ? warn : is.way > 0 ? md::kGood : is.way < 0 ? md::kInfo : md::kQuiet;
        is.first = words("Sea level") + "  " + vhmore::heightText(st.sea, imperial);
        if (st.gear >= 0) is.second = words(st.gear == 0 ? "Gear down" : st.gear < 4 ? "Gear moving" : "Gear up"), is.secondTone = st.gear == 0 ? md::kGood : st.gear < 4 ? md::kWarn : 0;
    }
    md::flight(x, y, w, h, is, [&](float cx, float cy, float r) { horizon(cx, cy, r, shown, boat || st.water); });
}
void drawFlight(bool preview) {
    if (!preview && (!g_flightWidget || !moreMayShow())) return;
    if (!preview) {
        const Vehicle v = wheelNow();  // who only rides along needs none of it
        if (v.valid() && seatedNow()) flightRead(v);
        else g_fl.craft = vhmore::Craft::none;
    }
    FlightState st = g_fl;
    if (preview) st.craft = vhmore::Craft::plane, st.height = 380.f, st.sea = 412.f, st.climb = 4.5f, st.bearing = 247.f, st.engine = 0.92f, st.hull = 0.71f, st.gear = 4, st.tilt = {7.f, -16.f};
    static FlightState kept;  // what it showed last, for its way out
    const bool want = st.craft != vhmore::Craft::none;
    if (!appear(W_FLIGHT, want)) return;
    if (!preview) {
        if (want) kept = st;
        else st = kept;
        g_wheelDrawn += want;
        stirOn(W_FLIGHT, W_FLIGHT, static_cast<double>(std::isfinite(st.height) ? st.height : st.bearing), 3.0);
    }
    const bool boat = st.craft == vhmore::Craft::boat, imperial = g_unit == 1;
    const vhmore::Danger danger = preview ? vhmore::Danger::none : vhmore::dangerOf(st.craft, st.height, st.climb);
    const bool shallow = boat && std::isfinite(st.depth) && st.depth < 1.5f, worn = std::min(st.engine, st.hull) < 0.30f;
    const uint32_t warn = danger == vhmore::Danger::pullUp ? kRedC : danger == vhmore::Danger::sinking || shallow ? kAmberC : 0, tone = warn ? warn : worn ? kAmberC : 0;
    if (tone) stir(W_FLIGHT);
    // How it lies follows softly; the short way round, so a loop does not spin back.
    static vhmore::Tilt shown;
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    const float k = preview || !g_motion || now - at > 1000 ? 1.f : 1.f - std::exp(-static_cast<float>(now - at) / 1000.f * 9.f);
    at = now;
    if (preview) shown = st.tilt;
    else {
        shown.pitch += (st.tilt.pitch - shown.pitch) * k, shown.roll += vhmore::turnBetween(shown.roll, st.tilt.roll) * k;
        shown.roll = vhmore::turnBetween(0.f, shown.roll);
        if (std::fabs(st.tilt.pitch - shown.pitch) < 0.15f) shown.pitch = st.tilt.pitch;
        if (std::fabs(vhmore::turnBetween(shown.roll, st.tilt.roll)) < 0.15f) shown.roll = st.tilt.roll;
    }
    float x, y, w, h;
    flightBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_FLIGHT), W_FLIGHT);
    w = kFlW, h = kFlH;
    if (modern()) return modernFlight(x, y, w, h, st, shown, danger, warn == kRedC ? md::kBad : warn ? md::kWarn : 0, shallow, preview);
    moreCard(x, y, w, h, tone);
    const float r = 0.0440f, cx = x + 0.0070f + r * 9.f / 16.f, cy = y + h / 2;
    horizon(cx, cy, r, shown, boat || st.water);
    const float tx = cx + r * 9.f / 16.f + 0.0085f, right = x + w - 0.0075f, room = right - tx;
    const std::string bearing = flightBearing(st.bearing);
    const char* const label = flightSays(st, danger, shallow);
    wBeside(label, tx, y + 0.0060f, 0.0110f, warn ? warn : kQuiet, 0, boat ? room : vhwords::roomBeside(room, bearing, 0.0110f));
    if (!boat) wPlain(bearing, right, y + 0.0060f, 0.0110f, kQuiet, 2);
    const float height = preview ? st.height : static_cast<float>(glide(glideKey("height", W_FLIGHT), st.height, 6.0, 0.4));
    wPlain(boat ? bearing : vhmore::heightText(height, imperial), tx, y + 0.0165f, 0.0250f, danger == vhmore::Danger::pullUp ? kRedC : kInk, 0);
    if (boat) {
        wBeside("Depth", tx, y + 0.0460f, 0.0120f, kQuiet, 0, vhwords::roomBeside(room, vhmore::depthText(st.depth, imperial), 0.0135f));
        wPlain(vhmore::depthText(st.depth, imperial), right, y + 0.0450f, 0.0135f, shallow ? kAmberC : kInk, 2);
        wText(st.air ? "In the air" : st.wet ? "On the water" : "On land", tx, y + 0.0605f, 0.0105f, kQuiet, 0);
    } else {
        const bool up = st.climb > 0.4f, down = st.climb < -0.4f;
        const uint32_t c = warn ? warn : up ? kMintC : down ? kBlueC : kQuiet;
        if (up) unitShape({0.5f, 0.12f, 0.92f, 0.82f, 0.08f, 0.82f}, tx, y + 0.0470f, 0.0100f, c);
        else if (down) unitShape({0.08f, 0.18f, 0.92f, 0.18f, 0.5f, 0.88f}, tx, y + 0.0470f, 0.0100f, c);
        else wRect(tx + 0.0006f, y + 0.0515f, 0.0045f, 0.0014f, c);
        wPlain(vhmore::climbText(st.climb, imperial), tx + 0.0080f, y + 0.0450f, 0.0130f, c, 0);
        if (st.gear >= 0) wBeside(st.gear == 0 ? "Gear down" : st.gear < 4 ? "Gear moving" : "Gear up", right, y + 0.0460f, 0.0115f, st.gear == 0 ? kMintC : st.gear < 4 ? kAmberC : kQuiet, 2,
                                 vhwords::roomBeside(room - 0.0080f, vhmore::climbText(st.climb, imperial), 0.0130f));
        wPlain(vhwords::before(words("Sea level"), vhmore::heightText(st.sea, imperial), 0.0105f, room), tx, y + 0.0605f, 0.0105f, kQuiet, 0);
    }
    const float column = (room - 0.0060f) / 2;
    const struct { const char* name; float value; } bars[2] = {{"Engine", st.engine}, {"Hull", st.hull}};
    for (int i = 0; i < 2; ++i) {
        const float bx = tx + static_cast<float>(i) * (column + 0.0060f);
        const uint32_t c = bars[i].value < 0.15f ? kRedC : bars[i].value < 0.30f ? kAmberC : kMintC;
        const std::string share = std::to_string(static_cast<int>(std::lround(bars[i].value * 100.f))) + " %";
        wBeside(bars[i].name, bx, y + 0.0790f, 0.0105f, kQuiet, 0, vhwords::roomBeside(column, share, 0.0105f));
        wPlain(share, bx + column, y + 0.0790f, 0.0105f, bars[i].value < 0.30f ? c : kInk, 2);
        valueBar(glideKey(bars[i].name, W_FLIGHT), bx, y + 0.0955f, column, 0.0040f, bars[i].value, pulse() && c == kMintC ? kPulsePink : c, trackColour());
    }
}

// ---- Swim, climb and fall ---------------------------------------------------------------------------------------------
struct ActionState {
    vhmore::Act act = vhmore::Act::none;
    float air = 1.f, stamina = -1.f, height = 0.f, sink = 0.f, depth = NAN, top = 1.f;
    int seconds = -1;
    bool endless = false;
} g_ac;
vhmore::Breath g_breath;
void actionRead() {
    static ULONGLONG at = 0;
    static vhmore::Acting acting;
    static vhmore::Climb climb;
    static int health = 0, logs = 0, lastChute = -99;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 200) return;
    at = now;
    const Ped p = meNow();
    if (!p.valid()) return;
    static const bool hasAir = nativeExists(0x25E96F6F9C85BA19ull) != FALSE;
    vhmore::Body body;
    body.vehicle = PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE) != FALSE;
    const int chute = body.vehicle ? -1 : PED::GET_PED_PARACHUTE_STATE(p);
    if (!body.vehicle) {
        body.swimming = PED::IS_PED_SWIMMING(p) != FALSE, body.under = PED::IS_PED_SWIMMING_UNDER_WATER(p) != FALSE;
        body.climbing = PED::IS_PED_CLIMBING(p) != FALSE, body.ladder = PED::_IS_PED_CLIMBING_LADDER(p) != FALSE;
        body.falling = PED::IS_PED_FALLING(p) != FALSE, body.freefall = PED::IS_PED_IN_PARACHUTE_FREE_FALL(p) != FALSE, body.chute = chute == 1 || chute == 2;
    }
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    g_ac.sink = body.sink = -climb.feed(now, pos.z);
    const bool high = body.drops() || body.freefall || body.chute;
    if (high) {
        const float up = ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(p, FALSE);
        g_ac.height = body.height = std::max(0.f, (std::isfinite(up) && up >= 0.f ? std::min(up, std::max(pos.z, 0.f)) : pos.z) - 1.f);
    }
    const vhmore::Act before = g_ac.act;
    g_ac.act = acting.feed(now, vhmore::actOf(body));
    if (high) g_ac.top = before == g_ac.act ? std::max(g_ac.top, g_ac.height) : std::max(1.f, g_ac.height);
    // The air: the game's own number where it has one that moves, else by the clock (more_widgets_core.h).
    const int is = ENTITY::GET_ENTITY_HEALTH(p);
    const float raw = hasAir ? PED::_0x25E96F6F9C85BA19(p) : -1.f;
    g_breath.feed(now, body.under, g_infiniteBreath, is < health, raw);
    health = is;
    g_ac.air = g_breath.left(), g_ac.seconds = g_breath.seconds(), g_ac.endless = g_breath.endless();
    g_ac.depth = NAN;
    if (body.under) {
        Out<float> cell;
        static const bool can = nativeExists(0x5D9D3FC0230C96F5ull) != FALSE;
        if (can && WATER::GET_WATER_HEIGHT_NO_WAVES(vec(pos.x, pos.y, pos.z + 60.f), cell.cell()) && std::isfinite(cell.value()) && cell.value() > pos.z && cell.value() < pos.z + 60.f)
            g_ac.depth = cell.value() - pos.z;
    }
    if (g_ac.act != vhmore::Act::none) statusRead();  // stamina, twice a second
    g_ac.stamina = g_st.stamina ? g_st.staminaV : -1.f;
    static ULONGLONG logAt = 0;
    if (logs < 40 && (before != g_ac.act || chute != lastChute || (body.under && now - logAt > 5000))) {
        ++logs, logAt = now, lastChute = chute;
        char b[260];
        snprintf(b, sizeof b, "VINCO: action widget: doing %d (0 nothing, 1 swim, 2 dive, 3 climb, 4 fall, 5 free fall, 6 parachute), parachute state %d, height %.1f, sinking %.1f, air %.2f from %s (game says %.3f, "
                 "under for %.1f s of %.0f), stamina %.2f", static_cast<int>(g_ac.act), chute, g_ac.height, g_ac.sink, g_ac.air, g_breath.fromGame() ? "the game" : "the clock", raw, g_breath.used(),
                 g_breath.limit(), g_ac.stamina);
        logLine(b);
    }
    static bool told = false;
    if (!told && g_breath.measured()) {
        told = true;
        char b[120];
        snprintf(b, sizeof b, "VINCO: action widget: measured: it starts to hurt after %.1f s under water", g_breath.limit());
        logLine(b);
    }
}
void actionBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_ACTION);
    w = kAcW * s, h = kAcH * s;
    standAt(W_ACTION, w, h, x, y);
}
void actionIcon(vhmore::Act a, float x, float y, float s, uint32_t c) {
    using vhmore::Act;
    if (a == Act::dive) {  // three bubbles that rise
        const struct { float x, y, r; } bubbles[] = {{0.36f, 0.66f, 0.27f}, {0.72f, 0.40f, 0.18f}, {0.40f, 0.16f, 0.12f}};
        for (const auto& b : bubbles) wArc(x + b.x * s * 9.f / 16.f, y + b.y * s, b.r * s, std::max(0.0001f, (b.r - 0.085f) * s), 90.f, 360.f, styleColour(c));
    } else if (a == Act::swim) {  // two waves
        for (const float top : {0.30f, 0.60f}) {
            float p[2 * 32];
            for (int i = 0; i < 16; ++i) {
                const float t = static_cast<float>(i) / 15.f, wave = top + 0.075f * std::sin(t * 12.566f);
                p[i * 2] = p[62 - i * 2] = t, p[i * 2 + 1] = wave, p[63 - i * 2] = wave + 0.115f;
            }
            unitShape(p, 32, x, y, s, c);
        }
    } else if (a == Act::climb) {  // a ladder
        for (const float side : {0.22f, 0.68f}) unitShape({side, 0.04f, side + 0.10f, 0.04f, side + 0.10f, 0.96f, side, 0.96f}, x, y, s, c);
        for (const float rung : {0.18f, 0.40f, 0.62f, 0.84f}) unitShape({0.30f, rung - 0.04f, 0.70f, rung - 0.04f, 0.70f, rung + 0.04f, 0.30f, rung + 0.04f}, x, y, s, c);
    } else if (a == Act::chute || a == Act::freefall) {  // a canopy and its lines
        float p[2 * 24];
        int n = 0;
        for (int i = 0; i <= 14; ++i) {
            const float t = 3.1415927f * (1.f + static_cast<float>(i) / 14.f);
            p[n++] = 0.5f + 0.48f * std::cos(t), p[n++] = 0.47f + 0.43f * std::sin(t);
        }
        for (const float at : {0.82f, 0.66f, 0.50f, 0.34f, 0.18f}) p[n++] = at, p[n++] = at == 0.66f || at == 0.34f ? 0.47f : 0.40f;
        unitShape(p, n / 2, x, y, s, c);
        unitShape({0.05f, 0.50f, 0.12f, 0.50f, 0.53f, 0.90f, 0.47f, 0.94f}, x, y, s, c);
        unitShape({0.95f, 0.50f, 0.88f, 0.50f, 0.47f, 0.90f, 0.53f, 0.94f}, x, y, s, c);
    } else {  // downwards
        unitShape({0.42f, 0.06f, 0.58f, 0.06f, 0.58f, 0.52f, 0.42f, 0.52f}, x, y, s, c);
        unitShape({0.16f, 0.48f, 0.84f, 0.48f, 0.50f, 0.94f}, x, y, s, c);
    }
}
void drawAction(bool preview) {
    using vhmore::Act;
    if (!preview && (!g_actionWidget || !moreMayShow())) return;
    if (!preview) actionRead();
    ActionState st = g_ac;
    if (preview) st.act = Act::dive, st.air = 0.62f, st.seconds = 18, st.depth = 3.f, st.endless = false;
    static ActionState kept;
    const bool level = st.act == Act::swim || st.act == Act::climb, high = st.act == Act::fall || st.act == Act::freefall || st.act == Act::chute;
    const bool want = st.act != Act::none && (!level || (st.stamina >= 0.f && homes().staminaInAction));
    if (!appear(W_ACTION, want)) return;
    if (!preview) {
        if (want) kept = st, stir(W_ACTION);
        else st = kept;
    }
    const bool dive = st.act == Act::dive, low = !want && !preview ? false : dive ? st.air < 0.25f : level ? st.stamina < 0.15f : false;
    const float left = high && st.sink > 1.f ? st.height / st.sink : 99.f;  // seconds to the ground
    const bool soon = (st.act == Act::freefall || st.act == Act::fall) && left < 6.f;
    const uint32_t tone = (dive && st.air < 0.10f && !st.endless) || (soon && left < 3.f) ? kRedC : low || soon ? kAmberC : 0;
    const uint32_t colour = tone ? tone : dive ? kAirC : level ? kBlueC : kMintC;
    float x, y, w, h;
    actionBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_ACTION), W_ACTION);
    w = kAcW, h = kAcH;
    if (!modern()) moreCard(x, y, w, h, tone);
    const float breathe = tone == kRedC && !preview && g_motion ? 0.70f + 0.30f * std::sin(static_cast<float>(GetTickCount64() % 900) / 900.f * 6.2831853f) : 1.f;
    const float in = 0.0075f, size = 0.0250f, tx = x + in + size * 9.f / 16.f + 0.0070f, right = x + w - in;
    if (!modern()) actionIcon(st.act, x + in, y + (h - size) / 2, size, fade(colour, breathe));
    const bool imperial = g_unit == 1;
    const float share = dive ? st.air : level ? std::max(0.f, st.stamina) : std::clamp(st.height / std::max(st.top, 1.f), 0.f, 1.f);
    std::string value = std::to_string(static_cast<int>(std::lround(share * 100.f))) + " %";
    if (dive && st.endless) value = "\xE2\x88\x9E";
    else if (dive && st.seconds >= 0) value = std::to_string(st.seconds) + " s";
    else if (high) value = vhmore::heightText(st.height, imperial);
    const char* const name = dive ? "Air" : st.act == Act::swim ? "Swimming" : st.act == Act::climb ? "Climbing" : st.act == Act::chute ? "Parachute" : st.act == Act::freefall ? "Free fall" : "Falling";
    const long down = std::lround(std::max(0.f, st.sink) * unitPerMs());
    if (modern()) {
        md::Body is;
        is.name = name, is.value = value, is.share = share, is.breathe = breathe, is.warn = tone ? md::named(tone) : 0, is.tone = dive ? kAirC : level ? md::kInfo : md::kAccent;
        is.slot = glideKey(dive ? "air" : level ? "effort" : "drop", W_ACTION), is.loud = high;
        is.below = dive && std::isfinite(st.depth) ? words("Under the surface") + "  " + vhmore::depthText(st.depth, imperial) : dive ? words("Under water") : level ? words("Stamina")
                 : st.act == Act::freefall && soon ? words("Open your parachute") : words("Downwards") + "  " + std::to_string(down) + " " + words(unitName());
        return md::body(x, y, w, h, is, [&](float sx, float sy, float s, uint32_t c) { actionIcon(st.act, sx, sy, s, c); });
    }
    wBeside(name, tx,
          y + 0.0060f, 0.0130f, kInk, 0, vhwords::roomBeside(right - tx, value, 0.0165f));
    wPlain(value, right, y + 0.0035f, 0.0165f, tone ? fade(tone, breathe) : kInk, 2);
    valueBar(glideKey(dive ? "air" : level ? "effort" : "drop", W_ACTION), tx, y + 0.0245f, right - tx, 0.0042f, share, pulse() && !tone ? kPulsePink : colour, trackColour());
    if (dive && std::isfinite(st.depth)) wPlain(vhwords::before(words("Under the surface"), vhmore::depthText(st.depth, imperial), 0.0100f, right - tx), tx, y + 0.0310f, 0.0100f, kQuiet, 0);
    else if (dive) wText("Under water", tx, y + 0.0310f, 0.0100f, kQuiet, 0);
    else if (level) wText("Stamina", tx, y + 0.0310f, 0.0100f, kQuiet, 0);
    else if (st.act == Act::freefall && soon) wBeside("Open your parachute", tx, y + 0.0310f, 0.0100f, tone, 0, right - tx);
    else wPlain(vhwords::before(words("Downwards"), std::to_string(down) + " " + words(unitName()), 0.0100f, right - tx), tx, y + 0.0310f, 0.0100f, tone ? tone : kQuiet, 0);
}

// ---- Cabin ------------------------------------------------------------------------------------------------------------
struct CabinState {
    bool in = false, driver = false, bike = false;
    int seats = 0, taken = 0, mine = -2;
    uint32_t full = 0;  // bit SEAT + 1 of the first seats
    std::string radio, tow;  // empty: no line
} g_ca;
ULONGLONG g_caUntil = 0;
std::string modelTitle(const Entity& e) {  // "Airmule (airmule)" -> "Airmule"; empty: no name known
    std::string name = g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", ENTITY::GET_ENTITY_MODEL(e)).name : std::string();
    if (vhperson::nameless(name)) return {};
    if (const size_t at = name.find(" ("); at != std::string::npos && at > 0) name.resize(at);
    return name;
}
// What plays. The game answers with the hash of a text for the song; for a station with the hash of its sound data, which only sometimes is
// a text too. Neither has words: then only that it is on.
std::string radioPlays(const Vehicle& v) {
    static const bool can = nativeExists(0x5B3F2FC4B516FABCull) != FALSE, songs = nativeExists(0x2698153DBC2B0B9Aull) != FALSE;
    if (radioUp() && !g_ra.stands && !g_ra.title.empty()) return g_ra.title;  // your own station
    if (!can || !AUDIO::DOES_PLAYER_VEH_HAVE_RADIO()) return {};
    if (!_UNNAMED::_0x5B3F2FC4B516FABC()) return words("Off");
    const int index = AUDIO::GET_PLAYER_RADIO_STATION_INDEX();
    const uint32_t station = index >= 0 && index < 256 ? static_cast<uint32_t>(AUDIO::GET_RADIO_STATION_NAME(index)) : 0;
    const uint32_t song = songs ? static_cast<uint32_t>(_UNNAMED::_0x2698153DBC2B0B9A(v)) : 0;
    const std::string stationWords = station ? vinco::texts::words(station) : std::string(), songWords = song ? vinco::texts::words(song) : std::string();
    static int logs = 0;
    static uint64_t last = 0;
    if (const uint64_t is = static_cast<uint64_t>(station) << 32 | song; is != last && logs < 30) {
        last = is, ++logs;
        char b[260];
        snprintf(b, sizeof b, "VINCO: cabin widget: station %d is 0x%08X \"%.60s\", song text 0x%08X \"%.80s\"", index, station, stationWords.c_str(), song, songWords.c_str());
        logLine(b);
    }
    return !songWords.empty() ? songWords : !stationWords.empty() ? stationWords : words("On");
}
void cabinRead() {
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 500) return;
    at = now;
    const Vehicle v = carNow();
    CabinState is;
    const Ped p = meNow();
    is.in = v.valid() && p.valid() && seatedNow();
    if (is.in) {
        is.seats = std::clamp(VEHICLE::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(v), 0, 63) + 1;
        for (int seat = -1; seat < is.seats - 1; ++seat) {
            const Ped who = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, seat);
            if (!who.valid()) continue;
            ++is.taken;
            if (seat < 31) is.full |= 1u << (seat + 1);
            if (who == p) is.mine = seat;
        }
        is.driver = is.mine == -1;
        const std::string cls = g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", ENTITY::GET_ENTITY_MODEL(v)).modelClass : std::string();
        is.bike = cls == "motorcycle";
        if (homes().songInCabin) is.radio = radioPlays(v);
        if (is.driver) {  // what hangs behind is the driver's business
            static const bool can = nativeExists(0x613CF8BE307985DCull) != FALSE;
            Out<Entity> cell;
            if (can && VEHICLE::GET_VEHICLE_TRAILER_VEHICLE(v, cell.cell()) && cell.value().valid() && ENTITY::DOES_ENTITY_EXIST(cell.value())) {
                is.tow = modelTitle(cell.value());
                if (is.tow.empty()) is.tow = words("On the hook");
            }
        }
    }
    if (is.in && (!g_ca.in || is.full != g_ca.full || is.taken != g_ca.taken || is.radio != g_ca.radio || is.tow != g_ca.tow)) {
        g_caUntil = now + 6000;
        static int logs = 0;
        if (logs < 20) {
            ++logs;
            char b[240];
            snprintf(b, sizeof b, "VINCO: cabin widget: %d of %d seats taken (0x%X), you on %d, radio \"%.60s\", towing \"%.40s\"", is.taken, is.seats, is.full, is.mine, is.radio.c_str(), is.tow.c_str());
            logLine(b);
        }
    }
    g_ca = std::move(is);
}
float cabinTall(const CabinState& st) { return kCaH + (st.radio.empty() ? 0.f : kCaRow) + (st.tow.empty() ? 0.f : kCaRow) + (st.radio.empty() && st.tow.empty() ? 0.f : 0.0020f); }
CabinState cabinSample() {
    CabinState s;
    s.in = s.driver = true, s.seats = 5, s.taken = 3, s.mine = -1, s.full = 0b01011, s.radio = homes().songInCabin ? words("On") : std::string(), s.tow = words("Boat trailer");
    return s;
}
void cabinBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_CABIN);
    w = kCaW * s, h = cabinTall(g_open || !g_ca.in ? cabinSample() : g_ca) * s;
    standAt(W_CABIN, w, h, x, y);
}
void drawCabin(bool preview) {
    if (!preview && (!g_cabinWidget || !moreMayShow())) return;
    if (!preview) cabinRead();
    CabinState st = preview ? cabinSample() : g_ca;
    static CabinState kept;
    const bool want = st.in && (preview || g_cabinWidget == 2 || GetTickCount64() < g_caUntil);
    if (!appear(W_CABIN, want)) return;
    if (!preview) {
        if (st.in) kept = st;
        else st = kept;
        if (GetTickCount64() < g_caUntil) stir(W_CABIN);
    }
    float x, y, w, h;
    cabinBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_CABIN), W_CABIN);
    w = kCaW, h = cabinTall(st);
    moreCard(x, y, w, h, 0);
    const float in = 0.0075f, right = x + w - in, planW = 0.0240f, planH = 0.0390f, planY = y + 0.0045f;
    const std::vector<vhmore::Seat> plan = vhmore::seatPlan(st.seats, st.bike);
    const float textX = x + in + (plan.empty() ? 0.f : planW + 0.0080f);
    if (!plan.empty()) {  // the body from above, the front at the top, and a round mark for every seat
        const uint32_t body = pale() ? 0xFFFFFF38 : modern() ? 0x2EE6DC1E : 0xFFFFFF1C;
        if (st.bike) wRound(x + in + planW * 0.34f, planY, planW * 0.32f, planH, 0.0100f, styleColour(body));
        else {
            wRound(x + in, planY, planW, planH, 0.0105f, styleColour(body));
            unitShape({0.16f, 0.17f, 0.30f, 0.10f, 0.70f, 0.10f, 0.84f, 0.17f, 0.78f, 0.21f, 0.22f, 0.21f}, x + in + planW / 2 - planH * 9.f / 32.f, planY, planH, modern() ? 0x2EE6DC38 : body);  // the windscreen
            if (modern()) pRim(x + in, planY, planW, planH, 0.0105f, 0.0011f, 0x2EE6DC70, 0x2B6A75B0);
        }
        const float rows = static_cast<float>(st.bike ? st.seats : (st.seats + 1) / 2), r = std::min(0.0062f, 0.0230f / std::max(rows, 1.f) * 0.55f);
        const float left = x + in + planW * 0.235f, wide = planW * 0.53f, top = planY + (st.bike ? 0.0120f : 0.0150f), tall = planH - (st.bike ? 0.0240f : 0.0225f);
        for (const vhmore::Seat& s : plan) {
            const float sx = left + s.x * wide, sy = top + s.y * tall;
            const bool taken = s.seat < 31 && (st.full >> (s.seat + 1) & 1u), own = s.seat == st.mine;
            const uint32_t c = own ? (pulse() ? kPulsePink : kMintC) : modern() ? md::kText : kBlueC;
            if (taken) wRound(sx - r * 9.f / 16.f, sy - r, r * 9.f / 8.f, r * 2, r, styleColour(c));
            else wArc(sx, sy, r, r - 0.0014f, 90.f, 360.f, styleColour(pale() ? 0xFFFFFFB0 : modern() ? 0xC4D0DC90 : 0xFFFFFF80));
        }
    }
    if (modern()) {
        std::vector<std::pair<const char*, std::string>> rows;
        if (!st.radio.empty()) rows.emplace_back("Radio", st.radio);
        if (!st.tow.empty()) rows.emplace_back("Towing", st.tow);
        return md::cabin(x, y, w, textX, st.taken, st.seats, rows, y + kCaH - 0.0010f, kCaRow);
    }
    wPlain(std::to_string(st.taken) + " / " + std::to_string(st.seats), textX, y + 0.0050f, 0.0205f, kInk, 0);
    wText(st.taken >= st.seats ? "Every seat is taken" : "Seats taken", textX, y + 0.0290f, 0.0110f, kQuiet, 0);
    float ry = y + kCaH - 0.0010f;
    const auto row = [&](const char* label, const std::string& value) {
        const float labelW = vhlaunchui::textWidth(words(label).c_str(), 0.0110f) + 0.0060f;
        wText(label, x + in, ry + 0.0020f, 0.0110f, kQuiet, 0);
        wPlain(value, right, ry + 0.0008f, 0.0125f, kInk, 2, right - x - in - labelW);
        ry += kCaRow;
    };
    if (!st.radio.empty() || !st.tow.empty()) wRect(x + in, ry - 0.0010f, w - 2 * in, 0.0010f, trackColour());
    if (!st.radio.empty()) row("Radio", st.radio);
    if (!st.tow.empty()) row("Towing", st.tow);
}

// ---- Carried weapons ---------------------------------------------------------------------------------------------------
std::vector<vhmore::Arm> g_arms;  // of the last whole round
ULONGLONG g_armsUntil = 0;
void carriedRead() {
    namespace goods = vinco::goods;
    static ULONGLONG at = 0;
    static unsigned listed = 0;
    static size_t next = 0;
    static std::vector<vhmore::Arm> round;
    static uint32_t held = 0;
    static Ped who;
    const ULONGLONG now = GetTickCount64();
    weaponRead();
    if (g_wp.key != held) {
        if (held && g_wp.key) g_armsUntil = now + 4000;
        held = g_wp.key;
    }
    if (now - at < 100) return;
    at = now;
    const Ped p = meNow();
    if (!p.valid()) return;
    if (!(p == who) || listed != goods::version()) who = p, listed = goods::version(), next = 0, round.clear(), g_arms.clear();
    // Eight questions at a time: the whole list takes about two seconds, and no picture notices it.
    const auto all = goods::weapons();
    const auto rounds = [&p](uint32_t key) {
        if (key == g_wp.key && g_wp.all >= 0) return g_wp.all;
        const Hash ammo = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, key);
        const int n = ammo ? WEAPON::GET_PED_AMMO_BY_TYPE(p, ammo) : -1;
        return n >= 0 && n <= 100000 ? n : -1;
    };
    for (int k = 0; k < 8 && next < all.size(); ++k) {
        const uint32_t key = all[next++];
        if (!WEAPON::HAS_PED_GOT_WEAPON(p, key, 0, FALSE)) continue;
        const std::string name = weaponTitle(key), word = goods::gunWords(key);
        bool counted = false;
        for (const GunInfo& i : kGunInfo) counted = counted || i.key == key;
        const vhmore::ArmKind kind = vhmore::armKindOf(word, counted);
        if (name.empty() || (kind == vhmore::ArmKind::hand && word.empty())) continue;  // the bite of a dog, bare hands
        round.push_back({key, name, kind, -1, false});
    }
    if (next >= all.size()) {
        static int logs = 0;
        if (round.size() != g_arms.size() && logs < 12) {
            ++logs;
            std::string line = "VINCO: carried weapons: " + std::to_string(round.size()) + " of " + std::to_string(all.size()) + ":";
            for (const vhmore::Arm& a : round) line += " " + a.name + " (" + std::to_string(rounds(a.key)) + ")";
            logLine(line.c_str());
        }
        g_arms.swap(round), round.clear(), next = 0;
    }
    static ULONGLONG ammoAt = 0;
    if (now - ammoAt >= 500) {
        ammoAt = now;
        for (vhmore::Arm& a : g_arms) a.held = a.key == g_wp.key, a.rounds = a.kind == vhmore::ArmKind::hand ? -1 : rounds(a.key);
    } else for (vhmore::Arm& a : g_arms) a.held = a.key == g_wp.key;
}
std::vector<vhmore::Arm> carriedSample() {
    using vhmore::ArmKind;
    return {{1, words("Pistol"), ArmKind::gun, 134, true}, {2, words("Rifle"), ArmKind::gun, 210, false}, {3, words("Shotgun"), ArmKind::gun, 24, false}, {4, words("Grenades"), ArmKind::thrown, 3, false},
            {5, words("Knife"), ArmKind::hand, -1, false}};
}
float carriedTall(size_t rows) { return kArPad * 2 + kArRow * static_cast<float>(std::max<size_t>(rows, 1)); }
void carriedBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_CARRIED);
    w = kArW * s, h = carriedTall(g_open || g_arms.empty() ? 5 : std::min<size_t>(g_arms.size(), kArMost)) * s;
    standAt(W_CARRIED, w, h, x, y);
}
void drawCarried(bool preview) {
    if (!preview && (!g_carriedWidget || !moreMayShow())) return;
    if (!preview) carriedRead();
    const bool foot = preview || !carNow().valid();
    const bool want = preview || (foot && !g_arms.empty() && (g_carriedWidget == 2 || GetTickCount64() < g_armsUntil));
    if (!appear(W_CARRIED, want)) return;
    if (!preview) {
        stirOn(W_CARRIED, W_CARRIED, static_cast<double>(g_wp.key), 0.5);
        if (g_arms.empty()) return;
    }
    // Sorted and cut anew only when a weapon, its rounds or the one in your hand changed: before, the list was copied and sorted in every frame.
    static std::vector<vhmore::Arm> rows;
    static uint64_t rowsOf = 0;
    static int more = 0;
    uint64_t of = 0x9E3779B97F4A7C15ull + g_arms.size();
    for (const vhmore::Arm& a : g_arms) of = (of ^ (uint64_t{a.key} << 24) ^ (static_cast<uint64_t>(a.rounds + 1) << 1) ^ (a.held ? 1u : 0u)) * 0x100000001B3ull;
    if (preview || of != rowsOf) rows = vhmore::armRows(preview ? carriedSample() : g_arms, kArMost, &more), rowsOf = preview ? 0 : of;
    float x, y, w, h;
    carriedBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_CARRIED), W_CARRIED);
    w = kArW, h = carriedTall(rows.size() + (more > 0));
    moreCard(x, y, w, h, 0);
    const float in = 0.0075f, right = x + w - in;
    float ry = y + kArPad;
    for (const vhmore::Arm& a : rows) {
        const bool none = a.rounds == 0;
        if (modern()) {
            md::arm(x, ry, w, a.name, a.rounds >= 0 ? (a.kind == vhmore::ArmKind::thrown ? "\xC3\x97 " : "") + std::to_string(a.rounds) : std::string(), a.held, none);
            ry += kArRow;
            continue;
        }
        if (a.held) {  // the one in your hand lies on a lighter strip, with a mark in the widget's colour
            wRound(x + 0.0035f, ry + 0.0006f, w - 0.0070f, kArRow - 0.0012f, 0.0060f, styleColour(pale() ? 0xFFFFFF38 : 0xFFFFFF1E));
            if (pulse()) pRound(x + 0.0050f, ry + 0.0045f, 0.0014f, kArRow - 0.0090f, 0.0012f, kPulsePink, kPulseOrange, false);
            else wRect(x + 0.0050f, ry + 0.0045f, 0.0013f, kArRow - 0.0090f, kMintC);
        }
        const std::string n = a.rounds >= 0 ? (a.kind == vhmore::ArmKind::thrown ? "\xC3\x97 " : "") + std::to_string(a.rounds) : std::string();
        const uint32_t c = none ? kRedC : a.held ? kInk : 0xC9D1DBFF;
        wPlain(a.name, x + in + 0.0020f, ry + 0.0028f, 0.0130f, a.held ? kInk : 0xC9D1DBFF, 0, w - 2 * in - 0.0020f - 0.0280f);
        if (!n.empty()) wPlain(n, right, ry + 0.0028f, 0.0130f, c, 2);
        ry += kArRow;
    }
    if (more > 0) wPlain("+ " + std::to_string(more), x + in + 0.0020f, ry + 0.0035f, 0.0115f, kQuiet, 0);
}

// ---- Clock ------------------------------------------------------------------------------------------------------------
struct ClockState { int hours = 14, minutes = 32, day = 2, ownHours = 21, ownMinutes = 4; } g_cl;
void clockRead() {
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - at < 500) return;
    at = now;
    g_cl.hours = std::clamp(CLOCK::GET_CLOCK_HOURS(), 0, 23), g_cl.minutes = std::clamp(CLOCK::GET_CLOCK_MINUTES(), 0, 59);
    g_cl.day = CLOCK::GET_CLOCK_DAY_OF_WEEK();
    SYSTEMTIME t{};
    GetLocalTime(&t);
    g_cl.ownHours = t.wHour, g_cl.ownMinutes = t.wMinute;
}
void clockBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_CLOCK);
    w = kClW * s, h = kClH * s;
    standAt(W_CLOCK, w, h, x, y);
}
void drawClock(bool preview) {
    if (!preview && (!g_clockWidget || !moreMayShow())) return;
    if (!preview) clockRead();
    if (!appear(W_CLOCK, true)) return;
    const ClockState st = preview ? ClockState{} : g_cl;
    if (!preview) stirOn(W_CLOCK, W_CLOCK, st.hours, 0.5);
    float x, y, w, h;
    clockBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_CLOCK), W_CLOCK);
    w = kClW, h = kClH;
    const vhmore::DayPlace day = vhmore::dayPlace(st.hours, st.minutes);
    static const char* const kDays[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    const bool own = preview || g_clockWidget == 2;
    if (modern()) {
        char time[8], here[8];
        snprintf(time, sizeof time, "%02d:%02d", st.hours, st.minutes), snprintf(here, sizeof here, "%02d:%02d", st.ownHours, st.ownMinutes);
        return md::clock(x, y, w, h, time, st.day >= 0 && st.day < 7 ? kDays[st.day] : nullptr, own ? here : "", day.day, day.share);
    }
    moreCard(x, y, w, h, 0);
    const uint32_t light = day.day ? kAmberC : 0xB8BEE8FF;
    const float in = 0.0075f, s = 0.0190f, ix = x + in, iy = y + 0.0070f;
    if (day.day) {  // the sun with eight rays, or the moon
        const float cx = ix + s * 9.f / 32.f, cy = iy + s / 2;
        wRound(cx - s * 9.f / 64.f, cy - s / 4, s * 9.f / 32.f, s / 2, s / 4, styleColour(light));
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * 0.7853982f, ca = std::cos(a), sa = std::sin(a);
            unitShape({0.5f + ca * 0.34f - sa * 0.04f, 0.5f + sa * 0.34f + ca * 0.04f, 0.5f + ca * 0.49f - sa * 0.03f, 0.5f + sa * 0.49f + ca * 0.03f, 0.5f + ca * 0.49f + sa * 0.03f, 0.5f + sa * 0.49f - ca * 0.03f,
                       0.5f + ca * 0.34f + sa * 0.04f, 0.5f + sa * 0.34f - ca * 0.04f}, ix, iy, s, light);
        }
    } else modMeterIcon(vhmeter::Sleep, ix, iy, s, light);
    char b[24];
    snprintf(b, sizeof b, "%02d:%02d", st.hours, st.minutes);
    wPlain(b, ix + s * 9.f / 16.f + 0.0055f, y + 0.0035f, 0.0235f, kInk, 0);
    const float right = x + w - in;
    const float beside = vhwords::roomBeside(right - ix - s * 9.f / 16.f - 0.0055f, "00:00", 0.0235f);
    if (st.day >= 0 && st.day < 7) wBeside(kDays[st.day], right, y + (own ? 0.0045f : 0.0105f), 0.0120f, own ? 0xC9D1DBFF : kQuiet, 2, beside);
    if (own) {
        snprintf(b, sizeof b, "%02d:%02d", st.ownHours, st.ownMinutes);
        wPlain(vhwords::before(words("Real"), b, 0.0110f, beside), right, y + 0.0185f, 0.0110f, kQuiet, 2);
    }
    wRect(ix, y + h - 0.0065f, w - 2 * in, 0.0022f, trackColour());  // how far the day or the night has come
    wRect(ix, y + h - 0.0065f, (w - 2 * in) * day.share, 0.0022f, pulse() ? (day.day ? kPulseOrange : kPulseViolet) : light);
}

// ---- Finds ------------------------------------------------------------------------------------------------------------
vhmore::NewsList g_news;
void findsRead() {
    namespace goods = vinco::goods;
    static ULONGLONG next = 0, last = 0;
    static vhmore::Counts before;
    static bool known = false;
    static uint32_t bagOf = 0;
    static int body = -2, logs = 0;
    const ULONGLONG now = GetTickCount64();
    g_news.tick(now);
    if (now < next) return;
    next = now + 2000;
    if (now - last > 12000) known = false;  // a menu, a film or a load lay in between: what is there now is where we start
    last = now;
    if (goods::state() != goods::State::ready || !goods::wordsAreThere()) return;
    LARGE_INTEGER from, to, rate;
    QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&from);
    const vinco::ledger::Access access = vinco::ledger::open("Items");
    if (!access.ok) return void(known = false);
    const vinco::Bag bag = vinco::Bag::read(access.inv);
    if (!bag.ok()) return void(known = false);
    vhmore::Counts is;
    for (const vinco::Bag::Thing& t : bag.all()) {
        if (!t.goods || t.count <= 0) continue;
        const goods::Good* const g = goods::find(t.goods);
        // What a player carries: the groups of the page "Give items" and guns. Money has its own widget, clothes and parts are no finds.
        if (g && g->named && (g->group != goods::Group::none || g->cls == goods::cls::weapon)) is[t.goods] += t.count;
    }
    QueryPerformanceCounter(&to);
    const double took = static_cast<double>(to.QuadPart - from.QuadPart) * 1000.0 / static_cast<double>(rate.QuadPart);
    next = now + vhmore::nextLook(took);
    const int who = bodyWho();
    if (known && access.id == bagOf && who == body) {
        bool other = false;
        for (const vhmore::Change& c : vhmore::changesOf(before, is, 8, &other)) {
            if (c.by > 0 || g_findsWidget == 2) g_news.add(now, c), stir(W_FINDS);
            if (logs < 40) ++logs, logLine(("VINCO: finds widget: " + std::string(c.by > 0 ? "+" : "") + std::to_string(c.by) + " " + goods::name(c.goods)).c_str());
        }
        if (other) logLine("VINCO: finds widget: too much changed at once, that is another bag");
    } else {
        char b[160];
        snprintf(b, sizeof b, "VINCO: finds widget: the bag holds %zu kinds of things (%zu entries), read in %.2f ms", is.size(), bag.all().size(), took);
        if (logs < 40) ++logs, logLine(b);
        g_news.clear();
    }
    before.swap(is), known = true, bagOf = access.id, body = who;
}
void findsBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(W_FINDS);
    const size_t rows = g_open ? kFiMost : std::clamp<size_t>(g_news.all().size(), 1, kFiMost);
    w = kFiW * s, h = (kFiPad * 2 + kFiRow * static_cast<float>(rows)) * s;
    standAt(W_FINDS, w, h, x, y);
}
void drawFinds(bool preview) {
    if (!preview && (!g_findsWidget || !moreMayShow())) return;
    if (!preview) findsRead();
    struct Row { std::string name; int64_t by; float in; };
    static std::vector<Row> kept;
    std::vector<Row> rows;
    if (preview) rows = {{words("Burger"), 2, 0.f}, {words("First aid kit"), 1, 0.f}, {words("Fishing bait"), -1, 0.f}};
    else
        for (const vhmore::News& n : g_news.all()) {
            if (rows.size() >= kFiMost) break;
            const std::string name = vinco::goods::wordsFor(n.goods);
            rows.push_back({name.empty() ? words("Something new") : name, n.by, after(n.last, 420.f)});
        }
    const bool want = !rows.empty();
    if (!appear(W_FINDS, want)) return;
    if (!preview) {
        if (want) kept = rows;
        else rows = kept;
    }
    if (rows.empty()) return;
    float x, y, w, h;
    findsBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(W_FINDS), W_FINDS);
    w = kFiW, h = kFiPad * 2 + kFiRow * static_cast<float>(rows.size());
    modern() ? md::card(x, y, w, h) : moreCard(x, y, w, h, rows.front().by > 0 ? kMintC : kAmberC);
    const float in = 0.0085f;
    float ry = y + kFiPad;
    for (const Row& r : rows) {
        const uint32_t c = r.by > 0 ? kMintC : kAmberC;
        const float slide = 0.0060f * r.in;
        const std::string count = (r.by > 0 ? "+" : "") + vhmore::grouped(static_cast<long>(std::clamp<int64_t>(r.by, -999999999, 999999999)));
        if (modern()) {
            md::find(x, ry, w, count, r.name, r.by > 0, r.in);
            ry += kFiRow;
            continue;
        }
        const float column = std::max(0.0260f, vhlaunchui::textWidth(count.c_str(), 0.0155f) + 0.0060f);  // the names begin in one line, unless a number needs more
        wPlain(count, x + in + slide, ry + 0.0032f, 0.0155f * (1.f + 0.12f * r.in), c, 0);
        wPlain(r.name, x + in + column + slide, ry + 0.0042f, 0.0135f, blend(kInk, c, r.in), 0, w - 2 * in - column);
        if (&r != &rows.back()) wRect(x + in, ry + kFiRow - 0.0006f, w - 2 * in, 0.0009f, trackColour());
        ry += kFiRow;
    }
}

// ---- Hit marker --------------------------------------------------------------------------------------------------------
int g_hitsSeen = 0, g_downsSeen = 0;  // for the release test
ULONGLONG g_hitAt = 0;                // when the last one was, and whether it was the end
bool g_hitDown = false;
void hitCross(float cx, float cy, bool down, float strength) {
    const float px = 1.f / 1080.f, ax = 9.f / 16.f, near_ = (down ? 9.f : 7.f) + 3.f * (1.f - strength), far_ = near_ + (down ? 11.f : 8.f);
    const uint32_t c = fade(down ? 0xFF4A4AFF : 0xF5F7FAFF, strength), edge = fade(0x000000A0, strength);
    for (const bool shadow : {true, false}) {
        const float t = shadow ? 2.2f : 1.1f, a = near_ - (shadow ? 1.f : 0.f), b = far_ + (shadow ? 1.f : 0.f);
        for (const float sx : {-1.f, 1.f})
            for (const float sy : {-1.f, 1.f}) {  // a thin stroke along the diagonal
                const float k = 0.7071068f, dx = sx * k, dy = sy * k, nx = -dy * t, ny = dx * t;
                const float p[8] = {cx + (dx * a + nx) * px * ax, cy + (dy * a + ny) * px, cx + (dx * b + nx) * px * ax, cy + (dy * b + ny) * px,
                                    cx + (dx * b - nx) * px * ax, cy + (dy * b - ny) * px, cx + (dx * a - nx) * px * ax, cy + (dy * a - ny) * px};
                vinco::draw::polygon(p, 4, shadow ? edge : c);
            }
    }
}
void drawHitMark() {
    if (!g_hitMark || g_open || (g_hitMark == 1 && (!g_hideGameHud || g_gameHudUp)) || screen() || !playing()) return;
    static ULONGLONG at = 0, aimAt = 0;
    static Entity target;
    static vhmore::HitWatch watch;
    const ULONGLONG now = GetTickCount64();
    if (now - at >= 50) {
        at = now;
        if (const Entity e = aimedAt(); e.valid() && ENTITY::IS_ENTITY_A_PED(e)) target = e, aimAt = now;
        else if (now - aimAt > 800) target = {};
        if (target.valid() && !ENTITY::DOES_ENTITY_EXIST(target)) target = {};
        const uint64_t id = target.valid() ? (target.a ^ (target.b * 0x9E3779B97F4A7C15ull)) | 1u : 0;
        const vhmore::Hit hit = watch.feed(id, id ? ENTITY::GET_ENTITY_HEALTH(target) : 0, id && ENTITY::IS_ENTITY_DEAD(target),
                                           [] { return ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(target, me(), TRUE, TRUE) != FALSE; });
        if (hit != vhmore::Hit::none) {
            g_hitAt = now, g_hitDown = hit == vhmore::Hit::down;
            ++(g_hitDown ? g_downsSeen : g_hitsSeen);
            static int logs = 0;
            if (logs < 10) ++logs, logLine(g_hitDown ? "VINCO: hit marker: down" : "VINCO: hit marker: a hit");
        }
    }
    const float most = g_hitDown ? 480.f : 260.f, gone = g_hitAt ? static_cast<float>(GetTickCount64() - g_hitAt) : most;
    if (gone < most) hitCross(0.5f, 0.5f, g_hitDown, g_motion ? 1.f - (gone / most) * (gone / most) : 1.f);
}

// ---- All of them -------------------------------------------------------------------------------------------------------
bool moreChosen(int i) {
    const int on[] = {g_flightWidget, g_actionWidget, g_cabinWidget, g_carriedWidget, g_clockWidget, g_findsWidget};
    return i >= kFirstMore && i <= W_FINDS && on[i - kFirstMore] != 0;
}
void moreBox(int i, float& x, float& y, float& w, float& h) {
    static constexpr void (*const kBoxes[])(float&, float&, float&, float&) = {flightBox, actionBox, cabinBox, carriedBox, clockBox, findsBox};
    if (i < kFirstMore || i > W_FINDS) return void(x = y = w = h = 0.f);
    kBoxes[i - kFirstMore](x, y, w, h);
}
void drawMore(bool preview) {
    static constexpr void (*const kDraws[])(bool) = {drawFlight, drawAction, drawCabin, drawCarried, drawClock, drawFinds};
    for (int i = kFirstMore; i <= W_FINDS; ++i)
        if (preview ? widgetOn(i) : moreChosen(i)) kDraws[i - kFirstMore](preview);
    if (!preview) drawHitMark();
}
// How high a widget can get: what stands above or below it keeps that free, so nothing jumps when a line comes.
float roomOf(int i) {
    const float s = widgetScale(i);
    if (i == W_MONEY) return (kMoH + kMoLoot) * s;
    if (i == W_CARRIED) return carriedTall(kArMost) * s;
    if (i == W_FINDS) return (kFiPad * 2 + kFiRow * static_cast<float>(kFiMost)) * s;
    if (i == W_CABIN) return cabinTall(cabinSample()) * s;
    if (i != vhlayout::STATUS || !g_status) return 0.f;
    float x, y, w, h;
    statusBox(false, x, y, w, h);
    return h;
}
void moreRows() {  // on ME > View, beside the others
    auto& rows = g_book.sheets[MISC_P].rows;
    size_t at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].caption == "Clock widget") return;  // already there
        if (rows[i].caption == "Rear-view widget") at = i;
    }
    std::vector<MenuRow> add;
    add.push_back(oneOf("Clock widget", &g_clockWidget, {"Off", "The game's time", "The game's time and yours"}).explain(
        "The time and the day in the game, with a line for how far the day or the night has come. With yours: the clock of your computer as well, "
        "so you know how late it really is. In testing."));
    add.push_back(oneOf("Finds widget", &g_findsWidget, {"Off", "What you get", "What comes and goes"}).explain(
        "What came into your bag, for a few seconds and by the game's own names: food, things you find, tools, guns. With what goes as well: what "
        "you ate, sold or gave away. Money has its own widget. Looks into your bag every two seconds and changes nothing. In testing."));
    add.push_back(oneOf("Carried weapons widget", &g_carriedWidget, {"Off", "When you change weapons", "Always on foot"}).explain(
        "The weapons you have with you and their rounds, the one in your hand marked: the weapon wheel in short. Thrown weapons show how many "
        "are left, an empty gun is red. When you change weapons: for four seconds. In testing."));
    add.push_back(oneOf("Swim, climb and fall widget", &g_actionWidget, {"Off", "On"}).explain(
        "Appears only when you need it. Under water: the air you have left. Swimming and climbing: your stamina, unless the Status widget shows it. Falling, in free fall and "
        "under a parachute: your height and how fast you go down. The air is the game's own number where it gives one; else it is counted "
        "from 30 seconds, and from what was measured once it started to hurt. In testing."));
    add.push_back(oneOf("Flight and boat widget", &g_flightWidget, {"Off", "On"}).explain(
        "At the controls of an aircraft: the horizon, your height, how fast you climb or sink, heading, landing gear, engine and hull, and a "
        "warning when the ground comes too fast. In a boat: how it lies in the water, heading and the depth under it. Not while somebody else "
        "steers. In testing."));
    add.push_back(oneOf("Cabin widget", &g_cabinWidget, {"Off", "When something changes", "Always in a vehicle"}).explain(
        "Who sits where in your vehicle, what the radio plays (unless the Radio widget is on) and what you tow. The name of the song or the station is shown where the game "
        "has words for it, else only that the radio is on. When something changes: for six seconds. In testing."));
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), add.begin(), add.end());
    at = rows.size();
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].caption == "Crosshair size") at = i + 1;
    rows.insert(rows.begin() + static_cast<std::ptrdiff_t>(at), oneOf("Hit marker", &g_hitMark, {"Off", "While the game's HUD is hidden", "Always"}).explain(
        "A small cross in the middle of the screen when your shot hit the person you aim at, larger and red when they go down. It looks at the "
        "health of the one you aim at, so a hit without aiming is not marked. Hide all widgets does not touch it. In testing."));
}

// ---- what is shown when (hud_scene.h) ----
const int kSceneFlight = vhscene::add({"flight", 84, 2, false, false, {1, 2, 0, 2, 2, 0}, "00022222222212", W_FLIGHT});
const int kSceneAction = vhscene::add({"action", 93, 1, false, false, {2, 0, 0, 2, 2, 2}, "00012222222222", W_ACTION});
const int kSceneCabin = vhscene::add({"cabin", 28, 1, true, false, {0, 2, 2, 1, 1, 0}, "00000000101112", W_CABIN});
const int kSceneCarried = vhscene::add({"carried", 60, 2, false, false, {2, 0, 0, 0, 0, 0}, "00002200012212", W_CARRIED});
const int kSceneClock = vhscene::add({"clock", 22, 1, true, true, {2, 1, 2, 1, 1, 0}, "00000010011112", W_CLOCK});
const int kSceneFinds = vhscene::add({"finds", 48, 1, false, false, {2, 2, 2, 1, 2, 2}, "00011110121222", W_FINDS});
const int kSceneMinimap = vhscene::add({"minimap", 72, 2, false, true, {2, 2, 1, 2, 2, 0}, "00011220122212", W_MINIMAP});
const int kSceneRadio = vhscene::add({"radio", 32, 1, true, false, {2, 2, 2, 2, 2, 1}, "00000000012122", W_RADIO});
void moreNeeds(uint64_t& need, uint64_t& urgent) {
    using vhscene::bit;
    const ULONGLONG now = GetTickCount64();
    // Swimming and climbing are about stamina, and the status has that while it is on (homes): then it is the one that matters now.
    const bool effort = g_ac.act == vhmore::Act::swim || g_ac.act == vhmore::Act::climb;
    if (g_actionWidget && g_ac.act != vhmore::Act::none) need |= effort && !homes().staminaInAction ? bit(vhscene::STATUS_) : bit(kSceneAction);
    if (g_ac.act == vhmore::Act::dive && g_ac.air < 0.25f) urgent |= bit(kSceneAction);
    if (vhmore::dangerOf(g_fl.craft, g_fl.height, g_fl.climb) != vhmore::Danger::none) need |= bit(kSceneFlight), urgent |= bit(kSceneFlight);
    if (now < g_caUntil) need |= bit(kSceneCabin);
    if (now < g_armsUntil) need |= bit(kSceneCarried);
    if (!g_news.all().empty()) need |= bit(kSceneFinds);
    if (g_ra.card.up(now)) need |= bit(kSceneRadio);
}
