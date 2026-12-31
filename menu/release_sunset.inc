// Release test, part "sunset" (2026-12-26): "Longer sunsets" with x5 on a quiet road. The hours the game gives for sunset and sunrise are read, and
// the sky is taken a quarter of an hour before and half an hour after the one it calls sunset. Then the clock is put to six minutes before the
// time the row begins, and every minute of the game is timed: before it, in it, after it (the clock is put shortly before its end), and switched
// off in the middle. Every minute must follow the one before it. Included by release_test.inc after release_hazards.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct SunsetTest { bool on = false; int own = 0, good = 0, bad = 0, jumps = 0; float dusk = 0.f, dawn = 0.f; double real = 0; } g_sunsetTest;
const char* const kSunsetRow = "Time & weather" VH_IN "Longer sunsets";
const char* const kSunriseRow = "Time & weather" VH_IN "Longer sunrises too";
const char* const kSunsetStands = "Time & weather" VH_IN "Stop the clock";
const char* const kSunsetPc = "Time & weather" VH_IN "Same time as your PC";
void sunsetEnd() {  // however the run ends
    if (!g_sunsetTest.on) return;
    g_sunsetTest.on = false;
    for (const char* row : {kSunsetRow, kSunriseRow, kSunsetStands, kSunsetPc}) putBack(row);
    if (vhx::g_sunset.before() && CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE() == vhx::g_sunset.ours()) CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(vhx::g_sunset.before()), vhx::g_sunset.forget();
    skyBack();
}
int clockMinute() { return CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES(); }
void clockTo(int minute) {
    minute = (minute % 1440 + 1440) % 1440;
    CLOCK::SET_CLOCK_TIME(minute / 60, minute % 60, 0, FALSE);
}
// Times whole minutes of the game for so long. slower: how many times as long as its own they have to take.
void addMinutes(const char* name, std::function<void()> first, ULONGLONG ms, int slower) {
    static int last = 0, seen = 0, jumps = 0;
    static ULONGLONG from = 0, to = 0;
    add(std::string("sunset: ") + name, ms + 3000, [name, first, ms, slower](ULONGLONG t) {
        if (t == 0) first(), seen = 0, jumps = 0, from = to = 0;
        if (t < 1200) return last = clockMinute(), false;  // the row looks four times a second
        if (const int now = clockMinute(); now != last) {
            const int step = (now - last + 1440) % 1440;
            jumps += step != 1, last = now, to = clockNow();
            if (from) ++seen; else from = to;  // the first change only begins the count
        }
        if (t < ms) return false;
        const int pace = CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE(), wants = g_sunsetTest.own * slower;
        const double each = seen ? static_cast<double>(to - from) / seen : 0.0;
        // How long a minute really is at the game's own pace: the first look measures it (7141 ms where the game says 5000, on 2026-12-26).
        const bool measures = g_sunsetTest.real <= 0 && slower == 1 && seen >= 3;
        if (measures) g_sunsetTest.real = each;
        const double should = g_sunsetTest.real * slower;
        const bool known = seen > 0 && should > 0, good = pace == wants && !jumps && (!known || std::fabs(each - should) < should * 0.25);
        g_sunsetTest.jumps += jumps, ++(good ? g_sunsetTest.good : g_sunsetTest.bad);
        result(good ? known ? PASS : LOOK : FAIL, std::string("Longer sunsets: ") + name, fmt("the game says %d ms a minute, expected %d; timed %.0f ms over %d minutes; %d jumps; it is %02d:%02d", pace, wants, each, seen, jumps, last / 60, last % 60));
        return true;
    });
}
void addSunset() {
    if (rehearsal()) return once("sunset", [] { result(SKIP, "Longer sunsets", "only in the game"); });
    quietPlace();
    once("sunset: begin", [] {
        g_sunsetTest = {}, g_sunsetTest.on = true, setMenuOpen(false), skyKeep();
        for (const char* row : {kSunsetRow, kSunriseRow, kSunsetStands, kSunsetPc}) press(row, 0);
    });
    wait(1000);
    once("sunset: what the game says", [] {
        SunsetTest& s = g_sunsetTest;
        s.own = CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE(), s.dusk = GRAPHICS::VINCO_GET_SUNSET_HOUR(), s.dawn = GRAPHICS::_0x60C3ABAF41CD75E1();
        const bool good = vinco::sunset::duskHour(s.dusk) == s.dusk && vinco::sunset::dawnHour(s.dawn) == s.dawn;
        result(good ? PASS : LOOK, "Longer sunsets: the hours the game says", fmt("sunset %.2f, sunrise %.2f; %d ms a minute", s.dusk, s.dawn, s.own) + (good ? "" : "; not believable, so fixed hours are used"));
        clockTo(static_cast<int>(vinco::sunset::duskHour(s.dusk) * 60.f) - 15);
    });
    wait(3500, "sunset: the sky");
    shot("sunset-quarter-before");
    once("sunset: half an hour after it", [] { clockTo(static_cast<int>(vinco::sunset::duskHour(g_sunsetTest.dusk) * 60.f) + 30); });
    wait(3500, "sunset: the sky");
    shot("sunset-half-after");
    const auto dusk = [](int off) { return [off] { clockTo(static_cast<int>(vinco::sunset::duskHour(g_sunsetTest.dusk) * 60.f) + off); }; };
    // Waits for the game's clock, not for seconds: at its own pace, or five times as slow, a minute took up to half as long again as it says (2026-12-26).
    const auto till = [](const char* name, int off) {
        add(name, 100000, [off](ULONGLONG t) {
            const int goal = static_cast<int>(vinco::sunset::duskHour(g_sunsetTest.dusk) * 60.f) + off;
            return t > 1000 && clockMinute() >= goal;
        });
    };
    addMinutes("before the time, its own pace", [dusk] { press(kSunsetRow, 3), dusk(vinco::sunset::kDusk.from - 7)(); }, 28000, 1);
    till("sunset: the time begins", vinco::sunset::kDusk.from + 1);  // without a hand on the clock
    addMinutes("in it, five times as long", [] {}, 32000, 5);
    addMinutes("switched off in the middle", [] { press(kSunsetRow, 0); }, 9000, 1);
    addMinutes("on again", [] { press(kSunsetRow, 3); }, 22000, 5);
    once("sunset: a minute before its end", dusk(vinco::sunset::kDusk.to - 1));
    till("sunset: it ends", vinco::sunset::kDusk.to + 1);
    addMinutes("after it, its own pace", [] {}, 9000, 1);
    addMinutes("sunrise, not chosen", [] { clockTo(static_cast<int>(vinco::sunset::dawnHour(g_sunsetTest.dawn) * 60.f)); }, 7000, 1);
    addMinutes("sunrise, chosen", [] { press(kSunriseRow, 1); }, 22000, 5);
    addMinutes("the clock is put to noon: its own pace", [] { clockTo(720); }, 7000, 1);
    once("sunset: end", [] {
        const SunsetTest s = g_sunsetTest;
        sunsetEnd();
        const char* const answer = s.own <= 0 ? "open" : s.bad ? "no" : "yes";
        line(fmt("measure: M%d %s sunset %.2f, sunrise %.2f by the game; its own pace %d ms a minute; %d looks as expected, %d not, %d jumps", g_round.now ? g_round.now : 397, answer, s.dusk, s.dawn, s.own, s.good, s.bad, s.jumps));
        g_menuHow = s.own > 0 ? "answered" : "unclear";
    });
}
}  // namespace vhrt
#undef VH_IN
