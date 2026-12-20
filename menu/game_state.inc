// game_state.inc (2026-12-19) - what the game shows (pause, shop, message box), a small weather widget, parked-car and
// scenario-people density, the game camera's field of view and teleport on a map click. Game build 1.0.2.1 only.
//
// Sources: addresses and field offsets are facts from VODKA's notes (skuza-oss/vodka 0.8.1, GPL-3.0: facts only, no
// code taken): mouselook.rs (pause flags, HUD table), rain.rs (weather blend), hooks.rs (population getters). The
// field-of-view method (one store instruction, a jump to a stub, only the final frame widened) follows VI-FirstPerson
// (erfet, MIT) and gta6-fov-wheel (MIT); the stub and the filter are our own code (fov_stub.asm, vhFovFilter below).
// All reads here are SEH-guarded direct reads of the game image's own data: no VirtualQuery in a loop, at most every
// 250 ms for the screen state and once a second for the widget.
#include <intrin.h>

extern "C" void vhFovStub();
extern "C" uint64_t vhFovReturn;

namespace vhgs {
uint8_t* g_image = nullptr;

bool ready() {
    static int state = 0;
    if (state == 0) {
        state = -1;
        if (vhcompat::known() && getGameBase()) {
            g_image = static_cast<uint8_t*>(getGameBase());
            state = 1;
        }
    }
    return state == 1;
}
uint64_t at(uint32_t rva) { return reinterpret_cast<uint64_t>(g_image) + rva; }
bool pointerOk(uint64_t p) { return vhwallet::plausiblePointer(p); }

// One SEH-guarded read of a plain value (no C++ object in this frame).
template <typename T>
bool rd(uint64_t address, T& out) {
    __try {
        out = *reinterpret_cast<const volatile T*>(address);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
bool bytesAt(uint64_t address, const uint8_t* want, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        uint8_t b = 0;
        if (!rd(address + i, b) || b != want[i]) return false;
    }
    return true;
}

// ---- Screen state: pause flags and the HUD's pause / shop components (VODKA mouselook.rs) -----------------------
constexpr uint32_t kUiFrontend = 0x09848C01, kUserPause = 0x0ABBE2E0, kMenuPause = 0x0ABBE2E1, kSysPause = 0x07446278,
                   kExtraPause = 0x07453ED0, kModalMgr = 0x09E24DF8, kLocalPlayer = 0x0AB56E38, kHudMgr = 0x0999ABD8,
                   kHudStdStateVfn = 0x04DF8430;
constexpr uint32_t kHudPauseMenu = 0x01C46AD2, kHudShopMenu = 0x4CE02008;

// 1 shown, 0 not shown, -1 unknown. The HUD manager keeps (hash, component) pairs sorted by hash.
int hudShown(uint32_t hash) {
    uint64_t mgr = 0, entries = 0;
    uint16_t count = 0;
    if (!rd(at(kHudMgr), mgr) || !pointerOk(mgr) || !rd(mgr + 0x20, entries) || !rd(mgr + 0x28, count)) return -1;
    if (count < 1 || count > 4096 || !pointerOk(entries)) return -1;
    size_t lo = 0, hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        const uint64_t entry = entries + mid * 16;
        uint32_t h = 0;
        if (!rd(entry, h)) return -1;
        if (h < hash) { lo = mid + 1; continue; }
        if (h > hash) { hi = mid; continue; }
        uint64_t comp = 0, vtable = 0, fn = 0;
        if (!rd(entry + 8, comp) || !pointerOk(comp) || !rd(comp, vtable) || !pointerOk(vtable) || !rd(vtable + 0x28, fn) ||
            fn != at(kHudStdStateVfn))
            return -1;
        uint8_t state = 0;
        uint16_t zero = 0;
        uint32_t vis = 0;
        if (!rd(comp + 0x3A, state) || !rd(comp + 0x38, zero)) return -1;
        if (state != 2 || zero != 0) return 0;
        if (!rd(comp + 0x34, vis)) return -1;
        return ((vis & 2) != 0 || (vis & 1) == 0) ? 1 : 0;
    }
    return -1;
}

const char* readScreen() {
    auto flag = [](uint32_t rva) { uint8_t v = 0; return rd(at(rva), v) && v != 0; };
    if (flag(kUiFrontend)) return "front end";
    if (flag(kUserPause)) return "paused";
    if (flag(kMenuPause)) return "pause menu";
    if (flag(kSysPause)) return "system pause";
    uint64_t player = 0;
    if (!rd(at(kLocalPlayer), player) || player == 0) return "no player yet";
    if (hudShown(kHudPauseMenu) == 1) return "pause menu";
    if (hudShown(kHudShopMenu) == 1) return "shop menu";
    uint32_t extra = 0;
    if (rd(at(kExtraPause), extra) && extra != 0) return "paused";
    uint64_t modal = 0;
    uint32_t open = 0;
    if (rd(at(kModalMgr), modal) && pointerOk(modal) && rd(modal + 0x14, open) && open != 0) return "message box";
    return nullptr;
}

const char* g_screen = nullptr;
ULONGLONG g_screenAt = 0;
int g_screenLogs = 0;
// What the game shows over the world, nullptr in the world. Cached for 250 ms; changes are logged (first 40).
const char* screen() {
    if (!ready()) return nullptr;
    const ULONGLONG now = GetTickCount64();
    if (now - g_screenAt < 250) return g_screen;
    g_screenAt = now;
    const char* s = readScreen();
    if (s != g_screen && (!s || !g_screen || strcmp(s, g_screen) != 0) && g_screenLogs < 40) {
        ++g_screenLogs;
        logLine((std::string("ViceMenu: game screen: ") + (s ? s : "world")).c_str());
    }
    g_screen = s;
    return s;
}

// ---- Memory near the game image (for the jump stub and the density values) --------------------------------------
uint8_t* g_near = nullptr;
uint8_t* nearPage() {
    static bool tried = false;
    if (g_near || tried || !ready()) return g_near;
    tried = true;
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    const uintptr_t low = reinterpret_cast<uintptr_t>(g_image) & ~(gran - 1);
    const uintptr_t high = (reinterpret_cast<uintptr_t>(g_image) + 0x0C000000) & ~(gran - 1);  // image is 0x0B06D000
    for (uintptr_t d = gran; d < 0x60000000 && !g_near; d += gran) {
        if (low > d)
            g_near = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(low - d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
        if (!g_near)
            g_near = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(high + d), 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    }
    char b[128];
    snprintf(b, sizeof(b), "ViceMenu: page near the game image: %s", g_near ? "ready" : "none found (FOV and density rows stay off)");
    logLine(b);
    return g_near;
}
bool fitsRel32(int64_t v) { return v >= INT32_MIN && v <= INT32_MAX; }

// ---- Weather now (VODKA rain.rs): the two weather types being blended and how far --------------------------------
constexpr uint32_t kWxCount = 0x0AB45E80, kWxTable = 0x0AB45EB8, kWxPrev = 0x0AB46190, kWxNext = 0x0AB46194,
                   kWxInterp = 0x0AB46198, kWxStride = 0x38;
struct Weather { bool ok = false; Hash prev = 0, next = 0; bool blending = false; float interp = 0.f; };
Weather readWeather() {
    Weather w;
    uint32_t count = 0;
    uint64_t table = 0;
    int32_t prev = -1, next = -1;
    float interp = 0.f;
    if (!ready() || !rd(at(kWxCount), count) || !rd(at(kWxTable), table) || !rd(at(kWxPrev), prev) || !rd(at(kWxNext), next) ||
        !rd(at(kWxInterp), interp))
        return w;
    if (count == 0 || count > 512 || !pointerOk(table) || prev < 0 || static_cast<uint32_t>(prev) >= count) return w;
    if (!rd(table + static_cast<uint64_t>(prev) * kWxStride, w.prev)) return w;
    if (next >= 0 && static_cast<uint32_t>(next) < count && next != prev)
        w.blending = rd(table + static_cast<uint64_t>(next) * kWxStride, w.next) && w.next != 0 && w.next != w.prev;
    w.interp = std::isfinite(interp) ? std::clamp(interp, 0.f, 1.f) : 0.f;
    w.ok = w.prev != 0;
    return w;
}

std::unordered_map<Hash, std::string> g_wxNames;
const std::string& weatherName(Hash h) {
    auto it = g_wxNames.find(h);
    if (it != g_wxNames.end()) return it->second;
    if (g_nameGuesses.empty()) loadNameGuesses();
    return g_wxNames.emplace(h, nameForHash(h, kWeatherNameGuesses, std::size(kWeatherNameGuesses))).first->second;
}

enum Sky { CLEAR, PARTLY, CLOUDY, HAZE, FOG, DRIZZLE, RAIN, HEAVY, STORM, HURRICANE, HAIL, SAND, SUNSHOWER, UNKNOWN };
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
Sky skyOf(const std::string& n) {
    if (n.empty()) return UNKNOWN;
    if (has(n, "hurricane")) return HURRICANE;
    if (has(n, "tropical") || has(n, "thunder") || has(n, "storm") || has(n, "lightning")) return has(n, "sandstorm") ? SAND : STORM;
    if (has(n, "hail")) return HAIL;
    if (has(n, "heavyrain") || has(n, "heavyshower")) return HEAVY;
    // Rain with the sun out (2026-12-19): the game's am_shower_clear / _thin / _mixed; _mixedh and _thick are plain rain.
    if (has(n, "shower_clear") || has(n, "shower_thin") || (has(n, "shower_mixed") && !has(n, "shower_mixedh"))) return SUNSHOWER;
    if (has(n, "drizzle")) return DRIZZLE;
    if (has(n, "rain") || has(n, "shower")) return RAIN;
    if (has(n, "fog") || has(n, "mist")) return FOG;
    if (has(n, "haze")) return HAZE;
    if (has(n, "mixed") || has(n, "scattered") || has(n, "convection")) return PARTLY;
    if (has(n, "overcast") || has(n, "cloud")) return CLOUDY;
    if (has(n, "sunny") || has(n, "clear") || has(n, "highpressure")) return CLEAR;
    return UNKNOWN;
}
// "am_scattered_clouds_su" -> "Scattered clouds"
std::string friendlyName(std::string n, Hash h) {
    if (n.empty()) {
        char b[24];
        snprintf(b, sizeof(b), "Weather 0x%08X", h);
        return b;
    }
    if (n.rfind("am_mission", 0) == 0) return "Mission weather";
    if (n.rfind("am_", 0) == 0) n = n.substr(3);
    for (const char* tail : {"_su", "_au", "_sp", "_w"})
        if (n.size() > strlen(tail) && n.compare(n.size() - strlen(tail), strlen(tail), tail) == 0) { n.resize(n.size() - strlen(tail)); break; }
    static const std::pair<const char*, const char*> kWords[] = {
        {"highpressure", "high pressure"}, {"heavyrain", "heavy rain"}, {"heavyshowera", "heavy showers"},
        {"heavyshowerb", "heavy showers"}, {"veryfoggy", "very foggy"}, {"veryhaze", "very hazy"}, {"seafog", "sea fog"},
        {"patchymist", "patchy mist"}, {"thunder_lightning", "thunder and lightning"}, {"thunder_storm", "thunderstorm"},
        {"shower_clear", "sun shower"}, {"shower_thin", "light sun shower"}, {"shower_mixedh", "sun and heavy showers"},
        {"shower_mixed", "sun and showers"}, {"shower_thick", "heavy showers"},
        {"cooln", "cool"}, {"mixedh", "mixed"}, {"overcastdark", "dark overcast"}};
    for (const auto& w : kWords) {
        const size_t p = n.find(w.first);
        if (p != std::string::npos) n.replace(p, strlen(w.first), w.second);
    }
    for (char& c : n) if (c == '_') c = ' ';
    if (!n.empty()) n[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(n[0])));
    return n;
}
// Symbols drawn by Segoe UI's font fallback (DirectWrite), so no picture files are needed.
const char* skyIcon(Sky s, bool night) {
    switch (s) {
        case CLEAR: return night ? "\xE2\x98\xBE" : "\xE2\x98\x80";          // moon / sun
        case PARTLY: return night ? "\xE2\x98\x81" : "\xE2\x9B\x85";         // cloud / sun behind cloud
        case CLOUDY: return "\xE2\x98\x81";                                  // cloud
        case HAZE: case FOG: return "\xF0\x9F\x8C\xAB";                      // fog
        case DRIZZLE: case RAIN: return "\xF0\x9F\x8C\xA7";                  // cloud with rain
        case HEAVY: return "\xE2\x98\x94";                                   // umbrella with rain
        case STORM: return "\xE2\x9B\x88";                                   // thunder cloud and rain
        case HURRICANE: return "\xF0\x9F\x8C\x80";                           // cyclone
        case HAIL: return "\xE2\x9D\x84";                                    // snowflake
        case SAND: return "\xF0\x9F\x92\xA8";                                // dash (wind)
        case SUNSHOWER: return night ? "\xF0\x9F\x8C\xA7" : "\xF0\x9F\x8C\xA6";  // rain cloud / sun behind rain cloud
        default: return "\xE2\x98\x81";
    }
}
uint32_t skyColour(Sky s, bool night) {
    switch (s) {
        case CLEAR: return night ? 0xC9D4FFFF : 0xFFD54AFF;
        case PARTLY: return 0xFFE08AFF;
        case DRIZZLE: case RAIN: case HEAVY: return 0x6FB7FFFF;
        case SUNSHOWER: return night ? 0x6FB7FFFF : 0xB8DCA0FF;  // between sun yellow and rain blue
        case STORM: case HURRICANE: return 0xC9A2FFFF;
        default: return 0xD6DCE5FF;
    }
}
// The game has no temperature. An estimate from the in-game month (Miami-like normals: Vice City is Miami), the hour
// and the sky: the daily swing above the night low shrinks under clouds and rain.
float temperatureC(int month, float hour, Sky sky) {
    static const float kHigh[12] = {24.5f, 25.5f, 26.5f, 28.f, 30.f, 31.5f, 32.5f, 32.5f, 31.5f, 29.5f, 27.f, 25.f};
    static const float kLow[12] = {16.f, 17.f, 18.5f, 20.5f, 23.f, 24.5f, 25.f, 25.5f, 25.f, 23.f, 20.f, 17.5f};
    struct Mod { float swing, offset; };
    static const Mod kMods[] = {{1.0f, 0.5f}, {0.9f, 0.f}, {0.6f, -0.5f}, {0.9f, 0.5f}, {0.4f, -0.5f}, {0.5f, -1.5f},
                                {0.35f, -2.5f}, {0.25f, -3.5f}, {0.3f, -3.5f}, {0.2f, -4.f}, {0.3f, -6.f}, {1.f, 1.f}, {0.6f, -1.f} /* sun shower */, {0.8f, 0.f}};
    month = std::clamp(month, 0, 11);
    constexpr float kPi = 3.14159265f;
    float curve;
    if (hour >= 6.f && hour <= 15.f) curve = 0.5f - 0.5f * std::cos(kPi * (hour - 6.f) / 9.f);
    else curve = 0.5f + 0.5f * std::cos(kPi * std::fmod(hour - 15.f + 24.f, 24.f) / 15.f);
    const Mod m = kMods[static_cast<int>(sky)];
    return kLow[month] + (kHigh[month] - kLow[month]) * curve * m.swing + m.offset;
}

// ---- The widget ------------------------------------------------------------------------------------------------
int g_widget = 0;     // 0 off, 1 in game, 2 in the menu (Home), 3 both
int g_widgetPos = 0;  // in game: 0 top right, 1 top left, 2 bottom right, 3 bottom left
bool inGame() { return g_widget == 1 || g_widget == 3; }
bool inMenu() { return g_widget == 2 || g_widget == 3; }
int g_unitPick = 0;  // Widget units: 0 like the game, 1 Celsius and kph, 2 Fahrenheit and mph
int g_unit = 0;      // in use for speed and distance: 0 kph and km, 1 mph and miles
bool g_tempF = false;  // in use for temperature: Fahrenheit
// Like the game (2026-12-20): the game's own settings, SHOULD_USE_METRIC_MEASUREMENTS (speed, distance) and
// _SHOULD_USE_METRIC_TEMPERATURE; Vice City is in the US, so the game itself says miles. Read every two seconds and
// logged when they change.
ULONGLONG g_unitAt = 0;
int g_unitLogged = -1;
void tickUnits() {
    if (g_unitPick == 1) { g_unit = 0; g_tempF = false; return; }
    if (g_unitPick == 2) { g_unit = 1; g_tempF = true; return; }
    const ULONGLONG now = GetTickCount64();
    if (now - g_unitAt < 2000 || !ready()) return;
    g_unitAt = now;
    const bool metric = MISC::SHOULD_USE_METRIC_MEASUREMENTS() != FALSE, celsius = MISC::_SHOULD_USE_METRIC_TEMPERATURE() != FALSE;
    g_unit = metric ? 0 : 1;
    g_tempF = !celsius;
    const int state = (metric ? 1 : 0) | (celsius ? 2 : 0);
    if (state != g_unitLogged) {
        g_unitLogged = state;
        logLine((std::string("ViceMenu: units like the game: ") + (metric ? "metric" : "miles") + ", " +
                 (celsius ? "Celsius" : "Fahrenheit")).c_str());
    }
}
struct WidgetText { bool valid = false; std::string icon, temp, sky, next, extra; uint32_t iconColour = 0xFFFFFFFF; } g_wt;
ULONGLONG g_wtAt = 0;
Hash g_lastPrev = 0, g_lastNext = 0;

void updateWidget() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_wtAt < 1000) return;
    g_wtAt = now;
    const int hours = CLOCK::GET_CLOCK_HOURS(), minutes = CLOCK::GET_CLOCK_MINUTES(), month = CLOCK::GET_CLOCK_MONTH();
    const float hour = static_cast<float>(hours) + static_cast<float>(minutes) / 60.f;
    const bool night = hours < 6 || hours >= 20;
    const Weather w = readWeather();
    WidgetText t;
    Sky prevSky = UNKNOWN, nextSky = UNKNOWN;
    // The weather that dominates names the card and picks the symbol: past half way the next weather is the one you see,
    // and from 97 % on the change is done (the game can sit at 100 % for a long time before it swaps the pair).
    const bool nextRules = w.ok && w.blending && w.interp >= 0.5f, done = w.ok && w.blending && w.interp >= 0.97f;
    if (w.ok) {
        const std::string& pn = weatherName(w.prev);
        prevSky = skyOf(pn);
        if (w.blending) nextSky = skyOf(weatherName(w.next));
        const std::string prevName = friendlyName(pn, w.prev);
        const std::string nextName = w.blending ? friendlyName(weatherName(w.next), w.next) : std::string();
        t.sky = nextRules ? nextName : prevName;
        char line[96];
        if (!w.blending || done) {
            t.next = "Steady";
        } else if (!nextRules) {  // turning into the next one
            snprintf(line, sizeof(line), "\xE2\x86\x92 %s  %d %%", nextName.c_str(), static_cast<int>(w.interp * 20.f + 0.5f) * 5);
            t.next = line;
        } else {  // mostly the next one already, the last of the old one fading
            snprintf(line, sizeof(line), "after %s  %d %%", prevName.c_str(), static_cast<int>(w.interp * 20.f + 0.5f) * 5);
            t.next = line;
        }
        if (w.prev != g_lastPrev || w.next != g_lastNext) {
            g_lastPrev = w.prev;
            g_lastNext = w.next;
            char b[160];
            snprintf(b, sizeof(b), "ViceMenu: weather now %s (0x%08X)%s%s", prevName.c_str(), w.prev, w.blending ? " turning into " : "",
                     w.blending ? friendlyName(weatherName(w.next), w.next).c_str() : "");
            logLine(b);
        }
    } else {
        t.sky = ready() ? "Weather not readable" : "Weather: build 1.0.2.1 only";
        t.next = "";
    }
    // Rounded so the overlay repaints rarely: whole degrees, 5 % steps, 10 game minutes.
    float c = temperatureC(month, hour, prevSky);
    if (w.ok && w.blending) c = c + (temperatureC(month, hour, nextSky) - c) * w.interp;
    const float wind = MISC::GET_WIND_SPEED();  // m/s
    char temp[32], extra[64];
    if (g_tempF) snprintf(temp, sizeof(temp), "%d \xC2\xB0" "F", static_cast<int>(std::lround(c * 1.8f + 32.f)));
    else snprintf(temp, sizeof(temp), "%d \xC2\xB0" "C", static_cast<int>(std::lround(c)));
    const int shownWind = std::isfinite(wind) && wind >= 0.f ? static_cast<int>(std::lround(wind * (g_unit == 1 ? 2.237f : 3.6f))) : -1;
    // The day of the week (2026-12-19): GET_CLOCK_DAY_OF_WEEK, 0 = Sunday as in GTA V; logged once with the date to
    // check that in this build. Left out when the value is not 0..6.
    static const char* const kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const int dow = CLOCK::GET_CLOCK_DAY_OF_WEEK();
    static bool dowLogged = false;
    if (!dowLogged) {
        dowLogged = true;
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: weather widget: day of week %d (%s) on day %d of month %d", dow,
                 dow >= 0 && dow < 7 ? kDays[dow] : "?", CLOCK::GET_CLOCK_DAY_OF_MONTH(), month);
        logLine(b);
    }
    char when[24];
    if (dow >= 0 && dow < 7) snprintf(when, sizeof(when), "%s %02d:%02d", kDays[dow], hours, minutes / 10 * 10);
    else snprintf(when, sizeof(when), "%02d:%02d", hours, minutes / 10 * 10);
    if (shownWind >= 0) snprintf(extra, sizeof(extra), "%s  \xC2\xB7  wind %d %s", when, shownWind, g_unit == 1 ? "mph" : "kph");
    else snprintf(extra, sizeof(extra), "%s", when);
    // Symbol and words from one rule (2026-12-20, "the symbols sometimes do not fit the words"): before, the symbol
    // switched to sun shower at 20 % of a sun-to-rain change while the words still named the old weather.
    Sky shown = nextRules ? nextSky : prevSky;
    auto sunny = [](Sky s) { return s == CLEAR || s == PARTLY || s == SUNSHOWER; };
    auto wet = [](Sky s) { return s == DRIZZLE || s == RAIN || s == SUNSHOWER || s == HEAVY || s == STORM || s == HURRICANE || s == HAIL; };
    if (w.ok && w.blending && !done && w.interp >= 0.2f && w.interp <= 0.8f &&
        ((sunny(prevSky) && wet(nextSky) && nextSky != STORM && nextSky != HURRICANE) ||
         (wet(prevSky) && prevSky != STORM && prevSky != HURRICANE && sunny(nextSky)))) {
        shown = SUNSHOWER;
        t.sky = "Sun and showers";  // both are out in the middle of the change: the words say it too
    }
    // What falls now (GET_RAIN_LEVEL, 0..1): a shower weather is not wet all the time, and a change brings rain before
    // its name. Used once the game has reported rain at all this session (a build that always says 0 changes nothing).
    const float rainRaw = MISC::GET_RAIN_LEVEL();
    const float rain = std::isfinite(rainRaw) ? std::clamp(rainRaw, 0.f, 1.f) : 0.f;
    static bool rainSeen = false;
    static int rainLogged = -1;
    if (rain > 0.02f && !rainSeen) { rainSeen = true; logLine("ViceMenu: weather widget: the game reports rain - the symbol follows it now"); }
    const int rainState = rain < 0.02f ? 0 : rain < 0.5f ? 1 : 2;
    if (rainState != rainLogged) {
        rainLogged = rainState;
        char b[96];
        snprintf(b, sizeof(b), "ViceMenu: weather widget: rain level %.2f (%s)", rain, rainState == 0 ? "dry" : rainState == 1 ? "light" : "heavy");
        logLine(b);
    }
    if (w.ok && rainSeen) {
        const bool falling = rain >= 0.05f, dry = rain < 0.02f;
        if (falling && !wet(shown)) {
            shown = sunny(shown) && !night ? SUNSHOWER : rain >= 0.5f ? HEAVY : RAIN;
            t.next = (!w.blending || done) ? std::string("Steady \xC2\xB7 raining now") : t.next + "  \xC2\xB7 raining";
        } else if (dry && (shown == RAIN || shown == DRIZZLE || shown == SUNSHOWER)) {
            shown = shown == SUNSHOWER ? PARTLY : CLOUDY;
            t.next = (!w.blending || done) ? std::string("Steady \xC2\xB7 dry spell") : t.next + "  \xC2\xB7 dry now";
        }
    }
    t.icon = skyIcon(shown, night);
    t.iconColour = skyColour(shown, night);
    t.temp = temp;
    t.extra = extra;
    t.valid = true;
    g_wt = std::move(t);
}

bool routeAhead(float ahead, float step, std::vector<lh::RoutePoint>* out);
bool worldToScreen(Vector3 p, float* sx, float* sy);
// Where a widget sits: its own default, or where it was moved to (Arrange widgets).
struct Place { float x = -1.f, y = -1.f; };  // top left in screen fractions, -1 = default
constexpr int kWidgets = 4;
Place g_place[kWidgets];                      // 0 weather, 1 speedometer, 2 navigation, 3 story meters
bool placed(int i) { return g_place[i].x >= 0.f && g_place[i].y >= 0.f; }

// ---- Widget sizes (2026-12-20): each widget 60 to 160 % (menu rows, or + / - while arranging), kept in
// ViceMenu_Widgets.ini. The widgets draw at their normal size around their top left; wText / wRect / wImg scale that
// drawing while a WidgetScale is alive (nothing else changes, no extra cost).
int g_sizePick[kWidgets] = {4, 4, 4, 4};  // index into 60, 70 ... 160 %: weather, speedometer, navigation, story meters
float widgetScale(int i) { return 0.6f + 0.1f * std::clamp(g_sizePick[i], 0, 10); }
struct Xf { bool on = false; float ox = 0.f, oy = 0.f, s = 1.f; } g_xf;
struct WidgetScale {
    WidgetScale(float ox, float oy, float s) { g_xf = Xf{s != 1.f, ox, oy, s}; }
    ~WidgetScale() { g_xf = Xf{}; }
};
float xfX(float x) { return g_xf.on ? g_xf.ox + (x - g_xf.ox) * g_xf.s : x; }
float xfY(float y) { return g_xf.on ? g_xf.oy + (y - g_xf.oy) * g_xf.s : y; }
float xfL(float l) { return g_xf.on ? l * g_xf.s : l; }
void wText(const char* s, float x, float y, float size, uint32_t c, int align) { vhtheme::text(s, xfX(x), xfY(y), xfL(size), c, align); }
void wRect(float x, float y, float w, float h, uint32_t c) { vhtheme::rect(xfX(x), xfY(y), xfL(w), xfL(h), c); }
void wImg(int tex, float x, float y, float w, float h, int sx, int sy, int sw, int sh, float opacity) {
    drawImageRegion(tex, xfX(x), xfY(y), xfL(w), xfL(h), sx, sy, sw, sh, opacity);
}

constexpr float kWeatherW = 0.135f, kWeatherH = 0.108f;  // h: the panel tile's aspect (2.22 : 1)
void weatherBox(float& x, float& y) {
    if (placed(0)) { x = g_place[0].x; y = g_place[0].y; return; }
    // In the corner: the same gap to both edges on a 16:9 screen (0.012 of the width = 0.021 of the height).
    constexpr float mx = 0.012f, my = 0.021f;
    const bool right = g_widgetPos == 0 || g_widgetPos == 2, bottom = g_widgetPos >= 2;
    const float s = widgetScale(0);
    x = right ? 1.f - kWeatherW * s - mx : mx;
    y = bottom ? (right ? 1.f - kWeatherH * s - my : 0.58f) : my;  // bottom left stays above the minimap
}
int speedoTexture();
void drawWeatherBody();
bool g_widgetsHidden = false;  // ME > View > Hide all widgets (0.8.4): every widget off at once, settings kept
void drawWidget() {
    if (!inGame() || g_open || screen() || g_widgetsHidden) return;  // hidden in the pause menu, shops, the menu
    drawWeatherBody();
}
void drawWeatherBody() {
    updateWidget();
    if (!g_wt.valid) return;
    constexpr float w = kWeatherW, h = kWeatherH;
    float x, y;
    weatherBox(x, y);
    WidgetScale scaled(x, y, widgetScale(0));
    const int tex = speedoTexture();  // the rounded glass panel (2026-12-19: more see-through), the old box without it
    if (tex >= 0) {
        wImg(tex, x, y, w, h, vhspeedo::kPanel[0], vhspeedo::kPanel[1], vhspeedo::kPanel[2], vhspeedo::kPanel[3], 1.f);
    } else {
        wRect(x, y, w, h, 0x0E111890);
        wRect(x, y, 0.003f, h, g_wt.iconColour);
    }
    // Symbol and temperature on one line at the top, then the weather, what it turns into, time and wind, with the
    // same inset on every side of the rounded panel.
    constexpr float in = 0.0105f;
    wText(g_wt.icon.c_str(), x + in, y + 0.010f, 0.036f, g_wt.iconColour, 0);
    wText(g_wt.temp.c_str(), x + w - in, y + 0.012f, 0.031f, 0xF2F5F8FF, 2);
    wText(g_wt.sky.c_str(), x + in, y + 0.0535f, 0.0155f, 0xF2F5F8FF, 0);
    if (!g_wt.next.empty()) wText(g_wt.next.c_str(), x + in, y + 0.0705f, 0.0125f, 0xAEB6C2FF, 0);
    wText(g_wt.extra.c_str(), x + in, y + 0.0850f, 0.0115f, 0x8C95A3FF, 0);
}

// ---- Speedometer and cruise control (2026-12-19) ------------------------------------------------------------------
// A round gauge at the bottom while you drive, drawn from tiles of VINCO_Speedo.png (tools/gen_speedo_atlas.py renders
// it anti-aliased; the overlay itself has only rects, text and images): the speed ring fills with your speed up to the
// car's own top speed (GET_VEHICLE_ESTIMATED_MAX_SPEED; the build has no known native for engine revs or the gear), the
// speed in the middle, the units of Widget units. In the bottom gap two small arcs: fuel (petrol level / capacity) and
// repair (the lower of engine and body health). A NOS badge when nitrous is fitted, blue while it burns. Above it the
// cruise control, all its messages in the widget and none as notifications: NUM 9 on and off, NUM + / NUM - change the
// set speed, braking (S or Space), leaving the car or a crash turn it off, W overtakes. The method is the one of VISE's
// vehicle_cruise_control (MIT) and of the built-in Lua mod: SET_VEHICLE_FORWARD_SPEED eased towards the set speed while
// all wheels are on the ground. About 110 image tiles and 15 texts a frame at full speed. While the menu's cruise keys
// are on, the built-in Lua mod Cruise control asks vh.speedometer_cruise() and stands aside (no double keys, no
// notifications).
int g_speedoLook = 0;    // 0 gauge (in a vehicle), 1 simple text (always, the old look)
int g_speedoPos = 0;     // 0 bottom right, 1 bottom centre, 2 right, middle
bool g_cruiseKeys = true;
struct Cruise {
    bool on = false; Vehicle car{}; float target = 80.f, last = 0.f; bool keys[3] = {};
    ULONGLONG at = 0;  // the last frame it set the speed (for the rate)
    std::string say; ULONGLONG sayUntil = 0; bool sayOff = false;  // the last message, shown in the widget for 2.5 s
} g_cruise;
struct SpeedoCar {
    Vehicle car{}; float scale = 240.f;
    ULONGLONG nextRead = 0; float fuel = -1.f, repair = -1.f; bool nos = false, nosOn = false;
} g_speedoCar;

float unitPerMs() { return g_unit ? 2.23694f : 3.6f; }
const char* unitName() { return g_unit ? "mph" : "kph"; }
void cruiseSay(const std::string& what, bool off) {
    g_cruise.say = what;
    g_cruise.sayOff = off;
    g_cruise.sayUntil = GetTickCount64() + 2500;
}
void cruiseStop(const char* why) {
    if (!g_cruise.on) return;
    g_cruise.on = false;
    g_cruise.car = Vehicle{};
    cruiseSay(why ? std::string("CRUISE OFF  \xC2\xB7  ") + why : std::string("CRUISE OFF"), true);
}
void cruiseToggle() {
    if (g_cruise.on) return cruiseStop(nullptr);
    const Vehicle v = myVehicle();
    if (!v.valid()) return cruiseSay("CRUISE  \xC2\xB7  GET IN A VEHICLE", true);
    const float now = ENTITY::GET_ENTITY_SPEED(v) * unitPerMs(), least = g_unit ? 15.f : 20.f;
    if (now >= least) g_cruise.target = std::floor(now + 0.5f);
    g_cruise.target = std::max(g_cruise.target, least);
    const float top = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v) * unitPerMs();  // not above the car's top speed
    if (std::isfinite(top) && top > least) g_cruise.target = std::min(g_cruise.target, std::floor(top));
    g_cruise.on = true;
    g_cruise.car = v;
    g_cruise.last = now;
    g_cruise.at = 0;
    g_cruise.sayUntil = 0;
}
void cruiseChange(float by) {
    const float least = g_unit ? 15.f : 20.f, most = g_unit ? 180.f : 290.f;
    g_cruise.target = std::clamp(g_cruise.target + by, least, most);
    const Vehicle v = g_cruise.on ? g_cruise.car : myVehicle();  // not above the car's top speed
    const float top = v.valid() ? VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v) * unitPerMs() : 0.f;
    if (std::isfinite(top) && top > least) g_cruise.target = std::min(g_cruise.target, std::floor(top));
    if (!g_cruise.on) {
        char b[48];
        snprintf(b, sizeof(b), "CRUISE SET  %.0f %s", g_cruise.target, unitName());
        cruiseSay(b, true);
    }
}
void tickCruise() {
    if (g_cruiseKeys && !g_open) {  // keys with the menu closed; edges only. The Lua mod stands aside (vh.speedometer_cruise)
        const int vk[3] = {VK_NUMPAD9, VK_ADD, VK_SUBTRACT};
        for (int i = 0; i < 3; ++i) {
            const bool down = keyDown(vk[i]);
            if (down && !g_cruise.keys[i]) {
                if (i == 0) cruiseToggle();
                else if (myVehicle().valid() || g_cruise.on) cruiseChange(i == 1 ? 10.f : -10.f);
            }
            g_cruise.keys[i] = down;
        }
    }
    if (!g_cruise.on) return;
    const Vehicle v = myVehicle();
    if (v != g_cruise.car) return cruiseStop("LEFT THE CAR");
    const float speed = ENTITY::GET_ENTITY_SPEED(v) * unitPerMs();
    if (keyDown('S') || keyDown(VK_SPACE)) return cruiseStop("BRAKE");
    if (speed < g_cruise.last - (g_unit ? 16.f : 25.f)) return cruiseStop("CRASH");
    g_cruise.last = speed;
    if (keyDown('W') && speed > g_cruise.target) return;  // overtaking: back to the set speed when W is let go
    const ULONGLONG now = GetTickCount64();
    const float dt = g_cruise.at ? std::clamp((now - g_cruise.at) / 1000.f, 0.f, 0.1f) : 0.f;
    g_cruise.at = now;
    if (!VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v)) return;
    // 2026-12-20: like a real cruise control - it accelerates at a normal rate (faster cars a little faster: their top
    // speed / 12 s, 2.5 to 6 m/s^2, about 0-60 mph in 5 to 11 s), slows gently (3 m/s^2) and never asks for more than
    // the car's own top speed (GET_VEHICLE_ESTIMATED_MAX_SPEED). Before, it eased 15 % of the gap per frame: at once.
    const float ms = ENTITY::GET_ENTITY_SPEED(v), top = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v);
    const bool topKnown = std::isfinite(top) && top > 5.f;
    const float want = std::min(g_cruise.target / unitPerMs(), topKnown ? top : 1000.f);
    const float accel = std::clamp((topKnown ? top : 50.f) / 12.f, 2.5f, 6.f);
    const float next = ms < want ? std::min(want, ms + accel * dt) : std::max(want, ms - 3.f * dt);
    VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, next, FALSE);
}

void tripFuel(const Vehicle& v, float fuel);
void readCarGauges(const Vehicle& v) {  // fuel, repair and nitrous five times a second, not every frame
    const ULONGLONG now = GetTickCount64();
    if (now < g_speedoCar.nextRead) return;
    g_speedoCar.nextRead = now + 200;
    alignas(16) Vector3 capacity{}, level{};
    vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
    g_speedoCar.fuel = capacity.x > 0.f && std::isfinite(level.x) ? std::clamp(level.x / capacity.x, 0.f, 1.f) : -1.f;
    tripFuel(v, g_speedoCar.fuel);
    auto norm = [](float h) { return std::isfinite(h) ? std::clamp(h > 1.5f ? h / 1000.f : h, 0.f, 1.f) : 1.f; };
    // This build keeps vehicle health in 0..1 (VISE re-deep); a 0..1000 value is scaled for safety.
    g_speedoCar.repair = std::min(norm(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v)), norm(VEHICLE::GET_VEHICLE_BODY_HEALTH(v)));
    g_speedoCar.nos = vh::invoke<BOOL>(0xCAC43A3DF62352DDull, v) != FALSE;
    g_speedoCar.nosOn = g_speedoCar.nos && vh::invoke<BOOL>(0x6A3A984C13B3B0E7ull, v) != FALSE;
}

// ---- Trip computer (2026-12-19): one value in the pill under the speed while the cruise control is off; NUM 3 steps
// trip -> average -> time -> range, NUM 3 held for a second resets the trip. Counted five times a second from the
// vehicle's speed (GET_ENTITY_SPEED), only while it moves. Range: the distance driven in this car since the fuel was
// last higher, divided by the fuel it used (from 2 % on), times the fuel left - an estimate, the game has no
// consumption value.
bool g_tripOn = true;
struct Trip {
    double dist = 0, moveS = 0, fuelDist = 0;
    ULONGLONG at = 0, downAt = 0;
    int page = 0;
    bool down = false, resetDone = false;
    Vehicle fuelCar{};
    float fuelStart = -1.f;
} g_trip;
void cruiseSay(const std::string& what, bool off);
void tickTrip() {
    if (!ready()) return;
    const ULONGLONG now = GetTickCount64();
    if (g_tripOn && !g_open) {
        const bool down = keyDown(VK_NUMPAD3);
        if (down && !g_trip.down) { g_trip.downAt = now; g_trip.resetDone = false; }
        if (down && !g_trip.resetDone && now - g_trip.downAt > 1000) {
            g_trip.dist = g_trip.moveS = 0;
            g_trip.resetDone = true;
            cruiseSay("TRIP RESET", false);
        }
        if (!down && g_trip.down && !g_trip.resetDone) g_trip.page = (g_trip.page + 1) % 4;
        g_trip.down = down;
    }
    if (now - g_trip.at < 200) return;
    const double dt = g_trip.at ? std::min(1.0, (now - g_trip.at) / 1000.0) : 0.0;
    g_trip.at = now;
    const Vehicle v = myVehicle();
    if (!v.valid() || screen()) return;
    if (v != g_trip.fuelCar) { g_trip.fuelCar = v; g_trip.fuelStart = -1.f; g_trip.fuelDist = 0; }
    const float s = ENTITY::GET_ENTITY_SPEED(v);
    if (std::isfinite(s) && s > 0.5f && s < 150.f) {
        g_trip.dist += s * dt;
        g_trip.moveS += dt;
        g_trip.fuelDist += s * dt;
    }
}
void tripFuel(const Vehicle& v, float fuel) {  // from readCarGauges: a higher level (filled up) starts the measure again
    if (v != g_trip.fuelCar || fuel < 0.f) return;
    if (g_trip.fuelStart < 0.f || fuel > g_trip.fuelStart + 0.02f) { g_trip.fuelStart = fuel; g_trip.fuelDist = 0; }
}
std::string tripText(float fuel) {
    char b[64];
    const double perKm = g_unit ? 1609.344 : 1000.0;
    const char* unitFar = g_unit ? "mi" : "km";
    switch (g_trip.page) {
        case 0: snprintf(b, sizeof(b), "TRIP  %.1f %s", g_trip.dist / perKm, unitFar); break;
        case 1:
            if (g_trip.moveS < 5) snprintf(b, sizeof(b), "AVERAGE  \xE2\x80\x93");
            else snprintf(b, sizeof(b), "AVERAGE  %.0f %s", g_trip.dist / g_trip.moveS * (g_unit ? 2.23694 : 3.6), g_unit ? "mph" : "kph");
            break;
        case 2: {
            const long m = static_cast<long>(g_trip.moveS / 60);
            if (m >= 60) snprintf(b, sizeof(b), "TIME  %ld h %02ld min", m / 60, m % 60);
            else snprintf(b, sizeof(b), "TIME  %ld min", m);
            break;
        }
        default: {
            const float used = g_trip.fuelStart - fuel;
            if (fuel >= 0.f && g_trip.fuelStart >= 0.f && used >= 0.02f && g_trip.fuelDist > 500)
                snprintf(b, sizeof(b), "RANGE  ~%.0f %s", g_trip.fuelDist / used * fuel / perKm, unitFar);
            else snprintf(b, sizeof(b), "RANGE  measuring");
        }
    }
    return b;
}

// The cruise control inside the gauge, under the speed: a green pill while it holds a speed, a dim pill for 2.5 s after
// a change (off, brake, crash, set speed), otherwise the key hint. h: the pill's height (screen height).
void drawCruise(float cx, float y, float h, float size, int tex, bool hint) {
    const int* p = vhspeedo::kCruisePill;
    const float w = h * p[2] / p[3] * (9.f / 16.f);
    char b[64];
    if (g_cruise.on) {
        snprintf(b, sizeof(b), "CRUISE  %.0f %s", g_cruise.target, unitName());
        wImg(tex, cx - w / 2, y, w, h, p[0], p[1], p[2], p[3], 1.f);
        wText(b, cx, y + h * 0.5f - size * 0.58f, size, 0x7CF0B4FF, 1);
    } else if (GetTickCount64() < g_cruise.sayUntil) {
        wImg(tex, cx - w * 0.65f, y, w * 1.3f, h, p[0], p[1], p[2], p[3], 0.45f);
        wText(g_cruise.say.c_str(), cx, y + h * 0.5f - size * 0.52f, size * 0.88f, g_cruise.sayOff ? 0xF2C4A0FF : 0xF2F5F8FF, 1);
    } else if (hint && g_tripOn) {  // the trip computer (NUM 3)
        wImg(tex, cx - w / 2, y, w, h, p[0], p[1], p[2], p[3], 0.5f);
        wText(tripText(g_speedoCar.car == myVehicle() ? g_speedoCar.fuel : -1.f).c_str(), cx, y + h * 0.5f - size * 0.58f,
                      size, 0x8FD3FFFF, 1);
    } else if (hint && g_cruiseKeys) {
        wText("CRUISE OFF  \xC2\xB7  NUM 9", cx, y + h * 0.5f - size * 0.45f, size * 0.78f, 0x8C95A3D0, 1);
    }
}

int speedoTexture() {  // VINCO_Speedo.png beside ViceHook.dll, loaded once; -1 when it is missing
    static int tex = -2;
    if (tex == -2) {
        tex = createTexture("VINCO_Speedo.png");
        logLine(tex >= 0 ? "ViceMenu: VINCO_Speedo.png loaded (speedometer, weather panel)"
                         : "ViceMenu: VINCO_Speedo.png not found - the speedometer shows the simple line");
    }
    return tex;
}

// The speedometer's box (top left, size) as drawSpeedo places it.
void speedoBox(float& x, float& y, float& w, float& h) {
    const float D = 0.215f * widgetScale(1), Dw = D * 9.f / 16.f;
    w = Dw; h = D;
    if (placed(1)) { x = std::min(g_place[1].x, 1.f - Dw); y = std::min(g_place[1].y, 1.f - D); return; }
    const float cx = g_speedoPos == 1 ? 0.5f : 1.f - 0.012f - Dw / 2;
    const float cy = g_speedoPos == 2 ? 0.52f : 1.f - 0.021f - D / 2;
    x = cx - Dw / 2; y = cy - D / 2;
}
void drawSpeedo(bool shown) {
    if (g_open || screen() || g_widgetsHidden) return;
    const Vehicle v = myVehicle();
    const int tex = speedoTexture();
    constexpr float D = 0.215f, aspect = 9.f / 16.f, Dw = D * aspect, k = D / vhspeedo::kDial, kx = Dw / vhspeedo::kDial;
    float boxX, boxY, boxW, boxH;
    speedoBox(boxX, boxY, boxW, boxH);
    const float cx = boxX + Dw / 2, cy = boxY + D / 2;  // drawn at the normal size, scaled around the box's top left
    (void)boxW; (void)boxH;
    WidgetScale scaled(boxX, boxY, widgetScale(1));
    if (!shown) {  // speedometer off: the cruise control still shows itself where the gauge would be
        if (tex >= 0 && (g_cruise.on || GetTickCount64() < g_cruise.sayUntil)) drawCruise(cx, cy + D / 2 - 0.030f, 0.026f, 0.0145f, tex, false);
        return;
    }
    if (g_speedoLook == 1 || tex < 0) {  // the old look: one line, on foot too
        g_xf = Xf{};
        char b[48];
        snprintf(b, sizeof(b), "%.0f %s", ENTITY::GET_ENTITY_SPEED(v.valid() ? Entity(v) : Entity(me())) * unitPerMs(), unitName());
        wRect(0.86f, 0.86f, 0.12f, 0.05f, 0x0E1118A0);
        wText(b, 0.92f, 0.866f, 0.030f, 0x7CF0B4FF, 1);
        if (g_cruise.on) {
            snprintf(b, sizeof(b), "CRUISE %.0f", g_cruise.target);
            wText(b, 0.92f, 0.835f, 0.016f, 0x7CF0B4FF, 1);
        }
        return;
    }
    if (!v.valid()) return;
    if (v != g_speedoCar.car) {  // the scale once per car: its top speed, rounded up
        g_speedoCar.car = v;
        g_speedoCar.nextRead = 0;
        const float top = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v) * unitPerMs();
        const float step = g_unit ? 20.f : 40.f;
        g_speedoCar.scale = std::clamp(std::ceil((std::isfinite(top) ? top : 0.f) * 1.1f / step) * step, g_unit ? 80.f : 120.f, g_unit ? 280.f : 440.f);
    }
    readCarGauges(v);
    const float speed = ENTITY::GET_ENTITY_SPEED(v) * unitPerMs();
    auto tile = [&](const vhspeedo::Seg& s, float opacity) {
        wImg(tex, cx + s.ox * kx, cy + s.oy * k, vhspeedo::kCell * kx, vhspeedo::kCell * k, s.sx, s.sy,
                        vhspeedo::kCell, vhspeedo::kCell, opacity);
    };
    wImg(tex, cx - Dw / 2, cy - D / 2, Dw, D, 0, 0, vhspeedo::kDial, vhspeedo::kDial, 1.f);
    // The speed ring: whole segments, the last one faded in by how far it is reached.
    const float lit = std::clamp(speed / g_speedoCar.scale, 0.f, 1.f) * vhspeedo::kMainSegments;
    for (int i = 0; i < vhspeedo::kMainSegments && i < lit; ++i) tile(vhspeedo::kMain[i], std::min(1.f, lit - i));
    // The two small arcs: low colour under 20 % fuel / 30 % repair.
    if (g_speedoCar.fuel >= 0.f) {
        const float n = g_speedoCar.fuel * vhspeedo::kSubSegments;
        const int low = g_speedoCar.fuel < 0.2f ? vhspeedo::kSubSegments : 0;
        for (int i = 0; i < vhspeedo::kSubSegments && i < n; ++i) tile(vhspeedo::kFuel[low + i], std::min(1.f, n - i));
    }
    if (g_speedoCar.repair >= 0.f) {
        const float n = g_speedoCar.repair * vhspeedo::kSubSegments;
        const int low = g_speedoCar.repair < 0.3f ? vhspeedo::kSubSegments : 0;
        for (int i = 0; i < vhspeedo::kSubSegments && i < n; ++i) tile(vhspeedo::kRepair[low + i], std::min(1.f, n - i));
    }
    // Nine scale numbers inside the ticks; above 200 in tens, as on a rev counter.
    const bool tens = g_speedoCar.scale >= 200.f;
    for (int i = 0; i <= 8; ++i) {
        const float f = i / 8.f, a = (vhspeedo::kMainFrom - vhspeedo::kMainSweep * f) * 0.01745329f;
        const float rr = 0.328f * vhspeedo::kDial;  // inside the ticks
        char n[8];
        snprintf(n, sizeof(n), "%.0f", g_speedoCar.scale * f / (tens ? 10.f : 1.f));
        wText(n, cx + std::cos(a) * rr * kx, cy - std::sin(a) * rr * k - 0.0062f, 0.0105f,
                      f * g_speedoCar.scale <= speed ? 0xF2F5F8FF : 0x8C95A3FF, 1);
    }
    char b[48];
    snprintf(b, sizeof(b), "%.0f", speed);
    wText(b, cx, cy - 0.034f, 0.046f, 0xF2F5F8FF, 1);
    snprintf(b, sizeof(b), tens ? "%s  \xC2\xB7  x10" : "%s", unitName());
    wText(b, cx, cy + 0.014f, 0.0110f, 0xAEB6C2FF, 1);
    if (g_speedoCar.nos) {  // the NOS badge above the speed
        const int* p = g_speedoCar.nosOn ? vhspeedo::kNosActive : vhspeedo::kNosFitted;
        const float bw = p[2] * kx, bh = p[3] * k, by = cy - 0.064f;
        wImg(tex, cx - bw / 2, by, bw, bh, p[0], p[1], p[2], p[3], 1.f);
        wText("NOS", cx, by + bh * 0.5f - 0.0058f, 0.0095f, g_speedoCar.nosOn ? 0xFFFFFFFF : 0xAEB6C2FF, 1);
    }
    // Labels of the small arcs, just inside them.
    auto pct = [](const char* what, float f) {
        static char s[2][24];
        static int which = 0;
        which ^= 1;
        snprintf(s[which], sizeof(s[which]), "%s %.0f%%", what, f * 100.f);
        return s[which];
    };
    if (g_speedoCar.fuel >= 0.f)
        wText(pct("FUEL", g_speedoCar.fuel), cx - Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                      g_speedoCar.fuel < 0.2f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    wText(pct("CAR", g_speedoCar.repair), cx + Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                  g_speedoCar.repair < 0.3f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    drawCruise(cx, cy + 0.031f, 0.0165f, 0.0095f, tex, true);  // under the speed, inside the dial
}

// ---- Navigation banner (2026-12-19; new look and the game's own route 2026-12-20): only while a waypoint is set.
// A capsule at the top of the screen with a glowing round badge: the next turn as a symbol, the distance to it, the
// instruction and the distance left, a small arrow that points where the road takes you, and a bar that fills as the
// turn comes closer. The route is the game's own (read from its GPS data, see below); without one: the direct distance.
// Resource-friendly: the route is copied a few times a second (at most 256 points, 4 KB), where you are on it and the
// arrow are worked out every frame from that copy (a few dozen segments, no game calls), nothing without a waypoint.
// Readable in any light: dark glass a little denser by day, white text with a soft rim, the mint ring and arrow.
int g_navWidget = 1;  // 0 off, 1 on
constexpr int kRoutePts = 256;
enum NavTurnKind { T_STRAIGHT, T_SLIGHT_RIGHT, T_RIGHT, T_SHARP_RIGHT, T_UTURN, T_SLIGHT_LEFT, T_LEFT, T_SHARP_LEFT, T_ARRIVE };  // = atlas icons
struct NavTurn { float along = 0.f; int kind = T_STRAIGHT; Vector3 at{}; };
struct Nav {
    bool on = false, byRoad = false, haveRoute = false, offRoute = false;
    Vector3 dest{};
    float straight = 0.f, route = 0.f, speed = 0.f, light = 0.f, bearing = 0.f, angle = 0.f;
    int head = 0, logs = 0, slot = -1, slotLogs = 0;
    ULONGLONG slowAt = 0, setAt = 0, frameAt = 0;
    bool foundLogged = false;
    // The route as last copied (from you to the waypoint, as the game keeps it) and where you are on it.
    int n = 0, seg = 0;
    Vector3 pts[kRoutePts]{};
    float cum[kRoutePts]{};
    float length = 0.f, along = 0.f;
    NavTurn turns[4];
    int turnCount = 0;
    // What the banner shows.
    int turn = -1, then = -1;
    float turnIn = -1.f, turnFrom = 0.f, remaining = 0.f;
    Vector3 turnAt{};
} g_nav;

// ---- The game's GPS route (2026-12-20, own research on build 1.0.2.1, read from the game code) -----------------
// GET_GPS_BLIP_ROUTE_LENGTH (handler 0x445E060 -> 0x4484A30) reads slot 1 of the game's GPS slots; the slots sit at
// [[image+0x7BC7E88]+0x30], four of them (0x936C78 walks slots 0..3), 0x2FB90 bytes each. In a slot: +0x10 the number
// of route points (int), +0xA0 + i*16 point i (x, y, z, w floats), +0x2FA78 the route length (float, metres),
// +0x2FA7C the index of a point kept apart at +0x2FA90 (0x2A77A00 swaps it in the same way). Your waypoint's route is
// slot 0 and starts a few metres from you (checked in game 2026-12-20). Copied under SEH (navCopy), never dereferenced.
constexpr uint64_t kRvaGpsSlots = 0x07BC7E88;
constexpr uint64_t kGpsSlotSize = 0x2FB90, kGpsCount = 0x10, kGpsPoints = 0xA0, kGpsLength = 0x2FA78, kGpsApartIndex = 0x2FA7C,
                   kGpsApartPoint = 0x2FA90;
constexpr int kGpsMaxPoints = 5800, kGpsReadPoints = kRoutePts;
// Reads under SEH without asking Windows about the region first (2026-12-20): copyGameMemory's VirtualQuery is slow
// under the layer, and with no route the poll read all four slots three times a second - the log showed the HUD
// drawing taking about 50 ms each time. The same guarded copy as the garage and inventory reads.
bool navCopy(uint64_t address, void* out, std::size_t bytes) {
    return vhwallet::plausiblePointer(address) && vhgaragegame::sehCopyBytes(address, out, bytes);
}
template <class T> bool gameRead(uint64_t address, T& out) { return navCopy(address, &out, sizeof(T)); }
struct GpsSlot { bool ok = false; int count = 0; float length = 0.f; uint64_t at = 0; };
GpsSlot gpsSlot(int i) {
    GpsSlot s;
    uint64_t gps = 0, slots = 0;
    if (!gameRead(reinterpret_cast<uintptr_t>(getGameBase()) + kRvaGpsSlots, gps) || !gps) return s;
    if (!gameRead(gps + 0x30, slots) || !slots) return s;
    s.at = slots + static_cast<uint64_t>(i) * kGpsSlotSize;
    if (!gameRead(s.at + kGpsCount, s.count) || !gameRead(s.at + kGpsLength, s.length)) return s;
    s.ok = s.count >= 2 && s.count <= kGpsMaxPoints && std::isfinite(s.length) && s.length > 0.f && s.length < 100000.f;
    return s;
}
int gpsPoints(const GpsSlot& s, Vector3* out, int most) {  // the first points of a slot's route
    const int n = std::min(s.count, most);
    static float raw[kGpsReadPoints][4];
    if (n <= 0 || !navCopy(s.at + kGpsPoints, raw, sizeof(float) * 4 * static_cast<std::size_t>(n))) return 0;
    int apart = -1;
    gameRead(s.at + kGpsApartIndex, apart);
    for (int i = 0; i < n; ++i) {
        if (i == apart) {
            float pt[4];
            if (navCopy(s.at + kGpsApartPoint, pt, sizeof(pt))) for (int k = 0; k < 4; ++k) raw[i][k] = pt[k];
        }
        if (!std::isfinite(raw[i][0]) || !std::isfinite(raw[i][1]) || std::fabs(raw[i][0]) > 20000.f || std::fabs(raw[i][1]) > 20000.f) return i;
        out[i] = Vector3{raw[i][0], raw[i][1], raw[i][2]};
    }
    return n;
}
float flat(const Vector3& a, const Vector3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
Vector3 routeAt(float a) {  // the point a metres along the copied route
    const int n = g_nav.n;
    if (n < 2 || a <= 0.f) return g_nav.pts[0];
    if (a >= g_nav.cum[n - 1]) return g_nav.pts[n - 1];
    int i = std::clamp(g_nav.seg, 0, n - 2);
    while (i > 0 && g_nav.cum[i] > a) --i;
    while (i + 2 < n && g_nav.cum[i + 1] <= a) ++i;
    const float len = g_nav.cum[i + 1] - g_nav.cum[i], t = len > 0.01f ? (a - g_nav.cum[i]) / len : 0.f;
    const Vector3& p = g_nav.pts[i];
    const Vector3& q = g_nav.pts[i + 1];
    return Vector3{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.z + (q.z - p.z) * t};
}
// The turns on the first 1.5 km: the route sampled every 8 m, a bend is a run of samples turning the same way; a
// short bend of 30 degrees or more is a turn (long gentle curves of the road are not). Left: counter-clockwise.
void findTurns() {
    g_nav.turnCount = 0;
    constexpr float kStep = 8.f;
    constexpr int kMax = 190;
    const float upTo = std::min(g_nav.cum[g_nav.n - 1], 1500.f);
    float heading[kMax];
    int m = 0;
    g_nav.seg = 0;
    Vector3 prev = routeAt(0.f);
    for (float a = kStep; a <= upTo && m < kMax; a += kStep) {
        const Vector3 q = routeAt(a);
        heading[m++] = std::atan2(q.y - prev.y, q.x - prev.x) * 57.29578f;
        prev = q;
    }
    g_nav.seg = 0;
    float d[kMax] = {};
    for (int k = 1; k < m; ++k) d[k] = std::fmod(heading[k] - heading[k - 1] + 540.f, 360.f) - 180.f;
    int k = 1;
    while (k < m && g_nav.turnCount < 4) {
        if (std::fabs(d[k]) < 4.f) { ++k; continue; }
        const float sign = d[k] > 0.f ? 1.f : -1.f;
        float total = 0.f;
        int start = k, end = k, quiet = 0;
        for (; k < m; ++k) {
            if (d[k] * sign > 1.5f) { total += d[k]; end = k; quiet = 0; }
            else if (++quiet > 1) break;
        }
        const float a = std::fabs(total), bendLen = (end - start + 1) * kStep;
        if (a < 30.f || (a < 70.f && bendLen > 64.f) || (a < 120.f && bendLen > 120.f)) continue;  // a curve of the road
        const bool left = total > 0.f;
        const int kind = a > 165.f ? T_UTURN : a > 125.f ? (left ? T_SHARP_LEFT : T_SHARP_RIGHT)
                       : a > 60.f ? (left ? T_LEFT : T_RIGHT) : (left ? T_SLIGHT_LEFT : T_SLIGHT_RIGHT);
        const float at = (start + end) * 0.5f * kStep;
        g_nav.turns[g_nav.turnCount++] = NavTurn{at, kind, routeAt(at)};
    }
}
// Copies the waypoint's route: the slot whose route ends at the waypoint (slot 0 first).
bool readGpsRoute() {
    if (!vhcompat::known()) return false;
    GpsSlot best;
    int bestIndex = -1;
    for (int i = 0; i < 4; ++i) {
        const GpsSlot s = gpsSlot(i);
        if (!s.ok) continue;
        float last[4] = {};
        const bool readLast = navCopy(s.at + kGpsPoints + static_cast<uint64_t>(s.count - 1) * 16, last, sizeof(last));
        const float toDest = readLast ? flat(Vector3{last[0], last[1], last[2]}, g_nav.dest) : 1e9f;
        if (g_nav.slotLogs < 16 && i != g_nav.slot && toDest < 150.f) {
            char b[200];
            snprintf(b, sizeof(b), "ViceMenu: GPS slot %d: %d points, length %.0f m, last point %.0f m from the waypoint, you %.0f m from it",
                     i, s.count, s.length, toDest, g_nav.straight);
            logLine(b);
            ++g_nav.slotLogs;
        }
        if (toDest < 150.f) { best = s; bestIndex = i; break; }
    }
    g_nav.slot = bestIndex;
    if (bestIndex < 0) return false;
    const int n = gpsPoints(best, g_nav.pts, kGpsReadPoints);
    if (n < 2) return false;
    g_nav.n = n;
    g_nav.length = best.length;
    g_nav.cum[0] = 0.f;
    for (int i = 1; i < n; ++i) g_nav.cum[i] = g_nav.cum[i - 1] + flat(g_nav.pts[i - 1], g_nav.pts[i]);
    findTurns();
    g_nav.seg = 0;
    return true;
}
// Every frame: where you are on the copied route (the nearest piece near the last one), what is next.
void trackRoute(const Vector3& p) {
    const int n = g_nav.n;
    if (n < 2) return;
    float bestD = 1e9f, bestA = 0.f;
    int best = g_nav.seg;
    const int from = std::max(0, g_nav.seg - 4), to = std::min(n - 2, g_nav.seg + 48);
    for (int i = from; i <= to; ++i) {
        const Vector3& a = g_nav.pts[i];
        const Vector3& b = g_nav.pts[i + 1];
        const float vx = b.x - a.x, vy = b.y - a.y, len2 = vx * vx + vy * vy;
        const float t = len2 > 0.0001f ? std::clamp(((p.x - a.x) * vx + (p.y - a.y) * vy) / len2, 0.f, 1.f) : 0.f;
        const float qx = a.x + vx * t - p.x, qy = a.y + vy * t - p.y, dd = qx * qx + qy * qy;
        if (dd < bestD) { bestD = dd; best = i; bestA = g_nav.cum[i] + t * std::sqrt(len2); }
    }
    g_nav.seg = best;
    g_nav.along = bestA;
    g_nav.offRoute = bestD > 60.f * 60.f;
    g_nav.remaining = std::max(0.f, g_nav.length - g_nav.along);
    g_nav.turn = g_nav.then = -1;
    for (int i = 0; i < g_nav.turnCount; ++i) {
        const float in = g_nav.turns[i].along - g_nav.along;
        if (in < -4.f) continue;
        g_nav.turn = i;
        g_nav.turnIn = std::max(0.f, in);
        if (i + 1 < g_nav.turnCount && g_nav.turns[i + 1].along - g_nav.turns[i].along < 250.f) g_nav.then = i + 1;
        break;
    }
    if (g_nav.turn >= 0) {  // the bar: from when this turn became the next one
        const NavTurn& t = g_nav.turns[g_nav.turn];
        if (flat(t.at, g_nav.turnAt) > 30.f || g_nav.turnIn > g_nav.turnFrom) {
            g_nav.turnAt = t.at;
            g_nav.turnFrom = std::max(g_nav.turnIn, 120.f);
        }
    }
}

bool g_navLastByRoad = false;
bool g_navArrived = false;
Vector3 g_navArrivedAt{};
constexpr float kNavArrive = 20.f;  // metres to the waypoint that count as arrived
ULONGLONG g_routeWantedAt = 0;  // a Lua mod asked for the route (vh.gps_route): it is read even with the banner off
void tickNav() {
    if ((!g_navWidget && GetTickCount64() - g_routeWantedAt > 2000) || !ready()) { g_nav.on = false; return; }
    const ULONGLONG now = GetTickCount64();
    if (now >= g_nav.slowAt) {
        // Quick while the game is still working out a new route, then a few times a second.
        g_nav.slowAt = now + (g_nav.on && !g_nav.haveRoute && now - g_nav.setAt < 8000 ? 150 : 300);
        const Vector3 before = g_nav.dest;
        const bool was = g_nav.on;
        const bool waypoint = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
        if (!waypoint) g_navArrived = false;  // the waypoint is gone: the next one shows again, even at the same spot
        g_nav.on = !screen() && waypoint && readWaypointPlace(&g_nav.dest);
        // Arrived (2026-12-20): the game keeps the waypoint, the banner goes and stays away until a new waypoint
        // (more than 5 m from the reached one, or one set again after it was removed).
        if (g_nav.on && g_navArrived && flat(g_navArrivedAt, g_nav.dest) <= 5.f) g_nav.on = false;
        if (g_nav.on && g_navArrived) g_navArrived = false;
        if (!g_nav.on) { g_nav.haveRoute = false; g_nav.n = 0; return; }
        if (!was || flat(before, g_nav.dest) > 5.f) {  // a new waypoint: start over at once
            g_nav.setAt = now;
            g_nav.haveRoute = false;
            g_nav.n = 0;
            g_nav.turnFrom = 0.f;
            g_nav.foundLogged = false;
            g_nav.slowAt = now + 150;
        }
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
        g_nav.straight = flat(p, g_nav.dest);
        bool found = false;
        int len = 0;
        VH_PERF_CALL("nav.routeNatives", found = PATHFIND::GET_GPS_BLIP_ROUTE_FOUND() != FALSE;
                     len = found ? PATHFIND::GET_GPS_BLIP_ROUTE_LENGTH() : 0);
        // The waypoint's own route from the game's GPS slots; a route only when it is plausible for this waypoint (at
        // least most of the straight line, not absurd). The blip-route native stays as a fallback for the length.
        bool read = false;
        VH_PERF_CALL("nav.readGpsRoute", read = readGpsRoute());
        const bool gps = read && g_nav.length >= g_nav.straight * 0.8f && g_nav.length < g_nav.straight * 6.f + 500.f;
        if (!gps) { g_nav.n = 0; g_nav.turnCount = 0; }
        g_nav.haveRoute = gps;
        if (gps) trackRoute(p);
        g_nav.byRoad = gps || (len > 0 && len >= g_nav.straight * 0.8f && len < g_nav.straight * 6.f + 500.f);
        g_nav.route = gps ? g_nav.remaining : g_nav.byRoad ? static_cast<float>(len) : g_nav.straight;
        if (gps && !g_nav.foundLogged) {
            g_nav.foundLogged = true;
            char b[200];
            snprintf(b, sizeof(b), "ViceMenu: navigation: route from GPS slot %d %llu ms after the waypoint: %d points, %.0f m, %d turns on the first 1.5 km",
                     g_nav.slot, static_cast<unsigned long long>(now - g_nav.setAt), g_nav.n, g_nav.length, g_nav.turnCount);
            logLine(b);
        }
        if (g_nav.logs < 12 && (g_nav.logs == 0 || g_nav.byRoad != g_navLastByRoad)) {
            ++g_nav.logs;
            char b[160];
            snprintf(b, sizeof(b), "ViceMenu: navigation widget: route found %d, route length %d m, straight line %.0f m -> %s",
                     found ? 1 : 0, len, g_nav.straight, g_nav.byRoad ? "by road" : "straight line");
            logLine(b);
        }
        g_navLastByRoad = g_nav.byRoad;
        const int hr = CLOCK::GET_CLOCK_HOURS();  // 1 by day, 0 by night, ramps at dawn and dusk
        g_nav.light = hr >= 8 && hr < 18 ? 1.f : hr >= 20 || hr < 5 ? 0.f : hr < 8 ? (hr - 5) / 3.f : (20 - hr) / 2.f;
    }
    if (!g_nav.on) return;
    // Every frame: in a vehicle from the car's nose, as a car navigation does; on foot from where the camera looks.
    const Vehicle v = myVehicle();
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float s = ENTITY::GET_ENTITY_SPEED(v.valid() ? Entity(v) : Entity(me()));
    g_nav.speed = std::isfinite(s) ? s : 0.f;
    g_nav.straight = flat(p, g_nav.dest);
    if (g_nav.straight < kNavArrive) {  // there: hide until the next waypoint
        g_navArrived = true;
        g_navArrivedAt = g_nav.dest;
        g_nav.on = false;
        g_nav.haveRoute = false;
        g_nav.n = 0;
        logLine("ViceMenu: navigation: arrived - the banner hides until the next waypoint");
        return;
    }
    if (g_nav.haveRoute) {
        trackRoute(p);
        g_nav.route = g_nav.remaining;
    }
    // on foot the camera's yaw: radians in this build (degrees only when the rotation check found degrees)
    const float facing = v.valid() ? ENTITY::GET_ENTITY_HEADING(v) : CAM::GET_GAMEPLAY_CAM_ROT(2).z * (g_rotUnits == 1 ? 1.f : 57.29578f);
    // Headings as the game counts them: 0 = north, growing to the left (west = 90). The arrow aims a little ahead on
    // the road (further at speed), back to the road when you left it, straight at the waypoint without a route.
    const Vector3 aim = !g_nav.haveRoute ? g_nav.dest
                        : g_nav.offRoute ? routeAt(g_nav.along)
                                         : routeAt(g_nav.along + std::clamp(g_nav.speed * 2.2f, 25.f, 70.f));
    const float toAim = std::atan2(-(aim.x - p.x), aim.y - p.y) * 57.29578f;
    const float target = std::atan2(-(g_nav.dest.x - p.x), g_nav.dest.y - p.y) * 57.29578f;
    float cw = std::fmod(-(toAim - facing), 360.f);  // clockwise on screen from straight ahead
    if (cw < 0.f) cw += 360.f;
    float diff = std::fmod(cw - g_nav.angle + 540.f, 360.f) - 180.f;  // the shorter way round
    if (!std::isfinite(diff)) diff = 0.f;
    // Smooth at any frame rate: about 90 % of the way in a quarter of a second.
    const float dt = std::clamp((now - g_nav.frameAt) / 1000.f, 0.f, 0.25f);
    g_nav.frameAt = now;
    const float k = std::fabs(diff) > 150.f ? 1.f : 1.f - std::exp(-dt * 9.f);
    g_nav.angle = std::fmod(g_nav.angle + diff * k + 360.f, 360.f);
    g_nav.head = static_cast<int>(g_nav.angle / (360.f / vhspeedo::kHeads) + 0.5f) % vhspeedo::kHeads;
    g_nav.bearing = std::fmod(360.f - target, 360.f);  // clockwise from north, as on a compass
    if (g_nav.bearing < 0.f) g_nav.bearing += 360.f;
}

// Text with a dark rim (four shadows, then the text): readable on any background.
void rimText(const char* s, float x, float y, float size, uint32_t colour, int align, uint32_t rimAlpha) {
    const float oy = std::max(0.0007f, size * 0.045f), ox = oy * 9.f / 16.f;
    const uint32_t rim = rimAlpha & 0xFF;
    const float dx[4] = {-ox, ox, -ox, ox}, dy[4] = {-oy, -oy, oy, oy};
    for (int i = 0; i < 4; ++i) wText(s, x + dx[i], y + dy[i], size, rim, align);
    wText(s, x, y, size, colour, align);
}

std::string navDistance(float m) {
    char b[32];
    if (g_unit) {
        if (m < 320.f) snprintf(b, sizeof(b), "%.0f yd", std::round(m * 1.0936f / 10.f) * 10.f);
        else snprintf(b, sizeof(b), "%.1f mi", m / 1609.344f);
    } else {
        if (m < 1000.f) snprintf(b, sizeof(b), "%.0f m", std::round(m / 10.f) * 10.f);
        else snprintf(b, sizeof(b), "%.1f km", m / 1000.f);
    }
    return b;
}

// The banner's box: kNavW wide, kNavBoxH high (the badge; the capsule is kNavH high, centred on it). Top centre, just
// under the game's compass and its waypoint distance, unless it was moved (Arrange widgets).
constexpr float kNavW = 0.235f, kNavH = 0.066f, kNavBoxH = kNavH * 1.16f;
void navBox(bool, float& x, float& y) {
    const float s = widgetScale(2);
    if (placed(2)) {
        x = std::clamp(g_place[2].x, 0.f, 1.f - kNavW * s);
        y = std::clamp(g_place[2].y, 0.f, 1.f - kNavBoxH * s);
        return;
    }
    x = 0.5f - kNavW * s / 2;
    y = 0.1f;
}

const char* navInstruction(int kind) {
    static const char* const k[9] = {"Straight on", "Bear right", "Turn right", "Sharp right", "Make a U-turn",
                                     "Bear left", "Turn left", "Sharp left", "You have arrived"};
    return k[std::clamp(kind, 0, 8)];
}
void drawIcon(int tex, int kind, float cx, float cy, float h, float opacity) {
    const float w = h * 9.f / 16.f;
    const int* a = vhspeedo::kIconAt[std::clamp(kind, 0, 8)];
    wImg(tex, cx - w / 2, cy - h / 2, w, h, a[0], a[1], vhspeedo::kIcon, vhspeedo::kIcon, opacity);
}
void drawHead(int tex, int index, float x, float y, float h, float opacity) {
    const int* a = vhspeedo::kHeadAt[((index % vhspeedo::kHeads) + vhspeedo::kHeads) % vhspeedo::kHeads];
    wImg(tex, x, y, h * 9.f / 16.f, h, a[0], a[1], vhspeedo::kHead, vhspeedo::kHead, opacity);
}

void drawNav(bool, bool preview) {
    if (!preview && (!g_navWidget || !g_nav.on || g_open || screen() || g_widgetsHidden)) return;
    const int tex = speedoTexture();
    if (tex < 0) return;  // the banner is all art from VINCO_Speedo.png
    float x, y;
    navBox(true, x, y);
    WidgetScale scaled(x, y, widgetScale(2));
    constexpr float ax = 9.f / 16.f;  // height units to width units
    const float light = preview ? 1.f : g_nav.light, D = kNavBoxH, H = kNavH, cy = y + D / 2;
    // The state: arrived, a turn ahead, follow the road, the game still finding the route, or the direct line.
    const ULONGLONG now = GetTickCount64();
    const bool here = !preview && (g_nav.straight < 40.f || (g_nav.haveRoute && g_nav.remaining < 25.f));
    const bool route = preview || g_nav.haveRoute;
    const bool turnShown = preview || (route && g_nav.turn >= 0 && g_nav.turnIn < 1500.f);
    const bool finding = !preview && !route && !g_nav.byRoad && now - g_nav.setAt < 4000;
    const int kind = preview ? T_RIGHT : here ? T_ARRIVE : turnShown ? g_nav.turns[g_nav.turn].kind : T_STRAIGHT;
    const float turnIn = preview ? 184.f : g_nav.turnIn;
    const float left = preview ? 3060.f : g_nav.byRoad ? g_nav.route : g_nav.straight;
    // The capsule, three slices so its round ends keep their shape; the badge covers its left end.
    const int* c = vhspeedo::kCap;
    const float sc = H / (c[3] - 2 * vhspeedo::kCapMargin), m = vhspeedo::kCapMargin * sc;
    const float end = (vhspeedo::kCapMargin + vhspeedo::kCapRadius) * sc * ax;
    const float x0 = x + D * 0.12f * ax - m * ax, x1 = x + kNavW + m * ax, top = cy - H / 2 - m, hh = H + 2 * m;
    const float glass = 0.62f + 0.28f * light;
    wImg(tex, x0, top, end, hh, c[0], c[1], vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[3], glass);
    wImg(tex, x0 + end, top, std::max(0.f, x1 - x0 - 2 * end), hh, c[0] + vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[1],
                    c[2] - 2 * (vhspeedo::kCapMargin + vhspeedo::kCapRadius), c[3], glass);
    wImg(tex, x1 - end, top, end, hh, c[0] + c[2] - vhspeedo::kCapMargin - vhspeedo::kCapRadius, c[1],
                    vhspeedo::kCapMargin + vhspeedo::kCapRadius, c[3], glass);
    // The badge: dark glass, a mint ring with a glow; the turn symbol (or, without a route, the arrow) inside.
    const int* bd = vhspeedo::kBadge;
    const float bs = D / (bd[3] - 2 * vhspeedo::kBadgeMargin), outer = bd[3] * bs, bcx = x + D / 2 * ax;
    wImg(tex, bcx - outer / 2 * ax, cy - outer / 2, outer * ax, outer, bd[0], bd[1], bd[2], bd[3], 0.42f + 0.18f * light);
    if (route || here) drawIcon(tex, kind, bcx, cy, D * 0.58f, 1.f);
    else drawHead(tex, g_nav.head, bcx - D * 0.3f * ax, cy - D * 0.3f, D * 0.6f, finding ? 0.5f : 1.f);
    // A thin divider, then the text: the small arrow and the big distance, the instruction below.
    const float div = bcx + (D / 2 + 0.012f) * ax;
    wRect(div, cy - H * 0.27f, 0.0011f, H * 0.54f, 0xFFFFFF40);
    const float tx = div + 0.011f, row1 = cy - H * 0.43f, row2 = cy + H * 0.08f;
    const uint32_t rim = 0x30 + static_cast<uint32_t>((1.f - light) * 0x30);
    std::string big, line;
    if (here) { big = "Here"; line = navInstruction(T_ARRIVE); }
    else if (finding) { big = navDistance(g_nav.straight); line = "Finding the route\xE2\x80\xA6"; }
    else if (turnShown) { big = navDistance(turnIn); line = std::string(navInstruction(kind)) + "  \xC2\xB7  " + navDistance(left) + " left"; }
    else if (route || g_nav.byRoad) { big = navDistance(left); line = "Follow the road"; }
    else {
        static const char* const kCompass[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
        big = navDistance(g_nav.straight);
        line = std::string("Direct  \xC2\xB7  towards ") + kCompass[static_cast<int>(g_nav.bearing / 45.f + 0.5f) % 8];
    }
    const float hs = H * 0.30f;
    if (!here) drawHead(tex, preview ? 0 : g_nav.head, tx, row1 + H * 0.05f, hs, 1.f);
    rimText(big.c_str(), tx + (here ? 0.f : hs * ax + 0.005f), row1, H * 0.40f, 0xF4F7FAFF, 0, rim);
    rimText(line.c_str(), tx, row2, H * 0.205f, 0xE6EBF1FF, 0, rim);
    // On the right: the turn after this one when it follows closely, else the time to the waypoint; the bar fills as
    // the turn comes closer.
    const float rx = x + kNavW - 0.016f, barW = 0.052f;
    const int then = preview ? -1 : g_nav.then;
    if (then >= 0 && turnShown && !here) {
        wText("then", rx - H * 0.36f * ax - 0.003f, row1 + H * 0.12f, H * 0.15f, 0xC9D1DBFF, 2);
        drawIcon(tex, g_nav.turns[then].kind, rx - H * 0.18f * ax, row1 + H * 0.20f, H * 0.36f, 0.95f);
    } else if (!here) {
        const float speed = preview ? 17.f : g_nav.speed;
        char b[32] = "";
        if (speed >= 2.f) {
            const long s = static_cast<long>(left / speed);
            if (s >= 3600) snprintf(b, sizeof(b), "%ld h %02ld", s / 3600, s / 60 % 60);
            else if (s >= 60) snprintf(b, sizeof(b), "%ld min", (s + 30) / 60);
            else snprintf(b, sizeof(b), "%ld s", s);
        }
        rimText(b, rx, row1 + H * 0.07f, H * 0.22f, 0xC9D1DBFF, 2, rim);
    }
    if (turnShown && !here) {
        const float frac = preview ? 0.6f : std::clamp(1.f - turnIn / std::max(g_nav.turnFrom, 1.f), 0.f, 1.f);
        const float bh = H * 0.085f, by = row2 + H * 0.07f, bx = rx - barW;
        const int* t = vhspeedo::kBarTrack;
        const int* f = vhspeedo::kBarFill;
        wImg(tex, bx, by, barW, bh, t[0], t[1], t[2], t[3], 0.22f);
        if (frac > 0.02f) wImg(tex, bx, by, std::max(barW * frac, bh * ax), bh, f[0], f[1], f[2], f[3], 1.f);
    }
}

// ---- Arrange widgets (2026-12-19): the weather widget, the speedometer and the navigation widget can be dragged with
// the mouse anywhere on the screen (Arrange widgets: menu.cpp drives the mode, here are the boxes, the drawing and the
// file). The places are kept in ViceMenu_Widgets.ini beside the menu, as screen fractions, so they fit any resolution.
const char* const kWidgetNames[kWidgets] = {"Weather", "Speedometer", "Navigation", "Story meters"};
void metersBox(float& x, float& y, float& w, float& h);
void widgetBox(int i, float& x, float& y, float& w, float& h) {
    if (i == 0) { weatherBox(x, y); w = kWeatherW * widgetScale(0); h = kWeatherH * widgetScale(0); return; }
    if (i == 1) { speedoBox(x, y, w, h); return; }
    if (i == 3) { metersBox(x, y, w, h); return; }
    navBox(true, x, y);
    w = kNavW * widgetScale(2); h = kNavBoxH * widgetScale(2);
}
int widgetAt(float mx, float my) {  // the topmost under the mouse: navigation, speedometer, weather
    for (int i = kWidgets - 1; i >= 0; --i) {
        float x, y, w, h;
        widgetBox(i, x, y, w, h);
        if (mx >= x && mx <= x + w && my >= y && my <= y + h) return i;
    }
    return -1;
}
void moveWidget(int i, float x, float y) {
    float bx, by, w, h;
    widgetBox(i, bx, by, w, h);
    g_place[i].x = std::clamp(x, 0.f, 1.f - w);
    g_place[i].y = std::clamp(y, 0.f, 1.f - h);
}
void savePlaces() {
    std::ofstream out(menuFile(L"ViceMenu_Widgets.ini"), std::ios::trunc);
    if (!out) return logLine("ViceMenu: widgets: ViceMenu_Widgets.ini could not be written");
    out << "; VINCO widget places (screen fractions, top left; -1 = the default place). Keep it when you update.\n[places]\n";
    static const char* const keys[kWidgets] = {"weather", "speedometer", "navigation", "meters"};
    char b[96];
    for (int i = 0; i < kWidgets; ++i) {
        snprintf(b, sizeof(b), "%s=%.4f,%.4f\n", keys[i], g_place[i].x, g_place[i].y);
        out << b;
    }
    out << "[sizes]\n";  // percent, 60 to 160
    for (int i = 0; i < kWidgets; ++i) {
        snprintf(b, sizeof(b), "%s_size=%d\n", keys[i], 60 + 10 * g_sizePick[i]);
        out << b;
    }
}
void loadPlaces() {
    static bool done = false;
    if (done) return;
    done = true;
    std::ifstream in(menuFile(L"ViceMenu_Widgets.ini"));
    std::string line;
    static const char* const keys[kWidgets] = {"weather", "speedometer", "navigation", "meters"};
    while (std::getline(in, line)) {
        for (int i = 0; i < kWidgets; ++i) {
            const std::string k = std::string(keys[i]) + "=";
            if (line.rfind(k, 0) != 0) continue;
            float x = -1.f, y = -1.f;
            if (sscanf_s(line.c_str() + k.size(), "%f,%f", &x, &y) == 2 && x >= 0.f && x <= 1.f && y >= 0.f && y <= 1.f)
                g_place[i] = {x, y};
        }
        for (int i = 0; i < kWidgets; ++i) {
            const std::string k = std::string(keys[i]) + "_size=";
            int pct = 0;
            if (line.rfind(k, 0) == 0 && sscanf_s(line.c_str() + k.size(), "%d", &pct) == 1 && pct >= 60 && pct <= 160)
                g_sizePick[i] = (pct - 60 + 5) / 10;
        }
    }
}
Place g_placeBefore[kWidgets];  // the places when Arrange widgets started, for ESC
void arrangeBegin() { for (int i = 0; i < kWidgets; ++i) g_placeBefore[i] = g_place[i]; }
void arrangeCancel() { for (int i = 0; i < kWidgets; ++i) g_place[i] = g_placeBefore[i]; }
void resetPlace(int i) { if (i >= 0 && i < kWidgets) g_place[i] = Place{}; }
// + / - while arranging, and the menu's size rows: keeps the widget on screen and the file current.
void resizeWidget(int i, int step) {
    if (i < 0 || i >= kWidgets) return;
    g_sizePick[i] = std::clamp(g_sizePick[i] + step, 0, 10);
    if (placed(i)) moveWidget(i, g_place[i].x, g_place[i].y);
}
void sizeChanged(int i) {
    if (i >= 0 && i < kWidgets && placed(i)) moveWidget(i, g_place[i].x, g_place[i].y);
    savePlaces();
}
void resetPlaces() {
    for (auto& p : g_place) p = Place{};
    for (int& s : g_sizePick) s = 4;  // 100 %
    savePlaces();
}
void frameBox(float x, float y, float w, float h, uint32_t c) {
    const float t = 0.0022f, tx = t * 9.f / 16.f;
    vhtheme::rect(x, y, w, t, c);
    vhtheme::rect(x, y + h - t, w, t, c);
    vhtheme::rect(x, y, tx, h, c);
    vhtheme::rect(x + w - tx, y, tx, h, c);
}
void drawMeters(bool preview);
// The arrange screen: every widget with sample values, a frame and its name; the one under the mouse or in hand mint.
void drawArrange(int hot, int held) {
    // A faint veil over the whole screen (2026-12-20). The overlay is a layered window, and Windows sends the mouse
    // through every fully transparent pixel to the game below, whose layer (VODKA) hides the pointer: with only the
    // widgets drawn, the pointer vanished everywhere else. Any pixel with some alpha keeps the mouse on the overlay.
    vhtheme::rect(0.f, 0.f, 1.f, 1.f, 0x0000001C);
    const int tex = speedoTexture();
    drawWeatherBody();
    if (!g_wt.valid) {
        float x, y;
        weatherBox(x, y);
        vhtheme::rect(x, y, kWeatherW * widgetScale(0), kWeatherH * widgetScale(0), 0x0E111880);
    }
    float x, y, w, h;
    speedoBox(x, y, w, h);
    if (tex >= 0) {
        drawImageRegion(tex, x, y, w, h, 0, 0, vhspeedo::kDial, vhspeedo::kDial, 1.f);
        const float k = h / vhspeedo::kDial, kx = w / vhspeedo::kDial, cx = x + w / 2, cy = y + h / 2;
        for (int i = 0; i < vhspeedo::kMainSegments * 45 / 100; ++i) {
            const auto& s = vhspeedo::kMain[i];
            drawImageRegion(tex, cx + s.ox * kx, cy + s.oy * k, vhspeedo::kCell * kx, vhspeedo::kCell * k, s.sx, s.sy,
                            vhspeedo::kCell, vhspeedo::kCell, 1.f);
        }
        const float s = widgetScale(1);
        vhtheme::text("112", cx, cy - 0.034f * s, 0.046f * s, 0xF2F5F8FF, 1);
        vhtheme::text(unitName(), cx, cy + 0.014f * s, 0.0110f * s, 0xAEB6C2FF, 1);
    } else {
        vhtheme::rect(x, y, w, h, 0x0E111880);
    }
    drawNav(true, true);
    drawMeters(true);
    for (int i = 0; i < kWidgets; ++i) {
        widgetBox(i, x, y, w, h);
        const bool on = i == hot || i == held;
        frameBox(x, y, w, h, on ? 0x7CF0B4FF : 0xFFFFFF70);
        const float ly = y > 0.03f ? y - 0.024f : y + h + 0.004f;
        rimText(placed(i) ? kWidgetNames[i] : (std::string(kWidgetNames[i]) + "  \xC2\xB7  default place").c_str(), x, ly,
                0.0140f, on ? 0x7CF0B4FF : 0xF2F5F8FF, 0, 0xA0);
    }
    vhtheme::rect(0.30f, 0.020f, 0.40f, 0.074f, 0x0E1118D8);
    vhtheme::text("Arrange widgets", 0.50f, 0.028f, 0.020f, 0x7CF0B4FF, 1);
    vhtheme::text("Drag a widget with the mouse  \xC2\xB7  + / - size  \xC2\xB7  R puts the one under the mouse back", 0.50f, 0.054f,
                  0.0125f, 0xF2F5F8FF, 1);
    vhtheme::text("ENTER or F4 keeps  \xC2\xB7  ESC cancels", 0.50f, 0.073f, 0.0125f, 0xAEB6C2FF, 1);
}

// The same card in the menu: Home's right column (redesign_view.inc), in the menu's pixel layout.
float drawMenuCard(float x, float y, float w) {
    if (!inMenu()) return 0.f;
    updateWidget();
    if (!g_wt.valid) return 0.f;
    const vhhub::Rect card{x - 8, y, w + 16, 104};
    vhhub::softR(card, vhui::kSelected, vhui::kRadControl);
    vhhub::R(card.x, card.y + 10, 3, card.h - 20, g_wt.iconColour);
    vhui::kicker("Weather", x + 6, y + 10, vhui::kSoft);
    vhhub::T(g_wt.icon, x + 6, y + 30, 34, g_wt.iconColour);
    vhhub::T(g_wt.temp, x + 58, y + 30, 26, vhui::kText);
    vhhub::T(vhui::clip(g_wt.sky, 24), x + w - 150, y + 32, 13, vhui::kText);
    if (!g_wt.next.empty()) vhhub::T(vhui::clip(g_wt.next, 24), x + w - 150, y + 52, 12, vhui::kSoft);
    vhhub::T(g_wt.extra, x + 6, y + 80, 11.5f, vhui::kMuted);
    return card.h + 12.f;
}

// ---- Route arrows (2026-12-20): what the built-in Lua mod Route arrows asks for --------------------------------------
// The route is the navigation's copy (read a few times a second from the game's GPS slot). Points are spaced from the
// route's end, so they stay put while the route is read again (it starts at the player each time). Each point stands on
// the ground: GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD from 3 m above the route, once per 2 m cell (kept), and only when it
// lies within 4 m of the route's own height (bridges, tunnels: the route's height then).
std::unordered_map<int64_t, float> g_groundCache;
float routeGround(const Vector3& p) {
    const int64_t key = (static_cast<int64_t>(std::lround(p.x / 2.f)) << 32) ^ static_cast<int64_t>(static_cast<uint32_t>(std::lround(p.y / 2.f)));
    const auto it = g_groundCache.find(key);
    if (it != g_groundCache.end()) return std::fabs(it->second - p.z) < 4.f ? it->second : p.z;
    if (g_groundCache.size() > 4000) g_groundCache.clear();
    alignas(16) float normal[4] = {};
    alignas(16) float found[4] = {};
    Vector3 from = p;
    from.z = p.z + 3.f;
    float z = p.z;
    if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(from, reinterpret_cast<Any>(found), reinterpret_cast<Any>(normal)) &&
        std::isfinite(found[0]))
        z = found[0];
    g_groundCache[key] = z;
    return std::fabs(z - p.z) < 4.f ? z : p.z;
}
bool routeAhead(float ahead, float step, std::vector<lh::RoutePoint>* out) {
    g_routeWantedAt = GetTickCount64();
    if (!g_nav.on || !g_nav.haveRoute || g_nav.n < 2 || g_open || screen()) return false;
    const float end = g_nav.cum[g_nav.n - 1];
    const float leftNow = end - g_nav.along;
    // the first point: the next multiple of STEP counted back from the route's end
    float a = end - std::floor(std::max(0.f, leftNow - 0.5f) / step) * step;
    for (int k = 0; k < 64 && a <= g_nav.along + ahead && a < end; ++k, a += step) {
        const Vector3 at = routeAt(a), back = routeAt(std::max(0.f, a - 2.f)), fwd = routeAt(a + 2.f);
        lh::RoutePoint r;
        r.x = at.x, r.y = at.y, r.z = routeGround(at);
        r.heading = std::atan2(-(fwd.x - back.x), fwd.y - back.y) * 57.29578f;
        r.dist = a - g_nav.along;
        for (int i = 0; i < g_nav.turnCount; ++i)
            if (std::fabs(g_nav.turns[i].along - a) <= step * 0.5f) r.turn = g_nav.turns[i].kind;
        out->push_back(r);
    }
    return true;
}
// GET_SCREEN_COORD_FROM_WORLD_COORD (0x3374F13934AF2850, corroborated: a vector and two out values). The first calls
// are logged with the raw values, to see whether this build gives 0..1 (as GTA V) or pixels.
bool worldToScreen(Vector3 p, float* sx, float* sy) {
    static const bool has = nativeExists(0x3374F13934AF2850ull) != FALSE;
    if (!has) return false;
    alignas(16) float x[4] = {}, y[4] = {};
    const bool ok = GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(p, reinterpret_cast<Any>(x), reinterpret_cast<Any>(y)) != FALSE;
    static int logs = 0;
    if (logs < 6) {
        ++logs;
        char b[160];
        snprintf(b, sizeof(b), "ViceMenu: world to screen: (%.1f, %.1f, %.1f) -> %s %.4f, %.4f", p.x, p.y, p.z, ok ? "on screen" : "off screen", x[0], y[0]);
        logLine(b);
    }
    if (!ok || !std::isfinite(x[0]) || !std::isfinite(y[0]) || x[0] < -0.05f || x[0] > 1.05f || y[0] < -0.05f || y[0] > 1.05f) return false;
    *sx = x[0], *sy = y[0];
    return true;
}

// ---- Story meters (2026-12-20): the Jason & Lucia relationship and both criminal profiles, live --------------------
// Idea: the mod "HUD Meters". Values: the game's own story natives, as VISE 0.9.1 (MIT) reads them, credit there to
// Kerosene's temperament research (MIT): relationship value 0..100 (0x90E741FD01D39097, no arguments, float),
// temperament score per character -100..+10 (0xDBC5FD94E329B1B7, joaat("jason") / joaat("lucia"), float); score bands
// Professional above -11, Hardened above -41, Violent above -71, else Psycho. Read once a second, nothing is written.
int g_meters = 0;  // 0 off, 1 when a value changes (6 s), 2 always
struct Meters { bool ok = false; float rel = -1.f, crim[2] = {0.f, 0.f}; bool crimOk[2] = {false, false}; ULONGLONG changedAt = 0; int flash[3] = {0, 0, 0}; } g_mt;
const char* crimBand(float s) { return s > -11.f ? "Professional" : s > -41.f ? "Hardened" : s > -71.f ? "Violent" : "Psycho"; }
void tickMeters() {
    static ULONGLONG at = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_meters || now - at < 1000) return;
    at = now;
    static const bool hasRel = nativeExists(0x90E741FD01D39097ull) != FALSE, hasCrim = nativeExists(0xDBC5FD94E329B1B7ull) != FALSE;
    Meters m = g_mt;
    const float rel = hasRel ? PLAYER::_0x90E741FD01D39097() : NAN;
    m.rel = std::isfinite(rel) && rel >= 0.f && rel <= 100.5f ? rel : -1.f;
    static const Hash kKeys[2] = {0x257E5BACu, 0x2FE5AF54u};  // joaat("jason"), joaat("lucia")
    for (int c = 0; c < 2; ++c) {
        const float s = hasCrim ? PLAYER::_0xDBC5FD94E329B1B7(static_cast<int>(kKeys[c])) : NAN;
        m.crimOk[c] = std::isfinite(s) && s >= -100.5f && s <= 10.5f;
        m.crim[c] = m.crimOk[c] ? s : 0.f;
    }
    m.ok = m.rel >= 0.f || m.crimOk[0] || m.crimOk[1];
    if (g_mt.ok) {  // what moved: green up, red down, for 6 s
        const float before[3] = {g_mt.rel, g_mt.crim[0], g_mt.crim[1]}, after[3] = {m.rel, m.crim[0], m.crim[1]};
        for (int i = 0; i < 3; ++i)
            if (std::fabs(after[i] - before[i]) >= 0.5f) { m.flash[i] = after[i] > before[i] ? 1 : -1; m.changedAt = now; }
    }
    if (now - m.changedAt > 6000) m.flash[0] = m.flash[1] = m.flash[2] = 0;
    static bool logged = false;
    if ((!logged && m.ok) || m.changedAt == now) {
        logged = true;
        char b[200];
        snprintf(b, sizeof(b), "ViceMenu: story meters: relationship %.1f, Jason %.1f (%s), Lucia %.1f (%s)", m.rel, m.crim[0],
                 m.crimOk[0] ? crimBand(m.crim[0]) : "n/a", m.crim[1], m.crimOk[1] ? crimBand(m.crim[1]) : "n/a");
        logLine(b);
    }
    if (!g_mt.ok && m.ok) m.changedAt = now;  // shown once at the start in the "when it changes" mode
    g_mt = m;
}
constexpr float kMetersW = 0.150f, kMetersH = 0.098f;
void metersBox(float& x, float& y, float& w, float& h) {
    const float s = widgetScale(3);
    w = kMetersW * s; h = kMetersH * s;
    if (placed(3)) { x = std::min(g_place[3].x, 1.f - w); y = std::min(g_place[3].y, 1.f - h); return; }
    x = 0.012f; y = 0.24f;  // left, above the minimap and clear of the mini bar's top
}
void drawMeters(bool preview) {
    if (!preview) {
        tickMeters();
        if (!g_meters || !g_mt.ok || g_open || screen() || g_widgetsHidden) return;
        if (g_meters == 1 && GetTickCount64() - g_mt.changedAt > 6000) return;
    }
    float x, y, w, h;
    metersBox(x, y, w, h);
    WidgetScale scaled(x, y, widgetScale(3));
    w = kMetersW; h = kMetersH;
    const int tex = speedoTexture();
    if (tex >= 0) wImg(tex, x, y, w, h, vhspeedo::kPanel[0], vhspeedo::kPanel[1], vhspeedo::kPanel[2], vhspeedo::kPanel[3], 1.f);
    else wRect(x, y, w, h, 0x0E111890);
    const Meters m = preview && !g_mt.ok ? Meters{true, 72.f, {-18.f, 4.f}, {true, true}, 0, {0, 1, 0}} : g_mt;
    constexpr float in = 0.0105f, rowH = 0.027f;
    const float barX = x + 0.060f, barW = w - 0.060f - in - 0.030f, ax = 9.f / 16.f;
    const char* labels[3] = {"Together", "Jason", "Lucia"};
    for (int i = 0; i < 3; ++i) {
        const float ry = y + 0.010f + rowH * i;
        const bool have = i == 0 ? m.rel >= 0.f : m.crimOk[i - 1];
        const float v = i == 0 ? m.rel : m.crim[i - 1];
        const float frac = !have ? 0.f : i == 0 ? v / 100.f : (v + 100.f) / 110.f;
        const uint32_t flash = m.flash[i] > 0 ? 0x7CF0B4FF : m.flash[i] < 0 ? 0xFF7A7AFF : 0xF2F5F8FF;
        wText(labels[i], x + in, ry + 0.001f, 0.0125f, flash, 0);
        char val[40];
        if (!have) snprintf(val, sizeof(val), "-");
        else if (i == 0) snprintf(val, sizeof(val), "%d", static_cast<int>(std::lround(v)));
        else snprintf(val, sizeof(val), "%s", crimBand(v));
        wText(val, x + w - in, ry + 0.012f, 0.0105f, 0xAEB6C2FF, 2);
        const float bh = 0.0075f, by = ry + 0.004f;
        if (tex >= 0) {
            const int* tr = vhspeedo::kBarTrack;
            const int* fi = vhspeedo::kBarFill;
            wImg(tex, barX, by, barW, bh, tr[0], tr[1], tr[2], tr[3], 0.22f);
            if (frac > 0.02f) wImg(tex, barX, by, std::max(barW * std::clamp(frac, 0.f, 1.f), bh * ax), bh, fi[0], fi[1], fi[2], fi[3], 1.f);
        } else {
            wRect(barX, by, barW, bh, 0xFFFFFF30);
            wRect(barX, by, barW * std::clamp(frac, 0.f, 1.f), bh, flash);
        }
    }
}

// ---- Parked cars and scenario people: the game's density getters (VODKA hooks.rs Population) ----------------------
// Each getter is vmovss xmm0, [rip+disp32]; ret. Its disp is pointed at our own value (near the image), which the tick
// keeps at the game's value times the factor, so mission settings still count. Back to the old disp when switched off.
constexpr uint32_t kDensityGetters[2] = {0x000E9F40 /* scenario peds */, 0x04F566A0 /* parked vehicles */};
const float kDensityFactors[] = {1.f, 0.f, 0.25f, 0.5f, 0.75f, 1.25f, 1.5f};
int g_densPick[2] = {0, 0};
struct DensityPatch { bool patched = false; int32_t oldDisp = 0; uint64_t global = 0; float* ours = nullptr; std::string why; } g_dens[2];
// 2026-12-19: VODKA always detours these getters (its crowd/traffic density, even at 1.0), so the disp cannot be
// pointed elsewhere there. Then the factor goes through the game's per-frame natives instead, as Traffic does.
bool g_densNative[2] = {false, false};

bool writeDisp(uint64_t address, int32_t disp) {
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(address), 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    InterlockedExchange(reinterpret_cast<volatile LONG*>(address), static_cast<LONG>(disp));
    VirtualProtect(reinterpret_cast<void*>(address), 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), 4);
    return true;
}
void densityUnpatch(int i) {
    DensityPatch& d = g_dens[i];
    if (!d.patched) return;
    writeDisp(at(kDensityGetters[i]) + 4, d.oldDisp);
    d.patched = false;
}
bool densityPatch(int i) {
    DensityPatch& d = g_dens[i];
    if (d.patched) return true;
    if (!ready()) { d.why = "only for game build 1.0.2.1"; return false; }
    const uint64_t f = at(kDensityGetters[i]);
    static const uint8_t kHead[4] = {0xC5, 0xFA, 0x10, 0x05};
    static const uint8_t kRet[1] = {0xC3};
    if (!bytesAt(f, kHead, 4) || !bytesAt(f + 8, kRet, 1)) {
        d.why = "the game's code differs here (the layer may scale density itself, e.g. VODKA's crowd/traffic density)";
        return false;
    }
    if ((f + 4) % 4 != 0) { d.why = "unaligned code, left alone"; return false; }
    int32_t disp = 0;
    uint8_t* page = nearPage();
    if (!rd(f + 4, disp) || !page) { d.why = "no memory near the game image"; return false; }
    d.oldDisp = disp;
    d.global = f + 8 + static_cast<int64_t>(disp);
    d.ours = reinterpret_cast<float*>(page + 0x100 + i * 8);
    float now = 1.f;
    rd(d.global, now);
    *d.ours = now;
    const int64_t rel = reinterpret_cast<int64_t>(d.ours) - static_cast<int64_t>(f + 8);
    if (!fitsRel32(rel) || !writeDisp(f + 4, static_cast<int32_t>(rel))) { d.why = "could not point the getter at the new value"; return false; }
    d.patched = true;
    d.why.clear();
    return true;
}
void densityChanged(int i) {
    static const char* const kWhat[2] = {"scenario people", "parked cars"};
    char b[200];
    g_densNative[i] = false;
    if (g_densPick[i] == 0) {
        densityUnpatch(i);
        snprintf(b, sizeof(b), "ViceMenu: %s density: the game's own again", kWhat[i]);
    } else if (densityPatch(i)) {
        snprintf(b, sizeof(b), "ViceMenu: %s density x%.2f (getter 0x%X now reads our value)", kWhat[i], kDensityFactors[g_densPick[i]], kDensityGetters[i]);
    } else {
        g_densNative[i] = true;
        snprintf(b, sizeof(b), "ViceMenu: %s density x%.2f through the game's per-frame native (getter: %s)", kWhat[i],
                 kDensityFactors[g_densPick[i]], g_dens[i].why.c_str());
    }
    logLine(b);
}
void tickDensity() {
    // Natives each script tick, after the Traffic / Pedestrians rows (their factor is multiplied in).
    if (g_densNative[1] && g_densPick[1] > 0)
        VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensityFactors[std::clamp(g_densPick[1], 0, 6)] *
                                                                  (S.traffic != 4 ? kDensity[S.traffic] : 1.f));
    if (g_densNative[0] && g_densPick[0] > 0)
        PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensityFactors[std::clamp(g_densPick[0], 0, 6)] *
                                                            (S.peds != 4 ? kDensity[S.peds] : 1.f));
    for (int i = 0; i < 2; ++i) {
        DensityPatch& d = g_dens[i];
        if (!d.patched || !d.ours) continue;
        float game = 1.f;
        if (!rd(d.global, game) || !std::isfinite(game)) game = 1.f;
        *d.ours = game * kDensityFactors[std::clamp(g_densPick[i], 0, 6)];
    }
}

// ---- Field of view of the game camera (store at 0x053AFAC5, final frame from the getter at 0x053D3CD0) --------------
constexpr uint32_t kFovStore = 0x053AFAC5, kFovGetter = 0x053D3CD0;
const float kFovScales[] = {1.f, 1.1f, 1.2f, 1.3f, 1.4f, 1.6f};
int g_fovPick = 0;
int g_fovState = 0;  // 0 not tried, 1 installed, -1 not possible
std::string g_fovWhy;
std::atomic<float> g_fovScale{1.f};
uintptr_t g_fovFinal = 0;
uint32_t g_fovRecent[64] = {};
unsigned g_fovRecentAt = 0;

bool fovInstall() {
    if (g_fovState) return g_fovState == 1;
    g_fovState = -1;
    if (!ready()) { g_fovWhy = "only for game build 1.0.2.1"; return false; }
    const uint64_t store = at(kFovStore), getter = at(kFovGetter);
    static const uint8_t kStore[5] = {0xC5, 0xFA, 0x11, 0x41, 0x50};  // vmovss [rcx+50h], xmm0
    static const uint8_t kGetHead[4] = {0xC5, 0xFA, 0x10, 0x05};     // vmovss xmm0, [rip+disp32]
    static const uint8_t kRet[1] = {0xC3};
    if (!bytesAt(store, kStore, 5)) { g_fovWhy = "the camera code differs (another mod or layer changed it)"; return false; }
    int32_t disp = 0;
    if (!bytesAt(getter, kGetHead, 4) || !bytesAt(getter + 8, kRet, 1) || !rd(getter + 4, disp)) { g_fovWhy = "the final-view getter differs"; return false; }
    g_fovFinal = static_cast<uintptr_t>(getter + 8 + static_cast<int64_t>(disp)) - 0x50;
    uint8_t* page = nearPage();
    if (!page) { g_fovWhy = "no memory near the game image"; return false; }
    // Thunk near the image: jmp [rip+0]; dq vhFovStub
    page[0] = 0xFF; page[1] = 0x25; page[2] = page[3] = page[4] = page[5] = 0;
    const uint64_t stub = reinterpret_cast<uint64_t>(&vhFovStub);
    memcpy(page + 6, &stub, 8);
    FlushInstructionCache(GetCurrentProcess(), page, 16);
    vhFovReturn = store + 5;
    const int64_t rel = reinterpret_cast<int64_t>(page) - static_cast<int64_t>(store + 5);
    if (!fitsRel32(rel)) { g_fovWhy = "the stub is too far from the game code"; return false; }
    // One 16-byte compare-exchange over the aligned block that holds the 5 bytes: no thread sees half a jump.
    const uint64_t block = store & ~0xFull;
    const size_t off = static_cast<size_t>(store - block);
    if (off + 5 > 16) { g_fovWhy = "the store crosses a 16-byte line"; return false; }
    DWORD old = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(block), 16, PAGE_EXECUTE_READWRITE, &old)) { g_fovWhy = "the code page is protected"; return false; }
    alignas(16) int64_t cmp[2], neu[2];
    memcpy(cmp, reinterpret_cast<const void*>(block), 16);
    memcpy(neu, cmp, 16);
    uint8_t* bytes = reinterpret_cast<uint8_t*>(neu);
    bytes[off] = 0xE9;
    const int32_t rel32 = static_cast<int32_t>(rel);
    memcpy(bytes + off + 1, &rel32, 4);
    const bool swapped = _InterlockedCompareExchange128(reinterpret_cast<volatile int64_t*>(block), neu[1], neu[0], cmp) != 0;
    VirtualProtect(reinterpret_cast<void*>(block), 16, old, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(block), 16);
    if (!swapped) { g_fovWhy = "the camera code changed while it was being patched"; return false; }
    g_fovState = 1;
    logLine("ViceMenu: field of view: jump to the stub at 0x053AFAC5 placed (final frame only)");
    return true;
}
void fovPicked(int i) {
    g_fovPick = std::clamp(i, 0, 5);
    if (g_fovPick == 0) { logLine("ViceMenu: field of view: normal (eases back; the jump stays, values pass through)"); return; }
    if (!fovInstall()) {
        notify("Field of view: " + g_fovWhy);
        logLine(("ViceMenu: field of view not changed: " + g_fovWhy).c_str());
        g_fovPick = 0;
        return;
    }
    if (g_wideFov) { g_wideFov = 0; fovRelease(); }  // the script-camera row would fight with it
    char b[96];
    snprintf(b, sizeof(b), "ViceMenu: field of view x%.2f (lens width, eased)", kFovScales[g_fovPick]);
    logLine(b);
}
void tickFov() {
    if (g_fovState != 1) return;
    const float target = kFovScales[std::clamp(g_fovPick, 0, 5)], now = g_fovScale.load();
    if (now == target) return;
    const float next = std::fabs(target - now) < 0.02f ? target : now + (target > now ? 0.02f : -0.02f);
    g_fovScale.store(next);
}

// ---- Teleport on a map click: a new waypoint teleports once the map is closed and the game runs again ---------------
bool g_mapClickTp = false;
Vector3 g_lastWp{};
bool g_haveLastWp = false;
ULONGLONG g_mapAt = 0;
int g_frameSeen = -1;
void mapClickRemember() {
    g_haveLastWp = HUD::IS_WAYPOINT_ACTIVE() != FALSE;
    if (g_haveLastWp) g_lastWp = MAP::_GET_WAYPOINT_COORDS();
}
void tickMapClick() {
    if (!g_mapClickTp) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_mapAt < 300) return;
    g_mapAt = now;
    const int frame = MISC::GET_FRAME_COUNT();
    const bool running = frame != g_frameSeen;
    g_frameSeen = frame;
    if (!HUD::IS_WAYPOINT_ACTIVE()) { g_haveLastWp = false; return; }
    const Vector3 w = MAP::_GET_WAYPOINT_COORDS();
    if (g_haveLastWp && std::fabs(w.x - g_lastWp.x) < 2.f && std::fabs(w.y - g_lastWp.y) < 2.f) return;
    if (!running || screen() || g_open) return;  // wait: map closed, game running, menu closed
    g_lastWp = w;
    g_haveLastWp = true;
    logLine("ViceMenu: teleport on map click: new waypoint");
    startWaypointTeleport();
}

// Labs OFF: the Lab rows here go back (density getters read the game's value again).
void labsOff() {  // Field of view left Labs 2026-12-20 (confirmed in game): it stays
    for (int i = 0; i < 2; ++i) { g_densPick[i] = 0; g_densNative[i] = false; densityUnpatch(i); }
}
// The game's weather list, once per game start: 10 s after the world is first shown (no pause menu, no loading), so
// the Game weather list row and the log have it without a click. Explorer > Read the game's weather list reads again.
void tickWeatherListAtStart() {
    static bool done = false;
    static ULONGLONG since = 0;
    if (done) return;
    if (screen()) { since = 0; return; }
    const ULONGLONG now = GetTickCount64();
    if (!since) { since = now; return; }
    if (now - since < 10000) return;
    done = true;
    logLine(("ViceMenu: at start: " + readGameWeatherList()).c_str());
}

// Radio: next track on NUM * (2026-12-19, Lab like the row it uses): in a vehicle with the menu closed, the game's own
// SKIP_RADIO_FORWARD, quietly (the game shows the station itself); the station index goes into the log as the row does.
bool g_radioKey = false;
bool g_radioKeyDown = false;
void tickRadioKey() {
    if (!g_radioKey || !g_labsEnabled || g_open) return;
    const bool down = keyDown(VK_MULTIPLY);
    if (down && !g_radioKeyDown && myVehicle().valid()) moreRadioSkip(true);
    g_radioKeyDown = down;
}

// ---- Vehicle weight (2026-12-20): the car's own mass, from ViceHook 0.26's vehicleHandlingSet (MIT, src/handling.cpp)
// The way to a vehicle's handling component is the one GET_VEHICLE_ESTIMATED_MAX_SPEED's handler takes (build 1.0.2.1:
// body 0x4AABD90 calls the entity lookup 0xD35050 with the 16-byte handle, reads the object id at +0x9C, asks 0x42E6B0
// whether it has the component and gets it from 0x5056860). The body's bytes are checked before any call. The mass sits
// in the car's physics, component+0x8 -> +0x38 -> +0x22C, its inverse 0x10 further; written only when the two multiply
// to 1, and again each frame (the game puts its own back a few seconds into a drive). A heavier car spins its wheels
// less under a lot of engine power and is pushed around less.
int g_weightPick = 0;  // 0 normal, then x1.25, x1.5, x2
const float kWeightFactors[] = {1.f, 1.25f, 1.5f, 2.f};
struct WeightHold { Vehicle car{}; float stock = 0.f; bool held = false; } g_weight;
int g_weightState = 0;  // 0 not checked, 1 usable, -1 not this build
using LookupFn = uint8_t* (*)(const Vehicle*);
using HasFn = bool (*)(uint32_t);
using CompFn = uint8_t* (*)(uint32_t);
bool weightUsable() {
    if (g_weightState) return g_weightState > 0;
    g_weightState = -1;
    if (!ready()) return false;
    const uint64_t b = at(0x4AABD90);
    static const uint8_t kLookupCall[] = {0x48, 0x8D, 0x4C, 0x24, 0x20, 0xE8};           // lea rcx, [rsp+0x20]; call lookup
    static const uint8_t kId[] = {0x8B, 0xB8, 0x9C, 0x00, 0x00, 0x00};                    // mov edi, [rax+0x9C]
    static const uint8_t kHasCall[] = {0x89, 0xF9, 0xE8};                                 // mov ecx, edi; call has
    static const uint8_t kData[] = {0x48, 0x8B, 0x48, 0x18};                               // mov rcx, [rax+0x18]
    static const uint8_t kMul[] = {0xC5, 0xFA, 0x59, 0x81, 0x9C, 0x00, 0x00, 0x00};       // vmulss xmm0, [rcx+0x9C]
    auto target = [&](uint64_t call) -> uint64_t { int32_t rel = 0; return rd(call + 1, rel) ? call + 5 + rel : 0; };
    if (!bytesAt(b + 0x20, kLookupCall, 6) || !bytesAt(b + 0x2F, kId, 6) || !bytesAt(b + 0x38, kHasCall, 3) ||
        !bytesAt(b + 0x43, kHasCall, 3) || !bytesAt(b + 0x4A, kData, 4) || !bytesAt(b + 0x5B, kMul, 8) ||
        target(b + 0x25) != at(0xD35050) || target(b + 0x3A) != at(0x42E6B0) || target(b + 0x45) != at(0x5056860)) {
        logLine("ViceMenu: vehicle weight: not available in this build (the max-speed function's bytes differ)");
        return false;
    }
    g_weightState = 1;
    return true;
}
// The mass and its inverse of a vehicle, or null; under SEH (game calls and pointer chain).
float* massOfGuarded(const Vehicle* v) {
    __try {
        uint8_t* obj = reinterpret_cast<LookupFn>(at(0xD35050))(v);
        if (!obj) return nullptr;
        const uint32_t id = *reinterpret_cast<uint32_t*>(obj + 0x9C);
        if (!reinterpret_cast<HasFn>(at(0x42E6B0))(id)) return nullptr;
        uint8_t* comp = reinterpret_cast<CompFn>(at(0x5056860))(id);
        uint8_t* a = comp ? *reinterpret_cast<uint8_t**>(comp + 0x8) : nullptr;
        uint8_t* b = a ? *reinterpret_cast<uint8_t**>(a + 0x38) : nullptr;
        float* m = b ? reinterpret_cast<float*>(b + 0x22C) : nullptr;
        if (!m || !(m[0] > 1.f && m[0] < 1e6f) || std::fabs(m[0] * m[4] - 1.f) >= 0.01f) return nullptr;
        return m;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}
bool writeMassGuarded(float* m, float v) {
    __try { m[0] = v; m[4] = 1.f / v; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void weightRelease() {
    if (g_weight.held && g_weight.car.valid() && ENTITY::DOES_ENTITY_EXIST(g_weight.car)) {
        if (float* m = massOfGuarded(&g_weight.car)) writeMassGuarded(m, g_weight.stock);
    }
    g_weight = WeightHold{};
}
void tickWeight() {
    const Vehicle v = myVehicle();
    if (g_weightPick == 0 || !v.valid()) { if (g_weight.held) weightRelease(); return; }
    if (!weightUsable()) return;
    if (g_weight.held && g_weight.car != v) weightRelease();
    float* m = massOfGuarded(&v);
    if (!m) return;
    if (!g_weight.held) {
        g_weight = WeightHold{v, m[0], true};
        char b[128];
        snprintf(b, sizeof(b), "ViceMenu: vehicle weight: %.0f kg -> %.0f kg", m[0], m[0] * kWeightFactors[std::clamp(g_weightPick, 0, 3)]);
        logLine(b);
    }
    const float want = g_weight.stock * kWeightFactors[std::clamp(g_weightPick, 0, 3)];
    if (m[0] != want) writeMassGuarded(m, want);
}

void tick() {  // each part measured in the performance log (2026-12-20)
    VH_PERF_CALL("gs.weight", tickWeight());
    VH_PERF_CALL("gs.density", tickDensity());
    VH_PERF_CALL("gs.fov", tickFov());
    VH_PERF_CALL("gs.radioKey", tickRadioKey());
    VH_PERF_CALL("gs.mapClick", tickMapClick());
    VH_PERF_CALL("gs.weatherListAtStart", tickWeatherListAtStart());
    VH_PERF_CALL("gs.loadPlaces", loadPlaces());
    VH_PERF_CALL("gs.units", tickUnits());
    VH_PERF_CALL("gs.cruise", tickCruise());
    VH_PERF_CALL("gs.trip", tickTrip());
    VH_PERF_CALL("gs.nav", tickNav());
}
}  // namespace vhgs

// Called by fov_stub.asm on the game's camera thread for every frame copy at 0x053AFAC5. Only the final frame is
// widened; a value this function returned a moment ago (the game copying the final frame back) passes unchanged.
extern "C" float vhFovFilter(float fov, void* frame) {
    const float s = vhgs::g_fovScale.load(std::memory_order_relaxed);
    if (s == 1.f || reinterpret_cast<uintptr_t>(frame) != vhgs::g_fovFinal || !(fov > 1.f && fov < 120.f)) return fov;
    uint32_t bits = 0;
    memcpy(&bits, &fov, 4);
    for (uint32_t r : vhgs::g_fovRecent)
        if (r == bits) return fov;
    float out = static_cast<float>(std::atan(std::tan(static_cast<double>(fov) * 0.008726646259971648) * s) * 114.59155902616465);
    out = std::clamp(out, 1.f, 130.f);
    memcpy(&bits, &out, 4);
    vhgs::g_fovRecent[vhgs::g_fovRecentAt++ & 63u] = bits;
    return out;
}
