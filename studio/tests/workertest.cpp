// The eight exports and the thread behind them, linked directly, on small archives made here. No arguments; it starts itself again for the two cases without fitting files.
#include "support/check.h"
#include "made_files.h"
#include "starts.h"
#include "times.h"

#include <windows.h>
#include <process.h>
#include <tlhelp32.h>

#include <atomic>
#include <chrono>
#include <limits>
#include <mutex>
#include <thread>

#include "assemble.h"
#include "memory.h"
#include "together.h"
#include "vinco_studio.h"

namespace {

using times::Clock;
using times::msSince;

made::Game* g_game = nullptr;

template <class Until> bool waitFor(const Until& until, double ms = 10000) {
    for (const auto begin = Clock::now(); !until(); std::this_thread::sleep_for(std::chrono::milliseconds(1)))
        if (msSince(begin) > ms) return false;
    return true;
}
int threads() {
    int n = 0;
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 t{sizeof t};
    for (BOOL more = Thread32First(all, &t); more; more = Thread32Next(all, &t)) n += t.th32OwnerProcessID == GetCurrentProcessId();
    CloseHandle(all);
    return n;
}

// ---------------------------------------------------------------- the sink: writes down what came
struct Shown { int texture, width, height; std::vector<uint32_t> pixels; int stateThen; Clock::time_point when; DWORD thread; int priority; size_t stack; };
std::mutex g_mutex;
std::vector<Shown> g_shown;
std::atomic<int> g_answer{1};
std::atomic<bool> g_holding{false}, g_held{false};

int sink(int texture, const uint32_t* bgra, int width, int height) {
    const auto when = Clock::now();
    void* const heap = studio::heapHere();
    {
        const std::lock_guard<std::mutex> hold(g_mutex);
        studio::useHeap(nullptr);  // this program shares its `new` with the module; what is kept here must not go with the model
        g_shown.push_back({texture, width, height, {bgra, bgra + static_cast<size_t>(width) * height}, vsState(), when, GetCurrentThreadId(), GetThreadPriority(GetCurrentThread()), times::stackThere()});
        studio::useHeap(heap);
    }
    while (g_holding) g_held = true, std::this_thread::sleep_for(std::chrono::milliseconds(1));
    g_held = false;
    return g_answer;
}
int brokenSink(int, const uint32_t*, int, int) {
    volatile int* nowhere = nullptr;
    return *nowhere;
}
std::vector<Shown> taken() {
    const std::lock_guard<std::mutex> hold(g_mutex);
    return std::move(g_shown);
}
bool turn(const wchar_t* id, int texture, float yaw = 145, float elevation = 12, float zoom = 1.45f, int fine = 0, unsigned paint = 0xB42238) {
    return vsTurn(&sink, texture, id, yaw, elevation, zoom, fine, paint) == 1;
}
bool settled() { return waitFor([] { return vsState() != 1; }); }
bool released() { return waitFor([] { return vsRelease() == 1; }); }
std::vector<uint32_t> picture(const wchar_t* id, float yaw, float elevation = 12, float zoom = 1.45f, unsigned paint = 0xB42238) {
    taken();
    turn(id, 1, yaw, elevation, zoom, 1, paint);  // fine: on a busy computer the fast ones change to one sample per point
    settled();
    std::vector<Shown> all = taken();
    return all.empty() ? std::vector<uint32_t>() : std::move(all.back().pixels);
}

// ---------------------------------------------------------------- what stands in the archives
int g_repair;             // the row of the broken body
int g_receiver;           // the row of a second rim, a part to put on
made::Bytes g_whole;      // its bytes as they should be

void makeGame(made::Game& game) {
    const int body = game.add(0, made::vehicleBody()), rim = game.add(0, made::rim()), tyre = game.add(1, made::tyre());
    made::Model large = made::vehicleBody("heavy_hi");
    for (int part = 0; part < 12; ++part) {
        made::Geometry g;
        for (int y = 0; y < 180; ++y)
            for (int x = 0; x < 180; ++x) g.at.push_back({x * 0.02f, y * 0.02f, part * 0.1f}), g.normal.push_back({0, 0, 1});
        for (uint32_t y = 0; y < 179; ++y)
            for (uint32_t x = 0; x < 179; ++x)
                for (const uint32_t i : {0u, 1u, 180u, 1u, 181u, 180u}) g.index.push_back(y * 180 + x + i);
        large.geometries.push_back(std::move(g));
    }
    const int heavy = game.add(1, large);
    const made::Parts parts = made::layOut(made::vehicleBody("broken_hi"));
    g_whole = made::pack(parts);
    made::Bytes hurt = g_whole;
    hurt.back() ^= 1;
    g_repair = game.add(0, "broken_hi", hurt, parts);
    g_receiver = game.add(1, made::rim("spare_hi")), game.add(0, made::tyre("spare2_hi"));  // enough places for the probe
    game.vehicle("broken", g_repair, -1, rim, tyre), game.vehicle("cart", body, -1, rim, tyre), game.vehicle("heavy", heavy, -1, rim, tyre);
    game.item(5, {{static_cast<int16_t>(rim), 3}});
    game.write();
}

// ---------------------------------------------------------------- the cases without fitting files, each in a process of its own
int alone(const std::string& what) {
    made::Game game;
    g_game = &game;
    makeGame(game);
    SetEnvironmentVariableW(L"VODKA_GAME_DIR", nullptr);
    SetEnvironmentVariableW(L"LARP_GAME_DIR", what == "other" ? game.folder().path().c_str() : nullptr);
    if (what == "other") {
        game.file(1)[static_cast<size_t>(game.row(2).page) * 4096 + 3] = 7;  // no resource begins there any more
        game.write();
    }
    const int before = threads();
    check(what + ": nothing said before anybody looks", std::string(vsWhy()).empty());
    check(what + ": not available", vsAvailable() == 0 && vsAvailable() == 0);
    check(what + ": the reason", std::string(vsWhy()) == (what == "other" ? "the game files are of another version than this menu knows" : "no game files found"), vsWhy());
    check(what + ": the index answers all the same", vsHas(L"cars/cart") == 1);
    check(what + ": a request is refused and starts nothing", !turn(L"cars/cart", 1) && vsState() == 0 && threads() <= before && taken().empty());
    check(what + ": release has nothing to do", vsRelease() == 1);
    return vtest::finish("workertest " + what);
}

// ---------------------------------------------------------------- the usual case
void refusals() {
    const int before = threads();
    check("version 3", vsVersion() == 3 && kVsVersion == 3 && kVsWidth == 800 && kVsHeight == 440);
    check("nothing asked yet: 0, no reason, release has nothing to do", vsState() == 0 && std::string(vsWhy()).empty() && vsRelease() == 1);
    check("vsHas", vsHas(L"cars/cart") == 1 && vsHas(L"CARS/Cart") == 1 && vsHas(L"items/00000005") == 1 && vsHas(L"cars/none") == 0 && vsHas(L"") == 0 && vsHas(nullptr) == 0 && vsHas(L"cars/ca rt") == 0);
    check("the files fit", vsAvailable() == 1, vsWhy());
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
    check("refused: no sink, no texture, no id", vsTurn(nullptr, 1, L"cars/cart", 0, 0, 1, 0, 0) == 0 && !turn(L"cars/cart", -1) && !turn(L"cars/none", 1) && !turn(nullptr, 1) && !turn(L"", 1));
    check("refused: numbers that are none", !turn(L"cars/cart", 1, kNan) && !turn(L"cars/cart", 1, kInf) && !turn(L"cars/cart", 1, 0, kNan) && !turn(L"cars/cart", 1, 0, -kInf) && !turn(L"cars/cart", 1, 0, 0, kNan) && !turn(L"cars/cart", 1, 0, 0, kInf));
    check("and no thread was started for all that", threads() <= before && vsState() == 0 && taken().empty());
}

void pictures() {
    float load = -1, view = -1;
    check("accepted", turn(L"cars/cart", 7));
    check("shown", settled() && vsState() == 2, vsWhy());
    std::vector<Shown> all = taken();
    check("one picture of the right size for the right texture", all.size() == 1 && all[0].texture == 7 && all[0].width == 800 && all[0].height == 440, std::to_string(all.size()));
    check("the state is 1 until the sink has it, and asking from inside the sink is allowed", !all.empty() && all[0].stateThen == 1);
    bool premultiplied = true;
    size_t covered = 0;
    if (!all.empty())
        for (const uint32_t p : all[0].pixels) covered += p >> 24 != 0, premultiplied = premultiplied && (p >> 16 & 255) <= p >> 24 && (p >> 8 & 255) <= p >> 24 && (p & 255) <= p >> 24;
    check("something is on it, alpha premultiplied", covered > 20000 && covered < 340000 && premultiplied, std::to_string(covered));
    vsCost(&load, &view);
    check("reading and drawing took time", load > 0 && view > 0);
    vsCost(nullptr, nullptr);
    turn(L"cars/cart", 7, 20, 5, 2, 0, 0x00FF00), settled();
    vsCost(&load, nullptr);
    check("another view and paint: nothing is read", load == 0 && vsState() == 2, std::to_string(load));
    taken();
    turn(L"cars/cart", 8, 20, 5, 2, 1), settled();
    all = taken();
    check("a fine picture", all.size() == 1 && all[0].width == 1600 && all[0].height == 880);
    turn(L"items/00000005", 9), settled();
    all = taken();
    check("an item", vsState() == 2 && all.size() == 1 && all[0].texture == 9);

    const std::vector<uint32_t> five = picture(L"cars/cart", 5);
    check("yaw goes round", !five.empty() && picture(L"cars/cart", 365) == five && picture(L"cars/cart", -355) == five && picture(L"cars/cart", 6) != five);
    check("any number is good for yaw", !picture(L"cars/cart", 1e30f).empty() && !picture(L"cars/cart", -1e30f).empty());
    check("elevation ends at 85 and -85", picture(L"cars/cart", 5, 200) == picture(L"cars/cart", 5, 85) && picture(L"cars/cart", 5, -200) == picture(L"cars/cart", 5, -85));
    check("zoom ends at 0.5 and 3", picture(L"cars/cart", 5, 12, 100) == picture(L"cars/cart", 5, 12, 3) && picture(L"cars/cart", 5, 12, -1) == picture(L"cars/cart", 5, 12, 0.5f));
    check("paint counts, its first byte does not", picture(L"cars/cart", 5, 12, 1.45f, 0xFF112233) == picture(L"cars/cart", 5, 12, 1.45f, 0x112233) && picture(L"cars/cart", 5, 12, 1.45f, 0x332211) != picture(L"cars/cart", 5, 12, 1.45f, 0x112233));
}

// Parts on and off: other pieces are another picture, what is there is not read again.
void pieces() {
    const auto ask = [](const wchar_t* id, const std::vector<VsPiece>& p, int texture = 1) { return vsTurn(&sink, texture, id, 145, 12, 1.45f, 1, 0xB42238, p.data(), static_cast<int>(p.size())) == 1 && settled() && vsState() == 2; };
    const auto last = [] { std::vector<Shown> all = taken(); return all.empty() ? std::vector<uint32_t>() : std::move(all.back().pixels); };
    const VsPiece on = made::piece(g_game->row(g_receiver), kVsBody, studio::boneHash("wheel_x"));
    VsPiece root = made::piece(g_game->row(1), kVsRoot);
    std::fill(std::begin(root.zone), std::end(root.zone), 0x80FF0000u);
    const std::vector<uint32_t> bare = picture(L"cars/cart", 145);
    float load = 0;
    check("a part comes on", ask(L"cars/cart", {on}) && (vsCost(&load, nullptr), load > 0), vsWhy());
    const std::vector<uint32_t> with = last();
    check("and changes the picture", !with.empty() && with != bare);
    check("the same again: nothing is made anew", ask(L"cars/cart", {on}) && (vsCost(&load, nullptr), load == 0) && last() == with);
    VsPiece hide{};
    hide.kind = kVsHide, hide.bone = studio::boneHash("chassis");
    check("what a part hides goes", ask(L"cars/cart", {on, hide}) && last() != with, vsWhy());
    check("off again: the picture of before", picture(L"cars/cart", 145) == bare);
    check("a weapon that is not in the index, with its pieces", vsHas(L"items/ABCDEF01") == 0 && ask(L"items/ABCDEF01", {root}), vsWhy());
    check("in its colours", [&] { int red = 0; for (const uint32_t p : last()) red += (p >> 16 & 255) > 2 * (p >> 8 & 255) + 20; return red > 1000; }());
    check("refused: without pieces, no weapon, too many, none where some are said", !turn(L"items/ABCDEF01", 1) && !ask(L"items/ABCDEFG1", {root}) && !ask(L"cars/none", {root}) && !ask(L"cars/cart", std::vector<VsPiece>(kVsMostPieces + 1, on)) &&
          vsTurn(&sink, 1, L"cars/cart", 0, 0, 1, 0, 0, nullptr, 3) == 0 && vsTurn(&sink, 1, L"cars/cart", 0, 0, 1, 0, 0, &on, -1) == 0);
    check("nothing is missing on it", vsState() == 2 && std::string(vsWhy()).empty(), vsWhy());
    VsPiece off = made::piece(g_game->row(2), kVsPart);
    off.bone = studio::boneHash("wap_nowhere");
    check("a part without its socket: the rest is shown, and it says so", ask(L"items/ABCDEF01", {root, off}) && std::string(vsWhy()) == "a part has no socket", vsWhy());
    check("without that part there is nothing to say", ask(L"items/ABCDEF01", {root}) && std::string(vsWhy()).empty(), vsWhy());
    VsPiece lost = root;
    lost.page += 9999;
    vsTurn(&sink, 1, L"items/ABCDEF02", 0, 0, 1, 0, 0, &lost, 1), settled();
    check("a weapon whose body is not there: the reason", vsState() == -1 && std::string(vsWhy()).rfind("this weapon: cannot be read (", 0) == 0, vsWhy());
    int bad = 0;
    for (int i = 0; i < 60; ++i) {  // quick changes: the last one counts
        for (int k = 0; k < 4; ++k) {
            const std::vector<VsPiece> p = (i + k) % 2 ? std::vector<VsPiece>{on} : std::vector<VsPiece>{on, hide};
            vsTurn(&sink, 100 + k, L"cars/cart", 145, 12, 1.45f, 1, 0xB42238, p.data(), static_cast<int>(p.size()));
        }
        settled();
        const std::vector<Shown> all = taken();
        bad += vsState() != 2 || all.empty() || all.back().texture != 103 || (i % 2 == 0) != (all.back().pixels == with);
    }
    check("sixty quick changes end with the newest set", bad == 0, std::to_string(bad));
}

void newestWins() {
    taken();
    g_holding = true;
    turn(L"cars/cart", 1);
    waitFor([] { return g_held.load(); });
    for (int texture = 2; texture <= 9; ++texture) turn(L"cars/cart", texture, static_cast<float>(texture));
    check("a request waits behind the sink", vsState() == 1);
    g_holding = false;
    bool never = true;
    waitFor([&] {
        const std::lock_guard<std::mutex> hold(g_mutex);
        const int state = vsState();
        never = never && (state == 1 || (state == 2 && g_shown.size() == 2));
        return state == 2;
    });
    std::vector<Shown> all = taken();
    check("the same model: what was being drawn is shown, then only the newest", all.size() == 2 && all[0].texture == 1 && all[1].texture == 9, std::to_string(all.size()));
    check("never 2 while a newer request waits", never);

    // while the heavy one is read, put together, copied and drawn, another one is wanted: how long until the thread is free for that?
    turn(L"cars/heavy", 2), settled(), taken();
    float load = 0, view = 0;
    vsCost(&load, &view);
    int wrong = 0, late = 0;
    double longest = 0, longestAt = 0;
    constexpr int kRounds = 40;
    for (int round = 0; round < kRounds; ++round) {
        const double after = (load + view) * round / kRounds;
        const double least = times::best(20, [&] {
            turn(L"cars/cart", 1), settled(), taken();
            const auto begin = Clock::now();
            turn(L"cars/heavy", 2);
            while (msSince(begin) < after) YieldProcessor();
            const auto asked = Clock::now();
            turn(L"items/00000005", 3);
            settled();
            all = taken();
            const bool good = !all.empty() && all.back().texture == 3 && vsState() == 2;
            wrong += !good;
            for (const Shown& s : all) late += s.texture == 2 && s.when > asked + std::chrono::milliseconds(1);
            vsCost(&load, &view);
            return good ? std::chrono::duration<double, std::milli>(all.back().when - asked).count() - load - view : 1e9;
        });
        if (least > longest) longest = least, longestAt = after;
        if (longest > 20) break;  // no need to be patient again
    }
    std::printf("another model is wanted: the old one is given up after %.1f ms at most\n", longest);
    check("another model: the old one is cut off, never shown, and the new one comes", wrong == 0 && late == 0, std::to_string(wrong) + " " + std::to_string(late));
    check("within 20 ms, whatever is being done", longest <= 20, std::to_string(longest) + " ms, " + std::to_string(longestAt) + " ms after the start");
}

// All starts and ends of threads go through one lock of the process. On a full computer somebody may hold it for a second: a thread of the game without a processor is enough.
void slowStarts() {
    constexpr const wchar_t* kIds[] = {L"cars/cart", L"cars/cart", L"cars/heavy", L"cars/heavy", L"items/00000005", L"cars/cart"};
    constexpr int kAll = static_cast<int>(std::size(kIds));
    int came = 0, ended = 0, started = 0;
    double longest = 0;
    bool after = false;
    for (int tries = 0; came < kAll && tries < 3; ++tries) {  // a thread of the system's own can take the place that is meant for the worker
        released();
        const int before = starts::g_count;
        {
            const starts::Gate gate(1);  // the worker can start, no helper can
            for (came = 0; came < kAll && turn(kIds[came], 1, static_cast<float>(came)) && settled() && vsState() == 2;) ++came;
            for (int i = 0; i < 20; ++i) {
                const auto t = Clock::now();
                ended += vsRelease();
                longest = std::max(longest, msSince(t));
            }
            turn(kIds[0], 1);  // takes the release back
        }
        after = settled() && vsState() == 2;
        for (int i = 0; i < 20; ++i) turn(kIds[i % kAll], 1, static_cast<float>(i)), settled();
        after = released() && after;
        started = starts::g_count - before;
    }
    taken();
    check("pictures come, of other models as well, while no helper can even start", came == kAll, std::to_string(came));
    check("a release does not wait for them, and it is not over before they are", longest < 20 && (ended == 0 || studio::helpersHere() == 0) && after, std::to_string(longest) + " ms, " + std::to_string(ended));
    check("the helpers are started once until a release", started <= 2 * (1 + studio::helpersHere()), std::to_string(started));  // twice: the one that was taken back sent them home
}

// In the game this thread stands behind the game's own threads, and those may want every processor. Then such a thread gets one now and then, for a moment.
void fullComputer() {
    turn(L"cars/cart", 1), settled();
    std::vector<Shown> all = taken();
    if (!check("a picture to begin with", all.size() == 1)) return;
    check("its stack is there from the beginning: with no memory left it cannot run out of it", all[0].stack >= 64 * 1024, std::to_string(all[0].stack));
    check("the sink is called with a usual priority: it may take a lock that the game's drawing waits for", all[0].priority >= THREAD_PRIORITY_NORMAL, std::to_string(all[0].priority));
    {
        const HANDLE thread = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, all[0].thread);  // it stays the same until a release
        const times::FullComputer full;
        double behind = 0, inTurn = 0;  // when it was seen first
        const auto begin = Clock::now();
        for (int i = 0; i < 3; ++i) {
            turn(L"cars/heavy", 1);
            while (vsState() == 1 && msSince(begin) < 10000) {
                const int priority = GetThreadPriority(thread);
                if (!behind && priority == THREAD_PRIORITY_BELOW_NORMAL) behind = msSince(begin);
                if (!inTurn && behind && priority == THREAD_PRIORITY_NORMAL) inTurn = msSince(begin);
                Sleep(0);
            }
        }
        CloseHandle(thread);
        check("it works behind everything else, and takes its turn when somebody has waited 50 ms for a picture", behind > 0 && inTurn >= 30,  // the clock behind the 50 has steps of 16
              std::to_string(behind) + ", " + std::to_string(inTurn));
    }

    float load = 0, view = 0;
    const double pictures = times::best(2500, [&] {
        released();
        const times::FullComputer full;
        const auto begin = Clock::now();
        turn(L"cars/heavy", 1), settled();
        const double first = msSince(begin);
        vsCost(&load, &view);
        for (int i = 0; i < 10; ++i) turn(L"cars/heavy", 1, static_cast<float>(i)), settled();
        std::printf("full computer: the first picture after %.0f ms (read in %.0f, drawn in %.0f), eleven after %.0f ms\n", first, load, view, msSince(begin));
        return msSince(begin);
    });
    check("eleven pictures of a heavy model on a full computer in 2.5 s", pictures <= 2500 && vsState() == 2, std::to_string(pictures) + " ms");

    int wrong = 0;
    const double late = times::best(2, [&] {
        int late = 0;
        double longest = 0;
        for (int round = 0; round < 30; ++round) {
            turn(round % 3 ? L"cars/heavy" : L"cars/cart", 1);
            for (const auto begin = Clock::now(); msSince(begin) < round * 4;) YieldProcessor();
            const times::FullComputer full;
            const auto begin = Clock::now();
            wrong += !released();
            longest = std::max(longest, msSince(begin)), late += msSince(begin) > 100;
        }
        std::printf("full computer: released after %.0f ms at most, %d of 30 times after more than 100 ms\n", longest, late);
        return late;
    });
    check("released in the middle of the work: over after 100 ms on a full computer, too (late twice at most in 30 times)", late <= 2 && wrong == 0, std::to_string(late));
}

void failures() {
    float load = 0, view = 0;
    turn(L"cars/cart", 1), settled();
    vsCost(&load, &view);
    check("a model that cannot be read", turn(L"cars/broken", 2) && settled() && vsState() == -1 && std::string(vsWhy()) == "cars/broken: cannot be read (wrong checksum)", vsWhy());
    const char* text = vsWhy();
    float loadNow = 0, viewNow = 0;
    vsCost(&loadNow, &viewNow);
    check("cost stays that of the last picture", loadNow == load && viewNow == view);
    // the file is good now, but nobody looks again
    made::Bytes& file = g_game->file(0);
    std::copy(g_whole.begin(), g_whole.end(), file.begin() + static_cast<ptrdiff_t>(g_game->row(g_repair).page) * 4096);
    released();
    check("released: state 0, no reason", vsState() == 0 && std::string(vsWhy()).empty());
    check("the text of before is still good", std::string(text) == "cars/broken: cannot be read (wrong checksum)");
    turn(L"cars/broken", 2), settled();
    taken();
    g_game->write();
    bool remembered = true;
    for (int i = 0; i < 100; ++i) remembered = remembered && turn(L"cars/broken", 2) && vsState() == -1;
    check("it is remembered: asked again it fails at once", remembered && taken().empty());
    check("another model works", turn(L"cars/cart", 3) && settled() && vsState() == 2 && std::string(vsWhy()).empty());
    check("and then the first may try again", turn(L"cars/broken", 4) && settled() && vsState() == 2, vsWhy());

    g_answer = 0;
    check("a sink that does not take the picture", turn(L"cars/cart", 5) && settled() && vsState() == -1 && std::string(vsWhy()) == "the picture was not taken", vsWhy());
    g_answer = 1;
    check("the model stays for the next try", turn(L"cars/cart", 5) && settled() && vsState() == 2 && (vsCost(&load, nullptr), load == 0));

    check("a fault inside ends no game", vsTurn(&brokenSink, 1, L"cars/cart", 0, 0, 1, 0, 0) == 1 && settled() && vsState() == -1 && std::string(vsWhy()) == "an internal fault", vsWhy());
    check("and the next model works", turn(L"items/00000005", 1) && settled() && vsState() == 2);

    // from here on it is broken again, for hammer()
    made::Bytes hurt = g_whole;
    hurt[20] ^= 1;
    std::copy(hurt.begin(), hurt.end(), file.begin() + static_cast<ptrdiff_t>(g_game->row(g_repair).page) * 4096);
    released();
    g_game->write();
    turn(L"cars/broken", 1), settled();
    check("broken again", vsState() == -1);
}

void releasing() {
    released();
    const int before = threads();
    g_holding = true;
    turn(L"cars/cart", 1);
    waitFor([] { return g_held.load(); });
    int first = 1;
    double longest = 0;
    for (int i = 0; i < 50; ++i) {
        const auto t = Clock::now();
        first = first && vsRelease() == 0;
        longest = std::max(longest, msSince(t));
    }
    check("release does not wait for a sink that takes its time", first == 1 && longest < 20 && vsState() == 0, std::to_string(longest) + " ms");
    g_holding = false;
    check("afterwards it ends and its thread is gone", released() && waitFor([&] { return threads() <= before; }, 2000) && vsState() == 0);
    float load = 0;
    check("a new request starts afresh", turn(L"cars/cart", 1) && settled() && vsState() == 2 && (vsCost(&load, nullptr), load > 0));

    int bad = 0;
    for (int i = 0; i < 200; ++i) {
        taken();
        turn(i % 3 ? L"cars/cart" : L"cars/heavy", 1);
        std::this_thread::sleep_for(std::chrono::microseconds(i % 7 * 300));
        for (int n = 0; n <= i % 3; ++n) vsRelease();
        const auto t = Clock::now();
        bool accepted = turn(L"items/00000005", 2);  // takes the release back, whatever the thread is doing
        while (!accepted && msSince(t) < 200) accepted = turn(L"items/00000005", 2);
        bad += !accepted || !settled() || vsState() != 2;
        const std::vector<Shown> all = taken();
        bad += all.empty() || all.back().texture != 2;
    }
    check("200 releases that are taken back", bad == 0, std::to_string(bad));
}

void hammer() {
    std::atomic<int> refused{0}, strange{0};
    const auto body = [&](int seed) {
        const wchar_t* ids[] = {L"cars/cart", L"items/00000005", L"cars/heavy", L"cars/broken", L"cars/none"};
        for (int i = 0; i < 1500; ++i) {
            const int k = (i * 7 + seed * 3) % 23;
            if (k == 5) vsRelease();
            else refused += !turn(ids[k % 5], 1 + k, static_cast<float>(i), static_cast<float>(k)) && k % 5 != 4;
            const int state = vsState();
            strange += state < -1 || state > 2;
            const std::string why = vsWhy();
            strange += why.size() > 199;
            if (i % 50 == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    std::vector<std::thread> all;
    for (int i = 0; i < 4; ++i) all.emplace_back(body, i);
    for (std::thread& t : all) t.join();
    taken();
    check("four threads at once, releases in between", strange == 0 && refused < 60, std::to_string(refused));
    check("then a request ends at 2", turn(L"cars/cart", 44) && settled() && vsState() == 2 && [] { const auto all = taken(); return !all.empty() && all.back().texture == 44; }(), vsWhy());
}

}  // namespace

const studio::Index& studio::builtIndex() {
    static const Index index = g_game->index();
    return index;
}

int main(int count, char** words) {
    if (count == 3 && std::string(words[1]) == "--alone") return alone(words[2]);
    if (count != 1) return 2;
    for (const char* what : {"none", "other"}) check(std::string("without fitting files: ") + what, _spawnl(_P_WAIT, words[0], "workertest", "--alone", what, nullptr) == 0);
    starts::withoutConsole();
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);  // the module's threads work below normal: even so no compiler that runs beside this test may stop them

    made::Game game;
    g_game = &game;
    makeGame(game);
    SetEnvironmentVariableW(L"LARP_GAME_DIR", game.folder().path().c_str());
    refusals();
    pictures();
    pieces();
    newestWins();
    slowStarts();
    fullComputer();
    failures();
    releasing();
    hammer();
    check("released at the end", released());
    return vtest::finish("workertest");
}
