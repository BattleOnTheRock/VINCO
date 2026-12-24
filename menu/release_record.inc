// Release test, the recorder (2026-12-22): while the test runs it writes down as much as it can beside the checks.
//   recording.tsv  one line a second: which step, frame times, place, health, vehicle, weather, police, body, clothes
//   mods.txt       every status row of every running Lua mod, whenever its text changes
//   setup\         the settings the run began with
// All in the run's own folder. It only reads: about 45 game functions a second, one page of the mods a second.
// Included by release_test.inc after its own steps.
struct Recorder {
    std::ofstream rows, mods;
    std::map<std::string, std::string> said;         // mod > page > row, and its last text
    std::map<std::string, std::pair<double, int>> slow;  // step: longest frame in ms, frames over 50 ms
    LARGE_INTEGER last{};
    double hz = 0.0, sum = 0.0, worst = 0.0, allMs = 0.0, allWorst = 0.0;
    int frames = 0, allFrames = 0, lines = 0, told = 0, errors = 0;
    size_t mod = 0, page = 0;
    ULONGLONG next = 0, wide = 0;
    std::string outfit;
} g_rec;
void recMods() {  // one page of one running mod a call, round and round
    auto& mods = g_lua.mods();
    for (size_t tries = 0; tries <= mods.size(); ++tries) {
        if (g_rec.mod >= mods.size()) { g_rec.mod = 0, g_rec.page = 0; if (mods.empty()) return; }
        const lh::Mod& m = *mods[g_rec.mod];
        if (m.on && g_rec.page < m.pages.size()) break;
        ++g_rec.mod, g_rec.page = 0;
    }
    if (g_rec.mod >= mods.size() || !mods[g_rec.mod]->on || g_rec.page >= mods[g_rec.mod]->pages.size()) return;
    const size_t i = g_rec.mod, p = g_rec.page++;
    g_lua.refresh(g_lua.generation(), i, p);
    if (i >= mods.size() || !mods[i]->on || p >= mods[i]->pages.size()) { ++g_rec.errors; return; }
    for (const lh::Item& it : mods[i]->pages[p].rows) {
        if (it.kind != lh::Item::STATUS || !it.text) continue;
        const std::string key = mods[i]->name + " > " + mods[i]->pages[p].heading + " > " + it.label;
        std::string& was = g_rec.said[key];
        if (was == *it.text) continue;
        was = *it.text, ++g_rec.told;
        g_rec.mods << fmt("%.0f s\t", static_cast<double>(clockNow() - g_began) / 1000.0) << key << "\t" << was << "\n";
    }
}
void recBegin() {
    g_rec = {};
    std::error_code ec;
    std::filesystem::create_directories(g_folder / L"setup" / L"better-life", ec);
    filecore::settle();
    for (const wchar_t* f : {L"VINCO_Settings.ini", L"VINCO_LuaMods.ini", L"VINCO_Widgets.ini", L"VINCO_Body.ini", L"VINCO_Looks.ini"})
        std::filesystem::copy_file(dataFolder() / f, g_folder / L"setup" / f, std::filesystem::copy_options::overwrite_existing, ec);
    std::filesystem::copy_file(scriptsFolder() / L"better-life" / L"store.json", g_folder / L"setup" / L"better-life" / L"store.json", std::filesystem::copy_options::overwrite_existing, ec);
    g_rec.rows.open(g_folder / L"recording.tsv", std::ios::binary);
    g_rec.mods.open(g_folder / L"mods.txt", std::ios::binary);
    g_rec.rows << "s\tstep\tfps\tlongest frame ms\tx\ty\tz\theading\tspeed\thealth\tin air\tin water\tinterior\tvehicle\tvehicle speed\tengine\tbody health\thour\tminute\train\tweather\t"
                  "stars\tscore\tincident\tevasion\tpursuers\tthreat\tafter you\twitnesses\tpeople 80 m\tofficers\tofficers fighting\tnearest officer m\tin view of\t"
                  "size\tclothes warm\tjacket\tuniform\tpieces\tmirror shown\tmirror calls\treversing camera\tmods running\n";
    LARGE_INTEGER hz{};
    QueryPerformanceFrequency(&hz);
    g_rec.hz = static_cast<double>(hz.QuadPart);
    std::string on;
    for (const auto& m : g_lua.mods()) if (m->on) on += (on.empty() ? "" : ", ") + m->name;
    line("recording: mods that run: " + (on.empty() ? std::string("none") : on));
}
void recTick() {
    if (!g_rec.rows.is_open()) return;
    LARGE_INTEGER t{};
    QueryPerformanceCounter(&t);
    const std::string step = g_steps.empty() ? std::string("-") : g_steps.front().say;
    if (g_rec.last.QuadPart) {
        const double ms = static_cast<double>(t.QuadPart - g_rec.last.QuadPart) * 1000.0 / g_rec.hz;
        g_rec.sum += ms, ++g_rec.frames, g_rec.worst = std::max(g_rec.worst, ms);
        g_rec.allMs += ms, ++g_rec.allFrames, g_rec.allWorst = std::max(g_rec.allWorst, ms);
        if (ms > 50.0) {
            auto& s = g_rec.slow[step];
            s.first = std::max(s.first, ms), ++s.second;
        }
    }
    g_rec.last = t;
    const ULONGLONG now = clockNow();
    if (now < g_rec.next) return;
    g_rec.next = now + 1000;
    const Ped p = me();
    if (!p.valid()) return;
    static const bool law = nativeExists(0xC6083B9EAAA46238ull) && nativeExists(0x336FF3B161B9577Aull) && nativeExists(0x6CD3654A4EA32D06ull) && nativeExists(0xD12B57E626BBC4B2ull) &&
                            nativeExists(0xCCDE4ED762A365A5ull) && nativeExists(0xB7E09B7422A029FEull);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const Vehicle v = myVehicle();
    int cops = 0, fighting = 0, inView = 0;
    float nearest = -1.f;
    std::vector<Entity> people;
    vhgs::nearbyPeopleShared(80.f, 48, &people);  // the scan the mods share
    for (const Entity& q : people) {
        if (!ENTITY::DOES_ENTITY_EXIST(q) || !policePed(q)) continue;
        const float d = distanceBetween(ENTITY::GET_ENTITY_COORDS(q, FALSE), at);
        if (nearest < 0.f || d < nearest) nearest = d;
        if (++cops > 6) continue;
        fighting += PED::IS_PED_IN_COMBAT(q, p) != FALSE;
        inView += ENTITY::HAS_ENTITY_CLEAR_LOS_TO_ENTITY(q, p, TRUE, FALSE) != FALSE;
    }
    const int incident = law ? vh::invoke<int>(0xC6083B9EAAA46238ull, p, 0, FALSE) : -9;
    if (now >= g_rec.wide) {  // the clothes: every five seconds
        g_rec.wide = now + 5000;
        lh::Game::Outfit o;
        g_rec.outfit = g_luaGame.outfit(p, &o) ? fmt("%.2f\t%d\t%s\t%d", o.warm, o.jacket, o.uniform.c_str(), o.pieces) : std::string("?\t?\t?\t?");
    }
    int running = 0;
    for (const auto& m : g_lua.mods()) running += m->on;
    std::string say = step;
    std::replace(say.begin(), say.end(), '\t', ' ');
    g_rec.rows << fmt("%.0f\t", static_cast<double>(now - g_began) / 1000.0) << say
               << fmt("\t%.0f\t%.1f", g_rec.sum > 0.0 ? g_rec.frames * 1000.0 / g_rec.sum : 0.0, g_rec.worst)
               << fmt("\t%.1f\t%.1f\t%.1f\t%.0f\t%.1f\t%d\t%d\t%d\t%d", at.x, at.y, at.z, headingDeg(p), ENTITY::GET_ENTITY_SPEED(p), ENTITY::GET_ENTITY_HEALTH(p),
                      ENTITY::IS_ENTITY_IN_AIR(p) != FALSE, ENTITY::IS_ENTITY_IN_WATER(p) != FALSE, INTERIOR::GET_INTERIOR_FROM_ENTITY(p))
               << "\t" << (v.valid() ? vehicleModelName(ENTITY::GET_ENTITY_MODEL(v)) : std::string("-"))
               << (v.valid() ? fmt("\t%.1f\t%.2f\t%.2f", ENTITY::GET_ENTITY_SPEED(v), VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v), VEHICLE::GET_VEHICLE_BODY_HEALTH(v)) : std::string("\t-\t-\t-"))
               << fmt("\t%d\t%d\t%.2f\t%08X", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES(), MISC::GET_RAIN_LEVEL(), static_cast<uint32_t>(MISC::GET_PREV_WEATHER_TYPE_HASH_NAME()))
               << fmt("\t%d\t%d\t%d\t%d", PLAYER::GET_PLAYER_WANTED_LEVEL(p), law ? LAW::GET_WANTED_SCORE(p) : -9, incident, law && incident >= 0 ? vh::invoke<int>(0x336FF3B161B9577Aull, p, 0, FALSE) : -9)
               << (law ? fmt("\t%d\t%d\t%d", static_cast<int>(vh::invoke<Hash>(0x6CD3654A4EA32D06ull, p)), vh::invoke<int>(0xD12B57E626BBC4B2ull, p), vh::invoke<BOOL>(0xCCDE4ED762A365A5ull, p) != FALSE) : std::string("\t-9\t-9\t-9"))
               << fmt("\t%d\t%zu\t%d\t%d\t%.0f\t%d", LAW::ARE_WITNESSES_ACTIVE(p) != FALSE, people.size(), cops, fighting, nearest, inView)
               << fmt("\t%.3f\t", sizeOf(p)) << g_rec.outfit
               << fmt("\t%d\t%u\t%d\t%d\n", vhgs::g_rm.shown, vhgs::g_rm.counts[0], vhgs::g_rearPic || vhgs::g_rearHandle >= 0, running);
    ++g_rec.lines;
    g_rec.sum = g_rec.worst = 0.0, g_rec.frames = 0;
    recMods();
    if (g_rec.lines % 10 == 0) g_rec.rows.flush(), g_rec.mods.flush();  // there even after a crash
}
void recEnd() {
    if (!g_rec.rows.is_open()) return;
    g_rec.rows.close(), g_rec.mods.close();
    std::vector<std::pair<std::string, std::pair<double, int>>> slow(g_rec.slow.begin(), g_rec.slow.end());
    std::sort(slow.begin(), slow.end(), [](const auto& a, const auto& b) { return a.second.first > b.second.first; });
    std::string s;
    for (size_t i = 0; i < slow.size() && i < 10; ++i) s += fmt("%s%s %.0f ms (%d over 50)", i ? "; " : "", slow[i].first.c_str(), slow[i].second.first, slow[i].second.second);
    line("recording: longest frames by step: " + (s.empty() ? std::string("none over 50 ms") : s));
    result(g_rec.lines > 0 ? PASS : FAIL, "Recording beside the test", fmt("recording.tsv %d lines, mods.txt %d lines from %zu status rows, %d mod pages gave an error; %.0f fps on average, longest frame %.0f ms",
           g_rec.lines, g_rec.told, g_rec.said.size(), g_rec.errors, g_rec.allMs > 0.0 ? g_rec.allFrames * 1000.0 / g_rec.allMs : 0.0, g_rec.allWorst));
}
