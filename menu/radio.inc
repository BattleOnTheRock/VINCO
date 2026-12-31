// Your own radio (2026-12-24, asked for), the game's side: the rows, the keys, what goes on in the game, and what the widget shows.
// Included by menu.cpp after phone.inc. In testing: the test runs of 2026-12-25 and 26 measured that it plays in the game, holds its place and
// ends; nobody has listened to it there yet.
//
//   My own songs          files from a folder of yours: features/radio_play.h reads and plays them, on threads of its own
//   What plays on this PC Spotify, a browser with YouTube, any player that you have started: features/radio_apps.h presses its media
//                         keys and moves its slider in Windows' volume mixer. No login, no network, nothing is recorded.
//
// The station is an addition: the game's own radio plays on, and its natives are only touched when the Lab row "The game's own radio" says
// so. There is no native for how loud that one is (docs/radio.md says how both get along). The situation is looked at five times a second,
// the keys every tick; switched off, all of it is one question a tick.
namespace vhradio {
namespace vr = vinco::radio;

bool g_on = false;
int g_source = 0;     // 0 my own songs, 1 what plays on this PC
int g_station = 0, g_program = 0;  // numbers in lists that change: kept by name in VINCO_Radio.ini
int g_volume = 5;     // 10 to 100 %
int g_from = 0;       // the folder radio beside the menu, the music folder of Windows, one of yours
int g_order = 0;      // shuffle, by name
int g_blend = 2, g_announce = 0;
int g_where = 0, g_outside = 0, g_talk = 0, g_breaks = 0;
int g_games = 0;      // the game's own radio: 0 left alone, 1 off while ours plays
int g_keys[6] = {1, 2, 3, 4, 0, 0};  // next, back, play or pause, station, louder, quieter: numbers in kKeys
int g_pad = 0;        // the button held for the D-pad: 0 none, else in kPadHold
constexpr int kPadHold[] = {0, VK_GAMEPAD_RIGHT_THUMBSTICK_BUTTON, VK_GAMEPAD_LEFT_SHOULDER};
constexpr float kBlends[] = {0.f, 2.f, 4.f, 8.f};
constexpr int kAnnounce[] = {0, 1, 3, 5};
// Keys that no text needs and the numpad of the menu does not use. The game gets them too, nothing is held back.
constexpr int kKeys[] = {0, VK_OEM_PERIOD, VK_OEM_COMMA, VK_OEM_MINUS, VK_OEM_2, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, 'B', 'J', 'N', VK_MEDIA_NEXT_TRACK, VK_MEDIA_PREV_TRACK, VK_MEDIA_PLAY_PAUSE};

// What is a name of yours and no number of a list.
struct Kept {
    std::string folder, station, program, programName;
    vr::Places places;     // the song and the second of each station
    bool gameOff = false;  // the game's radio was switched off by us and not yet given back
};
Kept g_keep;
KeptFile g_keepFile;
void keep() {
    std::string ini = "# VINCO, your own radio: your folder, the station, the program, and the song and second each station goes on with\n";
    const auto entry = [&](const char* key, const std::string& value) { if (!value.empty()) ini += std::string(key) + "=" + value + "\n"; };
    entry("folder", g_keep.folder), entry("station", g_keep.station);
    entry("program", g_keep.program), entry("program_name", g_keep.programName), entry("games_radio", g_keep.gameOff ? "off" : "");
    ini += g_keep.places.text();
    g_keepFile.write(menuFile(L"VINCO_Radio.ini"), ini);
}
void readKept() {
    std::string song;  // as versions before the places wrote it: the one of the station
    g_keepFile.read(menuFile(L"VINCO_Radio.ini"), [&song](std::string_view l) {
        const size_t eq = l.find('=');
        if (eq == std::string_view::npos || l.size() > 1000) return;
        const std::string_view key = l.substr(0, eq);
        const std::string value(l.substr(eq + 1));
        if (key == "folder") g_keep.folder = value;
        else if (key == "station") g_keep.station = vr::cleanName(value);
        else if (key == "song") song = value;
        else if (key == "place") g_keep.places.read(value);  // only ever compared with what lies in the folder
        else if (key == "program") g_keep.program = value;
        else if (key == "program_name") g_keep.programName = vr::cleanName(value, 40);
        else if (key == "games_radio") g_keep.gameOff = value == "off";
    });
    if (!song.empty() && !g_keep.places.of(g_keep.station)) g_keep.places.put(g_keep.station, song, 0.0);
}

void toLog(const std::string& s) { logLine(("VINCO: " + s).c_str()); }
vr::Player& player() {
    static vr::Player p([] {
        vr::Player::Host h;
        h.log = toLog, h.marker = menuFile(L"VINCO_RadioFile.txt"), h.patience = 900;
        return h;
    }());
    return p;
}
vr::Apps& programs() {
    static vr::Apps a({toLog, menuFile(L"VINCO_RadioVolume.txt")});
    return a;
}

// ---- what goes on -----------------------------------------------------------------------------------------------------------------------
bool g_stands = false;  // you paused it
bool g_again = false;   // the little card, once more
Vehicle g_car{};        // the one you were in last
bool settingUp() { return g_open && !g_book.way.empty() && g_book.way.back() == RADIO_P; }
vr::Moment moment(bool& seated) {
    vr::Moment m;
    m.front = gameInFront();
    seated = false;
    const Ped p = vhgs::meNow();
    if (!p.valid()) return m;
    if (DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) return m.where = vr::Where::loading, m;
    if (ENTITY::IS_ENTITY_DEAD(p)) return m.where = vr::Where::dead, m;
    if (PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE)) return m.where = vr::Where::arrested, m;
    seated = vhgs::seatedNow();
    if (seated) g_car = vhgs::carNow();
    if (vhgs::worldStands() && !g_open) return m.where = vr::Where::paused, m;  // our own menu may stop the world too: you want to hear what you set
    if (!vhgs::playing() && !vhgs::onlyFilmed()) return m.where = vhgs::sceneRuns() ? vr::Where::scene : vr::Where::loading, m;
    m.where = seated || settingUp() ? vr::Where::inVehicle : vr::Where::onFoot;
    if (!seated && g_car.valid() && ENTITY::DOES_ENTITY_EXIST(g_car)) m.toCar = distanceBetween(ENTITY::GET_ENTITY_COORDS(p, FALSE), ENTITY::GET_ENTITY_COORDS(g_car, FALSE));
    m.talk = !settingUp() && (vhgs::conversationUp() || vhgs::g_tk.open || vhpanels::g_notes.takes() != 0);  // a call of the story is a conversation too
    return m;
}
vr::Choice choice() {
    vr::Choice c;
    c.onFoot = g_where == 1, c.outside = g_outside == 0;
    c.talk = g_talk == 1 ? vr::Talk::pause : g_talk == 2 ? vr::Talk::leave : vr::Talk::down;
    return c;
}
const char* whyQuiet(const vr::Moment& m) {
    if (!m.front) return "Waits: another window is in front";
    switch (m.where) {
        case vr::Where::paused: return "Waits: the game is paused";
        case vr::Where::scene: return "Waits: a scene runs";
        case vr::Where::loading: return "Waits: the game loads";
        case vr::Where::onFoot: return "Waits until you sit in a vehicle";
        case vr::Where::inVehicle: return "Waits while somebody talks";
        default: return "Waits";
    }
}

// ---- the game's own radio ----------------------------------------------------------------------------------------------------------------
// Off (0xCCF4C8D984F88D22) and on (0x5F757FE3CEA9DC72) are known, and 0x5B3F2FC4B516FABC says whether it is on. In the runs of 2026-12-22 it
// said "off" before and after both, so it is not proven that they work. So: only when the game says that it is on, looked at again after
// 1.5 s, and only what we switched off is switched on again.
struct { ULONGLONG look = 0; bool asked = false, no = false; } g_games_;
void gamesRadio(bool on) {
    if (on) _UNNAMED::_0x5F757FE3CEA9DC72(FALSE);
    else _UNNAMED::_0xCCF4C8D984F88D22(FALSE);
}
bool gamesRadioKnown() {
    static const bool all = nativeExists(0x5F757FE3CEA9DC72ull) && nativeExists(0xCCF4C8D984F88D22ull) && nativeExists(0x5B3F2FC4B516FABCull);
    return all;
}
void gamesRadioTick(bool ours, bool seated, ULONGLONG t) {
    const bool want = g_games == 1 && g_labsEnabled && ours;
    if ((!want && !g_keep.gameOff && !g_games_.asked) || !seated || t < g_games_.look || !gamesRadioKnown()) return;
    g_games_.look = t + 1500;
    const bool on = _UNNAMED::_0x5B3F2FC4B516FABC() != FALSE;
    if (std::exchange(g_games_.asked, false)) {
        toLog("radio: the game's own was switched off, 1.5 s later: " + radioState());
        if (!on) g_keep.gameOff = true, keep();
        else g_games_.no = true, notify("The game's own radio did not go off. Both play now; the game's menu has a volume for its music.");
        return;
    }
    if (want && on && !g_games_.no) {
        toLog("radio: the game's own goes off, before: " + radioState());
        gamesRadio(false), g_games_.asked = true;
    } else if (!want && g_keep.gameOff) {
        if (!on) gamesRadio(true);
        g_keep.gameOff = false, keep();
        toLog("radio: the game's own is given back: " + radioState());
    }
}

// ---- where it goes on ---------------------------------------------------------------------------------------------------------------------
// Told five times a second in memory; the file is written when a song begins, when it goes quiet or off, and else once a minute.
void remember(const vr::Now& n, bool write) {
    static ULONGLONG wrote = 0;
    const ULONGLONG t = GetTickCount64();
    if (n.doing != vr::Doing::playing || n.spoken || n.song.empty()) return;
    if (g_keep.station.empty()) g_keep.station = n.station;  // never chosen: the first one is yours now
    if (g_keep.places.put(n.station, n.song, n.at) || write || t - wrote > 60000) wrote = t, keep();
}

// ---- lists that change --------------------------------------------------------------------------------------------------------------------
std::vector<std::string> g_stations, g_programIds;
std::vector<std::string> g_stationTexts{"-"}, g_programTexts{"The current one"};
void textsOfRow(const int* at, const std::vector<std::string>& texts) {
    for (MenuRow& i : g_book.sheets[RADIO_P].rows)
        if (i.oneOf.at == at) i.oneOf.texts = texts;
}
void stationsAre(std::vector<std::string> names) {
    g_stations = std::move(names);
    g_stationTexts.clear();
    for (size_t i = 0; i < g_stations.size(); ++i) g_stationTexts.push_back(std::to_string(i + 1) + "  " + g_stations[i]);
    if (g_stationTexts.empty()) g_stationTexts.push_back("-");
    const auto it = std::find(g_stations.begin(), g_stations.end(), g_keep.station);
    g_station = it == g_stations.end() ? 0 : static_cast<int>(it - g_stations.begin());
    textsOfRow(&g_station, g_stationTexts);
}
void programsAre(const std::vector<vr::App>& all) {
    g_programIds.assign(1, "");
    g_programTexts.resize(1);
    for (const vr::App& a : all) g_programIds.push_back(a.id), g_programTexts.push_back(vr::cleanName(a.name, 40));
    auto it = std::find(g_programIds.begin(), g_programIds.end(), g_keep.program);
    if (it == g_programIds.end()) {  // yours is not running just now: it stays the chosen one
        g_programIds.push_back(g_keep.program), g_programTexts.push_back(g_keep.programName.empty() ? "?" : g_keep.programName);
        it = g_programIds.end() - 1;
    }
    g_program = static_cast<int>(it - g_programIds.begin());
    textsOfRow(&g_program, g_programTexts);
}
void chooseStation(int i) {
    if (i < 0 || i >= static_cast<int>(g_stations.size())) return;
    g_station = i, g_keep.station = g_stations[static_cast<size_t>(i)], g_stands = false, g_again = true;
    keep();
}
void chooseProgram(int i) {
    if (i < 0 || i >= static_cast<int>(g_programIds.size())) return;
    g_program = i, g_keep.program = g_programIds[static_cast<size_t>(i)], g_keep.programName = i ? g_programTexts[static_cast<size_t>(i)] : "", g_again = true;
    keep();
}

// ---- what you press ----------------------------------------------------------------------------------------------------------------------
enum Go { NEXT, BACK, PAUSE, STATION, LOUDER, QUIETER };
void go(int what) {
    if (!g_on) {
        if (what == PAUSE) g_on = true, g_stands = false;
        else notify("Your own radio is off");
        return;
    }
    g_again = true;
    if (what == LOUDER || what == QUIETER) {
        if (g_source == 1) return notify("A program on this PC keeps the volume you gave it there");
        g_volume = std::clamp(g_volume + (what == LOUDER ? 1 : -1), 0, 9);
        return notify("Your own radio: volume " + std::to_string(10 * (g_volume + 1)) + " %");
    }
    if (g_source == 1) {
        if (what == STATION) chooseProgram((g_program + 1) % static_cast<int>((std::max)(size_t{1}, g_programIds.size())));
        else if (what == PAUSE) programs().toggle();
        else programs().press(what == NEXT ? vr::Press::next : vr::Press::back);
        return;
    }
    if (what == STATION) return chooseStation((g_station + 1) % static_cast<int>((std::max)(size_t{1}, g_stations.size())));
    if (what == PAUSE) return void(g_stands = !g_stands);
    g_stands = false;
    player().step(what == NEXT ? 1 : -1);
}
void keysTick() {
    static bool was[10] = {};
    const bool may = g_on && !g_open && !g_arrange && vhphoneui::g_mode != 2 && vhpanels::g_notes.takes() == 0 && !vhgs::screen();
    for (int i = 0; i < 6; ++i) {
        const int vk = kKeys[static_cast<size_t>(std::clamp(g_keys[i], 0, static_cast<int>(std::size(kKeys)) - 1))];
        const bool down = may && vk && keyHeld(vk);
        if (down && !was[i]) go(i);
        was[i] = down || (vk && was[i] && keyDownRaw(vk));  // held while the menu closed: no press
    }
    // On a pad: one button held, the D-pad does the rest. The right bumper is not among them, with it the D-pad opens the menu.
    constexpr struct { int vk, go; } kPad[] = {{VK_GAMEPAD_DPAD_RIGHT, NEXT}, {VK_GAMEPAD_DPAD_LEFT, BACK}, {VK_GAMEPAD_DPAD_UP, LOUDER}, {VK_GAMEPAD_DPAD_DOWN, QUIETER}};
    const int hold = kPadHold[static_cast<size_t>(std::clamp(g_pad, 0, static_cast<int>(std::size(kPadHold)) - 1))];
    const bool held = may && hold && keyHeld(hold) && !keyHeld(VK_GAMEPAD_RIGHT_SHOULDER);
    for (int i = 0; i < 4; ++i) {
        const bool down = hold && keyHeld(kPad[i].vk);
        if (held && down && !was[6 + i]) go(kPad[i].go);
        was[6 + i] = down;  // the D-pad was down before the other button: no press
    }
}

// ---- the folder --------------------------------------------------------------------------------------------------------------------------
std::filesystem::path folder() {
    if (g_from == 2) return std::filesystem::u8path(g_keep.folder);
    if (g_from == 0) return menuFile(L"radio");
    static const std::filesystem::path music = vr::musicFolder();
    return music;
}
void openFolder() {
    const std::filesystem::path at = folder();
    std::error_code ec;
    if (g_from == 0 && !at.empty()) std::filesystem::create_directories(at, ec);
    if (at.empty() || !std::filesystem::is_directory(at, ec)) return notify("The folder is not there.");
    vhfolders::showFolder(at);
}
// The path you copied in Explorer ("Copy as path" puts it in quotes).
void folderFromClipboard() {
    std::wstring text;
    if (OpenClipboard(nullptr)) {
        if (const HANDLE h = GetClipboardData(CF_UNICODETEXT))
            if (const auto* const at = static_cast<const wchar_t*>(GlobalLock(h))) {
                text.assign(at, wcsnlen(at, (std::min)(GlobalSize(h) / sizeof(wchar_t), size_t{400})));
                GlobalUnlock(h);
            }
        CloseClipboard();
    }
    while (!text.empty() && (text.front() == L'"' || text.front() == L' ')) text.erase(0, 1);
    while (!text.empty() && (text.back() == L'"' || text.back() == L' ' || text.back() == L'\\' || text.back() < 32)) text.pop_back();
    if (text.size() == 2 && text[1] == L':') text += L'\\';
    const std::filesystem::path at(text);
    std::error_code ec;
    if (text.empty() || text.find_first_of(L"\r\n") != std::wstring::npos || !at.is_absolute() || !std::filesystem::is_directory(at, ec))
        return notify("There is no folder in the clipboard. In Explorer: right click on your folder, Copy as path, then press this row again.");
    if (!vr::onThisComputer(at)) return notify(vr::kNotHere);
    g_keep.folder = textcore::fromWide(at.lexically_normal().native()), g_from = 2;
    keep();
    notify("Your radio takes its songs from that folder now");
}

// ---- the rows ----------------------------------------------------------------------------------------------------------------------------
auto g_line = std::make_shared<std::string>();
std::vector<std::string> keyTexts() {
    std::vector<std::string> out{"None"};
    for (size_t i = 1; i < std::size(kKeys); ++i)
        out.push_back(kKeys[i] == VK_MEDIA_NEXT_TRACK ? "Media key: next" : kKeys[i] == VK_MEDIA_PREV_TRACK ? "Media key: back" : kKeys[i] == VK_MEDIA_PLAY_PAUSE ? "Media key: play" : vkName(kKeys[i]));
    return out;
}
void page() {
    MenuSheet& sheet = g_book.sheets[RADIO_P];
    sheet.heading = "Your own radio";
    auto& rows = sheet.rows;
    const auto part = [](int kind, const char* row, const char* text) {
        RdPart p;
        p.kind = kind, p.page = DRIVING_P, p.label = row, p.text = text;
        return p;
    };
    rows.push_back(headline("On air"));
    MenuRow air = captioned("Your own radio");
    air.stands.parts = {part(2, "Your own radio", "ON AIR"), part(0, "Your own radio: back", "BACK"), part(0, "Your own radio: play or pause", "PLAY / PAUSE"), part(0, "Your own radio: next", "NEXT")};
    rows.push_back(std::move(air));
    MenuRow now = captioned("Plays now");
    now.read.live = g_line, now.read.asItIs = true;
    rows.push_back(std::move(now));
    rows.push_back(oneOf("Radio: what it plays", &g_source, {"My own songs", "What plays on this PC"}, [](int) { g_stands = false, g_again = true; }).explain(
        "My own songs: music files of yours, from a folder. What plays on this PC: Spotify, YouTube in your browser or any other player that you have "
        "started yourself. VINC\xC3\x98 only controls that program: it shows the title, presses its media keys and moves its slider in the volume mixer of "
        "Windows with the game. No login, no account, no internet access, and nothing is recorded or saved. In testing."));
    rows.push_back(oneOf("Radio: station", &g_station, g_stationTexts, chooseStation).explain(
        "Each folder in your songs folder is a station, songs beside them are the first one. A station goes on where you left it. In testing."));
    rows.push_back(oneOf("Radio: program on this PC", &g_program, g_programTexts, chooseProgram).explain(
        "Which program is followed. They appear here as soon as they play something. The current one: the one the media keys of your "
        "keyboard would reach. In testing."));
    rows.push_back(oneOf("Radio: volume of my songs", &g_volume, {"10 %", "20 %", "30 %", "40 %", "50 %", "60 %", "70 %", "80 %", "90 %", "100 %"}).explain(
        "How loud your own songs are. While this page is open you hear them on foot too. A program on this PC keeps the volume you gave it "
        "there. In testing."));
    rows.push_back(headline("Your songs"));
    rows.push_back(oneOf("Songs come from", &g_from, {"The menu's radio folder", "The Windows music folder", "A folder of mine"}).explain(
        "MP3, M4A, AAC, WAV, FLAC and WMA, read by Windows itself. Your files are only read, never changed, copied or sent. Songs that exist only in a "
        "cloud, links and drives in a network are left out. In testing."));
    MenuRow open = buttonFor("Open the songs folder", openFolder).explain(
        "Shows the folder in Explorer; the folder radio beside the menu is made if it is not there yet. Each folder in it is a station. A folder called "
        "announcements holds spoken pieces of yours, a file announcements.txt written ones, a line each.");
    open.button.word = "OPEN";
    rows.push_back(std::move(open));
    MenuRow take = buttonFor("Take the folder from the clipboard", folderFromClipboard).explain(
        "For a folder of yours anywhere on this computer. In Explorer: right click on it, Copy as path, then press this row.");
    take.button.word = "TAKE";
    rows.push_back(std::move(take));
    MenuRow anew = buttonFor("Read the songs folder again", [] {
        if (!g_on || g_source != 0) return notify("Your own radio is off, or it plays a program on this PC");
        player().readAgain();
        notify("Your radio reads the folder again");
    }).explain("After you added songs. Songs that could not be played get another chance.");
    anew.button.word = "READ";
    rows.push_back(std::move(anew));
    rows.push_back(oneOf("Radio: order", &g_order, {"Shuffled, none twice", "By name"}).explain("Shuffled: every song comes once before any comes again. In testing."));
    rows.push_back(oneOf("Radio: crossfade", &g_blend, {"Off", "2 seconds", "4 seconds", "8 seconds"}).explain("How long the end of a song and the next one overlap. In testing."));
    rows.push_back(oneOf("Radio: announcements", &g_announce, {"Off", "After every song", "After 3 songs", "After 5 songs"}).explain(
        "Spoken pieces or lines of your own between the songs, like a real station. They come from your folder announcements and your file "
        "announcements.txt; nothing comes with the menu. In testing."));
    rows.push_back(headline("While you play"));
    rows.push_back(oneOf("Radio: where you hear it", &g_where, {"In vehicles", "In vehicles and on foot"}).explain(
        "On foot as if you wore headphones. It waits in the pause menu, in scenes and while the game loads, and it fades when you die or are arrested. In testing."));
    rows.push_back(oneOf("Radio: outside the vehicle", &g_outside, {"Muffled, close to it", "Silent"}).explain(
        "When you get out it plays on in the vehicle: muffled, and gone about 18 m away. For a program on this PC only the volume changes. In testing."));
    rows.push_back(oneOf("Radio: when somebody talks", &g_talk, {"Turned down", "Paused", "Left alone"}).explain(
        "Conversations and calls of the story, and the questions and calls of the mods. In testing."));
    rows.push_back(oneOf("Radio: the program in breaks", &g_breaks, {"Its volume follows the game", "It pauses and goes on", "It is left alone"}).explain(
        "Only for What plays on this PC. Its volume follows the game: turned down in the pause menu, in scenes and on foot, and put back exactly, "
        "also when the menu or the game ends. Behind another window it always has its own volume. In testing."));
    rows.push_back(lab(oneOf("The game's own radio", &g_games, {"Plays on as it is", "Off while mine plays"}),
        "Your radio is an addition, the game's stations stay as they are, and both can play at once. There is no known way to change how loud the game's "
        "radio is from here: switch it off in the vehicle, or use the game's own settings. Off while mine plays asks the game to switch its radio "
        "off and on again. Whether this version does that is not proven; the log says it. In testing."));
    MenuRow widget = captioned("Radio widget");
    widget.stands.page = MISC_P, widget.stands.caption = "Radio widget";
    rows.push_back(std::move(widget));
    rows.push_back(headline("Keys"));
    static const char* const kRows[6] = {"Radio key: next", "Radio key: back", "Radio key: play or pause", "Radio key: station", "Radio key: louder", "Radio key: quieter"};
    const auto texts = keyTexts();
    for (int i = 0; i < 6; ++i)
        rows.push_back(oneOf(kRows[i], &g_keys[i], texts).explain(
            "Works while your radio is on and the menu is closed. The game gets the key as well: choose one it does not use. The media keys reach "
            "a program on this PC by themselves, so choose them for your own songs only. In testing."));
    rows.push_back(oneOf("Radio on the pad", &g_pad, {"Off", "R3 + D-pad", "LB / L1 + D-pad"}).explain(
        "Hold the button (R3 is the right stick, pressed in) and press the D-pad: right next, left back, up louder, down quieter. While your radio is on and the menu is closed. The game "
        "gets both buttons as well. In testing."));
}
void rows() {
    if (g_book.sheets[RADIO_P].rows.empty()) page();
    auto& cars = g_book.sheets[DRIVING_P].rows;
    if (std::none_of(cars.begin(), cars.end(), [](const MenuRow& i) { return i.onOff.at == &g_on; })) {
        cars.push_back(onOff("Your own radio", &g_on, [](bool) { g_stands = false, g_again = true; }).explain(
            "A station of your own in the vehicle: music files from a folder of yours, or the program that plays on this PC, Spotify or YouTube in your "
            "browser for example. The game's stations stay. SET UP leads to everything about it. In testing."));
        cars.push_back(buttonFor("Your own radio: back", [] { go(BACK); }).explain("The beginning of this song; in its first seconds the song before. In testing."));
        cars.push_back(buttonFor("Your own radio: play or pause", [] { go(PAUSE); }).explain("Pauses your radio or goes on. In testing."));
        cars.push_back(buttonFor("Your own radio: next", [] { go(NEXT); }).explain("The next song. In testing."));
    }
    auto& shown = g_book.sheets[MISC_P].rows;
    if (std::none_of(shown.begin(), shown.end(), [](const MenuRow& i) { return i.oneOf.at == &vhgs::g_radioWidget; })) {
        const auto at = std::find_if(shown.begin(), shown.end(), [](const MenuRow& i) { return i.caption == "Weapon widget"; });
        shown.insert(at == shown.end() ? at : at + 1, oneOf("Radio widget", &vhgs::g_radioWidget, {"Off", "When the song changes", "Always"}).explain(
            "Station, title and artist of your own radio, or of the program on this PC it follows. When the song changes: for seven seconds each time, and "
            "when you press one of its keys. Only while your own radio is on. In testing."));
    }
}

// ---- what is shown -----------------------------------------------------------------------------------------------------------------------
std::string say(const char* english) { return vhlang::tr(std::string(english)); }
std::string songLine(const std::string& artist, const std::string& title) { return artist.empty() ? title : artist + " - " + title; }
void showSongs(const vr::Now& n, const vr::Moment& m, const vr::Mix& mix) {
    auto& w = vhgs::g_ra;
    const bool plays = n.doing == vr::Doing::playing;
    w.program = false, w.spoken = n.spoken, w.stands = g_stands || !mix.run;
    w.station = n.station, w.title = !plays ? std::string() : n.line.empty() ? n.title : n.line, w.artist = plays && n.line.empty() ? n.artist : std::string();
    if (w.spoken && w.title.empty()) w.title = n.station;
    w.at = std::floor(n.at), w.length = std::floor(n.length);
    std::string s;
    switch (n.doing) {
        case vr::Doing::off: s = say("Stopped by a fault: switch it off and on"); break;
        case vr::Doing::reading: s = say("Reads the folder ..."); break;
        case vr::Doing::empty: s = say(n.trouble == vr::kNoFolder && g_from == 0 ? "No songs yet: put some into the folder" : n.trouble.empty() ? vr::kNoSongs : n.trouble.c_str()); break;
        case vr::Doing::noDecoder: s = say("This Windows lacks the Media Feature Pack"); break;
        case vr::Doing::noSound: s = say("Windows has no output for sound"); break;
        case vr::Doing::playing: s = g_stands ? say("Paused") + "  \xC2\xB7  " + songLine(n.artist, n.title) : !mix.run ? say(whyQuiet(m)) : songLine(w.artist, w.title); break;
    }
    *g_line = s;
}
void showProgram(const vr::AppsNow& n) {
    auto& w = vhgs::g_ra;
    w.program = true, w.spoken = false, w.stands = !n.plays, w.station = n.name, w.title = n.title, w.artist = n.artist, w.at = w.length = 0.0;
    *g_line = !n.answers ? say("Windows does not say what plays on this PC")
              : n.name.empty() ? (g_keep.program.empty() ? say("Nothing plays on this PC. Start your player.") : g_keep.programName + ": " + say("not running"))
              : n.title.empty() ? n.name : n.name + ": " + songLine(n.artist, n.title);
}

// ---- every tick --------------------------------------------------------------------------------------------------------------------------
int g_ranSource = -1;  // which one runs now, -1 none
struct { int times = 0; ULONGLONG at = 0; uint32_t list = ~0u; } g_begun;  // of that one: how often it was begun, and which of its lists is in the rows
bool mayBegin(ULONGLONG t) {  // it ended by a fault: twice more, not at once
    if (g_begun.times && (g_begun.times >= 3 || t - g_begun.at < 4000)) return false;
    return ++g_begun.times, g_begun.at = t, g_begun.list = ~0u, true;
}
void quiet() {  // everything of the radio is closed and given back
    if (g_ranSource == 0) remember(player().now(), true), player().stop(0);
    if (g_ranSource == 1) programs().stop(0);
    g_ranSource = -1, g_begun = {};
    vhgs::g_ra = {};
    *g_line = say("Off");
}
vr::Wish wishNow() {
    vr::Wish w;
    w.folder = folder(), w.ownName = say("My songs"), w.station = g_keep.station;
    const vr::Places::Place* const left = g_keep.places.of(w.station);
    if (left) w.song = left->song, w.from = left->at;
    w.shuffle = g_order == 0, w.blend = kBlends[static_cast<size_t>(std::clamp(g_blend, 0, 3))], w.announce = kAnnounce[static_cast<size_t>(std::clamp(g_announce, 0, 3))];
    w.volume = vr::earVolume(10 * (std::clamp(g_volume, 0, 9) + 1));
    return w;
}
bool sameWish(const vr::Wish& a, const vr::Wish& b) {  // the song and its second are only what to begin with
    return a.folder == b.folder && a.ownName == b.ownName && a.station == b.station && a.shuffle == b.shuffle && a.blend == b.blend && a.announce == b.announce && a.volume == b.volume;
}
void tick() {
    static uint32_t n = 0;
    static ULONGLONG next = 0, bars = 0;
    if (n++ % 120 == 0) rows();  // again now and then: the pages may have been built anew
    if (n == 1) {
        readKept();
        *g_line = say("Off");
        if (programs().owes()) programs().repay();  // the last run ended while a program was turned down
    }
    if (g_on) keysTick();
    const ULONGLONG t = GetTickCount64();
    if (!g_on) {
        if (g_ranSource >= 0) quiet();
        if (!g_keep.gameOff && !g_games_.asked) return;
    }
    if (g_ranSource == 0 && t >= bars && vhgs::g_ra.card.up(t) && vhgs::motionFull()) bars = t + 80, player().bars(vhgs::g_ra.bars);
    if (t < next && !g_again) return;
    next = t + 200;
    bool seated = false;
    const vr::Moment m = moment(seated);
    if (!g_on) return gamesRadioTick(false, seated, t);
    if (g_ranSource != g_source) quiet(), g_ranSource = g_source;
    auto& w = vhgs::g_ra;
    w.on = true;
    bool ours = false;
    if (g_source == 0) {
        static vr::Wish told;
        const vr::Wish wish = wishNow();
        if (!player().runs()) { if (mayBegin(t)) player().start(told = wish); }
        else if (!sameWish(told, wish)) player().wish(told = wish);
        vr::Mix mix = vr::mixFor(m, choice());
        if (g_stands) mix.run = false, mix.level = 0.f, mix.fadeMs = 250;
        player().aim(mix);
        const vr::Now now = player().now();
        if (now.folders && now.folders != g_begun.list) g_begun.list = now.folders, stationsAre(player().stations());
        static bool ran = false;
        remember(now, std::exchange(ran, mix.run) && !mix.run);
        showSongs(now, m, mix);
        ours = now.doing == vr::Doing::playing && mix.run && mix.level > 0.f;
        w.card.look(w.title.empty() || !mix.run ? w.card.of : now.station + "\n" + std::to_string(now.number), t);  // a song that begins in a break shows when it is heard
    } else {
        vr::AppsWish wish;
        wish.id = g_keep.program;
        wish.share = vr::shareFor(m, choice(), g_breaks == 1 ? vr::Follow::pause : g_breaks == 2 ? vr::Follow::leave : vr::Follow::volume);
        if (programs().runs() || mayBegin(t)) programs().start(wish);
        const vr::AppsNow now = programs().now();
        if (now.list != g_begun.list) g_begun.list = now.list, programsAre(now.apps);
        showProgram(now);
        ours = now.plays;
        w.card.look(w.title.empty() ? w.card.of : now.name + "\n" + now.artist + "\n" + now.title, t);
    }
    if (std::exchange(g_again, false)) w.card.again(t);
    gamesRadioTick(ours, seated, t);
}
void shutdown() {
    if (g_keep.gameOff && !g_gameOutOfReach && gamesRadioKnown()) gamesRadio(true), g_keep.gameOff = false, keep();
    if (g_ranSource == 0) remember(player().now(), true);
    const bool songs = player().stop(400), volumes = programs().stop(1500);
    if (!songs || !volumes) logLine("VINCO: radio: it still puts things back; its code stays until then");
}
}  // namespace vhradio
