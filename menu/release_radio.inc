// Release test, part "radio": your own radio in the running game, by script (2026-12-24).
//   the program on this PC  one look whether Windows answers and how many there are. Nothing is pressed, no volume is touched, and no title
//                           or name goes into the log.
//   my own songs            a folder of its own with two tones made here, 60 dB below full: two seconds of the first one, its place is read
//                           back, then the next one, a pause, the end; the folder can be deleted afterwards, so every file was closed
//   the rows                the real radio with that folder: every row of its page goes through all its texts and back
//   the widget              a picture in each skin while a tone begins
//   the game's own radio    what it says of itself; where the test sits in a vehicle, whether it goes off and on
// Whoever sits at the PC hears nothing of it: the tones are too soft for that. Everything is put back in radioEnd, however the run ends.
// Included by release_test.inc before release_money.inc.
#define VH_IN " \xE2\x80\xBA "
namespace vhrt {
namespace vr = vinco::radio;
struct RadioRun {
    bool on = false;
    std::filesystem::path folder;
    std::unique_ptr<vr::Player> player;
    std::thread look;
    std::atomic<bool> looked{false};
    vr::AppsLook seen;
    // yours, for the end
    bool was = false, stands = false;
    int rows[20] = {}, widget = 0, design = 0;
    vhradio::Kept kept;
    double at = 0.0;
    uint32_t number = 0;
    float peak = 0.f;
} g_radio;
int* const kRadioRows[20] = {&vhradio::g_source, &vhradio::g_volume, &vhradio::g_from, &vhradio::g_order, &vhradio::g_blend, &vhradio::g_announce, &vhradio::g_where,
                             &vhradio::g_outside, &vhradio::g_talk, &vhradio::g_breaks, &vhradio::g_games, &vhradio::g_station, &vhradio::g_program,
                             &vhradio::g_pad, &vhradio::g_keys[0], &vhradio::g_keys[1], &vhradio::g_keys[2], &vhradio::g_keys[3], &vhradio::g_keys[4], &vhradio::g_keys[5]};
constexpr float kToneLevel = 0.001f;  // 60 dB below full

bool writeTone(const std::filesystem::path& file, double hertz, double seconds) {
    constexpr uint32_t rate = 48000;
    const auto n = static_cast<uint32_t>(seconds * rate);
    std::string b;
    const auto put = [&b](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) b += static_cast<char>(v >> (8 * i)); };
    b += "RIFF", put(36 + n * 2, 4), b += "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(rate, 4), put(rate * 2, 4), put(2, 2), put(16, 2), b += "data", put(n * 2, 4);
    for (uint32_t i = 0; i < n; ++i) put(static_cast<uint32_t>(static_cast<int>(std::lround(32767.0 * kToneLevel * std::sin(6.283185307 * hertz * i / rate)))) & 0xFFFF, 2);
    return filecore::writeWhole(file, b);
}
void radioEnd() {
    RadioRun& r = g_radio;
    if (r.look.joinable()) r.look.join();  // it asks once and ends by itself
    if (!std::exchange(r.on, false)) return;
    vhradio::quiet();
    if (r.player) r.player->stop(1500), r.player.reset();
    for (size_t i = 0; i < std::size(kRadioRows); ++i) *kRadioRows[i] = r.rows[i];
    r.kept.gameOff = r.kept.gameOff || vhradio::g_keep.gameOff;  // what is owed to the game stays owed until it is given back
    vhradio::g_on = r.was, vhradio::g_stands = r.stands, vhradio::g_keep = r.kept, vhgs::g_radioWidget = r.widget, vhgs::designOf(vhgs::W_RADIO) = r.design;
    vhradio::keep();
    std::error_code ec;
    if (!r.folder.empty()) std::filesystem::remove_all(r.folder, ec);
}
void radioRecover() {  // the game ended during the last test: once, at the first tick; the two tones and the note of the file being opened
    static bool looked = false;
    if (std::exchange(looked, true)) return;
    std::error_code ec;
    const bool tones = std::filesystem::exists(menuFile(L"radio-test"), ec), note = std::filesystem::exists(menuFile(L"VINCO_RadioFile-test.txt"), ec);
    if (!tones && !note) return;
    std::filesystem::remove_all(menuFile(L"radio-test"), ec);
    std::filesystem::remove(menuFile(L"VINCO_RadioFile-test.txt"), ec);
    line("radio: the last test did not end by itself, its folder radio-test is gone");
}
// Yours is noted and off; a folder of the test's own with two tones of SECONDS each stands beside the menu.
bool radioTones(double seconds) {
    RadioRun& r = g_radio;
    r.on = true, r.was = vhradio::g_on, r.stands = vhradio::g_stands, r.widget = vhgs::g_radioWidget, r.design = vhgs::designOf(vhgs::W_RADIO);
    for (size_t i = 0; i < std::size(kRadioRows); ++i) r.rows[i] = *kRadioRows[i];
    vhradio::g_on = false, vhradio::quiet();
    r.kept = vhradio::g_keep;
    r.folder = menuFile(L"radio-test");
    std::error_code ec;
    std::filesystem::create_directories(r.folder / L"Test tones", ec);
    return writeTone(r.folder / L"Test tones" / L"01 - VINCO - A soft tone.wav", 440, seconds) && writeTone(r.folder / L"Test tones" / L"02 - VINCO - Another soft tone.wav", 660, seconds);
}
// The real radio plays the test's folder: every row at its first choice, the songs by name.
void radioFromTones() {
    for (int* const row : kRadioRows) *row = 0;
    vhradio::g_keep.station.clear(), vhradio::g_keep.places = {}, vhradio::g_keep.folder = textcore::fromWide(g_radio.folder.native()), vhradio::g_from = 2, vhradio::g_order = 1;
    vhradio::g_on = true, vhradio::g_stands = false, vhgs::g_radioWidget = 2;
}
vr::Mix radioLoud(bool run) {
    vr::Mix m;
    m.level = run ? 1.f : 0.f, m.run = run, m.fadeMs = 100;
    return m;
}
void addRadio() {
    if (rehearsal()) { once("your own radio", [] { result(SKIP, "Your own radio", "only in the game"); }); return; }
    once("radio: before", [] {
        RadioRun& r = g_radio;
        const bool made = radioTones(20);
        line("radio: the game's own: " + radioState());
        r.looked = false;
        r.look = std::thread([] { g_radio.seen = vr::lookOnce(), g_radio.looked = true; });
        result(made ? PASS : FAIL, "Radio: two soft tones for the test", made ? "made in the folder radio-test, 60 dB below full" : "the folder radio-test beside the menu cannot be written");
    });
    add("radio: does Windows say what plays on this PC?", 15000, [](ULONGLONG t) {
        if (!g_radio.looked && t < 14000) return false;
        result(!g_radio.looked ? FAIL : g_radio.seen.answers ? PASS : LOOK, "Radio: what plays on this PC, only looked at",
               !g_radio.looked ? "no answer within 14 s" : fmt("Windows %s, %d programs, %d sliders in the volume mixer; nothing was pressed or changed", g_radio.seen.answers ? "answers" : "does not know this", g_radio.seen.apps, g_radio.seen.sliders));
        return true;
    });
    add("radio: a soft tone for two seconds", 12000, [](ULONGLONG t) {
        RadioRun& r = g_radio;
        if (t == 0) {
            vr::Player::Host h;
            h.log = vhradio::toLog, h.marker = menuFile(L"VINCO_RadioFile-test.txt");
            r.player = std::make_unique<vr::Player>(h);
            vr::Wish w;
            w.folder = r.folder, w.shuffle = false, w.blend = 0.5f, w.volume = 0.5f;
            r.player->start(w), r.player->aim(radioLoud(true));
            r.peak = 0.f, r.at = 0.0;
            return false;
        }
        const vr::Now n = r.player->now();
        r.peak = std::max(r.peak, n.peak);
        if (n.at < 2.0 && n.doing != vr::Doing::empty && n.doing != vr::Doing::noDecoder && t < 11000) return false;
        r.at = n.at, r.number = n.number;
        const bool good = n.doing == vr::Doing::playing && n.at >= 2.0 && !n.still && r.peak > 0.f && r.peak < 0.01f && n.title == "A soft tone" && n.artist == "VINCO";
        result(good ? PASS : FAIL, "Radio: a song of a folder plays", fmt("state %d, %.1f of %.1f s after %.1f s, loudest %.5f, ", static_cast<int>(n.doing), n.at, n.length, static_cast<double>(t) / 1000.0, static_cast<double>(r.peak)) +
               "station " + n.station + ", " + n.artist + ": " + n.title + (n.trouble.empty() ? "" : ", " + n.trouble));
        return true;
    });
    add("radio: the next one", 8000, [](ULONGLONG t) {
        RadioRun& r = g_radio;
        if (!r.player) return true;
        if (t == 0) return r.player->step(1), false;
        const vr::Now n = r.player->now();
        if (n.title != "Another soft tone" && t < 7000) return false;
        result(n.title == "Another soft tone" && n.number > r.number ? PASS : FAIL, "Radio: next goes to the next song", fmt("%.1f s later: ", static_cast<double>(t) / 1000.0) + n.title);
        return true;
    });
    add("radio: a pause", 4000, [](ULONGLONG t) {
        RadioRun& r = g_radio;
        if (!r.player) return true;
        if (t == 0) return r.player->aim(radioLoud(false)), false;
        if (t < 600) return r.at = r.player->now().at, false;
        if (t < 1600) return false;
        const vr::Now n = r.player->now();
        result(n.still && std::fabs(n.at - r.at) < 0.01 ? PASS : FAIL, "Radio: a pause holds the place in the song", fmt("%.2f s, a second later %.2f s", r.at, n.at));
        return true;
    });
    once("radio: the end closes everything", [] {
        RadioRun& r = g_radio;
        if (!r.player) return;
        const ULONGLONG from = GetTickCount64();
        const bool over = r.player->stop(900);
        r.player.reset();
        std::error_code ec;
        const std::filesystem::path one = r.folder / L"Test tones" / L"02 - VINCO - Another soft tone.wav", other = r.folder / L"Test tones" / L"02 - moved.wav";
        std::filesystem::rename(one, other, ec);
        const bool closed = !ec;
        std::filesystem::rename(other, one, ec);
        result(over && closed ? PASS : FAIL, "Radio: off closes the files and the sound", fmt("%s after %llu ms, the song's file is %s", over ? "over" : "NOT over", static_cast<unsigned long long>(GetTickCount64() - from), closed ? "free" : "still open"));
    });
    add("radio: the real one, with the test's folder", 9000, [](ULONGLONG t) {
        if (t == 0) {
            radioFromTones(), vhradio::g_where = 1;
            return false;
        }
        const bool up = vhgs::g_ra.title == "A soft tone";
        if (!up && t < 8000) return false;
        result(up && vhgs::g_ra.station == "Test tones" ? PASS : FAIL, "Radio: switched on in the menu", "it says: " + *vhradio::g_line);
        return true;
    });
    for (int d = 0; d < vhgs::kDesigns; ++d) {
        once(std::string("radio widget: ") + vhwlook::kAll[d].name, [d] { vhgs::designOf(vhgs::W_RADIO) = d, vhradio::g_again = true; });
        wait(700);
        shot(fmt("radio-widget-%d", d + 1));
    }
    once("radio widget: to be looked at", [] { result(LOOK, "Radio widget in seven skins", "pictures radio-widget-1 to 7: station, title, artist, time and bars, none cut badly, nothing under it"); });
    add("radio: every row of its page", 60000, [](ULONGLONG t) {
        static size_t row;
        static int text, was, tried;
        static ULONGLONG next;
        static std::string bad;
        auto& rows = g_book.sheets[RADIO_P].rows;
        if (t == 0) return row = 0, text = -1, tried = 0, next = 0, bad.clear(), false;
        if (t < next) return false;
        next = t + 60;
        while (row < rows.size() && !(rows[row].oneOf.at && rows[row].oneOf.at != &vhradio::g_from && rows[row].oneOf.at != &vhradio::g_program && rows[row].oneOf.at != &vhradio::g_source)) ++row;
        if (row >= rows.size()) {
            const std::string said = *vhradio::g_line;
            result(bad.empty() && tried > 10 && vhradio::g_on ? PASS : FAIL, "Radio: the rows of its page", fmt("%d rows through all their texts and back%s", tried, bad.empty() ? "" : ", wrong: ") + bad + ", at the end it says: " + said);
            return true;
        }
        MenuRow& it = rows[row];
        if (text < 0) was = *it.oneOf.at;
        else if (*it.oneOf.at != text) bad += " [" + it.caption + "]";
        if (++text < static_cast<int>(it.oneOf.texts.size())) {
            *it.oneOf.at = text;
            const auto then = it.oneOf.then;
            callRow(then, text);
            return false;
        }
        *it.oneOf.at = was;
        const auto then = it.oneOf.then;
        callRow(then, was);
        ++tried, ++row, text = -1;
        return false;
    });
    // The four buttons in RIDE, by their rows: the other song, back again, a pause and off.
    static std::string was;
    static bool stood;
    struct Button { const char* key; int to; bool (*good)(); };
    static const Button kButtons[] = {
        {"This vehicle" VH_IN "Your own radio" VH_IN "NEXT", -1, [] { return !vhgs::g_ra.title.empty() && vhgs::g_ra.title != was; }},
        {"This vehicle" VH_IN "Your own radio" VH_IN "BACK", -1, [] { return !vhgs::g_ra.title.empty() && vhgs::g_ra.title != was; }},
        {"This vehicle" VH_IN "Your own radio" VH_IN "PLAY / PAUSE", -1, [] { return vhradio::g_stands != stood; }},
        {"This vehicle" VH_IN "Your own radio" VH_IN "ON AIR", 0, [] { return !vhradio::g_on; }},
    };
    for (const Button& b : kButtons)
        add(b.key, 9000, [&b](ULONGLONG t) {
            if (t == 0) {
                was = vhgs::g_ra.title, stood = vhradio::g_stands;
                if (!press(b.key, b.to)) return rowResult(SKIP, b.key, "the row cannot be used now"), true;
            }
            if (t < 400 || (!b.good() && t < 6000)) return false;
            rowResult(b.good() ? PASS : FAIL, b.key, fmt("%.1f s later: ", static_cast<double>(t) / 1000.0) + "\"" + was + "\", now \"" + vhgs::g_ra.title + "\", standing still " + (vhradio::g_stands ? "yes" : "no") + ", on " + (vhradio::g_on ? "yes" : "no"));
            return true;
        });
    once("radio: on again", [] { vhradio::g_stands = false, vhradio::g_on = true, vhradio::g_again = true; });
    takeCar("radio: a car", true);
    wait(4000, "radio: the car's own radio comes on");
    add("radio: the game's own, off and on", 7000, [](ULONGLONG t) {
        static bool before;
        const char* const name = "Radio: the game's own goes off and on";
        if (t == 0) {
            if (!vhgs::seated() || !vhradio::gamesRadioKnown()) return result(SKIP, name, "not in a vehicle: " + radioState()), true;
            before = _UNNAMED::_0x5B3F2FC4B516FABC() != FALSE;
            line("radio: the game's own, before: " + radioState());
            vhradio::gamesRadio(!before);
            return false;
        }
        if (g_phase == 0) {
            if (t < 2500) return false;
            const bool now = _UNNAMED::_0x5B3F2FC4B516FABC() != FALSE;
            line("radio: the game's own, 2.5 s after the other way: " + radioState());
            result(now != before ? PASS : LOOK, name, now != before ? "it follows" : "it says the same as before: not proven, the row stays a Lab row");
            vhradio::gamesRadio(before), g_phase = 1;
            return false;
        }
        if (t < 5000) return false;
        line("radio: the game's own, given back: " + radioState());
        return true;
    });
    leaveCar(true);
    once("radio: put back", [] {
        radioEnd();
        std::error_code ec;
        result(!std::filesystem::exists(menuFile(L"radio-test"), ec) ? PASS : FAIL, "Radio: everything is put back", vhradio::g_on ? "your radio is on again" : "your radio is off, as before");
    });
}
}  // namespace vhrt
#undef VH_IN
