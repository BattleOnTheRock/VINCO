// Performance log (2026-12-19): what the menu costs the game, measured in game. Included by menu.cpp inside its
// namespace, before tickHeld.
//
// Each part of the menu's tick is timed with QueryPerformanceCounter (a scope costs well under a microsecond; about 60
// of them run per tick). Once a minute one line goes to the log: ticks per second, how long the game ran between two
// ticks (its frame) with the long ones counted, and what the menu took per tick; a second line lists the parts that
// cost most. When the game stalls (over 100 ms between two ticks) the log says what the menu did in the tick before
// it, so a stutter can be told apart from the menu's own work. A tick of the menu over 4 ms is logged with its parts.
// Lines are rate-limited (one stall and one slow-tick line per 10 s, the rest counted).
namespace vhperf {
struct Section {
    const char* name = nullptr;
    uint64_t total = 0, max = 0, frame = 0;  // QPC ticks: this minute, longest single call, this menu tick
    uint32_t calls = 0;
};
constexpr int kMax = 96;
Section g_s[kMax];
int g_n = 0;
double g_msPerTick = 0;  // ms per QPC tick

int add(const char* name) {
    if (g_n >= kMax) return kMax - 1;
    g_s[g_n].name = name;
    return g_n++;
}
int g_entered = -1;  // the part entered last: after an exception, where it was
struct Scope {
    int id;
    LARGE_INTEGER t;
    explicit Scope(int i) : id(i) { g_entered = i; QueryPerformanceCounter(&t); }
    ~Scope() {
        LARGE_INTEGER e;
        QueryPerformanceCounter(&e);
        const uint64_t d = static_cast<uint64_t>(e.QuadPart - t.QuadPart);
        Section& s = g_s[id];
        s.total += d, s.frame += d, ++s.calls;
        if (d > s.max) s.max = d;
    }
};
#define VH_PERF_CAT2(a, b) a##b
#define VH_PERF_CAT(a, b) VH_PERF_CAT2(a, b)
#define VH_PERF(name)                                                                  \
    static const int VH_PERF_CAT(vhPerfId_, __LINE__) = vhperf::add(name);             \
    vhperf::Scope VH_PERF_CAT(vhPerfScope_, __LINE__)(VH_PERF_CAT(vhPerfId_, __LINE__))
// One call wrapped: VH_PERF_CALL("name", tickFoo());
#define VH_PERF_CALL(name, call) \
    do {                         \
        VH_PERF(name);           \
        call;                    \
    } while (0)

struct Minute {
    LARGE_INTEGER since{};
    uint64_t work = 0, workMax = 0, gap = 0, gapMax = 0;
    uint32_t ticks = 0, gaps = 0, over100 = 0, over250 = 0, slowTicks = 0;
} g_min;
LARGE_INTEGER g_tickStart{}, g_lastEnd{};
uint64_t g_lastWork = 0;
ULONGLONG g_nextStallLine = 0, g_nextSlowLine = 0;
uint32_t g_stallsQuiet = 0, g_slowQuiet = 0;
std::string g_last = "Performance: nothing measured yet (a minute after the start)";

double ms(uint64_t q) { return static_cast<double>(q) * g_msPerTick; }
// The parts of this tick over 0.5 ms, longest first.
std::string tickParts() {
    std::vector<int> ids;
    for (int i = 0; i < g_n; ++i)
        if (ms(g_s[i].frame) >= 0.5) ids.push_back(i);
    std::sort(ids.begin(), ids.end(), [](int a, int b) { return g_s[a].frame > g_s[b].frame; });
    std::string out;
    char b[64];
    for (size_t k = 0; k < ids.size() && k < 6; ++k) {
        snprintf(b, sizeof(b), "%s%s %.1f", k ? ", " : "", g_s[ids[k]].name, ms(g_s[ids[k]].frame));
        out += b;
    }
    return out.empty() ? "no part over 0.5 ms" : out;
}
void tickBegin() {
    if (!g_msPerTick) {
        LARGE_INTEGER hz;
        QueryPerformanceFrequency(&hz);
        g_msPerTick = 1000.0 / static_cast<double>(hz.QuadPart);
    }
    QueryPerformanceCounter(&g_tickStart);
    if (!g_min.since.QuadPart) g_min.since = g_tickStart;
    if (!g_lastEnd.QuadPart) return;
    const uint64_t gap = static_cast<uint64_t>(g_tickStart.QuadPart - g_lastEnd.QuadPart);
    const double gapMs = ms(gap);
    if (gapMs > 5000) return;  // the pause menu, a loading screen or the game in the background: not a frame
    g_min.gap += gap, ++g_min.gaps;
    g_min.gapMax = std::max(g_min.gapMax, gap);
    if (gapMs > 100) {
        ++g_min.over100;
        if (gapMs > 250) ++g_min.over250;
        const ULONGLONG now = GetTickCount64();
        if (now >= g_nextStallLine) {
            char b[200];
            snprintf(b, sizeof(b), "perf: the game stood %.0f ms between two menu ticks; the menu's tick before it took %.2f ms%s",
                     gapMs, ms(g_lastWork), g_stallsQuiet ? (" (" + std::to_string(g_stallsQuiet) + " more since the last line)").c_str() : "");
            logLine(b);
            g_nextStallLine = now + 10000, g_stallsQuiet = 0;
        } else {
            ++g_stallsQuiet;
        }
    }
}
void tickEnd() {
    LARGE_INTEGER e;
    QueryPerformanceCounter(&e);
    const uint64_t work = static_cast<uint64_t>(e.QuadPart - g_tickStart.QuadPart);
    g_lastWork = work, g_lastEnd = e;
    g_min.work += work, ++g_min.ticks;
    g_min.workMax = std::max(g_min.workMax, work);
    if (ms(work) > 4.0) {
        ++g_min.slowTicks;
        const ULONGLONG now = GetTickCount64();
        if (now >= g_nextSlowLine) {
            const std::string line = "perf: a menu tick took " + std::to_string(static_cast<int>(ms(work) + 0.5)) + " ms: " + tickParts() +
                                     (g_slowQuiet ? " (" + std::to_string(g_slowQuiet) + " more since the last line)" : "");
            logLine(line.c_str());
            g_nextSlowLine = now + 10000, g_slowQuiet = 0;
        } else {
            ++g_slowQuiet;
        }
    }
    for (int i = 0; i < g_n; ++i) g_s[i].frame = 0;
    const double span = ms(static_cast<uint64_t>(e.QuadPart - g_min.since.QuadPart));
    if (span < 60000 || !g_min.ticks) return;
    char b[400];
    snprintf(b, sizeof(b),
             "perf: %.0f s, %.1f menu ticks a second; the game between ticks avg %.1f ms, longest %.0f ms, over 100 ms %ux, over 250 ms %ux; "
             "the menu per tick avg %.2f ms, longest %.1f ms, over 4 ms %ux",
             span / 1000.0, g_min.ticks * 1000.0 / span, g_min.gaps ? ms(g_min.gap) / g_min.gaps : 0.0, ms(g_min.gapMax), g_min.over100,
             g_min.over250, ms(g_min.work) / g_min.ticks, ms(g_min.workMax), g_min.slowTicks);
    logLine(b);
    g_last = std::string(b).substr(6);
    // The parts that cost most this minute: average per menu tick and the longest single call.
    std::vector<int> ids;
    for (int i = 0; i < g_n; ++i)
        if (g_s[i].calls) ids.push_back(i);
    std::sort(ids.begin(), ids.end(), [](int a, int c) { return g_s[a].total > g_s[c].total; });
    std::string top = "perf: parts (avg per tick / longest call, ms):";
    for (size_t k = 0; k < ids.size() && k < 10; ++k) {
        char p[80];
        snprintf(p, sizeof(p), " %s %.3f/%.1f%s", g_s[ids[k]].name, ms(g_s[ids[k]].total) / g_min.ticks, ms(g_s[ids[k]].max),
                 k + 1 < ids.size() && k < 9 ? ";" : "");
        top += p;
    }
    logLine(top.c_str());
    g_last += "\n" + top.substr(6);
    for (int i = 0; i < g_n; ++i) g_s[i].total = g_s[i].max = 0, g_s[i].calls = 0;
    g_min = Minute{};
    g_min.since = e;
}
}  // namespace vhperf
