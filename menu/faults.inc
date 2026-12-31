// What leads up to a fault: the steps the menu notices by itself, how things stand, and the faults that did not end the game. The pure part
// and the format are in fault_steps.h and fault_report.h, the trail lies in the hook (hook/crash.cpp), the sending is in test_reports.inc.
// Steps with a place of their own in the menu (a row, a page, a teleport) are noted there, with vhfault::step. Here are those one sees by
// looking: what the menu has read for itself already is compared with the look before. Nothing is asked of the game more often than now.
//
// Without an address for the reports (kAddress in test_reports.h) only the steps and the situation are kept, for the crash report on the PC.
// Untested in the game when written (2026-12-26): SETTINGS > Release test > Faults looks at it (release_faults.inc).
namespace vhrt { bool running(); }
namespace vhfaults {
using vhfault::Situation, vhfault::Fault, vhfault::step;

// Written and read on the menu's script only.
struct {
    Situation how;
    std::vector<Fault> all;         // this session's
    size_t noted = 0, told = 0;     // how often one came, and how many of those the list held that was handed over last
    ULONGLONG handedAt = 0;
    uint32_t guards[static_cast<size_t>(vhfault::Guard::count)] = {};
    uint32_t errors = 0;            // of our own mods, also when no report may be made; and the last one, "nil better-life/hospital:16"
    std::string lastError;
} g_f;
const ULONGLONG g_began = GetTickCount64();
uint32_t g_frames = 0;  // of the game since the last count

// ---- the steps ------------------------------------------------------------------------------------------------------------------------------
std::string pageStep(int page) {
    const RdTab* const tab = rdTab(page);
    return "page:" + (page == MAIN ? std::string("home") : tab ? vhfault::pageWord(tab->group, tab->name) : std::string("other"));
}
bool ours(const lh::Mod& m) { return !m.outside && vhfault::isOwnMod(m.folder); }
void noteRow(int page, const std::string& caption) {
    if (page == LUA_P && g_luaMod < g_lua.mods().size() && ours(*g_lua.mods()[g_luaMod])) return step("mod-row:" + g_lua.mods()[g_luaMod]->folder);
    const std::string label = vhfault::g_fixedRows.of(page, vhui::stripLabView(caption));
    step(vhfault::rowStep(label, !label.empty()), label.empty() ? nullptr : label.c_str());
}
const char* rideOf(const Vehicle& car) {  // what the player has just got into
    if (PED::IS_PED_ON_ANY_BIKE(me())) return "bike";
    if (!car.valid()) return "other";
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(car);
    const std::string kind = g_catalogLogger ? g_catalogLogger->Describe("vehicle", "spawn_key64", model).modelClass : std::string();
    switch (vhmore::craftOf(model, kind)) {
        case vhmore::Craft::helicopter: return "heli";
        case vhmore::Craft::plane: return "plane";
        case vhmore::Craft::boat: return "boat";
        default: return kind == "motorcycle" || kind == "bicycle" ? "bike" : kind == "train" ? "other" : "car";
    }
}
int g_stars = -1;
void looked(const vhevents::Seen& now) {  // five times a second, with what the mods are told of anyway
    static vhevents::Seen last;
    static bool any = false;
    std::string& on = g_f.how.state[vhfault::ON];
    if (any && last.alive && !now.alive) step("death");
    if (now.alive && (!any || now.inVehicle != last.inVehicle || on == "unknown")) {
        on = now.inVehicle ? rideOf(vhgs::carNow()) : "foot";
        if (now.inVehicle) step("enter-" + on);
        else if (any && last.inVehicle) step("leave-vehicle");
    }
    if (any && last.body >= 0 && now.body >= 0 && last.body != now.body) step("other-character");
    if (any && now.stars != last.stars) step(now.stars > last.stars ? "stars-up" : "stars-down");
    g_stars = now.stars, g_f.how.state[vhfault::STARS] = vhfault::starsOf(now.stars);
    last = now, any = true;
}

std::set<std::string> g_modsOn;
bool g_modsThere = false;
void readMods(bool tell) {
    std::set<std::string> on;
    size_t foreign = 0;
    std::vector<std::string> own;
    for (const auto& m : g_lua.mods()) {
        if (!m->on) continue;
        on.insert(m->folder);
        if (ours(*m)) own.push_back(m->folder);
        else ++foreign;
    }
    const auto say = [&](const std::string& folder, const char* word) {
        const size_t i = modNumber(folder);
        const bool our = i != SIZE_MAX ? ours(*g_lua.mods()[i]) : std::find(g_f.how.mods.begin(), g_f.how.mods.end(), folder) != g_f.how.mods.end();
        step(our ? std::string(word) + ":" + folder : std::string(word) + "-foreign");
    };
    if (tell) {
        for (const std::string& f : g_modsOn) if (!on.count(f)) say(f, "mod-off");
        for (const std::string& f : on) if (!g_modsOn.count(f)) say(f, "mod-on");
    }
    static ULONGLONG next = 0;
    static size_t plugins = 0;  // of other loaders
    if (const ULONGLONG now = GetTickCount64(); now >= next) {
        next = now + 5000;
        const auto list = vhforeign::list();
        plugins = static_cast<size_t>(std::count_if(list.begin(), list.end(), [](const vhforeign::Row& r) { return r.on; }));
    }
    g_modsOn = std::move(on);
    g_f.how.mods = vhfault::ownModsOf(std::move(own)), g_f.how.foreign = vhfault::foreignOf(foreign + plugins);
}
void modsLoaded() {  // all of them at once: one step, or the trail would hold nothing else
    step("mods-loaded");
    g_modsThere = true, readMods(false);
}

// ---- how things stand -----------------------------------------------------------------------------------------------------------------------
const char* studioNow() {
    return wpstudio::g_open ? "weapon" : wstudio::g_open ? "wardrobe" : istudio::g_open ? "inspector" : cstudio::g_open ? "character" : vstudio::g_open ? "vehicle" : "";
}
std::string screenNow(bool studio) {
    if (!vhgs::ready()) return "unknown";
    const char* const s = vhgs::gameScreen();
    const std::string is = s ? s : "";
    if (is == "front end" || is == "no player yet") return "load";
    if (vhgs::playing() || studio || is == "shop menu") return "play";
    if (!is.empty()) return g_open ? "play" : "pause";  // our own menu can make the world stand, too
    return vhgs::sceneRuns() ? (vhgs::onlyFilmed() ? "play" : "film") : "load";
}
const char* skyNow() {
    const vhgs::Weather w = vhgs::readWeather();
    if (!w.ok) return "unknown";
    using namespace vinco::skies;
    switch (skyNamed(vhgs::weatherName(vhgs::changeOf(w).seen()))) {
        case CLEAR: case PARTLY: return "clear";
        case CLOUDY: case HAZE: return "clouds";
        case FOG: return "fog";
        case DRIZZLE: case RAIN: case HEAVY: case SUNSHOWER: return "rain";
        case STORM: case HURRICANE: return "storm";
        case HAIL: case SAND: return "other";
        default: return "unknown";
    }
}
std::string gameNow() {
    const vhcompat::Build* const b = vhcompat::find(getGameVersion());
    return b ? b->name : "unknown";
}
void readVersions() {
    Situation& h = g_f.how;
    if (!h.version.empty()) return;
    h.version = vhreports::versionId(vhcompat::kVersion, vhcompat::kReleaseStage), h.game = gameNow();
    h.layer = vhlayers::isFamily(vhlayers::Family::vodka) ? "vodka" : vhlayers::isFamily(vhlayers::Family::larp) ? "cnf" : "other";
}
void readSituation() {
    readVersions();
    Situation& h = g_f.how;
    static ULONGLONG slowAt = 0, framesAt = GetTickCount64();
    const ULONGLONG now = GetTickCount64();
    const std::string studio = studioNow(), screen = screenNow(!studio.empty()), before = h.state[vhfault::SCREEN];
    static std::string wasStudio;
    if (studio != std::exchange(wasStudio, studio)) step(studio.empty() ? "studio-closed" : "studio:" + studio);
    if (screen != before && screen != "unknown") step(screen);
    h.state[vhfault::SCREEN] = screen;
    const int mission = vhgs::missionRuns();
    const std::string runs = mission == 1 ? "yes" : mission == 0 ? "no" : "unknown";
    static std::string known;  // the last clear answer: the game says nothing for a moment while it loads
    if (runs != "unknown" && runs != known) {
        if (runs == "yes" || !known.empty()) step(runs == "yes" ? "mission-begin" : "mission-end");
        known = runs;
    }
    h.state[vhfault::MISSION] = runs;
    h.state[vhfault::MENU] = g_open ? "open" : "closed";
    h.played = vhfault::playedOf(now - g_began);
    static ULONGLONG wantedAt = 0;
    static bool arrested = false;
    if (g_stars > 0) wantedAt = now;
    if (wantedAt && now - wantedAt < 30000) {  // nobody is arrested without stars, so the game is not asked at other times
        const Ped p = vhgs::meNow();
        const bool is = p.valid() && PLAYER::IS_PLAYER_BEING_ARRESTED(p, TRUE) != FALSE;
        if (is && !arrested) step("arrest");
        arrested = is;
    }
    static bool dressing = false, changing = false;
    if (const bool is = vinco::dresser::busy(); is != dressing && (dressing = is)) step("outfit-change");
    if (const bool is = vinco::body::changing(); is != changing && (changing = is)) step("model-change");
    static bool testing = false;
    if (const bool is = vhrt::running(); is != testing) testing = is, step(is ? "release-test" : "release-test-end");
    if (now - slowAt < 2000) return;
    slowAt = now;
    // 1 more: a game held at 30 or 60 is measured a little below
    if (now > framesAt) h.state[vhfault::FPS] = vhfault::fpsOf(1.f + static_cast<float>(std::exchange(g_frames, 0)) * 1000.f / static_cast<float>(now - framesAt));
    framesAt = now;
    if (vhgs::ready() && me().valid()) {
        const int hour = CLOCK::GET_CLOCK_HOURS();
        h.state[vhfault::DAY] = hour < 0 || hour > 23 ? "unknown" : hour < 6 || hour >= 20 ? "night" : "day";
        h.state[vhfault::WEATHER] = skyNow();
    }
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof memory;
    h.state[vhfault::MEMORY] = !GlobalMemoryStatusEx(&memory) || !memory.ullTotalPhys ? "unknown" : memory.ullAvailPhys < memory.ullTotalPhys / 10 ? "low" : "ok";
}
void tellSituation() {  // the hook holds it for a crash; written when a word has changed
    static std::string was;
    if (const std::string now = vhfault::lineOf(g_f.how); now != was) ::noteState((was = now).c_str());
}

// ---- the faults ------------------------------------------------------------------------------------------------------------------------------
void caught(Fault f) {
    if (!vhreports::g_reports.offered()) return;
    f.how = g_f.how;
    char text[8192];
    const uint32_t size = ::getSteps(text, sizeof text);
    f.trail = vhfault::trailOf(std::string_view(text, std::min<size_t>(size, sizeof text - 1)));
    if (vhfault::add(g_f.all, f)) ++g_f.noted;
}
std::vector<std::string> filesOf(const std::string& folder) {  // those the mod came with in this build
    std::vector<std::string> out;
    const vhmods::OwnList& list = vhmods::ownList();
    for (size_t i = 0; i < list.count; ++i)
        if (const vhmods::OwnList::Mod& m = list.mods[i]; folder == m.folder)
            for (unsigned k = 0; k < m.count; ++k) out.emplace_back(list.files[m.first + k].path);
    return out;
}
void scriptError(const std::string& folder, const std::string& why) {
    const size_t i = modNumber(folder);
    if (i == SIZE_MAX || !ours(*g_lua.mods()[i])) return;
    Fault f = vhfault::scriptFault(folder, why, filesOf(folder));
    ++g_f.errors, g_f.lastError = f.code + " " + f.at;
    caught(std::move(f));
}
void luaSaid(const std::string& line) {  // "Lua better-life: better life: pets: error 1: pets:12: ..."
    std::string folder;
    if (const std::string why = vhfault::errorOfMod(line, folder); !why.empty()) scriptError(folder, why);
}
void readGuards() {
    for (size_t i = 0; i < std::size(g_f.guards); ++i) {
        const uint32_t now = vhfault::g_guards[i].load(), fresh = now - std::exchange(g_f.guards[i], now);
        if (!fresh) continue;
        Fault f;
        f.kind = vhfault::Kind::guard, f.code = f.at = vhfault::kGuards[i], f.count = static_cast<int>(std::min<uint32_t>(fresh, vhfault::kCountMost));
        caught(std::move(f));
    }
}
void readStall() {
    static ULONGLONG playsSince = 0;
    const std::string& screen = g_f.how.state[vhfault::SCREEN];
    const ULONGLONG now = GetTickCount64();
    if (screen != "play") playsSince = 0;
    else if (!playsSince) playsSince = now;
    if (!vhperf::g_stall.ms) return;
    const vhperf::Stall s = std::exchange(vhperf::g_stall, {});
    if (!vhfault::stallCounts(screen, playsSince ? now - playsSince : 0)) return;
    Fault f;
    f.kind = vhfault::Kind::stall, f.code = vhfault::stallCode(s.ms), f.at = "other";
    if (const uintptr_t at = reinterpret_cast<uintptr_t>(s.code), from = reinterpret_cast<uintptr_t>(g_module); at > from && at - from <= 0xFFFFFFFFu) {
        char place[24];
        snprintf(place, sizeof place, "menu+%llx", static_cast<unsigned long long>(at - from));
        f.at = place;
    }
    caught(std::move(f));
}
// The list goes to a thread of ours, which writes the file when the player has agreed. A new fault at once, a higher count after ten seconds.
void handOver(bool atOnce) {
    static size_t kinds = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_f.told == g_f.noted || (!atOnce && kinds == g_f.all.size() && now - g_f.handedAt < 10000)) return;
    if (!vhreports::keepFaults(g_f.all)) return;  // the one before is still being written: the next tick asks again
    kinds = g_f.all.size(), g_f.told = g_f.noted, g_f.handedAt = now;
}
void scriptEnded() {
    vhfault::guard(vhfault::Guard::menuScript);
    readVersions(), readGuards(), handOver(true);
}

void tick() {
    static ULONGLONG next = 0;
    static bool begun = false;
    ++g_frames;
    if (!std::exchange(begun, true)) step("menu-start");
    if (const ULONGLONG now = GetTickCount64(); now >= next) {
        next = now + 250;
        if (g_modsThere) readMods(true);
        readSituation(), tellSituation();
    }
    readStall(), readGuards(), handOver(false);
}
}  // namespace vhfaults
