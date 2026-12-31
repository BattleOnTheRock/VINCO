// Release test, part "horn" (2026-12-26): does the horn of the menu sound, and does it end? The game has no function that says so, so Windows'
// mixer is asked how loud the game is: two seconds before, while it sounds, and after it. Once through the row, short, twice and long, from the
// driver's seat; once long and the car is left in the middle; once from beside the empty car.
// In the run of 2026-12-26 the mixer said 0.000 all the time, before the horn too. So a soft tone of our own is played first: if the mixer
// hears that one and never the game, it cannot judge the horn, and the test says so instead of "silent". Then only an ear can tell, so a
// note on the screen says when to listen. Included by release_test.inc after release_rows.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
struct HornTest { bool on = false, siren = false, sirenAfter = false; int heard = 0, silent = 0, unknown = 0; float tone = 0.f, game = 0.f; } g_hornTest;
const char* const kHornHow = "This vehicle" VH_IN "Horn" VH_IN "Horn: how";
const char* const kHornPress = "This vehicle" VH_IN "Horn" VH_IN "SOUND";
void hornEnd() {  // however the run ends
    if (!g_hornTest.on) return;
    g_hornTest.on = false;
    putBack(kHornHow);
}
// Loudness between two moments after the press: the average of what was asked in every tick.
struct Loud { double sum = 0; int n = 0; float most = 0.f; float mean() const { return n ? static_cast<float>(sum / n) : -1.f; } void hear() { if (const float l = vinco::ownLoudness(); l >= 0.f) sum += l, ++n, most = std::max(most, l); } };
constexpr float kMixerHears = 0.0003f;  // our tone is about 0.0015; what is below this is nothing
// Our own soft tone for a second, and how loud the mixer says the game's program is meanwhile.
void addHornTone() {
    static std::filesystem::path file;
    using Play = BOOL(WINAPI*)(LPCWSTR, HMODULE, DWORD);
    static Play play = nullptr;
    add("horn: a soft tone of our own", 4000, [](ULONGLONG t) {
        if (t == 0) {
            if (const HMODULE m = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) play = reinterpret_cast<Play>(GetProcAddress(m, "PlaySoundW"));
            file = g_folder / L"horn-tone.wav";
            if (!play || !writeTone(file, 440, 2) || !play(file.c_str(), nullptr, 0x20000 | 0x1 | 0x2)) return result(LOOK, "Horn: a soft tone of our own", "it could not be played"), true;  // a file, not waited for, no other sound instead
        }
        g_hornTest.tone = std::max(g_hornTest.tone, vinco::ownLoudness());
        if (t < 1800) return false;
        play(nullptr, nullptr, 0);
        std::error_code ec;
        std::filesystem::remove(file, ec);
        result(LOOK, "Horn: a soft tone of our own", fmt("the mixer says %.4f", g_hornTest.tone));
        return true;
    });
}
void addHornOne(const char* name, int way, ULONGLONG sounds, bool leave) {
    static Loud before, during, after;
    static ULONGLONG pressed = 0;
    add(std::string("horn: ") + name, 9000, [name, way, sounds, leave](ULONGLONG t) {
        if (t == 0) before = during = after = {}, pressed = 0, notify(std::string("Listen: the horn, ") + name);
        if (t < 2000) return before.hear(), false;
        if (!pressed) {
            pressed = t;
            if (!g_car.valid()) return result(SKIP, std::string("Horn: ") + name, "no car"), true;
            if (!press(kHornHow, way) || !press(kHornPress)) return result(FAIL, std::string("Horn: ") + name, "the row was not found"), true;
            return false;
        }
        const ULONGLONG on = t - pressed;
        if (leave && on > 500 && myVehicle().valid()) TASK::CLEAR_PED_TASKS_IMMEDIATELY(me(), FALSE, FALSE);
        if (on > 60 && on < sounds) during.hear();
        if (on > sounds + 700) after.hear();
        if (on < sounds + 2200) return false;
        const float b = before.mean(), d = during.mean(), a = after.mean();
        const float most = std::max({before.most, during.most, after.most});
        g_hornTest.game = std::max(g_hornTest.game, most);
        const bool known = b >= 0.f && d >= 0.f && a >= 0.f && most > kMixerHears, heard = known && d > b * 1.3f + 0.01f && d > a * 1.2f + 0.01f;
        ++(!known ? g_hornTest.unknown : heard ? g_hornTest.heard : g_hornTest.silent);
        result(heard ? PASS : LOOK, std::string("Horn: ") + name, known ? fmt("loudness of the game: %.4f before, %.4f while it should sound, %.4f after it", b, d, a) : fmt("the mixer hears nothing at all of the game (%.4f), so this says nothing about the horn", most));
        return true;
    });
}
void addHorn() {
    if (rehearsal()) return once("horn", [] { result(SKIP, "Horn", "only in the game"); });
    quietPlace();
    once("horn: begin", [] { g_hornTest = {}, g_hornTest.on = true, setMenuOpen(false); });
    takeCar("horn: into a car", true);
    wait(1500);
    once("horn: the siren before", [] { g_hornTest.siren = g_car.valid() && VEHICLE::IS_VEHICLE_SIREN_ON(g_car); });
    addHornTone();
    addHornOne("short", 0, 200, false);
    addHornOne("twice", 1, 600, false);
    addHornOne("long", 2, 1600, false);
    shot("horn-car");
    once("horn: the siren after", [] { g_hornTest.sirenAfter = g_car.valid() && VEHICLE::IS_VEHICLE_SIREN_ON(g_car); });
    addHornOne("long, and you get out after half a second", 2, 500, true);
    addHornOne("long, from beside the empty car", 2, 1600, false);
    leaveCar(true);
    once("horn: end", [] {
        const HornTest h = g_hornTest;
        hornEnd();
        const char* const answer = h.siren != h.sirenAfter ? "no" : h.heard >= 3 ? "yes" : "open";
        line(fmt("measure: M%d %s heard %d times, not told apart %d times, not measured %d times; the loudest of the game %.4f, of our own tone %.4f%s; siren before %d, after %d; see the results \"Horn: ...\"", g_round.now ? g_round.now : 395, answer, h.heard, h.silent,
                 h.unknown, h.game, h.tone, h.unknown && h.tone > kMixerHears ? ": the mixer hears us, not the game, only an ear can tell" : "", h.siren, h.sirenAfter));
        g_menuHow = h.heard >= 3 || h.siren != h.sirenAfter ? "answered" : h.heard + h.silent + h.unknown ? "unclear" : "skipped";
    });
}
}  // namespace vhrt
#undef VH_IN
