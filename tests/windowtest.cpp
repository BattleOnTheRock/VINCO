// hook/overlay.cpp without the game: the rules with a made-up clock, then the thread with a small window of the test as the game's.
//   windowtest              everything (CTest). The windows stand on a desktop of their own, nobody sees them and nothing gets the focus
//   windowtest --times      the same, and the times of the specification have to be kept. By hand, on a machine that has nothing else to do
//   windowtest --here       only the part with windows, on the desktop of the caller; --wine, --full, --missing, --fault: variants
// What Windows does with a picture is written down on the way (the import of the function leads here), so each case sees the very pixels.
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../hook/inner.h"
#include "../hook/layers_known.h"
#include "../hook/overlay.h"
#include "../hook/pointer.h"
#include "../menu/features/small.h"
#include "paint_harness.h"
#include "support/check.h"
#include "support/imports.h"
#include "support/temp_folder.h"

using namespace vinco;
using vtest::Image;

// ---- what the overlay needs of other parts -----------------------------------------------------------------------------------------------

static std::mutex g_linesLock;
static std::vector<std::string> g_lines;
static std::wstring g_home;
namespace vinco {
void sayText(const char* text) {
    const std::lock_guard<std::mutex> hold(g_linesLock);
    g_lines.emplace_back(text);
}
void say(const char* format, ...) {
    char text[2000];
    va_list values;
    va_start(values, format);
    std::vsnprintf(text, sizeof text, format, values);
    va_end(values);
    sayText(text);
}
const std::wstring& homeFolder() { return g_home; }
uint8_t* gameBase() { return nullptr; }
uint64_t gameSize() { return 0; }
uint64_t sinceLastTick() { return 1; }
bool startScreenWished() { return false; }
}  // namespace vinco

static int said(const std::string& part) {
    const std::lock_guard<std::mutex> hold(g_linesLock);
    return static_cast<int>(std::count_if(g_lines.begin(), g_lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }));
}

// The pointer of a pretended player: nothing here touches the real one.
static std::atomic<int> g_counter{0}, g_moves{0}, g_clips{0};
static std::atomic<long> g_x{400}, g_y{300};
static std::mutex g_clipLock;
static bool g_clipped = false;
static RECT g_clip{};
static GameClip g_gameClip;
namespace vinco::input {
int pointerWish() { return -1; }
GameClip clipWish() { return g_gameClip; }
namespace real {
BOOL pointerAt(POINT* p) { return *p = {g_x, g_y}, TRUE; }
BOOL clip(const RECT* area) {
    const std::lock_guard<std::mutex> hold(g_clipLock);
    ++g_clips, g_clipped = area != nullptr;
    if (area) g_clip = *area;
    return TRUE;
}
int show(BOOL on) { return on ? ++g_counter : --g_counter; }
BOOL moveTo(int x, int y) { return ++g_moves, g_x = x, g_y = y, TRUE; }
}
}  // namespace vinco::input

static bool g_times = false;  // hold the times against their limits
static double msNow() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string number(double v) {
    char s[40];
    std::snprintf(s, sizeof s, "%.6g", v);
    return s;
}

// A time: always shown, and only judged when it was asked for. While others build on the same machine it says nothing. Below 0: never happened.
static void quick(const std::string& what, double took, double limit) {
    std::printf("      %.1f ms: %s\n", took, what.c_str());
    check(what, took >= 0 && (!g_times || took < limit), number(took) + " ms instead of " + number(limit));
}

// ==== the rules ===========================================================================================================================

using overlay::Schedule;
using Paint = Schedule::Paint;

static Schedule::Seen shown(bool news = false) {
    Schedule::Seen s;
    s.items = s.owner = s.inFront = true;
    s.left = 100, s.top = 50, s.width = 1707, s.height = 960, s.refresh = 16'667;
    s.news = news;
    return s;
}

// A new list every millisecond for ten seconds. `cost` tells what each picture costs, in microseconds.
static void flood(const char* name, const std::function<int64_t(int)>& cost, int64_t refresh, int64_t least) {
    Schedule s;
    int64_t now = 1'000'000, spent = 0, lastBegan = 0, shortest = 1 << 30, longest = 0;
    const int64_t from = now, stop = now + 10'000'000;
    int64_t listed = -1, painted = -1;  // the number of a list is its millisecond
    int pictures = 0;
    for (int rounds = 0; rounds < 100'000 && (now < stop || painted != (stop - 1) / 1000); ++rounds) {
        const int64_t newest = std::min(now, stop - 1) / 1000;
        Schedule::Seen seen = shown(newest != listed);
        seen.refresh = refresh;
        listed = newest;
        const Schedule::Plan plan = s.round(seen, now);
        if (plan.paint != Paint::nothing) {
            const int64_t takes = cost(pictures);
            if (pictures++) shortest = std::min(shortest, now - lastBegan), longest = std::max(longest, now - lastBegan);
            lastBegan = now, spent += takes, painted = listed;
            s.painted(now, now + takes);
            now += takes;
        }
        const int64_t wait = s.wait(now), next = now < stop ? 1000 - now % 1000 : wait;
        now += std::max<int64_t>(1, std::min(wait, next));  // a list wakes it, too
    }
    const std::string about = std::string(name) + ": ";
    const double share = static_cast<double>(spent) / static_cast<double>(now - from);
    check(about + "never more than half of the time", share <= 0.505, number(share));
    check(about + "the last list is painted", painted == (stop - 1) / 1000, number(static_cast<double>(painted)));
    check(about + "the distance between two pictures", shortest >= least && longest <= 50'000 + 30'000, number(static_cast<double>(shortest)) + " to " + number(static_cast<double>(longest)) + " us");
}

static void scheduleRules() {
    flood("a cheap picture, 60 Hz", [](int) { return 300; }, 16'667, 16'667);
    flood("a cheap picture, 240 Hz", [](int) { return 300; }, 4'166, 8'000);
    flood("a cheap picture, 24 Hz", [](int) { return 300; }, 41'666, 17'000);
    flood("no refresh known", [](int) { return 300; }, 0, 17'000);
    flood("12 ms each", [](int) { return 12'000; }, 16'667, 24'000);
    flood("25 ms each", [](int) { return 25'000; }, 16'667, 50'000);
    flood("cheap and dear by turns", [](int n) { return n % 2 ? 20'000 : 500; }, 16'667, 16'667);
    std::mt19937 dice(7);
    flood("anything up to 25 ms", [&](int) { return static_cast<int64_t>(dice() % 25'000); }, 16'667, 16'667);

    Schedule s;
    int64_t t = 5'000'000;
    Schedule::Plan p = s.round({}, t);
    check("nothing to show: hidden, asleep for 250 ms", !p.show && p.paint == Paint::nothing && s.wait(t) == 250'000);
    p = s.round(shown(true), t);
    check("the first picture: at once, all of it", p.show && p.paint == Paint::everything && s.owes());
    s.painted(t, t + 2000);
    check("afterwards a look every 50 ms", s.wait(t + 2000) == 50'000 && !s.owes());
    p = s.round(shown(), t + 5000);
    check("nothing new: nothing is painted", p.show && p.paint == Paint::nothing && !p.move);

    p = s.round(shown(true), t + 10'000);
    check("a new list waits for its turn", p.show && p.paint == Paint::nothing && s.owes() && s.wait(t + 10'000) == 6'667);
    p = s.round(shown(), t + 16'667);
    check("its turn comes: only what changed", p.paint == Paint::changes);
    s.painted(t += 16'667, t + 1000);
    p = s.round(shown(true), t + 100'000);
    check("a list after a pause: at once", p.paint == Paint::changes);
    s.same();
    check("nothing to be seen of it: done, and no turn used up", !s.owes() && s.round(shown(true), t + 100'001).paint == Paint::changes);
    s.painted(t += 100'000, t + 1000);

    Schedule::Seen moved = shown();
    moved.left += 30;
    p = s.round(moved, t + 20'000);
    check("moved: the window follows, nothing is painted", p.show && p.move && p.paint == Paint::nothing);
    check("and only once", !s.round(moved, t + 20'001).move);
    Schedule::Seen sized = moved;
    sized.width += 1, sized.news = true;
    p = s.round(sized, t + 21'000);
    check("another size: everything, at once", p.paint == Paint::everything && !p.move);
    s.painted(t + 21'000, t + 25'000);
    sized.height -= 10, sized.news = false;
    check("again at once in the next moment", s.round(sized, t + 25'001).paint == Paint::everything);
    s.painted(t + 25'001, t + 29'000);
    sized.lost = true;
    check("sharp drawing or the painter anew: everything, at once", s.round(sized, t + 29'001).paint == Paint::everything);
    s.painted(t + 29'001, t + 33'000);
    sized.lost = false;

    Schedule::Seen away = sized;
    away.inFront = false;
    p = s.round(away, t += 40'000);
    check("another program in front: hidden in the same round", !p.show && p.paint == Paint::nothing && s.wait(t) == 250'000);
    away.stays = true;
    check("another program in front, but a page that stays: shown", s.round(away, t += 1000).show);
    away.items = false;
    check("nothing to show: hidden all the same", !s.round(away, t += 1000).show);
    away.items = true, away.stays = false;
    s.round(away, t += 1000);
    p = s.round(sized, t += 1000);
    check("back, nothing changed: shown without painting", p.show && p.paint == Paint::nothing && !s.owes());
    s.round(away, t += 1000);
    away.news = true, away.left += 5;
    s.round(away, t += 1000);
    sized.left += 5;
    p = s.round(sized, t += 1000);
    check("back with a new list: its changes at once, at the new place", p.show && p.paint == Paint::changes && p.move);
    s.painted(t, t + 1000);
    const auto hides = [&](const std::string& what, const Schedule::Seen& seen) {
        check("hidden: " + what, !s.round(seen, t += 1000).show);
        check("shown again without painting: " + what, s.round(sized, t += 1000).show && !s.owes());
    };
    Schedule::Seen empty = sized, orphan = sized, flat = sized;
    empty.items = false, orphan.owner = false, flat.width = 0;
    hides("no list has anything", empty), hides("no owner", orphan), hides("an owner without a client area", flat);

    sized.news = true;
    s.round(sized, t += 100'000);
    s.failed(t + 1'000'000, false);
    sized.news = false;
    check("a failure: not before the moment that was said", s.owes() && s.round(sized, t + 999'999).paint == Paint::nothing && s.round(sized, t + 1'000'000).paint == Paint::changes);
    s.failed(t, true);
    check("a lost picture: everything", s.round(sized, t + 1'000'001).paint == Paint::everything && s.wait(t + 1'000'001) == 0);
}

static void ownerRules() {
    using overlay::OwnerChoice;
    using Window = OwnerChoice::Window;
    using Is = OwnerChoice::State;
    const HWND a = reinterpret_cast<HWND>(uintptr_t{16}), b = reinterpret_cast<HWND>(uintptr_t{32}), c = reinterpret_cast<HWND>(uintptr_t{48});
    OwnerChoice o;
    check("no owner yet: looked for in each round", o.due(0, Is::gone) && !o.look(0, Is::gone, nullptr, 0) && !o.owner() && o.due(1, Is::gone));
    const Window start[] = {{a, 0}, {b, 400 * 300}, {c, 200 * 100}};
    check("the largest client area", o.look(10, Is::gone, start, 3) && o.owner() == b);
    check("the next look after 500 ms", !o.due(509, Is::good) && o.due(510, Is::good) && o.due(11, Is::hidden));
    const Window little[] = {{b, 1000}, {c, 1249}}, enough[] = {{b, 1000}, {c, 1250}};
    check("another one that is hardly larger: stays", !o.look(600, Is::good, little, 2) && o.owner() == b);
    check("one of 1.25 times the area: it is that one", o.look(1200, Is::good, enough, 2) && o.owner() == c);
    check("minimised: stays", !o.look(1800, Is::minimised, little, 1) && o.owner() == c);
    check("hidden and no other one: stays", !o.look(1900, Is::hidden, nullptr, 0) && o.owner() == c);
    check("hidden and another one: that one", o.look(2000, Is::hidden, little, 1) && o.owner() == b);
    check("gone and no other one: none", o.look(2100, Is::gone, nullptr, 0) && !o.owner());
}

static void statisticsRules() {
    overlay::Statistics s;
    check("no line before anything was painted", s.line(50'000'000, {}, 1707, 960, 17'000).empty());
    for (int i = 0; i < 100; ++i) s.painted(60'000'000 + i * 100'000, i % 4 ? 0.02 : 1.0, 2000, 100, i % 2 ? 10'000 : i ? 20'000 : -1);
    check("no line before ten seconds are over", s.line(69'999'999, {}, 1707, 960, 17'000).empty());
    const std::string line = s.line(70'000'000, {4, 10, 40, 5}, 1707, 960, 17'000);
    check("the line", line == "overlay: 100 repaints in 10.0 s, 75 of them only areas (2.0 % of the window), painting 2.00 ms on average and 2.0 at most, handing over 0.10, "
                              "from a list to the screen 14.9 ms on average and 20.0 at most, 4 pictures read (10.0 ms each), 10 brought to size (0.5 ms each), window 1707 x 960, 17.0 ms between two", line);
    check("then it counts anew, and nothing painted means no line", s.line(90'000'000, {4, 10, 40, 5}, 1707, 960, 17'000).empty());
    s.painted(100'000'000, 1, 1000, 100, 5000);
    const std::string next = s.line(110'000'000, {5, 10, 60, 5}, 800, 600, 17'000);
    check("pictures since the line before", next.find("1 repaints") != std::string::npos && next.find(" 1 pictures read (20.0 ms each), 0 brought") != std::string::npos, next);
}

// ---- direct lists, with a made-up clock and real threads ---------------------------------------------------------------------------------

// A thread that does what it is told, one thing after the other.
class Worker {
public:
    Worker() : thread_([this] { work(); }) {}
    ~Worker() { end(); }
    void end() {
        if (!thread_.joinable()) return;
        run(nullptr);
        thread_.join();
    }
    void run(std::function<void()> what) {
        std::unique_lock<std::mutex> hold(lock_);
        const bool last = !what;
        what_ = std::move(what), given_ = true;
        more_.notify_all();
        if (!last) more_.wait(hold, [this] { return !given_; });
    }
private:
    void work() {
        std::unique_lock<std::mutex> hold(lock_);
        for (;;) {
            more_.wait(hold, [this] { return given_; });
            if (!what_) return;
            what_();
            given_ = false;
            more_.notify_all();
        }
    }
    std::mutex lock_;
    std::condition_variable more_;
    std::function<void()> what_;
    bool given_ = false;
    std::thread thread_;
};

static bool put(overlay::DirectLists& d, uint64_t now, uint32_t colour, int count = 1) {
    List* list = d.begin(now);
    if (!list) return false;
    for (int i = 0; i < count; ++i) list->rect(0.01f * static_cast<float>(i), 0, 0.01f, 1, colour);
    return d.end(now, now);
}
static std::string colours(overlay::DirectLists& d) {
    std::string all;
    for (const int i : d.shown()) all += number(static_cast<double>(d.lists(i).now().items()[0].colour)) + " ";
    return all;
}

static void staysRules() {
    overlay::Stays s;
    check("stays: a tick that says nothing hands its list over", !s.end(1000));
    s.ask();
    check("stays: one that waits leaves the picture", s.end(1010));
    check("stays: only for the tick it was said in", !s.end(1020));
    uint64_t now = 2000;
    int kept = 0;
    for (; now < 9000; now += 100) s.ask(), kept += s.end(now);
    check("stays: three seconds in a row, then no longer", kept == 30, std::to_string(kept));
    check("stays: a whole one in between", !s.end(now));
    s.ask(), s.ask();
    check("stays: and it may wait again", s.end(now + 10));
}
static void directRules() {
    {
        overlay::DirectLists d;
        constexpr int kLists = 1000;
        std::atomic<int> running{2};
        const auto draw = [&](uint32_t who) {
            for (uint32_t n = 1; n <= static_cast<uint32_t>(kLists); ++n) {
                List* list = d.begin(1);
                for (uint32_t i = 0; list && i <= n % 60; ++i) list->rect(0.01f * static_cast<float>(i), 0.5f, 0.01f, 0.1f, who << 24 | n << 8 | 0xFF);
                d.end(1, n);
            }
            --running;
        };
        std::thread one(draw, 1u), two(draw, 2u);
        bool whole = true, ordered = true;
        uint32_t last[3] = {};
        for (bool more = true; more;) {
            more = running > 0;
            d.look(1);
            for (const int i : d.shown()) {
                const std::vector<Item>& items = d.lists(i).now().items();
                const uint32_t colour = items[0].colour, who = colour >> 24, n = colour >> 8 & 0xFFFF;
                whole = whole && items.size() == n % 60 + 1 && std::all_of(items.begin(), items.end(), [&](const Item& item) { return item.colour == colour; });
                ordered = ordered && who >= 1 && who <= 2 && n >= last[who];
                last[who] = n;
                d.lists(i).painted();
            }
        }
        one.join(), two.join();
        check("two threads with 1,000 lists each: every list seen is whole", whole);
        check("they come in their order and the last ones stay", ordered && last[1] == kLists && last[2] == kLists);
    }

    overlay::DirectLists d;
    std::vector<std::unique_ptr<Worker>> w;
    for (int i = 0; i < 9; ++i) w.push_back(std::make_unique<Worker>());
    const auto by = [&](int who, uint64_t now, uint32_t colour) {
        bool wakes = false;
        w[static_cast<size_t>(who)]->run([&] { wakes = put(d, now, colour); });
        return wakes;
    };
    const auto nothing = [&](int who, uint64_t now) {
        bool wakes = false;
        w[static_cast<size_t>(who)]->run([&] { d.begin(now), wakes = d.end(now, now); });
        return wakes;
    };
    check("nothing is there at first", !d.look(1000) && d.shown().empty() && d.runsOut(1000) == 500);
    check("a first list", by(0, 1000, 11) && d.look(1000) && colours(d) == "11 ");
    check("the same list again: nobody wakes up", !by(0, 1100, 11) && !d.look(1100));
    check("a second thread lies above", by(1, 1200, 22) && d.look(1200) && colours(d) == "11 22 ");
    check("a new list keeps its place", by(0, 1250, 12) && d.look(1250) && colours(d) == "12 22 ");
    check("renewed at 1250 and 1200: the next one goes at 1700", d.runsOut(1250) == 450);
    check("not renewed for 500 ms: gone, not a moment earlier", !d.look(1699) && d.look(1700) && colours(d) == "12 ");
    check("back again, the same list: on top", by(1, 1710, 22) && d.look(1710) && colours(d) == "12 22 ");
    by(0, 1720, 12);
    check("an empty list goes at once", nothing(0, 1730) && d.look(1730) && colours(d) == "22 ");
    check("another empty one is no news", !nothing(0, 1740) && !d.look(1740));
    check("the one that appears last is on top", by(0, 1750, 12) && d.look(1750) && colours(d) == "22 12 ");
    bool wakes = true;
    w[2]->run([&] { wakes = d.end(1800, 1800); });
    check("an end without a begin does nothing", !wakes && !d.look(1800));
    w[2]->run([&] { d.begin(1800)->rect(0, 0, 1, 1, 99), wakes = put(d, 1800, 33); });
    check("a begin without an end: the next one starts anew", wakes && d.look(1800) && colours(d) == "22 12 33 ");

    for (int i = 3; i < 8; ++i) by(i, 1800, static_cast<uint32_t>(100 + i));
    d.look(1800);
    check("eight threads at the same time", d.shown().size() == 8);
    bool room = true;
    w[8]->run([&] { room = d.begin(1810) != nullptr, wakes = d.end(1810, 1810); });
    check("a ninth one finds no room", !room && !wakes && !d.look(1810));
    nothing(4, 1820);
    check("it gets the place of one that shows nothing", by(8, 1830, 99) && d.look(1830) && d.shown().size() == 8);
    check("and that one finds none now", !by(4, 1840, 44));
    w[5]->run([&] { d.begin(1850); });  // dies in the middle of it
    w[5]->end();
    check("the place of a thread that has ended is free again", by(4, 1860, 44) && d.look(1860) && colours(d).find("44 ") != std::string::npos);

    w[0]->run([&] { d.begin(1900)->rect(0, 0, 1, 1, 77); });
    d.dropAll();
    check("the plugins are gone: so are their lists", d.look(1900) && d.shown().empty());
    w[0]->run([&] { wakes = d.end(1910, 1910); });
    check("one that was being filled meanwhile does not come any more", !wakes && !d.look(1910));
    check("later ones do", by(0, 1920, 12) && d.look(1920) && colours(d) == "12 ");
    for (int i = 0; i < 3; ++i) std::thread([&] { put(d, 1930, 50); }).join();
    DWORD had = 0, has = 0;
    GetProcessHandleCount(GetCurrentProcess(), &had);
    d.dropAll();
    GetProcessHandleCount(GetCurrentProcess(), &has);
    check("the plugins are gone: nothing is kept of threads that have ended", has + 3 <= had, std::to_string(had) + " and " + std::to_string(has));
}

// ==== the thread and the window ===========================================================================================================

static bool g_wine = false, g_full = false, g_missing = false, g_fault = false;

// ---- what Windows is asked, on the way there ----
struct HandedOver {
    HWND window = nullptr;
    Image picture;
    RECT part{};
    bool whole = false, visible = false;  // visible: the window was on the screen already
    POINT at{};
};
static std::mutex g_seenLock;
static HandedOver g_seen;
static std::atomic<double> g_handedAt{0};
static std::atomic<int> g_handed{0}, g_asked{0}, g_rounds{0};
static std::atomic<int> g_refuseParts{0}, g_refuse{0}, g_noBitmap{0}, g_noWindow{0}, g_failPasses{0};
static std::atomic<bool> g_noSharp{false};
static std::atomic<HWND> g_front{nullptr};
static HCURSOR g_shape = nullptr;

static decltype(&::UpdateLayeredWindowIndirect) realHandOver;
static BOOL WINAPI handOver(HWND window, const UPDATELAYEREDWINDOWINFO* u) {
    ++g_asked;
    const auto refuse = [](std::atomic<int>& left, DWORD error) {
        if (left <= 0) return false;
        return --left, SetLastError(error), true;
    };
    if (u->prcDirty && refuse(g_refuseParts, ERROR_INVALID_PARAMETER)) return FALSE;
    if (!u->prcDirty && refuse(g_refuse, ERROR_GEN_FAILURE)) return FALSE;
    const bool visible = IsWindowVisible(window) != FALSE;
    if (!realHandOver(window, u)) return FALSE;
    DIBSECTION dib{};
    GetObjectW(GetCurrentObject(u->hdcSrc, OBJ_BITMAP), sizeof dib, &dib);
    const std::lock_guard<std::mutex> hold(g_seenLock);
    // As Windows keeps it: outside of the named part the picture before stays.
    const bool whole = !u->prcDirty || g_seen.window != window || g_seen.picture.w != u->psize->cx || g_seen.picture.h != u->psize->cy;
    if (whole) g_seen.picture.size(u->psize->cx, u->psize->cy);
    const RECT part = whole ? RECT{0, 0, u->psize->cx, u->psize->cy} : *u->prcDirty;
    for (int y = part.top; y < part.bottom; ++y)
        std::memcpy(&g_seen.picture.at(part.left, y), static_cast<const uint32_t*>(dib.dsBm.bmBits) + static_cast<size_t>(y) * static_cast<size_t>(dib.dsBm.bmWidth) + part.left, static_cast<size_t>(part.right - part.left) * 4);
    g_seen.window = window, g_seen.part = part, g_seen.whole = !u->prcDirty, g_seen.visible = visible, g_seen.at = *u->pptDst;
    g_handedAt = msNow();
    ++g_handed;
    return TRUE;
}
static decltype(&::CreateDIBSection) realBitmap;
static HBITMAP WINAPI makeBitmap(HDC dc, const BITMAPINFO* info, UINT use, void** bits, HANDLE section, DWORD offset) {
    if (g_noBitmap > 0) return --g_noBitmap, SetLastError(ERROR_NOT_ENOUGH_MEMORY), nullptr;
    return realBitmap(dc, info, use, bits, section, offset);
}
static decltype(&::CreateWindowExW) realWindow;
static HWND WINAPI makeWindow(DWORD ex, LPCWSTR name, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND owner, HMENU menu, HINSTANCE module, void* with) {
    if (g_noWindow > 0 && title && !wcscmp(title, overlay::kWindowTitle)) return --g_noWindow, SetLastError(ERROR_NO_SYSTEM_RESOURCES), nullptr;
    return realWindow(ex, name, title, style, x, y, w, h, owner, menu, module, with);
}
static HWND WINAPI front() {
    if (GetCurrentThreadId() == overlay::threadId()) ++g_rounds;
    return g_front;
}
static BOOL WINAPI cursorInfo(CURSORINFO* c) {
    c->flags = g_counter >= 0 ? CURSOR_SHOWING : 0, c->hCursor = g_shape, c->ptScreenPos = {g_x, g_y};
    return TRUE;
}
static BOOL WINAPI clipArea(RECT* r) {
    const std::lock_guard<std::mutex> hold(g_clipLock);
    *r = g_clipped ? g_clip : RECT{GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN), GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN),
                                   GetSystemMetrics(SM_YVIRTUALSCREEN) + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
    return TRUE;
}
static decltype(&::GetProcAddress) realAddress;
static DPI_AWARENESS_CONTEXT(WINAPI* realUnits)(DPI_AWARENESS_CONTEXT);
static DPI_AWARENESS_CONTEXT WINAPI setUnits(DPI_AWARENESS_CONTEXT to) {
    if (g_noSharp && (to == DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 || to == DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)) return nullptr;
    return realUnits(to);
}
static FARPROC WINAPI addressOf(HMODULE module, LPCSTR name) {
    if (reinterpret_cast<uintptr_t>(name) > 0xFFFF) {
        if (g_wine && !std::strcmp(name, "wine_get_version")) return reinterpret_cast<FARPROC>(reinterpret_cast<void*>(front));  // only asked for, never called
        if (g_missing && !std::strcmp(name, "DXGID3D10CreateDevice")) return nullptr;
        if (!std::strcmp(name, "SetThreadDpiAwarenessContext")) {
            realUnits = reinterpret_cast<decltype(realUnits)>(reinterpret_cast<void*>(realAddress(module, name)));
            return realUnits ? reinterpret_cast<FARPROC>(reinterpret_cast<void*>(setUnits)) : nullptr;
        }
    }
    return realAddress(module, name);
}
template <class F> static bool lead(const char* dll, const char* name, F* to, F** before) {
    void* was = nullptr;
    const bool done = vtest::redirectImport(GetModuleHandleW(nullptr), dll, name, reinterpret_cast<void*>(to), &was);
    if (before) *before = reinterpret_cast<F*>(was);
    return done;
}

static std::atomic<bool> g_faultNow{false};
static long failingPass(void*, long result) {
    if (g_faultNow) *reinterpret_cast<volatile int*>(uintptr_t{0x650}) = 1;
    return g_failPasses > 0 ? --g_failPasses, 0x8899000CL : result;  // "make the target anew"
}

// ---- the game: windows of a thread that answers messages ----
class Game {
public:
    static inline std::atomic<int> ofMouse{0};  // messages of the mouse and what Windows makes of them
    Game() {
        std::atomic<bool> ready{false};
        thread_ = std::thread([&] {
            WNDCLASSW c{};
            c.lpfnWndProc = proc, c.hInstance = GetModuleHandleW(nullptr), c.lpszClassName = L"windowtest game";
            RegisterClassW(&c);
            orders_ = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
            ready = true;
            for (MSG m; GetMessageW(&m, nullptr, 0, 0) > 0;) DispatchMessageW(&m);
        });
        while (!ready) Sleep(1);
    }
    ~Game() {
        run([] { PostQuitMessage(0); });
        thread_.join();
    }
    void run(std::function<void()> what) { SendMessageW(orders_, WM_APP, 0, reinterpret_cast<LPARAM>(&what)); }
    HWND open(int x, int y, int w, int h) {  // the client area
        HWND window = nullptr;
        run([&] {
            RECT r{x, y, x + w, y + h};
            AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
            window = realWindow(0, L"windowtest game", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, r.left, r.top, r.right - r.left, r.bottom - r.top, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        });
        return window;
    }
    void close(HWND window) { run([&] { DestroyWindow(window); }); }
    void place(HWND window, int x, int y, int w, int h) {
        run([&] {
            RECT r{x, y, x + w, y + h};
            AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
            SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        });
    }
private:
    static LRESULT CALLBACK proc(HWND window, UINT message, WPARAM w, LPARAM l) {
        if (message == WM_APP) return (*reinterpret_cast<std::function<void()>*>(l))(), 0;
        if ((message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) || message == WM_CONTEXTMENU || message == WM_APPCOMMAND) ++ofMouse;
        return DefWindowProcW(window, message, w, l);
    }
    HWND orders_ = nullptr;
    std::thread thread_;
};

// As long as it lives the thread of the game's window answers nobody, as while the game loads.
class Silence {
public:
    explicit Silence(Game& game) {
        std::atomic<bool> begun{false};
        thread_ = std::thread([this, &game, &begun] { game.run([this, &begun] { begun = true, WaitForSingleObject(over_, INFINITE); }); });
        while (!begun) Sleep(1);
    }
    ~Silence() {
        SetEvent(over_);
        thread_.join();
        CloseHandle(over_);
    }
private:
    const HANDLE over_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread thread_;
};

static bool liesAbove(HWND window, HWND other) {
    while (window && window != other) window = GetWindow(window, GW_HWNDNEXT);
    return window != nullptr;
}
static bool isTopmost(HWND window) { return (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; }

static RECT clientOf(HWND window, bool pixels = false) {  // on the screen; pixels: as a thread with sharp drawing sees it
    const auto was = pixels && realUnits ? realUnits(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) : nullptr;
    RECT r{};
    POINT at{0, 0};
    GetClientRect(window, &r), ClientToScreen(window, &at);
    if (was) realUnits(was);
    return {at.x, at.y, at.x + r.right, at.y + r.bottom};
}
static RECT placeOfWindow(HWND window, bool pixels = false) {
    const auto was = pixels && realUnits ? realUnits(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) : nullptr;
    RECT r{};
    GetWindowRect(window, &r);
    if (was) realUnits(was);
    return r;
}
static std::string text(const RECT& r) { return "(" + number(r.left) + " " + number(r.top) + " " + number(r.right) + " " + number(r.bottom) + ")"; }

static void rest() {  // a fraction of a millisecond; Sleep() would take 16 of them
    static thread_local const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LARGE_INTEGER due;
    due.QuadPart = -5000;
    if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 100);
    else Sleep(1);
}
// How long until it is so; -1: not within `most` milliseconds.
static double waitFor(const std::function<bool()>& so, double most = 15'000) {
    const double from = msNow();
    while (!so()) {
        if (msNow() - from > most) return -1;
        rest();
    }
    return msNow() - from;
}
static double middle(std::vector<double> of) {  // -1 when one of them never came
    std::sort(of.begin(), of.end());
    return of.empty() || of[0] < 0 ? -1 : of[of.size() / 2];
}
static bool visible() {
    const HWND window = overlay::ourWindow();
    return window && IsWindowVisible(window);
}

// ---- a page, drawn through the functions of the table and into a list of the harness alike ----
struct ToHook {
    void rect(float x, float y, float w, float h, uint32_t c) {
        const VincoArea area = {x, y, w, h};
        overlay::fill(&area, c);
    }
    void text(const char* t, float x, float y, float s, uint32_t c, int a) { styled(t, x, y, s, c, a, 0, 0); }
    void styled(const char* t, float x, float y, float s, uint32_t c, int a, int f, int w) {
        VincoTextLook look = VINCO_TEXT_LOOK(s, c);
        look.side = a, look.family = f, look.weight = w;
        overlay::text(t, x, y, &look);
    }
    void name(const char* t, float x, float y, float s, uint32_t c, uint32_t e, float d) {
        VincoTextLook look = VINCO_TEXT_LOOK(s, c);
        look.side = VINCO_TEXT_AROUND, look.degrees = d, look.edge = e, look.flags = VINCO_TEXT_ITALIC;
        overlay::text(t, x, y, &look);
    }
    void shape(const float* xy, int n, uint32_t c) { overlay::polygon(xy, n, c); }
    void blend(const float* xy, int n, uint32_t a, uint32_t b) { overlay::polygonBlend(xy, n, a, b, xy[0], xy[1], xy[4], xy[5]); }
    void picture(int id, float x, float y, float w, float h) {
        const VincoArea area = {x, y, w, h};
        overlay::image(id, &area, nullptr, 1);
    }
    void part(int id, float x, float y, float w, float h) {
        const VincoArea area = {x, y, w, h};
        const VincoPixels from = {4, 4, 16, 8};
        overlay::image(id, &area, &from, 0.5f);
    }
};
struct ToList {
    List& l;
    void rect(float x, float y, float w, float h, uint32_t c) { l.rect(x, y, w, h, c); }
    void text(const char* t, float x, float y, float s, uint32_t c, int a) { l.text(t, x, y, s, c, a); }
    void styled(const char* t, float x, float y, float s, uint32_t c, int a, int f, int w) { l.text(t, x, y, s, c, a, f, w); }
    void name(const char* t, float x, float y, float s, uint32_t c, uint32_t e, float d) { l.name(t, x, y, s, c, e, d, 0, 1); }
    void shape(const float* xy, int n, uint32_t c) { l.shape(xy, n, c); }
    void blend(const float* xy, int n, uint32_t a, uint32_t b) { l.blend(xy, n, a, b, xy[0], xy[1], xy[4], xy[5]); }
    void picture(int id, float x, float y, float w, float h) { l.picture(id, x, y, w, h, 1); }
    void part(int id, float x, float y, float w, float h) { l.part(id, x, y, w, h, 4, 4, 16, 8, 0.5f); }
};
template <class To> static void page(To to, int marked, int picture, const char* third = "Row 3") {
    to.rect(0.05f, 0.1f, 0.5f, 0.8f, 0x10141CE0);
    for (int row = 0; row < 12; ++row) {
        const float y = 0.14f + 0.06f * static_cast<float>(row);
        if (row == marked) to.rect(0.06f, y, 0.48f, 0.05f, 0x2F6FDDFF);
        to.text(row == 3 ? third : ("Row " + std::to_string(row)).c_str(), 0.07f, y + 0.01f, 0.03f, 0xF0F0F0FF, 0);
        to.styled("on", 0.53f, y + 0.01f, 0.03f, 0x80FF80FF, 2, 1, 500);
    }
    const float roof[] = {0.6f, 0.2f, 0.9f, 0.25f, 0.85f, 0.5f, 0.65f, 0.45f};
    to.blend(roof, 4, 0xFF3E9AFF, 0xFF9A4DC0);
    const float nose[] = {0.7f, 0.6f, 0.8f, 0.62f, 0.72f, 0.75f};
    to.shape(nose, 3, 0xFFFFFFA0);
    to.name("Ocean Drive", 0.75f, 0.85f, 0.04f, 0xFFFFFFFF, 0x000000FF, 20);
    if (picture >= 0) to.picture(picture, 0.6f, 0.05f, 0.1f, 0.1f), to.part(picture, 0.75f, 0.05f, 0.1f, 0.1f);
}
static Image chequer(uint32_t one, uint32_t other) {
    Image p;
    p.size(32, 24);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) p.at(x, y) = (x / 4 + y / 4) & 1 ? one : other;
    return p;
}

static void tick(const std::function<void()>& draw = {}) {
    overlay::beginTick();
    if (draw) draw();
    overlay::drawNotices();
    overlay::endTick();
}

static vtest::Stage g_stage;
static int g_stagePicture = -1;
// Whether what Windows holds of our window is the very picture that a painter makes of these lists as a whole.
static std::string sameAs(const std::function<void(ToList)>& below, const std::function<void(ToList)>& above = {}) {
    Image is, wanted;
    {
        const std::lock_guard<std::mutex> hold(g_seenLock);
        is = g_seen.picture;
    }
    List one, two;
    below(ToList{one});
    if (above) above(ToList{two});
    Layer layers[2] = {{0, &one, {}}, {1, &two, {}}};
    g_stage.size(is.w, is.h);
    if (!g_stage.paint(layers, above ? 2 : 1, wanted)) return "the harness does not paint";
    const vtest::Difference d = vtest::compare(is, wanted);
    return d.pixels ? d.text() : "";
}
static bool matches(const std::string& what, const std::function<void(ToList)>& below, const std::function<void(ToList)>& above = {}, const std::function<void()>& renew = {}) {
    std::string difference;
    waitFor([&] { return (renew ? renew() : void(), difference = sameAs(below, above)).empty(); });
    return check(what, difference.empty(), difference);
}
static void settleDown() {  // until no picture has come for a while
    for (int last = -1; last != g_handed;) last = g_handed, Sleep(120);
}

static void windowCases() {
    using namespace std::string_literals;
    const bool led = lead("user32.dll", "UpdateLayeredWindowIndirect", handOver, &realHandOver) & lead("gdi32.dll", "CreateDIBSection", makeBitmap, &realBitmap) &
                     lead("user32.dll", "CreateWindowExW", makeWindow, &realWindow) & lead<HWND WINAPI()>("user32.dll", "GetForegroundWindow", front, nullptr) &
                     lead<BOOL WINAPI(CURSORINFO*)>("user32.dll", "GetCursorInfo", cursorInfo, nullptr) & lead<BOOL WINAPI(RECT*)>("user32.dll", "GetClipCursor", clipArea, nullptr) &
                     lead("kernel32.dll", "GetProcAddress", addressOf, &realAddress);
    if (!check("the questions to Windows come by here", led)) return;
    vtest::TempFolder home("windowtest");
    g_home = home.path().wstring();
    if (g_full) home.put("VINCO_FullRepaint.txt", "");
    overlay::endOfPass = failingPass;
    g_shape = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));

    // ---- before anything runs ----
    check("the class name is the one the menu leaves out", !wcscmp(overlay::kWindowClass, vinco::kOverlayClass));
    ToHook{}.rect(0, 0, 1, 1, 0xFFFFFFFF);
    ToHook{}.rect(0, 0, 1, 1, 0xFFFFFFFF);
    check("a drawing call outside of a tick is left out and told once", said("outside of a tick") == 1);
    float x = -7, y = -7;
    check("no position and no wheel before there is anything", !overlay::mousePosition(&x, &y) && x == -7 && y == -7 && overlay::mouseWheel() == 0);
    overlay::endTick(), overlay::drawNotices(), overlay::directEnd();
    check("a file that is not there", overlay::textureFile("nowhere.png") == -1 && said("nowhere.png") == 1);
    const int picture = overlay::textureBitmap();
    const Image blue = chequer(0xFF2040C0, 0xFFE0E0E0), red = chequer(0xFFC04020, 0xFF000000);
    check("a picture from memory", picture >= 0 && overlay::textureUpdate(picture, blue.px.data(), blue.w, blue.h) && !overlay::textureUpdate(picture + 1, blue.px.data(), blue.w, blue.h));
    vinco::PainterOptions how;
    how.target = g_missing ? 3 : 0;  // without DXGID3D10CreateDevice the plain painter draws, so it makes the picture to compare with, too
    g_stage.open(how);
    g_stagePicture = g_stage.memory();
    g_stage.fill(g_stagePicture, blue);

    Game game;
    const HWND first = game.open(60, 80, 640, 361);
    g_front = first;
    auto loading = std::make_unique<Silence>(game);  // the launch screen comes while the game does not answer yet
    const double before = msNow();
    overlay::start();
    quick("start() does not wait for Direct2D", msNow() - before, 5);
    overlay::start();
    const double waits = msNow();
    overlay::waitUntilItPaints(20'000);
    check("whoever waits for the first picture before a plugin is loaded goes on when it is painted, or when there will never be one", msNow() - waits < 10'000, number(msNow() - waits));
    if (g_missing) {
        waitFor([] { return said("DXGID3D10CreateDevice") > 0; });
        check("a Wine whose dxgi.dll ends the process: the plain painter draws, and one line says so", said("DXGID3D10CreateDevice") == 1);
    }
    check("the thread runs", waitFor([] { return overlay::threadId() != 0; }) >= 0 && overlay::threadId() != GetCurrentThreadId());
    check("it finds the game's window", waitFor([&] { return overlay::gameWindow() == first && said("windowtest game") > 0; }) >= 0 && said("windowtest game") == 1);
    check("the switch for finding faults is told", said("VINCO_FullRepaint.txt") == (g_full ? 1 : 0));
    Sleep(300);
    check("nothing to show: no window", !overlay::ourWindow());
    const int rounds = g_rounds;
    double span = msNow();
    Sleep(1000);
    span = msNow() - span;
    check("nothing shown: four rounds a second", g_rounds - rounds <= span / 250 + 2, number(g_rounds - rounds));

    // ---- shown ----
    const auto draw = [&](int marked) { tick([&, marked] { page(ToHook{}, marked, picture); }); };
    const auto want = [&](int marked) { return std::function<void(ToList)>([marked](ToList to) { page(to, marked, g_stagePicture); }); };
    draw(1);
    quick("the first list shows the window (with everything Direct2D makes once)", waitFor(visible), 150);
    const HWND window1 = overlay::ourWindow();
    matches("the picture is the one a painter makes of the list", want(1));
    loading.reset();
    {
        const std::lock_guard<std::mutex> hold(g_seenLock);
        check(g_wine ? "under Wine the window stood there before its first picture" : "the window came after its first picture", g_seen.visible == g_wine || g_handed > 1);
    }
    const LONG_PTR ex = GetWindowLongPtrW(window1, GWL_EXSTYLE), style = GetWindowLongPtrW(window1, GWL_STYLE);
    constexpr LONG_PTR kEx = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_TRANSPARENT;
    check("layered, never active, no task bar, topmost, the mouse goes through", (ex & kEx) == kEx, number(static_cast<double>(ex)));
    check("without a border, and owned by the game's window", (style & (WS_CAPTION | WS_THICKFRAME)) == 0 && (style & WS_POPUP) && GetWindow(window1, GW_OWNER) == first);
    wchar_t name[64], title[64];
    GetClassNameW(window1, name, 64), GetWindowTextW(window1, title, 64);
    check("its class and title", !wcscmp(name, L"VINCOHookOverlay") && !wcscmp(title, L"VINCOHook"));
    RECT there = placeOfWindow(window1), client = clientOf(first);
    check("it covers the client area", EqualRect(&there, &client), text(there) + " instead of " + text(client));
    DWORD affinity = 99;
    check("it is on every picture of the screen", !GetWindowDisplayAffinity(window1, &affinity) || affinity == WDA_NONE);
    check("a click does not activate it", SendMessageW(window1, WM_MOUSEACTIVATE, 0, 0) == MA_NOACTIVATE);
    settleDown();
    if (g_fault) {
        g_counter = -1;
        overlay::mouseMode(1);
        waitFor([] { return overlay::pointerFreed(); });
        g_faultNow = true;
        draw(2);
        check("a fault while drawing: the thread ends, not the game", waitFor([] { return !overlay::threadId(); }) >= 0 && said("a fault while drawing, 0xC0000005 (access violation)") == 1);
        check("the window is gone, the pointer is back", waitFor([&] { return !IsWindow(window1); }) >= 0 && !overlay::ourWindow() && !overlay::pointerFreed() && g_counter == -1);
        draw(3), draw(4), overlay::notify("hello"), overlay::sharp(1), overlay::gameInFront();
        check("and everything stays callable", !overlay::mousePosition(&x, &y) && overlay::textureBitmap() > picture);
        return;
    }
    if (g_wine) check("under Wine one more whole picture followed", g_handed >= 2 && g_seen.whole);

    // ---- what changes ----
    int handed = g_handed;
    draw(1);
    Sleep(150);
    check("the same list again: nothing is handed over", g_handed == handed);
    std::vector<double> delays;
    for (int marked = 2; marked < 12; ++marked) {
        handed = g_handed;
        const double from = msNow();
        draw(marked);
        delays.push_back(waitFor([&] { return g_handed > handed; }) < 0 ? -1 : g_handedAt - from);
        Sleep(30);
    }
    quick("ten new lists, from handing one in to the window (the middle one)", middle(delays), 10);
    settleDown();
    {
        const std::lock_guard<std::mutex> hold(g_seenLock);
        const double share = static_cast<double>(g_seen.part.right - g_seen.part.left) * (g_seen.part.bottom - g_seen.part.top) / (g_seen.picture.w * g_seen.picture.h);
        if (g_full) check("with the switch always everything", g_seen.whole || share == 1, number(share));
        else check("a moved mark hands over a small part", !g_seen.whole && share < 0.2, number(share));
    }
    matches("after ten of them the picture is still that of a whole painting", want(11));
    handed = g_handed;
    overlay::textureUpdate(picture, red.px.data(), red.w, red.h);
    g_stage.fill(g_stagePicture, red);
    check("new pixels show without a new list", waitFor([&] { return g_handed > handed; }) >= 0);
    matches("in the right places", want(11));
    for (int i = 0; i < 40; ++i) draw(i % 12), Sleep(2);
    matches("many lists in a row: the last one stays", want(39 % 12));

    // ---- hidden and back ----
    std::vector<double> hides, shows;
    settleDown();
    handed = g_handed;
    for (int i = 0; i < 7; ++i) {
        g_front = GetDesktopWindow();
        hides.push_back(waitFor([] { return !visible(); }));
        g_front = first;
        overlay::gameInFront();  // the core asks in each tick
        shows.push_back(waitFor(visible));
    }
    quick("another program in front: hidden within 50 ms", middle(hides), 60);
    quick("back: shown at once", middle(shows), 5);
    check("with the kept picture", g_handed == handed, number(g_handed - handed) + " pictures");
    check("the game is not in front meanwhile", (g_front = GetDesktopWindow(), !overlay::gameInFront()) && (g_front = nullptr, overlay::gameInFront() == g_wine) && (g_front = overlay::ourWindow(), overlay::gameInFront()));
    g_front = GetDesktopWindow();
    waitFor([] { return !visible(); });
    draw(4);
    Sleep(100);
    check("lists that come while it is hidden are not painted", g_handed == handed);
    g_front = first;
    overlay::gameInFront();
    waitFor(visible);
    check("the newest one stands on it before it is shown", sameAs(want(4)).empty(), sameAs(want(4)));
    settleDown();
    handed = g_handed;
    hides.clear();
    for (int i = 0; i < 5; ++i) {
        tick();
        hides.push_back(waitFor([] { return !visible(); }));
        draw(4);
        waitFor(visible);
    }
    quick("an empty list hides it with the same tick", middle(hides), 5);
    matches("and it comes back whole", want(4));

    game.run([&] { ShowWindow(first, SW_MINIMIZE); });
    check("minimised: hidden, and the owner stays", waitFor([] { return !visible(); }) >= 0 && (Sleep(700), overlay::gameWindow() == first && !visible()));
    draw(6);
    game.run([&] { ShowWindow(first, SW_RESTORE); });
    check("back from the task bar", waitFor(visible) >= 0);
    matches("with the newest list", want(6));

    // ---- the thread of the game's window does not answer ----
    // Nothing here may wait for it: launch screen, pause page and menu have to come and go while the game loads.
    {
        settleDown();
        const Silence silence(game);
        const auto away = [&] { return g_front = GetDesktopWindow(), waitFor([] { return !visible(); }) >= 0; };
        const auto back = [&] { return g_front = first, overlay::gameInFront(), waitFor(visible) >= 0; };
        bool so = check("the game's window does not answer: hidden, and shown again", away() && back() && away() && back());
        so = so && check("an empty list and the next one", (tick(), waitFor([] { return !visible(); }) >= 0) && (draw(5), waitFor(visible) >= 0)) && matches("with its picture", want(5));
        g_counter = -1;
        overlay::mouseMode(1);
        so = so && check("the pointer is freed", waitFor([] { return overlay::pointerFreed() && g_counter == 0; }) >= 0);
        for (const int on : {1, 0}) {
            const HWND last = overlay::ourWindow();
            overlay::sharp(on);
            so = so && check(std::string("another window, made and shown: sharp drawing ") + (on ? "on" : "off"), waitFor([&] { return overlay::ourWindow() && overlay::ourWindow() != last && visible(); }) >= 0) &&
                 matches("with its picture", want(5));
        }
        overlay::mouseMode(0);
        so = so && check("the pointer goes back", waitFor([] { return !overlay::pointerFreed() && g_counter == -1; }) >= 0);
        tick();
        so = so && check("all is hidden", waitFor([] { return !visible(); }) >= 0);
        const auto direct = [](auto to) { to.rect(0.2f, 0.3f, 0.4f, 0.1f, 0x40C0FFFF); };
        so = so && matches("a list of a thread shows meanwhile, without any tick", direct, {}, [&] { overlay::directBegin(), direct(ToHook{}), overlay::directEnd(); }) &&
             check("on a window that is there", waitFor([&] { return overlay::directBegin(), direct(ToHook{}), overlay::directEnd(), visible(); }) >= 0);
        // a page of the start or a load: it stays over the game's window, under that of the program in front (2026-12-30)
        const auto page = [&](bool stays) {
            overlay::directBegin(), direct(ToHook{});
            if (stays) overlay::directStays();
            overlay::directEnd();
        };
        const auto topmost = [] { return (GetWindowLongPtrW(overlay::ourWindow(), GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
        const auto behind = [&] { return visible() && !topmost() && GetWindow(first, GW_HWNDPREV) == overlay::ourWindow(); };
        g_front = GetDesktopWindow();
        so = so && check("another program in front: a page that says nothing goes away", waitFor([&] { return page(false), !visible(); }) >= 0) &&
             (g_wine ? check("under Wine one that stays goes, too: windows cannot be put there in order", waitFor([&] { return page(true), !visible(); }) >= 0)
                     : check("one that stays lies right over the game's window, no longer on top of all", waitFor([&] { return page(true), behind(); }) >= 0));
        int lost = 0;
        for (int i = 0; i < 20; ++i) page(true), Sleep(20), lost += g_wine ? visible() : !behind();
        so = so && check("and stays there", lost == 0, std::to_string(lost));
        g_front = first, overlay::gameInFront();
        so = so && check("the game in front again: on top of all", waitFor([&] { return page(true), visible() && topmost(); }) >= 0);
        overlay::directBegin(), overlay::directEnd();
    }
    draw(6);
    check("it answers again", (game.run([] {}), waitFor(visible) >= 0));
    matches("and the picture is the newest", want(6));

    // ---- above the game, whatever became topmost while ours was hidden ----
    {
        constexpr UINT kOrder = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
        const HWND little = game.open(80, 100, 300, 200);
        const auto hiddenMeanwhile = [&](const std::function<void()>& what) {
            tick();
            waitFor([] { return !visible(); });
            game.run(what);
            draw(6);
            return waitFor(visible) >= 0;
        };
        const auto over = [&](HWND other) { return liesAbove(overlay::ourWindow(), other); };
        check("shown again above another window that is topmost", hiddenMeanwhile([&] { SetWindowPos(little, HWND_TOPMOST, 0, 0, 0, 0, kOrder); }) && over(little) && over(first));
        check("above the game that became topmost by itself", hiddenMeanwhile([&] { SetWindowPos(first, HWND_TOPMOST, 0, 0, 0, 0, kOrder | SWP_NOOWNERZORDER); }) && isTopmost(first) && over(first) && over(little));
        check("topmost, too, after the game gave that up for both", hiddenMeanwhile([&] { SetWindowPos(first, HWND_NOTOPMOST, 0, 0, 0, 0, kOrder); }) && !isTopmost(first) && isTopmost(overlay::ourWindow()) && over(little) && over(first));
        HWND active = nullptr;
        game.run([&] { active = GetActiveWindow(); });  // both threads share one
        check("never active, and the game's window is still the same", active != overlay::ourWindow() && overlay::gameWindow() == first);
        game.close(little);
    }

    // ---- place and size ----
    settleDown();
    handed = g_handed;
    game.place(first, 111, 133, 640, 361);
    const auto follows = [&](bool pixels = false) {
        return waitFor([&] {
            const RECT is = placeOfWindow(overlay::ourWindow(), pixels), wanted = clientOf(overlay::gameWindow(), pixels);
            return EqualRect(&is, &wanted) && visible();
        });
    };
    quick("moved: it follows within 50 ms", follows(), 60);
    check("without a new picture", g_handed == handed);
    game.place(first, 111, 133, 803, 420);
    check("another size", follows() >= 0);
    matches("everything is painted for it", want(6));
    g_front = GetDesktopWindow();
    waitFor([] { return !visible(); });
    game.place(first, 90, 95, 803, 420);
    g_front = first;
    overlay::gameInFront();
    check("moved while it was hidden: shown at the new place", waitFor(visible) >= 0 && (there = placeOfWindow(overlay::ourWindow()), client = clientOf(first), EqualRect(&there, &client)), text(there));

    // ---- the pointer ----
    g_counter = -2, g_clips = 0;
    {
        const std::lock_guard<std::mutex> hold(g_clipLock);
        g_clipped = true, g_clip = clientOf(first);
    }
    const RECT locked = g_clip;
    const HWND window = overlay::ourWindow();
    const auto through = [](HWND w) { return (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TRANSPARENT) != 0; };
    SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, WHEEL_DELTA), 0);
    check("the wheel is the game's while nobody wants the pointer", overlay::mouseWheel() == 0);
    overlay::mouseMode(1);
    check("a wish frees the pointer", waitFor([] { return overlay::pointerFreed() && g_moves >= 2; }) >= 0 && g_counter == 0 && !through(window) && (GetWindowLongPtrW(window, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)) == (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW));
    {
        const std::lock_guard<std::mutex> hold(g_clipLock);
        check("without a clip, where it was", !g_clipped && g_moves > 0 && g_x == 400 && g_y == 300);
    }
    check("our window answers the question for the shape", SendMessageW(window, WM_SETCURSOR, reinterpret_cast<WPARAM>(window), HTCLIENT) == TRUE);
    SendMessageW(window, WM_MOUSEWHEEL, MAKEWPARAM(0, static_cast<WORD>(-2 * WHEEL_DELTA)), 0);
    overlay::addWheel(WHEEL_DELTA);
    check("the wheel adds up until it is asked for", overlay::mouseWheel() == -WHEEL_DELTA && overlay::mouseWheel() == 0);
    Game::ofMouse = 0;
    for (const UINT kind : {WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP, WM_RBUTTONDOWN, WM_RBUTTONUP, WM_MBUTTONDOWN, WM_MBUTTONUP}) SendMessageW(window, kind, 0, MAKELPARAM(20, 20));
    for (const UINT kind : {WM_XBUTTONDOWN, WM_XBUTTONUP, WM_MOUSEHWHEEL}) SendMessageW(window, kind, MAKEWPARAM(0, XBUTTON1), MAKELPARAM(20, 20));
    game.run([] {});
    check("what the mouse does over our window stays there", Game::ofMouse == 0 && overlay::mouseWheel() == 0, number(Game::ofMouse));
    client = clientOf(first);
    g_x = client.left + 401, g_y = client.top + 105;
    check("the place of the pointer as shares", overlay::mousePosition(&x, &y) && std::fabs(x - 401.f / 803.f) < 1e-4f && std::fabs(y - 0.25f) < 1e-4f, number(x) + " " + number(y));
    check("nowhere to write", !overlay::mousePosition(nullptr, &y) && !overlay::mousePosition(&x, nullptr));
    g_front = GetDesktopWindow();
    check("another program in front: the pointer goes back", waitFor([&] { return !overlay::pointerFreed() && g_counter == -2 && through(window); }) >= 0, number(g_counter));
    g_front = first;
    overlay::gameInFront();
    check("in front again: the wish still counts", waitFor([] { return overlay::pointerFreed(); }) >= 0);

    // ---- sharp drawing with the pointer freed ----
    settleDown();
    overlay::sharp(1);
    check("sharp drawing: another window, the pointer is free again", waitFor([&] { return overlay::ourWindow() && overlay::ourWindow() != window && visible() && overlay::pointerFreed(); }) >= 0);
    check("it covers the real pixels of the client area", follows(true) >= 0, text(placeOfWindow(overlay::ourWindow(), true)) + " instead of " + text(clientOf(first, true)));
    matches("painted for them", want(6));
    client = clientOf(first, true);
    {
        const std::lock_guard<std::mutex> hold(g_seenLock);
        check("the picture has their size", g_seen.picture.w == client.right - client.left && g_seen.picture.h == client.bottom - client.top, number(g_seen.picture.w));
    }
    check("the place of the pointer is the same", overlay::mousePosition(&x, &y) && std::fabs(x - 401.f / 803.f) < 1e-4f && std::fabs(y - 0.25f) < 1e-4f, number(x) + " " + number(y));
    check("no other thread counts in pixels", AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(), GetWindowDpiAwarenessContext(first)));
    overlay::mouseMode(0);
    check("given back while it is sharp: the clip in the game's units", waitFor([&] {
              const std::lock_guard<std::mutex> hold(g_clipLock);
              return !overlay::pointerFreed() && g_clipped && EqualRect(&g_clip, &locked) && g_counter == -2;
          }) >= 0, text(g_clip) + " instead of " + text(locked));
    overlay::mouseMode(1);
    waitFor([] { return overlay::pointerFreed(); });
    const HWND sharpWindow = overlay::ourWindow();
    overlay::sharp(0);
    check("off again: the plain window", waitFor([&] { return overlay::ourWindow() && overlay::ourWindow() != sharpWindow && visible() && overlay::pointerFreed(); }) >= 0 && follows() >= 0);
    matches("with its picture", want(6));
    overlay::mouseMode(0);
    waitFor([] { return !overlay::pointerFreed(); });
    settleDown();
    g_noSharp = true;
    overlay::sharp(1);
    check("not possible here: one line, and it goes on as before", waitFor([] { return said("sharp drawing is not possible") == 1; }) >= 0 && waitFor(visible) >= 0 && follows() >= 0);
    g_noSharp = false;
    overlay::sharp(0), overlay::sharp(1);
    follows(true);
    overlay::sharp(0);
    follows();
    settleDown();
    g_noWindow = 1;
    overlay::sharp(1);
    check("no window with sharp drawing: it is switched off", waitFor([] { return said("sharp drawing is switched off") == 1; }) >= 0 && waitFor(visible) >= 0 && follows() >= 0);
    matches("and the plain one shows the list", want(6));

    // ---- failures ----
    settleDown();
    g_failPasses = 1;
    draw(7);
    matches("a failing painter: everything is painted anew", want(7));
    check("told once", said("Direct2D reports") == 1);
    if (!g_full) {
        g_refuseParts = 1;
        draw(8);
        matches("Windows refuses a part: it gets the whole picture at once", want(8));
        check("told once, and from then on always the whole one", said("does not take a part") == 1 && (draw(9), waitFor([] { return sameAs([](ToList to) { page(to, 9, g_stagePicture); }).empty(); }) >= 0) && g_seen.whole);
    }
    settleDown();
    const HWND old = overlay::ourWindow();
    g_refuse = 3;
    draw(10);
    check("three refusals of the whole one: a new window", waitFor([&] { return overlay::ourWindow() && overlay::ourWindow() != old && visible(); }) >= 0);
    matches("with the picture", want(10));
    check("told once per number", said("does not take the picture") == 1);
    g_refuse = 1;
    draw(11);
    matches("one refusal: the next round succeeds", want(11));
    check("and is not told again", said("does not take the picture") == 1);
    g_noBitmap = 1;
    game.place(first, 90, 95, 700, 400);
    check("no memory for the bitmap: it comes a second later", waitFor([] {
              const std::lock_guard<std::mutex> hold(g_seenLock);
              return g_seen.picture.w == 700;
          }) >= 900);
    matches("with the whole picture", want(11));
    check("told once: bitmap", said("no bitmap of 700 x 400") == 1);

    // ---- the owner ----
    g_noWindow = 1;
    const HWND second = game.open(200, 150, 900, 500);
    check("a larger window of the game: ours goes over to it", waitFor([&] { return overlay::gameWindow() == second && overlay::ourWindow() && visible() && GetWindow(overlay::ourWindow(), GW_OWNER) == second; }) >= 0 && follows() >= 0);
    check("a window that could not be made came a second later", said("makes no window") == 2 || said("makes no window") == 1);
    matches("with the picture for its size", want(11));
    overlay::mouseMode(1);
    waitFor([] { return overlay::pointerFreed(); });
    const HWND gone = overlay::ourWindow();
    g_front = first;
    game.close(second);
    check("the owner is destroyed: ours goes with it, the other window of the game is the owner", waitFor([&] { return overlay::gameWindow() == first && overlay::ourWindow() && overlay::ourWindow() != gone && visible(); }) >= 0 && !IsWindow(gone));
    check("and the pointer is free there", waitFor([&] { return overlay::pointerFreed() && !through(overlay::ourWindow()); }) >= 0);
    overlay::mouseMode(0);
    waitFor([] { return !overlay::pointerFreed(); });
    matches("with its picture, too", want(11));

    // ---- lists of other threads ----
    settleDown();
    const auto badge = [](auto to) { to.rect(0.8f, 0.8f, 0.1f, 0.1f, 0xFF00FFFF); };
    const auto cover = [](auto to) { to.rect(0.75f, 0.75f, 0.1f, 0.1f, 0x00FF00FF); };
    std::atomic<int> filtered{0};
    static std::atomic<int>* counter = &filtered;
    overlay::textFilter([](const char* t) -> const char* { return ++*counter, !std::strcmp(t, "Row 3") ? "Reihe 3" : nullptr; });
    Worker one, two;
    const auto byOne = [&] { one.run([&] {
        overlay::directBegin(), badge(ToHook{});
        ToHook{}.text("Row 3", 0.8f, 0.7f, 0.04f, 0xFFFFFFFF, 0), overlay::directEnd();
    }); };
    const auto byTwo = [&] { two.run([&] { overlay::directBegin(), cover(ToHook{}), overlay::directEnd(); }); };
    const auto direct = [](ToList to) { to.rect(0.8f, 0.8f, 0.1f, 0.1f, 0xFF00FFFF), to.text("Row 3", 0.8f, 0.7f, 0.04f, 0xFFFFFFFF, 0); };
    matches("a list of another thread lies over the script list, without any tick", want(11), direct, byOne);
    check("its texts are not translated", filtered == 0);
    const double renewed = msNow();
    waitFor([&] { return sameAs(want(11)).empty(); });
    quick("nobody renews it: gone after half a second, without any tick", g_handedAt - renewed, 540);
    check("and not much earlier", g_handedAt - renewed > 400, number(g_handedAt - renewed));
    byOne(), byTwo();
    const auto both = [&] { byTwo(), byOne(); };
    matches("two threads: the one that came last on top", want(11), [&](ToList to) { direct(to), cover(to); }, both);
    byTwo();
    one.run([] { overlay::directBegin(), overlay::directEnd(); });
    matches("an empty one takes only its own picture away", want(11), cover, byTwo);
    tick();
    check("a direct list alone keeps the window there", waitFor([&] { return byTwo(), visible() && sameAs(cover).empty(); }) >= 0);
    check("and without it the window goes", waitFor([] { return !visible(); }) >= 0);
    filtered = 0;
    int ticks = 0;
    matches("in a tick, too: afterwards the calls go to the script list again, and its texts are translated", [](ToList to) { page(to, 0, g_stagePicture, "Reihe 3"); }, badge, [&] {
        tick([&] {
            overlay::directBegin(), badge(ToHook{}), overlay::directEnd();
            page(ToHook{}, 0, picture);
        });
        ++ticks;
    });
    check("the filter was asked for each text of the tick", filtered == 24 * ticks, number(filtered));
    {
        std::vector<std::unique_ptr<Worker>> many;
        for (int i = 0; i < 9; ++i) many.push_back(std::make_unique<Worker>());
        for (auto& m : many) m->run([] { overlay::directBegin(); });  // all at the same time
        for (auto& m : many) m->run([&] { badge(ToHook{}), overlay::directEnd(); });
        check("a ninth thread is told once", said("one more is left out") >= 1);
        many[8]->run([&] { overlay::directBegin(), badge(ToHook{}), overlay::directEnd(); });
        check("and only that", said("one more is left out") == 1 && said("outside of a tick") == 1);
    }
    {
        // 16,384 items fit into a list. Whatever is left out is told, once for the lists of the ticks and once for those of threads.
        const auto rects = [](int count) { for (int i = 0; i < count; ++i) ToHook{}.rect(0.00005f * static_cast<float>(i), 0, 0.0001f, 0.1f, 0xFFFFFFFF); };
        const auto fill = [&](int count) { one.run([&] { overlay::directBegin(), rects(count), overlay::directEnd(); }); };
        fill(16'384);
        check("a list that is just full is no news", said("is full") == 0);
        fill(16'385), fill(20'000);
        check("a list of a thread that is too long is told once", said("overlay: a direct list is full, 1 items are left out") == 1 && said("is full") == 1);
        tick([&] { overlay::directBegin(), rects(17'000), overlay::directEnd(), rects(20'000); });
        tick([&] { rects(17'000); });
        check("that of a tick, too", said("overlay: the list of a tick is full, 3616 items are left out") == 1 && said("is full") == 2);
        fill(0);
        overlay::directBegin(), overlay::directEnd();
    }

    // ---- notifications, and the end of the plugins ----
    overlay::textFilter(nullptr);
    tick();
    waitFor([] { return !visible(); });
    overlay::notify("Saved"), overlay::notifyPlace(3);
    tick();
    Sleep(150);
    tick();
    check("a notification alone shows the window", waitFor(visible) >= 0);
    {
        const std::lock_guard<std::mutex> hold(g_seenLock);
        long long left = 0, right = 0;
        for (int row = 0; row < g_seen.picture.h; ++row)
            for (int column = 0; column < g_seen.picture.w; ++column) (column < g_seen.picture.w / 2 ? left : right) += g_seen.picture.at(column, row) != 0;
        check("at its place on the right", right > 100 && !left, number(static_cast<double>(right)));
    }
    overlay::mouseMode(1);
    overlay::textFilter([](const char*) -> const char* { return ++*counter, nullptr; });
    waitFor([] { return overlay::pointerFreed(); });
    filtered = 0;
    overlay::beginTick();
    page(ToHook{}, 1, picture);
    filtered = 0;
    overlay::resetAfterPlugin();
    ToHook{}.rect(0.1f, 0.1f, 0.1f, 0.1f, 0xFFFFFFFF);
    ToHook{}.text("after", 0.3f, 0.3f, 0.05f, 0xFFFFFFFF, 0);
    ToHook{}.picture(picture, 0.5f, 0.5f, 0.1f, 0.1f);
    overlay::endTick();
    matches("the plugins are gone: their list, their filter and their pictures, too", [](ToList to) { to.rect(0.1f, 0.1f, 0.1f, 0.1f, 0xFFFFFFFF), to.text("after", 0.3f, 0.3f, 0.05f, 0xFFFFFFFF, 0); });
    check("nobody is asked for texts any more", filtered == 0);
    check("their wish for the pointer is taken back", waitFor([] { return !overlay::pointerFreed(); }) >= 0);
    check("their pictures cannot be filled any more, the next number is a new one", !overlay::textureUpdate(picture, blue.px.data(), blue.w, blue.h) && overlay::textureBitmap() == picture + 1);
    check("the last notification runs out, and all is hidden", waitFor([] { return tick(), Sleep(20), !visible(); }, 8000) >= 0);

    // ---- time ----
    double fill = 1e9;
    for (int i = 0; i < 60; ++i) {
        const double from = msNow();
        overlay::beginTick();
        for (int k = 0; k < 2260; ++k) ToHook{}.rect(0.0004f * static_cast<float>(k), 0.1f, 0.0004f, 0.5f, 0x336699FFu + static_cast<uint32_t>(i << 8));
        for (int k = 0; k < 140; ++k) ToHook{}.text("A row of the menu", 0.1f, 0.007f * static_cast<float>(k), 0.02f, 0xFFFFFFFF, 0);
        overlay::endTick();
        fill = std::min(fill, msNow() - from);
        Sleep(3);
    }
    std::printf("      2,400 items filled and handed over: %.2f ms\n", fill);
    check("2,400 items within half a millisecond", !g_times || fill < 0.5, number(fill));
}

// ---- the desktop of its own --------------------------------------------------------------------------------------------------------------

static std::string plain(const wchar_t* ascii) {
    std::string all;
    for (; *ascii; ++ascii) all += static_cast<char>(*ascii);
    return all;
}

static bool runThere(const wchar_t* desktop, const std::wstring& arguments, DWORD& code) {
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring line = L"\"" + std::wstring(self) + L"\" " + arguments, there = desktop;
    STARTUPINFOW s{};
    s.cb = sizeof s, s.lpDesktop = there.data(), s.dwFlags = STARTF_USESTDHANDLES;
    const HANDLE me = GetCurrentProcess();
    DuplicateHandle(me, GetStdHandle(STD_OUTPUT_HANDLE), me, &s.hStdOutput, 0, TRUE, DUPLICATE_SAME_ACCESS);
    s.hStdError = s.hStdOutput;
    PROCESS_INFORMATION p{};
    std::fflush(stdout);
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &s, &p)) return false;
    if (WaitForSingleObject(p.hProcess, 200'000) != WAIT_OBJECT_0) TerminateProcess(p.hProcess, 99);
    WaitForSingleObject(p.hProcess, INFINITE);
    GetExitCodeProcess(p.hProcess, &code);
    CloseHandle(p.hProcess), CloseHandle(p.hThread), CloseHandle(s.hStdOutput);
    return true;
}

// Issue 16: a layer that gives its picture to the first visible window of the process finds ours, for ours lies on top. So ours is hidden there.
static HWND firstVisible() {
    HWND found = nullptr;
    EnumWindows([](HWND w, LPARAM to) -> BOOL {
        DWORD process = 0;
        GetWindowThreadProcessId(w, &process);
        if (process != GetCurrentProcessId() || !IsWindowVisible(w)) return TRUE;
        *reinterpret_cast<HWND*>(to) = w;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&found));
    return found;
}
static void firstWindowRules() {
    const auto waits = [](const wchar_t* program) { return vhlayers::windowWaits(vhlayers::byProgram(program)); };
    check("first window: VIctory, Bogdy, in any letters", waits(L"victory-amd.exe") && waits(L"VICTORY.EXE") && waits(L"bogdy.exe") && waits(L"yotikz.exe"));
    check("first window: not VODKA, Tequila or the NVIDIA one", !waits(L"vodka.exe") && !waits(L"tequila.exe") && !waits(L"bogdy-engine.exe"));
    check("first window: careful where nobody knows", waits(L"larp.exe") && waits(L"darner.exe") && waits(L"new.exe") && waits(L""));
    // Far off the screen and never active: nobody sees them.
    const HWND game = CreateWindowExW(WS_EX_NOACTIVATE, L"Static", L"game", WS_POPUP, -31000, -31000, 640, 360, nullptr, nullptr, nullptr, nullptr);
    const HWND mine = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_TRANSPARENT, L"Static", L"ours", WS_POPUP, -31000, -31000, 640, 360, game, nullptr, nullptr, nullptr);
    constexpr UINT kShow = SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE;
    SetWindowPos(game, nullptr, 0, 0, 0, 0, kShow | SWP_NOZORDER);
    check("first window: the game's, while ours is hidden", game && firstVisible() == game);
    SetWindowPos(mine, HWND_TOPMOST, 0, 0, 0, 0, kShow | SWP_NOOWNERZORDER);
    check("first window: ours, once it is shown: the reason for the rule", mine && firstVisible() == mine);
    DestroyWindow(mine), DestroyWindow(game);
}

int wmain(int argc, wchar_t** argv) {
    bool here = false;
    for (int i = 1; i < argc; ++i) {
        here |= !wcscmp(argv[i], L"--here");
        g_wine |= !wcscmp(argv[i], L"--wine") || !wcscmp(argv[i], L"--missing");
        g_full |= !wcscmp(argv[i], L"--full");
        g_missing |= !wcscmp(argv[i], L"--missing");
        g_fault |= !wcscmp(argv[i], L"--fault");
        g_times |= !wcscmp(argv[i], L"--times");
    }
    if (here) {
        windowCases();
        const int result = vtest::finish(g_fault ? "windowtest --fault" : g_missing ? "windowtest --missing" : g_wine ? "windowtest --wine" : g_full ? "windowtest --full" : "windowtest --here");
        if (result)
            for (const std::string& l : g_lines) std::printf("log   %s\n", l.c_str());
        std::fflush(stdout);
        TerminateProcess(GetCurrentProcess(), static_cast<UINT>(result));  // the overlay's thread runs for ever, as in the game
    }
    scheduleRules();
    ownerRules();
    statisticsRules();
    staysRules();
    directRules();
    firstWindowRules();
    const std::wstring name = L"vinco-windowtest-" + std::to_wstring(GetCurrentProcessId());
    const HDESK desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (check("a desktop of its own", desktop != nullptr, number(GetLastError()))) {
        for (std::wstring arguments : {L"--here", L"--here --wine", L"--here --full", L"--here --missing", L"--here --fault"}) {
            DWORD code = 99;
            if (g_times) arguments += L" --times";
            const bool ran = runThere(name.c_str(), arguments, code);
            check("the cases with windows: " + plain(arguments.c_str()), ran && code == 0, number(code));
        }
        CloseDesktop(desktop);
    }
    return vtest::finish("windowtest");
}
