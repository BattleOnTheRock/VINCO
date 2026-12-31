// The exports and the one thread behind them. One model at a time is in memory, and it belongs to the thread: when the thread has ended, it is gone.
// Everything global here is plain data, so loading, unloading and the end of the game run no code of ours. There is no DllMain for the same reason;
// thread notices stay on because the static C runtime wants them.
#define VINCO_STUDIO_EXPORTS
#include "vinco_studio.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "assemble.h"
#include "draw.h"
#include "game_files.h"
#include "memory.h"
#include "together.h"

namespace {

using namespace studio;

constexpr float kSlowMs = 45;  // a moving picture that takes longer is drawn with one sample per point from then on
constexpr ULONGLONG kPatience = 50;  // ms: who waits longer than this for a picture gets it although the computer is full

struct Request {
    VsSink sink;
    int texture, model;      // number in the index, -1: a weapon that is not in it but came with its pieces
    unsigned long long base, what;  // the model in one number, and the model with its pieces; never 0
    float yaw, elevation, zoom;
    bool fine;
    unsigned paint;
    int count;
    VsPiece pieces[kVsMostPieces];
};

SRWLOCK g_lock = SRWLOCK_INIT;            // holds everything down to g_whySlot; never held while something slow happens
CONDITION_VARIABLE g_wake = CONDITION_VARIABLE_INIT;
HANDLE g_thread;                          // null: no thread
HANDLE g_last;                            // the one before it, when it was released and a new request came before it had ended completely
bool g_running;                           // g_thread will still look at requests
bool g_quit;                              // vsRelease asked it to end
bool g_waiting;                           // g_next holds a request
Request g_next;
int g_state;
ULONGLONG g_since;                        // g_state is 1: when somebody began to wait for the next picture, GetTickCount64
unsigned long long g_unreadable;          // this model failed; asked for again it fails at once
float g_loadMs, g_viewMs;
char g_why[16][200];                      // vsWhy gives a pointer into it; a new text takes the next place, so nobody reads one that changes
int g_whySlot;

std::atomic<unsigned long long> g_wanted{0};  // Request::what of the newest request, 0 when nothing is wanted: what the thread asks while it works

SRWLOCK g_lookLock = SRWLOCK_INIT;        // the first vsAvailable looks, others wait for its answer
std::atomic<int> g_available{-1};         // -1 not looked yet
wchar_t g_folder[1024];                   // written once before g_available becomes 1

class Hold {
public:
    explicit Hold(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~Hold() { ReleaseSRWLockExclusive(&lock_); }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;

private:
    SRWLOCK& lock_;
};

bool ended(HANDLE& thread) {  // under g_lock
    if (!thread) return true;
    if (WaitForSingleObject(thread, 0) != WAIT_OBJECT_0) return false;
    CloseHandle(thread);
    thread = nullptr;
    return true;
}

void say(const char* text) {  // under g_lock
    if (std::strcmp(text, g_why[g_whySlot]) == 0) return;
    g_whySlot = (g_whySlot + 1) % static_cast<int>(std::size(g_why));
    strncpy_s(g_why[g_whySlot], text, _TRUNCATE);
}

void hurry() {  // under g_lock; the thread is behind everything else again with its next picture
    if (g_state == 1 && g_running && GetTickCount64() - g_since > kPatience) inTurn(g_thread);
}

class Clock {
public:
    Clock() { QueryPerformanceCounter(&begin_); }
    float ms() const {
        LARGE_INTEGER now, second;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&second);
        return static_cast<float>(1000.0 * static_cast<double>(now.QuadPart - begin_.QuadPart) / static_cast<double>(second.QuadPart));
    }

private:
    LARGE_INTEGER begin_;
};

// What the thread owns. A model gets a room of its own.
struct Room {
    Archives files;
    unsigned long long base = 0, what = 0;  // the model it is for, and what the painter holds
    Kept kept;
    std::unique_ptr<Painter> painter;
    std::unique_ptr<Viewpoint> viewpoint;
    std::vector<uint32_t> picture;
    bool loose = false;   // a part of it found no socket
    bool coarse = false;  // this model takes too long with four samples per point
};

enum class End { shown, notTaken, cutOff, unreadable };

// While it lives, this thread leaves the processors to everything else. That is for reading and drawing only: others wait where this thread holds g_lock,
// hands over a picture (the sink may take a lock that the game's drawing needs) or ends.
class Behind {
public:
    explicit Behind(unsigned long long what) {
        behind(GetCurrentThread());
        if (g_wanted != what) waitedFor(GetCurrentThread());  // somebody was faster: see vsTurn and vsRelease
    }
    ~Behind() { waitedFor(GetCurrentThread()); }
    Behind(const Behind&) = delete;
    Behind& operator=(const Behind&) = delete;
};

// Makes the picture that is asked for in room.picture. Not `shown` yet: that is for the sink to say.
bool make(const Request& r, Room& room, Helpers& crew, Canvas& canvas, float& loadMs, float& viewMs, std::string& why) {
    const Behind others(r.what);
    const Stop stop = [&r] { return g_wanted.load(std::memory_order_relaxed) != r.what; };
    if (room.what != r.what) {
        const Clock clock;
        if (!room.files.isOpen() && !room.files.open(g_folder)) {
            why = "the game files cannot be opened";
            return false;
        }
        Assembled model;
        if (r.count ? !loadPieces(room.files, builtIndex(), r.model, {r.pieces, r.pieces + r.count}, room.kept, crew, model, stop, why)
                    : !loadModel(room.files, builtIndex(), r.model, crew, model, stop, why))
            return false;
        auto painter = std::make_unique<Painter>(model, stop);
        if (!painter->whole()) return false;
        room.painter = std::move(painter);
        room.viewpoint = std::make_unique<Viewpoint>(model.least, model.most);
        room.what = r.what;
        room.loose = model.loose;
        room.coarse = false;
        loadMs = std::max(clock.ms(), 0.001f);
    }
    const Clock clock;
    canvas = {r.fine ? 2 * kVsWidth : kVsWidth, r.fine ? 2 * kVsHeight : kVsHeight, !r.fine && room.coarse ? 1 : 2};
    if (!room.painter->draw(room.viewpoint->camera(r.yaw, r.elevation, r.zoom, canvas.width, canvas.height), canvas, r.paint, crew, room.picture, stop)) return false;
    viewMs = clock.ms();
    if (!r.fine && viewMs > kSlowMs) room.coarse = true;
    return true;
}

End work(const Request& r, Room& room, Helpers& crew, float& loadMs, float& viewMs, std::string& why) {
    Canvas canvas;
    if (!make(r, room, crew, canvas, loadMs, viewMs, why)) return why.empty() ? End::cutOff : End::unreadable;
    if (g_wanted != r.what) return End::cutOff;
    const bool taken = r.sink(r.texture, room.picture.data(), canvas.width, canvas.height) != 0;
    if (r.fine) room.picture = {};
    if (room.loose) why = "a part has no socket";
    return taken ? End::shown : End::notTaken;
}

// Waits for the next request. False: the thread is to end, and everything it owned is gone already, its helpers as well.
bool nextRequest(Request& r, std::unique_ptr<Room>& room, Helpers& crew) {
    AcquireSRWLockExclusive(&g_lock);
    for (;;) {
        if (g_quit) {
            ReleaseSRWLockExclusive(&g_lock);
            room.reset();
            crew.sendHome();
            AcquireSRWLockExclusive(&g_lock);
            if (!g_quit) continue;  // somebody asked for a picture in the meantime
            g_running = false;
            ReleaseSRWLockExclusive(&g_lock);
            return false;
        }
        if (g_waiting) break;
        SleepConditionVariableSRW(&g_wake, &g_lock, INFINITE, 0);
    }
    r = g_next;
    g_waiting = false;
    ReleaseSRWLockExclusive(&g_lock);
    return true;
}

// Writes down how a request ended, in one step.
void finished(const Request& r, End end, float loadMs, float viewMs, const char* why) {
    const Hold hold(g_lock);
    if (g_quit || end == End::cutOff || g_wanted != r.what) return;  // released, or another model was asked for: that one decides about the state
    if (end == End::unreadable) {
        g_waiting = false;
        g_unreadable = r.what;
        g_state = -1;
        say(why);
        return;
    }
    g_loadMs = loadMs;
    g_viewMs = viewMs;
    g_since = GetTickCount64();
    if (g_waiting) return;  // the state stays 1: the newest request is still to be done
    g_state = end == End::shown ? 2 : -1;
    say(end == End::notTaken ? "the picture was not taken" : why);
}

unsigned __stdcall threadMain(void*) {
    Helpers crew(helpersHere());  // for every model and every picture until a release
    OwnHeap heap;  // before everything that lies in it, so it goes after that
    std::unique_ptr<Room> room;
    Request r;
    while (nextRequest(r, room, crew)) {
        if (!room || room->base != r.base) room.reset(), heap.renew();
        float loadMs = 0, viewMs = 0;
        End end = End::unreadable;
        const char* fault = nullptr;
        std::string why;
        try {
            if (!room) room = std::make_unique<Room>(), room->base = r.base;
            end = work(r, *room, crew, loadMs, viewMs, why);
            if (end == End::unreadable) why = (r.model < 0 ? std::string("this weapon") : idOf(builtIndex(), r.model)) + ": cannot be read (" + why + ")";
        } catch (const std::bad_alloc&) {
            fault = "not enough memory";
        } catch (...) {  // compiled with /EHa, so a broken pointer lands here too: the game must not end because of a picture
            fault = "an internal fault";
        }
        if (fault) end = End::unreadable;
        if (end == End::unreadable) room.reset();
        finished(r, end, loadMs, viewMs, fault ? fault : why.c_str());
    }
    return 0;
}

// "items/" and eight hex digits, whether the index has it or not.
bool isItem(const wchar_t* id) {
    if (!id || _wcsnicmp(id, L"items/", 6) != 0 || wcslen(id) != 14) return false;
    return std::all_of(id + 6, id + 14, [](wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'F') || (c >= L'a' && c <= L'f'); });
}
// One number for a model with its pieces.
unsigned long long nameOf(int model, const wchar_t* id, const VsPiece* pieces, int count) {
    unsigned long long h = 0xCBF29CE484222325;
    const auto add = [&h](const void* data, size_t n) { for (size_t i = 0; i < n; ++i) h = (h ^ static_cast<const unsigned char*>(data)[i]) * 0x100000001B3; };
    add(&model, sizeof model);
    if (model < 0) for (; *id; ++id) { const wchar_t c = *id | 32; add(&c, sizeof c); }
    add(pieces, sizeof(VsPiece) * static_cast<size_t>(count));
    return h ? h : 1;
}

}  // namespace

int vsVersion() { return kVsVersion; }

int vsAvailable() {
    if (g_available >= 0) return g_available;
    const Hold look(g_lookLock);
    if (g_available >= 0) return g_available;
    const char* why = "no game files found";
    int found = 0;
    try {
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&g_lock), &self);
        const std::wstring folder = findGameFolder(placesOfThisProcess(self));
        Archives files;
        if (!folder.empty() && folder.size() < std::size(g_folder) && files.open(folder)) {
            wcscpy_s(g_folder, folder.c_str());
            found = filesFit(files, builtIndex());
            if (!found) why = "the game files are of another version than this menu knows";
        }
    } catch (...) {
        why = "not enough memory";
    }
    if (!found) {
        const Hold hold(g_lock);
        say(why);
    }
    g_available = found;
    return found;
}

int vsHas(const wchar_t* id) { return findModel(builtIndex(), id) >= 0; }

int vsTurn(VsSink sink, int texture, const wchar_t* id, float yaw, float elevation, float zoom, int fine, unsigned paint, const VsPiece* pieces, int count) {
    if (!sink || texture < 0 || !std::isfinite(yaw) || !std::isfinite(elevation) || !std::isfinite(zoom)) return 0;
    const int model = findModel(builtIndex(), id);
    if (count < 0 || count > kVsMostPieces || (count && !pieces)) return 0;
    if ((model < 0 && !(count && isItem(id))) || !vsAvailable()) return 0;
    const unsigned long long what = nameOf(model, id, pieces, count);
    yaw = std::fmod(yaw, 360.0f);
    if (yaw < 0) yaw += 360;

    const Hold hold(g_lock);
    if (g_thread && !g_running && !ended(g_thread)) {  // it was released and touches nothing of ours any more, but it is not quite over
        if (!ended(g_last)) return 0;
        g_last = g_thread;
        g_thread = nullptr;
    }
    if (!g_thread) {
        g_thread = startThread(&threadMain, nullptr);
        if (!g_thread) return 0;
        g_running = true;
    }
    g_quit = false;
    if (g_wanted.exchange(what) != what) waitedFor(g_thread);  // what it does for another model is void: it has to notice that now, not when a processor is free
    if (what == g_unreadable) {
        g_waiting = false;
        g_state = -1;
        return 1;
    }
    g_unreadable = 0;
    Request& n = g_next;
    n.sink = sink, n.texture = texture, n.model = model, n.base = nameOf(model, id, nullptr, 0), n.what = what;
    n.yaw = yaw, n.elevation = std::clamp(elevation, -85.0f, 85.0f), n.zoom = std::clamp(zoom, 0.5f, 3.0f), n.fine = fine != 0, n.paint = paint & 0xFFFFFF;
    if ((n.count = count) != 0) std::memcpy(n.pieces, pieces, sizeof(VsPiece) * static_cast<size_t>(count));
    g_waiting = true;
    if (g_state != 1) g_since = GetTickCount64();
    g_state = 1;
    hurry();
    WakeConditionVariable(&g_wake);
    return 1;
}

int vsState() {
    const Hold hold(g_lock);
    hurry();
    return g_state;
}

void vsCost(float* loadMs, float* viewMs) {
    const Hold hold(g_lock);
    if (loadMs) *loadMs = g_loadMs;
    if (viewMs) *viewMs = g_viewMs;
}

const char* vsWhy() {
    const Hold hold(g_lock);
    return g_available == 0 || g_state < 0 || g_state == 2 ? g_why[g_whySlot] : "";
}

int vsRelease() {
    const Hold hold(g_lock);
    g_waiting = false;
    g_unreadable = 0;
    g_wanted = 0;
    g_state = 0;
    g_quit = true;
    waitedFor(g_thread);
    WakeConditionVariable(&g_wake);
    const bool last = ended(g_last);
    return ended(g_thread) && last;
}
