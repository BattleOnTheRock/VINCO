// Release test, part "radioheard" (2026-12-26): your own radio as you would use it at the wheel, on a quiet road, by measured values. It plays, is
// turned down while somebody asks you something, stands still when you get out and goes on at the same second, also after off and on and after
// another station. The tones are 60 dB below full, so what is measured is what goes to Windows, not what an ear hears. Before that the game's
// own radio is asked to go off and on, and Windows' mixer is asked how loud the game is: that shows whether those two natives do anything.
// Everything is put back by radioEnd (release_radio.inc). Included by release_test.inc after release_head.inc.
namespace vhrt {
struct HeardTest { bool on = false, front = true; int good = 0, bad = 0, ask = 0; float full = 0.f, low = 0.f, most = 0.f; double at = 0.0; Loud before, off, back; } g_heard;
void heardEnd() {  // however the run ends
    if (!g_heard.on) return;
    g_heard.on = false;
    if (g_heard.ask) vhpanels::close(std::exchange(g_heard.ask, 0));
    if (nativeExists(0x5F757FE3CEA9DC72ull) && g_heard.off.n && !g_heard.back.n) vhradio::gamesRadio(true);
    radioEnd();
}
vr::Now heardNow() { return vhradio::player().now(); }
void heardSays(bool good, const char* name, const std::string& detail) {
    if (!gameInFront()) return g_heard.front = false, result(LOOK, std::string("Radio at the wheel: ") + name, "another window is in front, there the radio waits: " + detail);
    ++(good ? g_heard.good : g_heard.bad);
    result(good ? PASS : FAIL, std::string("Radio at the wheel: ") + name, detail);
}
// The loudest that went out from FROM to TO.
void addHeardPeak(const char* say, ULONGLONG from, ULONGLONG to, float* into) {
    add(say, to + 1000, [from, to, into](ULONGLONG t) {
        if (t < from) return *into = 0.f, false;
        *into = std::max(*into, heardNow().peak);
        return t >= to;
    });
}
void addGamesRadioLoud(const char* say, Loud HeardTest::*into) {
    add(say, 4000, [into](ULONGLONG t) {
        if (t == 0) g_heard.*into = {};
        if (t > 1000) (g_heard.*into).hear();
        return t > 3500;
    });
}
void addRadioHeard() {
    if (rehearsal()) return once("radio at the wheel", [] { result(SKIP, "Radio at the wheel", "only in the game"); });
    quietPlace();
    once("radio at the wheel: before", [] {
        g_heard = {}, g_heard.on = true, setMenuOpen(false);
        bool made = radioTones(60);
        std::error_code ec;
        std::filesystem::create_directories(g_radio.folder / L"Other tones", ec);
        made = writeTone(g_radio.folder / L"Other tones" / L"03 - VINCO - A third soft tone.wav", 880, 60) && made;
        result(made ? PASS : FAIL, "Radio at the wheel: soft tones for the test", made ? "three of a minute, 60 dB below full" : "the folder radio-test beside the menu cannot be written");
    });
    takeCar("radio at the wheel: a car", true);
    wait(4000, "radio at the wheel: the car's own radio comes on");
    // the game's own radio first, while ours is off
    addGamesRadioLoud("radio at the wheel: how loud the game is", &HeardTest::before);
    once("radio at the wheel: the game's own goes off", [] { line("radio: before off: " + radioState()); if (vhradio::gamesRadioKnown() && vhgs::seated()) vhradio::gamesRadio(false); });
    addGamesRadioLoud("radio at the wheel: how loud it is now", &HeardTest::off);
    shot("radio-heard-game-off");
    once("radio at the wheel: the game's own comes on", [] { line("radio: after off: " + radioState()); if (vhradio::gamesRadioKnown() && vhgs::seated()) vhradio::gamesRadio(true); });
    addGamesRadioLoud("radio at the wheel: and with it on again", &HeardTest::back);
    once("radio at the wheel: did the game's radio obey?", [] {
        const float b = g_heard.before.mean(), o = g_heard.off.mean(), a = g_heard.back.mean();
        line("radio: after on: " + radioState());
        result(LOOK, "Radio at the wheel: the game's own, off and on",
               o < 0.f ? std::string("Windows does not say how loud the game is") : fmt("loudness of the game: %.3f before, %.3f after off, %.3f after on: ", b, o, a) + (o < a * 0.6f && o < b * 0.6f ? "it obeys" : "no difference that proves anything"));
    });
    // ours
    add("radio at the wheel: on", 9000, [](ULONGLONG t) {
        if (t == 0) return radioFromTones(), vhradio::g_volume = 9, vhradio::g_outside = 1, vhradio::g_keep.station = "Test tones", false;
        const vr::Now n = heardNow();
        if (n.at < 1.5 && t < 8000) return false;
        heardSays(n.at >= 1.5 && n.title == "A soft tone" && n.station == "Test tones", "it plays", fmt("%.1f s of %s after %.1f s; ", n.at, n.title.c_str(), static_cast<double>(t) / 1000.0) + *vhradio::g_line);
        return true;
    });
    addHeardPeak("radio at the wheel: how loud", 200, 1200, &g_heard.full);
    shot("radio-heard-plays");
    once("radio at the wheel: one step quieter", [] { vhradio::go(vhradio::QUIETER); });
    addHeardPeak("radio at the wheel: how loud, quieter", 700, 1500, &g_heard.low);
    once("radio at the wheel: the volume", [] {
        heardSays(g_heard.full > 0.0008f && g_heard.full < 0.0012f && g_heard.low > g_heard.full * 0.75f && g_heard.low < g_heard.full * 0.87f, "one step quieter by key", fmt("loudest %.5f at 100 %%, %.5f at %d %%", static_cast<double>(g_heard.full), static_cast<double>(g_heard.low), 10 * (vhradio::g_volume + 1)));
        vhradio::go(vhradio::LOUDER);
        vhnote::Ask a;
        a.kind = vhnote::DECIDE, a.name = "Release test", a.text = "Is your radio quieter now?", a.yes = "Yes", a.no = "No";
        a.options = {{"one", "Yes", "", "", false}, {"two", "No", "", "", false}};
        a.answer = [](const std::string&, const std::string&) { g_heard.ask = 0; };
        g_heard.ask = vhpanels::ask(std::move(a), Ped{});
    });
    addHeardPeak("radio at the wheel: while somebody asks", 1500, 2500, &g_heard.low);
    shot("radio-heard-turned-down");
    once("radio at the wheel: the question goes", [] {
        const float part = g_heard.full > 0.f ? g_heard.low / g_heard.full : 0.f;
        heardSays(part > vr::kTalkLevel - 0.06f && part < vr::kTalkLevel + 0.06f, "turned down while somebody asks", fmt("%.0f %% of before, %.0f %% expected", static_cast<double>(part) * 100.0, static_cast<double>(vr::kTalkLevel) * 100.0));
        if (g_heard.ask) vhpanels::close(std::exchange(g_heard.ask, 0));
    });
    addHeardPeak("radio at the wheel: after the question", 1500, 2300, &g_heard.low);
    add("radio at the wheel: out of the car", 11000, [](ULONGLONG t) {
        if (t == 0) {
            heardSays(g_heard.low > g_heard.full * 0.9f, "loud again afterwards", fmt("loudest %.5f", static_cast<double>(g_heard.low)));
        }
        static ULONGLONG since = 0;  // on foot
        if (t == 0) since = 0;
        if (!since && !outOfTheCar(t) && t < 7000) return false;
        if (!since) since = t;
        if (t - since < 1500) return g_heard.at = heardNow().at, false;
        if (t - since < 2800) return false;
        const vr::Now n = heardNow();
        heardSays(n.still && n.peak <= 0.f && std::fabs(n.at - g_heard.at) < 0.01, "silent when you get out, and it holds its place", fmt("%.2f s, 1.3 s later %.2f s, loudest %.5f", g_heard.at, n.at, static_cast<double>(n.peak)));
        return true;
    });
    shot("radio-heard-outside");
    takeCar("radio at the wheel: back in", true);
    add("radio at the wheel: it goes on", 5000, [](ULONGLONG t) {
        const vr::Now n = heardNow();
        if ((n.still || n.at < g_heard.at + 0.3) && t < 4000) return false;
        heardSays(!n.still && n.at > g_heard.at && n.at < g_heard.at + 6.0 && n.title == "A soft tone", "it goes on where it was", fmt("left at %.1f s, now %.1f s of ", g_heard.at, n.at) + n.title);
        return true;
    });
    add("radio at the wheel: another station and back", 14000, [](ULONGLONG t) {
        static ULONGLONG there;
        const auto to = [](const char* name) {
            for (size_t i = 0; i < vhradio::g_stations.size(); ++i) if (vhradio::g_stations[i] == name) vhradio::chooseStation(static_cast<int>(i));
        };
        if (t == 0) return there = 0, g_heard.at = heardNow().at, to("Other tones"), false;
        const vr::Now n = heardNow();
        if (!there && n.station == "Other tones" && n.title == "A third soft tone" && n.at > 1.0) there = t, to("Test tones");
        const bool back = there && t > there + 300 && n.station == "Test tones" && n.title == "A soft tone" && !n.still;
        if (!back && t < 12000) return false;
        heardSays(back && n.at >= g_heard.at - 1.0 && n.at < g_heard.at + 6.0, "another station, and back to the same place", fmt("left at %.1f s, the other one came: %d, now %.1f s of ", g_heard.at, there != 0, n.at) + n.title);
        return true;
    });
    add("radio at the wheel: off and on", 12000, [](ULONGLONG t) {
        static bool off;
        if (t == 0) return off = false, g_heard.at = heardNow().at, vhradio::g_on = false, false;
        if (t < 1500) return off = !vhradio::player().runs() && heardNow().peak <= 0.f, false;
        if (!vhradio::g_on) return vhradio::g_on = true, false;
        const vr::Now n = heardNow();
        if ((n.still || n.at < 1.0) && t < 10000) return false;
        heardSays(off && n.title == "A soft tone" && n.at >= g_heard.at - 1.0 && n.at < g_heard.at + 6.0, "off stops it, on goes on there", fmt("off after 1.5 s: %s; left at %.1f s, now %.1f s of ", off ? "nothing runs" : "it still runs", g_heard.at, n.at) + n.title);
        return true;
    });
    once("radio at the wheel: end", [] {
        const HeardTest h = g_heard;
        const float b = h.before.mean(), o = h.off.mean(), a = h.back.mean();
        const char* const answer = h.bad ? "no" : h.good >= 8 ? "yes" : "open";
        line(fmt("measure: M%d %s %d of 8 as expected, %d not; loudness of the game %.3f, its radio off %.3f, on again %.3f", g_round.now ? g_round.now : 419, answer, h.good, h.bad, b, o, a));
        g_menuHow = h.bad || h.good >= 8 ? "answered" : h.good ? "unclear" : "skipped";
        heardEnd();
    });
    leaveCar(true);
}
}  // namespace vhrt
