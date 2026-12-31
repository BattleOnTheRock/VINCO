// Release test, part "World map names" (2026-12-22): does menu/map_camera.h read the map of the pause menu rightly in this
// game, and do the names of menu/map_names.inc lie on it. It presses the game's own key for the map once (or asks you to open
// the map), looks, zooms and moves it, takes pictures with crosses at places whose position is known, and closes it again.
// It reads the game and changes nothing in it; three markers with a street's name are put on the map and taken away again.
// Whether the game's scripts run on under its map is one of the questions, so the part with the open map has a thread of its own
// that calls no native; the step only waits for it. Log lines start with "map:".
// Where the names sit is measured (2026-12-22): two dozen of the game's own markers stand at places of the names pack, the test looks
// for them in the picture of the map at several zoom levels and compares with where a name of that place is drawn (map_check.h). Every
// single marker is in map-positions.tsv beside the report. In the rehearsal outside the game the same runs on a pretended map (map_fake.h).
// TEMPORARY, goes before the release with the rest of the release test. Included by release_test.inc.
struct MapPlan {  // what the thread is told
    float x = 0, y = 0;   // you
    bool waypoint = false;
    float wx = 0, wy = 0;
    int key = 0;          // the game's key for the map, 0 not known
};
struct {
    bool set = false;
    std::thread worker;
    std::vector<int> ids;  // the three markers
    std::vector<vhmaplabels::Row> places;  // where a marker stands to be measured
    std::vector<int> marks;                // those markers
    float height = 0;
    bool goal = false;                     // a waypoint of the test's own is set
} g_mapRun;
std::atomic<bool> g_mapStop{false}, g_mapDone{true};
std::atomic<int> g_mapAsk{0}, g_mapTicks{0};  // ask: 1 open the map, 2 close it; ticks: of the step, that is of the game's scripts
std::mutex g_mapLock;
std::vector<Result> g_mapResults;    // of the thread, handed to the report by the step
std::vector<Station> g_mapPictures;
std::atomic<bool> g_marksWanted{true}, g_marksStand{false};  // the markers to be measured: the thread asks, the step puts and takes them
vhmapfake::Map g_mapFake;            // the rehearsal's map, of the thread alone
int mapMs(int ms) { return rehearsal() ? std::max(1, ms / 20) : ms; }

void mapTell(int verdict, const std::string& name, const std::string& detail) {
    std::lock_guard<std::mutex> lock(g_mapLock);
    g_mapResults.push_back({verdict, "World map: " + name, detail});
}
bool mapWait(int ms) {  // false: the test is being stopped
    for (int t = 0; t < mapMs(ms) && !g_mapStop; t += 10) Sleep(10);
    return !g_mapStop;
}
// A key or the wheel, for the game. Only while it is the window in front.
void mapKey(int vk, bool up) {
    if (rehearsal()) {  // never a real key outside the game
        if (up && (vk == 'V' || vk == VK_ESCAPE)) g_mapFake.open = vk == 'V' && !g_mapFake.open;
        if (up && (vk == 'A' || vk == 'D')) g_mapFake.x += (vk == 'D' ? 60.f : -60.f) * g_mapFake.metres;
        return;
    }
    if (!up && !gameInFront()) return;
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk), in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0u) | ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0u);
    SendInput(1, &in, sizeof(in));
}
void mapPress(int vk, int ms) {  // always let go, also when the test is stopped meanwhile
    mapKey(vk, false);
    mapWait(ms);
    mapKey(vk, true);
}
void mapWheel(int steps) {
    if (rehearsal()) return g_mapFake.wheel(steps);
    for (int i = 0; i < std::abs(steps) && !g_mapStop && gameInFront(); ++i) {
        INPUT in{};
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = MOUSEEVENTF_WHEEL, in.mi.mouseData = static_cast<DWORD>(steps > 0 ? WHEEL_DELTA : -WHEEL_DELTA);
        SendInput(1, &in, sizeof(in));
        mapWait(50);
    }
}
void mapPicture(const std::string& name) {
    static int number = 0;
    if (rehearsal()) return line("map: no picture of " + name + ": a rehearsal");
    const HWND w = GetForegroundWindow();
    RECT r{};
    if (g_mapStop || !w || !gameInFront()) { ++g_shotBad; line("map: no picture of " + name + ": the game is not in front"); return; }
    const auto before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // real pixels, as in shot()
    GetWindowRect(w, &r);
    std::string file = fmt("map-%02d-", ++number);
    for (const char c : name) file += isalnum(static_cast<unsigned char>(c)) ? c : '_';
    file = file.substr(0, 100) + ".jpg";
    const int way = vhshot::write(r, g_folder / file, 2560);
    if (before) SetThreadDpiAwarenessContext(before);
    way ? ++g_shotGood : ++g_shotBad;
    line((way ? "map: PICTURE " : "map: NO picture ") + file + " - " + name);
    if (!way) return;
    std::lock_guard<std::mutex> lock(g_mapLock);
    g_mapPictures.push_back({"world map: " + name, file});
}
// The key the game layer has for the pad's View button, which opens the map: from the same file as the phone's key.
int mapOpenKey() {
    if (rehearsal()) return 'V';
    std::ifstream in(vhlayers::keyFile().file);
    static const char* const kNames[] = {"map", "openmap", "view", "back", "select", "touchpad"};
    int best = static_cast<int>(std::size(kNames)), key = 0;
    std::string text, from;
    for (vhkeywords::Line one; std::getline(in, text);) {
        if (!vhkeywords::lineOf(text, one)) continue;
        const auto keys = vhkeywords::keysOf(one.keys, vhkeywords::KEYS_ONLY);  // we press it ourselves: no mouse
        for (int i = 0; i < best && !keys.empty(); ++i)
            if (one.action == kNames[i]) best = i, key = keys.front().code, from = one.action;
    }
    if (!key && runsOnVodka()) key = 'V', from = "nothing in the file, V is VODKA's own";
    line(fmt("map: the game's key for the map: %d (%s)", key, key ? from.c_str() : "not found: you are asked to open it"));
    return key;
}

// ---- the thread: everything while the map is open -------------------------------------------------------------------------
struct MapLook {
    vhmaplabels::MapCamera cam;
    float w = 0, h = 0;
    MapLook() { cam.start(reinterpret_cast<uintptr_t>(getGameBase())); }
    vhmaplabels::Seen now() {
        if (rehearsal()) return pretended();
        return vhmap::windowSize(w, h) ? cam.now(w, h) : vhmaplabels::Seen{};
    }
    static vhmaplabels::Seen pretended() {
        vhmaplabels::Seen s;
        s.open = s.usable = g_mapFake.open, s.step = s.open ? vhmaplabels::READ : vhmaplabels::CLOSED;
        s.view = g_mapFake.view(), s.centre[0] = g_mapFake.x, s.centre[1] = g_mapFake.y, s.zoom = g_mapFake.metres;
        s.stated[0] = s.view.w, s.stated[1] = s.view.h, s.middle[0] = s.view.w / 2, s.middle[1] = s.view.h / 2;
        return s;
    }
    float scale() {  // metres to a pixel in the middle of the map
        const auto s = now();
        return s.usable ? vhmap::metresPerPixel(s.view, s.centre[0], s.centre[1]) : 0.f;
    }
    bool until(int ms, bool (*good)(const vhmaplabels::Seen&), ULONGLONG* took = nullptr) {
        const ULONGLONG from = GetTickCount64();
        while (!g_mapStop) {
            const ULONGLONG t = GetTickCount64() - from;
            if (good(now())) { if (took) *took = t; return true; }
            if (t > static_cast<ULONGLONG>(ms)) return false;
            Sleep(5);
        }
        return false;
    }
};
bool mapIsOpen(const vhmaplabels::Seen& s) { return s.open; }
bool mapIsReady(const vhmaplabels::Seen& s) { return s.usable && !s.opening; }
bool mapIsShut(const vhmaplabels::Seen& s) { return s.step == vhmaplabels::CLOSED; }
void mapWrite(const vhmaplabels::Seen& s, const char* when) {
    const auto& c = s.view.c;
    line(fmt("map: %s: %s, usable %d, opening %d, building plan %d; centre %.1f %.1f %.1f, zoom %.3f, heading %.4f rad, cursor %.0f %.0f", when, vhmaplabels::kSteps[std::clamp(s.step, 0, vhmaplabels::STEPS - 1)],
             s.usable, s.opening, s.inside, s.centre[0], s.centre[1], s.centre[2], s.zoom, s.heading, s.cursor[0], s.cursor[1]));
    line(fmt("map: %s: size stated %.0f x %.0f, used %.0f x %.0f; the middle comes out at %.1f %.1f", when, s.stated[0], s.stated[1], s.view.w, s.view.h, s.middle[0], s.middle[1]));
    if (s.step == vhmaplabels::READ)
        line(fmt("map: %s: matrix %.6g %.6g %.6g %.6g | %.6g %.6g %.6g %.6g | %.6g %.6g %.6g %.6g | %.6g %.6g %.6g %.6g", when, c[0][0], c[0][1], c[0][2], c[0][3], c[1][0], c[1][1], c[1][2], c[1][3],
                 c[2][0], c[2][1], c[2][2], c[2][3], c[3][0], c[3][1], c[3][2], c[3][3]));
}
void mapShut(MapLook& look, const MapPlan& plan) {
    if (mapIsShut(look.now())) return;
    for (const int vk : {plan.key, static_cast<int>(VK_ESCAPE)}) {
        if (!vk) continue;
        mapPress(vk, 90);
        if (look.until(2500, mapIsShut) || g_mapStop) return;
    }
    g_mapAsk = 2;
    look.until(30000, mapIsShut);
    g_mapAsk = 0;
}
void mapZoomTo(MapLook& look, float want) {  // metres to a pixel; 0: the whole state
    if (want <= 0.f) return mapWheel(-34), void(mapWait(900));
    for (int i = 0; i < 40 && !g_mapStop; ++i) {
        const float now = look.scale();
        if (now <= 0.f) return;
        const bool in = now > want * 1.2f, out = now < want * 0.8f;
        if (!in && !out) break;
        mapWheel(in ? 1 : -1);
        mapWait(90);
    }
    mapWait(800);
}
// ---- measuring
bool mapGrab(vhmapcheck::Image& img) {
    if (rehearsal()) { img = g_mapFake.picture(g_marksStand, GetTickCount()); return true; }
    const HWND w = GetForegroundWindow();
    if (!w || !gameInFront()) return false;
    const auto before = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    RECT r{};
    POINT zero{};
    vhshot::Picture p;
    const bool ok = GetClientRect(w, &r) && ClientToScreen(w, &zero) && (OffsetRect(&r, zero.x, zero.y), vhshot::grab(r, 2560, p)) != 0;  // the names fill the client area
    if (before) SetThreadDpiAwarenessContext(before);
    if (ok) img.w = p.w, img.h = p.h, img.stride = p.stride, img.px = std::move(p.px);
    return ok;
}
bool mapMarks(bool stand) {  // asks the step for them; false: the game's scripts do not run now
    g_marksWanted = stand;
    for (int i = 0; i < 60 && g_marksStand != stand && !g_mapStop; ++i) Sleep(25);
    return g_marksStand == stand;
}
struct MapMeasured { std::vector<vhmapcheck::Level> levels; std::string table; float height = 0; int pairs = 0; };
void mapMeasure(MapLook& look, const char* when, bool scripts, MapMeasured& m) {
    using namespace vhmapcheck;
    const auto& places = g_mapRun.places;
    if (g_mapStop || places.empty()) return;
    vhmap::g_blank = true;  // our names and crosses would be found instead of the markers
    if (scripts) mapMarks(true);
    mapWait(450);
    Image with, without;
    const auto seen = look.now();
    bool two = seen.usable && mapGrab(with) && scripts && mapMarks(false);
    if (two) {
        mapWait(450);
        two = mapGrab(without);
        const auto after = look.now();
        two = two && after.usable && !std::memcmp(&after.view, &seen.view, sizeof(seen.view));  // the map stood still
        mapMarks(true);
    }
    vhmap::g_blank = false;
    if (with.px.empty()) return line(std::string("map: measuring, ") + when + ": no picture of the map");
    const float w = static_cast<float>(with.w), h = static_cast<float>(with.h);
    std::vector<Spot> all, spots;
    std::vector<int> which;
    // The markers stand at your height, the names lie on the map's plane. Close in the map is tilted, and 4 m were 18 pixels (2026-12-27):
    // so each marker is looked for where one at its height belongs
    auto view = seen.view;
    if (!rehearsal()) view.z = g_mapRun.height;
    for (const auto& p : places) {
        Spot s{-1e6f, -1e6f};
        if (!view.project(p.x, p.y, w, h, s.x, s.y)) s = {-1e6f, -1e6f};
        all.push_back(s);
    }
    const int reach = std::clamp(with.h * 44 / 1080, 30, 80);
    for (const int i : usable(all, with.w, with.h, reach)) spots.push_back(all[static_cast<size_t>(i)]), which.push_back(i);
    std::vector<Found> found;
    if (two) for (const Spot& s : spots) found.push_back(byDifference(with, without, s, reach));
    else found = byLikeness(with, spots, reach);
    const float metres = vhmap::metresPerPixel(seen.view, seen.centre[0], seen.centre[1]) * 1080.f / h;  // of this picture
    const Level l = levelOf(metres, spots, found, w / 2, h / 2);
    for (size_t i = 0; i < spots.size(); ++i) {
        const auto& p = places[static_cast<size_t>(which[i])];
        m.table += fmt("%s\t%.3f\t%s\t%.1f\t%.1f\t%.1f\t%.1f\t", when, metres, two ? "two pictures" : "one picture", p.x, p.y, spots[i].x, spots[i].y) +
                   (found[i].ok ? fmt("%.1f\t%.1f\t%.1f\t%d\t", found[i].dx, found[i].dy, std::hypot(found[i].dx, found[i].dy), found[i].size) : std::string("\t\tnot found\t\t")) + p.name + "\n";
    }
    line(fmt("map: measuring, %s: %.2f metres a pixel, %zu of %zu places can be measured, %d markers found from %s, middle of them %.1f right %.1f down, worst single one %.1f px, scale %+.2f %%", when, metres,
             spots.size(), places.size(), l.spots, two ? "two pictures" : "one picture", l.dx, l.dy, l.worst, l.grows * 100.f));
    if (l.spots >= 3) m.levels.push_back(l);
    m.height = h, m.pairs += two;
}
void mapMeasuredTell(const MapMeasured& m) {
    if (!m.table.empty())
        writeFileAtomic(g_folder / L"map-positions.tsv", "level\tmetres a pixel\tway\tx\ty\tname drawn at x\tname drawn at y\tgame's marker right of it\tgame's marker below it\tpixels off\tsize\tname\n" + m.table);
    const auto a = vhmapcheck::answerOf(m.levels, m.height);
    if (!a.levels)
        return mapTell(LOOK, "names sit where the game puts its markers", g_mapRun.places.empty() ? std::string("no names pack near you: nothing to measure") :
                       std::string("not measured: the markers were not found in the pictures. The crosses on the pictures have to do; map-positions.tsv lists where they were looked for"));
    std::string each;
    for (const auto& l : m.levels) each += fmt("; %.2f m/px: %d markers, %.1f right %.1f down, worst %.1f", l.metres, l.spots, l.dx, l.dy, l.worst);
    mapTell(a.good ? PASS : FAIL, "names sit where the game puts its markers",
            (a.apart ? fmt("%.1f px off on the closest level (%.1f m right, %.1f m down of the real place); the marker's own middle is %.1f right %.1f down of its place", a.offPixels, a.east, a.south, a.iconX, a.iconY)
                     : fmt("only one zoom level: %.1f px right, %.1f px down, the marker's own shape is in that", a.iconX, a.iconY)) +
                fmt("; a single one at most %.1f px from the rest%s. In the picture's pixels, %.0f high", a.worst, each.c_str(), m.height));
}
// ---- the places of the mods (map_places.inc): pictures of the whole state, the city and the streets, and the mouse is led to one of them. That
// the number read as the map's pointer follows the mouse is measured by it
vhmap::PlacesSeen mapPlacesNow() {
    std::lock_guard<std::mutex> lock(vhmap::g_placesLock);
    return vhmap::g_placesSeen;
}
void mapMouse(float dx, float dy) {
    if (g_mapStop || !gameInFront()) return;
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = std::lround(dx), in.mi.dy = std::lround(dy), in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(in));
}
bool mapPointAt(MapLook& look, const float (&aim)[2], float& off) {  // parts of the window; the pointer is led there by small moves
    float gain = 1.f;  // pixels of the pointer for one of the mouse, found out on the way
    for (int i = 0; i < 90 && !g_mapStop; ++i) {
        const auto s = look.now();
        if (!s.usable) return false;
        const float dx = aim[0] * s.view.w - s.cursor[0], dy = aim[1] * s.view.h - s.cursor[1];
        off = std::hypot(dx, dy) * 1440.f / s.view.h;
        if (off < 6.f) return true;
        const float share = std::min(1.f, 160.f / std::max(1.f, std::hypot(dx, dy)));
        const float mx = std::clamp(dx * share / gain, -200.f, 200.f), my = std::clamp(dy * share / gain, -200.f, 200.f);
        mapMouse(mx, my);
        mapWait(60);
        const auto after = look.now();
        const float went = std::hypot(after.cursor[0] - s.cursor[0], after.cursor[1] - s.cursor[1]), sent = std::hypot(std::round(mx), std::round(my));
        if (sent >= 4.f && went >= 2.f) gain = std::clamp(went / sent, 0.2f, 8.f);
        if (i == 3) line(fmt("map: places: the mouse went %.0f, the pointer %.0f pixels", sent, went));
    }
    return false;
}
bool mapClickAt(MapLook& look, const float (&aim)[2]) {
    float off = 0;
    if (!(aim[0] > 0) || !mapPointAt(look, aim, off)) return false;
    mapWait(300);  // the menu's tick has taken the button by now
    if (g_mapStop || !gameInFront()) return false;  // never a click into another window
    INPUT in{};
    in.type = INPUT_MOUSE, in.mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    SendInput(1, &in, sizeof(in));
    mapWait(90);
    in.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(1, &in, sizeof(in));
    mapWait(500);
    return true;
}
// Our own list in place of the game's: every click by the mouse, as a player does it.
void mapListSession(MapLook& look) {
    vhmap::g_placesForce = 2;
    mapWait(600);
    const auto a = mapPlacesNow();
    mapPicture("list, as it comes");
    const bool one = mapClickAt(look, a.kind);
    const auto b = mapPlacesNow();
    mapPicture("list, one kind clicked");
    const bool two = mapClickAt(look, a.kind);
    const auto c = mapPlacesNow();
    mapTell(!one || !two ? SKIP : std::abs(b.hidden - a.hidden) == 1 && c.hidden == a.hidden && look.now().open ? PASS : FAIL, "our list: a click hides a kind, a second one brings it back",
            fmt("hidden: %d, %d, %d; the pointer counts as on the list: %d", a.hidden, b.hidden, c.hidden, b.over ? 1 : 0));
    const auto was = look.now();
    if (mapClickAt(look, a.open)) {
        const auto d = mapPlacesNow();
        mapPicture("list, the places of a kind");
        mapTell(d.listed >= 0 ? PASS : FAIL, "our list: the places of a kind", fmt("kind %d", d.listed));
        if (d.listed >= 0 && mapClickAt(look, d.place)) {
            mapWait(1500);
            const auto s = look.now();
            const float from = std::hypot(was.centre[0] - d.to[0], was.centre[1] - d.to[1]), left = std::hypot(s.centre[0] - d.to[0], s.centre[1] - d.to[1]);
            mapPicture("list, the map sent to a place");
            mapTell(left < 60.f || left < from * 0.2f ? PASS : FAIL, "our list: the map goes to the place you click", fmt("its middle was %.0f m away, now %.0f m", from, left));
        }
        mapClickAt(look, mapPlacesNow().up);
    }
    if (mapClickAt(look, mapPlacesNow().game)) {
        const auto e = mapPlacesNow();
        const float gyms[2] = {0.029f, 0.287f};
        mapClickAt(look, gyms);
        mapWait(800);
        mapPicture("list, the game's own back");
        mapTell(e.theirs ? LOOK : FAIL, "our list: the game's own can be had back", "picture \"list, the game's own back\": its list is open, none of our symbols on it, our small tab under its symbols");
        mapClickAt(look, mapPlacesNow().game);
        mapPicture("list, ours again");
        mapTell(!mapPlacesNow().theirs ? PASS : FAIL, "our list: and ours comes back", "");
    }
}
void mapPlacesSession(MapLook& look) {
    if (rehearsal()) return;
    vhmap::g_placesForce = 3;
    std::string each;
    static constexpr struct { const char* name; float scale; } kViews[] = {{"whole state", 0.f}, {"city", 3.f}, {"streets", 0.9f}};
    vhmap::g_layoutUs = 0;
    int most = 0;
    for (const auto& v : kViews) {
        if (g_mapStop || !look.now().open) return;
        mapZoomTo(look, v.scale);
        const auto s = mapPlacesNow();
        mapPicture(std::string("places, ") + v.name);
        most = std::max(most, s.symbols);
        const std::string row = fmt("%s: %d places in the picture, %d symbols, %d dots, %d names, %d kinds in the legend and %d more", v.name, s.places, s.symbols, s.dots, s.names, s.rows, s.more);
        line("map: places, " + row + fmt("; legend %.0f %.0f %.0f %.0f, layout up to %.1f ms", s.legend[0], s.legend[1], s.legend[2], s.legend[3], vhmap::g_layoutUs / 1000.0));
        each += (each.empty() ? "" : "; ") + row;
    }
    mapTell(most ? LOOK : FAIL, "the places of the mods", each + ". Pictures \"places, ...\": no heap of symbols, the legend free and readable, nothing over the game's own panels");
    const auto to = mapPlacesNow();
    if (to.aimed.empty()) return mapTell(SKIP, "a place says its name when you point at it", "no symbol near the middle");
    float off = 0;
    const bool there = mapPointAt(look, to.aim, off);
    mapWait(400);
    const auto now = mapPlacesNow();
    mapPicture("places, the pointer on one");
    line(fmt("map: places: aimed at %s at %.3f %.3f, the pointer came to %.0f px of it, the card says %s and lies at %.0f %.0f %.0f %.0f", to.aimed.c_str(), to.aim[0], to.aim[1], off, now.pointed.empty() ? "nothing" : now.pointed.c_str(),
             now.card[0], now.card[1], now.card[2], now.card[3]));
    mapTell(!there ? SKIP : now.pointed == to.aimed ? PASS : FAIL, "a place says its name when you point at it",
            there ? fmt("%.0f px beside it: %s", off, now.pointed.empty() ? "no card" : now.pointed.c_str()) : fmt("the mouse did not bring the map's pointer there, it stayed %.0f px away", off));
    if (there) mapTell(LOOK, "the game's ring is where the card thinks", "picture \"places, the pointer on one\": the ring of the game lies round the symbol with the white edge, the card beside it");
    // what they cost while the map moves
    vhmap::g_layoutUs = 0;
    const int before = vhmap::g_frames;
    const ULONGLONG from = GetTickCount64();
    mapKey('D', false);
    mapWait(500);
    mapPicture("places, moving");
    mapWait(400);
    mapKey('D', true);
    const double rate = (vhmap::g_frames - before) * 1000.0 / static_cast<double>(std::max<ULONGLONG>(1, GetTickCount64() - from));
    mapTell(vhmap::g_layoutUs < 12000 && rate > 15 ? PASS : FAIL, "what the places cost", fmt("%.0f times a second while it moved, the slowest layout %.1f ms", rate, vhmap::g_layoutUs / 1000.0));
    mapListSession(look);
    vhmap::g_placesForce = 0;
}
void mapSession(const MapPlan& plan) {
    using namespace vhmaplabels;
    while (g_shotBusy && mapWait(20)) {}
    MapLook look;
    Seen s = look.now();
    mapWrite(s, "before");
    if (s.open) return mapTell(FAIL, "it counts as closed while you play", "it counts as open: the place of the switch is wrong, the rest is left out");
    mapTell(s.step == CLOSED ? PASS : FAIL, "it counts as closed while you play", kSteps[s.step]);
    // open it
    if (plan.key) mapPress(plan.key, 90);
    bool open = plan.key && look.until(4000, mapIsOpen);
    if (!open && !g_mapStop) {
        const char* screen = vhgs::readScreen();
        line(std::string("map: our key did not open it; the game shows: ") + (screen ? screen : "the game itself"));
        g_mapAsk = 1;
        open = look.until(45000, mapIsOpen);
        g_mapAsk = 0;
    }
    if (g_mapStop) return;
    if (!open) {
        mapPicture("no open map was seen");
        return mapTell(SKIP, "open", "no open map was seen within 45 s. If the picture shows the map, the place of the switch is wrong");
    }
    ULONGLONG took = 0;
    const bool ready = look.until(3000, mapIsReady, &took);
    s = look.now();
    mapWrite(s, "open");
    if (!ready) {
        mapPicture("open, but not read");
        mapTell(FAIL, "its view can be read", std::string(kSteps[std::clamp(s.step, 0, STEPS - 1)]) + fmt("%s, stated %.0f x %.0f, the middle at %.1f %.1f", s.opening ? ", still opening" : "", s.stated[0], s.stated[1], s.middle[0], s.middle[1]));
        return mapShut(look, plan);
    }
    mapTell(PASS, "its view can be read", fmt("%llu ms after it opened, heading %.3f rad", static_cast<unsigned long long>(took), s.heading));
    mapWait(700);
    mapPicture("just opened, marker with a street name under the middle");
    int most = vhmap::g_names;
    // do the game's scripts run under the map
    const int ticks = g_mapTicks, frames = vhmap::g_frames;
    if (!mapWait(2000)) return mapShut(look, plan);
    const int ran = g_mapTicks - ticks;
    MapMeasured measured;
    const bool scripts = ran > 0;
    mapMeasure(look, "as it opened", scripts, measured);
    mapTell(LOOK, "scripts under the open map", fmt("%d ticks in 2 s%s; the names were handed in %d times", ran, ran ? "" : ": they stand still, so the names need their own thread", vhmap::g_frames - frames));
    // the middle
    s = look.now();
    const float offX = s.middle[0] * 2 - s.view.w, offY = s.middle[1] * 2 - s.view.h;
    mapTell(s.usable && std::fabs(offX) <= 8 && std::fabs(offY) <= 8 ? PASS : FAIL, "its middle is the middle of the picture", fmt("%.1f and %.1f pixels off, at %.0f x %.0f", offX / 2, offY / 2, s.view.w, s.view.h));
    // crosses at places we know
    {
        std::lock_guard<std::mutex> lock(vhmap::g_lock);
        const Vector3 airport = travelGoal<travelGoalAt("Vice City International Airport")>();
        vhmap::g_crosses = {{plan.x, plan.y, "you"}, {airport.x, airport.y, "airport"}, {-8389.9f, 2292.5f, "Crude Islands"}};
        if (plan.waypoint) vhmap::g_crosses.push_back({plan.wx, plan.wy, "your waypoint"});
    }
    mapWait(500);
    mapPicture("crosses near");
    // zoom
    mapWheel(-30);
    mapWait(700);
    const float one = look.scale();
    most = std::max(most, vhmap::g_names.load());
    mapWrite(look.now(), "zoomed out");
    mapPicture("crosses, zoomed out");
    mapMeasure(look, "zoomed out", scripts, measured);
    mapWheel(14);
    mapWait(700);
    mapMeasure(look, "half way in", scripts, measured);
    mapPicture("half way in, names and markers");
    mapWheel(10);
    mapWait(700);
    mapMeasure(look, "closer", scripts, measured);
    mapWheel(26);
    mapWait(700);
    const float two = look.scale(), wide = std::max(one, two), close = std::min(one, two);
    most = std::max(most, vhmap::g_names.load());
    mapWrite(look.now(), "zoomed in");
    mapPicture("zoomed in");
    mapMeasure(look, "zoomed in", scripts, measured);
    mapMeasuredTell(measured);
    if (close > 0 && wide > close * 1.1f) mapTell(PASS, "the zoom", fmt("from %.2f to %.2f metres a pixel; small streets are named from %.1f on", wide, close, kShown[6]));
    else mapTell(SKIP, "the zoom", fmt("the wheel did not zoom it (%.2f and %.2f metres a pixel)", one, two));
    if (!rehearsal()) mapTell(most > 0 ? LOOK : FAIL, "crosses and names lie where they should", fmt("up to %d names at once; a cross each on your arrow, the airport, Crude Islands%s", most, plan.waypoint ? " and your waypoint" : ""));
    // move it, with four delays
    mapWheel(-12);
    mapWait(500);
    {
        std::lock_guard<std::mutex> lock(vhmap::g_lock);
        vhmap::g_crosses.clear();
    }
    vhmap::g_layoutUs = 0;
    float moved = 0;
    int handed = 0, turn = 0;
    ULONGLONG spent = 0;
    for (const int delay : {0, 20, 40, 60}) {
        const Seen a = look.now();
        if (g_mapStop || !a.open) break;  // no walking about if the map went away
        vhmap::g_delayMs = delay;
        const int before = vhmap::g_frames;
        const ULONGLONG from = GetTickCount64();
        const int vk = turn++ % 2 ? 'A' : 'D';
        mapKey(vk, false);
        mapWait(500);
        mapPicture(fmt("moving, names %d ms behind", delay));
        mapWait(300);
        mapKey(vk, true);
        spent += GetTickCount64() - from, handed += vhmap::g_frames - before;
        const Seen b = look.now();
        if (a.usable && b.usable) moved = std::max(moved, std::hypot(b.centre[0] - a.centre[0], b.centre[1] - a.centre[1]));
        mapWait(400);
    }
    vhmap::g_delayMs = vhmap::kDelayMs;
    const double rate = spent ? handed * 1000.0 / static_cast<double>(spent) : 0;
    if (rehearsal()) mapTell(moved > 5.f ? PASS : FAIL, "it moves with A and D", fmt("%.0f m", moved));
    else if (moved > 5.f) {
        mapTell(LOOK, "the names stay with the moving map", fmt("moved %.0f m; four pictures with 0, 20, 40 and 60 ms: in which do the names sit on their streets", moved));
        mapTell(vhmap::g_layoutUs < 8000 && rate > 15 ? PASS : FAIL, "what the names cost", fmt("%.0f times a second while it moved, the slowest layout %.1f ms; painting: the \"overlay: ... repaints\" lines of the log", rate, vhmap::g_layoutUs / 1000.0));
    } else mapTell(SKIP, "the names stay with the moving map", fmt("A and D did not move it (%.1f m)", moved));
    mapTell(LOOK, "the game's own panels", "do names lie over the legend, the filter list or the key prompts? If so they need a margin there");
    mapPlacesSession(look);
    // close it: how long the names stay behind
    if (plan.key) {
        mapKey(plan.key, false);
        mapWait(90);
        mapKey(plan.key, true);
    }
    if (look.until(3000, mapIsShut) || (mapShut(look, plan), mapIsShut(look.now()))) {
        const ULONGLONG from = GetTickCount64();
        while (vhmap::g_shown && GetTickCount64() - from < 1000 && !g_mapStop) Sleep(2);
        const ULONGLONG gone = GetTickCount64() - from;
        mapTell(!vhmap::g_shown && gone <= 100 ? PASS : FAIL, "the names go with the map", fmt("%llu ms after it closed", static_cast<unsigned long long>(gone)));
    } else mapTell(FAIL, "the names go with the map", "the map did not close");
    mapWrite(look.now(), "after");
}
void mapThread(MapPlan plan) {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    try {
        mapSession(plan);
        if (g_mapStop) {  // stopped with the map open: one press of its key closes it, no more waiting
            MapLook look;
            if (plan.key && look.now().open) mapKey(plan.key, false), Sleep(90), mapKey(plan.key, true);
        }
    } catch (const std::exception& e) {
        mapTell(FAIL, "the test itself", e.what());
    }
    if (SUCCEEDED(co)) CoUninitialize();
    g_mapDone = true;
}

// ---- a destination of the test's own: no native is known that sets one, so the map is opened and its own key pressed ------
std::atomic<int> g_mapGoal{0};  // 0 on its way, 1 the key was pressed on the open map, -1 it did not come to that
void mapGoalThread(MapPlan plan) {
    int went = -1;
    try {
        MapLook look;
        if (plan.key) mapPress(plan.key, 90);
        if (plan.key && look.until(4000, mapIsOpen) && look.until(3000, mapIsReady)) {
            mapWait(700);
            mapPress('D', 700);  // away from you, a few hundred metres
            mapWait(500);
            mapPress(VK_LSHIFT, 120);  // "set destination" in the row of keys at the bottom right
            mapWait(900);
            mapPicture("a destination for the test");
            went = 1;
        }
        mapShut(look, plan);
    } catch (const std::exception& e) {
        line(std::string("map: a destination: ") + e.what());
    }
    g_mapGoal = went, g_mapDone = true;
}

// ---- the steps ------------------------------------------------------------------------------------------------------------
void mapWorkerStop() {
    g_mapStop = true;
    if (g_mapRun.worker.joinable()) g_mapRun.worker.join();
    g_mapAsk = 0;
    vhmap::g_delayMs = vhmap::kDelayMs, vhmap::g_blank = false;
    std::lock_guard<std::mutex> lock(vhmap::g_lock);
    vhmap::g_crosses.clear();
}
void mapGoal(const std::string& name) {  // the step: afterwards there is a waypoint, or the log says why not
    add(name, 30000, [](ULONGLONG t) {
        g_quiet = true;
        if (t == 0) {
            if (HUD::IS_WAYPOINT_ACTIVE()) return true;  // you have one: that will do, and it stays
            if (vhmap::usable() != vhmap::OK) return line("map: a destination: the map cannot be read here"), true;
            mapWorkerStop();
            MapPlan plan;
            plan.key = mapOpenKey();
            g_mapRun.set = true;
            g_mapStop = false, g_mapDone = false, g_mapAsk = 0, g_mapGoal = 0;
            g_mapRun.worker = std::thread(mapGoalThread, plan);
            return false;
        }
        if (!g_mapDone) return false;
        if (g_mapRun.worker.joinable()) g_mapRun.worker.join();
        const bool there = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
        if (!there && t < 25000 && g_mapGoal > 0) return false;  // it may take a moment
        g_mapRun.goal = there;
        line(fmt("map: a destination: the key was pressed %s, a waypoint is %s", g_mapGoal > 0 ? "on the open map" : "NOT, the map did not open", there ? "set" : "NOT there"));
        g_mapGoal = 0;
        return true;
    });
}
void mapGoalAway() {  // only the test's own
    if (!std::exchange(g_mapRun.goal, false)) return;
    HUD::SET_WAYPOINT_OFF();
    line(fmt("map: the test's destination is %s", HUD::IS_WAYPOINT_ACTIVE() ? "STILL there" : "gone"));
}
void mapMarksStep(bool stand) {
    if (g_marksStand == stand) return;
    for (const int id : g_mapRun.marks) g_luaGame.markerGone(id);
    g_mapRun.marks.clear();
    if (stand)
        for (const auto& p : g_mapRun.places)
            if (const int id = g_luaGame.markerMake(vec(p.x, p.y, g_mapRun.height), joaat("blip_style_objective"), Entity{})) g_mapRun.marks.push_back(id);
    g_marksStand = stand;
}
// Real places of the pack round you, in rings, so that there are some on every zoom level.
std::vector<vhmaplabels::Row> mapPlaces(const std::vector<vhmaplabels::Row>& pack, float x, float y) {
    using namespace vhmaplabels;
    std::vector<Row> out;
    for (const float ring : {170.f, 480.f, 1300.f, 3600.f})
        for (int i = 0; i < 6; ++i) {
            const float a = 1.0471976f * (static_cast<float>(i) + (out.size() % 2 ? 0.5f : 0.f)), wx = x + std::cos(a) * ring, wy = y + std::sin(a) * ring;
            const Row* best = nullptr;
            float closest = ring * 0.45f;
            for (const Row& r : pack) {
                if (isWide(r.kind) || r.kind == vhmaplabels::WATER) continue;
                const float d = std::hypot(r.x - wx, r.y - wy);
                bool taken = d >= closest;
                for (const Row& o : out) taken = taken || std::hypot(o.x - r.x, o.y - r.y) < ring * 0.4f;
                if (!taken) closest = d, best = &r;
            }
            if (best) out.push_back(*best);
        }
    return out;
}
int mapMarkersAway() {  // how many are still there
    int left = 0;
    mapMarksStep(false);
    for (const int id : g_mapRun.ids) g_luaGame.markerGone(id);
    for (const int id : g_mapRun.ids) left += HUD::DOES_BLIP_EXIST(id) != FALSE;
    g_mapRun.ids.clear();
    return left;
}
void mapEnd() {
    if (!g_mapRun.set) return;
    mapWorkerStop();
    // A stop between the key on the map and the end of that step: the waypoint is the test's own (the step begins only when you have none).
    if (g_mapGoal.exchange(0) > 0 && HUD::IS_WAYPOINT_ACTIVE()) g_mapRun.goal = true;
    mapGoalAway();
    mapMarkersAway();
    vhmap::g_probe = false, vhmap::g_placesForce = -1;
    vhmap::placesSet("release test", {});
    g_mapRun.set = false;
}
void mapNote(int what) {
    vhnote::Note n;
    n.kind = vhnote::ALARM, n.title = "World map", n.seconds = 12.f;
    n.text = what == 1 ? "Please open the map now, and do not touch it any more" : "Please close the map now";
    vhpanels::push(n);
}
void addMap() {
    if (!rehearsal() && vhmap::usable() != vhmap::OK) {
        once("world map", [] { result(vhmap::usable() == vhmap::HOOK ? FAIL : SKIP, "World map names", vhmap::reasonText(vhmap::usable())); });
        return;
    }
    once("world map: ready", [] {
        setMenuOpen(false);
        mapEnd();
        g_mapRun.set = true, vhmap::g_probe = true, vhmap::g_placesForce = 0;  // first the names by themselves
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        // three markers that carry the game's own text of a street: the other way to a name on the map
        std::ifstream in(dataFolder() / L"mapnames" / L"10-leonida.tsv", std::ios::binary);
        const auto pack = vhmaplabels::readPack(std::string(std::istreambuf_iterator<char>(in), {}));
        if (vhmap::g_placesOf.empty()) {  // no mod gives any: some of the names have to do
            std::vector<vhmapplaces::Place> some;
            static const char* const kinds[] = {"Towns", "Districts", "Bays and rivers", "Streets"};
            for (const auto& r : pack) {
                const int k = r.kind == vhmaplabels::TOWN ? 0 : r.kind == vhmaplabels::STREET ? 3 : r.kind == vhmaplabels::WATER ? 2 : 1;
                some.push_back({r.name, kinds[k], "for the release test", r.x, r.y, std::max(0, vhplace::find(k == 0 ? "pin" : k == 1 ? "bag" : k == 2 ? "drop" : "car")), k * 2, k == 1});
            }
            vhmap::placesSet("release test", std::move(some));
        }
        line(fmt("map: places from %zu lists", vhmap::g_placesOf.size()));
        std::set<uint32_t> used;
        for (const auto& r : pack) {
            if (r.kind != vhmaplabels::STREET || !r.label || used.size() >= 3 || !used.insert(r.label).second) continue;
            const Vector3 spot = vec(at.x + 150.f * static_cast<float>(used.size() - 1), at.y, at.z);  // the first under the middle of the map
            const int id = g_luaGame.markerMake(spot, joaat("blip_style_store"), Entity{});
            const bool named = id && g_luaGame.markerLook(id, lh::Game::Look::label, r.label);
            if (id) g_mapRun.ids.push_back(id);
            line(fmt("map: marker %d, %.0f m east of you, text %08X (%s): %s", id, spot.x - at.x, r.label, r.name.c_str(), named ? "named" : "NOT named"));
        }
        g_mapRun.places = mapPlaces(pack, at.x, at.y), g_mapRun.height = at.z;
        g_mapFake = {};
        g_mapFake.x = at.x, g_mapFake.y = at.y;
        for (const auto& p : g_mapRun.places) g_mapFake.markers.push_back({p.x, p.y});
        g_marksWanted = true;
        mapMarksStep(true);
        line(fmt("map: %zu markers stand at %zu places of the names pack, to be measured", g_mapRun.marks.size(), g_mapRun.places.size()));
        if (g_mapRun.ids.empty()) line("map: no marker made: the pack is missing or the game gives none");
    });
    wait(2300, "the names are read");
    add("world map: hands off, it opens by itself", 240000ull * static_cast<ULONGLONG>(std::max(1, rehearsal())), [](ULONGLONG t) {
        g_quiet = true;  // no banner over the map
        ++g_mapTicks;
        // A mod has handed its own in after the start: ours only lay over them, and over the game's names (2026-12-26).
        if (vhmap::g_placesOf.size() > 1 && vhmap::g_placesOf.count("release test")) vhmap::placesSet("release test", {});
        if (t) mapMarksStep(g_marksWanted);
        if (t == 0) {
            const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
            MapPlan plan;
            Vector3 way{};
            plan.x = at.x, plan.y = at.y, plan.key = mapOpenKey();
            if (readWaypointPlace(&way)) plan.waypoint = true, plan.wx = way.x, plan.wy = way.y;
            g_mapStop = false, g_mapDone = false, g_mapAsk = 0;
            {
                std::lock_guard<std::mutex> lock(g_mapLock);
                g_mapResults.clear(), g_mapPictures.clear();
            }
            g_mapRun.worker = std::thread(mapThread, plan);
            return false;
        }
        static int asked = 0;
        const int ask = g_mapAsk;
        if (ask != asked && (asked = ask) != 0) mapNote(ask);
        return g_mapDone.load();
    });
    once("world map: markers go", [] {
        const bool whole = g_mapDone;
        mapWorkerStop();
        for (const Result& r : g_mapResults) result(r.verdict, r.name, r.detail);
        for (const Station& p : g_mapPictures) g_stations.push_back(p);
        g_mapResults.clear(), g_mapPictures.clear();
        if (!whole) result(FAIL, "World map: the test itself", "it took too long and was stopped");
        const size_t made = g_mapRun.ids.size();
        const int left = mapMarkersAway();
        result(made == 0 || left ? FAIL : PASS, "World map: markers are made and go again", fmt("%zu of 3 made, %d still there", made, left));
        if (made) result(LOOK, "World map: a marker says the street's name", "picture \"just opened\": which text stands at the marker under the middle, and in which language");
        mapEnd();
    });
}
