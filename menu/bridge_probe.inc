// Release test, part "bridge" (2026-12-22): the game's own menu, seen from ours (menu/game_bridge.inc). Three questions:
//   idle camera  does it come by itself when nobody touches a key, does the row end it, does it stay away for 78 s, and does the game
//                have it again afterwards. Nothing of the test may move meanwhile: keepAwake stands aside (g_idleFree)
//   settings     every known setting read and compared with the game's own file; two switches of the game's display changed and put
//                back within a second, and nothing of it handed to the game, so nothing is saved
//   pages, saves the map opened and closed once through the bridge; the saves only counted
// Nothing in here saves, loads or changes something for good. Part of the release test, which stays for good (menu/release_test.h).
// Included by release_test.inc. Log lines start with "bridge:".
struct BridgeRun {
    bool on = false;
    ULONGLONG film = 0, gone = 0;           // when the idle camera was seen first, and first missing again
    ULONGLONG other = 0, wrong = 0;         // the same by the cinema camera's native, and by the one our table calls the idle camera
    uint32_t counted = 0, limit = 0;
    bool front = true, came = false;
    uint32_t key = 0;                       // the setting that is changed just now, and what it was
    double was = 0;
    std::string opened;
    ULONGLONG openedAt = 0;
    bool mapOurs = false;  // the test asked the game for its map and has not closed it yet
    std::thread guard;                      // closes the map when the script stands still under it
} g_bridgeRun;
std::atomic<bool> g_bridgeGuard{false};
bool idleRuns() { return CAM::IS_CINEMATIC_FIRST_PERSON_VEHICLE_INTERIOR_CAM_RENDERING() != FALSE; }  // the game asks its idle camera here, whatever our table calls it
void bridgeEnd() {
    BridgeRun& r = g_bridgeRun;
    g_bridgeGuard = false;
    if (r.guard.joinable()) r.guard.join();
    if (!r.on) return;
    if (std::exchange(r.mapOurs, false) && vhgame::pageOpen()) {  // a stop while the map the test opened is up: it left it open until 2026-12-26
        std::string why;
        if (!vhgame::close(&why)) line("bridge: closing after the end of the run: " + why);
    }
    if (r.key) {
        std::string why;
        if (!vhgame::set(r.key, r.was, &why)) line("bridge: a setting could not be put back: " + why);
        r.key = 0;
    }
    vhgame::g_teller.changed = 0, vhgame::g_teller.hold = false;
    g_idleFree = false, vhgame::g_idleTest = -1;
    r.on = false;
}
void bridgeLook(ULONGLONG t) {  // once a tick while the camera is measured
    BridgeRun& r = g_bridgeRun;
    vhbridge::IdleClock c;
    if (vhbridge::idleClock(vhgs::at(0), c, vhgame::Rd{})) r.counted = c.counted, r.limit = c.onFoot;
    const bool film = idleRuns();
    if (film && !r.film) r.film = std::max<ULONGLONG>(1, t);
    if (!film && !r.gone) r.gone = std::max<ULONGLONG>(1, t);
    if (CAM::IS_CINEMATIC_CAM_RENDERING() && !r.other) r.other = std::max<ULONGLONG>(1, t);
    if (CAM::IS_CINEMATIC_IDLE_CAM_RENDERING() && !r.wrong) r.wrong = std::max<ULONGLONG>(1, t);
    if (!gameInFront()) r.front = false;
}
std::string bridgeSaw() {
    const BridgeRun& r = g_bridgeRun;
    const auto at = [](ULONGLONG t) { return t ? fmt("%.1f s", static_cast<double>(t) / 1000.0) : std::string("never"); };
    return "idle camera " + at(r.film) + ", cinema camera " + at(r.other) + ", the native our table names idle " + at(r.wrong) + fmt("; the game counts %u ms of %u without a key", r.counted, r.limit);
}
void bridgeBegin() { g_bridgeRun.film = g_bridgeRun.gone = g_bridgeRun.other = g_bridgeRun.wrong = 0, g_bridgeRun.front = true; }
bool bridgeNo(const char* name) {  // no idle camera to measure here
    if (vhgame::idleCamera() >= 0) return false;
    result(rehearsal() ? SKIP : FAIL, name, "the bridge cannot hold it off in this game");
    return true;
}
void addBridgeIdle() {
    add("bridge: does the idle camera come by itself? 80 s without a key", 82000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        if (t == 0) {
            if (bridgeNo("Idle camera: comes by itself")) return true;
            r.on = g_idleFree = true, r.came = false, vhgame::g_idleTest = 0;
            bridgeBegin();
            return false;
        }
        bridgeLook(t);
        if (!(r.film && t - r.film > 2500) && t < 80000) return false;
        r.came = r.film != 0;
        result(r.came ? PASS : r.front ? LOOK : SKIP, "Idle camera: comes by itself",
               bridgeSaw() + (r.came ? "" : r.front ? "; it did not come, so the next answers say little" : "; the game was not in front the whole time"));
        return true;
    });
    shot("idle-camera-runs", [] { return g_bridgeRun.came; });
    add("bridge: the row ends it", 9000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        if (!r.on) return true;
        if (t == 0) {
            vhgame::g_idleTest = 1;
            bridgeBegin();
            return false;
        }
        bridgeLook(t);
        if (!r.came) return true;  // the answer before says why
        if (!r.gone && t < 8000) return false;
        result(r.gone && r.gone <= 3000 ? PASS : FAIL, "Idle camera: the row ends it",
               (r.gone ? fmt("gone after %.1f s", static_cast<double>(r.gone) / 1000.0) : std::string("still there after 8 s")) + fmt(", the bridge says %d (0 held off)", vhgame::idleCamera()));
        return true;
    });
    add("bridge: held off for 78 s without a key", 80000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        if (!r.on) return true;
        if (t == 0) { bridgeBegin(); return false; }
        if (t > 3000) bridgeLook(t);  // the picture fades back before that
        if (t < 78000 && !r.film) return false;
        result(r.film ? FAIL : !r.front ? SKIP : r.came ? PASS : LOOK, "Idle camera: held off", fmt("%.0f s watched; ", static_cast<double>(t) / 1000.0) + bridgeSaw());
        return true;
    });
    add("bridge: the game has it again", 92000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        if (!r.on) return true;
        if (t == 0) {
            vhgame::g_idleTest = 0;
            bridgeBegin();
            return false;
        }
        bridgeLook(t);
        if (r.came && !r.film && t < 90000) return false;
        if (r.came) result(r.film ? PASS : r.front ? FAIL : SKIP, "Idle camera: the game has it again", bridgeSaw() + fmt(", the bridge says %d (1 may start)", vhgame::idleCamera()));
        g_idleFree = false;  // keepAwake holds it off from here on
        return true;
    });
    wait(1500, "bridge: the view comes back");
}
// The newest settings file of the layer, for reading only. Empty: not found, for instance under another layer.
std::string bridgeFile(std::string& which) {
    wchar_t env[MAX_PATH] = {};
    if (!GetEnvironmentVariableW(L"APPDATA", env, MAX_PATH)) return {};
    std::error_code ec;
    std::filesystem::path best;
    std::filesystem::file_time_type when{};
    for (std::filesystem::recursive_directory_iterator it(std::filesystem::path(env) / L"app.skuza.vodka" / L"data", std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        const std::wstring name = it->path().filename().wstring();
        if (it.depth() > 6 || (it.depth() == 1 && name != L"saves")) it.disable_recursion_pending();
        if (name.rfind(L"SARC", 0) == 0) { it.disable_recursion_pending(); continue; }  // the saves are none of our business
        if (it->path().parent_path().parent_path().filename().wstring().rfind(L"SettingsProfileSettings", 0) != 0 || !it->is_regular_file(ec) || name == L"manifest" || name == L"blobs") continue;  // those two only say what lies there
        if (const auto t = it->last_write_time(ec); !ec && (best.empty() || t > when)) best = it->path(), when = t;
    }
    if (best.empty()) return {};
    which = best.parent_path().filename().u8string();
    std::ifstream in(best, std::ios::binary);
    std::string s((std::istreambuf_iterator<char>(in)), {});
    return s.size() < 1000000 ? s : std::string();
}
void bridgeSettings() {
    std::string why, which, odd;
    const uint64_t p = vhgame::block(&why);
    if (!p) return result(rehearsal() ? SKIP : FAIL, "Game settings: read", why);
    const std::string file = bridgeFile(which);
    int read = 0, inFile = 0, equal = 0;
    for (const vhbridge::Def& d : vhbridge::defs()) {
        uint32_t used = 0, saved = 0;
        double f = -1;
        const bool ok = vhbridge::raw(p + vhbridge::kUsed, d, used, vhgame::Rd{}) && vhbridge::raw(p + vhbridge::kSaved, d, saved, vhgame::Rd{});
        const bool there = !file.empty() && vhbridge::inFile(file, d, f);
        read += ok, inFile += there;
        if (ok && there && static_cast<double>(saved) == f) ++equal;
        else if (there) odd += std::string(odd.empty() ? "" : ", ") + d.name;
        line(fmt("bridge: setting %08x \"%s\": in use %u, last saved %u, in the file %.0f, the game's default %u, %u to %u", d.key, d.name, used, saved, f, d.usual, d.low, d.top));
    }
    const int all = static_cast<int>(vhbridge::defs().size());
    result(read == all && vhgame::settings().size() == vhbridge::defs().size() ? PASS : FAIL, "Game settings: read", fmt("%d of %d, %d not saved yet; the game may take changes now: %s", read, all, vhbridge::unsaved(p, vhgame::Rd{}), vhbridge::free(p, vhgame::Rd{}) ? "yes" : "NO"));
    if (file.empty()) result(SKIP, "Game settings: as in the game's file", "no settings file of the layer found");
    else if (file.rfind("ASAV", 0) == 0) result(SKIP, "Game settings: as in the game's file", "this layer keeps the file packed: nothing to compare with");  // VODKA 0.8.1, 2026-12-22
    else if (!inFile) result(SKIP, "Game settings: as in the game's file", "none of them is to be found in " + which + ": this layer writes the file in another way");  // 2026-12-24
    else result(equal == all ? PASS : FAIL, "Game settings: as in the game's file", fmt("%d of %d the same, %d found in ", equal, all, inFile) + which + (odd.empty() ? "" : "; differ: " + odd));
}
// One switch of the game's display the other way round and back. SAYS: a native of the game that answers with this very setting.
void addBridgeFlip(uint32_t key, const char* name, BOOL (*says)()) {
    add(std::string("bridge: ") + name + " changed and put back", 4000, [key, name, says](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        static double changed = -1, back = -1;
        static int natives[3] = {};
        static std::string why;
        const std::string title = std::string("Game settings: ") + name;
        if (t == 0) {
            why.clear(), changed = back = -1;
            vhgame::holdTips(false);  // our own row lets go first; while the test holds the teller it takes nothing
            if (!vhgame::get(key, &r.was)) return result(rehearsal() ? SKIP : FAIL, title, "not readable"), true;
            r.on = true, vhgame::g_teller.hold = true;  // nothing of it is handed to the game
            natives[0] = says() ? 1 : 0;
            r.key = key;
            if (!vhgame::set(key, r.was != 0 ? 0 : 1, &why)) return r.key = 0, result(FAIL, title, "not taken: " + why), true;
            return false;
        }
        if (g_phase == 0) {
            if (t < 400) return false;
            vhgame::get(key, &changed), natives[1] = says() ? 1 : 0;
            if (vhgame::set(key, r.was, &why)) r.key = 0;
            g_phase = 1;
            return false;
        }
        if (t < 800) return false;
        vhgame::get(key, &back), natives[2] = says() ? 1 : 0;
        const uint64_t p = vhgame::block(nullptr);
        const bool ok = back == r.was && changed == (r.was != 0 ? 0 : 1), game = natives[0] == static_cast<int>(r.was) && natives[1] == static_cast<int>(changed) && natives[2] == static_cast<int>(back);
        result(ok && game ? PASS : FAIL, title, fmt("%.0f, changed to %.0f, back at %.0f; the game itself says %d, %d, %d; %d setting(s) not saved", r.was, changed, back, natives[0], natives[1], natives[2], p ? vhbridge::unsaved(p, vhgame::Rd{}) : -1) + (why.empty() ? "" : "; " + why));
        if (!r.key) vhgame::g_teller.changed = 0, vhgame::g_teller.hold = false;
        return true;
    });
}
void addBridge() {
    // Two natives without a name, no argument and a yes or no as answer (hook/native_table.inc): in the game file they read these two bytes.
    addBridgeIdle();
    once("bridge: the game's settings", bridgeSettings);
    addBridgeFlip(0x0459f938, "Tips", [] { return vh::invoke<BOOL>(0xADC73992A7F4D4D9ull); });
    addBridgeFlip(0xab1347a3, "Relationship", [] { return vh::invoke<BOOL>(0x11C1D3EABE30EAC3ull); });
    once("bridge: the saves, only counted", [] {
        std::string why;
        const auto all = vhgame::slots(&why);
        int autos = 0, dated = 0;
        for (const auto& s : all) {
            autos += s.automatic, dated += !s.when.empty();
            line(fmt("bridge: save %d %s \"", s.id, s.detail.c_str()) + s.name + "\" " + (s.when.empty() ? "without a date" : s.when));
        }
        result(all.empty() ? rehearsal() ? SKIP : FAIL : autos == 1 && dated == static_cast<int>(all.size()) ? PASS : LOOK, "Game saves: list",
               fmt("%zu saves, %d with a date, %d by the game itself", all.size(), dated, autos) + (why.empty() ? "" : "; " + why));
    });
    add("bridge: the map opens", 9000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        static std::string why;
        static bool asked = false;
        if (t == 0) {
            r.opened.clear(), r.openedAt = 0, asked = false;
            std::string can;
            for (int i = 0; i < vhgame::PAGES; ++i) can += std::string(i ? ", " : "") + vhgame::kPageWord[i] + (vhgame::canOpen(i, &why) ? " yes" : " no (" + why + ")");
            line("bridge: can be opened: " + can);
            if (rehearsal() || !vhgs::ready()) return result(SKIP, "Game map: opens", "only in the game"), true;
            why.clear();
            r.on = true;
            if (const char* was = vhgame::pageOpen()) return result(FAIL, "Game map: opens", std::string("a page is said to be open already: ") + was), true;
            const int pause = vhgame::keyOf(vhgame::PAGE_PAUSE);
            asked = vhgame::open(vhgame::PAGE_MAP, &why);
            if (!asked) return result(gameInFront() ? FAIL : SKIP, "Game map: opens", why), true;
            g_bridgeGuard = true, r.mapOurs = true;
            if (r.guard.joinable()) r.guard.join();
            r.guard = std::thread([pause] {
                for (int i = 0; i < 1600 && g_bridgeGuard; ++i) Sleep(20);  // 32 s
                if (g_bridgeGuard && vhgame::pageOpen()) line("bridge: the script did not come back under the map, it is closed for it"), vhgame::leavePages(pause);
            });
            return false;
        }
        const char* now = vhgame::pageOpen();
        if (now && !r.openedAt) r.openedAt = t;
        if (now) r.opened = now;
        if (!(now && t - r.openedAt > 1500) && t < 8000) return false;
        std::string seen;
        for (const uint32_t h : {0x01C46AD2u, 0x8646B488u, 0x72417E17u, 0xD18A333Eu, 0x40F57733u, 0x440059D3u, 0x89979773u}) seen += fmt(" %08X %d", h, vhgs::hudShown(h));
        const char* s = vhgs::readScreen();
        line(std::string("bridge: under the map the game says \"") + (s ? s : "world") + "\"; shown (1), not (0), unknown (-1):" + seen);
        result(r.opened == "map" ? PASS : r.openedAt ? LOOK : FAIL, "Game map: opens", r.openedAt ? "\"" + r.opened + "\"" + fmt(" after %.1f s", static_cast<double>(r.openedAt) / 1000.0) : "no page of the game within 8 s");
        return true;
    });
    shot("game-map", [] { return g_bridgeRun.openedAt != 0; });
    add("bridge: the map closes", 9000, [](ULONGLONG t) {
        BridgeRun& r = g_bridgeRun;
        if (!r.openedAt) return true;
        static std::string why;
        if (t == 0) { why.clear(); r.mapOurs = false; if (!vhgame::close(&why)) line("bridge: closing: " + why); g_bridgeGuard = false; return false; }
        if (vhgame::pageOpen() && t < 8000) return false;
        result(!vhgame::pageOpen() ? PASS : FAIL, "Game map: closes", !vhgame::pageOpen() ? fmt("back in the game after %.1f s", static_cast<double>(t) / 1000.0) : "still open after 8 s" + (why.empty() ? "" : ": " + why));
        return true;
    });
    once("bridge: everything as before", [] {
        bridgeEnd();
        const int idle = vhgame::idleCamera();
        line(fmt("bridge: at the end the idle camera is %s, the row is %s", idle == 0 ? "held off" : idle == 1 ? "allowed" : "not reachable", vhgame::g_noIdle ? "on" : "off"));
    });
}
