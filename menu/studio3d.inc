// The menu's side of the 3D models. Included by vehicle_studio.inc; everything here runs on the script thread, but for takePicture.
//
// VincoStudio.dll (studio/, its exports: studio/src/vinco_studio.h) makes a picture of a model out of the player's own game files, on a
// thread of its own. It is optional: without it canTurn() is false and the caller keeps its catalogue picture.
//   - It is loaded when a 3D picture is asked for, and goes with its model, its thread and our pictures when nobody has asked for 1.5 s or
//     the menu is closed. Asking (canTurn, has) counts as use: the inspector asks all the time for models the module does not know.
//   - Nothing here waits for it: vsRelease is asked every tick until the module's thread has ended. Only stop() waits, when the menu ends.
namespace vs3d {
// Free turning: hold the left button on the picture and drag to turn and lift, the wheel over the picture zooms. The angles are those of vsTurn.
struct Orbit {
    float yaw = 35.f, elevation = 12.f, zoom = 1.45f;  // 1.45 fills the picture
    bool held = false, wasDown = false;
    float lastX = 0.f, lastY = 0.f;
    ULONGLONG movedAt = 0;
};
constexpr unsigned kPaints[8] = {0xB42238, 0x1B1D21, 0xE9ECEF, 0x8A9199, 0x1F4FA8, 0x1E7A4A, 0xE0A21B, 0xD9601A};
constexpr const char* kPaintNames[8] = {"Red", "Black", "White", "Silver", "Blue", "Green", "Yellow", "Orange"};
constexpr int kW = 800, kH = 440;  // the shape of a picture; a fine one has twice as much each way
// What the studios say in place of a 3D picture. The first one goes with state() == -1, the second when drawFree refuses a model that has()
// knows, the last two are given by noModule().
constexpr const char* kUnreadable = "This model could not be read from your game files. The pictures stay.";
constexpr const char* kRefused = "The 3D model cannot be made right now: its picture is shown.";
constexpr const char* kTooSlow = "3D was too slow on this PC: pictures until the next start.";
constexpr const char* kNeedsModule = "3D needs VincoStudio.dll in the VINCO folder and your game files of 1.0.2.1 (see the log).";
constexpr int kVersion = 2;       // of the module's exports: menu and module come in one package, another number does not fit
constexpr ULONGLONG kRest = 200;  // ms without a move, then the fine picture
constexpr float kSlowMs = 400.f;  // a picture that takes longer is a slow one, and
constexpr int kMostSlow = 5;      // so many of them one after the other switch 3D off until the next start
constexpr ULONGLONG kMostWait = 1000;  // ms that the end of the menu waits for the module's thread

// ---------------------------------------------------------------------------------------------------- the module
using Sink = int (*)(int, const uint32_t*, int, int);
HMODULE g_dll = nullptr;
int (*g_versionFn)() = nullptr;
int (*g_availableFn)() = nullptr;
int (*g_hasFn)(const wchar_t*) = nullptr;
int (*g_turnFn)(Sink, int, const wchar_t*, float, float, float, int, unsigned) = nullptr;
int (*g_stateFn)() = nullptr;
void (*g_costFn)(float*, float*) = nullptr;
const char* (*g_whyFn)() = nullptr;
int (*g_releaseFn)() = nullptr;
bool g_off = false;            // no 3D until the next start: the module is missing, does not fit, found no game files or is too slow here
std::string g_offWhy;
bool g_tooSlow = false;        // it is off because of the slow pictures: module and game files are there
bool g_closing = false, g_askedAgain = false;  // it was told to go; somebody asked for it since
ULONGLONG g_lastDraw = 0;      // when it was used last

// ---------------------------------------------------------------------------------------------------- the pictures
// Every model that is shown gets the next number, and the numbers take turns with two textures. The module gets the number in place of a
// texture and gives it back with the picture, so a late picture of an earlier model never comes up under the name of the new one.
struct Shown {
    int texture = -1;            // made once, filled again and again
    std::atomic<int> number{0};  // the model whose picture is in it, 0: none
};
Shown g_shown[2];
std::atomic<int> g_number{0};         // the model that is wanted now
std::atomic<unsigned> g_finished{0};  // pictures that arrived
struct View {
    int yaw = 0, elevation = 0, zoom = 0;  // quarter degrees, hundredths
    bool fine = false;
    unsigned paint = 0;
    bool operator==(const View& o) const { return yaw == o.yaw && elevation == o.elevation && zoom == o.zoom && fine == o.fine && paint == o.paint; }
};
std::wstring g_id;             // the model of g_number
ULONGLONG g_since = 0;         // wanted since
View g_view;                   // what the module was asked for last,
bool g_asked = false;          // if it was asked at all
unsigned g_seen = 0, g_judged = 0;
int g_slow = 0;

// The sink. On the module's thread, and nothing more than this: the picture goes to the hook, which copies it.
int takePicture(int number, const uint32_t* bgra, int width, int height) {
    if (number != g_number) return 1;  // another model is wanted by now: its picture comes next
    Shown& s = g_shown[number & 1];
    if (!updateBitmapTexture(s.texture, bgra, width, height)) return 0;
    s.number = number;
    ++g_finished;
    return 1;
}

void say(const std::string& s) { logLine(("VINCO: 3D preview: " + s).c_str()); }
void unload() {  // only when nothing of the module runs any more
    FreeLibrary(g_dll);
    g_dll = nullptr;
    g_closing = g_asked = false;
    g_id.clear();
    for (Shown& s : g_shown)
        if (s.number.exchange(0)) unloadTexture(s.texture);
}
bool off(const std::string& why) {
    g_off = true, g_offWhy = why;
    if (g_dll) unload();
    say(why);
    return false;
}
template <typename F> bool find(F& f, const char* name) {
    f = reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(g_dll, name)));
    return f != nullptr;
}
bool load() {
    if (g_off || g_dll) return !g_off;
    const std::filesystem::path path = menuFile(L"VincoStudio.dll");
    std::error_code ec;
    if (!path.is_absolute() || !std::filesystem::exists(path, ec)) return off("VincoStudio.dll is not in the VINCO folder");  // never by its name alone: Windows would look elsewhere
    DWORD mode = 0;
    const bool quiet = SetThreadErrorMode(SEM_FAILCRITICALERRORS, &mode);  // a damaged file is a line in the log, no window over the game
    g_dll = LoadLibraryW(path.c_str());
    const DWORD error = GetLastError();
    if (quiet) SetThreadErrorMode(mode, nullptr);
    if (!g_dll) return off("VincoStudio.dll cannot be loaded (Windows error " + std::to_string(error) + ")");
    if (!find(g_versionFn, "vsVersion") || g_versionFn() != kVersion || !find(g_availableFn, "vsAvailable") || !find(g_hasFn, "vsHas") || !find(g_turnFn, "vsTurn") ||
        !find(g_stateFn, "vsState") || !find(g_costFn, "vsCost") || !find(g_whyFn, "vsWhy") || !find(g_releaseFn, "vsRelease"))
        return off("VincoStudio.dll does not fit this menu");
    if (!g_availableFn()) return off(std::string("no matching game files (") + g_whyFn() + ")");
    for (Shown& s : g_shown)
        if (s.texture < 0 && (s.texture = createBitmapTexture()) < 0) return off("no texture for its pictures");
    say("module loaded");
    return true;
}
// Asks the module to go, every tick until it says that it has ended. Asked for again in the meantime it stays, and the next drawFree starts afresh.
void release(const char* why) {
    if (!g_closing) g_closing = true, g_askedAgain = false;
    if (!g_releaseFn()) return;
    g_closing = g_asked = false;
    if (g_askedAgain && !g_off) return;
    unload();
    say(std::string("module released (") + why + ")");
}

// ---------------------------------------------------------------------------------------------------- for the studios
// The module is there, fits and has found the game's files. Loads it if need be.
bool canTurn() {
    if (!load()) return false;
    g_lastDraw = GetTickCount64();
    g_askedAgain = true;
    return true;
}
bool has(const std::wstring& id) { return canTurn() && g_hasFn(id.c_str()) != 0; }
int state() { return g_dll ? g_stateFn() : 0; }  // 0 nothing asked, 1 being made, 2 the picture is there, -1 it could not be made
// Why there is no 3D, or no picture of this model. English, for the log. Empty: nothing to say.
std::string why() { return g_dll && !g_off ? g_whyFn() : g_offWhy; }
// drawFree has just said no to this model: why, for the log.
std::string whyNot(const std::wstring& id) { return !canTurn() ? why() : !has(id) ? "not in the index of the module" : "the module knows it but did not take the request"; }
// canTurn() is false: what the player is told.
bool tooSlow() { return g_tooSlow; }
const char* noModule() { return tooSlow() ? kTooSlow : kNeedsModule; }
// The picture on the screen is not yet the one of the model you chose, and that for longer than a glance.
bool reading() { return !g_id.empty() && g_shown[g_number & 1].number != g_number && GetTickCount64() - g_since > 250 && state() != -1; }
[[maybe_unused]] unsigned pictures() { return g_finished; }  // finished since the start
[[maybe_unused]] std::string costText() {
    if (!g_dll) return {};
    float ms = 0.f;
    g_costFn(nullptr, &ms);
    char b[64];
    snprintf(b, sizeof(b), "%.0f ms a view", ms);
    return b;
}
// Draws the model as o says into r (the shape of kW x kH) and asks for a new picture when something changed: a quick one while it moves, a fine
// one when it rests. Nothing is drawn, though the answer is true, until the first picture of this model is there, and when state() is -1.
// False: there is no 3D of this model.
bool drawFree(const std::wstring& id, const Orbit& o, unsigned paint, const vhhub::Rect& r) {
    if (!has(id)) return false;
    const ULONGLONG now = GetTickCount64();
    if (id != g_id) g_id = id, g_since = now, g_asked = false, ++g_number;
    const int number = g_number;
    if (!g_closing) {
        const auto whole = [](float v) { return static_cast<int>(std::lround(v)); };
        const View view{whole(o.yaw * 4.f), whole(o.elevation * 4.f), whole(o.zoom * 100.f), !o.held && now - std::max(o.movedAt, g_since) > kRest, paint};
        if (!g_asked || !(view == g_view)) {
            if (!g_turnFn(takePicture, number, id.c_str(), o.yaw, o.elevation, o.zoom, view.fine ? 1 : 0, paint)) return false;
            g_view = view, g_asked = true;
        }
    }
    Shown &mine = g_shown[number & 1], &other = g_shown[(number + 1) & 1];
    if (mine.number != number || state() == -1) return true;
    if (other.number.exchange(0)) unloadTexture(other.texture);
    vinco::draw::image(mine.texture, {vhhub::fx(r.x), vhhub::fy(r.y), vhhub::fx(r.w), vhhub::fy(r.h)});
    return true;
}
// The mouse on the picture r (reference pixels). True when the wheel was used for the zoom.
bool orbitInput(Orbit& o, const vhhub::Rect& r, int wheel) {
    float mx = 0.f, my = 0.f;
    const bool down = keyDownRaw(VK_LBUTTON);
    if (!overlayMousePosition(&mx, &my)) { o.held = false; o.wasDown = down; return false; }
    mx *= vhui::kRefW, my *= vhui::kRefH;
    const bool inside = mx >= r.x && mx <= r.x + r.w && my >= r.y && my <= r.y + r.h;
    if (down && !o.wasDown && inside) o.held = true, o.lastX = mx, o.lastY = my;
    if (!down) o.held = false;
    o.wasDown = down;
    const ULONGLONG now = GetTickCount64();
    if (o.held && (mx != o.lastX || my != o.lastY)) {
        o.yaw = std::fmod(o.yaw + (mx - o.lastX) * 0.40f, 360.f);
        if (o.yaw < 0.f) o.yaw += 360.f;
        o.elevation = std::clamp(o.elevation + (my - o.lastY) * 0.30f, -80.f, 80.f);
        o.lastX = mx, o.lastY = my;
        o.movedAt = now;
    }
    if (wheel && inside) {
        o.zoom = std::clamp(o.zoom * (wheel > 0 ? 1.12f : 1.f / 1.12f), 0.6f, 3.f);
        o.movedAt = now;
        return true;
    }
    return false;
}
// Z / X zoom and, where they do nothing else (arrows), the arrow keys turn. Read raw: not to be called while somebody types.
void orbitKeys(Orbit& o, bool arrows = true) {
    const ULONGLONG now = GetTickCount64();
    if (arrows && keyDownRaw(VK_LEFT)) o.yaw = std::fmod(o.yaw + 356.f, 360.f), o.movedAt = now;
    if (arrows && keyDownRaw(VK_RIGHT)) o.yaw = std::fmod(o.yaw + 4.f, 360.f), o.movedAt = now;
    if (keyDownRaw('Z')) o.zoom = std::min(o.zoom * 1.03f, 3.f), o.movedAt = now;
    if (keyDownRaw('X')) o.zoom = std::max(o.zoom / 1.03f, 0.6f), o.movedAt = now;
}

// ---------------------------------------------------------------------------------------------------- every tick
// Five slow pictures one after the other are too much for this PC. A picture is judged in the tick after it was seen, because the module
// writes down what it cost just after it has given it to us.
void judge() {
    if (g_seen != g_judged) {
        float ms = 0.f;
        g_costFn(nullptr, &ms);
        g_judged = g_seen;
        g_slow = ms > kSlowMs ? g_slow + 1 : 0;
    }
    g_seen = g_finished;
    if (g_slow < kMostSlow || g_off) return;
    g_off = g_tooSlow = true, g_offWhy = "too slow on this PC: pictures only for this session";
    say(g_offWhy);
    notify("3D preview: too slow on this PC - back to pictures");
}
void tick() {  // also with the menu closed
    if (!g_dll) return;
    judge();
    if (g_off) return release("too slow");
    if (!::g_open) return release("menu closed");
    if (GetTickCount64() - g_lastDraw > 1500) return release("no 3D picture on screen");
    if (g_closing) release("not needed");  // asked for again, but its thread has not ended yet
}
// The menu ends and its code goes. The module's thread may be on its way into takePicture, so this one time we wait for it: by the clock,
// because Sleep(5) takes up to 16 ms.
void stop() {
    if (!g_dll) return;
    g_off = true;
    ++g_number;  // what comes from now on goes nowhere
    for (const ULONGLONG from = GetTickCount64(); GetTickCount64() - from < kMostWait; Sleep(5))
        if (g_releaseFn()) return unload();
    if (g_releaseFn()) return unload();  // it may have ended in the last Sleep
    HMODULE self = nullptr;  // that is far more than it ever needs. Our code stays in memory then, a call into nothing would end the game
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&takePicture), &self);
    say("the module does not end: it stays in memory");
}
}  // namespace vs3d
