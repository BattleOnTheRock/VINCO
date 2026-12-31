// One thread paints and owns the window. The tick thread and the threads of plugins only fill lists and wake it; it never waits for them, and
// they never wait for it.
#include "overlay.h"

#include <process.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <iterator>
#include <new>
#include <utility>

#include "crash.h"
#include "damage.h"
#include "drawing.h"
#include "guard_start.h"
#include "inner.h"
#include "layers_known.h"
#include "log.h"
#include "notices.h"
#include "painter.h"
#include "pictures.h"
#include "pointer.h"
#include "ticks.h"

namespace vinco::overlay {

long (*endOfPass)(void* with, long result) = nullptr;

// ---- when our window is shown and painted ------------------------------------------------------------------------------------------------

Schedule::Plan Schedule::round(const Seen& seen, int64_t now) {
    if (seen.refresh > 0) refresh_ = std::clamp(seen.refresh, kFastScreen, kSlowScreen);
    news_ |= seen.news;
    lost_ |= seen.lost;
    const bool first = !shown_;
    Plan plan;
    plan.show = shown_ = seen.items && (seen.inFront || seen.stays) && seen.owner && seen.width > 0 && seen.height > 0;
    if (!shown_) return plan;

    plan.move = placed_ && (seen.left != left_ || seen.top != top_);
    left_ = seen.left, top_ = seen.top, placed_ = true;
    nowWidth_ = seen.width, nowHeight_ = seen.height;
    lost_ |= nowWidth_ != width_ || nowHeight_ != height_;
    if (now < notBefore_) return plan;
    if (lost_) plan.paint = Paint::everything;
    else if (news_ && (first || now >= due_)) plan.paint = Paint::changes;
    return plan;
}

// Between two pictures lies twice what one costs, so painting never takes more than half of a processor core. One that was slower than the
// others counts at once, one that was faster only bit by bit.
void Schedule::painted(int64_t began, int64_t ended) {
    const int64_t cost = std::max<int64_t>(0, ended - began);
    cost_ = cost_ ? cost_ + (cost - cost_) / 5 : cost;
    between_ = std::clamp(2 * std::max(cost_, cost), refresh_, kMostBetween);
    due_ = began + between_;
    width_ = nowWidth_, height_ = nowHeight_;
    news_ = lost_ = false;
}

void Schedule::same() { news_ = false; }

void Schedule::failed(int64_t notBefore, bool lost) {
    news_ = true;
    lost_ |= lost;
    notBefore_ = notBefore;
}

int64_t Schedule::wait(int64_t now) const {
    if (!shown_) return kIdle;
    int64_t until = now + kShown;
    if (lost_ || news_) until = std::min(until, std::max(lost_ ? now : due_, notBefore_));
    return std::max<int64_t>(0, until - now);
}

// ---- which window is the game's ----------------------------------------------------------------------------------------------------------

bool OwnerChoice::look(uint64_t now, State state, const Window* found, size_t count) {
    looked_ = now;
    if (state == State::minimised) return false;
    const Window *best = nullptr, *own = nullptr;
    for (size_t i = 0; i < count; ++i) {
        if (found[i].area > 0 && (!best || found[i].area > best->area)) best = &found[i];
        if (found[i].handle == owner_) own = &found[i];
    }
    HWND next = owner_;
    if (state == State::good) {
        if (best && own && best != own && best->area * 4 >= own->area * 5) next = best->handle;
    } else if (best) next = best->handle;
    else if (state == State::gone) next = nullptr;
    return std::exchange(owner_, next) != next;
}

// ---- lists of threads that draw without a tick -------------------------------------------------------------------------------------------

DirectLists::Slot* DirectLists::own(DWORD thread) {
    for (Slot& s : slots_)
        if (s.thread == thread) return &s;
    return nullptr;
}

DirectLists::Slot* DirectLists::take(DWORD thread, uint64_t now) {
    for (int choice = 0; choice < 3; ++choice)
        for (Slot& s : slots_) {
            // a free one, else one whose thread shows nothing, else one whose thread has ended
            if (choice == 0 ? s.thread != 0 : choice == 1 ? s.open || there(s, now) : !ended(s)) continue;
            if (s.alive) CloseHandle(s.alive);
            s.thread = thread, s.alive = OpenThread(SYNCHRONIZE, FALSE, thread);
            s.open = s.dropped = s.wants = s.stays = false, s.renewed = 0;
            return &s;
        }
    return nullptr;
}

List* DirectLists::begin(uint64_t now) {
    const DWORD me = GetCurrentThreadId();
    const std::lock_guard<std::mutex> hold(lock_);
    Slot* s = own(me);
    if (s && ended(*s)) {  // the number was used again by Windows
        CloseHandle(s->alive);
        s->alive = OpenThread(SYNCHRONIZE, FALSE, me);
    }
    if (!s) s = take(me, now);
    if (!s) return nullptr;
    s->open = true, s->dropped = s->wants = false;
    return &s->lists.begin();
}

void DirectLists::stay() {
    const std::lock_guard<std::mutex> hold(lock_);
    if (Slot* s = own(GetCurrentThreadId()); s && s->open) s->wants = true;
}

bool DirectLists::end(uint64_t now, uint64_t stamp) {
    now = std::max<uint64_t>(now, 1);
    Slot* s;
    {
        const std::lock_guard<std::mutex> hold(lock_);
        s = own(GetCurrentThreadId());
        if (!s || !s->open) return false;
    }
    // Open, so nobody else takes this place: comparing two lists needs no lock.
    List& list = s->lists.filling();
    const bool empty = list.empty();
    list.handedAt = stamp;
    bool changed = !empty && s->lists.hand();
    const std::lock_guard<std::mutex> hold(lock_);
    s->open = false;
    if (std::exchange(s->dropped, false)) return false;
    const bool was = there(*s, now);
    s->renewed = empty ? 0 : now;
    if (std::exchange(s->stays, !empty && s->wants) != s->stays) changed = true;
    if (empty) return was;
    if (!was) s->order = ++orders_, changed = true;
    return changed;
}

void DirectLists::dropAll() {
    const std::lock_guard<std::mutex> hold(lock_);
    for (Slot& s : slots_) {
        s.renewed = 0, s.dropped = s.open;
        if (ended(s)) CloseHandle(s.alive), s.alive = nullptr, s.thread = 0, s.open = false;  // it went with its plugin
    }
}

bool DirectLists::look(uint64_t now) {
    before_.swap(shown_);
    shown_.clear();
    until_ = ~0ull;
    stays_ = false;
    {
        const std::lock_guard<std::mutex> hold(lock_);
        for (int i = 0; i < kMost; ++i)
            if (there(slots_[i], now)) shown_.push_back(i), until_ = std::min(until_, slots_[i].renewed + kLasts), stays_ |= slots_[i].stays;
        std::sort(shown_.begin(), shown_.end(), [this](int a, int b) { return slots_[a].order < slots_[b].order; });
    }
    bool news = shown_ != before_;
    for (const int i : shown_) news |= slots_[i].lists.take();
    return news;
}

// ---- the line for the log ----------------------------------------------------------------------------------------------------------------

void Statistics::painted(int64_t now, double share, int64_t paint, int64_t handOver, int64_t delay) {
    if (!count_) since_ = now;
    ++count_;
    if (share < 1) ++parts_, share_ += share;
    paint_ += static_cast<double>(paint), paintMost_ = std::max(paintMost_, static_cast<double>(paint));
    handOver_ += static_cast<double>(handOver);
    if (delay >= 0) ++lists_, delay_ += static_cast<double>(delay), delayMost_ = std::max(delayMost_, static_cast<double>(delay));
}

std::string Statistics::line(int64_t now, const Pictures& pictures, int width, int height, int64_t between) {
    if (!count_ || now - since_ < kEvery) return {};
    const double n = count_;
    const unsigned reads = pictures.reads - before_.reads, scales = pictures.scales - before_.scales;
    char text[640];
    std::snprintf(text, sizeof text,
                  "overlay: %u repaints in %.1f s, %u of them only areas (%.1f %% of the window), painting %.2f ms on average and %.1f at most, handing over %.2f, "
                  "from a list to the screen %.1f ms on average and %.1f at most, %u pictures read (%.1f ms each), %u brought to size (%.1f ms each), "
                  "window %d x %d, %.1f ms between two",
                  count_, static_cast<double>(now - since_) / 1e6, parts_, parts_ ? share_ / parts_ * 100 : 0.0, paint_ / n / 1000, paintMost_ / 1000, handOver_ / n / 1000,
                  lists_ ? delay_ / lists_ / 1000 : 0.0, delayMost_ / 1000, reads, reads ? (pictures.readMs - before_.readMs) / reads : 0.0, scales,
                  scales ? (pictures.scaleMs - before_.scaleMs) / scales : 0.0, width, height, static_cast<double>(between) / 1000);
    *this = {};
    before_ = pictures;
    return text;
}

namespace {

int64_t micros() {
    static const int64_t rate = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart / rate * 1'000'000 + t.QuadPart % rate * 1'000'000 / rate;
}
uint64_t millis() { return static_cast<uint64_t>(micros() / 1000); }

// ---- the units of a thread ---------------------------------------------------------------------------------------------------------------
// Windows tells each thread places and sizes in units of its own scale awareness. Since Windows 10 1607, therefore asked for by name.
struct Units {
    using Set = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    using Of = DPI_AWARENESS_CONTEXT(WINAPI*)(HWND);
    Set set;
    Of of;
    Units() {
        const HMODULE user = GetModuleHandleW(L"user32.dll");
        set = user ? reinterpret_cast<Set>(reinterpret_cast<void*>(GetProcAddress(user, "SetThreadDpiAwarenessContext"))) : nullptr;
        of = user ? reinterpret_cast<Of>(reinterpret_cast<void*>(GetProcAddress(user, "GetWindowDpiAwarenessContext"))) : nullptr;
    }
    // This thread in real pixels; the answer is what it had before, null: not possible here.
    DPI_AWARENESS_CONTEXT real() const {
        if (!set) return nullptr;
        const DPI_AWARENESS_CONTEXT was = set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        return was ? was : set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
    }
};
const Units& units() {
    static const Units u;
    return u;
}
class InUnits {  // as long as it lives
public:
    explicit InUnits(HWND window) {  // of this window; as before when there is none
        if (const DPI_AWARENESS_CONTEXT its = window && units().set && units().of ? units().of(window) : nullptr) was_ = units().set(its);
    }
    struct Pixels {};
    explicit InUnits(Pixels) : was_(units().real()) {}
    ~InUnits() { if (was_) units().set(was_); }
    InUnits(const InUnits&) = delete;
    InUnits& operator=(const InUnits&) = delete;

private:
    DPI_AWARENESS_CONTEXT was_ = nullptr;
};

// ---- the desktop, for the rules of the pointer -------------------------------------------------------------------------------------------

HCURSOR arrow() { return LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)); }  // IDC_ARROW

struct Desktop final : PointerDesktop {
    bool visible() override;
    bool drawn() override;
    void countShown(bool up) override { input::real::show(up); }
    bool clipped(PointerArea& clip) override;
    void clip(const PointerArea* clip) override;
    GameClip gameClip() override { return input::clipWish(); }
    int gameWish() override { return input::pointerWish(); }
    bool gameArea(PointerArea& area) override;
    void takeMouse(bool on) override;
    bool arrowMissing() override;
    void setArrow() override { SetCursor(arrow()); }
    void nudge() override;
    bool drawnOverGame() override;
    void clearShape() override;
    void focusToGame() override;
};

// ---- what the threads share --------------------------------------------------------------------------------------------------------------

void wake();

struct State {
    static PictureOptions pictureOptions();
    Source script;
    DirectLists direct;
    Stays stays;  // the tick thread only
    Notices notices;
    Pictures pictures{pictureOptions()};
    Desktop desktop;
    Pointer pointer{desktop};
    const HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::atomic<VincoTextFn> filter{nullptr};
    std::atomic<HWND> game{nullptr}, window{nullptr};
    std::atomic<DWORD> thread{0};
    std::atomic<uint64_t> size{0};     // of the game's client area: width << 32 | height
    std::atomic<bool> pixels{false};   // a picture is ready or was filled anew
    std::atomic<bool> sharp{false};    // wished
    std::atomic<bool> inFront{false};  // as the overlay thread saw it last
    std::atomic<bool> started{false}, toldOutside{false}, toldNinth{false}, toldFull{false}, toldDirectFull{false};
    std::atomic<bool> hasPainted{false};                 // or never will
};
// Kept for ever: other threads may still be in here while the process ends.
State& g = *new State;

void wake() { SetEvent(g.event); }

PictureOptions State::pictureOptions() {
    PictureOptions o;
    o.say = sayText;
    o.wake = [](void*) { g.pixels = true, wake(); };
    return o;
}

bool lookInFront() {
    const HWND front = GetForegroundWindow();
    if (!front) return underWine();
    DWORD process = 0;
    GetWindowThreadProcessId(front, &process);
    return process == GetCurrentProcessId();  // whichever window: under Wine a click may give ours the focus
}

bool Desktop::visible() {
    CURSORINFO c{sizeof c, 0, nullptr, {}};
    return !GetCursorInfo(&c) || (c.flags & (CURSOR_SHOWING | CURSOR_SUPPRESSED));  // suppressed: by a finger on the screen, no counter helps
}
bool Desktop::drawn() {
    CURSORINFO c{sizeof c, 0, nullptr, {}};
    return GetCursorInfo(&c) && (c.flags & CURSOR_SHOWING) && c.hCursor;
}
bool Desktop::clipped(PointerArea& clip) {
    const InUnits game(g.game);
    RECT r;
    if (!GetClipCursor(&r)) return false;
    // Without a clip Windows tells the whole desktop. Two units of room, because both are rounded.
    const int left = GetSystemMetrics(SM_XVIRTUALSCREEN), top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    if (r.left <= left + 2 && r.top <= top + 2 && r.right >= left + GetSystemMetrics(SM_CXVIRTUALSCREEN) - 2 && r.bottom >= top + GetSystemMetrics(SM_CYVIRTUALSCREEN) - 2) return false;
    clip = {r.left, r.top, r.right, r.bottom};
    return true;
}
void Desktop::clip(const PointerArea* clip) {
    if (!clip) {
        input::real::clip(nullptr);
        return;
    }
    const InUnits game(g.game);
    const RECT r{clip->left, clip->top, clip->right, clip->bottom};
    input::real::clip(&r);
}
bool Desktop::gameArea(PointerArea& area) {
    const HWND game = g.game;
    const InUnits its(game);
    RECT r;
    POINT at{0, 0};
    if (!game || IsIconic(game) || !GetClientRect(game, &r) || r.right <= 0 || r.bottom <= 0 || !ClientToScreen(game, &at)) return false;
    area = {at.x, at.y, at.x + r.right, at.y + r.bottom};
    return true;
}
void Desktop::takeMouse(bool on) {
    const HWND window = g.window;
    if (!window) return;
    const LONG_PTR is = GetWindowLongPtrW(window, GWL_EXSTYLE), wanted = on ? is & ~static_cast<LONG_PTR>(WS_EX_TRANSPARENT) : is | WS_EX_TRANSPARENT;
    if (is != wanted) SetWindowLongPtrW(window, GWL_EXSTYLE, wanted);
}
bool Desktop::arrowMissing() {
    CURSORINFO c{sizeof c, 0, nullptr, {}};
    if (!GetCursorInfo(&c) || !(c.flags & CURSOR_SHOWING) || c.hCursor) return false;
    const HWND window = g.window;
    return window && WindowFromPoint(c.ptScreenPos) == window;
}
void Desktop::nudge() {
    const InUnits pixels{InUnits::Pixels{}};  // in coarser units the way back would end beside the start
    POINT p;
    if (!input::real::pointerAt(&p)) return;
    const int right = GetSystemMetrics(SM_XVIRTUALSCREEN) + GetSystemMetrics(SM_CXVIRTUALSCREEN) - 1;
    input::real::moveTo(p.x < right ? p.x + 1 : p.x - 1, p.y);
    input::real::moveTo(p.x, p.y);
}
bool Desktop::drawnOverGame() {
    const HWND game = g.game;
    CURSORINFO c{sizeof c, 0, nullptr, {}};
    if (!game || GetForegroundWindow() != game || !GetCursorInfo(&c) || !(c.flags & CURSOR_SHOWING) || !c.hCursor) return false;
    RECT r;
    POINT p = c.ptScreenPos;
    const HWND under = WindowFromPoint(p);
    return under && GetAncestor(under, GA_ROOT) == game && GetClientRect(game, &r) && ScreenToClient(game, &p) && PtInRect(&r, p);
}
void Desktop::clearShape() {
    const DWORD game = g.game ? GetWindowThreadProcessId(g.game, nullptr) : 0, me = GetCurrentThreadId();
    if (!game || game == me) return;
    AttachThreadInput(me, game, TRUE);
    SetCursor(nullptr);
    AttachThreadInput(me, game, FALSE);
}
void Desktop::focusToGame() {
    const HWND game = g.game, window = g.window;
    if (underWine() && game && window && GetForegroundWindow() == window) SetForegroundWindow(game);
}

// ---- our window --------------------------------------------------------------------------------------------------------------------------

bool g_lookAgain = false;  // a message says that something has changed. Overlay thread only

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    // Buttons and movement end here: Windows would make a command for all programs out of the side buttons ("back" in a browser).
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST && message != WM_MOUSEWHEEL) return 0;
    switch (message) {
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_SETCURSOR:  // the layer hides the pointer by an empty shape, so without one of ours the player sees none
            if (!g.pointer.freed()) break;
            SetCursor(arrow());
            return TRUE;
        case WM_MOUSEWHEEL: g.pointer.addWheel(GET_WHEEL_DELTA_WPARAM(w)); return 0;
        case WM_SHOWWINDOW:
            g_lookAgain = true;
            if (l == SW_PARENTOPENING) return 0;  // the game's window is back from the task bar. We show ours ourselves, with a new picture
            break;
        case WM_CLOSE:  // only under Wine, where our window can have the focus: Alt+F4 means the game
            if (g.game) PostMessageW(g.game, WM_CLOSE, 0, 0);
            return 0;
        case WM_DPICHANGED: return 0;  // our size follows the game's window, not a suggestion
        case WM_DISPLAYCHANGE: g_lookAgain = true; break;
        case WM_NCDESTROY:  // it goes with its owner, too
            g.window = nullptr;
            g_lookAgain = true;
            break;
        default: break;
    }
    return DefWindowProcW(window, message, w, l);
}

// On top of all, never active, and without a question to the game's window. ShowWindow() would put that one into its place in the order of the
// windows as well and so wait for its thread, which answers nobody for seconds while the game loads. Topmost is said each time: when the
// game's window gives that up, Windows takes it from ours, too, and a game that rises without its owned windows would else hide ours.
void showOnTop(HWND window) {
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER);
}

// Another program is in front and a page stays: ours lies right over the game's window then and no longer on top of all, so the player's
// other windows are over it. Said again only when somebody has come in between.
void showBehind(HWND window, HWND game) {
    HWND over = GetWindow(game, GW_HWNDPREV);
    const auto onTop = [](HWND w) { return (GetWindowLongPtrW(w, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0; };
    if (over == window && IsWindowVisible(window) && onTop(window) == onTop(game)) return;
    if (over == window) over = GetWindow(window, GW_HWNDPREV);
    if (!over || (onTop(over) && !onTop(game))) over = HWND_NOTOPMOST;  // nothing but such windows is over the game
    SetWindowPos(window, over, 0, 0, 0, 0, SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER);
}

// The picture as Windows wants it: a bitmap in a device context, rows as in the painter's picture.
class Board {
public:
    ~Board() { drop(); }
    bool holds(int w, int h) const { return bits_ && w == w_ && h == h_; }
    DWORD make(int w, int h) {  // 0, or the error number
        drop();
        BITMAPINFO b{};
        b.bmiHeader.biSize = sizeof b.bmiHeader;
        row_ = static_cast<size_t>((w + Painter::kRowStep - 1) / Painter::kRowStep) * Painter::kRowStep;
        b.bmiHeader.biWidth = static_cast<LONG>(row_), b.bmiHeader.biHeight = -h;
        b.bmiHeader.biPlanes = 1, b.bmiHeader.biBitCount = 32, b.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        dib_ = CreateDIBSection(nullptr, &b, DIB_RGB_COLORS, &bits, nullptr, 0);
        const DWORD error = dib_ && bits ? 0 : GetLastError();
        if (dib_ && bits) dc_ = CreateCompatibleDC(nullptr);
        if (!dc_) {
            const DWORD noDc = error ? error : GetLastError();
            drop();
            return noDc ? noDc : ERROR_NOT_ENOUGH_MEMORY;
        }
        before_ = SelectObject(dc_, dib_);
        bits_ = static_cast<uint32_t*>(bits), w_ = w, h_ = h;
        return 0;
    }
    bool copy(Painter& painter, const std::vector<Area>& areas) {
        const Painter::View from = painter.view();
        if (!from.pixels() || from.row() != row_) return false;
        GdiFlush();
        for (const Area& a : areas)
            for (int y = a.top; y < a.bottom; ++y)
                std::memcpy(bits_ + static_cast<size_t>(y) * row_ + a.left, from.pixels() + static_cast<size_t>(y) * row_ + a.left, static_cast<size_t>(a.right - a.left) * 4);
        return true;
    }
    // Null: all of it. The answer is 0 or the error number, which is only true right after the call.
    DWORD handOver(HWND window, int left, int top, const RECT* changed) const {
        POINT to{left, top}, from{0, 0};
        SIZE size{w_, h_};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UPDATELAYEREDWINDOWINFO u{sizeof u, nullptr, &to, &size, dc_, &from, 0, &blend, ULW_ALPHA, changed};
        if (UpdateLayeredWindowIndirect(window, &u)) return 0;
        const DWORD error = GetLastError();
        return error ? error : ERROR_GEN_FAILURE;
    }

private:
    void drop() {
        if (dc_) SelectObject(dc_, before_), DeleteDC(dc_);
        if (dib_) DeleteObject(dib_);
        dc_ = nullptr, dib_ = nullptr, before_ = nullptr, bits_ = nullptr, w_ = h_ = 0;
    }
    HDC dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ before_ = nullptr;
    uint32_t* bits_ = nullptr;
    size_t row_ = 0;
    int w_ = 0, h_ = 0;
};

class Told {  // each error number once
public:
    bool first(DWORD code) {
        if (std::find(codes_.begin(), codes_.end(), code) != codes_.end()) return false;
        codes_.push_back(code);
        return true;
    }
private:
    std::vector<DWORD> codes_;
};

// ---- the thread --------------------------------------------------------------------------------------------------------------------------

class Screen {
public:
    void run();

private:
    bool open();
    int64_t round();                       // microseconds until the next one
    void rest(int64_t time);
    static void pump();
    void findOwner(uint64_t now);
    void lookAtOwner(Schedule::Seen& seen);
    int64_t refreshTime(uint64_t now);
    void switchSharp(uint64_t now);
    void makeWindow(const Schedule::Seen& seen, int64_t now);
    void dropWindow(uint64_t now);
    void paint(const Schedule::Seen& seen, Schedule::Paint what, int64_t now);
    bool give(const Schedule::Seen& seen, const std::vector<Area>& areas, int64_t now);
    int64_t keep();

    Painter painter_;
    Damage damage_;
    Schedule schedule_;
    OwnerChoice choice_;
    Statistics statistics_;
    Board board_;
    std::vector<Layer> now_, shown_;       // what is to stand on the window, and what the painter's picture holds
    std::vector<OwnerChoice::Window> found_;
    std::vector<Area> all_;
    HANDLE timer_ = nullptr;
    HMODULE module_ = nullptr;             // the DLL this code lies in
    HMONITOR monitor_ = nullptr;
    uint64_t monitorAsked_ = 0;
    int64_t refresh_ = 0;
    bool fullRepaint_ = false;             // the switch for finding faults
    bool behind_ = false;                 // it lies under other programs, see showBehind
    bool lost_ = false, whole_ = false;    // whole_: the next hand-over names no area
    bool wholeOnly_ = false;               // Windows refused a part once
    bool wineAgain_ = false;               // the first picture of this window went out, another whole one has to follow
    int refused_ = 0;
    int64_t windowNotBefore_ = 0, visibleSince_ = 0;
    uint64_t stamps_[1 + DirectLists::kMost] = {};  // of the lists that are on the screen
    bool sharp_ = false, toldSharp_ = false, toldMemory_ = false;
    DPI_AWARENESS_CONTEXT plain_ = nullptr;
    Told toldWindow_, toldBoard_, toldHand_;
};

// Windows loads some of what a picture needs only when the first one is painted. While a plugin hangs in its DllMain nothing can be loaded, so there
// would be no picture any more, not even the notice about that plugin. So the first one is painted before all plugins, for nobody.
void paintForNobody() {
    static constexpr float kEdges[] = {0.1f, 0.1f, 0.9f, 0.2f, 0.5f, 0.9f};
    List list;
    list.rect(0, 0, 1, 1, 0x10141CE6u);
    list.blend(kEdges, 3, 0xFF0000FFu, 0x0000FF80u, 0, 0, 1, 1);
    for (const int family : {0, 1}) list.text(u8"Ag \u00D8", 0.1f, 0.1f, 0.3f, 0xFFFFFFFFu, 0, family);
    list.name(u8"Ag \u00D8", 0.5f, 0.5f, 0.3f, 0xFFFFFFFFu, 0x000000FFu, 30, 700, 0);
    Layer layer;
    layer.list = &list;
    PainterOptions options;
    options.say = [](const char*) {};  // the real one says what is wrong
    Painter painter;
    if (painter.open(options) && painter.size(64, 64) && painter.paint(&layer, 1)) painter.view();
}

void Screen::run() {
    const bool opened = open();
    if (opened) paintForNobody();
    g.hasPainted = true;
    if (!opened) return;
    for (;;) {
        pump();
        int64_t wait;
        try {
            wait = round();
        } catch (const std::bad_alloc&) {
            if (!std::exchange(toldMemory_, true)) say("overlay: no memory for the picture, trying again");
            wait = 1'000'000;
        }
        rest(wait);
    }
}

bool Screen::open() {
    PainterOptions options;
    if (underWine()) {
        // With a dxgi.dll that lacks this function Direct2D ends the whole process there. Never asked for on Windows: beside the game may
        // lie a stand-in of that name.
        const HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
        if (!dxgi || !GetProcAddress(dxgi, "DXGID3D10CreateDevice")) {
            say("overlay: the dxgi.dll of this Wine cannot carry Direct2D (no DXGID3D10CreateDevice): the plain painter is used");
            options.target = 3;
        }
    }
    if (GetFileAttributesW((homeFolder() + L"\\VINCO_PlainPainter.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        options.target = 3;
        say("overlay: VINCO_PlainPainter.txt is there, the plain painter is used");
    }
    options.say = sayText;
    options.endOfPass = endOfPass;
    if (!painter_.open(options)) return false;  // the painter has said why
    if (GetFileAttributesW((homeFolder() + L"\\VINCO_FullRepaint.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        fullRepaint_ = true;
        say("overlay: VINCO_FullRepaint.txt is there, every repaint paints everything");
    }
    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);  // null on an old Windows

    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&windowProc), &module_);
    WNDCLASSEXW c{};
    c.cbSize = sizeof c, c.lpfnWndProc = windowProc, c.hInstance = module_, c.lpszClassName = kWindowClass;
    RegisterClassExW(&c);  // when this fails, making the window says so
    return true;
}

void Screen::pump() {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
}

// Ends on our event, when the time is over, or when a message says that something has changed. Other messages, such as the question for the
// shape of the pointer, are answered at once and the rest goes on.
void Screen::rest(int64_t time) {
    g_lookAgain = false;  // what our own calls have caused is known
    const int64_t until = micros() + time;
    for (int64_t left = time; left > 0; left = until - micros()) {
        HANDLE handles[2];
        DWORD count = 0, ms = static_cast<DWORD>((left + 999) / 1000);
        if (g.event) handles[count++] = g.event;
        const DWORD event = count;  // 0 without an event: then no handle is ours
        LARGE_INTEGER due;
        due.QuadPart = -left * 10;
        if (timer_ && left <= Schedule::kShown && SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE)) handles[count++] = timer_, ms += 20;
        const DWORD ended = MsgWaitForMultipleObjectsEx(count, handles, ms, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (ended == WAIT_FAILED) Sleep(std::min<DWORD>(ms, 10));
        else if (ended == WAIT_OBJECT_0 && event) return;
        else if (ended == WAIT_OBJECT_0 + count) {
            pump();
            if (g_lookAgain) return;
        }
    }
}

OwnerChoice::State stateOf(HWND window) {
    DWORD process = 0;
    if (!window || !GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId()) return OwnerChoice::State::gone;
    return !IsWindowVisible(window) ? OwnerChoice::State::hidden : IsIconic(window) ? OwnerChoice::State::minimised : OwnerChoice::State::good;
}

BOOL CALLBACK noteWindow(HWND window, LPARAM to) {
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || window == GetConsoleWindow()) return TRUE;
    wchar_t name[64] = L"";
    GetClassNameW(window, name, static_cast<int>(std::size(name)));
    if (!wcscmp(name, kWindowClass) || !wcscmp(name, L"ConsoleWindowClass")) return TRUE;
    RECT r{};
    GetClientRect(window, &r);
    try {
        reinterpret_cast<std::vector<OwnerChoice::Window>*>(to)->push_back({window, int64_t{r.right} * r.bottom});
        return TRUE;
    } catch (const std::bad_alloc&) {
        return FALSE;
    }
}

// Some layers give their picture to the first visible window of this process they find, once, with the game's first picture. Ours lies on top,
// so it was taken when the start screen was up: the game drew into our window, and the player saw white (issue 16). There, and where nobody
// knows, ours stays hidden until the game's scripts run; by then the game has long had its picture in its own window. show=2 in the start
// screen's settings is the player's own wish to see it all the same.
bool tooEarly() {
    static const bool careful = [] {
        if (!vhlayers::windowWaits(vhlayers::found().known)) return false;
        const bool wished = startScreenWished() && !vhlayers::startNever(vhlayers::found().known);
        say(wished ? "overlay: the start screen is wished for on this layer: it is shown before the game runs" : "overlay: stays hidden on this layer until the game runs");
        return !wished;
    }();
    static bool runs = false;  // only the overlay's thread asks
    if (careful && !runs) runs = sinceLastTick() != 0;
    return careful && !runs;
}

void Screen::findOwner(uint64_t now) {
    const OwnerChoice::State state = stateOf(choice_.owner());
    if (state == OwnerChoice::State::gone && choice_.owner()) dropWindow(now);  // ours may have gone with it: the pointer has to go back all the same
    if (!choice_.due(now, state)) return;
    found_.clear();
    EnumWindows(noteWindow, reinterpret_cast<LPARAM>(&found_));
    if (!choice_.look(now, state, found_.data(), found_.size())) return;
    dropWindow(now);  // while the old one still is the game's: the pointer goes back in its units
    g.game = choice_.owner();
    monitor_ = nullptr;
    if (!choice_.owner()) return;
    wchar_t name[128] = L"";
    GetClassNameW(choice_.owner(), name, static_cast<int>(std::size(name)));
    char text[400];
    PlainText(text, sizeof text).add(name);
    say("overlay: lies over the window of class '%s'", text);
}

int64_t Screen::refreshTime(uint64_t now) {
    const HMONITOR monitor = MonitorFromWindow(choice_.owner(), MONITOR_DEFAULTTONEAREST);
    if (monitor == monitor_ && now - monitorAsked_ < 5000) return refresh_;
    monitor_ = monitor, monitorAsked_ = now, refresh_ = 0;
    MONITORINFOEXW about;
    about.cbSize = sizeof about;
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    if (GetMonitorInfoW(monitor, &about) && EnumDisplaySettingsW(about.szDevice, ENUM_CURRENT_SETTINGS, &mode) && mode.dmDisplayFrequency > 1)
        refresh_ = 1'000'000 / static_cast<int64_t>(mode.dmDisplayFrequency);
    return refresh_;
}

void Screen::lookAtOwner(Schedule::Seen& seen) {
    const HWND game = choice_.owner();
    RECT r{};
    POINT at{0, 0};
    seen.owner = stateOf(game) == OwnerChoice::State::good && GetClientRect(game, &r) && ClientToScreen(game, &at);
    if (!seen.owner) return;
    seen.left = at.x, seen.top = at.y, seen.width = r.right, seen.height = r.bottom;
    if (r.right > 0 && r.bottom > 0) g.size = static_cast<uint64_t>(r.right) << 32 | static_cast<uint32_t>(r.bottom);
}

void Screen::dropWindow(uint64_t now) {
    g.pointer.release(now);
    if (const HWND window = g.window) DestroyWindow(window);
    g.window = nullptr;
}

// Only this thread counts in real pixels then; Windows does not stretch its window any more. The game's threads are not touched.
void Screen::switchSharp(uint64_t now) {
    const bool wanted = g.sharp;
    if (wanted == sharp_) return;
    dropWindow(now);
    lost_ = true;
    if (!wanted) {
        units().set(plain_);
        sharp_ = false;
        return;
    }
    plain_ = units().real();
    sharp_ = plain_ != nullptr;
    if (sharp_) return;
    g.sharp = false;
    if (!std::exchange(toldSharp_, true)) say("overlay: sharp drawing is not possible on this Windows, the picture stays as it was");
}

void Screen::makeWindow(const Schedule::Seen& seen, int64_t now) {
    if (now < windowNotBefore_) return;
    g.pointer.release(static_cast<uint64_t>(now / 1000));  // an old window may have gone without us
    // Tool window and never activated: so the layer does not take it for the game's window. Neither may ever be taken off.
    const HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_TRANSPARENT, kWindowClass, kWindowTitle, WS_POPUP, seen.left, seen.top,
                                        seen.width, seen.height, choice_.owner(), nullptr, module_, nullptr);
    const DWORD error = window ? 0 : GetLastError();
    if (window) {
        g.window = window;
        lost_ = whole_ = true;
        wineAgain_ = underWine();
        refused_ = 0;
        return;
    }
    if (toldWindow_.first(error)) say("overlay: Windows makes no window for the picture (error %lu)%s", error, sharp_ ? ", sharp drawing is switched off" : "");
    if (sharp_) g.sharp = false;
    else windowNotBefore_ = now + 1'000'000;
}

// The lists of now stand in the painter's picture. The answer: when the oldest of the new ones was handed in, or could be shown if that was
// later. Below 0: none is new.
int64_t Screen::keep() {
    g.script.painted();
    for (const int i : g.direct.shown()) g.direct.lists(i).painted();
    shown_.swap(now_);
    now_.clear();  // lets go of the pictures of the state before
    int64_t since = -1;
    for (const Layer& layer : shown_) {
        uint64_t& last = stamps_[layer.source];
        if (layer.list->handedAt == last) continue;
        last = layer.list->handedAt;
        const int64_t from = std::max(static_cast<int64_t>(last), visibleSince_);
        since = since < 0 ? from : std::min(since, from);
    }
    return since;
}

void Screen::paint(const Schedule::Seen& seen, Schedule::Paint what, int64_t now) {
    const int w = seen.width, h = seen.height;
    now_.clear();
    if (!g.script.now().empty()) now_.push_back({0, &g.script.now(), {}});
    for (const int i : g.direct.shown()) now_.push_back({1 + i, &g.direct.lists(i).now(), {}});
    if (!painter_.size(w, h)) {
        schedule_.failed(now + 1'000'000, true);
        return;
    }
    g.pictures.plan(now_.data(), now_.size(), w, h);
    Change change = Change::everything;
    if (what == Schedule::Paint::changes && board_.holds(w, h)) change = damage_.find(shown_.data(), shown_.size(), now_.data(), now_.size(), w, h, painter_);
    if (fullRepaint_ && change == Change::areas) change = Change::everything;
    if (change == Change::nothing) {
        keep();
        if (!whole_) {
            schedule_.same();
            return;
        }
        if (give(seen, all_, now)) schedule_.same();
        return;
    }
    if (!board_.holds(w, h))
        if (const DWORD error = board_.make(w, h)) {
            if (toldBoard_.first(error)) say("overlay: no bitmap of %d x %d for the window (error %lu), trying again", w, h, error);
            schedule_.failed(now + 1'000'000, true);
            return;
        }
    const bool parts = change == Change::areas;
    const int64_t began = micros();
    if (!painter_.paint(now_.data(), now_.size(), parts ? damage_.areas().data() : nullptr, parts ? damage_.areas().size() : 0) || !board_.copy(painter_, painter_.painted())) {
        schedule_.failed(micros() + static_cast<int64_t>(painter_.pause()) * 1000, true);
        return;
    }
    const int64_t done = micros(), since = keep();
    if (!give(seen, painter_.painted(), now)) return;
    const int64_t ended = micros();
    double share = 0;
    for (const Area& a : painter_.painted()) share += static_cast<double>(a.right - a.left) * (a.bottom - a.top) / (static_cast<double>(w) * h);
    schedule_.painted(began, ended);
    statistics_.painted(ended, share, done - began, ended - done, since < 0 ? -1 : ended - since);
}

// One hand-over for all areas, so they appear together. False: refused, and told to the schedule.
bool Screen::give(const Schedule::Seen& seen, const std::vector<Area>& areas, int64_t now) {
    const HWND window = g.window;
    if (!window || !IsWindow(window)) {  // it went with its owner a moment ago
        whole_ = true;
        schedule_.failed(now, false);
        return false;
    }
    RECT around{seen.width, seen.height, 0, 0};
    for (const Area& a : areas)
        around = {std::min<LONG>(around.left, a.left), std::min<LONG>(around.top, a.top), std::max<LONG>(around.right, a.right), std::max<LONG>(around.bottom, a.bottom)};
    const bool all = around.left <= 0 && around.top <= 0 && around.right >= seen.width && around.bottom >= seen.height;
    const bool part = !whole_ && !wholeOnly_ && !all && !areas.empty();
    if (wineAgain_ && !IsWindowVisible(window)) showOnTop(window);  // its Wayland driver wants the window first
    DWORD error = board_.handOver(window, seen.left, seen.top, part ? &around : nullptr);
    if (error && part) {
        say("overlay: Windows does not take a part of the picture (error %lu), from now on always all of it", error);
        wholeOnly_ = true;
        error = board_.handOver(window, seen.left, seen.top, nullptr);
    }
    if (error) {
        if (toldHand_.first(error)) say("overlay: Windows does not take the picture (error %lu), trying again", error);
        whole_ = true;  // the bitmap is up to date, it only has to be handed over
        const bool anew = ++refused_ >= 3;
        if (anew) dropWindow(static_cast<uint64_t>(now / 1000)), windowNotBefore_ = now + 1'000'000;
        schedule_.failed(now + Schedule::kSlowScreen, false);
        return false;
    }
    refused_ = 0;
    whole_ = std::exchange(wineAgain_, false);  // and one more whole one there
    return true;
}

int64_t Screen::round() {
    const int64_t now = micros();
    const uint64_t ms = static_cast<uint64_t>(now / 1000);
    switchSharp(ms);
    findOwner(ms);

    Schedule::Seen seen;
    seen.news = g.script.take();
    seen.news |= g.direct.look(ms);
    seen.news |= g.pixels.exchange(false);
    seen.items = !painter_.dead() && !tooEarly() && (!g.script.now().empty() || !g.direct.shown().empty());
    seen.inFront = lookInFront();
    seen.stays = g.direct.stays() && !underWine();
    g.inFront = seen.inFront;
    lookAtOwner(seen);
    if (seen.owner) seen.refresh = refreshTime(ms);
    if (seen.items && (seen.inFront || seen.stays) && seen.owner && seen.width > 0 && seen.height > 0 && !g.window) makeWindow(seen, now);
    if (!g.window) seen.owner = false;
    seen.lost = std::exchange(lost_, false);
    const bool again = whole_;  // a hand-over is still owed
    seen.news |= again;

    const HWND window = g.window;
    const bool was = window && IsWindowVisible(window);
    const Schedule::Plan plan = schedule_.round(seen, now);
    if (!plan.show) {
        if (was) ShowWindow(window, SW_HIDE);
        visibleSince_ = 0;
        if (!seen.items && !shown_.empty() && seen.news) {
            // No list wants a picture any more: their memory may go. Pictures are painted again when they come back, all else is kept.
            g.pictures.plan(nullptr, 0, std::max(seen.width, 1), std::max(seen.height, 1));
            for (Layer& layer : shown_)
                for (Use& use : layer.uses) use.copy.reset();
        }
    } else {
        if (!visibleSince_) visibleSince_ = now;
        if (plan.move && plan.paint != Schedule::Paint::everything)  // else place and size change together with the picture
            SetWindowPos(window, nullptr, seen.left, seen.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
        if (plan.paint != Schedule::Paint::nothing) paint(seen, plan.paint, now);
        // Never with an old picture: only when the newest lists stand on it.
        if (g.window && !whole_ && !schedule_.owes()) {
            if (!seen.inFront) showBehind(window, choice_.owner()), behind_ = true;
            else if (!IsWindowVisible(window) || behind_) showOnTop(window), behind_ = false;
        }
    }

    const HWND still = g.window;
    const uint32_t pointer = g.pointer.round(millis(), still && IsWindowVisible(still), seen.inFront);
    const Pictures::Counts counts = g.pictures.counts();
    const uint64_t size = g.size;
    const std::string line = statistics_.line(micros(), {counts.reads, counts.scales, counts.readMs, counts.scaleMs}, static_cast<int>(size >> 32),
                                              static_cast<int>(size & 0xFFFFFFFF), schedule_.between());
    if (!line.empty()) sayText(line.c_str());

    int64_t wait = schedule_.wait(micros());
    if (pointer != Pointer::kNoHurry) wait = std::min(wait, static_cast<int64_t>(pointer) * 1000);
    if (plan.show) wait = std::min(wait, static_cast<int64_t>(g.direct.runsOut(millis())) * 1000);
    return wait;
}

// A fault while drawing must not end the game with the player's progress in it. Then there is no picture any more in this run.
void runScreen() {
    try {
        (new Screen)->run();  // kept for ever, like the thread
    } catch (const std::bad_alloc&) {
        say("overlay: no memory at the start: nothing will be drawn");
    }
}
void givePointerBack() {
    __try {
        g.pointer.release(millis());
        g.pointer.round(millis(), false, lookInFront());  // the game's clip
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}
void tellEnd(const Fault& fault) {
    char text[400];
    PlainText out(text, sizeof text);
    tellFault(fault, out);
    say("overlay: a fault while drawing, %s: nothing is drawn any more in this run", text);
}
unsigned __stdcall threadMain(void*) {
    g.thread = GetCurrentThreadId();
    Fault fault;
    __try {
        runScreen();
    } __except (keepFault(GetExceptionInformation(), &fault)) {
        afterFault(fault);
        tellEnd(fault);
        givePointerBack();
    }
    g.window = nullptr;  // Windows takes it away with the thread
    g.thread = 0;
    g.hasPainted = true;  // nobody waits for it any more
    return 0;
}

// ---- where the drawing calls of a thread go ----------------------------------------------------------------------------------------------

thread_local List* t_into = nullptr;
thread_local bool t_tick = false;    // between beginTick() and endTick()
thread_local bool t_direct = false;  // between directBegin() and directEnd(); t_into is null then when there was no room

List* into() {
    if (!t_into && !t_direct && !g.toldOutside.exchange(true)) say("overlay: something is drawn outside of a tick and of directBegin(). That is left out, told only once");
    return t_into;
}

// What found no room in a list is told once for the lists of the ticks and once for those of threads.
void tellFull(const List& list, const char* which, std::atomic<bool>& told) {
    if (list.dropped() && !told.exchange(true)) say("overlay: %s is full, %u items are left out, told only once", which, list.dropped());
}

struct ScriptCanvas final : Notices::Canvas {  // the cards have passed the filter already
    explicit ScriptCanvas(List& l) : list(l) {}
    void shape(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) override { list.blend(xy, count, from, to, x0, y0, x1, y1); }
    void text(const char* utf8, float x, float y, float size, uint32_t rgba) override { list.text(utf8, x, y, size, rgba, 0); }
    List& list;
};

}  // namespace

// ---- the core ----------------------------------------------------------------------------------------------------------------------------

HWND gameWindow() { return g.game.load(std::memory_order_relaxed); }
HWND ourWindow() { return g.window.load(std::memory_order_relaxed); }
bool pointerFreed() { return g.pointer.freed(); }
void addWheel(int turned) { g.pointer.addWheel(turned); }
DWORD threadId() { return g.thread.load(std::memory_order_relaxed); }

bool underWine() {
    static const bool wine = [] {
        const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
        return nt && GetProcAddress(nt, "wine_get_version");
    }();
    return wine;
}

// Asked in every tick, so the way back into the game is seen at once and not only at the next look of the overlay thread.
bool gameInFront() {
    const bool front = lookInFront();
    if (front != g.inFront.load(std::memory_order_relaxed)) wake();
    return front;
}

void start() {
    if (g.started.exchange(true)) return;
    const uintptr_t thread = _beginthreadex(nullptr, 0, threadMain, nullptr, 0, nullptr);
    if (thread) CloseHandle(reinterpret_cast<HANDLE>(thread));
    else say("overlay: no thread for drawing (error %d): nothing will be drawn", errno), g.hasPainted = true;
}

void waitUntilItPaints(DWORD atMost) {
    const uint64_t until = GetTickCount64() + atMost;
    while (!g.hasPainted && GetTickCount64() < until) Sleep(2);
}

void beginTick() {
    t_tick = true, t_direct = false;
    t_into = &g.script.begin();
}

void drawNotices() {
    if (!t_tick) return;
    const uint64_t size = g.size.load(std::memory_order_relaxed);
    ScriptCanvas canvas(g.script.filling());
    g.notices.draw(millis(), static_cast<int>(size >> 32), static_cast<int>(size & 0xFFFFFFFF), g.filter.load(std::memory_order_acquire), canvas);
}

void endTick() {
    if (!t_tick) return;
    t_tick = t_direct = false, t_into = nullptr;
    if (g.stays.end(millis())) return;
    List& list = g.script.filling();
    tellFull(list, "the list of a tick", g.toldFull);
    list.handedAt = static_cast<uint64_t>(micros());
    if (g.script.hand()) wake();
}

void keepPicture() {
    if (t_tick) g.stays.ask();
}

void resetAfterPlugin() {
    g.filter = nullptr;
    g.direct.dropAll();
    if (t_tick) t_direct = false, t_into = &g.script.begin();
    else {
        g.script.begin();
        g.script.hand();
    }
    g.pointer.setWish(false);
    g.notices.setPlace(0);
    g.pictures.forgetAll();
    wake();
}

// ---- drawing -----------------------------------------------------------------------------------------------------------------------------

void fill(const VincoArea* area, uint32_t rgba) {
    if (List* list = into()) addFill(*list, area, rgba);
}
void text(const char* utf8, float x, float y, const VincoTextLook* look) {  // other threads must not run into the menu's texts: no filter there
    if (List* list = into()) addText(*list, utf8, x, y, look, t_direct ? nullptr : g.filter.load(std::memory_order_acquire));
}
void polygon(const float* xy, int count, uint32_t rgba) {
    if (List* list = into()) list->shape(xy, count, rgba);
}
void polygonBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    if (List* list = into()) list->blend(xy, count, from, to, x0, y0, x1, y1);
}
void image(int texture, const VincoArea* area, const VincoPixels* part, float opacity) {
    List* const list = into();
    if (list && opacity > 0 && g.pictures.drawn(texture)) addImage(*list, texture, area, part, opacity);
}

int textureFile(const char* utf8Path) { return g.pictures.fromFile(utf8Path, homeFolder()); }
int textureBitmap() { return g.pictures.fromMemory(); }
int textureUpdate(int texture, const uint32_t* bgra, int width, int height) { return g.pictures.fill(texture, bgra, width, height); }
void textureFree(int texture) { g.pictures.giveBack(texture); }

void directBegin() {
    t_direct = true;
    t_into = g.direct.begin(millis());
    if (!t_into && !g.toldNinth.exchange(true)) say("overlay: %d threads draw at the same time already, one more is left out, told only once", DirectLists::kMost);
}

void directEnd() {
    if (!t_direct) return;
    if (t_into) tellFull(*t_into, "a direct list", g.toldDirectFull);
    t_direct = false;
    t_into = t_tick ? &g.script.filling() : nullptr;
    if (g.direct.end(millis(), static_cast<uint64_t>(micros()))) wake();
}

void directStays() {
    if (t_direct && t_into) g.direct.stay();
}

// ---- control -----------------------------------------------------------------------------------------------------------------------------

void textFilter(VincoTextFn filter) { g.filter.store(filter, std::memory_order_release); }
void sharp(int on) {
    if (g.sharp.exchange(on != 0) != (on != 0)) wake();
}
void notify(const char* utf8) { g.notices.add(utf8); }
void notifyPlace(int place) { g.notices.setPlace(place); }
void mouseMode(int on) {
    if (g.pointer.setWish(on != 0)) wake();
}

// Both asked on the calling thread, so both are in its units and the shares are right with and without sharp drawing.
int mousePosition(float* x, float* y) {
    const HWND game = g.game;
    RECT r;
    POINT p;
    if (!x || !y || !g.pointer.freed() || !game || !GetClientRect(game, &r) || r.right <= 0 || r.bottom <= 0 || !input::real::pointerAt(&p) || !ScreenToClient(game, &p)) return 0;
    *x = static_cast<float>(p.x) / static_cast<float>(r.right);
    *y = static_cast<float>(p.y) / static_cast<float>(r.bottom);
    return 1;
}
int mouseWheel() { return g.pointer.takeWheel(); }

}  // namespace vinco::overlay
