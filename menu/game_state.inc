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
        if (getGameVersion() == vhwallet::kGameBuild && getGameBase()) {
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

enum Sky { CLEAR, PARTLY, CLOUDY, HAZE, FOG, DRIZZLE, RAIN, HEAVY, STORM, HURRICANE, HAIL, SAND, UNKNOWN };
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
Sky skyOf(const std::string& n) {
    if (n.empty()) return UNKNOWN;
    if (has(n, "hurricane")) return HURRICANE;
    if (has(n, "tropical") || has(n, "thunder") || has(n, "storm") || has(n, "lightning")) return has(n, "sandstorm") ? SAND : STORM;
    if (has(n, "hail")) return HAIL;
    if (has(n, "heavyrain") || has(n, "heavyshower")) return HEAVY;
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
        default: return "\xE2\x98\x81";
    }
}
uint32_t skyColour(Sky s, bool night) {
    switch (s) {
        case CLEAR: return night ? 0xC9D4FFFF : 0xFFD54AFF;
        case PARTLY: return 0xFFE08AFF;
        case DRIZZLE: case RAIN: case HEAVY: return 0x6FB7FFFF;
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
                                {0.35f, -2.5f}, {0.25f, -3.5f}, {0.3f, -3.5f}, {0.2f, -4.f}, {0.3f, -6.f}, {1.f, 1.f}, {0.8f, 0.f}};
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
int g_unit = 0;    // 0 Celsius and kph, 1 Fahrenheit and mph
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
    if (w.ok) {
        const std::string& pn = weatherName(w.prev);
        prevSky = skyOf(pn);
        t.sky = friendlyName(pn, w.prev);
        if (w.blending) {
            const std::string& nn = weatherName(w.next);
            nextSky = skyOf(nn);
            char b[96];
            snprintf(b, sizeof(b), "\xE2\x86\x92 %s  %d %%", friendlyName(nn, w.next).c_str(), static_cast<int>(w.interp * 20.f + 0.5f) * 5);
            t.next = b;
        } else {
            t.next = "Steady";
        }
        if (w.prev != g_lastPrev || w.next != g_lastNext) {
            g_lastPrev = w.prev;
            g_lastNext = w.next;
            char b[160];
            snprintf(b, sizeof(b), "ViceMenu: weather now %s (0x%08X)%s%s", t.sky.c_str(), w.prev, w.blending ? " turning into " : "",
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
    if (g_unit == 1) snprintf(temp, sizeof(temp), "%d \xC2\xB0" "F", static_cast<int>(std::lround(c * 1.8f + 32.f)));
    else snprintf(temp, sizeof(temp), "%d \xC2\xB0" "C", static_cast<int>(std::lround(c)));
    const int shownWind = std::isfinite(wind) && wind >= 0.f ? static_cast<int>(std::lround(wind * (g_unit == 1 ? 2.237f : 3.6f))) : -1;
    if (shownWind >= 0) snprintf(extra, sizeof(extra), "%02d:%02d  \xC2\xB7  wind %d %s", hours, minutes / 10 * 10, shownWind, g_unit == 1 ? "mph" : "kph");
    else snprintf(extra, sizeof(extra), "%02d:%02d", hours, minutes / 10 * 10);
    t.icon = skyIcon(w.blending && w.interp > 0.5f ? nextSky : prevSky, night);
    t.iconColour = skyColour(w.blending && w.interp > 0.5f ? nextSky : prevSky, night);
    t.temp = temp;
    t.extra = extra;
    t.valid = true;
    g_wt = std::move(t);
}

int speedoTexture();
void drawWidget() {
    if (!inGame() || g_open || screen()) return;  // hidden in the pause menu, shops and while the menu is open
    updateWidget();
    if (!g_wt.valid) return;
    // In the corner: the same gap to both edges on a 16:9 screen (0.012 of the width = 0.021 of the height).
    constexpr float w = 0.135f, h = 0.098f, mx = 0.012f, my = 0.021f;
    const bool right = g_widgetPos == 0 || g_widgetPos == 2, bottom = g_widgetPos >= 2;
    const float x = right ? 1.f - w - mx : mx;
    const float y = bottom ? (right ? 1.f - h - my : 0.58f) : my;  // bottom left stays above the minimap
    const int tex = speedoTexture();  // the rounded glass panel (2026-12-19: more see-through), the old box without it
    if (tex >= 0) {
        drawImageRegion(tex, x, y, w, h, vhspeedo::kPanel[0], vhspeedo::kPanel[1], vhspeedo::kPanel[2], vhspeedo::kPanel[3], 1.f);
        vhtheme::rect(x + 0.004f, y + 0.020f, 0.0022f, h - 0.040f, g_wt.iconColour);
    } else {
        vhtheme::rect(x, y, w, h, 0x0E111890);
        vhtheme::rect(x, y, 0.003f, h, g_wt.iconColour);
    }
    vhtheme::text(g_wt.icon.c_str(), x + 0.012f, y + 0.008f, 0.040f, g_wt.iconColour, 0);
    vhtheme::text(g_wt.temp.c_str(), x + w - 0.010f, y + 0.006f, 0.030f, 0xF2F5F8FF, 2);
    vhtheme::text(g_wt.sky.c_str(), x + 0.012f, y + 0.050f, 0.015f, 0xF2F5F8FF, 0);
    if (!g_wt.next.empty()) vhtheme::text(g_wt.next.c_str(), x + 0.012f, y + 0.066f, 0.013f, 0xAEB6C2FF, 0);
    vhtheme::text(g_wt.extra.c_str(), x + 0.012f, y + 0.081f, 0.012f, 0x8C95A3FF, 0);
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
    g_cruise.on = true;
    g_cruise.car = v;
    g_cruise.last = now;
    g_cruise.sayUntil = 0;
}
void cruiseChange(float by) {
    const float least = g_unit ? 15.f : 20.f, most = g_unit ? 180.f : 290.f;
    g_cruise.target = std::clamp(g_cruise.target + by, least, most);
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
    if (!VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v)) return;
    VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, (speed + (g_cruise.target - speed) * 0.15f) / unitPerMs(), FALSE);
}

void readCarGauges(const Vehicle& v) {  // fuel, repair and nitrous five times a second, not every frame
    const ULONGLONG now = GetTickCount64();
    if (now < g_speedoCar.nextRead) return;
    g_speedoCar.nextRead = now + 200;
    alignas(16) Vector3 capacity{}, level{};
    vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, reinterpret_cast<Any>(&capacity), reinterpret_cast<Any>(&level));
    g_speedoCar.fuel = capacity.x > 0.f && std::isfinite(level.x) ? std::clamp(level.x / capacity.x, 0.f, 1.f) : -1.f;
    auto norm = [](float h) { return std::isfinite(h) ? std::clamp(h > 1.5f ? h / 1000.f : h, 0.f, 1.f) : 1.f; };
    // This build keeps vehicle health in 0..1 (VISE re-deep); a 0..1000 value is scaled for safety.
    g_speedoCar.repair = std::min(norm(VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v)), norm(VEHICLE::GET_VEHICLE_BODY_HEALTH(v)));
    g_speedoCar.nos = vh::invoke<BOOL>(0xCAC43A3DF62352DDull, v) != FALSE;
    g_speedoCar.nosOn = g_speedoCar.nos && vh::invoke<BOOL>(0x6A3A984C13B3B0E7ull, v) != FALSE;
}

// The cruise control inside the gauge, under the speed: a green pill while it holds a speed, a dim pill for 2.5 s after
// a change (off, brake, crash, set speed), otherwise the key hint. h: the pill's height (screen height).
void drawCruise(float cx, float y, float h, float size, int tex, bool hint) {
    const int* p = vhspeedo::kCruisePill;
    const float w = h * p[2] / p[3] * (9.f / 16.f);
    char b[64];
    if (g_cruise.on) {
        snprintf(b, sizeof(b), "CRUISE  %.0f %s", g_cruise.target, unitName());
        drawImageRegion(tex, cx - w / 2, y, w, h, p[0], p[1], p[2], p[3], 1.f);
        vhtheme::text(b, cx, y + h * 0.5f - size * 0.58f, size, 0x7CF0B4FF, 1);
    } else if (GetTickCount64() < g_cruise.sayUntil) {
        drawImageRegion(tex, cx - w * 0.65f, y, w * 1.3f, h, p[0], p[1], p[2], p[3], 0.45f);
        vhtheme::text(g_cruise.say.c_str(), cx, y + h * 0.5f - size * 0.52f, size * 0.88f, g_cruise.sayOff ? 0xF2C4A0FF : 0xF2F5F8FF, 1);
    } else if (hint && g_cruiseKeys) {
        vhtheme::text("CRUISE OFF  \xC2\xB7  NUM 9", cx, y + h * 0.5f - size * 0.45f, size * 0.78f, 0x8C95A3D0, 1);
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

void drawSpeedo(bool shown) {
    if (g_open || screen()) return;
    const Vehicle v = myVehicle();
    const int tex = speedoTexture();
    constexpr float D = 0.215f, aspect = 9.f / 16.f, Dw = D * aspect, k = D / vhspeedo::kDial, kx = Dw / vhspeedo::kDial;
    const float cx = g_speedoPos == 1 ? 0.5f : 1.f - 0.012f - Dw / 2;
    const float cy = g_speedoPos == 2 ? 0.52f : 1.f - 0.021f - D / 2;
    if (!shown) {  // speedometer off: the cruise control still shows itself where the gauge would be
        if (tex >= 0 && (g_cruise.on || GetTickCount64() < g_cruise.sayUntil)) drawCruise(cx, cy + D / 2 - 0.030f, 0.026f, 0.0145f, tex, false);
        return;
    }
    if (g_speedoLook == 1 || tex < 0) {  // the old look: one line, on foot too
        char b[48];
        snprintf(b, sizeof(b), "%.0f %s", ENTITY::GET_ENTITY_SPEED(v.valid() ? Entity(v) : Entity(me())) * unitPerMs(), unitName());
        vhtheme::rect(0.86f, 0.86f, 0.12f, 0.05f, 0x0E1118A0);
        vhtheme::text(b, 0.92f, 0.866f, 0.030f, 0x7CF0B4FF, 1);
        if (g_cruise.on) {
            snprintf(b, sizeof(b), "CRUISE %.0f", g_cruise.target);
            vhtheme::text(b, 0.92f, 0.835f, 0.016f, 0x7CF0B4FF, 1);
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
        drawImageRegion(tex, cx + s.ox * kx, cy + s.oy * k, vhspeedo::kCell * kx, vhspeedo::kCell * k, s.sx, s.sy,
                        vhspeedo::kCell, vhspeedo::kCell, opacity);
    };
    drawImageRegion(tex, cx - Dw / 2, cy - D / 2, Dw, D, 0, 0, vhspeedo::kDial, vhspeedo::kDial, 1.f);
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
        vhtheme::text(n, cx + std::cos(a) * rr * kx, cy - std::sin(a) * rr * k - 0.0062f, 0.0105f,
                      f * g_speedoCar.scale <= speed ? 0xF2F5F8FF : 0x8C95A3FF, 1);
    }
    char b[48];
    snprintf(b, sizeof(b), "%.0f", speed);
    vhtheme::text(b, cx, cy - 0.034f, 0.046f, 0xF2F5F8FF, 1);
    snprintf(b, sizeof(b), tens ? "%s  \xC2\xB7  x10" : "%s", unitName());
    vhtheme::text(b, cx, cy + 0.014f, 0.0110f, 0xAEB6C2FF, 1);
    if (g_speedoCar.nos) {  // the NOS badge above the speed
        const int* p = g_speedoCar.nosOn ? vhspeedo::kNosActive : vhspeedo::kNosFitted;
        const float bw = p[2] * kx, bh = p[3] * k, by = cy - 0.064f;
        drawImageRegion(tex, cx - bw / 2, by, bw, bh, p[0], p[1], p[2], p[3], 1.f);
        vhtheme::text("NOS", cx, by + bh * 0.5f - 0.0058f, 0.0095f, g_speedoCar.nosOn ? 0xFFFFFFFF : 0xAEB6C2FF, 1);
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
        vhtheme::text(pct("FUEL", g_speedoCar.fuel), cx - Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                      g_speedoCar.fuel < 0.2f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    vhtheme::text(pct("CAR", g_speedoCar.repair), cx + Dw * 0.17f, cy + D * 0.285f, 0.0090f,
                  g_speedoCar.repair < 0.3f ? 0xFF7A7AFF : 0xAEB6C2FF, 1);
    drawCruise(cx, cy + 0.031f, 0.0165f, 0.0095f, tex, true);  // under the speed, inside the dial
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

// Labs OFF: the Lab rows here go back (field of view eases to normal, density getters read the game's value again).
void labsOff() {
    g_fovPick = 0;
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

void tick() {
    tickDensity();
    tickFov();
    tickMapClick();
    tickWeatherListAtStart();
    tickCruise();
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
