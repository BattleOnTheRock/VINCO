// The game's image without the game: made-up memory stands in its place. Then, when VINCO_GAME_EXE names the user's own game file, every
// address and byte string of the tables is compared with that file; it is only read. (tools/first_bytes.py does the same without this program.)
#include <windows.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "../menu/game/image.h"
#include "../menu/game/texts.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"

namespace {
std::string g_log, g_notes, g_hookLog;
}  // namespace
namespace host {  // what texts.cpp asks the menu for
void logLine(const std::string& text) { g_log += text + "\n"; }
void notify(const std::string& text) { g_notes += text + "\n"; }
}  // namespace host

namespace {

namespace image = vinco::image;
namespace texts = vinco::texts;
using image::PatchResult;

VincoHook g_table;
constexpr uint32_t kImageSize = 0xB06D000;  // as the game's

// A made-up image: the addresses are reserved, only the pages a test uses hold memory.
struct Image {
    uint8_t* at = nullptr;
    Image() {
        at = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
        g_table.gameBase = at, g_table.gameSize = at ? kImageSize : 0;
        image::startAnew(), texts::startAnew();
    }
    ~Image() {
        g_table.gameBase = nullptr, g_table.gameSize = 0;
        image::startAnew(), texts::startAnew();
        if (at) vtest::nobodyIn(at, kImageSize), VirtualFree(at, 0, MEM_RELEASE);
    }
    uint8_t* page(uint32_t rva, DWORD access = PAGE_READWRITE, uint32_t bytes = 64) {  // the memory there, usable
        return VirtualAlloc(at + rva, bytes, MEM_COMMIT, access) ? at + rva : nullptr;
    }
    void put(uint32_t rva, const void* bytes, std::size_t count) { std::memcpy(at + rva, bytes, count); }
};
std::string hex(uint64_t v) {
    char s[24];
    snprintf(s, sizeof s, "0x%llX", static_cast<unsigned long long>(v));
    return s;
}
DWORD access(const void* at) {
    MEMORY_BASIC_INFORMATION m{};
    VirtualQuery(at, &m, sizeof m);
    return m.Protect;
}

// ---- The tables ---------------------------------------------------------------------------------------------------------
void tables() {
    bool once = true, inside = true, rooted = true, enough = true;
    for (std::size_t i = 0; i < image::kRowCount; ++i) {
        const image::Row& r = image::kRows[i];
        for (std::size_t j = i + 1; j < image::kRowCount; ++j) once = once && r.id != image::kRows[j].id && std::strcmp(r.name, image::kRows[j].name) != 0;
        inside = inside && r.build[0].rva < kImageSize;
        int compared = 0;
        for (int n = 0; n < r.build[0].first.size; ++n) compared += !(r.build[0].first.open >> n & 1u);
        enough = enough && r.build[0].first.size == 16 && compared >= 8 && image::rowOf(r.id) == &r;
        rooted = rooted && r.id == r.build[0].rva;
    }
    for (std::size_t i = 0; i < image::kLinkCount; ++i) {
        const image::Link& l = image::kLinks[i];
        for (std::size_t j = i + 1; j < image::kLinkCount; ++j) once = once && l.id != image::kLinks[j].id && std::strcmp(l.name, image::kLinks[j].name) != 0;
        inside = inside && l.build[0].target < kImageSize && l.build[0].distanceAt + 4 <= l.build[0].length;
        rooted = rooted && l.id == l.build[0].rva;
    }
    check("table: every address and name once", once);
    check("table: all inside of the image", inside);
    check("table: 16 bytes in every row, half of them compared at least", enough);
    check("table: no row for another address", !image::rowOf(0) && !image::rowOf(0x0004B41));
    check("table: an id is the address in build 1.0.2.1", rooted);
}

// ---- Build, places, reading -------------------------------------------------------------------------------------------
void gate() {
    vinco::hook = nullptr;
    check("build: without a hook nothing is known", !image::known() && image::base() == 0 && image::place(0x1000) == 0 && image::at(0x0004B40) == 0);
    vinco::hook = &g_table;
    check("build: without an image nothing is known", !image::known() && image::place(0x1000) == 0);
    Image game;
    check("build: 1.0.2.1 is known", image::known() && image::base() == reinterpret_cast<uint64_t>(game.at));
    check("place: inside", image::place(0x1000) == image::base() + 0x1000 && image::place(kImageSize - 1) != 0);
    check("place: outside", image::place(kImageSize) == 0 && image::place(0xFFFFFFFF) == 0);
    vtest::putFirstBytes(game.at, 0x0004B40);
    g_table.gameBuild = 1794606037u;
    check("build: one second later is another build", !image::known() && image::at(0x0004B40) == 0 && image::atNow(0x0004B40) == 0 && image::reach(0x3EB0740) == 0 && image::place(0x1000) == 0);
    check("build: nothing is changed on another build", image::patchWord(0x4B40, 0, image::code("41"), image::code("90")) == PatchResult::notHere);
    g_table.gameBuild = 1794606036u;
    check("build: known again", image::at(0x0004B40) == image::base() + 0x4B40);
}

void reading() {
    Image game;
    uint8_t* const p = game.page(0x10000, PAGE_READWRITE, 4096);
    const uint64_t at = reinterpret_cast<uint64_t>(p);
    p[4092] = 1, p[4093] = 2, p[4094] = 3, p[4095] = 4;
    uint32_t v = 9;
    check("read: the last bytes of a page", image::read(at + 4092, v) && v == 0x04030201);
    v = 9;
    check("read: over the end of the page is false and changes nothing", !image::read(at + 4094, v) && v == 9);
    check("read: no address at all", !image::read(0, v) && !image::read(0xFFFF, v) && !image::read(0xFFFFFFFFFFFFFFF0ull, v) && !image::read(0x00007FFFFFFEFFFFull, v) && v == 9);
    uint8_t few[4];
    check("read: nothing is always there", image::copyOut(0, few, 0));
    check("read: far too much", !image::copyOut(at, few, static_cast<std::size_t>(1) << 40));
    check("pointer: the limits", image::plausible(0x10000) && !image::plausible(0xFFFF) && image::plausible(0x00007FFFFFFEFFFFull) && !image::plausible(0x00007FFFFFFF0000ull) && !image::plausible(0));
    unsigned long fault = 0;
    int after = 0;
    check("guard: catches", !image::guarded([] { *reinterpret_cast<volatile int*>(static_cast<uintptr_t>(0x10)) = 1; }, &fault) && fault == EXCEPTION_ACCESS_VIOLATION, hex(fault));
    check("guard: lets good code pass", image::guarded([&] { after = 5; }) && after == 5);

    constexpr image::Code c = image::code("48 83 EC 28");
    static_assert(c.size == 4 && c.byte[0] == 0x48 && c.byte[3] == 0x28, "read while compiling");
    game.put(0x10100, "\x48\x83\xEC\x28", 4);
    check("code: the same", image::sameCode(0x10100, c));
    check("code: one byte differs", !image::sameCode(0x10100, image::code("48 83 EC 29")));
    check("code: none to compare is no proof", !image::sameCode(0x10100, image::Code{}) && !image::sameCode(0x10100, image::code("?? ??")));
    constexpr image::Code some = image::code("48 ?? EC");
    static_assert(some.size == 3 && some.open == 2, "read while compiling");
    check("code: a byte that is not compared", image::sameCode(0x10100, some) && image::sameCode(0x10100, image::code("?? 83 ?? 28")));
    check("code: the ones beside it are", !image::sameCode(0x10100, image::code("49 ?? EC")) && !image::sameCode(0x10100, image::code("48 ?? ED")));
    check("code: memory that is not there", !image::sameCode(0x20000, c) && !image::sameCode(0x10FFE, c));
}

void asking() {
    Image game;
    uint8_t* const p = game.page(0x0004000);
    p[0xB40] = 0x41;
    check("function: other bytes, no address", image::at(0x0004B40) == 0);
    vtest::putFirstBytes(game.at, 0x0004B40);
    check("function: the answer holds for the session", image::at(0x0004B40) == 0);
    check("function: asked anew it is there", image::atNow(0x0004B40) == image::base() + 0x4B40);
    image::startAnew();
    check("function: a new session", image::at(0x0004B40) == image::base() + 0x4B40);
    p[0xB40] = 0xE9;  // somebody puts a jump there later
    check("function: atNow sees a change", image::at(0x0004B40) != 0 && image::atNow(0x0004B40) == 0);
    check("function: an address without a row", image::at(0x1234) == 0 && image::atNow(0x1234) == 0 && image::reach(0x1234) == 0);
    check("function: memory that is not there", image::at(0x375D280) == 0);

    // The way to a value: the distance inside the instruction at 0x3EB0740 has to lead to 0x98F84A8.
    game.page(0x3EB0000), game.page(0x3E95000);
    const auto link = [&](uint32_t rva, uint32_t length, uint32_t distanceAt, uint32_t target) {
        const int32_t d = static_cast<int32_t>(target - rva - length);
        game.put(rva + distanceAt, &d, 4);
    };
    link(0x3EB0740, 6, 2, 0x98F84A8);
    link(0x3E95DE0, 6, 2, 0x9E40E39);
    check("way: leads to the value", image::reach(0x3EB0740) == image::base() + 0x98F84A8);
    check("way: leads elsewhere", image::reach(0x3E95DE0) == 0);
    check("state: a way that differs says unknown", image::playState() == image::PlayState::unknown);
    link(0x3E95DE0, 6, 2, 0x9E40E38);
    image::startAnew();
    check("state: values that cannot be read say unknown", image::playState() == image::PlayState::unknown);
    uint8_t* const mission = game.page(0x98F84A8, PAGE_READWRITE, 1);
    uint8_t* const activity = game.page(0x9E40E38, PAGE_READWRITE, 1);
    check("state: free", image::playState() == image::PlayState::free);
    *activity = 1;
    check("state: an activity", image::playState() == image::PlayState::activity);
    *mission = 1;
    check("state: a mission", image::playState() == image::PlayState::mission);
}

// ---- One word of code -------------------------------------------------------------------------------------------------
void patching() {
    Image game;
    uint8_t* const p = game.page(0x30000, PAGE_EXECUTE_READWRITE, 4096);
    std::memset(p, 0xCC, 4096);
    const image::Code before = image::code("B8 07 00 00 00"), after = image::code("B8 2A 00 00 00");
    game.put(0x30005, "\xB8\x07\x00\x00\x00\xC3", 6);  // mov eax, 7; ret - at offset 5 of a block of 16, as the lens store
    DWORD old = 0;
    VirtualProtect(p, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 4096);
    const auto run = [&] { return reinterpret_cast<int (*)()>(p + 5)(); };
    check("patch: the made-up code runs", run() == 7);
    {
        image::Patch patch;
        check("patch: done", patch.put(0x30000, 5, before, after) == PatchResult::done && patch.ours());
        check("patch: the new code runs", run() == 42);
        check("patch: nothing beside it changed", p[4] == 0xCC && p[10] == 0xC3 && p[11] == 0xCC);
        check("patch: the page is protected as before", access(p) == PAGE_EXECUTE_READ, hex(access(p)));
        check("patch: twice is once", patch.put(0x30000, 5, before, after) == PatchResult::done);
        image::Patch second;
        check("patch: the same change by somebody else", second.put(0x30000, 5, before, after) == PatchResult::already && !second.ours());
        check("patch: that one is not taken back", second.takeBack() && run() == 42);
        check("patch: taken back", patch.takeBack() && !patch.ours() && run() == 7);
        check("patch: and once more", patch.put(0x30000, 5, before, after) == PatchResult::done && run() == 42);
    }
    check("patch: goes with its object", run() == 7);
    {
        image::Patch patch;
        patch.put(0x30000, 5, before, after);
        VirtualProtect(p, 4096, PAGE_EXECUTE_READWRITE, &old);
        p[6] = 0x63;  // somebody changed our bytes since
        check("patch: bytes that are no longer ours stay", !patch.takeBack() && run() == 0x63);
        p[6] = 7;
    }
    {
        image::Patch patch;
        patch.put(0x30000, 5, before, after);
        g_table.gameBuild = 1;  // the place cannot be found at this moment
        const bool taken = patch.takeBack(), ours = patch.ours();
        g_table.gameBuild = 1794606036u;
        check("patch: what could not be taken back is still ours", !taken && ours && run() == 42);
        check("patch: and goes the next time", patch.takeBack() && !patch.ours() && run() == 7);
    }
    check("patch: other bytes", image::patchWord(0x30000, 5, image::code("B8 08 00 00 00"), after) == PatchResult::differs && run() == 7);
    check("patch: over a line of 16", image::patchWord(0x30000, 12, before, after) == PatchResult::crosses);
    check("patch: up to the line", image::patchWord(0x30000, 15, image::code("CC"), image::code("90")) == PatchResult::done && p[15] == 0x90);
    check("patch: every byte must be known", image::patchWord(0x30000, 5, image::code("B8 ?? 00 00 00"), after) == PatchResult::differs && image::patchWord(0x30000, 5, before, image::code("B8 ?? 00 00 00")) == PatchResult::differs && run() == 7);
    check("patch: lengths must agree", image::patchWord(0x30000, 5, before, image::code("B8")) == PatchResult::crosses && image::patchWord(0x30000, 5, {}, {}) == PatchResult::crosses);
    check("patch: memory that is not there", image::patchWord(0x50000, 0, before, after) == PatchResult::differs);

    // While it changes, another thread runs the code all the time: it may only ever see the old or the new one.
    struct Run {
        int (*code)();
        std::atomic<bool> stop{false};
        std::atomic<int> other{0}, rounds{0};
    } r;
    r.code = reinterpret_cast<int (*)()>(p + 5);
    const HANDLE thread = CreateThread(
        nullptr, 0,
        [](void* a) -> DWORD {
            Run& x = *static_cast<Run*>(a);
            while (!x.stop) {
                const int v = x.code();
                if (v != 7 && v != 42) ++x.other;
                ++x.rounds;
            }
            return 0;
        },
        &r, 0, nullptr);
    bool all = thread != nullptr;
    while (thread && r.rounds < 1000) Sleep(0);
    for (int i = 0; i < 2000 && all; ++i) {
        image::Patch patch;
        all = patch.put(0x30000, 5, before, after) == PatchResult::done && patch.takeBack();
    }
    r.stop = true;
    if (thread) WaitForSingleObject(thread, INFINITE), CloseHandle(thread);
    check("patch: 2,000 times while another thread runs the code", all && r.other == 0, std::to_string(r.other) + " strange results in " + std::to_string(r.rounds) + " rounds");

    // Another program writes into the same 16 bytes all the time: a change may be refused then, but never stay behind.
    std::atomic<bool> stop{false};
    std::thread neighbour([&] {
        while (!stop) reinterpret_cast<volatile uint8_t*>(p)[15] ^= 1;
    });
    int set = 0, refused = 0, left = 0;
    for (const ULONGLONG until = GetTickCount64() + 5000; (set < 1000 || refused < 100) && GetTickCount64() < until;) {  // so often was it in the way
        image::Patch patch;
        if (patch.put(0x30000, 5, before, after) != PatchResult::done) {
            ++refused;
            continue;
        }
        ++set;
        if (!patch.takeBack() || run() != 7) ++left, p[6] = 7;
    }
    stop = true, neighbour.join();
    check("patch: taken back beside a neighbour who writes", set > 0 && left == 0, std::to_string(left) + " of " + std::to_string(set) + " stayed");
    if (refused < 100) std::printf("the neighbour was in the way only %d times\n", refused);
}

// ---- The game's words: made-up functions at the real places --------------------------------------------------------------
int g_held = 0, g_taken = 0, g_asked = 0;
bool g_heldWhileAsked = true, g_tableRight = true;
int g_language = 0;
DWORD g_slow = 0;
int64_t g_spin = 0;   // microseconds an answer takes
bool g_twin = false;  // some texts stand in two files, and now the other file is searched first
void spin(int64_t us) {
    LARGE_INTEGER rate, from, now;
    QueryPerformanceFrequency(&rate), QueryPerformanceCounter(&from);
    do QueryPerformanceCounter(&now);
    while ((now.QuadPart - from.QuadPart) * 1000000 < us * rate.QuadPart);
}
const std::string g_long = std::string(511, 'x') + "\xC3\xBC" "end";
void fakeTake(void*) { ++g_held, ++g_taken; }
void fakeGive(void*) { --g_held; }
const char* fakeText(const uint64_t* table, uint32_t hash, uint8_t one) {
    ++g_asked;
    g_heldWhileAsked = g_heldWhileAsked && g_held == 1;
    g_tableRight = g_tableRight && *table == 0xFFFFFFFF00000000ull && one == 1;
    if (g_slow) Sleep(g_slow);
    if (g_spin) spin(g_spin);
    switch (hash) {
    case 0x1111: return g_language ? "Apfel" : "Apple";
    case 0x2222: return g_language ? "Wasser" : "Water";
    case 0x3333: return "";
    case 0x4444: return nullptr;
    case 0x5555: return g_long.c_str();
    case 0x6666: return reinterpret_cast<const char*>(static_cast<uintptr_t>(0x700000000000));  // no memory there
    case 0x7777: return "Vapid";  // a maker: the same in every language
    case 0x9997:
    case 0x9998:
    case 0x9999: return g_twin ? "Dose" : "Can";
    default: return hash <= 0x10000 ? nullptr : g_language && hash % 4 == 0 ? "Ding" : "Thing";  // most names read the same
    }
}
// Three functions of ours stand where the game has its own. `textThere` off: nobody is at the place of the text, so its call faults.
void putWords(Image& game, bool textThere = true) {
    uint8_t* const lock = game.page(0xAB444B8);
    *reinterpret_cast<uint64_t*>(lock) = reinterpret_cast<uint64_t>(lock);
    vtest::standIn(game.at, 0x0004B40, &fakeTake), vtest::standIn(game.at, 0x4D9DAB0, &fakeGive), vtest::standIn(game.at, 0x375D280, &fakeText);
    if (!textThere) vtest::standAt(game.at + 0x375D280, nullptr);
    image::startAnew(), texts::startAnew();
    g_held = g_taken = g_asked = g_language = 0, g_slow = 0, g_spin = 0, g_twin = false;
    g_heldWhileAsked = g_tableRight = true;
    g_log.clear(), g_notes.clear();
}

void words() {
    {
        Image game;
        check("words: not without the game's function", !texts::available() && texts::words(0x1111).empty());
        texts::want({0x1111, 0x2222});
        check("words: then nobody waits for them either", !texts::waiting(0x1111) && !texts::waiting(0x2222));
    }
    Image game;
    putWords(game);
    check("words: the function is there", texts::available());
    check("words: the game's own", texts::words(0x1111) == "Apple");
    check("words: asked under the lock, for any table", g_heldWhileAsked && g_tableRight && g_taken == 1 && g_held == 0);
    check("words: kept", texts::words(0x1111) == "Apple" && g_asked == 1);
    check("words: none for 0", texts::words(0).empty() && g_asked == 1);
    check("words: empty and missing are none", texts::words(0x3333).empty() && texts::words(0x4444).empty() && g_asked == 3);
    check("words: what is missing is not asked again at once", texts::words(0x3333).empty() && g_asked == 3 && !texts::waiting(0x3333));
    const std::string cut = texts::words(0x5555);
    check("words: a very long one ends before a letter that does not fit", cut == std::string(511, 'x'), std::to_string(cut.size()));

    // A list in the background: some each tick.
    std::vector<uint32_t> many;
    for (uint32_t i = 0; i < 1000; ++i) many.push_back(0x20000 + i);
    g_asked = 0;
    texts::want(many);
    texts::want(many);  // twice is once
    check("words: a wish is waiting", texts::waiting(0x20000 + 999) && g_asked == 0);
    texts::tick(GetTickCount64());
    const int first = g_asked;
    check("words: at most 300 in one tick", first > 0 && first <= 300, std::to_string(first));
    int ticks = 1;
    for (; ticks < 1000 && texts::waiting(0x20000 + 999); ++ticks) texts::tick(GetTickCount64());
    check("words: all of them after some ticks", !texts::waiting(0x20000 + 999) && g_asked == 1000, std::to_string(g_asked) + " after " + std::to_string(ticks));
    check("words: from then on without asking", texts::words(0x20000 + 500) == "Thing" && g_asked == 1000);

    // A slow game: the time of a tick is the limit, not the count.
    texts::tick(GetTickCount64());
    g_slow = 2;
    check("words: a slow answer is an answer", texts::words(0x30001) == "Thing");
    const int before = g_asked;
    check("words: the next one waits for the next tick", texts::words(0x30002).empty() && texts::waiting(0x30002) && g_asked == before);
    g_slow = 0;
    texts::want({0x30003});
    texts::tick(GetTickCount64());
    check("words: and is there then", !texts::waiting(0x30002) && texts::words(0x30002) == "Thing");

    // Another language.
    const unsigned changes = texts::changes();
    texts::words(0x2222);
    g_language = 1;
    texts::tick(GetTickCount64() + 5000);
    check("words: the language is not looked at all the time", texts::changes() == changes && texts::words(0x1111) == "Apple");
    const uint64_t later = GetTickCount64() + 11000;
    for (int i = 0; i < 20 && texts::changes() == changes; ++i) texts::tick(later);  // on a busy computer one look can need more than one tick
    texts::tick(later);  // and room for what is asked for here
    check("words: another language is seen", texts::changes() == changes + 1 && texts::words(0x1111) == "Apfel");
    check("words: and all are asked anew", texts::words(0x2222) == "Wasser");
    check("words: the lock is free after all that", g_held == 0 && g_taken > 1000);

    // Faults: the lock has to be given back, names go off, the player hears of it once.
    texts::tick(later);
    check("words: a pointer to nowhere", texts::words(0x6666).empty() && g_held == 0 && !texts::available());
    check("words: off for the session", texts::words(0x7777777).empty() && texts::words(0x1111).empty());
    check("words: said once", !g_notes.empty() && g_notes.find('\n') == g_notes.size() - 1 && g_log.find("0xC0000005") != std::string::npos, g_notes + g_log);
    texts::want({0x8888888});
    texts::tick(GetTickCount64());
    check("words: no wishes any more", !texts::waiting(0x8888888));
    Image other;
    putWords(other, false);
    check("words: a fault in the function itself", texts::words(0x1111).empty() && g_taken == 1 && g_held == 0 && !texts::available());
}

// The way a call takes in the tests: the table's bytes let it through, and one other byte stops it.
int g_reached = 0;
uint64_t reached(uint64_t a, double b, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {  // two of them come on the stack
    ++g_reached;
    return a == 1 && b == 2.5 && c == 3 && d == 4 && e == 5 && f == 6 ? 77 : 0;
}
void standIns() {
    constexpr uint32_t kPlace = 0x0004B40;
    using Function = decltype(&reached);
    Image game;
    const auto call = [](uint64_t place) { return place ? reinterpret_cast<Function>(place)(1, 2.5, 3, 4, 5, 6) : 0; };
    check("stand-in: only for a row of the table", !vtest::standIn(game.at, 0x1234, &reached));
    check("stand-in: there", vtest::standIn(game.at, kPlace, &reached) && image::at(kPlace) == image::base() + kPlace);
    check("stand-in: the call ends in it, with all it was given", call(image::at(kPlace)) == 77 && g_reached == 1);
    check("stand-in: and comes back to the caller each time", call(image::atNow(kPlace)) == 77 && g_reached == 2);
    int wrong = 0;
    for (int n = 0; n < 16; ++n) {
        game.at[kPlace + n] ^= 0x40;
        image::startAnew(), g_log.clear();
        wrong += image::at(kPlace) || image::atNow(kPlace) || call(image::at(kPlace));
        game.at[kPlace + n] ^= 0x40;
    }
    check("stand-in: one wrong byte, whichever, and nothing is called", wrong == 0 && g_reached == 2, std::to_string(wrong));
    game.at[kPlace + 15] ^= 1;
    image::startAnew(), g_hookLog.clear();
    image::at(kPlace), image::at(kPlace);
    check("stand-in: the log names the place once", g_hookLog == "VINCO: game code: function \"lockTake\" at 0x0004B40 is not as expected - what needs it stays off\n", g_hookLog);
    game.at[kPlace + 15] ^= 1, ++game.at[kPlace + 16];
    image::startAnew();
    check("stand-in: the seventeenth byte is not asked for", call(image::at(kPlace)) == 77 && g_reached == 3);
    // Nobody there: a call faults as it would in the game, and is caught like one.
    uint64_t got = 5;
    unsigned long fault = 0;
    vtest::standAt(game.at + kPlace, nullptr);
    check("stand-in: nobody there, a fault", !image::guarded([&] { got = call(image::base() + kPlace); }, &fault) && fault == EXCEPTION_ACCESS_VIOLATION && got == 5 && g_reached == 3, hex(fault));
}

// Which text had words first must not decide whether another language is seen.
void language() {
    {
        Image game;
        putWords(game);
        check("language: a maker's name comes first", texts::words(0x7777) == "Vapid" && texts::words(0x2222) == "Water");
        g_language = 1;
        texts::tick(GetTickCount64() + 11000);
        check("language: seen all the same, in one look", texts::changes() == 1 && texts::words(0x2222) == "Wasser" && texts::words(0x7777) == "Vapid", texts::words(0x2222));
        g_language = 0;
        texts::tick(GetTickCount64() + 22000);
        check("language: and the way back", texts::changes() == 2 && texts::words(0x2222) == "Water");
    }
    Image game;
    putWords(game);
    std::vector<uint32_t> many{0x9997, 0x9998, 0x9999};
    for (uint32_t i = 0; i < 2000; ++i) many.push_back(0x20000 + i);
    texts::want(many);
    for (int i = 0; i < 100 && texts::waiting(many.back()); ++i) texts::tick(GetTickCount64());
    g_twin = true;
    uint64_t now = GetTickCount64();
    for (int i = 0; i < 600; ++i) texts::tick(now += 100);  // six looks
    check("language: a few texts that stand in two files are no other language", texts::changes() == 0 && texts::words(0x9999) == "Can" && !texts::waiting(many.back()), std::to_string(texts::changes()));
    for (int i = 0; i < 3000; ++i) texts::tick(now += 100);  // once round all 2,003
    check("language: once all texts are compared those few are read anew, and that is it", texts::changes() == 1 && texts::words(0x9999) == "Dose", std::to_string(texts::changes()));
    texts::want(many);
    for (int i = 0; i < 100 && texts::waiting(many.back()); ++i) texts::tick(now += 16);
    for (int i = 0; i < 6000; ++i) texts::tick(now += 100);
    check("language: and then it is quiet", texts::changes() == 1, std::to_string(texts::changes()));
    g_language = 1, g_spin = 60;  // so slow that one tick has no room for a whole look
    int ticks = 0;
    for (now += 10000; ticks < 100 && texts::changes() == 1; ++ticks) texts::tick(now += 16);
    check("language: a slow game needs some ticks, not some looks", texts::changes() == 2 && ticks < 20, std::to_string(ticks));
}

// A page is open while the background looks up the whole list. What the page shows must not wait for that.
void pageFirst() {
    for (const int64_t cost : {0, 10, 20, 700}) {
        const std::string at = " (" + std::to_string(cost) + " us a look-up)";
        Image game;
        putWords(game);
        g_spin = cost;
        std::vector<uint32_t> all;
        for (uint32_t i = 0; i < 27114; ++i) all.push_back(0x20000 + i);  // as many as the game has goods
        texts::want(all);
        texts::tick(GetTickCount64());
        const uint32_t last = all.back();
        std::string got = texts::words(last);
        int ticks = 0;
        for (; ticks < 100 && got.empty(); ++ticks) texts::tick(GetTickCount64()), got = texts::words(last);
        check("page: a name out of the background is there within two ticks" + at, got == "Thing" && ticks <= 2, std::to_string(ticks));
        if (!cost) check("page: in the same tick, because the background leaves room for it", ticks == 0, std::to_string(ticks));
        if (cost > 100) continue;
        // More than one tick can do, and all of them wait in the background already: the page asks once and looks again later.
        for (std::size_t i = 0; i < 400; ++i) texts::words(all[20000 + i]);
        std::size_t open = 1;
        for (ticks = 0; ticks < 1000 && open; ++ticks) {
            texts::tick(GetTickCount64());
            open = 0;
            for (std::size_t i = 0; i < 400; ++i) open += texts::waiting(all[20000 + i]);
        }
        // On top comes the way into our three functions, which Windows makes long (support/stand_in.h): some microseconds. The whole
        // background would take 90 ticks and more.
        check("page: 400 of them before the background" + at, ticks <= 2 + 400 * static_cast<int>(cost + 5) / 500, std::to_string(ticks));
        check("page: the background goes on" + at, texts::waiting(all[19999]));
    }
}

// ---- The user's own game file -----------------------------------------------------------------------------------------
struct GameFile {  // mapped for reading, never run
    HANDLE file = INVALID_HANDLE_VALUE, map = nullptr;
    const uint8_t* at = nullptr;
    uint64_t size = 0;
    explicit GameFile(const wchar_t* path) {
        file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER s{};
        if (file == INVALID_HANDLE_VALUE || !GetFileSizeEx(file, &s)) return;
        map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (map) at = static_cast<const uint8_t*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0));
        if (at) size = static_cast<uint64_t>(s.QuadPart);
    }
    ~GameFile() {
        if (at) UnmapViewOfFile(at);
        if (map) CloseHandle(map);
        if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    }
};
void realGame() {
    wchar_t path[1024];
    const DWORD n = GetEnvironmentVariableW(L"VINCO_GAME_EXE", path, 1024);
    if (!n || n >= 1024) return void(std::puts("not run: the tables against the real game file (VINCO_GAME_EXE is not set)"));
    const GameFile f(path);
    const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(f.at);
    if (!check("game file: readable", f.at && f.size > 0x1000 && dos->e_magic == IMAGE_DOS_SIGNATURE && static_cast<uint64_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) < f.size)) return;
    const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(f.at + dos->e_lfanew);
    if (!check("game file: a program of 64 bits", nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)) return;
    if (nt->FileHeader.TimeDateStamp != g_table.gameBuild) return void(std::printf("not run: the game file is another build (%lu)\n", nt->FileHeader.TimeDateStamp));
    check("game file: the image is as large as we say", nt->OptionalHeader.SizeOfImage == kImageSize, hex(nt->OptionalHeader.SizeOfImage));
    // Laid out as the loader does it, but only to be read: at(), atNow() and reach() then work as in the game.
    Image game;
    const IMAGE_SECTION_HEADER* const sections = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const IMAGE_SECTION_HEADER& s = sections[i];
        const uint64_t bytes = s.SizeOfRawData < s.Misc.VirtualSize || !s.Misc.VirtualSize ? s.SizeOfRawData : s.Misc.VirtualSize;
        if (!bytes || s.PointerToRawData + bytes > f.size || s.VirtualAddress + bytes > kImageSize) continue;
        if (uint8_t* const to = game.page(s.VirtualAddress, PAGE_READWRITE, static_cast<uint32_t>(bytes))) std::memcpy(to, f.at + s.PointerToRawData, static_cast<std::size_t>(bytes));
    }
    for (std::size_t i = 0; i < image::kRowCount; ++i) check(std::string("game file: ") + image::kRows[i].name, image::at(image::kRows[i].id) != 0, hex(image::kRows[i].id));
    for (std::size_t i = 0; i < image::kLinkCount; ++i) check(std::string("game file: the way to ") + image::kLinks[i].name, image::reach(image::kLinks[i].id) != 0, hex(image::kLinks[i].id));
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    g_table.log = [](const char* line) { g_hookLog += std::string(line) + "\n"; };
    vinco::hook = &g_table;
    tables();
    gate();
    reading();
    asking();
    patching();
    standIns();
    words();
    language();
    pageFirst();
    realGame();
    return vtest::finish("imagetest");
}
