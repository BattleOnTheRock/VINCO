// VINCO's recorder: films the game with everything VINCO draws over it, into an MP4. A program of its own, started by hand, in no package.
//   What it does not do: it touches no other program, puts nothing into the game, does not start by itself, and has no line of code for a network.
//   It films the game's part of the screen only, and only while the game is in front and no other program's window lies over it. A sign on the
//   screen says that it runs; the sign is not in the film.
#include "desk.h"
#include "follow.h"
#include "movie.h"
#include "pace.h"
#include "screen.h"
#include "shelf.h"
#include "sound.h"

#include <mmsystem.h>
#include <shlobj.h>
#include <wincodec.h>

#include <atomic>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <thread>

extern "C" LONG WINAPI D3DKMTSetProcessSchedulingPriorityClass(HANDLE, int);  // gdi32

namespace rec {
int cut(const std::vector<std::string>& words);  // cut.cpp

namespace {
constexpr const wchar_t* kStopEvent = L"Local\\VINCO-Recorder-Stop";
HANDLE g_stop = nullptr;

struct Options {
    std::wstring program = L"vodka.exe";
    DWORD process = 0;
    path out = ".";
    std::vector<path> signals;
    double seconds = 0;
    int fps = 60, height = 0, mbit = 0;
    bool hevc = false, sound = true, pointer = true;
    double shape = 0;     // width by height of the film, cut out of the middle; 0: the game's window as it is
    bool follow = false;  // the part that is cut out goes with what the panel says matters
    bool panel = false;   // started without words: the panel in the game says what to do
    float white = 140.f, peak = 1000.f;  // nits, for a screen in HDR
};

// ---- the sign on the screen: a red point and the time. Windows leaves it out of every recording ----------------------------------------------
class Sign {
public:
    enum State { off, ready, films, waits };
    Sign() {
        WNDCLASSW c{};
        c.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
            if (m == WM_PAINT) return reinterpret_cast<Sign*>(GetWindowLongPtrW(w, GWLP_USERDATA))->paint(w), 0;
            return DefWindowProcW(w, m, a, b);
        };
        c.hInstance = GetModuleHandleW(nullptr), c.lpszClassName = L"VincoRecorderSign";
        RegisterClassW(&c);
        window_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"VINCO recorder", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, c.hInstance, nullptr);
        if (!window_) throw Trouble("no window for the sign that it runs");
        SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        SetLayeredWindowAttributes(window_, 0, 225, LWA_ALPHA);
        hidden_ = SetWindowDisplayAffinity(window_, WDA_EXCLUDEFROMCAPTURE) != FALSE;
    }
    ~Sign() { if (font_) DeleteObject(font_); DestroyWindow(window_); }
    bool leftOut() const { return hidden_; }  // of the film
    void show(State s, int seconds, const Game& game, int moments = 0) {
        if (moments > moments_) notedTill_ = now() + 3 * kSecond / 2;  // a moment was marked: the sign says so for a while, for nothing else may (it would be in the film)
        moments_ = moments;
        const bool noted = moments && now() < notedTill_;
        if (s == state_ && seconds == seconds_ && noted == noted_) return;
        const bool came = state_ == off;
        state_ = s, seconds_ = seconds, noted_ = noted;
        if (s == off || !game.alive()) return void(ShowWindow(window_, SW_HIDE));
        const RECT r = game.place();
        const int h = std::max(28, static_cast<int>(r.bottom - r.top) / 36), w = h * 11 / 2;
        if (came || h != high_) {
            if (font_) DeleteObject(font_);
            font_ = CreateFontW(-h * 5 / 9, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            high_ = h;
        }
        SetWindowPos(window_, HWND_TOPMOST, static_cast<int>(r.right) - w - h / 2, static_cast<int>(r.top) + h / 2, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(window_, nullptr, FALSE);
        UpdateWindow(window_);
    }
    static void pump() { for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) TranslateMessage(&m), DispatchMessageW(&m); }

private:
    void paint(HWND w) {
        PAINTSTRUCT p;
        const HDC dc = BeginPaint(w, &p);
        RECT r;
        GetClientRect(w, &r);
        const HBRUSH ground = CreateSolidBrush(RGB(0x1C, 0x22, 0x27)), mark = CreateSolidBrush(state_ == films ? RGB(0xF0, 0x40, 0x3C) : state_ == waits ? RGB(0xE8, 0xC2, 0x7A) : RGB(0x9B, 0xA7, 0xA3));
        FillRect(dc, &r, ground);
        const HGDIOBJ was = SelectObject(dc, mark), pen = SelectObject(dc, GetStockObject(NULL_PEN));
        const int h = r.bottom, m = h * 3 / 10;
        Ellipse(dc, m, m, h - m + 1, h - m + 1);
        SetBkMode(dc, TRANSPARENT), SetTextColor(dc, RGB(0xF2, 0xF5, 0xF4)), SelectObject(dc, font_);
        wchar_t text[48];
        if (state_ == ready) wcscpy_s(text, L"READY");
        else if (noted_) swprintf_s(text, L"MARKED %d", moments_);
        else swprintf_s(text, L"%s %d:%02d", state_ == films ? L"REC" : L"PAUSED", seconds_ / 60, seconds_ % 60);
        r.left = h;
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
        SelectObject(dc, was), SelectObject(dc, pen), DeleteObject(ground), DeleteObject(mark);
        EndPaint(w, &p);
    }
    HWND window_ = nullptr;
    HFONT font_ = nullptr;
    State state_ = off;
    int seconds_ = -1, high_ = 0, moments_ = 0;
    int64_t notedTill_ = 0;
    bool hidden_ = false, noted_ = false;
};

// ---- one film ----------------------------------------------------------------------------------------------------------------------------------
path freeName(const path& folder, const std::string& stem) {
    std::error_code e;
    path p = folder / (stem + ".mp4");
    for (int i = 2; i < 1000 && (std::filesystem::exists(p, e) || std::filesystem::exists(path(p) += L".part", e)); ++i) p = folder / (stem + "-" + std::to_string(i) + ".mp4");
    return p;
}
std::string stamp() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char b[40];
    std::snprintf(b, sizeof b, "take-%04d%02d%02d-%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}

// While it films the program may not be put to sleep like one that nobody sees: its window lies behind the game. Windows 11 then rounds each short wait up to
// 16 ms, and gives it the slow cores.
class Awake {
public:
    Awake() { set(true); }
    ~Awake() { set(false); }
    Awake(const Awake&) = delete;
    Awake& operator=(const Awake&) = delete;

private:
    static void set(bool on) {
        PROCESS_POWER_THROTTLING_STATE s{PROCESS_POWER_THROTTLING_CURRENT_VERSION, 0, 0};
        if (on) s.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof s);
        on ? timeBeginPeriod(1) : timeEndPeriod(1);
        SetThreadPriority(GetCurrentThread(), on ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_NORMAL);
    }
};

struct End {  // why a film is over: a word for the panel, and the sentence. Without a word it goes on
    const char* word = "";
    std::string why;
    explicit operator bool() const { return *word != 0; }
};

class Take {
public:
    Take(const Options& o, const Game& game, const path& file) : o_(o), game_(game), screen_(game.window), device_(screen_.adapter()), was_(game.place()) {
        Form f;
        const int w = was_.right - was_.left, h = was_.bottom - was_.top;
        if (w < 160 || h < 120) throw Trouble("the game's window is too small");
        const int wish = o.height && o.shape > 0 && o.shape < 1 ? static_cast<int>(std::lround(o.height / o.shape)) : o.height;  // an upright film: 1080 is its width
        f.h = (wish ? std::min(wish, h) : h) & ~1, f.w = static_cast<int>(std::lround(double(part(w, h)) * f.h / h)) & ~1;
        f.fps = o.fps, f.mbit = o.mbit, f.hevc = o.hevc, f.sound = o.sound;
        if (f.sound) sound_.emplace(game.process);
        painter_.emplace(device_, f.w, f.h, Painter::kSlots);
        // A game that uses the whole graphics card makes everybody else wait. The few ms of the recorder go first, or it comes too late for pictures.
        ComPtr<IDXGIDevice> gpu;
        if (SUCCEEDED(device_.dev.As(&gpu))) gpu->SetGPUThreadPriority(7);
        D3DKMTSetProcessSchedulingPriorityClass(GetCurrentProcess(), 4);  // high
        movie_.emplace(device_, file, f);
        if (!screen_.open(device_.dev.Get())) throw Trouble("Windows does not give the picture of the screen now");
        say("  %d x %d, %d pictures a second, %s, %d Mbit, %s encoder, screen %s", f.w, f.h, f.fps, movie_->form.hevc ? "HEVC" : "H.264", movie_->form.rate() / 1'000'000, movie_->hardware() ? "graphics card's" : "Windows' own",
            screen_.hdr() ? "in HDR, turned into SDR" : "in SDR");
        if (movie_->form.hevc != o.hevc) say("  this graphics card does not make %s of this size: the film is %s", o.hevc ? "HEVC" : "H.264", o.hevc ? "H.264" : "HEVC");
    }
    bool begun() const { return next_ > 0; }
    bool paused() const { return !why_.empty(); }
    bool rests() const { return rests_; }
    int seconds() const { return static_cast<int>(next_ / movie_->form.fps); }
    const Movie& movie() const { return *movie_; }
    bool deaf() const { return sound_ && sound_->state() < 0; }
    const std::vector<double>& moments() const { return moments_; }
    void begin() { from_ = now(); }  // what the screen showed before does not count
    void rest(bool is) { rests_ = is; }  // the player pauses it
    void moment() {
        const double at = static_cast<double>(next_) / movie_->form.fps;
        if (next_ && moments_.size() < kMoments && (moments_.empty() || at - moments_.back() > 0.5)) moments_.push_back(at), say("  a moment: %.1f s", at);
    }
    void sees(const Aim& a, int64_t when) { a.on ? follow_.sees(a.x, a.v, a.cut, when) : follow_.loses(when); }
    // One look, a few ms. Without a word: it goes on. Else why it is over.
    End step() {
        if (!game_.alive()) return {"closed", "the game is closed"};
        const int64_t t = now();
        if (looked_ && t - looked_ > 2 * kSecond) hold("the PC was asleep");
        looked_ = t;
        if (screen_.isOpen() && !IsIconic(game_.window) && screen_.elsewhere()) screen_.close(), say("  the game is on another screen now");
        if (!screen_.isOpen() && t >= openAt_) {
            openAt_ = t + kSecond / 10;
            if (screen_.open(device_.dev.Get())) goneAt_ = 0, say("  the screen is there again%s", screen_.hdr() ? " (HDR)" : "");
        }
        if (!screen_.isOpen()) {  // a change of the mode, or the PC is locked: that may last
            must(device_.dev->GetDeviceRemovedReason(), "the graphics card was started anew");
            if (!goneAt_) goneAt_ = t;
            if (t - goneAt_ > kSecond / 2) hold("the screen gives no picture");
            hear();
            return Sleep(5), End{};
        }
        ComPtr<ID3D11Texture2D> picture;
        int64_t when = 0;
        int missed = 0;
        const Screen::Got got = screen_.next(device_.dev.Get(), 4, &picture, &when, &missed);
        const std::string why = rests_ ? "you paused it" : game_.covered();
        if (!why.empty() || !clear_) {  // also the first look after it: what lay over the game may still be in that picture
            if (!why.empty()) hold(why);
            clear_ = why.empty(), again_ = true;
            screen_.release();
            hear();  // what is said meanwhile is not kept until it goes on
            return {};
        }
        const RECT r = game_.place();
        const int w = r.right - r.left, h = r.bottom - r.top, across = part(w, h);
        if (w != was_.right - was_.left || h != was_.bottom - was_.top) {  // another size is no harm, another shape would press the picture together
            if (h < 120 || std::fabs(double(across) / h * movie_->form.h / movie_->form.w - 1) > 0.01) {
                if (!oddAt_) oddAt_ = t;
                if (t - oddAt_ > 3 * kSecond) return {"size", "the game's window has another shape now"};
                hold("the game's window has another shape"), screen_.release();
                return {};
            }
            was_ = r, say("  the game's window is %d x %d now, the film stays as it is", w, h);
        }
        oddAt_ = 0;
        if (got == Screen::Got::picture && when >= from_) {
            if (again_) {  // the first one, or the first after a pause: the film goes on without a gap
                if (!why_.empty()) say("  goes on");
                base_ = when - movie_->timeOf(next_), since_ = when, queue_.clear(), pace_.clear(), first_ = true, again_ = false, why_.clear(), missed = 0;
            }
            missed_ += missed;
            const auto& all = screen_.area();
            const LONG x = r.left - all.left, y = r.top - all.top;
            const auto seen = [&](float left) { return RECT{x + static_cast<LONG>(left), y, x + static_cast<LONG>(left) + across, y + h}; };
            // What lies over the game (VINCO's displays) has pictures of its own. They belong to the game's picture that is there, and are no step of it.
            const bool step = queue_.empty() || screen_.changed(seen(queue_.back().left)) > 0.4f;
            if (step) {
                const int64_t at = pace_.add(when);
                const float left = leftOf(at, w, across);
                int slot = 0;
                while (slot < Painter::kSlots && std::any_of(queue_.begin(), queue_.end(), [&](const Waiting& q) { return q.slot == slot; })) ++slot;
                if (slot < Painter::kSlots) queue_.push_back({slot, at, left});
                else ++early_, queue_.back().left = left;  // no room: it takes the place of the newest
                ++news_;
            }
            painter_->take(picture.Get(), static_cast<float>(x) + queue_.back().left, static_cast<float>(y), static_cast<float>(across), static_cast<float>(h), screen_.hdr(), o_.white, o_.peak, queue_.back().slot);
        }
        screen_.release();
        if (!again_) pour(now() - kLate);
        hear();
        return {};
    }
    std::string close() {
        empty();
        if (next_) {
            for (int i = 0; i < 12 && sound_ && sound_->state() == 1; ++i) Sleep(10), hear();  // what is still on its way
            silence(next_);
        }
        const int64_t n = next_;
        const std::string sound = !sound_ ? "without sound" : sound_->state() < 0 ? "WITHOUT SOUND: " + sound_->why() : heardAny_ ? "with the game's sound" : "the game made no sound";
        movie_->close();
        if (!n) return "nothing was filmed";
        char b[400];
        std::snprintf(b, sizeof b, "%.2f s, %lld pictures: %lld repeated (the screen brought none), %d not seen, %d replaced by a newer one of the same turn, %d left out by the encoder; %d pauses; %s", double(n) / movie_->form.fps, n, filled_, missed_, early_,
                      late_, pauses_, sound.c_str());
        say("  %s", b);
        say("  the game brought %.0f pictures a second, the film has %.0f different ones", double(news_) * movie_->form.fps / double(n), double(n - filled_) * movie_->form.fps / double(n));
        say("  %s", utf8(movie_->file().wstring()).c_str());
        return b;
    }

private:
    int part(int w, int h) const { return o_.shape > 0 ? std::min(w, static_cast<int>(std::lround(h * o_.shape))) : w; }  // how much of the window's width is filmed
    float leftOf(int64_t at, int w, int across) {
        if (!o_.follow || across >= w) return static_cast<float>((w - across) / 2);
        const float left = std::clamp(static_cast<float>(follow_.at(at, double(across) / w) * w - across / 2.), 0.f, static_cast<float>(w - across));
        return follow_.still() ? std::round(left) : left;  // while it moves it may lie between two points of the screen: else it would go in small steps
    }
    struct Waiting { int slot; int64_t at; float left; };
    void hold(const std::string& why) {  // nothing is filmed from here on; what waits from before is clean and still goes into the film
        if (why_ != why) say("  paused: %s", why.c_str());
        if (why_.empty()) ++pauses_;
        if (!queue_.empty()) empty();
        clear_ = false, again_ = true, why_ = why;
    }
    // Every picture of the film whose time has come: when a later one of the screen is known, or none came until LATEST. It shows the last one that was
    // there by then; the front of the queue is the one the film shows now.
    void pour(int64_t latest) {
        const int64_t frame = kSecond / movie_->form.fps;
        while (!queue_.empty()) {
            const int64_t at = base_ + movie_->timeOf(next_);
            if (queue_.back().at <= at && at > latest) return;
            int gone = 0;
            // The next one from half a picture before its time on, a second one only when the film would fall behind: a game with as many pictures as the
            // film, a little early or late, has each of them once.
            while (queue_.size() > 1 && queue_[1].at <= at + (gone ? -frame / 4 : frame / 2)) queue_.pop_front(), ++gone;
            if (gone > 1) early_ += gone - 1;
            if (!gone && !first_) ++filled_;
            first_ = false;
            write(queue_.front());
        }
    }
    void empty() {  // a pause, or the end: the film goes up to the last picture
        if (!queue_.empty() && !again_) pour(queue_.back().at);
        queue_.clear(), pace_.clear(), first_ = true;
    }
    void write(const Waiting& one) {
        painter_->begin(one.slot);
        if (o_.pointer && screen_.pointer.there && screen_.pointer.look) {
            const float by = static_cast<float>(painter_->height()) / static_cast<float>(was_.bottom - was_.top);
            const auto& p = screen_.pointer;
            const auto& all = screen_.area();
            painter_->over(p.look.Get(), (static_cast<float>(p.at.x + all.left - was_.left) - one.left) * by, static_cast<float>(p.at.y + all.top - was_.top) * by, static_cast<float>(p.size.cx) * by, static_cast<float>(p.size.cy) * by);
        }
        if (const auto s = movie_->room(8)) movie_->draw(*painter_, s.Get(), static_cast<uint32_t>(next_)), movie_->video(s.Get(), next_);
        else ++late_;
        ++next_;
    }
    void silence(int64_t frame) {
        const int64_t to = movie_->timeOf(frame) * 48 / 10000;
        if (to > movie_->heard) movie_->sound(nullptr, static_cast<size_t>(to - movie_->heard));
    }
    void hear() {
        if (!sound_) return;
        const auto pieces = sound_->all();
        if (!next_) return;
        for (const auto& piece : pieces) {
            if (piece.at < since_ || again_ || piece.at > now() + kSecond) continue;  // from before, or from a pause; or a clock that cannot be
            const int64_t want = (piece.at - base_) * 48 / 10000, count = static_cast<int64_t>(piece.pairs.size() / 2);
            int64_t skip = 0;
            if (want > movie_->heard + 960) movie_->sound(nullptr, static_cast<size_t>(want - movie_->heard));  // 20 ms and more are a gap, less is only the clock
            else if (want < movie_->heard - 960) skip = std::min(count, movie_->heard - want);
            if (skip < count) movie_->sound(piece.pairs.data() + skip * 2, static_cast<size_t>(count - skip));
            heardAny_ = heardAny_ || std::any_of(piece.pairs.begin(), piece.pairs.end(), [](int16_t v) { return v > 8 || v < -8; });
        }
        if (!again_) silence(next_ - movie_->form.fps / 3);  // a program that plays nothing sends nothing
    }
    const Awake awake_;
    const Options& o_;
    Game game_;
    Screen screen_;
    Device device_;
    RECT was_;
    std::optional<GameSound> sound_;
    std::optional<Painter> painter_;
    std::optional<Movie> movie_;
    int64_t base_ = 0, since_ = 0, from_ = 0, next_ = 0, filled_ = 0, news_ = 0, looked_ = 0, openAt_ = 0, goneAt_ = 0, oddAt_ = 0;
    static constexpr int64_t kLate = 1200 * 1000;  // 120 ms: so long a picture may be on its way
    std::deque<Waiting> queue_;
    Pace pace_;
    Follow follow_;
    std::vector<double> moments_;
    int missed_ = 0, early_ = 0, late_ = 0, pauses_ = 0;
    bool again_ = true, clear_ = true, heardAny_ = false, first_ = true, rests_ = false;
    std::string why_;
};

bool stopAsked() { return g_leave || WaitForSingleObject(g_stop, 0) == WAIT_OBJECT_0; }

// ---- the panel in the game: the mod "Recorder" of this download ----------------------------------------------------------------------------------
path myFolder() {  // the program lies in the folder of its mod: nothing has to be looked for
    wchar_t me[32768];
    const DWORD n = GetModuleFileNameW(nullptr, me, 32768);
    return path(std::wstring(me, n)).parent_path();
}
path knownFolder(const std::string& word) {  // one of two, never a path of the panel's own
    wchar_t* at = nullptr;
    path out;
    if (SUCCEEDED(SHGetKnownFolderPath(word == "desktop" ? FOLDERID_Desktop : FOLDERID_Videos, 0, nullptr, &at))) out = path(at) / "VINCO";
    CoTaskMemFree(at);
    std::error_code e;
    if (out.empty() || (std::filesystem::create_directories(out, e), !std::filesystem::is_directory(out, e))) throw Trouble("the folder for the films cannot be made");
    return out;
}
void obey(const Word& s, Options& o) {  // what the panel chose; anything out of range is left as it is
    o.height = s.in<int>("height", 240, 4320).value_or(o.height), o.fps = s.in<int>("fps", 10, 120).value_or(o.fps);
    if (const std::string v = s.of("shape"); !v.empty()) o.shape = v == "upright" ? 9. / 16 : v == "portrait" ? 4. / 5 : v == "square" ? 1 : 0;
    if (const std::string v = s.of("sound"); !v.empty()) o.sound = v != "0";
    if (const std::string v = s.of("pointer"); !v.empty()) o.pointer = v != "0";
    if (const auto m = s.in<int>("mbit", 0, 400); m && (*m == 0 || *m >= 4)) o.mbit = *m;  // 0: by size and rate
    if (const std::string v = s.of("hevc"); !v.empty()) o.hevc = v != "0";
    o.white = static_cast<float>(s.in<int>("white", 40, 1000).value_or(static_cast<int>(o.white)));
    o.follow = s.of("follow") == "1";
    if (const std::string v = s.of("folder"); !v.empty()) o.out = knownFolder(v);
}
// What the panel is told in recorder.txt. "why" is a word it has a sentence for, "whys" counts them, so that each is said once.
struct Tells {
    std::string state = "ready", file, why = "none";
    int seconds = 0, moments = 0, whys = 0;
    unsigned beat = 0;
    void trouble(const std::string& word) { why = word, ++whys; }
    std::string text() {
        return "VINCO recorder 1\nstate " + state + "\nseconds " + std::to_string(seconds) + "\nfile " + file + "\nbeat " + std::to_string(++beat) + "\nmoments " + std::to_string(moments) + "\nwhy " + why + "\nwhys " + std::to_string(whys) + "\n";
    }
};

std::string cutText(std::string s, size_t most) {  // never in the middle of a letter
    if (s.size() <= most) return s;
    while (most && (static_cast<unsigned char>(s[most]) & 0xC0) == 0x80) --most;
    return s.substr(0, most);
}
// The clips the panel chose, one after the other as one film, by the cutter. The panel's list (cut.txt) names films by their sign in the list, never by a
// path, and is written anew here: nothing of it reaches the cutter unread.
//   steady SHARE (for the clips after it) | size W H | title SECONDS | WORDS | clip SIGN from S for S fade S | CAPTION
class Joiner {
public:
    ~Joiner() { g_leave = true; if (work_.joinable()) work_.join(); }  // a film half made is broken off and taken away
    bool busy() const { return busy_; }
    // Once after each: the name of the film, or nothing in it when there is none.
    std::optional<std::string> made() {
        if (busy_ || !work_.joinable()) return {};
        work_.join();
        return std::exchange(name_, "");
    }
    // False: there is nothing to make a film of.
    bool ask(const path& wish, const Shelf& shelf, const path& folder) {
        if (busy_) return true;
        std::istringstream in(textOf(wish, 64 << 10));
        std::ostringstream text;
        int n = 0, w = 0, h = 0;
        double fade = 0.25, steady = 0;
        const auto words = [](std::string s) {
            std::replace_if(s.begin(), s.end(), [](char c) { return c == '|' || static_cast<unsigned char>(c) < 32; }, ' ');
            return cutText(std::move(s), 120);
        };
        for (std::string line; n < 50 && std::getline(in, line);) {
            const size_t bar = line.find(" | ");
            const std::string said = bar == std::string::npos ? std::string() : words(line.substr(bar + 3));
            std::istringstream part(line.substr(0, bar));
            std::string what, id, key;
            part >> what;
            double a = 0, from = 0, length = 0;
            if (what == "title" && !n && part >> a && !said.empty()) text << "title " << std::clamp(a, 1., 20.) << " | " << said << "\n";
            if (what == "steady" && part >> a) steady = std::clamp(a, 0., 0.15);
            if (what != "clip" || !(part >> id)) continue;
            while (part >> key >> a) (key == "from" ? from : key == "for" ? length : fade) = a;
            const auto clip = shelf.find(id);
            std::error_code e;
            if (!clip || !std::filesystem::exists(clip->file, e)) { say("not there any more: %s", id.c_str()); continue; }
            if (!n) w = clip->seen.w, h = clip->seen.h;
            if (std::abs(clip->seen.w * h - clip->seen.h * w) > w * h / 50) { say("of another shape, left out: %s", id.c_str()); continue; }
            from = std::clamp(from, 0., std::max(0., clip->seen.length - 0.3)), length = std::clamp(length, 0.3, std::max(0.3, clip->seen.length - from));
            text << "clip \"" << utf8(clip->file.wstring()) << "\" from " << from << " for " << length << " fade " << std::clamp(fade, 0., std::min(3., length / 2)) << " steady " << steady;
            if (!said.empty()) text << " | " << said;
            text << "\n", ++n;
        }
        if (!n) return say("the panel's list has no clip"), false;
        if (diskFull(folder)) return say("the disk is nearly full"), false;
        const path out = freeName(folder, "film-" + stamp().substr(5)), list = path(out).replace_extension(".txt");
        if (std::ofstream f(list, std::ios::binary); !(f << "size " << w << " " << h << "\nfps 60\n" << text.str() << std::flush)) return say("the list of the film cannot be written"), false;
        if (work_.joinable()) work_.join();
        busy_ = true;
        work_ = std::thread([this, out, list, n] {
            const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            try {
                if (!cut({utf8(list.wstring()), utf8(out.wstring())})) name_ = utf8(out.filename().wstring()), say("%d clips are one film now: %s", n, name_.c_str());
            } catch (const std::exception& t) { say("no film out of the clips: %s", t.what()); }
            if (SUCCEEDED(com)) CoUninitialize();
            busy_ = false;
        });
        return true;
    }

private:
    std::thread work_;
    std::atomic<bool> busy_{false};
    std::string name_;
};

int film(Options o) {
    if (o.panel) o.out = knownFolder("videos");
    std::filesystem::create_directories(o.out);
    Sign sign;
    if (!sign.leftOut()) say("Windows does not leave the sign out of recordings here: it will be seen in the film");
    path back, aim;  // recorder.txt and aim.txt of the panel
    if (o.panel) {
        const path mine = myFolder();
        std::error_code e;
        logTo((mine / "recorder-log.txt").c_str());
        o.signals = {mine / "take.txt", mine.parent_path() / "film" / "take.txt"};
        if (std::filesystem::exists(mine / "manifest.ini", e)) back = mine / "recorder.txt", aim = mine / "aim.txt";
        else say("I do not lie in the folder of my mod: the panel in the game does not find me. See README.md");
    }
    const bool waits = o.panel || !o.signals.empty();
    Desk desk(o.signals, aim);
    Tells tells;
    int64_t backAt = 0;
    std::optional<Shelf> shelf;  // the panel's list of films
    if (o.panel) shelf.emplace(o.out, myFolder());
    Joiner joiner;
    say(o.panel ? "Ready for the panel in the game (F9, or the page \"Recorder\"). Leave this window open. Stop: Ctrl+C" : waits ? "Waits for the word of a take. Stop: Ctrl+C, or vinco-recorder stop" : "Films until Ctrl+C, or vinco-recorder stop");
    std::optional<Take> take;
    Game game;
    int64_t lookAt = 0, readyAt = 0;
    bool told = false;
    int films = 0, moments = 0;
    bool runs = !waits;  // the take has begun; a take that is only ready films nothing yet
    const auto over = [&](const End& end) {
        if (end) say("  ends: %s", end.why.c_str());
        if (end && std::strcmp(end.word, "closed") && std::strcmp(end.word, "off")) tells.trouble(end.word);
        const bool any = take->begun(), deaf = take->deaf();
        desk.follow(false), desk.watch({});
        try { take->close(); } catch (const std::exception& e) {
            say("  %s", e.what());
            if (!end) tells.trouble("broken");
        }
        if (any) {
            const path file = take->movie().file();
            tells.file = utf8(file.filename().wstring()), ++films;
            if (shelf) shelf->moments(Shelf::idOf(file.filename().wstring()), take->moments());
            if (deaf && !end) tells.trouble("sound");
        }
        take.reset();
        runs = false;
        if (shelf) shelf->busy(false), shelf->look();
        sign.show(waits ? Sign::ready : Sign::off, 0, game);
    };
    const auto start = [&](const std::string& name) {
        if (diskFull(o.out)) { tells.trouble("disk"); throw Trouble("the disk is nearly full: under 2 GB are left"); }
        const path file = freeName(o.out, name.empty() ? stamp() : name);
        say("%s", utf8(file.filename().wstring()).c_str());
        tells.file = utf8(file.filename().wstring()), moments = 0, readyAt = now();
        try { take.emplace(o, game, file); } catch (const std::exception&) { tells.trouble("start"); throw; }
        const Movie& m = take->movie();
        if (m.form.hevc != o.hevc) tells.trouble(o.hevc ? "h264" : "hevc");
        else if (!m.hardware()) tells.trouble("slow");
        desk.watch(o.out), desk.follow(o.follow && o.shape > 0);
    };
    const auto hears = [&](const Desk::Said& s) {
        const Word& w = s.word;
        const bool mine = o.panel && !s.from;
        if (w.state == "off") {
            if (take) over(w.whole ? End{} : End{"off", "the take was broken off"});
            runs = false;
            return;
        }
        if (w.state == "join") {
            if (!take && shelf && !joiner.ask(myFolder() / "cut.txt", *shelf, o.out)) tells.trouble("cut");
            return;
        }
        if (!game.alive()) game = Game::find(o.program, o.process);
        if (!game.window) { say("a take, but no game"); return; }
        if (!take) {
            if (o.panel) {
                try { obey(w, o); } catch (const std::exception&) { tells.trouble("folder"); throw; }
                shelf->folder(o.out), shelf->busy(true);
            }
            try { start(w.name); } catch (...) { if (shelf) shelf->busy(false); throw; }
        }
        if (w.state != "on") return;
        if (!runs) take->begin(), runs = true;
        if (!mine) return;
        take->rest(w.of("pause") == "1");
        if (const int n = w.in<int>("moments", 0, 1 << 30).value_or(0); n > moments) moments = n, take->moment();
    };
    const auto turn = [&] {  // false: the program is done
        const int64_t t = now();
        if (!game.alive() && t >= lookAt) {
            lookAt = t + kSecond;
            game = Game::find(o.program, o.process);
            if (!game.window && !std::exchange(told, true)) say("The game is not there yet");
            if (game.window) told = false, say("The game is there"), sign.show(waits ? Sign::ready : Sign::off, 0, game);
        }
        if (const auto one = joiner.made()) one->empty() ? tells.trouble("cut") : void(tells.file = *one), shelf->look();
        if (!back.empty()) {
            const std::string is = joiner.busy() ? "joins" : !take || !runs ? "ready" : take->rests() ? "rests" : take->paused() ? "waits" : "films";
            if (t >= backAt || is != tells.state) backAt = t + kSecond, tells.state = is, tells.seconds = take ? take->seconds() : 0, tells.moments = take ? static_cast<int>(take->moments().size()) : 0, desk.answer(back, tells.text());
        }
        for (const Desk::Said& s : desk.said()) hears(s);
        if (!waits && !take && game.window) start(""), take->begin();
        if (take && !runs && t - readyAt > 120 * kSecond) say("the take never began"), over({});
        if (!take || !runs) return Sleep(take ? 3 : 15), true;
        if (const auto a = desk.aim()) take->sees(a->first, a->second);
        End end = take->step();
        const bool enough = !end && o.seconds > 0 && take->seconds() >= o.seconds;
        if (!end && desk.full()) end = {"disk", "the disk is nearly full"};
        if (end || enough) return over(end), waits;
        sign.show(take->paused() ? Sign::waits : Sign::films, take->seconds(), game, static_cast<int>(take->moments().size()));
        return true;
    };
    while (!stopAsked()) {
        Sign::pump();
        try { if (!turn()) break; } catch (const std::exception& e) {  // one film may fail; the program stays for the next
            say("%s", e.what());
            if (take) over({"broken", e.what()});
            if (!waits) break;
            runs = false;
        }
    }
    if (take) over({});
    say("%d film%s", films, films == 1 ? "" : "s");
    return films || waits ? 0 : 1;
}

// ---- looking into a file -------------------------------------------------------------------------------------------------------------------------
int frames(const std::vector<std::string>& words) {  // frames FILE --every S | --at S,S --out DIR   (without --out only the numbers)
    if (words.empty()) throw Trouble("frames FILE [--every seconds] [--at 1.5,3] [--out folder]");
    double every = 0;
    std::vector<double> at;
    path out;
    for (size_t i = 1; i + 1 < words.size(); i += 2) {
        if (words[i] == "--every") every = std::atof(words[i + 1].c_str());
        else if (words[i] == "--out") out = wide(words[i + 1]);
        else if (words[i] == "--at") for (const char* p = words[i + 1].c_str(); *p;) { char* e; at.push_back(std::strtod(p, &e)); if (e == p) break; p = *e ? e + 1 : e; }
    }
    ComPtr<IMFAttributes> how;
    ComPtr<IMFSourceReader> from;
    MFCreateAttributes(&how, 1), how->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    must(MFCreateSourceReaderFromURL(wide(words[0]).c_str(), how.Get(), &from), "the film cannot be opened");
    ComPtr<IMFMediaType> t;
    MFCreateMediaType(&t), t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    must(from->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), nullptr, t.Get()), "the film cannot be read");
    ComPtr<IMFMediaType> is;
    UINT32 w = 0, h = 0;
    must(from->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), &is), "the film cannot be read");
    MFGetAttributeSize(is.Get(), MF_MT_FRAME_SIZE, &w, &h);
    LONG stride = static_cast<LONG>(w * 4);
    UINT32 said = 0;
    if (SUCCEEDED(is->GetUINT32(MF_MT_DEFAULT_STRIDE, &said))) stride = static_cast<LONG>(said);
    if (!out.empty()) std::filesystem::create_directories(out);
    int64_t n = 0, last = -1, gaps = 0, first = 0;
    double due = 0;
    size_t asked = 0;
    for (;;) {
        DWORD flags = 0;
        LONGLONG when = 0;
        ComPtr<IMFSample> s;
        must(from->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM), 0, nullptr, &flags, &when, &s), "the film is broken");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!s) continue;
        if (last >= 0 && when - last > kSecond / 50) ++gaps;
        if (last < 0) first = when;
        last = when, ++n;
        const double sec = static_cast<double>(when) / kSecond;
        const bool wanted = (every > 0 && sec >= due) || (asked < at.size() && sec + 0.0005 >= at[asked]);
        if (!wanted || out.empty()) continue;
        if (every > 0) due += every; else ++asked;
        ComPtr<IMFMediaBuffer> b;
        BYTE* px = nullptr;
        DWORD len = 0;
        must(s->ConvertToContiguousBuffer(&b), "picture");
        ComPtr<IMF2DBuffer> flat;  // it knows how long a line really is: of an upright film it is longer than the film is wide
        LONG pitch = 0;
        if (SUCCEEDED(b.As(&flat)) && SUCCEEDED(flat->Lock2D(&px, &pitch))) stride = pitch;
        else flat.Reset(), must(b->Lock(&px, nullptr, &len), "picture");
        std::vector<BYTE> rgb(size_t{w} * h * 3);
        for (UINT32 y = 0; y < h; ++y) {
            const BYTE* line = flat ? px + static_cast<ptrdiff_t>(y) * stride : px + (stride > 0 ? size_t{y} * static_cast<size_t>(stride) : size_t{h - 1 - y} * static_cast<size_t>(-stride));
            for (UINT32 x = 0; x < w; ++x) std::memcpy(&rgb[(size_t{y} * w + x) * 3], line + x * 4, 3);
        }
        if (flat) flat->Unlock2D(); else b->Unlock();
        wchar_t name[40];
        swprintf_s(name, L"at-%07.3f.png", sec);
        savePng(out / name, static_cast<int>(w), static_cast<int>(h), rgb);
    }
    const double span = n > 1 ? static_cast<double>(last - first) / kSecond : 0;
    say("%u x %u, %lld pictures in %.3f s, %.2f a second, %lld gaps", w, h, n, span, span > 0 ? static_cast<double>(n - 1) / span : 0, gaps);
    return n ? 0 : 1;
}
int soundOut(const std::vector<std::string>& words) {  // sound FILE OUT.raw: 48 kHz, two channels, 16 bit. For the check of picture against sound
    if (words.size() < 2) throw Trouble("sound FILE OUT.raw");
    ComPtr<IMFSourceReader> from;
    must(MFCreateSourceReaderFromURL(wide(words[0]).c_str(), nullptr, &from), "the film cannot be opened");
    const DWORD which = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
    must(from->SetCurrentMediaType(which, nullptr, soundType(MFAudioFormat_PCM).Get()), "the film has no sound");
    std::ofstream to(path(wide(words[1])), std::ios::binary);
    int64_t wrote = 0;
    for (;;) {
        DWORD flags = 0;
        LONGLONG when = 0;
        ComPtr<IMFSample> s;
        must(from->ReadSample(which, 0, nullptr, &flags, &when, &s), "the sound is broken");
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        if (!s) continue;
        ComPtr<IMFMediaBuffer> b;
        BYTE* px = nullptr;
        DWORD len = 0;
        must(s->ConvertToContiguousBuffer(&b), "sound"), must(b->Lock(&px, nullptr, &len), "sound");
        if (!wrote && when > 0) { const std::vector<char> none(static_cast<size_t>(when * 48 / 10000) * 4); to.write(none.data(), static_cast<std::streamsize>(none.size())); wrote += static_cast<int64_t>(none.size()); }
        to.write(reinterpret_cast<const char*>(px), len), wrote += len;
        b->Unlock();
    }
    say("%.3f s of sound", static_cast<double>(wrote) / 192000);
    return 0;
}

int mend(const std::vector<std::string>& words) {  // mend FILE.mp4.part: what broke off becomes a film
    const path part = words.empty() ? path() : path(wide(words[0]));
    if (words.size() != 1 || part.extension() != ".part") throw Trouble("mend FILE.mp4.part");
    const whole::Found f = whole::make(part);
    if (f.is == whole::Is::held) throw Trouble("it cannot be opened: it is not there, or somebody has it open");
    if (f.is != whole::Is::made && f.is != whole::Is::already) throw Trouble("there is nothing in it that can be mended");
    return say(f.is == whole::Is::made ? "%s, %.0f s" : "%s was whole already", utf8(named(part).wstring()).c_str(), f.seconds), 0;
}

const char kHelp[] = R"(vinco-recorder, PRE-ALPHA: films the game with everything VINCO draws over it. By hand only; it has no network and leaves the game alone.

  record                 films as soon as the game is in front, until Ctrl+C or "vinco-recorder stop"
  (no word, or panel)    waits for the panel in the game: the mod "Recorder" of this download
  wait --signal FILE     films each take by itself: FILE is the take.txt that Film writes ("Tell a recorder"). Several times --signal is possible
  stop                   ends the recorder that runs
  look                   says whether the game is there, and what would hold it up
  cut LIST FILE.mp4      puts films and cards of text together, see the README
  mend FILE.mp4.part     makes a film of one that broke off (the panel's films are mended at the next start by themselves)
  frames FILE            how many pictures it has; with --every 0.5 or --at 1,2.5 and --out FOLDER also pictures of it
  sound FILE OUT.raw     its sound, plain

  --out FOLDER  --seconds N  --fps 60  --height 1440 (the window's)  --mbit N  --hevc  --no-sound  --no-pointer
  --white 140  --peak 1000   nits, for a screen in HDR     --program vodka.exe  --pid N

It pauses whenever another window is in front or lies over the game, and a sign at the top right says that it films. The sign is not in the film.
)";

int run(std::vector<std::string> words) {
    if (words[0] == "help" || words[0] == "--help") return std::fputs(kHelp, stdout), 0;
    const std::string what = words[0];
    words.erase(words.begin());
    if (what == "stop") {
        const HANDLE e = OpenEventW(EVENT_MODIFY_STATE, FALSE, kStopEvent);
        if (!e) return say("No recorder runs"), 1;
        return SetEvent(e), CloseHandle(e), 0;
    }
    if (what == "cut") return cut(words);
    if (what == "mend") return mend(words);
    if (what == "frames") return frames(words);
    if (what == "sound") return soundOut(words);
    if (what != "record" && what != "panel" && what != "wait" && what != "look") throw Trouble("I do not know \"" + what + "\", see: vinco-recorder help");
    Options o;
    for (size_t i = 0; i < words.size(); ++i) {
        const std::string& w = words[i];
        const auto value = [&]() -> const std::string& { if (i + 1 >= words.size()) throw Trouble(w + " needs a value"); return words[++i]; };
        const auto number = [&](double low, double high) {
            char* end = nullptr;
            const std::string& text = value();
            const double v = std::strtod(text.c_str(), &end);
            if (*end || !(v >= low && v <= high)) throw Trouble(w + ": a number from " + std::to_string(static_cast<int>(low)) + " to " + std::to_string(static_cast<int>(high)));
            return v;
        };
        if (w == "--out") o.out = wide(value());
        else if (w == "--signal") o.signals.emplace_back(wide(value()));
        else if (w == "--seconds") o.seconds = number(0, 36000);
        else if (w == "--fps") o.fps = static_cast<int>(number(10, 120));
        else if (w == "--height") o.height = static_cast<int>(number(240, 4320));
        else if (w == "--mbit") o.mbit = static_cast<int>(number(1, 400));
        else if (w == "--white") o.white = static_cast<float>(number(40, 1000));
        else if (w == "--peak") o.peak = static_cast<float>(number(100, 10000));
        else if (w == "--program") o.program = wide(value());
        else if (w == "--pid") o.process = static_cast<DWORD>(number(1, 4294967295.0));
        else if (w == "--hevc") o.hevc = true;
        else if (w == "--no-sound") o.sound = false;
        else if (w == "--no-pointer") o.pointer = false;
        else throw Trouble("I do not know \"" + w + "\", see: vinco-recorder help");
    }
    if (what == "look") {
        const Game g = Game::find(o.program, o.process);
        if (!g.window) return say("The game is not there"), 1;
        const RECT r = g.place();
        const std::string why = g.covered();
        return say("The game is there, %ld x %ld. %s", r.right - r.left, r.bottom - r.top, why.empty() ? "It could be filmed now" : ("It would wait: " + why).c_str()), 0;
    }
    if (what == "panel") o.panel = true, o.signals.clear();
    if (what == "wait" && o.signals.empty()) throw Trouble("wait needs --signal FILE");
    if (what == "record") o.signals.clear();
    g_stop = CreateEventW(nullptr, TRUE, FALSE, kStopEvent);
    if (GetLastError() == ERROR_ALREADY_EXISTS) throw Trouble("a recorder runs already");
    SetConsoleCtrlHandler([](DWORD) -> BOOL { g_leave = true; Sleep(8000); return TRUE; }, TRUE);  // the file gets its end; Windows waits for this when the console is closed
    return film(o);
}
}  // namespace
}  // namespace rec

int wmain(int count, wchar_t** words) {
    // Only what lies in Windows' own folder is loaded, never something beside this program or where it was started. What is linked: see CMakeLists.txt.
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32), SetDllDirectoryW(L"");
    // A click into the window marks text, and a program whose text is being marked stands still. Not in the middle of a film.
    if (DWORD mode = 0; GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode)) SetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), (mode | ENABLE_EXTENDED_FLAGS) & ~static_cast<DWORD>(ENABLE_QUICK_EDIT_MODE));
    SetConsoleOutputCP(CP_UTF8);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(MFStartup(MF_VERSION))) return std::puts("Media Foundation is missing (Windows N: the Media Feature Pack)"), 2;
    int answer = 2;
    try {
        std::vector<std::string> all;
        for (int i = 1; i < count; ++i) all.push_back(rec::utf8(words[i]));
        if (all.empty()) all.emplace_back("panel");  // a double click
        answer = rec::run(all);
    } catch (const std::exception& e) {
        rec::say("%s", e.what());
    }
    std::fflush(stdout);
    if (count < 2 && answer) std::puts("Enter closes this window."), std::getchar();
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(answer));  // the handler of Ctrl+C may still sleep
}
