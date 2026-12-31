// Whole ticks: hook/ticks.cpp, hook/scripts.cpp and hook/clock.cpp together. The game is made up of four natives; its calls come in through
// the detours, as in the game. What a tick calls in the other parts of the hook only notes that it was called.
// The time is made up, too: a slow machine changes nothing, and two minutes of play are over at once.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../hook/clock.h"
#include "../hook/crash.h"
#include "../hook/guard_start.h"
#include "../hook/held.h"
#include "../hook/keys.h"
#include "../hook/natives.h"
#include "../hook/scripts.h"
#include "../hook/ticks.h"
#include "support/check.h"
#include "support/imports.h"

using namespace vinco;

// ---- what happened ----------------------------------------------------------------------------------------------------------------------
static std::mutex g_lock;
static std::vector<std::string> g_steps, g_lines, g_notices;
static void step(const char* name);
static std::string joined(const std::vector<std::string>& all, const char* between = " ") {
    std::string text;
    for (const std::string& s : all) text += (text.empty() ? "" : between) + s;
    return text;
}
static int linesWith(const std::string& part) {
    return static_cast<int>(std::count_if(g_lines.begin(), g_lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}
static void forget() { g_steps.clear(), g_lines.clear(), g_notices.clear(); }

// ---- the time: what this program, hook files included, gets from GetTickCount64. Only the cases let it go on ---------------------------------------
static std::atomic<uint64_t> g_now{5000000};
static ULONGLONG WINAPI madeUpTime() { return g_now; }

// ---- the game: four natives, called by its scripts ------------------------------------------------------------------------------------------
static std::atomic<int32_t> g_frame{100}, g_timer{5000};
static thread_local int g_gameThread = 7;
static int g_pedAsked = 0, g_ped = 77;
static std::atomic<int> g_unmarked{0};  // questions of the hook itself that the watcher would take for the game's
static void playerPed(NativeCall* call) { ++g_pedAsked, call->results[0] = static_cast<uint64_t>(g_ped); }
static void frameCount(NativeCall* call) { g_unmarked += !ours, call->results[0] = static_cast<uint64_t>(static_cast<int64_t>(g_frame)); }
static void threadId(NativeCall* call) { g_unmarked += !ours, call->results[0] = static_cast<uint64_t>(g_gameThread); }
static void gameTimer(NativeCall* call) { call->results[0] = static_cast<uint32_t>(g_timer.load()); }

static bool g_natives = false, g_refuse = false, g_on = false, g_known = false;
// ---- the two natives of held pictures: what was drawn, "<order>:<picture>" ----------------------------------------------------------------------
static std::string g_pictures;
static int g_order = 4, g_drawFaults = 0, g_heldUnmarked = 0;
static std::vector<uint64_t> g_heldCells;
static void setDrawOrder(NativeCall* call) { g_heldUnmarked += !ours, g_order = static_cast<int>(call->cells[0]); }
static volatile int* volatile g_heldNowhere = nullptr;
static void drawByKey(NativeCall* call) {
    if (g_drawFaults) *g_heldNowhere = 1;
    g_heldUnmarked += !ours, g_heldCells.assign(call->cells, call->cells + call->count);
    g_pictures += std::to_string(g_order) + ":" + std::to_string(call->cells[1]) + " ";
}
static int g_elsewhere = 0;
static void elsewhere(NativeCall* call) { ++g_elsewhere, call->results[0] = 5; }  // a native that only draws what is held
static std::string g_shone;  // lights that were drawn: "red@z "
static std::vector<uint64_t> g_lightCells;
static int g_lightFaults = 0;
static void drawLight(NativeCall* call) {
    if (g_lightFaults) *g_heldNowhere = 1;
    g_heldUnmarked += !ours, g_lightCells.assign(call->cells, call->cells + call->count);
    float z;
    const auto raw = static_cast<uint32_t>(call->cells[1]);
    std::memcpy(&z, &raw, 4);
    g_shone += std::to_string(call->cells[2]) + "@" + std::to_string(static_cast<int>(z)) + " ";
}
static std::function<void()> g_inTick;  // what a plugin does in its turn
struct Pretended : Detours {
    std::vector<Place> places;
    std::vector<void*> wished;
    bool prepare(const Place& place) override {
        if (g_refuse) return false;
        *place.original = place.target;
        places.push_back(place);
        return true;
    }
    void wish(void* target, bool on) override {
        if (on) wished.push_back(target);
    }
    int commit() override { return g_on = true, 0; }
    void forget(void*) override {}
    bool isOn(void*) override { return g_on; }
    std::string list() override { return {}; }
};
static Pretended g_detours;
static std::vector<uint64_t> g_bound;

static uint64_t ask(size_t place, int32_t count = 0) {  // as a script of the game does it
    uint64_t cells[4] = {}, results[4] = {};
    NativeCall call = {cells, results, count, 4};
    reinterpret_cast<NativeHandler>(g_detours.places[place].replacement)(&call);
    return results[0];
}
static void frame(int frames = 1) {
    for (; frames; --frames) ++g_frame, ask(0);
}

// ---- the parts of a tick ---------------------------------------------------------------------------------------------------------------------
static std::string g_faults;  // the names of the steps that fault now
static uint32_t g_depth = 0;
static HMODULE g_waiting = nullptr;  // the plugin whose scripts have no turn now
static DWORD g_threadSeen = 0;
static bool g_oursSeen = false;
static volatile int* volatile g_nowhere = nullptr;
static void step(const char* name) {
    g_steps.push_back(name);
    g_threadSeen = tickThread(), g_oursSeen = ours;
    if (g_faults.find(std::string(" ") + name + " ") != std::string::npos) *g_nowhere = 1;
}
namespace vinco {
void say(const char* format, ...) {
    char line[2048];
    va_list values;
    va_start(values, format);
    std::vsnprintf(line, sizeof line, format, values);
    va_end(values);
    const std::lock_guard<std::mutex> hold(g_lock);
    g_lines.push_back(line);
}
uint8_t* gameBase() { return nullptr; }
uint64_t gameSize() { return 0; }
bool knownBuild() { return g_known; }
bool readMemory(const void*, void*, size_t) { return false; }
const std::wstring& homeFolder() { static const std::wstring none; return none; }
NativeHandler handlerOf(uint64_t id) {
    if (!g_natives) return nullptr;
    if (id == 0xEB31C3C7A18DFDD6ull || id == 0xD1F0E9882BD42914ull || id == 0x1CF8044161B109EAull || id == 0xFC24FC11F934CD75ull || id == 0x25AB2756110D7FD8ull) return elsewhere;
    return id == kPlayerPedId ? playerPed : id == kGetFrameCount ? frameCount : id == kGetIdOfThisThread ? threadId : id == kGetGameTimer ? gameTimer
           : id == 0x9F47B86CD5A28148ull ? drawByKey : id == 0xE374C7EB303387C6ull ? setDrawOrder : id == 0xF206D80B2D261FB3ull ? drawLight : nullptr;
}
void bindOriginal(uint64_t id, NativeHandler original) {
    if (original) g_bound.push_back(id);
}
uint32_t lockDepth() { return g_depth; }
void giveLockBack(uint32_t before, const char*) { step(("lock " + std::to_string(before)).c_str()); }
Detours& detours() { return g_detours; }
void keepCrashFilter() { step("filter"); }
bool reloadIfAsked(uint32_t) { return step("reload"), false; }
bool mayRun(const void* code) {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(code), &module);
    return module != g_waiting;
}
void tasks::tick() { step("tasks"); }
void parts::decide() { step("parts"); }
void watchTick() { step("watch"); }
void overlay::beginTick() { step("begin"); }
void overlay::drawNotices() { step("notices"); }
void overlay::endTick() { step("frame"); }
void overlay::notify(const char* text) { g_notices.push_back(text); }
void input::endTick() { step("input"); }
void pollKeys() {
    step("keys");
    if (g_inTick) g_inTick();
}
void lookForLateHook() { step("late"); }
const char* inLanguage(const char* english, const char*, const char*) { return english; }
}  // namespace vinco

// ---- the start ---------------------------------------------------------------------------------------------------------------------------------
static void startCases() {
    check("without the natives of the tick the hook stays off, and says why", !prepareTicks() && linesWith("PLAYER_PED_ID") == 1 && g_detours.places.empty(), joined(g_lines));
    g_natives = g_refuse = true;
    forget();
    check("... also when the detour is refused", !prepareTicks() && g_lines.size() == 1 && g_bound.empty(), joined(g_lines));
    check("a refused script clock changes nothing: no freezing", !vinco::clock::prepare() && vinco::clock::freeze(1) == 0);
    g_refuse = false, g_known = true;
    forget();
    const bool both = prepareTicks() && vinco::clock::prepare();
    const auto starts = [](const Place& p, std::initializer_list<uint8_t> bytes) {
        return p.expectedCount == static_cast<int>(bytes.size()) && p.expected && std::equal(bytes.begin(), bytes.end(), p.expected);
    };
    if (!check("both detours are prepared and wished for", both && g_detours.places.size() == 2 && g_detours.wished.size() == 2)) return;
    check("... on the handlers of the two natives, and our own calls go to the originals",
          g_detours.places[0].target == reinterpret_cast<void*>(playerPed) && g_detours.places[1].target == reinterpret_cast<void*>(gameTimer) &&
              g_bound == std::vector<uint64_t>{kPlayerPedId, kGetGameTimer});
    check("... with the bytes they start with in the known build",
          starts(g_detours.places[0], {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30}) && starts(g_detours.places[1], {0x56, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x79, 0x10, 0x00}));
    check("before the commit nothing is on", !ticksOn() && !vinco::clock::possible() && vinco::clock::freeze(1) == 0);
    g_detours.commit();
    check("after it both are", ticksOn());
    forget();
    frame(200), ask(1);
    check("until the start is over no call carries a tick, and the game has its answers", g_steps.empty() && ask(0) == 77, joined(g_steps));
    openTicks();
}

static void tickCases() {
    forget();
    frame(60);
    check("no tick before a script thread was chosen", g_steps.empty(), joined(g_steps));
    frame();
    check("the first tick: every step in its order, with what is done only once",
          joined(g_steps) == "filter parts late begin keys tasks lock 0 reload watch notices input frame", joined(g_steps));
    check("... the log has a line about it", linesWith("the first one") == 1, joined(g_lines, "\n"));
    check("during the tick its thread is known and marked as ours", g_threadSeen == GetCurrentThreadId() && g_oursSeen);
    check("... and not after it", tickThread() == 0 && !ours);
    check("what the gate asks the game is marked as ours, too", g_unmarked == 0, std::to_string(g_unmarked));
    forget();
    check("the native's answer is the game's", ask(0) == 77);
    check("a second call in the same frame: no tick", g_steps.empty());
    frame();
    check("the next tick", joined(g_steps) == "begin keys tasks lock 0 reload watch notices input frame", joined(g_steps));
    forget();
    ++g_frame;
    g_pedAsked = 0;
    ask(0, -1);
    check("a call that only asks for the native's id: no tick, the game answers", g_steps.empty() && g_pedAsked == 1);
    ask(1);
    check("the second way: a new frame ticks when only the clock is asked", !g_steps.empty());
    forget();
    ask(0);
    check("... and then not once more", g_steps.empty());
    ++g_frame, g_gameThread = 3;
    ask(0), ask(1);
    check("another script thread: no tick", g_steps.empty());
    g_gameThread = 7;
    g_depth = 5;
    frame();
    check("the lock is given back down to what the thread held before the scripts", joined(g_steps).find("lock 5") != std::string::npos);
    g_depth = 0;
}

// ---- pictures the game draws for a plugin -------------------------------------------------------------------------------------------------------
static void heldCases() {
    const VincoHeld two[] = {{0x75C5206AEF67001Bull, 11, 0.5f, 0.25f, 0.06f, 0.1f, 0, 0xFF28DCC8u, 10}, {1, 22, 0.1f, 0.1f, 0.1f, 0.1f, 0, 0xFFFFFFFFu, 1}};
    VincoHeldCount count = {};
    int answer = -1;
    const auto give = [&](const VincoHeld* list, int n, int ms) {  // in the turn of a plugin
        g_inTick = [&, list, n, ms] { answer = onhold::hold(list, n, ms, &count); };
        frame(), g_inTick = nullptr, g_pictures.clear();
        return answer;
    };
    check("held: not from outside of a script", onhold::hold(two, 2, 500, nullptr) == 0 && !onhold::any);
    VincoHeld wrong = two[0];
    wrong.order = 12;
    const bool order = give(&wrong, 1, 500) == 0;
    wrong.order = 4, wrong.x = NAN;
    check("held: no such layer, no such place, too many, no time: refused", order && !give(&wrong, 1, 500) && !give(two, VINCO_MOST_HELD + 1, 500) && !give(two, 2, 0) && !onhold::any);

    check("held: a list is taken", give(two, 2, 500) == 1 && onhold::any && count.frames == 0);
    ++g_frame, g_gameThread = 3;
    ask(0);
    check("held: another script of the game calls first: drawn, each picture on its layer, and the layer set back", g_pictures == "10:11 1:22 " && g_order == 4, g_pictures);
    ask(0), ask(1), g_gameThread = 7, ask(0);
    check("held: once in a frame, whoever calls", g_pictures == "10:11 1:22 ", g_pictures);
    const auto number = [](uint64_t cell) { float f; const uint32_t raw = static_cast<uint32_t>(cell); return std::memcpy(&f, &raw, 4), f; };
    check("held: the cells of the native", g_heldCells.size() == 15 && g_heldCells[0] == 1 && number(g_heldCells[2]) == 0.1f && g_heldCells[7] == 255 && number(g_heldCells[11]) == 0 && number(g_heldCells[14]) == 1);
    g_pictures.clear(), ++g_frame, g_gameThread = 0;
    ask(0);
    check("held: a call that no script makes draws nothing", g_pictures.empty());
    g_gameThread = 3, ask(1);
    check("held: the script clock is a way in, too", g_pictures == "10:11 1:22 ", g_pictures);
    g_pictures.clear();
    for (int i = 0; i < 50; ++i) ++g_frame, g_now += 4, ask(i % 2);  // the chosen thread is away, not so long that another one is chosen
    check("held: fifty frames, fifty times", g_pictures.size() == 50 * std::strlen("10:11 1:22 "));
    prepareHeldWays();
    check("held: more ways in, with their own detours", g_detours.places.size() > 2 && g_detours.wished.size() == g_detours.places.size());
    g_steps.clear(), g_gameThread = 7;
    bool each = true;
    for (size_t i = 2; i < g_detours.places.size(); ++i) {
        g_pictures.clear(), ++g_frame;
        const uint64_t first = ask(i);
        each = each && ask(i) == 5 && first == 5 && g_pictures == "10:11 1:22 ";
    }
    check("held: each of them draws once in its frame, and the game has its answer", each && g_elsewhere == 2 * static_cast<int>(g_detours.places.size() - 2), g_pictures);
    check("held: ... and carries no tick", g_steps.empty(), joined(g_steps));
    g_pictures.clear(), ++g_frame, ours = true, ask(2), ours = false;
    check("held: a call of our own draws nothing", g_pictures.empty());
    ask(0);
    g_gameThread = 7;
    give(two, 1, 5000);
    check("held: the count goes on when the list is given again, and no frame was missed", count.frames >= 52 && count.missed == 0, std::to_string(count.frames) + ", " + std::to_string(count.missed));
    g_frame += 4, ask(1);
    give(two, 1, 5000);
    check("held: frames without a call are counted", count.missed == 3, std::to_string(count.missed));
    g_now += VINCO_LONGEST_HOLD, g_pictures.clear(), frame();
    const bool still = g_pictures == "10:11 ";
    g_now += 1, g_pictures.clear(), frame();
    check("held: it ends by itself, after a second at most", still && g_pictures.empty() && !onhold::any, g_pictures);
    give(two, 2, 500);
    check("held: a new list counts from the beginning", count.frames == 0);
    check("held: an empty list ends it at once", give(nullptr, 0, 0) == 1 && !onhold::any && (frame(), g_pictures.empty()));

    std::atomic<bool> go{false};
    std::atomic<int> times{0};
    give(two, 1, 1000);
    ++g_frame;
    std::vector<std::thread> many;
    for (int i = 0; i < 8; ++i) many.emplace_back([&] {
        g_gameThread = 20;
        while (!go) std::this_thread::yield();
        for (int n = 0; n < 2000; ++n) if (onhold::wants(g_frame)) onhold::draw(g_frame), ++times;
    });
    go = true;
    for (auto& t : many) t.join();
    check("held: eight threads at once draw it once", g_pictures == "10:11 " && times >= 1, g_pictures);
    check("held: our calls are marked as ours", g_heldUnmarked == 0);

    forget(), g_drawFaults = 1, g_order = 10, ++g_frame, g_gameThread = 3;
    ask(0);
    check("held: a fault ends it for this run, the layer is set back, the game has its answer", !onhold::any && g_order == 4 && linesWith("held pictures: 0xC0000005") == 1 && ask(0) == 77, joined(g_lines, "\n"));
    g_drawFaults = 0, g_gameThread = 7;
    check("... nothing is taken any more, and ending is still allowed", give(two, 1, 500) == 0 && give(nullptr, 0, 0) == 1);
}
// After heldCases: held pictures are broken by now, and lights go on all the same.
static void lightCases() {
    const VincoLight two[] = {{1, 2, 3, 255, 200, 100, 7, 3}, {4, 5, 6, 10, 0, 255, 60, 100000}};
    VincoHeldCount count = {};
    int answer = -1;
    const auto give = [&](const VincoLight* list, int n, int ms) {
        g_inTick = [&, list, n, ms] { answer = onhold::light(list, n, ms, &count); };
        frame(), g_inTick = nullptr, g_shone.clear();
        return answer;
    };
    check("lights: not from outside of a script", onhold::light(two, 2, 500, nullptr) == 0 && !onhold::any);
    std::string taken;
    const auto wrong = [&](const char* what, auto change) {
        VincoLight l = two[0];
        change(l);
        if (give(&l, 1, 500)) taken += std::string(what) + " ";
    };
    wrong("x", [](VincoLight& l) { l.x = NAN; }), wrong("z", [](VincoLight& l) { l.z = INFINITY; }), wrong("red", [](VincoLight& l) { l.r = 256; }), wrong("blue", [](VincoLight& l) { l.b = -1; });
    wrong("range", [](VincoLight& l) { l.range = 60.1f; }), wrong("no range", [](VincoLight& l) { l.range = NAN; }), wrong("intensity", [](VincoLight& l) { l.intensity = 100001; }), wrong("dark", [](VincoLight& l) { l.intensity = -1; });
    VincoLight many[VINCO_MOST_LIGHTS + 1];
    for (VincoLight& l : many) l = two[0];
    if (give(many, VINCO_MOST_LIGHTS + 1, 500)) taken += "17 ";
    if (give(two, 2, 0)) taken += "no time ";
    if (give(nullptr, 1, 500)) taken += "no list ";
    check("lights: what makes no sense is refused", taken.empty() && !onhold::any, taken);
    check("lights: sixteen are taken", give(many, VINCO_MOST_LIGHTS, 500) == 1 && onhold::any);
    check("lights: a new list takes their place", give(two, 2, 500) == 1 && count.missed == 0);
    ++g_frame, g_gameThread = 3;
    ask(0), ask(1);
    check("lights: another script of the game calls: each light once in this frame", g_shone == "255@3 10@6 ", g_shone);
    const auto number = [](uint64_t cell) { float f; const uint32_t raw = static_cast<uint32_t>(cell); return std::memcpy(&f, &raw, 4), f; };
    check("lights: the cells of the native", g_lightCells.size() == 7 && number(g_lightCells[0]) == 4 && number(g_lightCells[0] >> 32) == 5 && number(g_lightCells[1]) == 6 && g_lightCells[2] == 10 &&
                                                  g_lightCells[3] == 0 && g_lightCells[4] == 255 && number(g_lightCells[5]) == 60 && number(g_lightCells[6]) == 100000);
    g_shone.clear();
    for (int i = 0; i < 50; ++i) ++g_frame, g_now += 4, ask(i % 2);
    check("lights: fifty frames, fifty times", g_shone.size() == 50 * std::strlen("255@3 10@6 "));
    g_gameThread = 7, g_frame += 4, ask(1);
    give(two, 1, 5000);
    check("lights: frames without a call are counted", count.missed == 3 && count.frames >= 52, std::to_string(count.frames) + ", " + std::to_string(count.missed));
    g_now += VINCO_LONGEST_HOLD, frame();
    const bool still = g_shone == "255@3 ";
    g_now += 1, g_shone.clear(), frame();
    check("lights: they end by themselves, after a second at most", still && g_shone.empty() && !onhold::any, g_shone);
    give(two, 2, 500);
    check("lights: an empty list ends them at once", give(nullptr, 0, 0) == 1 && !onhold::any && (frame(), g_shone.empty()));
    check("lights: our calls are marked as ours", g_heldUnmarked == 0);
    give(two, 2, 500);
    forget(), g_lightFaults = 1, ++g_frame, g_gameThread = 3;
    ask(0);
    check("lights: a fault ends them for this run, and the game has its answer", !onhold::any && linesWith("held lights: 0xC0000005") == 1 && ask(0) == 77, joined(g_lines, "\n"));
    g_lightFaults = 0, g_gameThread = 7;
    check("... nothing is taken any more, and ending is still allowed", give(two, 1, 500) == 0 && give(nullptr, 0, 0) == 1);
}

// ---- the rhythm: the first two minutes of a run, right after the first tick ----------------------------------------------------------------------------
static void rhythmCases() {
    forget();
    for (int i = 0; i < 8125; ++i) {  // 130 s with a frame every 16 ms; in each fifth one no script calls, and once the counter is set anew
        g_now += 16, g_frame += i == 4000 ? 500000 : 1;
        if (i % 5 == 4) continue;
        ask(0), ask(1), ask(1);
    }
    std::string windows;
    for (int i = 1; i <= 7; ++i) windows += std::to_string(linesWith("(" + std::to_string(i) + " of 6)"));
    check("the rate: a line for each of the first six windows of 10 s, and then no more", windows == "1111110" && linesWith("a second, ") == 6, windows);
    // The first window also has the ticks of the case before this one.
    check("... ticks a second, game frames for each, and how often the gate is asked on both ways",
          linesWith("tick: 50.0 a second, 1.25 game frames each, script thread 7; asked 50 times a second by PLAYER_PED_ID and 100 by GET_GAME_TIMER") >= 5, joined(g_lines, "\n"));
    check("once a minute a line about the hook's own time", linesWith("of the last minute") == 2 && linesWith("3000 ticks, 1.25 game frames each") == 1, joined(g_lines, "\n"));
    check("... and nothing else in the log", g_lines.size() == 8, joined(g_lines, "\n"));
    const auto looks = std::count(g_steps.begin(), g_steps.end(), "filter");
    check("every 5 s a look whether the crash filter is still ours", looks >= 25 && looks <= 26, std::to_string(looks));
}

// ---- scripts --------------------------------------------------------------------------------------------------------------------------------------
static std::string g_ran;
static bool g_ends = false;
static void firstScript() {
    while (true) g_ran += 'a', wait(0);
}
static void secondScript() {
    while (true) g_ran += 'b', wait(0);
}
static ULONGLONG g_wokeAfter = 0;
static void sleeper() {
    while (true) {
        g_ran += 's';
        const ULONGLONG from = GetTickCount64();
        wait(50);
        g_wokeAfter = GetTickCount64() - from;
    }
}
static void child() {
    while (true) g_ran += 'c', wait(0);
}
static void parent() {
    g_ran += 'p';
    g_ran += addScript(child) ? '+' : '-';
    wait(0);
    while (true) g_ran += 'q', wait(0);
}
static void returns() { g_ran += 'r'; }
static void faults() {
    wait(0);
    *g_nowhere = 1;
}
static void throws() {
    std::string held = "a text that its stack holds";
    wait(0);
    if (g_ran != held) throw 7;
}
#pragma warning(suppress : 4717)  // on purpose: it runs out of stack
__declspec(noinline) static int deeper(int n) {
    volatile char room[4096];
    room[0] = static_cast<char>(n);
    return deeper(n + 1) + room[0];
}
static void overflows() { deeper(0); }
static bool g_inside = false;
static void asksWhere() {
    while (true) {
        bool other = true;
        std::thread([&] { other = inScript(), wait(100000); }).join();  // that wait is not this script's
        g_inside = inScript() && !other;
        wait(0);
    }
}

static void notesItself() {
    while (true) step("script"), wait(0);
}
static void changesPed() {
    while (true) g_ped = 78, wait(0);
}
static int g_reached = 0;
static const void* g_stack = nullptr;  // an address on the stack of the script that ran last
__declspec(noinline) static int down(int n) {
    volatile char room[4096];
    room[0] = static_cast<char>(n), g_reached = n;
    return n < 750 ? down(n + 1) + room[0] : room[0];
}
static void needsRoom() {
    const char here = 0;
    g_stack = &here, down(1);
    while (true) wait(0);
}
static void leavesStack() {
    const char here = 0;
    g_stack = &here;
}
static bool isThere(const void* address) {
    MEMORY_BASIC_INFORMATION m = {};
    return VirtualQuery(address, &m, sizeof m) && m.State != MEM_FREE;
}

static void scriptCases() {
    forget();
    check("no main function, or an address in no module: refused", addScript(nullptr) == 0 && addScript(reinterpret_cast<VincoScriptFn>(uintptr_t{0x1000})) == 0);
    check("wait outside of a script comes back at once", (wait(100000), true) && !inScript());
    addScript(firstScript), addScript(secondScript);
    check("adding alone runs nothing", g_ran.empty());
    frame(3);
    check("each script has one turn in each tick, in the order they were added", g_ran == "ababab", g_ran);
    check("... right after the tasks and before the lock is given back", joined(g_steps).find("keys tasks lock") != std::string::npos);

    g_ran.clear();
    addScript(sleeper);
    int turns = 0;
    while (std::count(g_ran.begin(), g_ran.end(), 's') < 3 && turns < 1000) frame(), ++turns, ++g_now;
    check("wait 50: its next turn comes when 50 ms are over, and the others go on meanwhile", g_wokeAfter == 50 && turns == 101 && std::count(g_ran.begin(), g_ran.end(), 'a') == turns,
          std::to_string(g_wokeAfter) + ", " + std::to_string(turns));

    HMODULE self = GetModuleHandleW(nullptr);
    endScriptsOf(GetModuleHandleW(L"kernel32.dll"));
    g_ran.clear(), frame();
    check("ending the scripts of another plugin leaves these alone", g_ran == "ab", g_ran);
    endScriptsOf(self);
    g_ran.clear(), frame(3);
    check("ending the scripts of the plugin: all of them, the waiting one, too", g_ran.empty(), g_ran);

    addScript(parent);
    frame();
    check("a script added by a script does not run in the same tick", g_ran == "p+", g_ran);
    frame();
    check("... but in the next one, behind it", g_ran == "p+qc", g_ran);
    endScriptsOf(self);

    addScript(asksWhere);
    frame();
    check("inScript: true in a script, false in another thread at the same moment, false after it", g_inside && !inScript());
    g_inside = false, frame();
    check("... and that thread's wait does not make the script wait", g_inside);
    endScriptsOf(self);

    forget();
    addScript(notesItself), addScript(changesPed);
    frame();
    check("the scripts run after the tasks, so that they see what is done, and before the lock is given back",
          joined(g_steps) == "begin keys tasks script lock 0 reload watch notices input frame", joined(g_steps));
    g_ped = 77, ++g_frame;
    check("the game's own call gets its answer after the tick: a script may have changed the player's ped", ask(0) == 78, std::to_string(g_ped));
    g_ped = 77;
    endScriptsOf(self);

    g_reached = 0;
    addScript(needsRoom);
    frame(2);
    check("a script has room for 3 MB on its stack", g_reached == 750 && g_lines.empty(), std::to_string(g_reached) + joined(g_lines));
    const void* const ofWaiting = g_stack;
    const bool wasThere = isThere(ofWaiting);
    endScriptsOf(self);
    check("ending a script gives its stack back", wasThere && !isThere(ofWaiting));
    g_stack = nullptr;
    addScript(leavesStack);
    frame();
    check("... and so does a script that returns", g_stack && !isThere(g_stack));
}

static void endCases() {
    struct { const char* what; VincoScriptFn main; const char* line; bool error; } const ends[] = {
        {"returns", returns, "returned", false},
        {"faults", faults, "C0000005", true},
        {"throws an exception", throws, "E06D7363", true},
        {"runs out of stack", overflows, "C00000FD", true},
    };
    for (const auto& end : ends) {
        forget();
        g_ran.clear();
        addScript(end.main), addScript(firstScript);
        frame(4);
        const std::string what = std::string("a script ") + end.what;
        check(what + ": the ones behind it have every turn", std::count(g_ran.begin(), g_ran.end(), 'a') == 4, g_ran);
        check(what + ": one line, with the plugin and the reason", linesWith("scripttest.exe") == 1 && linesWith(end.line) == 1, joined(g_lines, "\n"));
        check(what + ": one notice with the plugin and the key", g_notices.size() == 1 && g_notices[0].find("scripttest") != std::string::npos &&
                                                                     g_notices[0].find("Insert") != std::string::npos && (g_notices[0].find("error") != std::string::npos) == end.error,
              joined(g_notices));
        check(what + ": the tick itself goes on to its end", g_steps.back() == "frame" && linesWith("a fault in the hook itself") == 0);
        endScriptsOf(GetModuleHandleW(nullptr));
    }
}

static std::vector<DWORD> g_threads;
static int g_kept = 0;
static thread_local int g_threadsOwn = 0;
static void wanders() {
    int own = 0;  // on its stack, so it goes along
    while (true) {
        g_threadsOwn = static_cast<int>(GetCurrentThreadId());
        g_threads.push_back(GetCurrentThreadId());
        g_kept = ++own;
        wait(0);
        if (g_threadsOwn != 0 && g_threadsOwn != static_cast<int>(GetCurrentThreadId())) g_kept = -1000;  // read anew in the new thread
    }
}
static void threadCases() {
    addScript(wanders);
    std::atomic<int> turn{0};
    const auto worker = [&](int own) {
        g_gameThread = 7;  // the game's script moves from one thread of Windows to another
        for (int i = own; i < 40; i += 2) {
            while (turn.load() != i) YieldProcessor();
            frame();
            ++turn;
        }
    };
    std::thread a(worker, 0), b(worker, 1);
    a.join(), b.join();
    std::vector<DWORD> both = g_threads;
    std::sort(both.begin(), both.end());
    both.erase(std::unique(both.begin(), both.end()), both.end());
    check("ticks on two threads in turn: one script runs on both and keeps what it has", g_threads.size() == 40 && both.size() == 2 && g_kept == 40, std::to_string(g_kept));
    frame();
    check("... and on a third one", g_kept == 41 && g_threads.back() == GetCurrentThreadId());
    endScriptsOf(GetModuleHandleW(nullptr));
}

// ---- a fault in the hook itself ---------------------------------------------------------------------------------------------------------------------
static void faultCases() {
    addScript(firstScript);
    struct { const char* step; const char* steps; } const cases[] = {
        {" begin ", "begin input frame"},
        {" keys ", "begin keys input frame"},
        {" tasks ", "begin keys tasks lock 0 input frame"},
        {" lock 0 ", "begin keys tasks lock 0 input frame"},
        {" reload ", "begin keys tasks lock 0 reload input frame"},
        {" watch ", "begin keys tasks lock 0 reload watch input frame"},
        {" notices ", "begin keys tasks lock 0 reload watch notices input frame"},
        {" input ", "begin keys tasks lock 0 reload watch notices input frame"},
        {" frame ", "begin keys tasks lock 0 reload watch notices input frame"},
    };
    int lines = 0;
    for (const auto& c : cases) {
        forget();
        g_faults = c.step;
        frame();
        g_faults.clear();
        lines += linesWith("a fault in the hook itself");
        check(std::string("a fault in the step") + c.step + "- what closes the tick still runs", joined(g_steps) == c.steps, joined(g_steps));
        check("... and the tick is over", tickThread() == 0 && !ours);
        forget(), g_ran.clear();
        frame();
        check("... the next one is whole", joined(g_steps) == "begin keys tasks lock 0 reload watch notices input frame" && g_ran == "a", joined(g_steps));
    }
    check("not more than five lines about it", lines == 5, std::to_string(lines));
    endScriptsOf(GetModuleHandleW(nullptr));
}

static void manyEndCases() {
    const HMODULE own = GetModuleHandleW(nullptr);
    const auto foreign = reinterpret_cast<VincoScriptFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetCurrentProcessId")));
    endScriptsOf(own), forget();
    for (int i = 0; i < 60; ++i) addScript(returns), frame();
    const size_t before = g_notices.size();
    addScript(returns), frame();
    check("scripts that end in every tick: the lines and the notices stop", before < 60 && g_notices.size() == before && linesWith("no more lines") == 1 &&
                                                                               g_lines.size() == before, std::to_string(before));
    g_ran.clear();
    addScript(firstScript), frame(2);
    check("... and a new script still runs", g_ran == "aa", g_ran);

    forget();
    addScript(foreign), frame();
    check("... the end of another plugin's script is told all the same", g_lines.size() == 1 && g_notices.size() == 1 && linesWith("script: one of ") == 1, joined(g_lines, "\n"));
    forget();
    addScript(faults), frame(2);
    check("... and so is an error in one of the first plugin: the script that dies is never silent", linesWith("0xC0000005") == 1 && g_notices.size() == 1 &&
                                                                                                         g_notices[0].find("error") != std::string::npos, joined(g_lines, "\n"));
    forget();
    for (int i = 0; i < 60; ++i) addScript(faults), frame(2);
    check("errors in every tick stop, too", g_lines.size() < 60 && g_notices.size() == g_lines.size() && linesWith("no more lines") == 1, std::to_string(g_lines.size()));
    endScriptsOf(own), forget();
    addScript(returns), frame(), addScript(faults), frame(2);
    check("the plugin is loaded again: both are told again", g_lines.size() == 2 && g_notices.size() == 2, joined(g_lines, "\n"));
    endScriptsOf(own);
    HMODULE other = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(foreign), &other);
    endScriptsOf(other);
}

static void waitingCases() {  // the plugin is still in its start
    const HMODULE own = GetModuleHandleW(nullptr);
    endScriptsOf(own), g_ran.clear();
    addScript(firstScript);
    g_waiting = own, frame(3);
    check("the scripts of a plugin that is still in its start have no turn", g_ran.empty(), g_ran);
    g_waiting = nullptr, frame(2);
    check("... until it has come back from there", g_ran == "aa", g_ran);
    g_waiting = own, frame(2), g_waiting = nullptr, frame();
    check("... also one that has begun already", g_ran == "aaa", g_ran);
    endScriptsOf(own);
}

// ---- a gap and a pause --------------------------------------------------------------------------------------------------------------------------------
static void stand(int ms) {  // the frame counter stands, the clock is asked on and on
    for (int gone = 0; gone < ms; gone += 5) g_now += 5, ask(1);
}
static void timeCases() {
    frame(), forget();
    g_now += 1500, frame();
    check("1.5 s without a tick: no line yet", g_lines.empty(), joined(g_lines, "\n"));
    g_now += 1600, frame();
    check("1.6 s without a tick: one line", linesWith("tick: none for 1.6 s; 1 game frames went by") == 1 && g_lines.size() == 1, joined(g_lines, "\n"));
    forget();
    stand(1300);
    const auto ticks = std::count(g_steps.begin(), g_steps.end(), "frame");
    check("in a pause the ticks go on by the clock: after 200 ms, then every 33 (asked every 5)", ticks == 32, std::to_string(ticks));
    check("... without a line for it", g_lines.empty(), joined(g_lines, "\n"));
    frame();
    check("when it runs again: one line with the seconds", linesWith("runs again after 1.3 s") == 1 && g_lines.size() == 1, joined(g_lines, "\n"));
    forget();
    stand(900), frame();
    check("the counter stood for less than a second: ticks, but no line", std::count(g_steps.begin(), g_steps.end(), "frame") == 22 && g_lines.empty(), joined(g_lines, "\n"));
    forget();
    frame();
    check("... and no other one", g_lines.empty());
}

// ---- the clock of the game's scripts -------------------------------------------------------------------------------------------------------------------
static int32_t clockSeen() { return static_cast<int32_t>(ask(1)); }
static void clockCases() {
    forget();
    g_timer = 10000;
    check("the scripts see the real time", clockSeen() == 10000);
    check("the clock can be frozen", vinco::clock::possible());
    check("freezing answers 1", vinco::clock::freeze(1) == 1);
    g_timer = 10100;
    check("frozen: from the next question on it stands", clockSeen() == 10100);
    g_timer = 70000;
    check("... whatever the real time does", clockSeen() == 10100);
    check("... a call that only asks for the native's id gets what the game says", ask(1, -1) == 70000);
    check("... freezing twice is no other time", vinco::clock::freeze(1) == 1 && clockSeen() == 10100);
    vinco::clock::freeze(0);
    check("released: no jump", clockSeen() == 10100);
    g_timer = 70500;
    check("... it runs on from there", clockSeen() == 10600);
    vinco::clock::freeze(1), vinco::clock::freeze(0);
    g_timer = 70600;
    check("frozen and released between two questions: nothing happened", clockSeen() == 10700);
    vinco::clock::freeze(1), clockSeen();
    g_timer = 90600;
    vinco::clock::freeze(0), vinco::clock::freeze(1);
    check("released and frozen again between two questions: it still stands", clockSeen() == 10700);
    vinco::clock::resetAfterPlugin();
    clockSeen();
    g_timer = 91600;
    check("a reload lets it run again", clockSeen() == 11700);
    const size_t lines = g_lines.size();
    vinco::clock::resetAfterPlugin();
    check("... and says nothing when it runs already", g_lines.size() == lines);
    g_timer = INT32_MIN + 100;  // after 24 days the number turns around
    const int32_t around = static_cast<int32_t>(0x80000000u + 100u - 79900u);  // 79900 ms were lost while it stood
    check("the clock turns around with the game's", clockSeen() == around, std::to_string(clockSeen()));
    g_timer = INT32_MIN + 200000;
    check("the answer is a number with a sign in all of its 64 bits", ask(1) == static_cast<uint64_t>(int64_t{INT32_MIN} + 200000 - 79900));

    // Many threads read it while it is switched. As in the game the time goes on between two rounds of the scripts, not inside of one. How long a
    // thread waits for its turn is up to Windows, so what it sees is compared with the real time that has gone by since its last look: the clock never
    // goes back, and never further than that. Now and then a minute goes by at once, as for a thread that had no turn for thousands of rounds.
    std::atomic<bool> end{false};
    std::atomic<int> back{0}, tooFar{0}, read{0};
    SRWLOCK round = SRWLOCK_INIT;
    std::atomic<int> wants{0};  // threads that want the time to go on: the readers let them, else they would go round and round and take every turn
    const auto goesOn = [&](int ms) { ++wants, AcquireSRWLockExclusive(&round), g_timer += ms, ReleaseSRWLockExclusive(&round), --wants; };
    g_timer = 0;
    vinco::clock::freeze(0), clockSeen();
    std::vector<std::thread> readers;
    for (int i = 0; i < 4; ++i)
        readers.emplace_back([&] {
            g_gameThread = 0;
            int32_t last = 0, realLast = 0;
            for (bool first = true; !end; first = false) {
                while (wants && !end) Sleep(0);
                AcquireSRWLockShared(&round);
                const int32_t now = clockSeen(), real = g_timer;
                ReleaseSRWLockShared(&round);
                if (!first) back += now < last, tooFar += now - last > real - realLast;
                last = now, realLast = real, ++read;
            }
        });
    std::thread time([&] {
        while (!end) {
            goesOn(16);
            Sleep(0);
        }
    });
    for (int i = 0; i < 20000 || read < 20000; ++i) {
        vinco::clock::freeze(i % 2 == 0), Sleep(0);
        if (i < 20000 && i % 200 == 0) goesOn(60000);
    }
    end = true;
    for (std::thread& r : readers) r.join();
    time.join();
    check("read by four threads while it is frozen and released: never back", back == 0, std::to_string(back));
    check("... and never further on than the real time, however long a thread had no turn", tooFar == 0, std::to_string(tooFar));
    check("20,000 switches: not more than 40 lines about them in a run", linesWith("clock: ") <= 40 && linesWith("no more lines") == 1, std::to_string(linesWith("clock: ")));
}

int main() {
    void* before = nullptr;
    if (!check("the time is made up", vtest::redirectImport(GetModuleHandleW(nullptr), "KERNEL32.dll", "GetTickCount64", reinterpret_cast<void*>(madeUpTime), &before) && GetTickCount64() == g_now))
        return vtest::finish("scripttest");
    startCases();
    if (g_detours.places.size() < 2) return vtest::finish("scripttest");
    tickCases();
    rhythmCases();
    scriptCases();
    heldCases();
    lightCases();
    endCases();
    threadCases();
    faultCases();
    timeCases();
    clockCases();
    manyEndCases();
    waitingCases();
    return vtest::finish("scripttest");
}
