// pagerender.exe <folder with VINCO.asi and its data files> <out folder>
//   runs the menu without the game and saves its pages (tests/pagerender_hook.cpp says how, with which switches and exit codes)
//
// The same file is its test (see tests/cmake/O-A.cmake):
//   PAGERENDER_PLUGIN   a small plugin that takes the menu's place and uses every way to draw
//   PAGERENDER_TEST     pagerendertest <pagerender.exe> <clockrun.exe> <pagerenderplugin.dll> <work folder>: runs both programs on it and looks at what they leave
#include <windows.h>

#if defined(PAGERENDER_PLUGIN)  // ===========================================================================================

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "vinco/hook.h"

namespace {

const VincoHook* hook;
int g_page = 0, g_picture = -1, g_memory = -1, g_foreign = -2;
bool g_open = false, g_clicked = false;
std::atomic<bool> g_stop{false};
std::thread g_direct;
std::string g_typed;

const char* translate(const char* text) { return std::strcmp(text, "Good day") ? nullptr : "Guten Tag"; }

void onKey(unsigned long key, unsigned short, unsigned char, int, int, int, int isUp) {
    if (isUp) return;
    if (key == VK_F4) g_open = !g_open;
    else if (key == VK_NUMPAD9) g_page = (g_page + 1) % 3;
    else if (key >= 'A' && key <= 'Z') g_typed += static_cast<char>(key);
}

VincoTextLook look(float height, uint32_t rgba, int side = VINCO_TEXT_STARTS) {
    VincoTextLook l = VINCO_TEXT_LOOK(height, rgba);
    l.side = side;
    return l;
}
void fill(float x, float y, float w, float h, uint32_t rgba) {
    const VincoArea area = {x, y, w, h};
    hook->fill(&area, rgba);
}

void draw() {
    const float shape[] = {0.70f, 0.2f, 0.80f, 0.2f, 0.75f, 0.35f}, card[] = {0.85f, 0.2f, 0.95f, 0.2f, 0.95f, 0.35f, 0.85f, 0.35f};
    char text[120];
    fill(0.05f, 0.05f, 0.9f, 0.9f, 0x101820FF);
    const VincoTextLook big = look(0.04f, 0xFFFFFFFF), usual = look(0.03f, 0xFFFFFFFF), small = look(0.025f, 0xFFFFFFFF);
    const VincoTextLook middle = look(0.025f, 0xFFFFFFFF, VINCO_TEXT_CENTRED);
    VincoTextLook narrow = look(0.03f, 0x40FF80FF, VINCO_TEXT_ENDS), turned = look(0.04f, 0xFFFFFFFF, VINCO_TEXT_AROUND);
    narrow.family = VINCO_FONT_NARROW, narrow.weight = 700;
    turned.edge = 0x000000FF, turned.degrees = 30.f;
    std::snprintf(text, sizeof text, "PAGE %c", 'A' + g_page);
    hook->text(text, 0.1f, 0.1f, &big);
    hook->text("Good day", 0.1f, 0.2f, &usual);
    SYSTEMTIME now;
    GetLocalTime(&now);
    std::snprintf(text, sizeof text, "%02d:%02d:%02d.%03d", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    hook->text(text, 0.9f, 0.1f, &narrow);
    const uint64_t cell = 0;
    uint64_t result[16];
    uint32_t fault = 1;
    const int done = hook->callNative(0x6471F11FF69D8A77ull, &cell, 0, result, &fault), many = hook->callNative(1, &cell, 33, result, nullptr);
    std::snprintf(text, sizeof text, "player %llu %d %u %d", static_cast<unsigned long long>(result[0]), done, fault, many);
    if (!done) hook->callNative(0x6471F11FF69D8A77ull, &cell, 0, result, &fault), std::snprintf(text, sizeof text, "player %llu, faults %u, too many cells %d", static_cast<unsigned long long>(result[0]), fault, many);
    hook->text(text, 0.1f, 0.27f, &small);
    hook->text(g_typed.c_str(), 0.1f, 0.32f, &small);

    fill(0.1f, 0.4f, 0.1f, 0.05f, g_clicked ? 0x208040FF : 0x802020FF);
    hook->text("BUTTON", 0.15f, 0.41f, &middle);
    float x, y;
    if (hook->mousePosition(&x, &y) && hook->keyDown(VK_LBUTTON) && x > 0.1f && x < 0.2f && y > 0.4f && y < 0.45f) g_clicked = true;

    const VincoArea whole = {0.1f, 0.5f, 0.1f, 0}, piece = {0.25f, 0.5f, 0.1f, 0}, own = {0.4f, 0.5f, 0.1f, 0};
    const VincoPixels corner = {0, 0, 40, 40};
    hook->image(g_picture, &whole, nullptr, 1);
    hook->image(g_picture, &piece, &corner, 1);
    std::vector<uint32_t> blue(64 * 64, 0xFF0000FF);
    hook->textureUpdate(g_memory, blue.data(), 64, 64);
    hook->image(g_memory, &own, nullptr, 1);
    hook->polygon(shape, 3, 0xFF8000FF);
    hook->polygonBlend(card, 4, 0xFF0000FF, 0x0000FFFF, 0.85f, 0, 0.95f, 0);
    hook->text("Turned", 0.75f, 0.6f, &turned);
}

void script() {
    VincoRef made = {};
    const float at[] = {1, 2, 3};
    char line[200];
    const uint32_t ticket = hook->startVehicle(5, at, 0);
    std::snprintf(line, sizeof line, "sample: ticket %u state %d, no ticket %d, parts %d", ticket, hook->taskState(ticket, &made), hook->taskState(0, &made), hook->vehicleParts(&made, nullptr, 0));
    hook->log(line);
    for (;;) {
        if (g_open) draw();
        hook->wait(0);
    }
}

}  // namespace

extern "C" __declspec(dllexport) int vincoStart(const VincoHook* table) {
    hook = table;
    for (const VincoHook* h = table; !VINCO_HAS(h, watchNext) || !h->folder || !h->logFolder || h->gameBase;) return 0;
    uint64_t result[16];
    char path[MAX_PATH], line[MAX_PATH + 60];
    hook->logPath("sample", path, sizeof path);
    std::snprintf(line, sizeof line, "sample: native outside of a script: %d, log %s", hook->callNative(1, result, 0, result, nullptr), std::strrchr(path, '\\') + 1);
    hook->log(line);
    if (GetForegroundWindow() == GetDesktopWindow() || GetAsyncKeyState(VK_SHIFT)) return 0;
    fill(0, 0, 1, 1, 0xFFFFFFFF);  // not in a script: dropped
    g_picture = hook->textureFile("sample.png"), g_memory = hook->textureBitmap(), g_foreign = hook->textureFile("not there.png");
    hook->textFilter(translate);
    hook->addKeys(onKey);
    hook->notify("hello");
    if (g_foreign != -1 || !hook->addScript(script)) return 0;
    g_direct = std::thread([] {
        const VincoTextLook line = look(0.02f, 0xFFFFFFFF);
        while (!g_stop) {
            hook->directBegin();
            fill(0.5f, 0.8f, 0.1f, 0.05f, 0xFFFF00FF);
            hook->text("Good day", 0.5f, 0.86f, &line);  // no filter here
            hook->directEnd();
            Sleep(5);
        }
    });
    Sleep(60);
    return 1;
}
extern "C" __declspec(dllexport) void vincoStop(void) {
    g_stop = true;
    if (g_direct.joinable()) g_direct.join();
    hook->log("sample: stopped");
}
BOOL APIENTRY DllMain(HMODULE, DWORD, void*) { return TRUE; }

#elif defined(PAGERENDER_TEST)  // ===========================================================================================

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>

#include "paint_harness.h"
#include "support/check.h"

namespace fs = std::filesystem;
using vtest::Image;

namespace {

fs::path g_work;

std::string read(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}
void write(const fs::path& file, const std::string& text) { std::ofstream(file, std::ios::binary) << text; }

// ---- Starting the programs under test ---------------------------------------------------------------------------------
using Switches = std::map<std::wstring, std::wstring>;

struct Handle {
    HANDLE it = nullptr;
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() { if (it) CloseHandle(it); }
};

// How a program ended. Only `ended` has an exit code; `code` is Windows' reason when it did not start.
struct Outcome {
    enum How { notStarted, stopped, ended } how = notStarted;
    DWORD code = 0;
    bool with(DWORD wanted) const { return how == ended && code == wanted; }
    std::string text() const {
        return how == notStarted ? "not started, Windows says " + std::to_string(code) : how == stopped ? std::string("stopped, it did not end in time") : "exit " + std::to_string(code);
    }
};

// This process's variables without the switches of our programs, then `more`. Each ends with a zero, the block with one more, and
// they are in the order Windows asks for: by name, large and small letters the same.
std::wstring environmentWith(const Switches& more) {
    struct ByName {
        bool operator()(const std::wstring& a, const std::wstring& b) const { return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN; }
    };
    std::map<std::wstring, std::wstring, ByName> all;
    if (wchar_t* const mine = GetEnvironmentStringsW()) {
        for (const wchar_t* line = mine; *line; line += std::wcslen(line) + 1) {
            const std::wstring_view one = line;
            const std::size_t equals = one.find(L'=', 1);  // the names of the folders of each drive begin with one: "=C:"
            if (equals != std::wstring_view::npos && _wcsnicmp(line, L"VH_", 3) && _wcsnicmp(line, L"VINCO_", 6)) all.emplace(one.substr(0, equals), one.substr(equals + 1));
        }
        FreeEnvironmentStringsW(mine);
    }
    for (const auto& [name, value] : more) all[name] = value;
    std::wstring block;
    for (const auto& [name, value] : all) block += name + L'=' + value + L'\0';
    return block += L'\0';
}

constexpr DWORD kMostTime = 60000;  // ms: the longest walk here takes a few seconds, on a busy computer several times that

Outcome run(std::wstring line, const Switches& switches) {
    std::wstring environment = environmentWith(switches);
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION made{};
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, environment.data(), nullptr, &start, &made)) return {Outcome::notStarted, GetLastError()};
    Handle process, thread;
    process.it = made.hProcess, thread.it = made.hThread;
    if (WaitForSingleObject(process.it, kMostTime) != WAIT_OBJECT_0) {
        TerminateProcess(process.it, 1);
        WaitForSingleObject(process.it, 5000);  // its files are free only after that
        return {Outcome::stopped, 0};
    }
    Outcome out{Outcome::ended, 0};
    GetExitCodeProcess(process.it, &out.code);
    return out;
}
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

int test(const std::wstring& pagerender, const std::wstring& clockrun, const fs::path& plugin) {
    std::error_code e;
    fs::remove_all(g_work, e);
    const fs::path menu = g_work / "menu";
    fs::create_directories(menu);
    fs::copy_file(plugin, menu / "VINCO.asi");
    Image picture;
    picture.size(40, 40);
    for (uint32_t& p : picture.px) p = 0xFFFF00FF;
    vtest::savePng(menu / "sample.png", picture);
    write(g_work / "steps.txt", "# a walk\nsettle\t20\nshot\tone.png\nkey\tNUM9\ntype\tHI\nsettle\t2\nclick\tBUTTON\nshot\ttwo.png\n");
    write(g_work / "wrong.txt", "click\tNo such text\n");
    const auto call = [&](const std::wstring& program, const fs::path& in, const char* out) { return L"\"" + program + L"\" \"" + in.wstring() + L"\" \"" + (g_work / out).wstring() + L"\""; };
    const Switches script{{L"VH_RENDER_SCRIPT", (g_work / "steps.txt").wstring()}, {L"VH_RENDER_LISTS", (g_work / "a" / "lists").wstring()}};

    // Runs a program and tells with which exit code it should have ended, and how it did.
    const auto ends = [&](const char* what, const std::wstring& line, const Switches& switches, DWORD wanted) {
        const Outcome out = run(line, switches);
        return check(what, out.with(wanted), out.text());
    };

    ends("no folders: exit 1", L"\"" + pagerender + L"\"", {}, 1);
    ends("no menu there: exit 3", call(pagerender, g_work, "none"), {}, 3);
    check("no menu there: the log says so", has(read(g_work / "none" / "render.log"), "could not load the menu"));
    const bool walked = ends("a walk ends with 0", call(pagerender, menu, "a"), script, 0);
    const std::string log = read(g_work / "a" / "render.log"), pages = read(g_work / "a" / "pages.tsv"), texts = read(g_work / "a" / "texts.txt");
    if (!walked) std::printf("%s\n", log.c_str());
    check("the log: what the plugin wrote, the notice, the end", has(log, "notification: hello") && has(log, "sample: stopped") && has(log, "sample: native outside of a script: 1, log sample_render.log"));
    check("things to start: a ticket that fails without a world, no parts on foot", has(log, "sample: ticket 1 state 3, no ticket 3, parts -1"), log);
    check("a picture that is not there is told with its name", has(log, "there is no file 'not there.png'"));
    check("a drawing call outside of a script is told", has(log, "outside of a script"));
    check("a step that finds its text is done", has(log, "script: 7 steps, 0 not done"));
    check("texts pass the filter, what translators get is English", has(pages, "\tGuten Tag\t") && has(texts, "Good day\n") && !has(texts, "Guten Tag"));
    check("texts of a direct list do not pass it", has(pages, "\tGood day"));
    check("natives answer inside of a script", has(pages, "\tplayer 0, faults 0, too many cells 5\t"));
    check("keys and typing arrive", has(pages, "one.png\tPAGE A\t") && has(pages, "two.png\tPAGE B\t") && has(pages, "\tHI\t"));

    Image one, two;
    const bool there = vtest::loadImage(g_work / "a" / "one.png", one) && vtest::loadImage(g_work / "a" / "two.png", two) && one.w == 1920 && one.h == 1080;
    if (!check("both pictures are there, 1920 x 1080", there)) return vtest::finish("pagerendertest");
    check("the ground shows beside the page", one.at(5, 5) == 0xFF0D0F17 && one.at(5, 1075) == 0xFF141724, std::to_string(one.at(5, 5)));
    check("a click reaches the menu", one.at(200, 480) == 0xFF802020 && two.at(200, 480) == 0xFF208040);
    check("a picture from a file, a part of it, one from memory", one.at(200, 560) == 0xFFFF00FF && one.at(490, 560) == 0xFFFF00FF && one.at(800, 560) == 0xFF0000FF);
    check("shapes, a turned name, the direct list on top", one.at(1440, 250) == 0xFFFF8000 && one.at(1640, 300) != one.at(1810, 300) && one.at(1000, 880) == 0xFFFFFF00 && [&] {
        int bright = 0;
        for (int y = 600; y < 700; ++y)
            for (int x = 1380; x < 1500; ++x) bright += one.at(x, y) == 0xFFFFFFFF;
        return bright > 50;
    }());
    vtest::Stage stage;
    Image again;
    stage.open();
    stage.home = menu;
    const bool listed = stage.readList(g_work / "a" / "lists" / "two.list", stage.list) && stage.paint(again);
    size_t beside = 0;
    if (listed)
        for (int y = 0; y < again.h; ++y)
            for (int x = 0; x < again.w; ++x) beside += again.at(x, y) != two.at(x, y) && !(x >= 960 && x < 1152 && y >= 860);  // the direct list is not in it
    check("the written list gives the same picture", listed && beside == 0, std::to_string(beside));

    ends("nowhere to write: exit 4", call(pagerender, menu, "steps.txt"), {}, 4);
    ends("a step without its text: exit 10", call(pagerender, menu, "b"), {{L"VH_RENDER_SCRIPT", (g_work / "wrong.txt").wstring()}}, 10);
    check("a step without its text is told", has(read(g_work / "b" / "render.log"), "NOT DONE: click No such text"));
    // A walk that waits for whoever started it: "go" is written only after the walk has said that it is there, and a word that never comes ends it.
    write(g_work / "waits.txt", "settle\t5\nshot\tbefore.png\nuntil\t" + (g_work / "go").u8string() + "\nkey\tNUM9\nsettle\t2\nshot\tafter.png\n");
    write(g_work / "never.txt", "until\t" + (g_work / "never").u8string() + "\t0.3\n");
    {
        std::atomic<bool> waited{false};
        std::thread says([&] {
            const auto end = std::chrono::steady_clock::now() + std::chrono::minutes(1);
            while (!fs::exists(g_work / "w" / "before.png") && std::chrono::steady_clock::now() < end) Sleep(10);
            Sleep(700);  // more frames than all steps behind it need
            waited = fs::exists(g_work / "w" / "before.png") && !fs::exists(g_work / "w" / "after.png");
            write(g_work / "go", "go");
        });
        ends("a walk that waits for a word ends with 0", call(pagerender, menu, "w"), {{L"VH_RENDER_SCRIPT", (g_work / "waits.txt").wstring()}}, 0);
        says.join();
        check("... it goes on with the word and not before", waited && fs::exists(g_work / "w" / "after.png"));
        ends("a word that never comes: exit 10", call(pagerender, menu, "n"), {{L"VH_RENDER_SCRIPT", (g_work / "never.txt").wstring()}}, 10);
        check("... and it is told", has(read(g_work / "n" / "render.log"), "NOT DONE: until"));
    }
    ends("without a switch: ends with 0", call(pagerender, menu, "c"), {{L"VH_RENDER_4K", L"1"}, {L"VH_RENDER_BACKDROP", (menu / "sample.png").wstring()}}, 0);
    const std::string pagesOf = read(g_work / "c" / "pages.tsv");
    check("without a switch: every page until one repeats", has(pagesOf, "page_01_03.png\tPAGE C") && !has(pagesOf, "page_01_04.png") && has(read(g_work / "c" / "render.log"), "sample: stopped"));
    check("4K, on a picture as ground", vtest::loadImage(g_work / "c" / "page_01_01.png", one) && one.w == 3840 && one.at(5, 5) == 0xFFFF00FF);

    // The clock that goes on with the frames only: two runs give the same time of day in the pictures.
    ends("clockrun: the walk ends with 0 as well", call(clockrun, menu, "d"), script, 0);
    ends("clockrun: and a second time", call(clockrun, menu, "e"), script, 0);
    check("two runs are the same bit for bit", vtest::loadImage(g_work / "d" / "two.png", one) && vtest::loadImage(g_work / "e" / "two.png", again) && vtest::compare(one, again).pixels == 0 && read(g_work / "d" / "pages.tsv") == read(g_work / "e" / "pages.tsv") &&
                                                       has(read(g_work / "d" / "pages.tsv"), "\t12:00:0"));
    fs::remove_all(g_work, e);
    return vtest::finish("pagerendertest");
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 5) return std::puts("pagerendertest <pagerender.exe> <clockrun.exe> <pagerenderplugin.dll> <work folder>"), 2;
    if (!vtest::wicFactory()) return vtest::skip("pagerendertest", "WIC is missing");
    g_work = fs::path(argv[4]) / "pages";
    return test(argv[1], argv[2], argv[3]);
}

#else  // ================================================================================================================

#include <cstdio>
#include <string>

int renderPages(const wchar_t* asi, const wchar_t* outFolder);  // tests/pagerender_hook.cpp

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fwprintf(stderr, L"usage: pagerender <folder with VINCO.asi> <out folder>\n");
        return 1;
    }
    const int result = renderPages((std::wstring(argv[1]) + L"\\VINCO.asi").c_str(), argv[2]);
    fwprintf(result == 0 ? stdout : stderr, L"pagerender: %ls (exit %d, see render.log)\n", result == 0 ? L"done" : L"failed", result);
    fflush(nullptr);
    ExitProcess(static_cast<UINT>(result));  // threads that are still there end with the process
}

#endif
