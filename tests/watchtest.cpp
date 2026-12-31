// The watcher of the hook without the game: made-up natives, a pretended detour part that can be told to fail, the lines, the counting.
#include "../hook/inner.h"
#include "support/check.h"
#include "support/temp_folder.h"

#include <atomic>
#include <cstdarg>
#include <deque>
#include <map>
#include <set>
#include <thread>
#include <vector>

using namespace vinco;

namespace {
std::vector<std::string> g_said, g_notices;
vtest::TempFolder* g_folder = nullptr;
bool g_noFile = false;

// ---- made-up natives
std::atomic<int> g_threadIdCalls{0};
void plusOne(NativeCall* c) {
    if (c->count < 0) { c->cells[0] = 0x1111; return; }
    c->results[0] = c->cells[0] + 1;
}
void overwrites(NativeCall* c) { c->results[0] = c->cells[0] * 2, c->cells[0] = 777; }
void entity(NativeCall* c) { c->results[0] = 0xAB, c->results[1] = c->cells[0]; }
void nothing(NativeCall* c) { c->results[0] = c->cells[0] + 1000; }  // the table says it gives nothing
void hidden(NativeCall* c) { c->results[0] = c->cells[0] + 5; }
std::atomic<bool> g_threadIdFaults{false};
thread_local uint32_t t_lockDepth = 0;  // the game's lock, as this thread holds it
void threadOf(NativeCall* c) {
    ++g_threadIdCalls, ++t_lockDepth;
    if (g_threadIdFaults) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
    c->results[0] = 7, --t_lockDepth;
}
HANDLE g_inside = CreateEventW(nullptr, FALSE, FALSE, nullptr), g_goOn = CreateEventW(nullptr, FALSE, FALSE, nullptr);
void waits(NativeCall* c) { SetEvent(g_inside), WaitForSingleObject(g_goOn, INFINITE), c->results[0] = 1; }
void silent(NativeCall*) {}  // gives nothing, though its row says it does
struct Record { uint64_t a, b, hash; } g_record{1, 2, 0x50C400F33D4A0D55ull};
struct Task { const Record* record; } g_task{&g_record};
void starts(NativeCall* c) { c->results[0] = reinterpret_cast<uint64_t>(&g_task); }
void startsNothing(NativeCall* c) { c->results[0] = 0; }
void unlistedOne(NativeCall* c) { c->results[0] = c->cells[0] + 3, c->results[1] = c->results[2] = c->results[3] = 0; }
template <int N> void lot(NativeCall* c) { c->results[0] = c->cells[0] * 100 + N; }

struct Native { uint64_t id; NativeHandler handler; };
std::vector<NativeLine> g_lines;
std::map<uint64_t, NativeHandler> g_handlers;
std::deque<std::string> g_names;
char g_places[1200];  // targets that are never called
void addNative(uint64_t id, const char* name, const char* takes, const char* gives, NativeHandler handler) {
    g_lines.push_back({id, name, takes, gives, "test"});
    if (handler) g_handlers[id] = handler;
}

// ---- a pretended detour part: a call goes to the replacement while it is on
struct Pretended : Detours {
    struct Spot { void* target; void* replacement; std::atomic<bool> on{false}; bool wish = false; };
    std::deque<Spot> spots;
    std::map<void*, Spot*> byTarget;
    std::set<void*> refuse, stuck;  // not prepared; not switched
    int commits = 0, prepared = 0;
    bool listedSeen = false, originalFirst = true;

    Spot* spot(void* target) { const auto it = byTarget.find(target); return it == byTarget.end() ? nullptr : it->second; }
    bool prepare(const Place& p) override {
        if (refuse.count(p.target) || spot(p.target)) return false;
        Spot& s = spots.emplace_back();
        s.target = p.target, s.replacement = p.replacement;
        *p.original = p.target;
        byTarget[p.target] = &s;
        ++prepared, listedSeen |= p.listed;
        return true;
    }
    void wish(void* target, bool on) override { if (Spot* s = spot(target)) s->wish = on; }
    int commit() override {
        ++commits;
        int failed = 0;
        for (Spot& s : spots) {
            if (s.wish == s.on) continue;
            if (stuck.count(s.target)) s.wish = s.on, ++failed;
            else s.on = s.wish;
        }
        return failed;
    }
    void forget(void*) override {}
    bool isOn(void* target) override { const Spot* s = spot(target); return s && s->on; }
    std::string list() override { return {}; }
    int countOn() const { int n = 0; for (const Spot& s : spots) n += s.on; return n; }
} g_detours;

void go(NativeHandler handler, NativeCall* c) {
    const Pretended::Spot* s = g_detours.spot(reinterpret_cast<void*>(handler));
    reinterpret_cast<NativeHandler>(s && s->on ? s->replacement : reinterpret_cast<void*>(handler))(c);
}
uint64_t call(NativeHandler handler, std::initializer_list<uint64_t> cells, int count = INT_MIN) {
    uint64_t in[70] = {}, out[16] = {};
    std::copy(cells.begin(), cells.end(), in);
    NativeCall c{in, out, count == INT_MIN ? static_cast<int>(cells.size()) : count, 4};
    go(handler, &c);
    return out[0];
}

std::string names(const char* pattern) { char b[256]; watchNames(pattern, b, sizeof b); return b; }
std::string count(int seconds) { char b[256]; watchCount(seconds, b, sizeof b); return b; }
std::string stop() { char b[256]; watchStop(b, sizeof b); return b; }
std::string state(int* number = nullptr) { char b[256]; const int n = watchText(b, sizeof b); if (number) *number = n; return b; }
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
int times(const std::string& text, const std::string& part) {
    int n = 0;
    for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}
uint64_t g_read = 0;
std::vector<std::string> newLines() {
    std::vector<std::string> all;
    char b[512];
    while (const uint64_t n = watchNext(g_read, b, sizeof b)) g_read = n, all.push_back(b);
    return all;
}
std::string joined(const std::vector<std::string>& lines) { std::string s; for (const auto& l : lines) s += l + "\n"; return s; }
uint64_t cellOf(float a, float b = 0) { uint64_t c = 0; memcpy(&c, &a, 4), memcpy(reinterpret_cast<char*>(&c) + 4, &b, 4); return c; }
void isText(const char* what, std::string_view letters, std::vector<uint64_t> cells, const std::string& want) {
    const std::string is = valuesText(letters, cells.data(), static_cast<int>(cells.size()));
    check(what, is == want, "is \"" + is + "\", should be \"" + want + "\"");
}

void values() {
    isText("numbers and a truth", "ibi", {5, 1, 0xFFFFFFFF}, "5, true, -1");
    isText("a truth is its lowest byte", "bb", {0xFF00, 0x0100000001}, "false, true");
    isText("a model key is shown whole", "h", {0x6B13B6B43F959856ull}, "0x6B13B6B43F959856");
    isText("a short hash has eight digits", "h", {0xABCDull}, "0x0000ABCD");
    isText("letters that do not fit the cells: raw", "ib", {5, 1, 0xFFFFFFFF}, "5, 1, 0xFFFFFFFF");
    isText("letters for more cells than there are: raw", "e", {5}, "5");
    isText("cells of a c: raw", "c3", {1, 65535, 65536}, "1, 65535, 0x10000");
    isText("no letters: raw", "", {3}, "3");
    isText("decimal numbers", "ff", {cellOf(1.5f), cellOf(-0.25f)}, "1.5, -0.25");
    isText("nobody and somebody", "ee", {0, 0, 0x12, 0xAB}, "none, 0x12:0xAB");
    isText("a place", "vi", {cellOf(1.f, -2.5f), cellOf(30.126f), 9}, "(1.00, -2.50, 30.13), 9");
    isText("a raw cell that may be a decimal number", "a", {cellOf(12.5f)}, "0x41480000 (12.5)");
    isText("too large and too small for one", "aa", {cellOf(2e7f), cellOf(0.00001f)}, "0x4B989680, 0x3727C5AC");
    isText("no cells", "i", {}, "");
    check("no cells at all", valuesText("i", nullptr, 3).empty() && valuesText("i", nullptr, -1).empty());

    // texts lie where the low half of the address is no sensible decimal number, or it would stand behind them
    auto* page = static_cast<char*>(VirtualAlloc(reinterpret_cast<void*>(0x7E0000000ull), 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!page) page = static_cast<char*>(VirtualAlloc(nullptr, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    DWORD before;
    VirtualProtect(page + 0x1000, 0x1000, PAGE_NOACCESS, &before);
    const auto shown = [&](const char* at) { const uint64_t cell = reinterpret_cast<uint64_t>(at); return valuesText("a", &cell, 1); };
    const auto hex = [](const char* at) { char b[24]; snprintf(b, sizeof b, "0x%llX", static_cast<unsigned long long>(reinterpret_cast<uint64_t>(at))); return std::string(b); };
    strcpy_s(page, 32, "prop_barrel");
    check("a text behind an address", has(shown(page), "\"prop_barrel\"") && shown(page).rfind(hex(page), 0) == 0, shown(page));
    strcpy_s(page + 0x1000 - 6, 6, "corner" + 1);
    check("a text up to the edge of what can be read", has(shown(page + 0x1000 - 6), "\"orner\""), shown(page + 0x1000 - 6));
    memset(page + 0x1000 - 8, 'x', 8);
    check("letters without an end before the edge", !has(shown(page + 0x1000 - 8), "\""));
    check("an address that cannot be read", !has(shown(page + 0x1000), "\"") && !has(shown(reinterpret_cast<const char*>(0x8000000000000000ull)), "\""));
    memset(page + 64, 'y', 300);
    check("a long text: 64 letters", has(shown(page + 64), (" \"" + std::string(64, 'y') + "...\"").c_str()), shown(page + 64));
    strcpy_s(page + 512, 32, "tab\there");
    check("no printable text", !has(shown(page + 512), "\""));
    VirtualFree(page, 0, MEM_RELEASE);
}

void nameWatching() {
    int n = -1;
    check("nothing runs at first", state(&n) == "off" && n == 0 && watchText(nullptr, 0) == 0 && stop() == "nothing is being watched" && watchNext(0, nullptr, 0) == 0);
    check("before the watching", call(plusOne, {40}) == 41 && g_detours.commits == 0);
    check("a name in small letters", names(" test_plus_one ") == "1 native watched (1 new, 0 left out)");
    check("one commit, not in the list of detours", g_detours.commits == 1 && !g_detours.listedSeen);
    MEMORY_BASIC_INFORMATION m{};
    VirtualQuery(g_detours.spot(reinterpret_cast<void*>(plusOne))->replacement, &m, sizeof m);
    check("the pieces of code cannot be written", m.Protect == PAGE_EXECUTE_READ);
    check("answers stay right", call(plusOne, {41}) == 42 && call(plusOne, {41}) == 42);
    ours = true;
    check("our own call", call(plusOne, {99}) == 100);
    ours = false;
    check("another call", call(plusOne, {7}) == 8);
    uint64_t cell = 0, out[4] = {};
    NativeCall ask{&cell, out, -1, 0};
    go(plusOne, &ask);
    check("the question for the id goes through", cell == 0x1111);
    const auto live = newLines();
    check("one line for each different call", live.size() == 2 && live[0] == "thread 7  TEST_PLUS_ONE(41) = 42" && live[1] == "thread 7  TEST_PLUS_ONE(7) = 8", joined(live));
    check("state while names are watched", state(&n) == "1 native watched for 0 s" && n == 1, state());
    const std::string end = stop();
    check("the end tells the total", end == "stopped after 0 s, calls: 3", end);
    check("after the end", call(plusOne, {5}) == 6 && g_detours.countOn() == 0 && state(&n) == "off" && n == 0);
    const std::string file = g_folder->read("VINCO_Trace_x.log");
    check("the file has each different call once, and nothing else",
          times(file, "TEST_PLUS_ONE(") == 2 && times(file, "(41) = 42\r\n") == 1 && times(file, "(7) = 8\r\n") == 1 && !has(file, "(99)") && !has(file, "(5)"), file);
    check("and the total", has(file, "3 calls, 1 of 1 natives were called") && has(file, "         3 calls") && file[0] == '[' && file[13] == ']', file);
    check("the total comes to the live lines, too", newLines().size() == 2);

    check("again: the same detour is used", names("TEST_PLUS_ONE") == "1 native watched (1 new, 0 left out)" && g_detours.prepared == 1);
    call(plusOne, {41});
    check("what was seen in the last watching is new again", newLines().size() == 1);
    check("watched already", names("TEST_PLUS*") == "1 native watched (0 new, 0 left out)");
    check("adding keeps the others", names("test_OVER*") == "2 natives watched (1 new, 0 left out)" && names("0x3333") == "3 natives watched (1 new, 0 left out)");
    check("arguments as they were before the call", call(overwrites, {21}) == 42 && joined(newLines()) == "thread 7  TEST_OVERWRITES(21) = 42\n");
    check("a result of two cells", call(entity, {0x12}) == 0xAB && joined(newLines()) == "thread 7  TEST_ENTITY(18) = 0xAB:0x12\n");
    names("TEST_NOTHING"), call(nothing, {1}), call(nothing, {1}), call(nothing, {2});
    check("no result, no text for one", joined(newLines()) == "thread 7  TEST_NOTHING(1)\nthread 7  TEST_NOTHING(2)\n");
    names("TEST_START*"), call(starts, {4}), call(startsNothing, {4});
    const auto tasks = newLines();
    check("the type of a started task", tasks.size() == 2 && has(tasks[0], "  task type 0x50C400F33D4A0D55") && tasks[1] == "thread 7  TEST_START_NO_THING_ASYNC(4) = 0", joined(tasks));
    check("an id that is not in the table", names("0x4444") == "7 natives watched (1 new, 0 left out)" && call(unlistedOne, {1}) == 4, state());
    check("is shown with its number and raw cells", joined(newLines()) == "thread 7  0x0000000000004444(1) = 4, 0, 0, 0\n");
    check("the native for the thread's id itself", names("GET_ID_OF_THIS_THREAD") == "8 natives watched (1 new, 0 left out)");
    const int before = g_threadIdCalls;
    call(threadOf, {});
    check("does not watch its own questions", joined(newLines()) == "thread 7  GET_ID_OF_THIS_THREAD() = 7\n" && g_threadIdCalls == before + 2);
    for (uint64_t i = 0; i < 60; ++i) call(plusOne, {1000 + i});
    check("forty lines for a native at most", newLines().size() == 39);
    std::vector<uint64_t> many(80, 1);
    uint64_t result[16] = {};
    NativeCall big{many.data(), result, 80, 4};
    go(overwrites, &big);
    check("a call with 80 cells", result[0] == 2 && newLines().size() == 1);
    NativeCall bare{nullptr, result, 0, 0};
    go(threadOf, &bare);
    check("a call without cells", result[0] == 7);
    stop();

    check("what does not fit", names("NOBODY*") == "no native fits this name" && names("0xZZ") == "no native fits this name" && names("0x9999") == "no native fits this name" &&
                                   names("0x") == "no native fits this name" && names("0x11112222333344445") == "no native fits this name" && names("  ") == "no name given" && names(nullptr) == "no name given");
    check("a name must fit whole without a star", names("TEST_PLUS") == "no native fits this name" && names("TEST_PLUS_ONE_MORE") == "no native fits this name");
    check("the hook's own is left out", names("OWN_*") == "nothing could be watched, see the log" && watchText(nullptr, 0) == 0 && call(hidden, {1}) == 6);
    check("so is what this game does not have", names("TEST_GONE") == "nothing could be watched, see the log");
    check("a thousand at most", names("MANY_*") == "1000 natives watched (1000 new, 100 left out)", state());
    check("no room for more", names("TEST_PLUS_ONE") == "1000 natives watched (0 new, 1 left out)");
    stop();
    char tiny[6];
    watchNames("TEST_PLUS_ONE", tiny, sizeof tiny);
    check("an answer is cut to fit and closed", std::string(tiny) == "1 nat");
    watchStop(nullptr, 0);
    check("an answer nobody wants", watchText(nullptr, 0) == 0);
    newLines();
}

template <int... N> void lots(std::integer_sequence<int, N...>, uint64_t argument) { (call(lot<N>, {argument}), ...); }
template <int... N> void addLots(std::integer_sequence<int, N...>) { (addNative(0x7000 + N, g_names.emplace_back("LOT_" + std::to_string(N)).c_str(), "i", "i", lot<N>), ...); }
using Ten = std::make_integer_sequence<int, 10>;

void lostLines() {
    names("LOT_*");
    const uint64_t start = g_read;
    for (uint64_t i = 0; i < 40; ++i) lots(Ten{}, i);  // 400 lines
    char b[64];
    const uint64_t first = watchNext(start, b, sizeof b);
    check("older than 256 lines: skipped", first == start + 400 - 255 && std::string(b) == "thread 7  LOT_4(14) = 1404", b);
    uint64_t at = first;
    int n = 1;
    while (const uint64_t next = watchNext(at, nullptr, 0)) n += next == at + 1, at = next;
    check("then one after the other to the end", n == 256 && at == start + 400 && watchNext(at, b, sizeof b) == 0 && watchNext(at + 5, b, sizeof b) == 0);
    g_read = at;
    stop(), newLines();
}

void failing() {
    const auto target = [](NativeHandler h) { return reinterpret_cast<void*>(h); };
    g_detours.stuck = {target(plusOne)};
    int n = -1;
    check("the switching fails: nothing is watched", names("TEST_PLUS_ONE") == "nothing could be watched, see the log" && state(&n) == "off" && n == 0);
    check("and nothing is marked", call(plusOne, {1}) == 2 && newLines().empty());
    check("one of two fails", names("TEST_*") == "5 natives watched (5 new, 2 left out)", state());  // this one and the one that is gone
    call(plusOne, {1}), call(overwrites, {1});
    check("only the other one is watched", joined(newLines()) == "thread 7  TEST_OVERWRITES(1) = 2\n");
    g_detours.stuck = {target(overwrites)};
    stop();
    check("switching off fails: calls only pass", g_detours.countOn() == 1 && call(overwrites, {3}) == 6 && has(joined(g_said), "could not be taken away"));
    newLines();
    names("TEST_ENTITY"), call(overwrites, {5});
    check("also while another one is watched", newLines().empty());
    g_detours.stuck.clear();
    stop();
    check("gone with the next switching", g_detours.countOn() == 0);
    newLines();

    g_detours.refuse = {target(lot<20>)};
    check("a refused place is left out", names("REFUSED") == "nothing could be watched, see the log" && names("REFUSED") == "nothing could be watched, see the log");
}

std::atomic<int32_t> g_frame{100};

// Ten frames: our own ways are there in all but two of them (3 and 7). One native comes in every frame, one only in the two.
void countingFrames() {
    count(5);
    const int32_t first = g_frame += 2;  // it begins two frames later, when all detours are on
    for (int i = 0; i < 10; ++i) {
        g_frame = first + i;
        if (i != 3 && i != 7) watch::wayCame.load()(), watch::wayCame.load()();
        call(plusOne, {1}), call(plusOne, {1});
        if (i == 3 || i == 7) call(entity, {1});
    }
    g_frame = first + 10;
    newLines();
    g_said.clear();
    stop();
    const auto list = newLines();
    check("a count says how many frames our own ways left out", !list.empty() && has(list[0], "10 frames, our own ways left out 2"), joined(list));
    check("and in how many each native came", list.size() == 3 && has(list[1], "TEST_PLUS_ONE") && has(list[1], "10 frames    2 left out") &&
                                                  has(list[2], "TEST_ENTITY") && has(list[2], "2 frames    2 left out"), joined(list));
    int told = 0;
    for (const auto& line : g_said) told += has(line, "in 10 of 10 frames, in 2 of the 2 left out, 20 calls: TEST_PLUS_ONE");
    check("the log names the ones that fill the gaps", told == 1);
    check("after the count nobody is told any more", !watch::wayCame.load());
}

void counting() {
    const int commits = g_detours.commits;
    g_notices.clear();
    names("TEST_PLUS_ONE");
    call(plusOne, {1});
    newLines();
    int n = 0;
    const std::string began = count(0);  // 1 s at least
    check("counting ends the names and starts with one commit", has(began, "counting ") && has(began, " natives for 1 s") && g_detours.commits == commits + 2, began);
    const auto totals = newLines();
    check("with their total", totals.size() == 2 && has(totals[0], "1 calls, 1 of 1"), joined(totals));
    check("state while counting", has(state(&n), "counting ") && has(state(), " natives, 0 of 1 s") && n == 2, state());
    check("names have to wait, so does a second count", names("TEST_PLUS_ONE") == "a count is running, stop it first" && count(5) == "a count is running, stop it first" && watchText(nullptr, 0) == 2);
    for (int i = 0; i < 5; ++i) call(plusOne, {1});
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) threads.emplace_back([] { for (uint64_t i = 0; i < 20000; ++i) if (call(overwrites, {i}) != i * 2) std::abort(); });
    for (auto& t : threads) t.join();
    ours = true, call(plusOne, {1}), ours = false;
    call(entity, {1});
    call(hidden, {1});
    check("nothing is written meanwhile", newLines().empty());
    watchTick();
    check("not yet over", watchText(nullptr, 0) == 2 && g_notices.empty());
    Sleep(1050);
    watchTick();
    check("ends by itself with a notification", watchText(nullptr, 0) == 0 && g_notices.size() == 1 && g_detours.countOn() == 0 &&
                                                   g_notices[0] == "Count finished, calls: 160006. The list is on the Signals page and in VINCO_Trace", joined(g_notices));
    const auto list = newLines();
    check("the list, the most called first", list.size() == 4 && has(list[0], "160006 calls, 3 of ") && has(list[1], "160000 calls") && has(list[1], "TEST_OVERWRITES") &&
                                                 has(list[2], "5 calls") && has(list[2], "TEST_PLUS_ONE") && has(list[3], "TEST_ENTITY"), joined(list));
    watchTick();
    check("only once", g_notices.size() == 1);
    check("five minutes at most", has(count(9999), " for 300 s") && has(stop(), "calls: 0") && watchText(nullptr, 0) == 0);
    check("a stopped count gives no notification", g_notices.size() == 1);

    newLines();
    count(5);
    for (int i = 0; i < 10; ++i) lots(Ten{}, 1);
    for (const Native& m : {Native{0, plusOne}, Native{0, entity}}) call(m.handler, {1});
    stop();
    check("a list of twelve", newLines().size() == 13);
}

void manyThreads() {
    std::atomic<bool> end{false}, wrong{false};
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&, t] {
            for (uint64_t i = 0; !end; ++i) {
                if (call(plusOne, {i % 50}) != i % 50 + 1 || call(overwrites, {i}) != i * 2 || call(lot<3>, {static_cast<uint64_t>(t)}) != static_cast<uint64_t>(t) * 100 + 3) wrong = true;
                char b[100];
                watchNext(i, b, sizeof b);
            }
        });
    for (int round = 0; round < 60; ++round) {
        names(round % 2 ? "TEST_*" : "TEST_PLUS_ONE");
        names("LOT_*");
        if (round % 3 == 0) count(1);
        Sleep(1);
        watchTick();
        stop();
        if (round % 10 == 0) watch::resetAfterPlugin();
    }
    end = true;
    for (auto& t : threads) t.join();
    check("eight threads call while it is switched sixty times", !wrong && g_detours.countOn() == 0);
}

void reset() {
    names("TEST_PLUS_ONE"), call(plusOne, {3});
    watch::resetAfterPlugin();
    char b[8] = "x";
    check("after a reload: off, no lines, numbers from the start", watchText(nullptr, 0) == 0 && g_detours.countOn() == 0 && watchNext(0, b, sizeof b) == 0);
    std::error_code ec;
    check("the file is closed", std::filesystem::remove(g_folder->path() / "VINCO_Trace_x.log", ec) && !ec);
    names("TEST_PLUS_ONE"), call(plusOne, {3});
    check("the first line is number 1 again", watchNext(0, nullptr, 0) == 1 && has(g_folder->read("VINCO_Trace_x.log"), "TEST_PLUS_ONE(3) = 4"));
    watch::resetAfterPlugin();
    g_noFile = true, g_said.clear();
    names("TEST_PLUS_ONE"), call(plusOne, {3}), call(plusOne, {4});
    check("without a file the lines still come", watchNext(1, nullptr, 0) == 2 && times(joined(g_said), "cannot be written") == 1);
    watch::resetAfterPlugin();
    g_noFile = false;
}

// The game says how many result cells it passed. A row of the table that promises more must not make the watcher read them.
bool goGuarded(NativeCall* c) {
    __try {
        go(silent, c);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
void wrongRow() {
    watch::resetAfterPlugin(), g_read = 0, names("WRONG_ROW*");
    uint64_t cell = 1, two[4] = {5, 6, 7, 8};
    NativeCall c{&cell, reinterpret_cast<uint64_t*>(0x10), 1, 0};
    check("a row that promises a result, but the game passed no cells", goGuarded(&c) && joined(newLines()) == "thread 7  WRONG_ROW_ASYNC(1)\n");
    cell = 2, c.results = two, c.resultCount = 1;
    check("only as many as it passed", goGuarded(&c) && joined(newLines()) == "thread 7  WRONG_ROW_ASYNC(2) = 5\n");
    cell = 3, c.resultCount = -1;
    check("less than none", goGuarded(&c) && joined(newLines()) == "thread 7  WRONG_ROW_ASYNC(3)\n");
    stop(), newLines();
}

// A call that is still in its native when the watching ends.
void late() {
    const auto begin = [](uint64_t with) {
        std::thread t([with] { call(waits, {with}); });
        WaitForSingleObject(g_inside, INFINITE);
        return t;
    };
    const auto finish = [](std::thread& t) { SetEvent(g_goOn), t.join(); };
    names("WAITING");
    std::thread t = begin(5);
    stop(), watch::resetAfterPlugin(), g_read = 0;
    std::error_code ec;
    std::filesystem::remove(g_folder->path() / "VINCO_Trace_x.log", ec);
    finish(t);
    check("a call that ends after the reload writes no line and opens no file", watchNext(0, nullptr, 0) == 0 && !std::filesystem::exists(g_folder->path() / "VINCO_Trace_x.log"));

    names("WAITING");
    t = begin(6);
    stop(), names("WAITING"), newLines();
    finish(t);
    check("nor into the next watching", newLines().empty());
    t = begin(6), finish(t);
    check("which still sees the same call as new", joined(newLines()) == "thread 7  WAITING(6) = 1\n");
    t = begin(7), names("TEST_PLUS_ONE"), finish(t);
    check("watching one more does not drop it", joined(newLines()) == "thread 7  WAITING(7) = 1\n");
    stop(), newLines();
}

// A plugin answers a native: it changes what goes in and what comes out, and is gone at once when it is taken away.
std::atomic<int> g_asked{0};
void moreAndMore(void* with, uint64_t* cells, int count, uint64_t* results, int resultCount, int after) {
    ++g_asked;
    if (after) results[0] += *static_cast<uint64_t*>(with) + (count == 1 && resultCount > 0 ? 0 : 1000);
    else cells[0] *= 10;
}
void answers() {
    static uint64_t more = 7;
    const uint64_t id = g_lines[0].id;
    check("answers: a native that is not there", answerNative(0x123, moreAndMore, &more) == 0 && answerNative(id, nullptr, nullptr) == 0);
    check("answers: both sides", answerNative(id, moreAndMore, &more) == 1 && call(plusOne, {4}) == 48 && g_asked == 2);
    check("answers: only one for each native", answerNative(id, moreAndMore, &more) == 0);
    uint64_t cells[1] = {4}, results[4] = {};
    NativeCall c{cells, results, 1, 4};
    go(plusOne, &c);
    check("answers: the script's own values stay as they are", cells[0] == 4 && results[0] == 48);
    ours = true;
    check("answers: our own call goes past it", call(plusOne, {4}) == 5);
    ours = false;
    names("TEST_PLUS_ONE"), stop();
    check("answers: the end of a watching does not take it away", call(plusOne, {4}) == 48);
    std::atomic<bool> end{false};
    std::vector<std::thread> crowd;
    for (int i = 0; i < 4; ++i) crowd.emplace_back([&end] { while (!end) call(plusOne, {1}); });
    bool gone = true;
    for (int i = 0; i < 200; ++i) {
        gone = gone && answerNative(id, nullptr, nullptr) == 1;
        const int before = g_asked;
        for (int k = 0; k < 50; ++k) SwitchToThread();
        gone = gone && g_asked == before && answerNative(id, moreAndMore, &more) == 1;
    }
    end = true;
    for (std::thread& t : crowd) t.join();
    check("answers: taken away means nobody is in it any more", gone);

    // An answer that throws: the caller sees it, his values are his own again, and nobody waits for it for good.
    const auto throws = [](void*, uint64_t*, int, uint64_t*, int, int) { throw 1; };
    answerNative(id, nullptr, nullptr);
    bool thrown = false;
    if (answerNative(id, throws, nullptr) == 1) try { c.cells = cells, cells[0] = 4, go(plusOne, &c); } catch (int) { thrown = true; }
    std::atomic<bool> away{false};
    std::thread taker([&] { answerNative(id, nullptr, nullptr), away = true; });
    for (int i = 0; i < 200 && !away; ++i) Sleep(5);
    check("answers: one that throws holds nobody up", thrown && c.cells == cells && cells[0] == 4 && away);
    away ? taker.join() : taker.detach();
    // An answer that takes itself away does not wait for itself.
    static std::atomic<int> leaves{0};
    const auto goes = [](void* own, uint64_t*, int, uint64_t*, int, int) { ++leaves, answerNative(*static_cast<uint64_t*>(own), nullptr, nullptr); };
    static uint64_t itself = 0;
    itself = id;
    std::atomic<bool> back{false};
    std::thread caller([&] { back = answerNative(id, goes, &itself) == 1 && call(plusOne, {4}) == 5; });
    for (int i = 0; i < 200 && !back; ++i) Sleep(5);
    check("answers: one that takes itself away", back && leaves == 1);
    back ? caller.join() : caller.detach();
    answerNative(id, moreAndMore, &more);
    watch::resetAfterPlugin();
    check("answers: gone with the plugin", call(plusOne, {4}) == 5 && g_detours.countOn() == 0);
    g_said.clear(), g_read = 0;
}

// The native for the thread's id faults. Last: after three of them it is not asked any more.
void faultingThreadId() {
    names("TEST_PLUS_ONE"), newLines(), g_said.clear();
    const int before = g_threadIdCalls;
    std::string lines;
    for (uint64_t i = 0; i < 8; ++i) {
        g_threadIdFaults = i % 2 == 0;  // a good answer between them does not start the count anew
        std::thread([i] {               // on another thread each time
            if (call(plusOne, {i}) != i + 1 || t_lockDepth) std::abort();
        }).join();
        lines += joined(newLines());
    }
    check("three faults, then the thread is not asked for any more", g_threadIdCalls == before + 5, std::to_string(g_threadIdCalls - before));
    check("the lines still come", lines == "thread 0  TEST_PLUS_ONE(0) = 1\nthread 7  TEST_PLUS_ONE(1) = 2\nthread 0  TEST_PLUS_ONE(2) = 3\nthread 7  TEST_PLUS_ONE(3) = 4\n"
                                           "thread 0  TEST_PLUS_ONE(4) = 5\nthread 0  TEST_PLUS_ONE(5) = 6\nthread 0  TEST_PLUS_ONE(6) = 7\nthread 0  TEST_PLUS_ONE(7) = 8\n", lines);
    const std::string said = joined(g_said);
    check("the game's lock was given back each time", times(said, "given back") == 3, said);
    check("one line in the log for the first fault, one for the end", times(said, "fault C0000005 while asking") == 1 && times(said, "not asked for any more") == 1, said);
    stop(), watch::resetAfterPlugin(), names("TEST_PLUS_ONE"), call(plusOne, {1});
    check("nor after a reload", g_threadIdCalls == before + 5);
    stop();
}
}  // namespace

// ---- what the watcher needs of the other parts ----------------------------------------------------------------------------
namespace vinco {
void say(const char* format, ...) {
    static SRWLOCK lock = SRWLOCK_INIT;
    char b[512];
    va_list a;
    va_start(a, format);
    vsnprintf(b, sizeof b, format, a);
    va_end(a);
    AcquireSRWLockExclusive(&lock);
    g_said.push_back(b);
    ReleaseSRWLockExclusive(&lock);
}
std::wstring runFile(const char* base) { return g_noFile ? std::wstring() : (g_folder->path() / (std::string(base) + "_x.log")).wstring(); }
bool readMemory(const void* from, void* to, size_t bytes) {
    MEMORY_BASIC_INFORMATION m;
    for (auto at = static_cast<const char*>(from), end = at + bytes; at < end; at = static_cast<const char*>(m.BaseAddress) + m.RegionSize)
        if (!VirtualQuery(at, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    memcpy(to, from, bytes);
    return true;
}
const NativeLine* nativeLines(int* count) { return *count = static_cast<int>(g_lines.size()), g_lines.data(); }
NativeHandler handlerOf(uint64_t id) { const auto it = g_handlers.find(id); return it == g_handlers.end() ? nullptr : it->second; }
bool ownDetourOn(uint64_t id) { return id == 0x2222; }
int cellsOf(const char* letter) { return !*letter ? 0 : *letter == 'c' ? std::max(1, atoi(letter + 1)) : *letter == 'e' || *letter == 'v' ? 2 : 1; }
Detours& detours() { return g_detours; }
uint32_t lockDepth() { return t_lockDepth; }
void giveLockBack(uint32_t before, const char* what) {
    if (t_lockDepth > before) t_lockDepth = before, say("%s: given back", what);
}
void overlay::notify(const char* utf8) { g_notices.push_back(utf8); }
int32_t frameNow() { return g_frame; }
}  // namespace vinco

int main() {
    vtest::TempFolder folder("vinco-watchtest");
    g_folder = &folder;
    addNative(0x1111, "TEST_PLUS_ONE", "i", "i", plusOne);
    addNative(0x1112, "TEST_OVERWRITES", "i", "i", overwrites);
    addNative(0x3333, "TEST_ENTITY", "i", "e", entity);
    addNative(0x3334, "TEST_NOTHING", "i", "", nothing);
    addNative(0x3335, "TEST_START_ASYNC", "i", "a", starts);
    addNative(0x3336, "TEST_START_NO_THING_ASYNC", "i", "a", startsNothing);
    addNative(0x3337, "TEST_GONE", "i", "", nullptr);
    addNative(0x2222, "OWN_ONE", "i", "i", hidden);
    addNative(0x9410969FAAADA3CBull, "GET_ID_OF_THIS_THREAD", "", "i", threadOf);
    addNative(0x5555, "REFUSED", "i", "i", lot<20>);
    addNative(0x6661, "WAITING", "i", "i", waits);
    addNative(0x6662, "WRONG_ROW_ASYNC", "i", "e", silent);
    addLots(Ten{});
    for (int i = 0; i < 1100; ++i) addNative(0x10000 + i, g_names.emplace_back("MANY_" + std::to_string(i)).c_str(), "", "", reinterpret_cast<NativeHandler>(&g_places[i]));
    g_handlers[0x4444] = unlistedOne;

    values();
    nameWatching();
    lostLines();
    failing();
    counting();
    countingFrames();
    manyThreads();
    reset();
    wrongRow();
    late();
    answers();
    faultingThreadId();
    return vtest::finish("watchtest");
}
