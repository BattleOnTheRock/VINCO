// Small helpers without the game: money, angles, cutting a text, the largest spot in a mask, the map's fog, ending the program.
// The last part starts this program again: that copy owns a window far outside of the screens and is asked to end itself.
#include <windows.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include "../menu/features/small.h"
#include "../menu/file_core.h"
#include "../sdk/vinco/calls.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/run_program.h"

namespace vhmapcheck {  // as menu/map_check.h has it
struct Found {
    bool ok = false;
    float dx = 0, dy = 0;
    int size = 0;
};
#include "../menu/forward/K1.map.inc"
}  // namespace vhmapcheck

namespace {
bool g_saving = false;
std::string g_log;
}  // namespace
namespace host {  // what small.cpp asks the menu for
void logLine(const std::string& text) { g_log += text + "\n"; }
bool gameIsSaving() { return g_saving; }
}  // namespace host

namespace {

using namespace vinco;

void same(const char* what, const std::string& got, const std::string& want) { check(what, got == want, got + " instead of " + want); }
bool near2(float a, float b, float by = 0.0005f) { return std::fabs(a - b) <= by; }

void money() {
    same("money: -1 cannot be read", moneyText(-1), "$ ?");
    same("money: 0", moneyText(0), "$0");
    same("money: 999", moneyText(999), "$999");
    same("money: 1,000", moneyText(1000), "$1,000");
    same("money: 1,234,567", moneyText(1234567), "$1,234,567");
    same("money: 2^53", moneyText(9007199254740992ll), "$9,007,199,254,740,992");
    same("money: a debt", moneyText(-1234), "-$1,234");
    same("money: the smallest number", moneyText(std::numeric_limits<int64_t>::min()), "-$9,223,372,036,854,775,808");
    same("change: more", moneyChange(210), "+$210");
    same("change: one dollar less", moneyChange(-1), "-$1");
    same("change: none", moneyChange(0), "$0");
    same("rounded: up", moneyRounded(1999.5), "$2,000");
    same("rounded: down", moneyRounded(1999.4), "$1,999");
    same("rounded: -1 is a dollar here", moneyRounded(-1.0), "-$1");
    same("rounded: almost nothing", moneyRounded(-0.2), "$0");
    same("rounded: not a number", moneyRounded(std::nan("")), "$ ?");
    same("rounded: without end", moneyRounded(HUGE_VAL), "$ ?");
    check("rounded: too large stays a number", moneyRounded(1e300).rfind("$9,", 0) == 0, moneyRounded(1e300));
}

void angles() {
    const auto turn = [](float in, float want) {
        const float got = shortTurn(in);
        check("turn: " + std::to_string(in), near2(got, want, 0.01f), std::to_string(got) + " instead of " + std::to_string(want));
    };
    turn(0.f, 0.f), turn(179.f, 179.f), turn(180.f, 180.f), turn(-180.f, 180.f), turn(181.f, -179.f), turn(-181.f, 179.f), turn(540.f, 180.f), turn(-540.f, 180.f), turn(720.f, 0.f);
    const float million = shortTurn(1.0e6f);
    check("turn: a million degrees", near2(million, -80.f), std::to_string(million));
    check("turn: not a number is 0", shortTurn(std::nanf("")) == 0.f && shortTurn(HUGE_VALF) == 0.f && shortTurn(-HUGE_VALF) == 0.f);

    const auto looks = [](const char* what, float pitch, float yaw, float x, float y, float z) {
        const Vector3 v = forwardOf(Vector3{pitch * kDegree, 0.f, yaw * kDegree, 0.f});
        check(what, near2(v.x, x) && near2(v.y, y) && near2(v.z, z), std::to_string(v.x) + " " + std::to_string(v.y) + " " + std::to_string(v.z));
    };
    looks("forward: north", 0, 0, 0, 1, 0);
    looks("forward: west", 0, 90, -1, 0, 0);
    looks("forward: south", 0, 180, 0, -1, 0);
    looks("forward: east", 0, -90, 1, 0, 0);
    looks("forward: up", 90, 45, 0, 0, 1);
    looks("forward: 30 down to the west", -30, 90, -0.8660f, 0, -0.5f);
}

void cutting() {
    same("text: short enough", shorten("Tequi-la-la", 11), "Tequi-la-la");
    same("text: one too long", shorten("Tequi-la-la", 10), "Tequi-la-\xE2\x80\xA6");
    same("text: letters of two bytes", shorten("M\xC3\xBC\xC3\xBC\xC3\xBCll", 4), "M\xC3\xBC\xC3\xBC\xE2\x80\xA6");
    same("text: two bytes count as one letter", shorten("\xC3\xBC\xC3\xBC\xC3\xBC", 3), "\xC3\xBC\xC3\xBC\xC3\xBC");
    same("text: a picture letter stays whole", shorten("a\xF0\x9F\x9A\x97" "bc", 3), "a\xF0\x9F\x9A\x97\xE2\x80\xA6");
    same("text: a picture letter goes as a whole", shorten("ab\xF0\x9F\x9A\x97" "c", 3), "ab\xE2\x80\xA6");
    same("text: no blank before the dots", shorten("Ocean Drive", 7), "Ocean\xE2\x80\xA6");
    same("text: room for one letter", shorten("Ocean", 1), "\xE2\x80\xA6");
    same("text: room for none", shorten("Ocean", 0), "");
    same("text: empty", shorten("", 5), "");
    same("text: bytes that are no letters", shorten("\x80\x80\x80", 2), "\x80\x80\x80");  // counted as one: nothing is lost, nothing read outside
}

// Pictures as text: '#' is a cell that counts.
std::vector<uint8_t> mask(const std::vector<std::string>& rows) {
    std::vector<uint8_t> m;
    for (const std::string& r : rows)
        for (const char c : r) m.push_back(c == '#' ? 1 : 0);
    return m;
}
void spots() {
    const MaskSpot ring = largestSpot(mask({".......", ".###...", ".#.#...", ".###...", ".......", ".......", "......."}), 7, 4);
    check("spot: a ring counts as one, middle in its hole", ring.ok && ring.size == 8 && near2(ring.dx, -1.f) && near2(ring.dy, -1.f),
          std::to_string(ring.size) + " at " + std::to_string(ring.dx) + ", " + std::to_string(ring.dy));
    check("spot: one that touches the edge does not count", !largestSpot(mask({".....", "##...", "##...", ".....", "....."}), 5, 1).ok);
    const MaskSpot equal = largestSpot(mask({".......", ".##....", ".##....", ".......", "....##.", "....##.", "......."}), 7, 1);
    check("spot: of two equal ones the upper", equal.ok && equal.size == 4 && near2(equal.dx, -1.5f) && near2(equal.dy, -1.5f), std::to_string(equal.dx));
    const MaskSpot larger = largestSpot(mask({".......", ".##....", ".##....", ".......", "...###.", "...###.", "......."}), 7, 1);
    check("spot: the larger one", larger.ok && larger.size == 6 && near2(larger.dx, 1.f) && near2(larger.dy, 1.5f));
    check("spot: three times as long as wide does not count", !largestSpot(mask({".....", ".###.", ".....", ".....", "....."}), 5, 1).ok);
    const MaskSpot corner = largestSpot(mask({".....", ".#...", "..#..", ".....", "....."}), 5, 1);
    check("spot: cells hang together over a corner", corner.ok && corner.size == 2);
    check("spot: thin lines do not count", !largestSpot(mask({"........", ".#......", "..#.....", "...#....", "....#...", ".....#..", "........", "........"}), 8, 1).ok);
    check("spot: fewer cells than asked for", !largestSpot(mask({".....", ".##..", ".##..", ".....", "....."}), 5, 5).ok);
    check("spot: a mask that is too short", !largestSpot(std::vector<uint8_t>(10, 1), 5, 1).ok && !largestSpot({}, 0, 1).ok);
    const std::vector<uint8_t> m = mask({".......", ".##....", ".##....", ".......", "...###.", "...###.", "......."});
    const auto viaMap = vhmapcheck::biggest(m, 7, 1);
    check("spot: the map check gets the same", viaMap.ok && viaMap.size == 6 && near2(viaMap.dx, 1.f) && near2(viaMap.dy, 1.5f));
}

int g_calls = 0;
uint64_t g_lastId = 0, g_lastCell = 9;
void fog() {
    FogSwitch f;
    check("fog: the row is off", f.tick(false, 0) == FogCall::none);
    check("fog: on says it at once", f.tick(true, 1000) == FogCall::hide);
    check("fog: not again within 2 s", f.tick(true, 2999) == FogCall::none);
    check("fog: again after 2 s", f.tick(true, 3000) == FogCall::hide);
    check("fog: off gives it back once", f.tick(false, 3001) == FogCall::giveBack && f.tick(false, 9000) == FogCall::none);

    static VincoHook table = vtest::makeHook();
    table.callNative = [](uint64_t id, const uint64_t* cells, int count, uint64_t* result, uint32_t*) -> int {
        ++g_calls, g_lastId = id, g_lastCell = count == 1 ? cells[0] : 9;
        std::memset(result, 0, 16 * sizeof(uint64_t));
        return VINCO_CALL_DONE;
    };
    vinco::hook = &table;
    tickMapFog(false, 10);
    check("fog: the game is left alone while the row is off", g_calls == 0);
    tickMapFog(true, 20);
    check("fog: the game is told to hide it", g_calls == 1 && g_lastId == 0x1B95E258670B3C14ull && g_lastCell == 1);
    tickMapFog(true, 30), tickMapFog(false, 40), tickMapFog(false, 50);
    check("fog: and told once to show it again", g_calls == 2 && g_lastCell == 0);
}

// What is kept under the number of a thing, and a load.
int g_forgotA = 0, g_forgotB = 0;
void forgetA() { ++g_forgotA; }
void forgetB() { g_forgotB += 10; }
void forgetC() { g_forgotA += 100; }
void things() {
    const Entity car{2, 0x200}, other{2, 0x201};
    ByThing<int> kept(3);
    bool forgot = false;
    check("by thing: nothing is kept at first, and asking keeps nothing", !kept.find(car, 0x11, &forgot) && kept.empty() && !forgot && !kept.has(car));
    kept.take(car, 0x11) = 7;
    check("by thing: kept under its number", kept.size() == 1 && kept.has(car) && kept.find(car, 0x11) && *kept.find(car, 0x11) == 7 && !kept.find(other, 0x11));
    check("by thing: a model the game did not say proves nothing", kept.find(car, 0) && *kept.find(car, 0) == 7 && kept.take(car, 0) == 7);
    check("by thing: another model under the number: forgotten, and said once", !kept.find(car, 0x22, &forgot) && forgot && kept.empty() && !kept.has(car));
    forgot = false;
    check("by thing: and not said again", !kept.find(car, 0x22, &forgot) && !forgot);
    kept.take(car, 0x11) = 7;
    check("by thing: taken for another model it begins empty", kept.take(car, 0x22, &forgot) == 0 && forgot && kept.size() == 1);
    ByThing<int> late(3);
    late.take(car, 0) = 5;  // kept before the model was known
    check("by thing: a model that comes later is the one that counts from then on", late.find(car, 0x11) && *late.find(car, 0x11) == 5 && !late.find(car, 0x22) && late.empty());
    ByThing<int> few(3);
    for (uint64_t n = 1; n <= 3; ++n) few.take(Entity{2, n}, 0x11) = static_cast<int>(n);
    few.take(Entity{2, 1}, 0x11);  // the first one is used again
    few.take(Entity{2, 4}, 0x11) = 4;
    check("by thing: at most so many, the one taken longest ago goes", few.size() == 3 && few.has(Entity{2, 1}) && !few.has(Entity{2, 2}) && few.has(Entity{2, 3}) && few.has(Entity{2, 4}));
    check("by thing: looking does not keep one", few.find(Entity{2, 3}, 0x11) && (few.take(Entity{2, 5}, 0x11), !few.has(Entity{2, 3})));
    check("by thing: forgotten by its number", few.forget(Entity{2, 4}) && !few.forget(Entity{2, 4}) && few.size() == 2);
    check("by thing: forgotten by what is kept", few.forgetIf([](const ByThing<int>::One& o) { return o.kept == 1; }) == 1 && few.size() == 1 && few.all().front().thing == Entity{2, 5});
    few.clear();
    check("by thing: all of it", few.empty() && ByThing<int>(0).take(car, 1) == 0);
    check("by thing: the rule", stillThatModel(0, 5) && stillThatModel(5, 0) && stillThatModel(5, 5) && !stillThatModel(5, 6));

    const std::size_t before = forgetters().size();
    check("load: a feature says once that it keeps such things", forgetAtLoad(&forgetA) && forgetAtLoad(&forgetB) && forgetters().size() == before + 2);
    check("load: saying it twice counts once, and nothing is no function", forgetAtLoad(&forgetC) && forgetAtLoad(&forgetC) && forgetAtLoad(nullptr) && forgetters().size() == before + 3);
    loadCame();
    check("load: each of them hears of it, once", g_forgotA == 101 && g_forgotB == 10, std::to_string(g_forgotA) + " " + std::to_string(g_forgotB));
    LoadWatch watch;
    check("load: no loading screen, no load", !watch.over(false) && !watch.over(false));
    check("load: while the screen is there it is not over", !watch.over(true) && !watch.over(true));
    check("load: over once when the screen has gone", watch.over(false) && !watch.over(false));
    check("load: and once for the next one", !watch.over(true) && watch.over(false));
}

// Nobody finds out in a run that a tick is missing, so the menu's source is asked: each has to be called there, and only once.
void wiring(const char* menu) {
    if (!check("tick: the menu's source is there", menu && std::filesystem::is_directory(menu))) return;
    int texts = 0, quit = 0, loads = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(menu)) {
        const std::filesystem::path& p = e.path();
        const std::wstring kind = p.extension().wstring(), name = p.stem().wstring();
        if ((kind != L".inc" && kind != L".cpp" && kind != L".h") || name == L"texts" || name == L"small") continue;  // those two are the parts themselves
        std::ifstream file(p, std::ios::binary);
        for (std::string line; std::getline(file, line);) {
            line.resize(std::min(line.size(), line.find("//")));
            texts += line.find("texts::tick(") != std::string::npos, quit += line.find("tickQuit(") != std::string::npos;
            loads += line.find("vinco::loadCame()") != std::string::npos;
        }
    }
    check("tick: the names from the game are looked up once a tick", texts == 1, std::to_string(texts) + " calls");
    check("tick: a game that closes is watched", quit == 1, std::to_string(quit) + " calls");
    check("tick: the features hear of a load (twice does no harm)", loads >= 1, std::to_string(loads) + " calls");
}

void windows() {
    int a = 0, b = 0, c = 0, d = 0, e = 0;
    const std::vector<TopWindow> all = {{&a, 800 * 600, true, false, L"ConsoleWindowClass"}, {&b, 3840 * 2160, true, true, kOverlayClass}, {&c, 1920 * 1080, true, false, L"Game"},
                                        {&d, 300 * 200, true, false, L"Splash"},             {&e, 5000 * 5000, false, false, L"Hidden"}};
    check("window: the largest visible one, not console, not overlay", gameWindowOf(all) == &c);
    check("window: an overlay without an owner is no game either", gameWindowOf({{&b, 100, true, false, kOverlayClass}}) == nullptr);
    check("window: none", gameWindowOf({}) == nullptr);
}

// ---- Ending: this program once more, as the game ----------------------------------------------------------------------
bool g_obeys = false;
LRESULT CALLBACK childWindow(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_CLOSE) {
        if (g_obeys) PostQuitMessage(7);
        return 0;
    }
    return DefWindowProcW(w, m, a, b);
}
// The menu's thread for files. It ends the program itself with a number of its own, so that the parent sees that it was asked first.
struct Files final : filecore::Behind {
    bool stuck = false;
    const int* handed = nullptr;
    bool write(const std::filesystem::path&, const std::string&) override { return true; }
    bool waits(const std::filesystem::path&, std::string&) override { return false; }
    bool ours(const std::filesystem::path&, filecore::Time) override { return false; }
    void settle(const std::filesystem::path&) override {}
    void drop(const std::filesystem::path&) override {}
    bool finish(unsigned most) override {
        if (!stuck) TerminateProcess(GetCurrentProcess(), *handed != 1 ? 42 : most >= 1000 && most <= 30000 ? 41 : 40);
        return false;  // so long the disk has taken nothing
    }
};
int childMain(std::string how) {
    static Files files;
    static int handed = 0;  // so often the menu was asked for what it has not handed over yet
    if (const std::size_t at = how.find("Files"); at != std::string::npos) how.resize(at), filecore::g_behind = &files;
    if (const std::size_t at = how.find("Stuck"); at != std::string::npos) how.resize(at), files.stuck = true, filecore::g_behind = &files;
    files.handed = &handed;
    static const VincoHook table = vtest::makeHook();
    vinco::hook = &table;
    g_obeys = how == "obeys", g_saving = how == "saves";
    if (how != "bare") {
        WNDCLASSW k{};
        k.lpfnWndProc = childWindow, k.lpszClassName = L"VincoSmalltestGame", k.hInstance = GetModuleHandleW(nullptr);
        RegisterClassW(&k);
        CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, k.lpszClassName, L"", WS_POPUP | WS_VISIBLE, -30000, -30000, 640, 480, nullptr, nullptr, k.hInstance, nullptr);
    }
    const auto handOver = [] { ++handed; };
    const Answer a = quitGame(700, handOver);
    if (how == "saves") return a.outcome == Outcome::refused && !a.text.empty() && handed == 0 ? 21 : 20;
    if (a.outcome != Outcome::waiting || !a.text.empty() || quitGame(700, handOver).outcome != Outcome::busy || handed != 1) return 22;
    MSG m;
    if (how == "savesLate") {  // the game answers with its last save, which takes longer than the patience
        g_saving = true;
        const ULONGLONG until = GetTickCount64() + 2000;
        while (GetTickCount64() < until) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
            tickQuit();  // the script goes on meanwhile
            Sleep(10);
        }
        return 31;  // the save is finished
    }
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return static_cast<int>(m.wParam);
}
struct Ended {
    vtest::ProgramEnd end;
    long long after = 0;  // ms
    bool with(DWORD code) const { return vtest::exitedWith(end, code); }
};
Ended runChild(const wchar_t* how) {
    const auto began = std::chrono::steady_clock::now();
    vtest::ProgramEnd end = vtest::runProgram(vtest::thisProgram(), {L"child", how}, std::chrono::seconds(20));
    return {end, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count()};
}
void quitting() {
    const auto says = [](const Ended& e) { return vtest::told(e.end) + " after " + std::to_string(e.after) + " ms"; };
    const Ended saves = runChild(L"saves"), obeys = runChild(L"obeys"), deaf = runChild(L"deaf"), bare = runChild(L"bare"), late = runChild(L"savesLate");
    check("quit: not while the game saves, and then the menu need not hand anything over", saves.with(21), says(saves));
    check("quit: a game that closes its window ends by itself", obeys.with(7), says(obeys));
    check("quit: one that does not is ended after the patience", deaf.with(0) && deaf.after >= 700, says(deaf));
    check("quit: a save that begins after the question is not cut off", late.with(31), says(late));
    check("quit: without a window it is ended at once", bare.with(0), says(bare));
    const Ended bareFiles = runChild(L"bareFiles"), deafFiles = runChild(L"deafFiles"), stuck = runChild(L"bareStuck");
    check("quit: first what the menu hands over, once, then the files that are still on their way", bareFiles.with(41), says(bareFiles));
    check("quit: ... also when the window did not close", deafFiles.with(41) && deafFiles.after >= 700, says(deafFiles));
    check("quit: a disk that takes nothing does not keep the game alive", stuck.with(0), says(stuck));
}

}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "child") return childMain(argv[2]);
    money();
    angles();
    cutting();
    spots();
    fog();
    things();
    wiring(argc == 2 ? argv[1] : nullptr);
    windows();
    quitting();
    return vtest::finish("smalltest");
}
