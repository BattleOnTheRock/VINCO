// Release test, word "airtemperature" (question 577): can the warmth of the air be set? The game keeps its degrees among the values of the picture and
// lays one filter of a script over them. Two of its own filters carry -5 and 35 degrees (air_core.h), so they are laid on and the degrees are read back;
// the pictures show breath, sweat, the street, and our snow cover while it is weighed with the real degrees. The one filter slot is only borrowed: when it
// is taken, or a row of the menu wants it, nothing is done; when somebody else takes it in the middle, his filter stays and the test ends.
// It reads four values of the game by address, on the known build only, and is only run when it is asked for by name. Included after snow_map_probe.inc.
namespace vhrt {
constexpr uint32_t kAirNow = 0x506F4AC, kAirSnow = 0x3A0797A, kAirSnowSlot = 0x3A0796B, kAirSnowShare = 0x3A079AB, kAirStrength = 0x0498219;  // game/image, kLinks
struct AirTest {
    bool on = false, lent = false, snow = false;
    vinco::air::Loan loan;
    vinco::air::Seen seen{NAN, NAN, NAN, NAN, NAN};
    float strengthBefore = 1.f, snowCold = NAN, snowWarm = NAN;
    std::string broke;  // why the rest is left out
    Vector3 from{};
    float way = 0.f;
} g_air;
int airSlot() { return GRAPHICS::GET_TIMECYCLE_MODIFIER_INDEX(); }
template <class T>
bool airRead(uint32_t id, T& out, uint64_t further = 0) {
    const uint64_t at = vinco::image::reach(id);
    return at && vinco::image::read(at + further, out);
}
float airValue(uint32_t id) {
    float v = NAN;
    return airRead(id, v) ? v : NAN;
}
float airForSnow() {  // the game keeps two, one is being written
    int32_t which = -1;
    float v = NAN;
    return airRead(kAirSnowSlot, which) && (which == 0 || which == 1) && airRead(kAirSnow, v, which * 4ull) ? v : NAN;
}
std::string airWhyNot() {
    if (!vinco::image::known()) return "only for game build 1794606036";
    for (const uint32_t id : {kAirNow, kAirSnow, kAirSnowSlot, kAirSnowShare, kAirStrength})
        if (!vinco::image::reach(id)) return "the code of the air is not where 1.0.2.1 has it";
    if (!vinco::air::sensible(airValue(kAirNow))) return "what stands there is no temperature";
    if (const float s = airValue(kAirStrength); !(s >= 0.f && s <= 10.f)) return "the strength of the filter cannot be read";
    if (g_labs.nightVision) return "the night vision has the filter slot";
    if (g_visionMode) return "a vision filter of the menu has the slot";
    if (g_rain) return "the row Rain has the filter slot";
    if (g_noScreenEffects) return "the row \"Vignette and screen effects off\" would take the filter off";
    if (const int is = airSlot(); !vinco::air::Loan::may(is)) return fmt("another part has the filter slot, the game calls it %d (Body feedback, a scene of the game?)", is);
    return {};
}
void airFilterBack() {
    AirTest& a = g_air;
    if (!std::exchange(a.lent, false)) return;
    const int is = airSlot();
    if (!a.loan.giveBack(is)) return line(fmt("air: the filter slot is not ours any more (%d), it stays as it is", is));
    GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(a.strengthBefore);
    line(fmt("air: the filter is off, the slot says %d as before, strength %.2f again", airSlot(), a.strengthBefore));
}
void airEnd() {  // however the run ends
    if (!g_air.on) return;
    g_air.on = false;
    handHolds(0);
    airFilterBack();
    if (std::exchange(g_air.snow, false)) putBack(kSnowGround), vinco::snow::look(vinco::snow::rowsLook());
    topicCamOff(), skyBack();
}
// Lays a filter on, or changes the strength of the one that is on (null), and reads at the seconds given. `keep` gets the last reading. Meanwhile you
// stand, run (the real keys, a task only walks) or, for the snow, walk to and fro.
enum AirDo { airStands, airRuns, airWalks };
void addAirState(const char* name, const vinco::air::Filter* filter, float strength, std::vector<int> seconds, float vinco::air::Seen::*keep, AirDo what = airStands) {
    add(std::string("air: ") + name, seconds.back() * 1000ull + 3000, [=](ULONGLONG t) {
        static size_t at = 0;
        static float lo = 0.f, hi = 0.f, sum = 0.f;
        static int n = 0;
        static ULONGLONG moved = 0;
        AirTest& a = g_air;
        if (!a.on || !a.broke.empty()) return true;
        if (t == 0) {
            at = 0, n = 0, moved = 0;
            CLOCK::SET_CLOCK_TIME(16, 0, 0, FALSE);  // the weather's own degrees go with the hour: every state has the same one
            if (filter) {
                const int before = airSlot();
                if (!a.lent && !vinco::air::Loan::may(before)) return a.broke = fmt("somebody took the filter slot first (%d)", before), true;
                line(fmt("air: %s now, strength %.2f", filter->name, strength));  // in the log before it happens
                GRAPHICS::_0xDF6B189FEBC2F881(static_cast<int>(joaat(filter->name)));
                a.loan.asked(before, clockNow()), a.lent = true;
            }
            if (a.lent) GRAPHICS::SET_TIMECYCLE_MODIFIER_STRENGTH(strength);
        }
        if (a.lent)
            if (const int is = airSlot(); a.loan.look(is, clockNow()) == vinco::air::Loan::lost)
                return handHolds(0), a.broke = fmt("the filter slot is not ours any more, or the game did not take the filter (%d)", is), true;
        if (what == airRuns) {
            if (t >= moved) moved = t + 3000, standAt(me(), a.from, a.way);  // it stays the same stretch of road
            handHolds(4);
        }
        if (what == airWalks && t >= moved && t < 6000) {
            moved = t + 3000;
            TASK::TASK_GO_TO_COORD_ANY_MEANS(me(), (t / 3000) % 2 ? a.from : along(a.from, a.way, 3.f), 1.5f, Entity{}, FALSE, 0, -1.f);
        }
        const ULONGLONG mark = seconds[at] * 1000ull;
        if (t + 500 >= mark) {  // half a second of pictures: the value is made anew in each, and one look could meet it half done
            const float v = airValue(kAirNow);
            if (!vinco::air::sensible(v)) return handHolds(0), a.broke = "the degrees cannot be read any more", true;
            lo = n ? std::min(lo, v) : v, hi = n ? std::max(hi, v) : v, sum += v, ++n;
        }
        if (t < mark || !n) return false;
        const float mean = std::exchange(sum, 0.f) / static_cast<float>(std::exchange(n, 0));
        if (keep) a.seen.*keep = mean;
        line(fmt("air: %s after %d s: %.2f degrees (%.2f to %.2f), for the snow %.2f, share of the snow %.2f, slot %d", name, seconds[at], mean, lo, hi, airForSnow(), airValue(kAirSnowShare), airSlot()));
        if (++at < seconds.size()) return false;
        if (what == airRuns) handHolds(0);
        if (what != airStands) TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE);
        return true;
    });
}
bool airGoesOn() { return g_air.on && g_air.broke.empty(); }
void addAirFace(const std::string& name, int pictures) {  // breath comes and goes: more than one moment
    once("air: the camera, the face", [] { if (airGoesOn()) lookFrom(here(), ENTITY::GET_ENTITY_HEADING(me()) + 0.35f, 1.3f, 0.65f, 0.62f, 24.f, 0.4f); });
    wait(400, "air: the camera");
    for (int i = 1; i <= pictures; ++i) shot("air-" + name + "-face-" + std::to_string(i), airGoesOn);
    once("air: the camera goes", topicCamOff);
}
void addAirStreet(const std::string& name) {  // always from the same spot
    once("air: the camera, the street", [] { if (airGoesOn()) lookFrom(g_air.from, g_air.way + 2.6f, 9.f, 2.6f, 0.5f, 60.f); });
    wait(400, "air: the camera");
    shot("air-" + name + "-street", airGoesOn);
    once("air: the camera goes", topicCamOff);
}
void addAir() {
    using vinco::air::Seen;
    if (rehearsal()) return once("air", [] { result(SKIP, "Warmth of the air", "only in the game"), g_menuHow = "skipped"; });
    once("air: ready", [] {
        g_air = {};
        setMenuOpen(false);
        if (const std::string why = airWhyNot(); !why.empty()) return g_air.broke = why, result(SKIP, "Warmth of the air", why);
        AirTest& a = g_air;
        a.on = true, a.from = here(), a.way = ENTITY::GET_ENTITY_HEADING(me()), a.strengthBefore = airValue(kAirStrength);
        line(fmt("air: before anything %.2f degrees, for the snow %.2f, slot %d, strength %.2f", airValue(kAirNow), airForSnow(), airSlot(), a.strengthBefore));
        skyKeep(), CLOCK::SET_CLOCK_TIME(16, 0, 0, FALSE);
        g_wish.nature.skyStays = true, g_wish.nature.sky = 1, setWeather(1);
    });
    addAirState("without", nullptr, 0.f, {5}, &Seen::start);
    addAirFace("without", 1), addAirStreet("without");
    addAirState("freezing", &vinco::air::kFreezing, 1.f, {1, 5, 20}, &Seen::cold);
    addAirFace("freezing", 3), addAirStreet("freezing");
    addAirState("freezing at half", nullptr, 0.5f, {4}, &Seen::half);
    // Our cover, but weighed with the real degrees as the game would do it: there in the frost, and gone as soon as the filter has no strength?
    once("air: the snow", [] {
        if (!airGoesOn()) return;
        if (const std::string why = vinco::snow::whyNot(); !why.empty() || vhx::g_snowGround) return line("air: the snow is left out: " + (why.empty() ? std::string("the row is on already") : why));
        vinco::snow::Look l;
        l.byWarmth = true;
        g_air.snow = true, vinco::snow::look(l), press(kSnowGround, 2);
    });
    addAirState("snow in the frost", nullptr, 1.f, {8}, nullptr, airWalks);
    once("air: the snow in the frost", [] {
        if (airGoesOn() && g_air.snow) g_air.snowCold = airValue(kAirSnowShare), line("air: snow in the frost: " + vinco::snow::status());
    });
    addAirStreet("snow-frost");
    addAirState("snow in the warmth", nullptr, 0.f, {1, 3}, nullptr);
    once("air: the snow in the warmth", [] {
        if (airGoesOn() && g_air.snow) g_air.snowWarm = airValue(kAirSnowShare), line("air: snow in the warmth: " + vinco::snow::status());
    });
    addAirStreet("snow-warm");
    once("air: the snow goes", [] { if (std::exchange(g_air.snow, false)) putBack(kSnowGround), vinco::snow::look(vinco::snow::rowsLook()); });
    addAirState("very hot, running", &vinco::air::kVeryHot, 1.f, {1, 5, 20}, &Seen::hot, airRuns);
    addAirFace("very-hot", 1);
    once("air: the filter goes", [] { if (g_air.on) airFilterBack(); });
    addAirState("without again", nullptr, 0.f, {1, 4}, &Seen::end);
    addAirFace("without-again", 1);
    once("air: end", [] {
        const AirTest a = g_air;
        airEnd();
        const int nr = g_round.now ? g_round.now : 577;
        if (!a.on) return line(fmt("measure: M%d open not touched: ", nr) + a.broke), void(g_menuHow = "skipped");
        const vinco::air::Verdict v = vinco::air::judge(a.seen);
        const std::string all = std::string(v.why) + fmt("; degrees: start %.1f, freezing %.1f, half %.1f (expected %.1f), very hot %.1f, end %.1f; share of the snow in the frost %.2f, in the warmth %.2f (by its own numbers %.2f)", a.seen.start, a.seen.cold,
                                                         a.seen.half, vinco::air::mixed(a.seen.start, vinco::air::kFreezing.degrees, 0.5f), a.seen.hot, a.seen.end, a.snowCold, a.snowWarm, vinco::air::snowShare(a.seen.start)) +
                                (a.broke.empty() ? "" : "; broken off: " + a.broke);
        const std::string answer = a.broke.empty() ? v.answer : "open";
        result(answer == "yes" ? PASS : LOOK, "Warmth of the air", all);  // a "no" is an answer of the game, not a fault
        line(fmt("measure: M%d ", nr) + answer + " " + all);
        g_menuHow = answer == "open" ? "unclear" : "answered";
    });
}
}  // namespace vhrt
