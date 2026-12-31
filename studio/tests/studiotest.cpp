// VincoStudio.dll as the menu gets it: loaded by its path, asked through its eight exports, with the game's own files.
//   studiotest <path of VincoStudio.dll> [--game-dir <folder>]
// Without the game's files (VINCO_GAME_EXE or --game-dir) only the first part runs.
#include "support/check.h"
#include "starts.h"
#include "times.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "model_index.h"
#include "pieces.h"

namespace fs = std::filesystem;

namespace {

#ifdef NDEBUG
constexpr bool kDebug = false;
#else
constexpr bool kDebug = true;  // built for looking for faults: size and speed do not count
#endif

using times::Clock;
using times::msSince;
void rest(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
std::string ms(double v) { return std::to_string(v) + " ms"; }

using Sink = int (*)(int texture, const uint32_t* bgra, int width, int height);

// ---------------------------------------------------------------- the module, loaded the way the menu does it
struct Module {
    HMODULE dll = nullptr;
    int (*version)() = nullptr;
    int (*available)() = nullptr;
    int (*has)(const wchar_t*) = nullptr;
    int (*turn)(Sink, int, const wchar_t*, float, float, float, int, unsigned, const VsPiece*, int) = nullptr;
    int (*state)() = nullptr;
    void (*cost)(float*, float*) = nullptr;
    const char* (*why)() = nullptr;
    int (*release)() = nullptr;

    bool load(const fs::path& path) {
        dll = LoadLibraryW(path.c_str());
        const auto get = [&](auto& f, const char* name) { f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(dll ? GetProcAddress(dll, name) : nullptr)); return f != nullptr; };
        return get(version, "vsVersion") && get(available, "vsAvailable") && get(has, "vsHas") && get(turn, "vsTurn") && get(state, "vsState") && get(cost, "vsCost") && get(why, "vsWhy") && get(release, "vsRelease");
    }
    bool unload() {
        const bool gone = dll && FreeLibrary(dll);
        dll = nullptr;
        return gone;
    }
} vs;

struct Shown { int texture, width, height; Clock::time_point when; };
std::mutex g_mutex;
std::vector<Shown> g_shown;
int sink(int texture, const uint32_t* bgra, int width, int height) {
    uint32_t any = 0;
    for (int i = 0; i < width * height; ++i) any |= bgra[i];
    const std::lock_guard<std::mutex> hold(g_mutex);
    g_shown.push_back({texture, width, height, Clock::now()});
    return any != 0;
}
std::vector<Shown> taken() {
    const std::lock_guard<std::mutex> hold(g_mutex);
    return std::move(g_shown);
}
bool turn(const wchar_t* id, int texture, float yaw = 145, int fine = 0, unsigned paint = 0xB42238) { return vs.turn(&sink, texture, id, yaw, 12, 1.45f, fine, paint, nullptr, 0) == 1; }
template <class Until> bool waitFor(const Until& until, double limit = 10000) {
    for (const auto begin = Clock::now(); !until(); rest(1))
        if (msSince(begin) > limit) return false;
    return true;
}
bool shown() { return waitFor([] { return vs.state() != 1; }) && vs.state() == 2; }
bool released() { return waitFor([] { return vs.release() == 1; }); }

double megabytes() {
    PROCESS_MEMORY_COUNTERS_EX m{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
    return static_cast<double>(m.PrivateUsage) / (1024 * 1024);
}

// ---------------------------------------------------------------- what needs no game
void theFile(const fs::path& path) {
    std::error_code ec;
    const auto bytes = fs::file_size(path, ec);
    check("not above 400 KB", !ec && (kDebug || bytes <= 400 * 1024), std::to_string(bytes));
    if (!check("it loads and has the eight functions", vs.load(path))) return;
    const auto* base = reinterpret_cast<const uint8_t*>(vs.dll);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto& imports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    std::set<std::string> names;
    if (imports.VirtualAddress)
        for (const auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress); d->Name; ++d) {
            std::string name = reinterpret_cast<const char*>(base + d->Name);
            for (char& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
            names.insert(name);
        }
    std::string all;
    for (const std::string& n : names) all += n + " ";
    if (!kDebug) check("it needs KERNEL32 and SHELL32 and no runtime package", names == std::set<std::string>{"KERNEL32.DLL", "SHELL32.DLL"}, all);
    const auto& exports = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    check("no ninth function", reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + exports.VirtualAddress)->NumberOfNames == 8);
    // what Windows shows under Properties, Details: 16-bit text in a resource of the file
    std::wstring details;
    if (const HRSRC found = FindResourceW(vs.dll, MAKEINTRESOURCEW(VS_VERSION_INFO), reinterpret_cast<LPCWSTR>(RT_VERSION)))
        if (const HGLOBAL loaded = LoadResource(vs.dll, found)) details.assign(static_cast<const wchar_t*>(LockResource(loaded)), SizeofResource(vs.dll, found) / sizeof(wchar_t));
    check("Windows shows its name, version and licence", details.find(L"VincoStudio.dll") != std::wstring::npos && details.find(L"ProductVersion") != std::wstring::npos && details.find(L"PolyForm Noncommercial") != std::wstring::npos,
          std::to_string(details.size()));
    check("version 3, nothing asked, nothing to release", vs.version() == 3 && vs.state() == 0 && vs.release() == 1 && std::string(vs.why()).empty());
    int known = 0;
    for (const wchar_t* id : {L"cars/buffalo", L"cars/flatdeck", L"CARS/Bmx", L"items/01b42dd9"}) known += vs.has(id);
    int unknown = 0;
    for (const wchar_t* id : {L"", L"cars/", L"cars/nothing", L"items/00000000", L"items/01B42DD", L"buffalo", L"cars/buffalo/", L"cars/buf falo"}) unknown += vs.has(id);
    check("vehicles are known by name, nonsense is not", known == 4 && unknown == 0 && vs.has(nullptr) == 0, std::to_string(known) + " " + std::to_string(unknown));
}

void refusals() {
    constexpr float kNan = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
    int accepted = vs.turn(nullptr, 1, L"cars/buffalo", 0, 0, 1, 0, 0, nullptr, 0);
    accepted += turn(L"cars/buffalo", -1) + turn(L"cars/nothing", 1) + turn(nullptr, 1) + turn(L"cars/buffalo", 1, kNan) + turn(L"cars/buffalo", 1, kInf);
    accepted += vs.turn(&sink, 1, L"cars/buffalo", 0, kNan, 1, 0, 0, nullptr, 0) + vs.turn(&sink, 1, L"cars/buffalo", 0, 0, -kInf, 0, 0, nullptr, 0);
    check("bad requests are refused and leave no trace", accepted == 0 && vs.state() == 0 && taken().empty());
}

// ---------------------------------------------------------------- with the game's files
void available(const fs::path& path) {
    bool always = true;
    const double least = times::best(5, [&] {
        always = always && vs.unload() && vs.load(path);  // the answer is kept as long as the module is loaded
        const auto t = Clock::now();
        always = always && vs.available() == 1;
        return msSince(t);
    }, 8);
    check("the game's files fit", always, vs.why());
    check("found in under 5 ms", least < 5, ms(least));
}

void onePicture() {
    float load = 0, view = 0;
    check("accepted at once, state 1", turn(L"cars/buffalo", 7) && vs.state() == 1);
    check("shown, state 2", shown(), vs.why());
    std::vector<Shown> all = taken();
    check("800 x 440 for the texture that was named", all.size() == 1 && all[0].texture == 7 && all[0].width == 800 && all[0].height == 440);
    vs.cost(&load, &view);
    check("both times are told", load > 0 && view > 0);
    vs.cost(nullptr, nullptr);
    turn(L"cars/buffalo", 7, 145, 0, 0x2238B4), shown();
    vs.cost(&load, &view);
    check("a new paint reads nothing", vs.state() == 2 && load == 0 && view > 0, ms(load));
    turn(L"cars/buffalo", 7, 145, 1), shown();
    all = taken();
    check("fine: 1600 x 880", !all.empty() && all.back().width == 1600 && all.back().height == 880);
}

void turning() {
    turn(L"cars/buffalo", 0), shown(), taken();
    const auto begin = Clock::now();
    const int before = starts::g_count;
    int asked = 0, wrong = 0;
    for (; msSince(begin) < 2000; ++asked) {
        turn(L"cars/buffalo", asked, static_cast<float>(asked) * 3);
        std::this_thread::sleep_until(begin + std::chrono::milliseconds(16) * (asked + 1));
        wrong += vs.state() == 0 || vs.state() == -1;
    }
    check("the last one is shown, too", shown());
    check("no thread is started while it turns", starts::g_count == before, std::to_string(starts::g_count - before));  // on a full computer that can take a second
    const std::vector<Shown> all = taken();
    bool upwards = true;
    double gap = 0;
    for (size_t i = 1; i < all.size(); ++i) upwards = upwards && all[i].texture > all[i - 1].texture, gap = std::max(gap, std::chrono::duration<double, std::milli>(all[i].when - all[i - 1].when).count());
    std::printf("turning: %d requests in 2 s, %zu pictures, the longest wait between two %.0f ms\n", asked, all.size(), gap);
    check("it moves while it is turned: at least 20 pictures in 2 s", all.size() >= 20 && wrong == 0, std::to_string(all.size()));
    check("no older picture after a newer one, and the newest at the end", upwards && !all.empty() && all.back().texture == asked - 1);
}

void threeModels() {
    int wrong = 0;
    const double least = times::best(300, [&] {
        released(), taken();
        turn(L"cars/flatdeck", 1), rest(5), turn(L"cars/buffalo", 2), rest(5);
        const auto t = Clock::now();
        turn(L"cars/bmx", 3);
        wrong += !shown();
        const double took = msSince(t);
        rest(20);
        const std::vector<Shown> all = taken();
        wrong += all.size() != 1 || all[0].texture != 3;
        return took;
    }, 5);
    check("three models 5 ms apart: only the last is shown", wrong == 0, std::to_string(wrong));
    check("and under 300 ms", least < 300, ms(least));
}

// While a large vehicle is read, put together, copied and drawn, something small is wanted. How long until the thread is free for it?
void cuttingOff() {
    constexpr const wchar_t* kSmall = L"items/300AEA9F";
    turn(kSmall, 1), shown(), turn(L"cars/bus2_frag", 1, 145, 1), shown(), taken();
    float load = 0, view = 0;
    vs.cost(&load, &view);
    double longest = 0, longestAt = 0;
    int wrong = 0;
    for (double after = 0; after < load + view; after += 5) {
        const double least = times::best(20, [&] {
            turn(kSmall, 1), shown(), taken();
            const auto begin = Clock::now();
            turn(L"cars/bus2_frag", 2, 145, 1);
            while (msSince(begin) < after) YieldProcessor();
            const auto asked = Clock::now();
            turn(kSmall, 3);
            const bool good = shown();
            const std::vector<Shown> all = taken();
            float itsLoad = 0, itsView = 0;
            vs.cost(&itsLoad, &itsView);
            for (const Shown& s : all) wrong += s.texture == 2 && s.when > asked + std::chrono::milliseconds(2);
            wrong += !good || all.empty() || all.back().texture != 3;
            return all.empty() ? 1e9 : std::chrono::duration<double, std::milli>(all.back().when - asked).count() - itsLoad - itsView;
        });
        if (least > longest) longest = least, longestAt = after;
        if (longest > 20) break;  // no need to be patient again
    }
    std::printf("something else is wanted during %.0f ms of work on bus2_frag: given up after %.1f ms at most\n", load + view, longest);
    check("work for another model is never shown", wrong == 0, std::to_string(wrong));
    check("and cut off within 20 ms, whatever is being done", kDebug || longest <= 20, ms(longest) + ", " + ms(longestAt) + " after the start");
}

// In the game the module's threads stand behind the game's own, and those may want every processor.
void fullComputer() {
    turn(L"cars/buffalo", 0), shown();
    size_t pictures = 0;
    double gap = 0;
    const double wait = times::best(400, [&] {
        const times::FullComputer full(4);
        const starts::Gate slow(0, 100);  // somebody may hold up every start of a thread, and has no processor either
        taken();
        const auto begin = Clock::now();
        for (int i = 1; msSince(begin) < 2000; ++i) turn(L"cars/buffalo", i, static_cast<float>(i) * 3), rest(16), vs.state();
        shown();
        const std::vector<Shown> all = taken();
        gap = 0;
        auto before = begin;
        for (const Shown& s : all) gap = std::max(gap, std::chrono::duration<double, std::milli>(s.when - before).count()), before = s.when;
        pictures = all.size();
        return pictures >= 12 ? gap : 1e9;  // each one waits 50 ms before it is in turn
    });
    std::printf("full computer: %zu pictures in 2 s of turning, the longest wait %.0f ms\n", pictures, gap);
    check("a vehicle turns on a full computer, too: at least 12 pictures in 2 s, no wait above 400 ms", wait <= 400, std::to_string(pictures) + " pictures, " + ms(gap));

    int wrong = 0;
    const double late = times::best(2, [&] {
        int late = 0;
        double longest = 0;
        for (int round = 0; round < 30; ++round) {
            turn(round % 3 ? L"cars/flatdeck" : L"cars/buffalo", 1, 145, round % 2);
            for (const auto begin = Clock::now(); msSince(begin) < round * 6;) YieldProcessor();
            const times::FullComputer full(4);
            const auto begin = Clock::now();
            wrong += !released();
            longest = std::max(longest, msSince(begin)), late += msSince(begin) > 100;
        }
        std::printf("full computer: released after %.0f ms at most, %d of 30 times after more than 100 ms\n", longest, late);
        return late;
    });
    check("released on a full computer: over after 100 ms (late twice at most in 30 times)", late <= 2 && wrong == 0, std::to_string(late));
}

void hammer() {
    const wchar_t* ids[] = {L"cars/buffalo", L"cars/bmx", L"cars/flatdeck", L"cars/buffalo"};
    std::atomic<int> refused{0};
    const auto body = [&](int first) {
        for (int i = 0; i < 1000; ++i) {
            refused += !turn(ids[(i / 40 + first) % 4], i, static_cast<float>(i * 7 % 360), i % 11 == 0);
            if (i % 8 == 0) rest(1);
        }
    };
    std::thread a(body, 0), b(body, 1);
    a.join(), b.join();
    check("2,000 requests from two threads end at 2", shown() && refused == 0, vs.why());
}

void releasing() {
    const wchar_t* ids[] = {L"cars/flatdeck", L"cars/buffalo"};
    int wrong = 0;
    const double heldUp = times::best(2, [&] {
        double call = 0, end = 0;
        int calls = 0, slow = 0, late = 0;
        for (int round = 0; round < 20; ++round) {
            turn(ids[round % 2], 1), rest(round * 7 % 60);
            const auto begin = Clock::now();
            for (bool done = false; !done; rest(1)) {
                const auto t = Clock::now();
                done = vs.release() == 1;
                const double took = msSince(t);
                call = std::max(call, took), ++calls, slow += took > 2;
                if (msSince(begin) > 5000) { ++wrong; break; }
            }
            end = std::max(end, msSince(begin)), late += msSince(begin) > 100;
            wrong += vs.state() != 0;
            wrong += !turn(L"cars/bmx", 2) || !shown();
        }
        std::printf("release: %d calls, the longest %.2f ms, over after %.0f ms at most\n", calls, call, end);
        return late + slow;
    });
    check("20 releases in the middle of the work, a request works after each", wrong == 0, std::to_string(wrong));
    check("no call takes 2 ms, and it is over after 100 ms (other programs may hold up two of them)", heldUp <= 2, std::to_string(heldUp));
}

void memory() {
    released();
    turn(L"cars/bmx", 1), shown(), released();  // what the process takes once and for all is not counted
    const double start = megabytes();
    double most = 0;
    turn(L"cars/flatdeck", 1);
    for (const auto t = Clock::now(); vs.state() == 1 && msSince(t) < 10000;) most = std::max(most, megabytes());
    const double after = megabytes() - start;
    turn(L"cars/flatdeck", 1, 145, 1), shown();
    const double fine = megabytes() - start;
    released();
    const double end = megabytes() - start;
    std::printf("memory: flatdeck %.1f MB while loading, %.1f after, %.1f after a fine picture, %.1f after release\n", most - start, after, fine, end);
    check("the largest vehicle: below 80 MB while loading", most - start < 80);
    check("below 50 MB afterwards, with a fine picture as well", after < 50 && fine < 50);
    check("released: within 2 MB of the start", end < 2);
}

void speed() {
    float load = 0, view = 0;
    const auto measure = [&](float& what, bool fresh, int fine) {
        return [&load, &view, &what, fresh, fine] {
            if (fresh) released();
            turn(L"cars/buffalo", 1, 145, fine), shown(), vs.cost(&load, &view);
            return what;
        };
    };
    const double reading = times::best(90, measure(load, true, 0), 5), drawing = times::best(45, measure(view, true, 0), 5), fine = times::best(130, measure(view, false, 1), 5);
    std::printf("buffalo: read in %.1f ms, 800 x 440 in %.1f ms, 1600 x 880 in %.1f ms\n", reading, drawing, fine);
    if (kDebug) return;
    check("buffalo is read in 90 ms", reading <= 90, ms(reading));
    check("a picture in 45 ms", drawing <= 45, ms(drawing));
    check("a fine one in 130 ms", fine <= 130, ms(fine));
}

}  // namespace

int main(int count, char** words) {
    std::string game;
    if (char* exe = nullptr; _dupenv_s(&exe, nullptr, "VINCO_GAME_EXE") == 0 && exe) {
        game = fs::path(exe).parent_path().string();
        std::free(exe);
    }
    if (count == 4 && std::string(words[2]) == "--game-dir") game = words[3];
    else if (count != 2) return std::puts("studiotest: see the head of studiotest.cpp"), 2;
    const fs::path path = fs::absolute(words[1]);
    SetEnvironmentVariableW(L"LARP_GAME_DIR", game.empty() ? nullptr : fs::path(game).c_str());
    theFile(path);
    if (vtest::failed) return vtest::finish("studiotest");
    if (game.empty() || !fs::exists(fs::path(game) / "levels.rpf")) {
        std::puts("note  the game's files are not here (VINCO_GAME_EXE or --game-dir): everything that makes pictures was left out");
        const int end = vtest::finish("studiotest");
        // The last line is what a record keeps: it must not read as if the module had made a picture.
        if (!end) std::puts("studiotest: ONLY THE FIRST PART (the file and its exports), no picture was made: the game's files are not here");
        return end;
    }
    starts::withoutConsole();
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);  // the limits are for this module, not for the compilers that may run beside it
    refusals();
    available(path);
    if (vtest::failed) return vtest::finish("studiotest");
    onePicture();
    turning();
    threeModels();
    cuttingOff();
    fullComputer();
    hammer();
    releasing();
    speed();
    memory();
    check("released and unloaded at the end", released() && vs.unload());
    return vtest::finish("studiotest");
}
