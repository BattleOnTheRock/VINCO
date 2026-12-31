// The page renderer: runs the real menu without the game, walks through its pages with its own keys and saves each frame as a PNG (the
// gallery, the check that no text sticks out, the list of texts for translators). tests/pagerender_main.cpp is the program around it.
//
// The menu is the unchanged plugin. It gets a stand-in for the hook's table (sdk/vinco/hook.h):
//   - what it draws goes into the hook's own lists and is painted by the hook's own painter, so a page looks as in the game. Only the
//     ground is ours: 54 dark bands, or the picture that VH_RENDER_BACKDROP names, stretched over the page;
//   - its script runs on a fiber, one frame for each wait;
//   - every native exists. A small world, a stand-in vehicle or weapon answers a few of them when a walk needs it, all others give zeros;
//     there is no game image, so whatever checks bytes of the game stays idle. For the studios there is a made-up one (sample_image.h):
//     the menu reads its clothes, uniforms, parts, your things and the weather live, as in the game. What is in the lists is made up (sample_lists.h)
//     or comes from a file the release test wrote in the game (VH_RENDER_GAME_LISTS=<game-lists.tsv>);
//   - keys reach it through its registered key function. The keyboard of the person at the machine does not: GetAsyncKeyState always says
//     "not pressed", and a hidden window of this process stands for the game's in GetForegroundWindow (the menu closes without the focus).
//     Both only in the import table of the menu.
//
// Result: <out>\*.png, pages.tsv (picture, then its texts), texts.txt (every different English text in the order it came) and render.log.
// Without a switch in the environment every page is drawn. The switches, each with the exit code for "did not do what it should":
//   VH_RENDER_SCRIPT 10, VH_RENDER_STYLES 5, _WIDGETS and _PANEL 6, _RESTORE 7, _LIBRARY 8, _VEHICLE, _WARDROBE, _INSPECT, _CHARACTER,
//   _WEAPON, _RELEASETEST 9, _LICENCE 11. For all of them: VH_RENDER_GAME (the made-up game also where no studio is walked through),
//   VH_RENDER_4K (3840 x 2160), VH_RENDER_BACKDROP, VH_RENDER_LISTS=<folder> (each picture also as a list for paintertest --lists),
//   VH_RENDER_BAG=<file> (what the stand-in bag holds, see weaponrig), VH_RENDER_LABS, VH_RENDER_GERMAN,
//   VH_RENDER_PLACES (the made-up rifle has more places without a known kind),
//   VH_RENDER_HIDES (the game's own HUD and minimap can be hidden, as in the game).
// Other exit codes: 0 done, 2 no Direct2D, 3 the menu could not be loaded, 4 nothing could be written.
#include <windows.h>
#include <dwrite.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <iterator>
#include <mutex>
#include <set>
#include <string>
#include <system_error>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>

#include "../hook/drawing.h"
#include "../menu/text_core.h"
#include "paint_harness.h"
#include "rehearsal_world.h"
#include "sample_image.h"
#include "sample_lists.h"
#include "sample_people.h"
#include "sample_weather.h"
#include "support/hook_table.h"
#include "support/imports.h"

void vinco::goods::useMemory(const Memory*) {}  // the menu reads the lists, not this program: it gets them as an image

namespace {

// ---- What the walks and the measuring read of a frame ---------------------------------------------------------------
enum Kind { RECT_, TEXT_, SHAPE_, OTHER_ };  // of a shape x, y, w, h are the box around its corners
struct Item {
    Kind kind = OTHER_;
    float x = 0, y = 0, w = 0, h = 0;  // parts of the page; of a text h is its size
    uint32_t rgba = 0;
    int align = 0, sx = 0, sy = 0;     // text: alignment, family, weight
    std::wstring str;
};

// ---- State ------------------------------------------------------------------------------------------------------------
vinco::List g_building, g_drawn;  // what the script draws now, and the last whole frame
std::vector<Item> g_frame;        // the last whole frame for the walks
std::wstring g_dir;               // folder of the menu
VincoHook g_table;                // what the menu gets

std::vector<void*> g_scripts;     // a fiber each
std::vector<VincoKeyFn> g_keyHandlers;
VincoTextFn g_filter = nullptr;
void* g_mainFiber = nullptr;
DWORD g_mainThread = 0;
HWND g_window = nullptr;
bool g_scriptEnded = false;           // the menu logged "script exception": nothing of it runs any more
bool g_menuReady = false;             // the menu logged that its script begins its work
std::atomic<bool> g_testOver{false};  // the release test wrote its last line

bool g_leftDown = false, g_mouseMode = false;  // the simulated mouse
float g_mouseX = 0.f, g_mouseY = 0.f;
int g_wheel = 0;       // turned and not asked for yet, 120 a notch
bool g_front = true;   // the game's window has the keyboard
int g_rawKey = 0;   // a key held down (keyDown)
int g_heldVk = 0;   // the same for the wardrobe test, which holds NUM 0

// ---- Texts and the log --------------------------------------------------------------------------------------------------
std::wstring wide(const char* utf8) {
    const int bytes = utf8 ? static_cast<int>(std::strlen(utf8)) : 0;
    std::wstring out(static_cast<size_t>(bytes), L'\0');  // never more letters than bytes
    out.resize(static_cast<size_t>(bytes ? MultiByteToWideChar(CP_UTF8, 0, utf8, bytes, out.data(), bytes) : 0));
    return out;
}
std::string narrow(const std::wstring& text) {
    const int letters = static_cast<int>(text.size()), room = letters * 3;
    std::string out(static_cast<size_t>(room), '\0');
    out.resize(static_cast<size_t>(room ? WideCharToMultiByte(CP_UTF8, 0, text.data(), letters, out.data(), room, nullptr, nullptr) : 0));
    return out;
}

std::mutex g_logLock;
FILE* g_log = nullptr;
void logText(const char* line) {
    std::lock_guard<std::mutex> hold(g_logLock);
    if (!g_log) return;
    std::fputs(line, g_log), std::fputc('\n', g_log);
    std::fflush(g_log);  // a crash leaves everything before it
}
void logf(const char* format, ...) {
    va_list values, again;
    va_start(values, format);
    va_copy(again, values);
    std::string line(static_cast<size_t>(std::max(0, std::vsnprintf(nullptr, 0, format, values))) + 1, '\0');
    std::vsnprintf(line.data(), line.size(), format, again);
    va_end(again);
    va_end(values);
    logText(line.c_str());
}

// Every different English text, for the translators, in the order they came.
std::vector<std::string> g_seenTexts;
void note(const char* utf8) {
    static std::unordered_set<std::string> known;
    if (utf8 && *utf8 && g_seenTexts.size() < 60000 && known.insert(utf8).second) g_seenTexts.emplace_back(utf8);
}

// ---- Two functions of Windows the menu must not reach ---------------------------------------------------------------
HWND WINAPI fakeForegroundWindow() { return g_front ? g_window : GetDesktopWindow(); }
SHORT WINAPI fakeAsyncKeyState(int) { return 0; }
void redirect(HMODULE menu) {
    const std::pair<const char*, void*> both[] = {{"GetForegroundWindow", reinterpret_cast<void*>(&fakeForegroundWindow)}, {"GetAsyncKeyState", reinterpret_cast<void*>(&fakeAsyncKeyState)}};
    for (const auto& [name, mine] : both)
        logf(vtest::redirectImport(menu, "USER32.dll", name, mine, nullptr) ? "redirected USER32.dll!%s" : "USER32.dll!%s is not imported by the menu", name);
}

// ---- Painting: the hook's painter on the ground of the pages ------------------------------------------------------------
struct Painter {
    vtest::Stage stage;
    std::mutex lock;  // around the stage: any thread may bring pictures
    vtest::ComPtr<IDWriteFactory> write;
    IDWriteFactory* dw = nullptr;  // pagerender_check.inc measures with it
    std::map<std::tuple<float, int, int, int>, vtest::ComPtr<IDWriteTextFormat>> formats;
    std::filesystem::path lists;
    std::vector<vinco::Layer> layers;

    bool init(bool asBefore) {
        vinco::PainterOptions paint;
        vinco::PictureOptions picture;
        paint.sharedTextSizes = picture.plain = asBefore;  // only for comparing with the renderer before 1.0
        paint.say = picture.say = logText;
        if (!stage.open(paint, picture) || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write.GetAddressOf())))) return false;
        dw = write.Get();
        const bool large = GetEnvironmentVariableW(L"VH_RENDER_4K", nullptr, 0) != 0;
        wchar_t path[MAX_PATH] = {};
        if (!GetEnvironmentVariableW(L"VH_RENDER_BACKDROP", path, MAX_PATH)) GetEnvironmentVariableW(L"VH_BACKDROP", path, MAX_PATH);
        const std::filesystem::path none, given(path);
        if (!stage.ground(&given)) logf("no picture for the ground: %s", narrow(path).c_str()), stage.ground(&none);
        if (GetEnvironmentVariableW(L"VH_RENDER_LISTS", path, MAX_PATH)) {
            std::error_code e;
            std::filesystem::create_directories(lists = path, e);
        }
        stage.home = g_dir;
        wchar_t size[24] = {};  // VH_RENDER_SIZE=2560x1080: another window
        if (UINT w = 0, h = 0; GetEnvironmentVariableW(L"VH_RENDER_SIZE", size, 24) && swscanf_s(size, L"%ux%u", &w, &h) == 2 && w >= 640 && h >= 360 && w <= 7680 && h <= 4320) return stage.size(w, h);
        return stage.size(large ? 3840 : 1920, large ? 2160 : 1080);
    }

    IDWriteTextFormat* format(float px, int align, int family, int weight) {
        px = stage.painter.textSize(px, align, family, weight);
        vtest::ComPtr<IDWriteTextFormat>& kept = formats[{px, align, family, weight}];
        if (!kept && SUCCEEDED(dw->CreateTextFormat(family ? L"Bahnschrift" : L"Segoe UI", nullptr, static_cast<DWRITE_FONT_WEIGHT>(weight ? weight : DWRITE_FONT_WEIGHT_SEMI_BOLD), DWRITE_FONT_STYLE_NORMAL,
                                                    family == 2 ? DWRITE_FONT_STRETCH_SEMI_CONDENSED : DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &kept))) {
            kept->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            kept->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        return kept.Get();
    }

    bool paint(const std::filesystem::path& file);
};
Painter* g_painter = nullptr;

// ---- Direct lists: what the menu draws from threads of its own lies on top of the script's frame -----------------------------
struct Direct { HANDLE thread; vinco::List building, shown; uint64_t since; };
std::mutex g_directLock;
std::map<DWORD, Direct> g_direct;
thread_local vinco::List* g_mine = nullptr;  // between directBegin and directEnd

std::map<uint64_t, const vinco::List*> directLists() {  // of threads that still live, the one that appeared last on top. Under the lock.
    std::map<uint64_t, const vinco::List*> out;
    for (auto it = g_direct.begin(); it != g_direct.end();) {
        if (it->second.thread && WaitForSingleObject(it->second.thread, 0) == WAIT_OBJECT_0) {
            CloseHandle(it->second.thread);
            it = g_direct.erase(it);
            continue;
        }
        if (!it->second.shown.empty()) out[it->second.since] = &it->second.shown;
        ++it;
    }
    return out;
}

bool Painter::paint(const std::filesystem::path& file) {
    vtest::Image image;
    std::lock_guard<std::mutex> holdDirect(g_directLock);
    std::lock_guard<std::mutex> hold(lock);
    layers.assign(1, vinco::Layer{0, &g_drawn, {}});
    for (const auto& [since, list] : directLists()) layers.push_back({static_cast<int>(since), list, {}});
    bool ok = stage.paint(layers.data(), layers.size(), image) && vtest::savePng(file, image);
    if (!lists.empty()) ok = stage.write(lists / file.filename().replace_extension(L".list"), g_drawn) && ok;
    return ok;
}

// Where a drawing call goes: the direct list of its thread, or the script's. Null: neither, dropped as in the hook.
vinco::List* target() {
    if (g_mine) return g_mine;
    if (GetCurrentThreadId() == g_mainThread && GetCurrentFiber() != g_mainFiber) return &g_building;
    static std::atomic<bool> told{false};
    if (!told.exchange(true)) logf("a drawing call outside of a script and of a direct list is dropped (told once)");
    return nullptr;
}

#include "pagerender_check.inc"  // texts wider than their box, texts on top of each other

// ---- Script fibers ----------------------------------------------------------------------------------------------------
void CALLBACK scriptFiber(void* main) {
    reinterpret_cast<VincoScriptFn>(main)();
    for (;;) SwitchToFiber(g_mainFiber);  // the menu's loop never ends; this only guards a return
}

// The frame for the walks: the texts and rectangles of a list, in its order. Strings keep their memory.
void readFrame(const vinco::List& list, size_t& at) {
    for (const vinco::Item& i : list.items()) {
        if (at == g_frame.size()) g_frame.emplace_back();
        Item& to = g_frame[at++];
        const bool text = i.kind == vinco::Kind::text;
        to.kind = text ? TEXT_ : i.kind == vinco::Kind::rect ? RECT_ : i.kind == vinco::Kind::shape ? SHAPE_ : OTHER_;
        to.x = i.n[0], to.y = i.n[1], to.w = text ? 0.f : i.n[2], to.h = text ? i.n[2] : i.n[3];
        if (to.kind == SHAPE_) {
            const float* const xy = list.corners(i);
            float x1 = to.x = xy[0], y1 = to.y = xy[1];
            for (uint32_t c = 1; c < i.count; ++c) {
                to.x = std::min(to.x, xy[c * 2]), x1 = std::max(x1, xy[c * 2]);
                to.y = std::min(to.y, xy[c * 2 + 1]), y1 = std::max(y1, xy[c * 2 + 1]);
            }
            to.w = x1 - to.x, to.h = y1 - to.y;
        }
        to.rgba = i.colour, to.align = i.align, to.sx = i.family, to.sy = i.weight;
        if (text) to.str.assign(list.letters(i), i.count);
        else to.str.clear();
    }
}

// One script frame: every script runs until its next wait; what they drew is this frame.
void runFrame() {
    g_building.clear();
    for (size_t i = 0; i < g_scripts.size(); ++i) SwitchToFiber(g_scripts[i]);
    if (g_building.dropped()) logf("a list was full, %u things dropped", g_building.dropped());
    std::swap(g_building, g_drawn);
    size_t items = 0;
    readFrame(g_drawn, items);
    std::lock_guard<std::mutex> hold(g_directLock);
    for (const auto& [since, list] : directLists()) readFrame(*list, items);
    g_frame.resize(items);
}

void press(DWORD vk) {
    const BYTE scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    const BOOL extended = vk == VK_NEXT || vk == VK_PRIOR || vk == VK_DIVIDE;
    for (auto h : g_keyHandlers) h(vk, 1, scan, extended, FALSE, FALSE, FALSE);
    runFrame();
    for (auto h : g_keyHandlers) h(vk, 1, scan, extended, FALSE, TRUE, TRUE);
}

// Lets animations and lazy loads settle: a number of frames at about 60 per second.
void settle(int frames) {
    for (int i = 0; i < frames; ++i) {
        runFrame();
        Sleep(16);
    }
}

// Holds a key for a number of frames, with Windows' repeats, and lets it go. `held` is called right before the release.
template <typename F>
void holdKey(DWORD vk, int frames, F held) {
    const BYTE scan = static_cast<BYTE>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    g_rawKey = static_cast<int>(vk);
    for (int i = 0; i < frames; ++i) {
        if (i == 0 || (i > 20 && i % 2 == 0)) for (auto h : g_keyHandlers) h(vk, 1, scan, FALSE, FALSE, i > 0, FALSE);
        settle(1);
    }
    held();
    g_rawKey = 0;
    for (auto h : g_keyHandlers) h(vk, 1, scan, FALSE, FALSE, TRUE, TRUE);
}

// Clicks the middle of the first text of the frame that reads `text` (a button caption). False: no such text.
bool clickText(const wchar_t* text) {
    for (auto& it : g_frame)
        if (it.kind == TEXT_ && it.str == text) {
            g_mouseX = it.x;
            g_mouseY = it.y + 0.004f;
            g_leftDown = true;
            runFrame();
            g_leftDown = false;
            settle(10);
            return true;
        }
    return false;
}
bool clickEither(const wchar_t* text, const wchar_t* modern) { return clickText(text) || clickText(modern); }  // the look Modern has no capitals there
// Clicks a point given in 1920 x 1080 pixels (the same place in every language).
void clickAt(float x, float y) {
    g_mouseX = x / 1920.f, g_mouseY = y / 1080.f;
    g_leftDown = true;
    runFrame();
    g_leftDown = false;
    settle(10);
}
bool frameHas(const wchar_t* text) {
    for (auto& it : g_frame)
        if (it.kind == TEXT_ && it.str == text) return true;
    return false;
}

// Texts of the frame without digits (clocks and counters change from frame to frame).
std::wstring signature(const std::vector<Item>& items) {
    std::wstring s;
    for (auto& it : items)
        if (it.kind == TEXT_)
            for (wchar_t c : it.str)
                if (!iswdigit(c)) s += c;
    return s;
}

// The made-up game (sample_goods.h) with the lists of the studios, and you in it. Never ends: a thread of the menu may still read while the
// program does.
struct MadeUpGame {
    vinco::lists::Lists lists;
    bool fromFile = false, carFromFile = false;
    vinco::sample::Game game;
    vinco::sample::Image image;
    vinco::sample::People people;
    vinco::sample::Weather weather;
};
MadeUpGame* g_game = nullptr;
bool g_testByItself = false;  // the file that starts some parts of the release test was there (menu/release_auto.inc)
using vinco::sample::kPistolInHand;
using vinco::sample::kRifleInHand;
std::atomic<bool> g_listsRead{false};  // the menu has them
// The walks know the names of the made-up lists. With the lists of a file only what holds for every list has to be right.
bool ownLists() { return g_game && g_game->fromFile; }

// VH_RENDER_GAME_LISTS=<file>: what the file has of clothes, uniforms, a weapon and a vehicle takes the place of the made-up ones.
void listsFromFile(MadeUpGame& to) {
    const DWORD room = GetEnvironmentVariableW(L"VH_RENDER_GAME_LISTS", nullptr, 0);
    if (!room) return;
    std::wstring name(room, L'\0');
    name.resize(GetEnvironmentVariableW(L"VH_RENDER_GAME_LISTS", name.data(), room));
    std::ifstream in(std::filesystem::path(name), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    vinco::lists::Left left;
    vinco::lists::Lists lists = vinco::lists::read(text, &left);
    if (left.lines) logf("game lists: %d lines left out, the first is line %d: %s", left.lines, left.first, left.why.c_str());
    if (!lists.size()) return logf("game lists: NOT DONE, nothing can be read in %s", narrow(name).c_str());
    std::string madeUp;
    if (lists.clothes.empty()) lists.clothes = to.lists.clothes, madeUp += " clothes";
    if (const vinco::sample::UniformRow row = vinco::sample::uniformRow(lists); row.uniforms.empty()) {
        lists.uniforms = to.lists.uniforms, lists.uniformPieces = to.lists.uniformPieces, madeUp += " uniforms";
    } else if (row.pieces.empty()) {  // nobody asked for a look in that run: the first uniform gets the pieces of a made-up one
        lists.uniformPieces = to.lists.uniformPieces, madeUp += " uniform-pieces";
        const uint64_t from = to.lists.uniforms.front().model;
        lists.uniformPieces.erase(std::remove_if(lists.uniformPieces.begin(), lists.uniformPieces.end(), [from](const auto& p) { return p.model != from || p.look != 0; }), lists.uniformPieces.end());
        for (auto& p : lists.uniformPieces) p.model = row.uniforms.front().key;
    }
    if (lists.guns.empty() || lists.gunParts.empty()) lists.guns = to.lists.guns, lists.gunPlaces = to.lists.gunPlaces, lists.gunParts = to.lists.gunParts, madeUp += " weapon";
    if (lists.cars.empty() || lists.carParts.empty()) lists.cars = to.lists.cars, lists.carParts = to.lists.carParts, madeUp += " vehicle";
    else to.carFromFile = true;
    to.lists = std::move(lists), to.fromFile = true;
    logf("game lists: %zu clothes, %zu uniforms, %zu parts of a weapon, %zu parts of a vehicle; not in the file and made up:%s", to.lists.clothes.size(), to.lists.uniforms.size(),
         to.lists.gunParts.size(), to.lists.carParts.size(), madeUp.empty() ? " nothing" : madeUp.c_str());
}
bool isYours(const vinco::lists::Cloth& c) { return c.who == "Jason" || c.who == "Both"; }  // you are Jason: what the wardrobe has for you
std::wstring translated(const std::string& english) {  // by the menu itself, as it does with what it draws
    const char* const said = g_filter ? g_filter(english.c_str()) : nullptr;
    return wide(said ? said : english.c_str());
}
// Which names of the lists the pictures show: tests/page_fit_test.py wants to know whether its walks have measured any. A name that a page
// shortens ("Night Fishing Cham...", "Shirts: Short Sleeve ...") or writes in two lines counts as well, and one in the language of the menu:
// "Navy pilot (man)" is "Marine, Pilot (Mann)" there.
class ShownNames {
public:
    void look(const std::vector<Item>& frame) {
        if (!g_game) return;
        if (kinds_.empty()) collect();
        std::wstring all, joined;  // a text in each line; one behind the other
        std::vector<std::wstring> cut;
        std::wstring before;  // the text drawn before this one: the first line of a name
        for (const Item& it : frame) {
            if (it.kind != TEXT_) continue;
            const std::wstring first = std::exchange(before, it.str);
            all += it.str + L'\n', joined += it.str + L' ';
            if (it.str.size() < 8 || (it.str.back() != L'\x2026' && it.str.compare(it.str.size() - 3, 3, L"...") != 0)) continue;
            cut.push_back(it.str.substr(0, it.str.find_last_not_of(L" .\x2026") + 1));
            cut.push_back(first + L' ' + cut.back());
            const std::wstring& last = cut[cut.size() - 2];
            if (const size_t named = last.find(L": "); named != std::wstring::npos && last.size() >= named + 8) cut.push_back(last.substr(named + 2));
        }
        const auto has = [&](const std::wstring& name) {
            return all.find(name) != std::wstring::npos || (name.find(L' ') != std::wstring::npos && joined.find(name) != std::wstring::npos) ||
                   std::any_of(cut.begin(), cut.end(), [&name](const std::wstring& c) { return name.rfind(c, 0) == 0; });
        };
        for (Kind& k : kinds_)
            for (auto& [name, is] : k.names) is.shown = is.shown || has(name) || (is.said != name && has(is.said));
    }
    void tell() const {
        for (const Kind& k : kinds_) {
            size_t shown = 0, longest = 0, longestShown = 0;
            for (const auto& [name, is] : k.names) longest = std::max(longest, name.size()), shown += is.shown, longestShown = is.shown ? std::max(longestShown, name.size()) : longestShown;
            logf("names in the pictures: %s: %zu of %zu, the longest with %zu of %zu letters", k.what, shown, k.names.size(), longestShown, longest);
        }
    }

private:
    struct Name { std::wstring said; bool shown = false; };  // said: in the language of the menu
    struct Kind { const char* what; std::map<std::wstring, Name> names; };
    std::vector<Kind> kinds_;
    void collect() {
        const auto& all = g_game->lists;
        const auto add = [this](const char* what, const auto&... lists) {
            Kind k{what, {}};
            const auto from = [&k](const auto& list) { for (const auto& one : list) if (const std::wstring name = wide(one.name.c_str()); name.size() >= 4) k.names[name].said = translated(one.name); };
            (from(lists), ...);
            kinds_.push_back(std::move(k));
        };
        std::vector<vinco::lists::Cloth> yours;
        std::copy_if(all.clothes.begin(), all.clothes.end(), std::back_inserter(yours), isYours);
        const vinco::sample::UniformRow row = vinco::sample::uniformRow(all);
        std::vector<vinco::lists::UniformPiece> pieces(row.pieces.size());  // of the look the walk goes to
        for (size_t i = 0; i < pieces.size(); ++i) pieces[i].name = row.pieces[i];
        add("clothes", yours), add("uniforms", row.uniforms), add("pieces", pieces), add("weapon", all.guns, all.gunParts), add("vehicle", all.carParts);
    }
} g_shownNames;
// Something a search field takes that leads to one of the longest names of a list: the longest piece of it without marks, 30 letters at most.
std::string longestName(const std::string& kind, size_t which) {
    std::vector<std::string> names;
    if (!g_game) return {};
    const auto from = [&names](const auto& list, const auto& wanted) { for (const auto& one : list) if (wanted(one)) names.push_back(one.name); };
    const auto every = [](const auto&) { return true; };
    if (kind == "clothes") from(g_game->lists.clothes, isYours);
    if (kind == "weapon") from(g_game->lists.gunParts, every);
    if (kind == "vehicle") from(g_game->lists.carParts, every);
    std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return a.size() != b.size() ? a.size() > b.size() : a < b; });
    names.erase(std::unique(names.begin(), names.end()), names.end());
    if (which >= names.size()) return {};
    std::string best, piece;
    for (const char c : names[which] + "\n") {
        if (c == ' ' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) { piece += c; continue; }
        if (piece.size() > best.size()) best = piece;
        piece.clear();
    }
    if (best.size() > 30) best.resize(best.find_last_of(' ', 30) == std::string::npos ? 30 : best.find_last_of(' ', 30));
    return std::string(textcore::trimView(best));
}
// The pictures of the wardrobe are found by the number of a piece. A made-up one takes the number of a piece of its kind that has a
// picture, in its colour when there is one; the files are those beside the menu. Without them it keeps a number of its own.
void likePictures(std::vector<vinco::lists::Cloth>& clothes) {
    static const struct { const char *kind, *word; } kWords[] = {
        {"Hats & caps", " cap "}, {"Helmets", " helmet "}, {"Masks & bandanas", " bandana "}, {"Headphones", " headphones "}, {"Glasses", " shades "}, {"T-shirts & tops", " t-shirt "},
        {"Shirts", " shirt "}, {"Hoodies", " hoodie "}, {"Sweaters", " sweater "}, {"Dresses", " dress "}, {"Swimsuits & bodysuits", " swimsuit "}, {"Outfits", " coveralls "},
        {"Jackets", " jacket "}, {"Body armor", " armor "}, {"Pants", " jeans "}, {"Shorts", " shorts "}, {"Skirts", " skirt "}, {"Shoes", " low "}, {"Socks", " socks "}, {"Watches", " watch "},
        {"Bracelets", " bracelet "}, {"Necklaces", " chain "}, {"Earrings", " hoops "}, {"Rings", " ring "}, {"Gloves", " gloves "}, {"Bags", " bag "}};
    struct Known { uint32_t hash; std::string name, colour; };
    const auto lower = [](std::string t) { for (char& c : t) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c); return " " + t + " "; };
    std::set<uint32_t> pictures;
    std::vector<Known> known;
    std::string line;
    for (std::ifstream in(std::filesystem::path(g_dir) / L"VINCO_Thumbs.tsv"); std::getline(in, line);)
        if (const auto c = textcore::cells(line); c.size() == 5 && c[0] == "clothing") pictures.insert(static_cast<uint32_t>(strtoul(std::string(c[2]).c_str(), nullptr, 16)));
    for (const auto& top : vhclothes::kTopKinds) pictures.erase(top.item);  // the menu sorts these by their number, under other titles
    for (std::ifstream in(std::filesystem::path(g_dir) / L"VINCO_Clothing.tsv"); std::getline(in, line);)
        if (const auto c = textcore::cells(line); c.size() == 3 && line[0] == '0')
            if (const auto hash = static_cast<uint32_t>(strtoul(std::string(c[0]).c_str(), nullptr, 16)); pictures.erase(hash)) known.push_back({hash, lower(std::string(c[1])), lower(std::string(c[2]))});
    for (vinco::lists::Cloth& c : clothes) {
        const char* word = nullptr;
        for (const auto& w : kWords)
            for (const auto& k : vhclothes::kKinds)
                if (k.type == c.type && !std::strcmp(k.title, w.kind)) word = w.word;
        const std::string colour = lower(c.variant);
        Known* best = nullptr;
        for (Known& k : known) {
            const bool same = k.colour == colour;
            if (!word || k.name.find(word) == std::string::npos || (best && !same)) continue;
            best = &k;
            if (same) break;
        }
        if (best) c.goods = best->hash, best->name.clear();
    }
}
// Places the menu knows no kind of, for tests/weaponplacestest.cpp: one whose word it knows ("hguard") with a name that says nothing to it, one
// with a known word and no name, one it knows nothing of but the name, and one that is nothing else than "More".
void addPlaces(vinco::sample::Game& game) {
    const struct { const char *place, *name, *part; } all[] = {{"slotid_weaponmod_autorifle_assault_hguard", "Vorderschaft", "Long one"},
                                                               {"slotid_weaponmod_autorifle_assault_forend", nullptr, "Ribbed one"},
                                                               {"sample place of the rifle", "Rail plate", "Flat one"},
                                                               {"slotid_weaponmod_autorifle_assault_slide", "Schlitten", "Polished one"}};
    for (const auto& a : all) {
        vinco::sample::Item part;
        const uint32_t place = vinco::goods::joaat(a.place);
        part.hash = vinco::goods::joaat(a.part), part.cls = vinco::goods::cls::weaponPart, part.type = 900 + static_cast<uint32_t>(&a - all);
        part.fits = {place}, part.labels = {{vinco::goods::label::name, a.part}};
        for (auto& g : game.items)
            if (std::count(g.fits.begin(), g.fits.end(), vinco::sample::kRifleSlot)) g.offers.push_back(place);
        if (a.name) game.words[place] = a.name;
        game.items.push_back(std::move(part));
    }
}
void loadMadeUpGame() {
    bool wanted = false;
    for (const wchar_t* const name : {L"VH_RENDER_VEHICLE", L"VH_RENDER_WEAPON", L"VH_RENDER_WARDROBE", L"VH_RENDER_LIBRARY", L"VH_RENDER_GAME", L"VH_RENDER_GAME_LISTS"})
        wanted |= GetEnvironmentVariableW(name, nullptr, 0) != 0;
    if (!wanted) return;
    g_game = new MadeUpGame;
    g_game->lists = vinco::sample::madeUpLists();
    likePictures(g_game->lists.clothes);
    listsFromFile(*g_game);
    vinco::sample::put(g_game->game, g_game->lists);
    if (GetEnvironmentVariableW(L"VH_RENDER_PLACES", nullptr, 0)) addPlaces(g_game->game);
    if (!g_game->image.put(g_game->game) || !g_game->image.vehicle(vinco::sample::kCar) || !g_game->people.put(g_game->image, g_game->lists)) logf("no memory for the made-up game"), g_game = nullptr;
    // The rehearsal of the release test would wait for a weather that never changes here.
    if (g_game && !GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0) && !g_game->weather.put(g_game->image)) logf("no memory for the made-up weather");
}

// VH_RENDER_VEHICLE=<vehicle model key, hex> puts the player into a stand-in vehicle for the workshop studio (2026-12-22):
// it exists, has that model, and has part slots that can be filled, emptied and read back through the natives the menu
// uses. Its parts are those of the made-up game: some are on it from the start, some it does not take. It shows the screens
// and tests the menu's own bookkeeping, not the game.
struct StandInVehicle {
    bool on = false;
    uint64_t key = 0;
    std::map<uint32_t, int> slotOf;
    std::map<int, uint32_t> slots;
    std::set<uint32_t> kit;
    std::set<uint32_t> wheels{0xFFFF0001u, 0xFFFF0002u, 0xFFFF0003u, 0xFFFF0004u};  // on the car, but the game names no place for them
    int throws = 0;  // fitting a part of this place takes the four wheels off, as "Wheel 38" did in the game on 2026-12-22
    int build = 0, takesOff = 0, putsOn = 0, paint = 0;  // "Pro Builds": fitting one also empties one slot and fills another
    uint32_t putsOnItem = 0;
    int calls = 0;  // fits and removals asked for
} g_car;
void loadStandInVehicle() {
    wchar_t key[32] = {};
    if (!GetEnvironmentVariableW(L"VH_RENDER_VEHICLE", key, 32)) return;
    // On foot only the places of the parts are answered. The rehearsal of the release test begins on foot.
    g_car.on = wcscmp(key, L"foot") != 0 && !GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0);
    g_car.key = wcstoull(key, nullptr, 16);
    if (!g_game) return;
    if (g_game->carFromFile) g_car.key = g_game->lists.cars.front().model;
    using vinco::lists::Goes;
    const auto place = [](const char* word) { return static_cast<int>(vinco::goods::joaat(word)); };
    g_car.build = 0x46E7A30F, g_car.takesOff = place("induction"), g_car.putsOn = 0x235E97C9, g_car.paint = place("paint1_colour");
    for (const auto& p : g_game->lists.carParts) {
        const int slot = static_cast<int>(p.place);
        g_car.slotOf[p.id] = slot;
        if (p.goes != Goes::refused) g_car.kit.insert(p.id);
        if (p.goes == Goes::on) g_car.slots[slot] = p.id;
        if (slot == g_car.putsOn && p.goes == Goes::own && !g_car.putsOnItem) g_car.putsOnItem = p.id;
    }
}

// VH_RENDER_WEAPON=0x298D4E30 (0 = empty hands): the weapon workshop with a stand-in inventory, so that fitting, undo and
// the saved builds run offline: root > character > wardrobe (body) and character > gun > base part > the first parts of
// every slot, the standard ones fitted. Nothing here says how the game behaves; it answers the way the menu's reader
// expects the records.
namespace weaponrig {
struct Part { int parent; uint32_t item, slot; bool worn; };  // parent: an earlier line of the same gun, -1: the character
struct Node { uint32_t item = 0, slot = 0; int parent = -1; bool worn = false; std::vector<int> kids; };
std::vector<Node> g_nodes;
std::vector<uint64_t> g_args;
uint32_t g_hand = 0;     // the weapon in hand; 0x5595784F = unarmed
int g_wardrobe = -1;
bool g_refuse = false;   // the game takes nothing (equip answers 0)
bool g_object = true;    // a weapon object for the script camera
std::set<int> g_down;    // keys held, for keyDown
bool on() {
    static const bool yes = GetEnvironmentVariableW(L"VH_RENDER_WEAPON", nullptr, 0) != 0;
    return yes;
}
// What the bag holds: VH_RENDER_BAG=<file>, or two guns with made-up parts. The file, cells separated by tabs:
//   gun <weapon>     part <parent> <item> <slot> <1: worn>     the first part of a gun is the gun itself
std::map<uint32_t, std::vector<Part>>& bag() {
    static std::map<uint32_t, std::vector<Part>> guns = [] {
        std::map<uint32_t, std::vector<Part>> out;
        wchar_t file[MAX_PATH] = {};
        FILE* f = GetEnvironmentVariableW(L"VH_RENDER_BAG", file, MAX_PATH) ? _wfopen(file, L"r") : nullptr;
        if (f) {
            char line[256];
            std::vector<Part>* gun = nullptr;
            while (fgets(line, sizeof(line), f)) {
                unsigned a = 0, b = 0;
                int parent = 0, worn = 0;
                if (sscanf_s(line, "gun %x", &a) == 1) gun = a ? &out[a] : nullptr;
                else if (gun && sscanf_s(line, "part %d %x %x %d", &parent, &a, &b, &worn) == 4 && parent >= -1 && parent < static_cast<int>(gun->size())) gun->push_back({parent, a, b, worn != 0});
            }
            fclose(f);
            return out;
        }
        if (!g_game) return out;
        // The gun of the lists with the parts that lie with it, and the pistol of the made-up game with its normal base part and all that
        // fits on that one; the first in each place is on.
        for (const auto& g : g_game->lists.guns) {
            std::vector<Part>& gun = out[g.goods];
            gun = {{-1, g.goods, 0x7A78C04Du, true}};
            const auto own = [&](const vinco::lists::GunPart& p) {
                return std::any_of(g_game->lists.gunPlaces.begin(), g_game->lists.gunPlaces.end(), [&p](const auto& at) { return at.gun == p.gun && at.place == p.place && at.own; });
            };
            using vinco::lists::Lies;
            for (const bool base : {true, false})  // the base part first: all others sit on it
                for (const auto& p : g_game->lists.gunParts)
                    if (p.gun == g.goods && base == (own(p) && p.lies == Lies::on)) {
                        if (p.lies != Lies::no) gun.push_back({own(p) || gun.size() < 2 ? 0 : 1, p.goods, p.place, p.lies == Lies::on});
                    }
        }
        if (!out.count(kPistolInHand)) {
            std::vector<Part>& gun = out[kPistolInHand];
            const uint32_t base = vinco::sample::kPistolBase;
            gun = {{-1, kPistolInHand, 0x7A78C04Du, true}, {0, base, vinco::sample::kPistolSlot, true}};
            const auto& goods = g_game->game.items;
            const auto of = std::find_if(goods.begin(), goods.end(), [&](const auto& g) { return g.hash == base; });
            for (const uint32_t place : of->offers) {
                bool first = true;
                for (const auto& g : goods)
                    if (std::count(g.fits.begin(), g.fits.end(), place)) gun.push_back({1, g.hash, place, std::exchange(first, false)});
            }
        }
        return out;
    }();
    return guns;
}
int add(int parent, uint32_t item, uint32_t slot, bool worn) {
    Node n;
    n.item = item, n.slot = slot, n.parent = parent, n.worn = worn;
    g_nodes.push_back(n);
    const int at = static_cast<int>(g_nodes.size()) - 1;
    if (parent >= 0) g_nodes[static_cast<size_t>(parent)].kids.push_back(at);
    return at;
}
void build(uint32_t weapon) {
    if (weapon == kRifleInHand && g_game && g_game->fromFile) weapon = g_game->lists.guns.front().goods;  // the walks ask for the rifle: the weapon of the file
    g_nodes.clear();
    g_hand = weapon ? weapon : 0x5595784Fu;
    const int root = add(-1, 0x11111111u, 0, false), who = add(root, 0x4F31C2D3u, 0, false);
    g_wardrobe = add(who, 0x350BCC77u, 0x3DABBFA7u, false);
    add(g_wardrobe, 0x28B9713Fu, 0, true);
    if (const auto gun = bag().find(weapon); gun != bag().end()) {
        const int first = static_cast<int>(g_nodes.size());
        for (const Part& p : gun->second) add(p.parent < 0 ? who : first + p.parent, p.item, p.slot, p.worn);
    }
    if (!g_game) return;  // and the same as the memory of the game, where the menu looks for your things
    std::vector<vinco::sample::People::Thing> things;
    for (const Node& n : g_nodes) things.push_back({n.item, n.slot, n.parent});
    g_game->people.setThings(things);
}
int find(const uint64_t* g) { return g && g[1] == 0x5EED && g[0] >= 1 && g[0] <= g_nodes.size() ? static_cast<int>(g[0]) - 1 : -1; }
void record(int at, uint8_t* r) {
    const Node& n = g_nodes[static_cast<size_t>(at)];
    const uint64_t guid[2] = {static_cast<uint64_t>(at) + 1, 0x5EED}, up[2] = {static_cast<uint64_t>(n.parent) + 1, 0x5EED};
    const uint32_t kids = static_cast<uint32_t>(n.kids.size());
    memset(r, 0, 128);
    memcpy(r, guid, 16);
    memcpy(r + 0x10, &n.item, 4);
    if (n.parent >= 0) memcpy(r + 0x14, up, 16);
    memcpy(r + 0x24, &n.slot, 4);
    r[0x28] = n.worn;
    memcpy(r + 0x38, &kids, 4);
}
void answer(uint64_t id, uint64_t* out) {
    auto ptr = [](size_t i) { return i < g_args.size() ? reinterpret_cast<uint64_t*>(g_args[i]) : nullptr; };
    auto num = [](size_t i) { return i < g_args.size() ? static_cast<uint32_t>(g_args[i]) : 0u; };
    if (id == 0x6471F11FF69D8A77ull) out[0] = 2;                                             // the player
    else if (id == 0x465FE2ABC5781BB4ull && ptr(2)) *ptr(2) = g_hand, out[0] = 1;             // ped (2 cells), weapon*
    else if (id == 0x5C09919CEC2DCB5Dull) out[0] = 7;                                         // inventory id
    else if (id == 0xE14D40F7F7B2B95Dull) out[0] = 0x072B3FF4u;                               // Jason
    else if (id == 0xD1F0E9882BD42914ull) out[0] = 1;                                         // DOES_ENTITY_EXIST
    else if (id == 0x15B993B9A8320786ull) out[0] = 3;                                         // CREATE_CAMERA
    else if (id == 0x650F4A03C4C6F56Cull && g_object && g_hand != 0x5595784Fu) out[0] = 9;    // the weapon object
    else if (id == 0x4F1ED7B7E7660CD7ull && g_args.size() >= 4) memcpy(out, &g_args[2], 16);  // offset in the world: at 0, 0, 0
    else if (id == 0xE7A37576779202C1ull && ptr(4)) {
        ptr(4)[0] = static_cast<uint64_t>(g_wardrobe) + 1, ptr(4)[1] = 0x5EED, out[0] = 1;
    } else if (id == 0x3B546F7668FF1710ull) {
        const int at = find(ptr(1));
        if (at >= 0 && ptr(2)) record(at, reinterpret_cast<uint8_t*>(ptr(2))), out[0] = 1;
    } else if (id == 0xD4C7C4BB3265B7A0ull) {
        const int at = find(ptr(1));
        if (at >= 0 && ptr(3) && num(2) < g_nodes[static_cast<size_t>(at)].kids.size())
            record(g_nodes[static_cast<size_t>(at)].kids[num(2)], reinterpret_cast<uint8_t*>(ptr(3))), out[0] = 1;
    } else if (id == 0x7AD89F2F8CBCEE1Dull) {
        const int at = find(ptr(1));
        if (at >= 0 && !g_refuse) g_nodes[static_cast<size_t>(at)].worn = num(2) != 0, out[0] = 1;
    }
}
}  // namespace weaponrig

// ---- Natives --------------------------------------------------------------------------------------------------------------
uint64_t g_native = 0;
std::vector<uint64_t> g_args;

#include "pagerender_script.inc"  // steps from a file

void answerFromWorld(uint64_t* cells) {  // g_native with g_args; cells come in as zeros
    static const bool panel = GetEnvironmentVariableW(L"VH_RENDER_PANEL", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_RESTORE", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_LIBRARY", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_WARDROBE", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_CHARACTER", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0) != 0 ||
                              GetEnvironmentVariableW(L"VH_RENDER_INSPECT", nullptr, 0) != 0;
    if (panel && g_native == 0x6471F11FF69D8A77ull) cells[0] = 2;  // a player: the Lua mods load only with one
    if (!g_car.on && g_native == 0xAC7E989CA0303B7Aull && !g_args.empty())
        if (const auto it = g_car.slotOf.find(static_cast<uint32_t>(g_args[0])); it != g_car.slotOf.end()) cells[0] = static_cast<uint32_t>(it->second);
    if (g_game) {  // you play: only then the menu reads the lists of the game
        if (g_native == 0x6471F11FF69D8A77ull) cells[0] = 2;  // you
        if (g_native == 0xB7CB1BED799F158Eull) cells[0] = 1;  // the game's own camera is on you
        if (g_native == 0xE14D40F7F7B2B95Dull) cells[0] = 0x072B3FF4u;  // you are Jason
    }
    if (g_car.on) {
        const auto item = [](size_t at) { return at < g_args.size() ? static_cast<uint32_t>(g_args[at]) : 0u; };  // an entity takes two cells
        const auto slot = [](uint32_t id) { const auto it = g_car.slotOf.find(id); return it == g_car.slotOf.end() ? 0 : it->second; };
        switch (g_native) {
            case 0xE5D157829F6B52FEull: cells[0] = cells[1] = 5; break;       // the vehicle used by the player
            case 0xD1F0E9882BD42914ull: cells[0] = 1; break;                    // it exists
            case 0x6DEF2C9A2589560Cull: cells[0] = g_car.key; break;            // its model
            case 0x15B993B9A8320786ull: cells[0] = 7; break;                    // a camera
            case 0xAC7E989CA0303B7Aull: cells[0] = static_cast<uint32_t>(slot(item(0))); break;
            case 0xCC9674C536710C5Cull: {  // the colour of a paint, whatever its place. 0: none is named for it
                if (g_args.size() < 4 || !g_game) break;
                const auto& parts = g_game->lists.carParts;
                const auto p = std::find_if(parts.begin(), parts.end(), [&](const auto& is) { return is.id == item(0) && is.colour >= 0; });
                if (p == parts.end()) break;
                for (int i = 0; i < 3; ++i) *reinterpret_cast<int*>(g_args[static_cast<size_t>(i) + 1]) = static_cast<int>(p->colour >> (16 - 8 * i) & 0xFF);
                cells[0] = 1;
                break;
            }
            case 0x5F92584040AFFA8Bull: {
                const auto it = g_car.slots.find(static_cast<int>(item(2)));
                cells[0] = it == g_car.slots.end() ? 0 : it->second;
                break;
            }
            case 0xF8D9720AB9633C40ull:
                ++g_car.calls;
                if (item(2) >= 0xFFFF0001u && item(2) <= 0xFFFF0004u) { g_car.wheels.insert(item(2)); break; }
                if (g_car.throws && g_car.kit.count(item(2)) && slot(item(2)) == g_car.throws) g_car.wheels.clear();
                if (g_car.kit.count(item(2))) g_car.slots[slot(item(2))] = item(2);
                if (g_car.kit.count(item(2)) && slot(item(2)) == g_car.build) {
                    g_car.slots.erase(g_car.takesOff);
                    g_car.slots[g_car.putsOn] = g_car.putsOnItem;
                }
                break;
            case 0xBAF45734DD937C4Eull: {
                ++g_car.calls;
                const auto it = g_car.slots.find(slot(item(2)));
                if (it != g_car.slots.end() && it->second == item(2)) g_car.slots.erase(it);
                break;
            }
            default: break;
        }
    }
    if (weaponrig::on()) weaponrig::answer(g_native, cells);
    if (g_game) g_game->people.answer(g_native, g_args, cells);
    renderscript::answer(g_native, cells);
    world::answer(g_native, g_args, cells);  // only while a step of the release test needs it
}

// ---- The stand-in table -----------------------------------------------------------------------------------------------------
int addScript(VincoScriptFn main) {
    void* const fiber = main ? CreateFiber(1 << 20, scriptFiber, reinterpret_cast<void*>(main)) : nullptr;
    if (fiber) g_scripts.push_back(fiber);
    return fiber != nullptr;
}
void waitFrame(uint32_t) {
    if (GetCurrentThreadId() == g_mainThread && GetCurrentFiber() != g_mainFiber) SwitchToFiber(g_mainFiber);
}

// Hands the cells to whoever answers. 16 cells come back.
void answerNative(uint64_t id, const uint64_t* cells, int count, uint64_t* out) {
    uint64_t room[32] = {};  // some answers are written in pieces of 16 bytes
    g_native = id;
    g_args.assign(cells, cells + count);
    if (weaponrig::on()) weaponrig::g_args = g_args;
    answerFromWorld(room);
    std::memcpy(out, room, 16 * sizeof(uint64_t));
}
int callNative(uint64_t id, const uint64_t* cells, int count, uint64_t result[16], uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    if (count < 0 || count > 32) return VINCO_CALL_BAD_COUNT;
    if (GetCurrentThreadId() != g_mainThread || GetCurrentFiber() == g_mainFiber) {
        static std::atomic<bool> told{false};
        if (!told.exchange(true)) logf("native 0x%016llX was asked for while no script runs (told once)", static_cast<unsigned long long>(id));
        return VINCO_CALL_NOT_HERE;
    }
    if (std::exchange(renderscript::g_fault, false)) RaiseException(static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION), 0, 0, nullptr);
    if (renderscript::g_counts) ++renderscript::g_asked[id];
    answerNative(id, cells, count, result);
    return VINCO_CALL_DONE;
}

void addKeys(VincoKeyFn handler) {
    if (handler) g_keyHandlers.push_back(handler);
}
void dropKeys(VincoKeyFn handler) { g_keyHandlers.erase(std::remove(g_keyHandlers.begin(), g_keyHandlers.end(), handler), g_keyHandlers.end()); }
int keyDown(int vk) {
    return (vk == VK_LBUTTON && g_leftDown) || (g_rawKey && vk == g_rawKey) || (g_heldVk && vk == g_heldVk) || weaponrig::g_down.count(vk) != 0;
}
int mousePosition(float* x, float* y) {  // only while the walk holds the button: a pointer that rests somewhere would light things up
    if (!g_leftDown || !x || !y) return 0;
    *x = g_mouseX;
    *y = g_mouseY;
    return 1;
}

void drawFill(const VincoArea* area, uint32_t rgba) {
    if (vinco::List* to = target()) vinco::addFill(*to, area, rgba);
}
void drawText(const char* utf8, float x, float y, const VincoTextLook* look) {
    vinco::List* const to = target();
    if (!to) return;
    const bool ofScript = to == &g_building;  // texts of a direct list have chosen their language already
    if (ofScript && look && look->side != VINCO_TEXT_AROUND) note(utf8);
    vinco::addText(*to, utf8, x, y, look, ofScript ? g_filter : nullptr);
}
void drawPolygon(const float* xy, int count, uint32_t rgba) {
    if (vinco::List* to = target()) to->shape(xy, count, rgba);
}
void drawPolygonBlend(const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
    if (vinco::List* list = target()) list->blend(xy, count, from, to, x0, y0, x1, y1);
}
void directBegin() {
    std::lock_guard<std::mutex> hold(g_directLock);
    Direct& d = g_direct[GetCurrentThreadId()];
    if (!d.thread) d.thread = OpenThread(SYNCHRONIZE, FALSE, GetCurrentThreadId());
    d.building.clear();
    g_mine = &d.building;
}
void directEnd() {
    static uint64_t appeared = 0;
    if (!g_mine) return;
    std::lock_guard<std::mutex> hold(g_directLock);
    Direct& d = g_direct[GetCurrentThreadId()];
    if (d.shown.empty()) d.since = ++appeared;
    std::swap(d.building, d.shown);
    g_mine = nullptr;
}

int textureFile(const char* utf8Path) {
    if (!utf8Path || !*utf8Path) return -1;
    const std::filesystem::path path = (std::filesystem::path(g_dir) / wide(utf8Path)).lexically_normal();  // an absolute one stays
    std::lock_guard<std::mutex> hold(g_painter->lock);
    return g_painter->stage.file(path);
}
int textureBitmap() {
    std::lock_guard<std::mutex> hold(g_painter->lock);
    return g_painter->stage.memory();
}
int textureUpdate(int texture, const uint32_t* bgra, int width, int height) {
    if (!bgra || width < 1 || width > 2048 || height < 1 || height > 2048) return 0;
    vtest::Image copy;
    copy.w = width, copy.h = height;
    copy.px.assign(bgra, bgra + static_cast<size_t>(width) * static_cast<size_t>(height));
    std::lock_guard<std::mutex> hold(g_painter->lock);
    return g_painter->stage.fill(texture, copy);
}
void textureFree(int texture) { g_painter->stage.pictures->giveBack(texture); }
void drawImage(int texture, const VincoArea* area, const VincoPixels* part, float opacity) {
    vinco::List* const to = target();
    if (to && g_painter->stage.pictures->drawn(texture)) vinco::addImage(*to, texture, area, part, opacity);
}
void notify(const char* utf8) { logf("notification: %s", utf8 ? utf8 : ""); }

// Things in the made-up world are there at once: a ticket is the place of its answer, from 1 on.
std::vector<std::pair<bool, VincoRef>> g_tickets;
uint32_t start(char kind, uint64_t model, const float* at, float heading) {
    if (!at) return 0;
    if (kind == 'p' && g_game && !g_game->people.hiddenThere && g_game->people.knows(model)) {  // for the menu's own reading of a uniform
        g_game->people.makeHidden(model);
        g_tickets.push_back({true, VincoRef{vinco::sample::People::kHidden, 0}});
        return static_cast<uint32_t>(g_tickets.size());
    }
    world::V place;
    place.x = at[0], place.y = at[1], place.z = at[2];
    uint64_t made[2] = {};
    const bool ok = world::make(kind, model, &place, heading, made);
    g_tickets.push_back({ok, VincoRef{made[0], made[1]}});
    return static_cast<uint32_t>(g_tickets.size());
}
int taskState(uint32_t ticket, VincoRef* out) {
    if (!ticket || ticket > g_tickets.size() || !g_tickets[ticket - 1].first) return 3;
    if (out) *out = g_tickets[ticket - 1].second;
    return 2;
}
int vehicleParts(const VincoRef*, uint32_t* out, int most) {
    if (!g_car.on || !out) return -1;
    int n = 0;
    for (const auto& s : g_car.slots) if (n < most) out[n++] = s.second;
    for (const uint32_t w : g_car.wheels) if (n < most) out[n++] = w;
    return n;
}

void logLine(const char* utf8) {
    if (!utf8) return;
    if (strstr(utf8, "release test: SUMMARY ")) g_testOver = true;
    if (strstr(utf8, "script exception")) g_scriptEnded = true;
    if (strstr(utf8, "the game's list of vehicle parts read from the game")) g_listsRead = true;  // it comes after the goods
    if (strstr(utf8, "opens unified control")) g_menuReady = true;
    static const bool rehearsal = GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0) != 0;
    if (rehearsal) world::step(utf8);
    logText(utf8);
}
uint32_t logPath(const char* base, char* out, uint32_t size) {
    if (!base || !*base || strpbrk(base, "\\/:*?\"<>|")) return 0;
    const std::string path = narrow(g_dir + L"\\logs\\") + base + "_render.log";
    const auto need = static_cast<uint32_t>(path.size() + 1);
    if (out && size >= need) memcpy(out, path.c_str(), need);
    return need;
}

void fillTable() {
    static std::wstring logs;
    logs = g_dir + L"\\logs";
    std::error_code e;
    std::filesystem::create_directories(logs, e);
    g_table = vtest::makeHook();  // harmless answers for all that is not named here
    g_table.folder = g_dir.c_str(), g_table.logFolder = logs.c_str();
    g_table.addScript = addScript, g_table.wait = waitFrame;
    if (GetEnvironmentVariableW(L"VH_RENDER_HIDES", nullptr, 0)) g_table.hidePhase = [](int, int) { return 1; };
    g_table.callNative = callNative;
    g_table.addKeys = addKeys, g_table.dropKeys = dropKeys, g_table.keyDown = keyDown;
    g_table.mouseMode = [](int on) {
        if (g_mouseMode != (on != 0)) g_wheel = 0;
        g_mouseMode = on != 0;
    };
    g_table.mousePosition = mousePosition;
    g_table.mouseWheel = [] { return std::exchange(g_wheel, 0); };  // it adds up until somebody asks, as in hook/pointer.h
    g_table.fill = drawFill, g_table.text = drawText, g_table.polygon = drawPolygon, g_table.polygonBlend = drawPolygonBlend;
    g_table.textureFile = textureFile, g_table.textureBitmap = textureBitmap, g_table.textureUpdate = textureUpdate, g_table.textureFree = textureFree;
    g_table.image = drawImage;
    g_table.directBegin = directBegin, g_table.directEnd = directEnd;
    g_table.textFilter = [](VincoTextFn filter) { g_filter = filter; };
    g_table.notify = notify;
    g_table.freezeClock = [](int) { return 1; };
    g_table.startPed = [](uint64_t model, const float* at, float heading) { return start('p', model, at, heading); };
    g_table.startVehicle = [](uint64_t model, const float* at, float heading) { return start('v', model, at, heading); };
    g_table.startObject = [](uint64_t model, const float* at) { return start('o', model, at, 0.f); };
    g_table.taskState = taskState, g_table.vehicleParts = vehicleParts;
    g_table.log = logLine, g_table.logPath = logPath;
    if (g_game) g_table.gameBase = g_game->image.base, g_table.gameSize = vinco::sample::Image::size;
}

// ---- Loading and ending the menu ----------------------------------------------------------------------------------------
struct Menu {
    HMODULE module = nullptr;
    VincoStopFn stop = nullptr;
};
bool startMenu(const wchar_t* asi, Menu& menu) {
    fillTable();
    // Nobody is here to answer the licence window (menu/licence_gate.inc); only its own walk wants to be asked.
    SetEnvironmentVariableW(L"VINCO_TEST_RUN", GetEnvironmentVariableW(L"VH_RENDER_LICENCE", nullptr, 0) ? nullptr : L"1");
    menu.module = LoadLibraryW(asi);
    if (!menu.module) return logf("could not load the menu (error %lu)", GetLastError()), false;
    const auto begin = reinterpret_cast<VincoStartFn>(reinterpret_cast<void*>(GetProcAddress(menu.module, "vincoStart")));
    menu.stop = reinterpret_cast<VincoStopFn>(reinterpret_cast<void*>(GetProcAddress(menu.module, "vincoStop")));
    if (!begin || !menu.stop) return logf("this is no plugin of VINCO: vincoStart or vincoStop is missing"), menu.stop = nullptr, false;
    redirect(menu.module);
    if (begin(&g_table) == 1) return true;
    menu.stop = nullptr;  // it did not start, so there is nothing to stop
    return logf("the menu does not want to run"), false;
}

// ---- Driver ---------------------------------------------------------------------------------------------------------
struct Shots {  // saves the frame: a picture, a line of pages.tsv, the measuring
    Painter& painter;
    std::wstring out;
    FILE* index;
    bool operator()(const std::wstring& name) const {
        const bool ok = painter.paint(std::filesystem::path(out) / name);
        logf("%s %s (%zu items)", narrow(name).c_str(), ok ? "written" : "FAILED", g_frame.size());
        pagecheck::run(painter, g_frame, name);
        g_shownNames.look(g_frame);
        if (index) {
            fputws(name.c_str(), index);
            for (auto& it : g_frame)
                if (it.kind == TEXT_) {
                    std::wstring t = it.str;
                    std::replace(t.begin(), t.end(), L'\t', L' ');
                    std::replace(t.begin(), t.end(), L'\n', L' ');
                    fputwc(L'\t', index);
                    fputws(t.c_str(), index);
                }
            fputwc(L'\n', index);
        }
        return ok;
    }
};

// VH_RENDER_LICENCE=refuse, accept or later: the start of a player who has not answered the licence yet, says yes or has said yes
// before (tests/licencestarttest.cpp). The menu key was pressed once already when this begins. In English. Accept: Num 6 is pressed before the
// answer and once after it; the test looks in the log for what it ran.
int licenceWalk(const Shots& shot) {
    wchar_t mode[16] = {};
    GetEnvironmentVariableW(L"VH_RENDER_LICENCE", mode, 16);
    int bad = 0;
    const auto want = [&](bool ok, const char* what) { logf("licence: %s: %s", what, ok ? "ok" : "NOT AS EXPECTED"), bad += !ok; };
    const auto tap = [](DWORD vk) { holdKey(vk, 8, [] {}), settle(4); };
    // The window has a thread of its own, which a busy machine may keep waiting: ten seconds at most, as a rule none.
    const auto until = [](const auto& there) { for (int i = 0; i < 600 && !there(); ++i) settle(1); };
    const auto ready = [] { return g_menuReady; };
    const auto window = [] { return frameHas(L"I have read and accept the licence"); };
    const auto menu = [] { return (frameHas(L"MINI BAR") || frameHas(L"Mini bar")) || frameHas(L"FULL SCREEN"); };
    if (!wcscmp(mode, L"later")) {
        until(ready), settle(40);
        if (!menu()) press(VK_F4), settle(40);  // the first press can come before the thread has read the yes, and is forgotten then
        want(menu() && !window(), "a yes of an earlier start: the menu key opens the menu");
        return bad ? 11 : 0;
    }
    want(g_frame.empty(), "no answer: nothing is drawn, no menu opens");
    tap(VK_NUMPAD6);
    tap(VK_F4);
    until(window), settle(60);  // the window takes no key in its first moment
    want(window() && !menu(), "the menu key shows the window");
    shot(L"licence_window.png");
    const bool yes = !wcscmp(mode, L"accept");
    tap(yes ? VK_RIGHT : VK_LEFT);
    tap(VK_RETURN);
    until([&] { return yes ? g_menuReady : !window(); }), settle(60);
    want(!window(), "answered: the window is gone");
    press(VK_F4);  // as the hook brings it to the menu's own key handler
    settle(40);
    if (yes) want(menu() && !window(), "accepted: the menu opens in this very start");
    else want(g_frame.empty() && !g_scriptEnded, "not accepted: nothing is drawn, the script waits on");
    shot(L"licence_after.png");
    if (yes) {
        press(VK_F4), settle(20);
        want(!menu(), "the menu is closed, and now Num 6 counts");
        tap(VK_NUMPAD6), settle(20);
    }
    return bad ? 11 : 0;
}

// The part that the environment asks for, or every page: for every group (Page Down) every page (Num 9) until a page repeats,
// as page_GG_PP.png (tools/render_gallery.py). The answer is the exit code.
int walk(const Shots& shot) {
    std::set<std::wstring> all;
    int written = 0;
    // VH_RENDER_SCRIPT=<file>: only the steps of that file (tests/pagerender_script.inc). Exit 10 when one could not be done.
    if (GetEnvironmentVariableW(L"VH_RENDER_SCRIPT", nullptr, 0)) return renderscript::run(shot) ? 10 : 0;
    if (GetEnvironmentVariableW(L"VH_RENDER_LICENCE", nullptr, 0)) return licenceWalk(shot);
    // VH_RENDER_STYLES=1: only the two designs, switched with the menu open (round 31): start on the mini bar, NUM * to
    // the full screen, the MINI BAR button back, FULL SCREEN on the bar to the full screen. Exit 5 when one did not show.
    // VH_RENDER_WIDGETS=1 with VINCO_STUDIO_START=status<layout><design> (2026-12-22): straight to the Arrange screen with
    // every widget, then with the panel of the one in the middle of VH_CLICK=<x>,<y> open. Exit 6: not reached.
    if (GetEnvironmentVariableW(L"VH_RENDER_WIDGETS", nullptr, 0)) {
        wchar_t st[16] = L"status00", at[32] = L"";
        GetEnvironmentVariableW(L"VINCO_STUDIO_START", st, 16);
        if (frameHas(L"FULL SCREEN") && !frameHas(L"MAIN NAVIGATION")) press(VK_MULTIPLY), settle(10);
        bool there = clickText(L"VEHICLE") && clickEither(L"WORKSHOP", L"Workshop") && clickText(L"Vehicle workshop");
        if (there) press(VK_NUMPAD5), settle(25), there = clickText(L"Open the workshop studio");
        if (there) press(VK_NUMPAD5), settle(30), there = frameHas(L"Arrange widgets");
        shot((std::wstring(L"widgets_") + st + L".png").c_str());
        if (there && GetEnvironmentVariableW(L"VH_CLICK", at, 32) && swscanf_s(at, L"%f,%f", &g_mouseX, &g_mouseY) == 2) {
            g_leftDown = true, settle(3), g_leftDown = false, settle(5);
            shot((std::wstring(L"widgets_") + st + L"_panel.png").c_str());
        }
        logf("widgets: arrange screen %d", there);
        return there ? 0 : 6;
    }
    if (GetEnvironmentVariableW(L"VH_RENDER_STYLES", nullptr, 0)) {
        auto isBar = [] { return frameHas(L"FULL SCREEN") && !frameHas(L"MAIN NAVIGATION"); };
        auto isFull = [] { return (frameHas(L"MINI BAR") || frameHas(L"Mini bar")) && !frameHas(L"FULL SCREEN"); };
        bool ok = isBar();
        logf("style test: bar at start %d", isBar());
        shot(L"style_1_bar.png");
        press(VK_MULTIPLY);
        settle(10);
        logf("style test: NUM * -> full %d", isFull());
        ok = ok && isFull();
        shot(L"style_2_full.png");
        ok = clickEither(L"MINI BAR", L"Mini bar") && isBar() && ok;
        logf("style test: MINI BAR -> bar %d", isBar());
        shot(L"style_3_bar.png");
        ok = clickText(L"FULL SCREEN") && isFull() && ok;
        logf("style test: FULL SCREEN -> full %d, mouse %d", isFull(), g_mouseMode);
        press(VK_F4);
        settle(10);
        logf("style test: F4 closes %d", !isFull() && !isBar());
        press(VK_F4);
        settle(10);
        logf("style test: F4 opens the last design %d", isFull());
        ok = ok && isFull();
        logf("style test: %s", ok ? "PASS" : "FAIL");
        return ok ? 0 : 5;
    }
    // VH_RENDER_RESTORE=1: the saved settings are put back 5 s after the player is there; the menu must live on. Exit 7 when it
    // does not (2026-12-21: a saved Lua mod switch rebuilt its page inside that loop).
    if (GetEnvironmentVariableW(L"VH_RENDER_RESTORE", nullptr, 0)) {
        for (int i = 0; i < 450 && !g_scriptEnded; ++i) settle(1);
        logf("restore test: %s", g_scriptEnded ? "FAIL - the menu's script ended" : "PASS");
        return g_scriptEnded ? 7 : 0;
    }
    // VH_RENDER_PANEL=<mod name>: only the panel of that Lua mod (it must be on; MODS > Built-in > OPEN) and its guide card, both
    // drawn by the real menu. Exit 6 when one did not show.
    if (GetEnvironmentVariableW(L"VH_RENDER_PANEL", nullptr, 0)) {
        const bool built = clickText(L"MODS") && (clickText(L"Built-in") || clickText(L"BUILT-IN"));
        if (built) settle(20), shot(L"mods.png");
        wchar_t mod[80] = {};
        GetEnvironmentVariableW(L"VH_RENDER_PANEL", mod, 80);
        float line = -1.f;
        for (int down = 0; down < 60 && line < 0; ++down) {  // the list may be longer than the screen
            for (auto& it : g_frame) if (it.kind == TEXT_ && it.str.rfind(std::wstring(mod) + L" ", 0) == 0 && line < 0) line = it.y;
            if (line < 0) press(VK_NUMPAD2), settle(3);
        }
        float bx = -1.f, by = 0.f;
        for (auto& it : g_frame) if (it.kind == TEXT_ && it.str == L"OPEN" && std::fabs(it.y - line) < 0.012f && (bx < 0 || it.x < bx)) bx = it.x, by = it.y;
        // two columns: the button right of the name
        for (auto& it : g_frame) if (it.kind == TEXT_ && it.str.rfind(std::wstring(mod) + L" ", 0) == 0 && it.y == line)
            for (auto& o : g_frame) if (o.kind == TEXT_ && o.str == L"OPEN" && std::fabs(o.y - line) < 0.012f && o.x > it.x && bx < it.x) bx = o.x, by = o.y;
        if (bx > 0) {
            g_mouseX = bx, g_mouseY = by + 0.004f;
            g_leftDown = true;
            runFrame();
            g_leftDown = false;
        }
        settle(40);
        const bool panel = built && bx > 0 && (frameHas(L"THIS MOD") || frameHas(L"This mod") || frameHas(L"MOVE AND SIZE THE WIDGETS") || !frameHas(L"OPEN"));
        if (panel) shot(L"panel.png");
        const bool start = panel && clickText(L"START");
        if (panel) {
            for (int i = 0; i < 14; ++i) press(VK_NUMPAD2);
            settle(20);
            shot(L"panel_2.png");
        }
        press(VK_F4);
        settle(30);
        const bool card = start && !g_frame.empty();
        shot(L"card.png");
        logf("panel test: built-in %d, panel %d, start %d, card %d", built, panel, start, card);
        return card ? 0 : 6;
    }
    // VH_RENDER_LIBRARY=1: MODS > Library as the real menu draws it (2026-12-22): the list, a mod's details, the mod
    // switched on and opened, one of its pages, a bundle with its parts and a part's settings, every part by itself, the
    // profiles and the check. Exit 8 when the library, a mod's view or the bundle's parts did not show.
    if (GetEnvironmentVariableW(L"VH_RENDER_LIBRARY", nullptr, 0)) {
        clickText(L"MODS");
        settle(30);
        const bool list = frameHas(L"All mods") && frameHas(L"Categories");
        shot(L"lib_01_list.png");
        press(VK_DIVIDE);  // the library's own search field
        for (wchar_t c : std::wstring(L"TAXI")) press(c);
        settle(10);
        shot(L"lib_02_search.png");
        press(VK_RETURN);
        const bool row = frameHas(L"Taxi fares") && frameHas(L"1 mod");
        press(VK_NUMPAD6);  // switched on
        settle(40);
        shot(L"lib_03_details_on.png");
        press(VK_NUMPAD5);  // open the mod
        settle(20);
        const bool mod = frameHas(L"Overview") && frameHas(L"HOW IT WORKS");
        const bool on = !frameHas(L"It is switched off");
        shot(L"lib_04_mod.png");
        for (int i = 0; i < 3; ++i) press(VK_NUMPAD9);  // its third section: the settings
        settle(20);
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD2);
        press(VK_NUMPAD6);  // one step up
        settle(10);
        shot(L"lib_05_mod_page.png");
        press(VK_NUMPAD9);  // the keys
        settle(10);
        shot(L"lib_05b_keys.png");
        press(VK_NUMPAD0);  // back to the list
        press(VK_NUMPAD0);  // and the search cleared
        settle(10);
        for (int i = 0; i < 30; ++i) press(VK_NUMPAD8);  // the first row: the bundle
        press(VK_NUMPAD6);  // switched on
        settle(60);
        shot(L"lib_06_bundle_details.png");
        press(VK_NUMPAD5);
        settle(20);
        shot(L"lib_07_bundle.png");
        press(VK_NUMPAD9);  // all parts
        settle(20);
        const bool parts = frameHas(L"All parts") && frameHas(L"Needs");
        shot(L"lib_08_parts.png");
        press(VK_NUMPAD9);  // the first area
        settle(10);
        press(VK_NUMPAD6);  // its first part on
        settle(40);
        shot(L"lib_09_part.png");
        press(VK_DECIMAL);  // into the part's settings
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD2);
        settle(10);
        shot(L"lib_10_part_settings.png");
        press(VK_NUMPAD0);
        press(VK_NUMPAD0);
        settle(10);
        clickText(L"Every part");
        settle(20);
        shot(L"lib_11_single.png");
        clickText(L"As one mod");
        clickText(L"Profiles");
        settle(10);
        shot(L"lib_12_sets.png");
        clickText(L"Check mods");
        settle(10);
        shot(L"lib_13_check.png");
        clickText(L"Built-in mods, the page so far");  // the older page is still there, as a sub-page
        settle(20);
        const bool classic = frameHas(L"Built-in");
        shot(L"lib_14_builtin_page.png");
        logf("library test: the older page opens %d", classic);
        const bool ok = list && row && on && mod && parts && classic;
        logf("library test: list %d, row %d, switched on %d, mod view %d, parts %d: %s", list, row, on, mod, parts, ok ? "PASS" : "FAIL");
        return ok ? 0 : 8;
    }
    // VH_RENDER_VEHICLE=foot or <model key>: only the vehicle workshop studio, on foot or in the stand-in vehicle: every
    // group, a fit, a part with several versions, before and after, the search, undo. In English the texts and the
    // stand-in's slots are checked too. Exit 9 when something is not as it should be.
    const bool rehearses = GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0) != 0;
    if (wchar_t mode[32] = {}; !rehearses && GetEnvironmentVariableW(L"VH_RENDER_VEHICLE", mode, 32)) {
        const bool car = g_car.on;
        clickAt(1212, 38);  // STUDIO in the header
        settle(70);
        for (int i = 0; i < 300 && !frameHas(L"list 1 of 2"); ++i) settle(1);  // the lists of this car
        int bad = 0;
        const bool english = frameHas(L"ESC closes");
        const auto want = [&](bool ok, const char* what, bool always = false) {  // always: with every list of parts
            const bool counts = english && (always || !ownLists());
            logf("vehicle studio: %s: %s", what, ok ? "ok" : counts ? "NOT AS EXPECTED" : english ? "other lists, not checked" : "not checked in this language");
            if (!ok && counts) ++bad;
        };
        const auto before = g_car.slots;
        const bool live = frameHas(L"LIVE  \x00B7  GAME CAMERA");
        want(frameHas(L"NUM 4/6 moves along the shelf"), "open", true);
        shot(L"vehicle_01_open.png");
        for (int g = 2; g <= 7; ++g) {
            press(VK_NUMPAD9);
            settle(12);
            wchar_t name[48];
            swprintf(name, 48, L"vehicle_02_group%d.png", g);
            shot(name);
        }
        press(VK_NUMPAD9);  // round to the first
        settle(5);
        for (int i = 0; i < 4; ++i) press(VK_NUMPAD6);  // the last paint
        settle(10);
        shot(L"vehicle_03_list.png");
        if (car) {
            // What is on the car: the words of the part in a place, "" when it is empty.
            const auto on = [](int place) {
                const auto it = g_car.slots.find(place);
                if (it != g_car.slots.end())
                    for (const auto& p : g_game->lists.carParts) if (p.id == it->second) return p.name;
                return std::string();
            };
            const auto done = [] {  // a fit can take several versions, one after the other: it is over when nobody has touched the car for two seconds
                for (int calls = -1, i = 0; calls != g_car.calls && i < 10; ++i) calls = g_car.calls, settle(130);
            };
            const auto fit = [&] { press(VK_NUMPAD5), done(); };
            const auto place = [](const char* word) { return static_cast<int>(vinco::goods::joaat(word)); };
            fit();
            want(frameHas(L"1 FITTED") && on(g_car.paint) == "Mint", "one part fitted");
            shot(L"vehicle_04_fitted.png");
            press(VK_NUMPAD9);  // wheels: a rim that throws all four wheels off is put back at once and never counts as fitted
            const auto wore = g_car.slots;
            g_car.throws = place("wheels");
            press(VK_NUMPAD6), press(VK_NUMPAD5);
            const auto told = [](const wchar_t* words) { return std::any_of(g_frame.begin(), g_frame.end(), [&](const auto& it) { return it.kind == TEXT_ && it.str.find(words) != std::wstring::npos; }); };
            for (int i = 0; i < 400 && !told(L"does not fit this car. It is as it was."); ++i) settle(2);  // first a note, then the studio itself
            shot(L"vehicle_04_does_not_fit.png");
            want(told(L"Dish: does not fit this car. It is as it was."), "a part that throws the wheels off: does not fit");
            want(g_car.wheels.size() == 4 && g_car.slots == wore, "its wheels and every slot are back");
            want(frameHas(L"1 FITTED"), "it does not count as fitted");
            g_car.throws = 0;
            done();
            press(VK_NUMPAD6), fit();
            want(on(place("wheels")) == "Mesh", "two versions of one name: the car takes the second");
            press(VK_NUMPAD2), fit();
            want(on(0x69916BD7) == "Polished", "a part in a place that was empty");
            for (int i = 0; i < 3; ++i) press(VK_NUMPAD9);  // interior: three versions, the last one goes on
            press(VK_NUMPAD6), press(VK_NUMPAD5), settle(12);
            shot(L"vehicle_05_trying.png");
            done();
            want(on(place("seats")) == "Bucket seats", "three versions of one name: the car takes the last");
            press(VK_NUMPAD9);  // performance: a build changes other slots too
            press(VK_NUMPAD2), press(VK_NUMPAD2), fit();
            want(on(g_car.build) == "Street build" && on(g_car.takesOff).empty() && on(g_car.putsOn) == "Open filter", "a performance build fitted, with what it brings and takes");
            for (int i = 0; i < 3; ++i) press(VK_NUMPAD7);  // body
            press(VK_NUMPAD6), fit();
            press(VK_NUMPAD2), press(VK_NUMPAD6), fit();
            press(VK_NUMPAD2), fit();
            want(on(place("bumper_f")) == "Sport bumper" && on(place("bonnet")) == "Vented hood" && on(place("skirts")) == "Low skirts", "bumper, hood and skirts");
            press(VK_NUMPAD2), press(VK_NUMPAD6), press(VK_NUMPAD6), fit();
            want(told(L"Race wing: the game did not put it on this car") && on(place("spoiler")).empty(), "a part the car does not take is told");
            want(frameHas(L"8 FITTED"), "eight parts count as fitted");
            settle(20);
            shot(L"vehicle_06_visit.png");
            const auto fitted = g_car.slots;
            want(fitted != before, "the vehicle carries new parts");
            clickText(L"AS BEFORE");
            settle(60);
            want(g_car.slots == before, "as before: every slot as it was");
            shot(L"vehicle_07_before.png");
            clickText(L"WITH PREVIEW");
            settle(80);
            want(g_car.slots == fitted, "with preview: every part back");
            holdKey(VK_NUMPAD0, 60, [&] { want(g_car.slots == before && frameHas(L"NUM 4/6 moves along the shelf"), "NUM 0 held: the car as it was"); });
            settle(60);
            want(g_car.slots == fitted && frameHas(L"NUM 4/6 moves along the shelf"), "NUM 0 let go: the parts back, the studio open");
            holdKey(VK_NUMPAD0, 4, [] {});
            settle(10);
            want(g_car.slots == fitted && !frameHas(L"NUM 4/6 moves along the shelf"), "NUM 0 tapped: back");
            clickAt(1212, 38);
            settle(60);
            clickText(L"AS BEFORE");
            settle(60);
            press(VK_F4);  // the menu closed while it shows the car as before
            settle(80);
            want(g_car.slots == fitted, "menu closed: every part back");
            press(VK_F4);
            settle(20);
            clickAt(1212, 38);
            settle(70);
            shot(L"vehicle_08_again.png");
        }
        press(VK_DIVIDE);
        for (wchar_t c : std::wstring(L"CARBON HOOD")) press(c);
        settle(10);
        want((frameHas(L"carbon hood") || frameHas(L"carbon hood|")) && frameHas(L"Carbon hood") && !frameHas(L"Standard hood"), "search typed, its part found");
        shot(L"vehicle_09_find.png");
        for (wchar_t c : std::wstring(L"XQ")) press(c);
        settle(10);
        want(frameHas(L"No part of that name in any list."), "search without a hit", true);
        shot(L"vehicle_10_find_none.png");
        press(VK_ESCAPE);
        settle(10);
        want(frameHas(L"Find a part"), "search cleared", true);
        if (car) {
            press(VK_DIVIDE);
            for (wchar_t c : std::wstring(L"RACE WING")) press(c);
            settle(10);
            want(frameHas(L"No part of that name in any list."), "a part it refused is not offered any more once the menu was closed");
            press(VK_ESCAPE);
            settle(10);
            clickText(L"UNDO ALL");
            settle(60);
            want(g_car.slots == before, "undo all: every slot as it was", true);
            shot(L"vehicle_11_undone.png");
        }
        if (live)
            for (const wchar_t* v : {L"Front", L"Wheel", L"Interior", L"Free turn"}) {
                clickText(v);
                settle(40);
                shot((std::wstring(L"vehicle_12_") + v + L".png").c_str());
            }
        press(VK_ESCAPE);
        settle(10);
        want(!frameHas(L"NUM 4/6 moves along the shelf"), "ESC closes the studio", true);
        logf("vehicle studio test: %s (%d calls to the stand-in's parts)", bad ? "FAIL" : "PASS", g_car.calls);
        return bad ? 9 : 0;
    }
    // VH_RENDER_WARDROBE=1: only the wardrobe studio (menu/wardrobe_studio.inc, 2026-12-22), driven with its keys: as it
    // opens, a search, another place, a try-on, NUM 0 held. VINCO_WARDROBE_DEMO chooses the state. Exit 9 when a
    // step did not do what it should.
    if (GetEnvironmentVariableW(L"VH_RENDER_WARDROBE", nullptr, 0)) {
        auto has = [](const wchar_t* part) {
            for (auto& it : g_frame) if (it.kind == TEXT_ && it.str.find(part) != std::wstring::npos) return true;
            return false;
        };
        const bool embed = GetEnvironmentVariableW(L"VINCO_WARDROBE_EMBED", nullptr, 0) != 0;
        // With VINCO_STUDIO_START=wardrobe the screen of its own (kept for tests), with VINCO_WARDROBE_EMBED=1 the way players
        // take: the character editor, first tab.
        bool ok = clickEither(L"STUDIO  \x203A", L"Studio");
        if (embed) {
            settle(10);
            ok = ok && (clickText(L"CHARACTER") || clickText(L"CHARAKTER") || clickText(L"FIGUR") || clickText(L"PERSONAJE"));
            settle(10);
            ok = ok && (clickText(L"Wardrobe") || clickText(L"Garderobe") || clickText(L"Armario"));
        }
        logf("wardrobe test: open %d", ok);
        settle(ownLists() ? 500 : 80);  // more than a second: what is worn is read once; the real list of the game takes longer
        shot(L"wardrobe_1.png");
        press(VK_NUMPAD6);
        press(VK_NUMPAD6);
        press(VK_NUMPAD6);
        settle(5);
        bool step = has(L"4 of ") || has(L"4 von ") || has(L"4 de ");
        logf("wardrobe test: the fourth piece %d", step);
        ok = ok && step;
        shot(L"wardrobe_2_colours.png");
        press(VK_SUBTRACT);  // the next colour of that piece
        settle(5);
        press(VK_DIVIDE);  // the search field, typed on the keyboard
        for (wchar_t c : std::wstring(L"BLACK")) press(c);
        settle(5);
        step = has(L"black");
        logf("wardrobe test: search typed %d", step);
        ok = ok && step;
        shot(L"wardrobe_3_search.png");
        press(VK_ESCAPE);  // clears the field and stays in the studio
        settle(5);
        step = !has(L"black") && !has(L"MAIN NAVIGATION");
        logf("wardrobe test: Esc clears the search only %d", step);
        ok = ok && step;
        press(VK_NEXT);  // Page Down: the next place (Jacket), then Legs
        press(VK_NEXT);
        settle(5);
        shot(L"wardrobe_4_legs.png");
        press(VK_NEXT);
        press(VK_NEXT);  // Accessories: many lists
        settle(5);
        shot(L"wardrobe_5_accessories.png");
        // What the body of the made-up game wears, each time after what the menu said it did.
        using Worn = vinco::sample::People::Worn;
        const auto wears = [] {
            std::set<uint32_t> goods;
            for (const Worn& w : g_game ? g_game->people.you : std::vector<Worn>()) goods.insert(w.goods);
            return goods;
        };
        const auto check = [&](bool yes, const char* what, bool always = false) { logf("wardrobe test: %s %d", what, yes), ok = ok && (yes || (!always && (!g_game || ownLists()))); };  // always: with every list
        const auto own = wears();
        press(VK_NUMPAD5);
        settle(60);
        const auto tried = wears();
        check(tried != own && tried.size() == own.size(), "a piece tried on in the place of another");
        shot(L"wardrobe_6_try.png");
        press(VK_NUMPAD5);
        settle(60);
        check(wears() != tried, "taken off again");
        press(VK_NUMPAD5);
        settle(60);
        check(wears() == tried, "and on");
        if (embed) {
            const bool undo = clickText(L"\x21B6   BACK TO OWN LOOK") || clickText(L"\x21B6   ZUR\x00DC" L"CK ZUM EIGENEN LOOK") || clickText(L"\x21B6   VOLVER A MI ASPECTO");
            check(undo, "the button for the own look", true);
            settle(90);
            check(undo && wears() == own, "undone: your own clothes", true);
            shot(L"wardrobe_7_own.png");
        }
        if (!embed) {
            press(VK_ADD);  // LIVE: the next view
            press(VK_ADD);
            g_heldVk = VK_NUMPAD0;
            for (auto h : g_keyHandlers) h(VK_NUMPAD0, 1, 0, FALSE, FALSE, FALSE, FALSE);
            settle(8);
            shot(L"wardrobe_7_hold.png");
            settle(40);  // longer than 0.7 s
            shot(L"wardrobe_8_own.png");
            g_heldVk = 0;
            for (auto h : g_keyHandlers) h(VK_NUMPAD0, 1, 0, FALSE, FALSE, TRUE, TRUE);
            settle(5);
            step = !has(L"MAIN NAVIGATION") && frameHas(L"F4");
            logf("wardrobe test: NUM 0 held stays in the studio %d", step);
            ok = ok && step;
        }
        press(VK_ESCAPE);
        settle(10);
        step = !has(L"NUM 4/6/8/2");
        logf("wardrobe test: Esc leaves %d", step);
        ok = ok && step;
        logf("wardrobe test: %s", ok ? "PASS" : "FAIL");
        return ok ? 0 : 9;
    }
    // VH_RENDER_INSPECT=1: the model inspector as the real menu draws it (2026-12-22): the wall of every kind, the three
    // tile sizes, the search, the filters, the list view and LIVE (which shows only with VINCO_Unlock.ini in the run
    // folder; the renderer has no game, so its middle stays empty). Driven by keys, so it runs in every language.
    // Exit 9 when the inspector, a wall page or the list did not show.
    if (GetEnvironmentVariableW(L"VH_RENDER_INSPECT", nullptr, 0)) {
        auto rest = [] { settle(20); Sleep(300); settle(20); };  // the wall asks for pictures once a page has rested
        auto times = [](int n, DWORD key) { for (int i = 0; i < n; ++i) press(key); };
        clickEither(L"STUDIO  \x203A", L"Studio");
        settle(20);
        clickText(L"INSPECT") || clickText(L"ANSEHEN") || clickText(L"INSPECCIONAR");
        rest();
        const bool open = frameHas(L"NUM 7/9") && frameHas(L"NUM 4/6/8/2");
        const std::wstring people = signature(g_frame);
        times(2, VK_NUMPAD6), times(1, VK_NUMPAD2);
        rest();
        shot(L"inspect_01_people.png");
        press(VK_DECIMAL);  // no name only
        rest();
        shot(L"inspect_02_no_name.png");
        press(VK_DECIMAL);
        press(VK_NUMPAD9);  // animals, large tiles
        rest();
        clickText(L"L");
        times(1, VK_NUMPAD6);
        rest();
        shot(L"inspect_03_animals_large.png");
        clickText(L"M");
        press(VK_NUMPAD9);  // props
        times(1, VK_NUMPAD2), times(2, VK_NUMPAD6);
        rest();
        const bool turned = signature(g_frame) != people;
        shot(L"inspect_04_props.png");
        times(38, VK_ADD);  // the last ones with a picture and the first without
        rest();
        shot(L"inspect_05_props_signs.png");
        clickText(L"S");
        rest();
        shot(L"inspect_06_props_small.png");
        clickText(L"M");
        press(VK_DIVIDE);
        for (wchar_t c : std::wstring(L"BENCH")) press(c);
        rest();
        shot(L"inspect_07_search.png");
        press(VK_RETURN);
        press(VK_NUMPAD0);  // the search is cleared first
        settle(10);
        press(VK_NUMPAD9);  // vehicles
        times(2, VK_NUMPAD2), times(1, VK_NUMPAD6);
        rest();
        shot(L"inspect_08_vehicles.png");
        press(VK_NUMPAD9);  // weapons
        times(1, VK_NUMPAD6);
        rest();
        shot(L"inspect_09_weapons.png");
        press(VK_MULTIPLY);  // the list
        times(6, VK_NUMPAD2);
        rest();
        shot(L"inspect_10_list_weapons.png");
        press(VK_NUMPAD9);  // round to people
        times(20, VK_NUMPAD2);
        rest();
        const bool list = frameHas(L"NUM 8/2");
        shot(L"inspect_11_list_people.png");
        clickText(L"LIVE");
        rest();
        shot(L"inspect_12_live.png");
        if (!frameHas(L"NUM 8/2")) press(VK_NUMPAD0);  // out of LIVE, back to the list; without Labs it never went there, and the key would leave the inspector
        press(VK_MULTIPLY);
        settle(10);
        clickText(L"Seen today") || clickText(L"Heute gesehen") || clickText(L"Vistos hoy");
        rest();
        shot(L"inspect_13_seen_today.png");
        const bool still = frameHas(L"NUM 4/6/8/2");
        press(VK_ESCAPE);
        settle(20);
        const bool left = !frameHas(L"NUM 4/6/8/2");
        logf("inspector test: open %d, kinds %d, list %d, back to the wall %d, closes %d", open, turned, list, still, left);
        return open && turned && list && still && left ? 0 : 9;
    }
    // VH_RENDER_CHARACTER=1: the character editor (menu/character_studio.inc, 2026-12-22) as the real menu draws it: its row
    // in ME > Look, sliders set by keys, a look saved with a name, everything back to own, the look put on again, the other
    // tabs, then Body and Someone else with Labs on. Texts to click are given in English and German. VINCO_STUDIO_SAMPLE=1
    // shows sample readings, marked SAMPLE. Exit 9 when one of the steps did not show.
    if (GetEnvironmentVariableW(L"VH_RENDER_CHARACTER", nullptr, 0)) {
        auto either = [&](const wchar_t* en, const wchar_t* de) { return clickText(en) || clickText(de); };
        auto has = [&](const wchar_t* en, const wchar_t* de) { return frameHas(en) || frameHas(de); };
        const bool look = either(L"ME", L"ICH") && (either(L"Look", L"Aussehen") || either(L"LOOK", L"AUSSEHEN"));
        settle(20);
        bool row = either(L"Character editor", L"Figuren-Editor");
        shot(L"char_00_row.png");
        press(VK_NUMPAD5);
        settle(20);
        const bool open = has(L"SAVED LOOKS  (KEYS 1-6)", L"GESPEICHERTE LOOKS  (TASTEN 1-6)");
        shot(L"char_01_body_live.png");
        either(L"DRAWING", L"ZEICHNUNG");
        press(VK_NUMPAD6);  // fat one step up
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD2);
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD6);  // chest two steps up
        for (int i = 0; i < 4; ++i) press(VK_NUMPAD2);
        press(VK_NUMPAD4);  // arms one step down
        settle(20);
        const bool slid = has(L"+50%", L"+50 %") && has(L"-25%", L"-25 %");
        shot(L"char_02_body_drawing.png");
        const bool ask = either(L"SAVE AS A LOOK", L"ALS LOOK SPEICHERN");
        for (wchar_t c : std::wstring(L"BEACH")) press(c);
        settle(5);
        shot(L"char_03_name.png");
        press(VK_RETURN);
        settle(20);
        const bool kept = has(L"PUT ON", L"ANLEGEN");
        const bool back = either(L"\x21B6  EVERYTHING BACK TO OWN", L"\x21B6  ALLES ZUR\x00DC" L"CK AUF EIGEN");
        settle(20);
        const bool own = !has(L"+50%", L"+50 %");
        shot(L"char_04_all_back.png");
        const bool put = either(L"PUT ON", L"ANLEGEN") && has(L"+50%", L"+50 %");
        press(VK_NUMPAD9);
        settle(10);
        shot(L"char_05_measurements.png");
        press(VK_NUMPAD9);
        settle(10);
        shot(L"char_06_looks.png");
        press(VK_NUMPAD9);
        settle(10);
        shot(L"char_07_other.png");
        press(VK_NUMPAD9);
        settle(20);
        shot(L"char_08_wardrobe.png");
        press(VK_ESCAPE);
        settle(10);
        const bool closed = !has(L"SAVED LOOKS  (KEYS 1-6)", L"GESPEICHERTE LOOKS  (TASTEN 1-6)");
        // Labs on, then the parts that need it.
        clickText(L"Labs") || clickText(L"LABS") || (either(L"SETTINGS", L"OPTIONEN") && (clickText(L"Labs") || clickText(L"LABS")));
        settle(10);
        const bool labs = either(L"Experimental features", L"Experimentelle Funktionen");
        press(VK_NUMPAD5);
        settle(10);
        shot(L"char_09_labs.png");
        either(L"ME", L"ICH");
        either(L"Look", L"Aussehen") || either(L"LOOK", L"AUSSEHEN");
        either(L"Character editor", L"Figuren-Editor");
        press(VK_NUMPAD5);
        settle(30);
        either(L"LIVE", L"LIVE");
        shot(L"char_10_body_labs.png");
        press(VK_NUMPAD7);  // the wardrobe with the camera behind its open middle
        settle(20);
        shot(L"char_10b_wardrobe_live.png");
        press(VK_NUMPAD9);
        settle(10);
        press(VK_NUMPAD9);  // Measurements: the height up, the second body part, its first two controls
        for (int i = 0; i < 5; ++i) press(VK_NUMPAD6);
        press(VK_NUMPAD2), press(VK_NUMPAD6), press(VK_NUMPAD2);
        for (int i = 0; i < 6; ++i) press(VK_NUMPAD6);
        press(VK_NUMPAD2);
        for (int i = 0; i < 3; ++i) press(VK_NUMPAD4);
        settle(10);
        shot(L"char_10c_measure_labs.png");
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD9);
        for (int i = 0; i < 4; ++i) press(VK_NUMPAD2);
        press(VK_NUMPAD6);  // Jason plays as ...
        settle(10);
        shot(L"char_11_other_labs.png");
        press(VK_NUMPAD5);  // SET: its question
        settle(10);
        shot(L"char_12_question.png");
        const bool ok = row && open && slid && kept && own && put && closed;
        logf("character test: look %d, row %d, open %d, slider %d, name %d, kept %d, back %d, own %d, put on %d, closed %d, labs %d: %s", look, row, open,
             slid, ask, kept, back, own, put, closed, labs, ok ? "PASS" : "FAIL");
        return ok ? 0 : 9;
    }
    // VH_RENDER_WEAPON: only the weapon workshop (menu/weapon_studio.inc). Exit 9 when a step did not do what it should.
    if (wchar_t hand[16] = {}; !rehearses && GetEnvironmentVariableW(L"VH_RENDER_WEAPON", hand, 16)) {
        namespace rig = weaponrig;
        const uint32_t gun = static_cast<uint32_t>(wcstoul(hand, nullptr, 16));
        const bool labs = GetEnvironmentVariableW(L"VH_RENDER_LABS", nullptr, 0) != 0;
        auto has = [](const wchar_t* part) {
            for (auto& it : g_frame) if (it.kind == TEXT_ && it.str.find(part) != std::wstring::npos) return true;
            return false;
        };
        auto click = [&](const wchar_t* text) { const bool ok = clickText(text); logf("weapon: click %s: %s", narrow(text).c_str(), ok ? "yes" : "NO"); return ok; };
        bool ok = true;
        auto expect = [&](bool yes, const char* what, bool always = false) {  // always: with every weapon
            const bool counts = always || !ownLists();
            ok = ok && (yes || !counts);
            logf("weapon: %s: %s", what, yes ? "PASS" : counts ? "FAIL" : "another weapon, not checked");
        };
        rig::build(0);
        const bool german = GetEnvironmentVariableW(L"VH_RENDER_GERMAN", nullptr, 0) != 0;
        // INVENTORY > Workshop: the row, then the studio. In German the tabs have other names: straight there by position.
        click(german ? L"INVENTAR" : L"INVENTORY"), settle(15);
        click(german ? L"WERKSTATT" : L"WORKSHOP"), settle(20);
        shot(L"weapon_00_row.png");
        click(german ? L"\u00D6FFNEN" : L"OPEN"), settle(20);
        expect(has(german ? L"Keine Waffe" : L"No weapon in your hands"), "empty hands", true);
        shot(L"weapon_01_empty.png");
        rig::build(gun);
        settle(70);
        shot(L"weapon_02_live.png");
        if (german) {
            press(VK_NUMPAD6), press(VK_NUMPAD5), settle(10);
            shot(L"weapon_03_ask.png");
            press(VK_NUMPAD5), settle(80);
            press(VK_NUMPAD9), press(VK_NUMPAD6), press(VK_NUMPAD5), settle(80);
            shot(L"weapon_04_fitted.png");
            for (int i = 0; i < 6; ++i) press(VK_NUMPAD9);
            settle(5), shot(L"weapon_05_tab.png");
            return ok ? 0 : 9;
        }
        expect(!has(L"No weapon in your hands") && has(L"GAME'S WAY"), "the weapon is followed", true);
        press(VK_NUMPAD6), press(VK_NUMPAD6), settle(3);
        press(VK_NUMPAD5), settle(10);
        expect(has(L"Parts change the gun in your save"), "the question before the first part");
        shot(L"weapon_03_ask.png");
        press(VK_NUMPAD5), settle(80);
        expect(has(L"1 CHANGED"), "one part fitted");
        shot(L"weapon_04_fitted.png");
        click(L"SAVE THIS");
        settle(5);
        for (int i = 0; i < 2; ++i) press(VK_NUMPAD9);  // two tabs on, the second part there
        press(VK_NUMPAD6), press(VK_NUMPAD6), press(VK_NUMPAD5), settle(80);
        press(VK_NUMPAD9), press(VK_NUMPAD6), press(VK_NUMPAD5), settle(80);
        expect(has(L"3 CHANGED"), "three parts fitted");
        shot(L"weapon_05_three.png");
        rig::g_down.insert(VK_NUMPAD0);
        press(VK_NUMPAD0), settle(25);
        expect(has(L"This is what was fitted before."), "NUM 0 held");
        shot(L"weapon_06_as_before.png");
        rig::g_down.clear();
        settle(5);
        expect(has(L"SAVED BUILDS"), "NUM 0 let go after a hold stays in the studio");
        for (int i = 0; i < 20 && !click(L"Finish"); ++i) press(VK_NUMPAD9);
        settle(5);
        press(VK_NUMPAD2), press(VK_NUMPAD2), press(VK_NEXT), press(VK_NEXT), settle(5);
        shot(L"weapon_07_finish.png");
        click(L"FIT"), settle(60);  // a build's FIT comes first in the frame: the saved one goes on again
        settle(120);
        shot(L"weapon_08_build.png");
        press(VK_PRIOR), press(VK_PRIOR), press(VK_PRIOR), press(VK_NUMPAD6), press(VK_NUMPAD5), settle(80);
        expect(has(L"2 CHANGED"), "another part of the open slot");
        rig::g_down.insert('1');
        settle(3);
        rig::g_down.clear();
        settle(120);
        expect(has(L"1 CHANGED"), "key 1 puts the saved build on");
        click(L"UNDO ALL"), settle(200);
        expect(!has(L" CHANGED"), "everything undone", true);
        shot(L"weapon_09_undone.png");
        press(VK_SUBTRACT), settle(80);
        expect(has(L"1 CHANGED"), "a part taken off");
        click(L"UNDO ALL"), settle(80);
        expect(!has(L" CHANGED"), "and on again");
        rig::g_refuse = true;
        press(VK_NUMPAD7), press(VK_NUMPAD6), press(VK_NUMPAD5), settle(130);
        shot(L"weapon_10_refused.png");
        rig::g_refuse = false;
        click(L"PICTURES"), settle(20);
        shot(L"weapon_11_pictures.png");
        click(L"3D"), settle(20);
        shot(L"weapon_12_3d.png");
        click(L"LIVE"), settle(5);
        if (labs) {
            press(VK_DECIMAL), settle(10);
            shot(L"weapon_13_camera.png");
            press(VK_MULTIPLY), settle(10);
            shot(L"weapon_14_any.png");
            press(VK_NUMPAD8), settle(10);
            shot(L"weapon_15_any_all.png");
        }
        if (!labs) {  // weapons without slots, a blade, a gun the inventory does not have
            rig::build(0x8D6185FCu), settle(70);
            shot(L"weapon_16_blade.png");
            click(L"PICTURES"), settle(5);
            shot(L"weapon_16_blade_picture.png");
            click(L"LIVE"), settle(5);
            rig::build(0x12345678u), settle(70);
            shot(L"weapon_17_no_slots.png");
            rig::build(0), rig::g_hand = gun, settle(70);  // in the hands, but not among your things
            expect(has(L"this weapon is not in your inventory"), "a gun that cannot be read says why");
            press(VK_NUMPAD6), press(VK_NUMPAD5), settle(20);
            shot(L"weapon_18_not_read.png");
        }
        press(VK_ESCAPE), settle(5);
        expect(!has(L"SAVED BUILDS"), "ESC leaves the studio", true);
        return ok ? 0 : 9;
    }
    // VH_RENDER_RELEASETEST=1 with VINCO_RT_SPEED=10 and Labs on: the temporary tab, then its whole run without a game
    // (menu/release_test.inc): every step begins and ends, and the menu is as before afterwards. With VH_RENDER_WEAPON the gun is in your
    // hands, with VH_RENDER_VEHICLE you sit in that vehicle once it runs: then game-lists.tsv of the run has them as well.
    if (rehearses) {
        const auto open = [&] { clickText(L"SETTINGS") || clickText(L"OPTIONEN"), settle(25); return clickEither(L"RELEASE TEST", L"Release test") || clickEither(L"RELEASE-TEST", L"Release-Test"); };
        const auto banner = [&] { return signature(g_frame).find(L"RELEASE TEST  ") != std::wstring::npos; };
        for (int i = 0; g_testByItself && i < 6000 && !banner() && !g_testOver; ++i) settle(1);  // after an abort it begins later
        const bool tab = g_testByItself || open();
        if (!g_testByItself) {
            settle(25);
            shot(L"release_1_tab.png");
            press(VK_NUMPAD5), settle(20);
        }
        shot(L"release_2_running.png");
        const bool ran = banner() || g_testOver;
        g_car.on = ran && g_car.key;  // it starts on foot only
        int frames = 0;
        for (; ran && frames < 60000 && !g_testOver; ++frames) settle(1);  // the cab, the voices and the map run here as well since 2026-12-22
        settle(60);
        const bool ended = g_testOver && !banner();
        press(VK_F4), settle(20);
        open(), settle(25);
        shot(L"release_3_results.png");
        logf("release test: tab %d, ran %d, ended %d after %d frames", tab, ran, ended, frames);
        return tab && ran && ended ? 0 : 9;
    }
    for (int group = 0; group < 14; ++group) {
        std::set<std::wstring> inGroup;
        for (int page = 0; page < 24; ++page) {  // MODS has eleven since 2026-12-25; a page seen before ends it
            const std::wstring sig = signature(g_frame);
            if (inGroup.count(sig)) break;
            if (group > 0 && page == 0 && all.count(sig)) {  // Page Down came round to a group already rendered
                group = 99;
                break;
            }
            inGroup.insert(sig);
            all.insert(sig);
            wchar_t name[64];
            swprintf(name, 64, L"page_%02d_%02d.png", group + 1, page + 1);
            if (shot(name)) ++written;
            // A workspace page (libraries, workshops) shows a launcher card: open it (Num 5), render the workspace
            // as well, then go back (Num 0).
            if (sig.find(L"OPEN WORKSPACE") != std::wstring::npos) {
                press(VK_NUMPAD5);
                settle(40);
                swprintf(name, 64, L"page_%02d_%02d_ws.png", group + 1, page + 1);
                if (shot(name)) ++written;
                press(VK_NUMPAD0);
                settle(25);
            }
            press(VK_NUMPAD9);
            settle(25);
        }
        if (group >= 99) break;
        press(VK_NEXT);
        settle(25);
    }
    // STUDIO in the header, then the tabs from one studio to the next (WEAPON and CHARACTER once they are connected).
    if (clickEither(L"STUDIO  \x203A", L"Studio")) {
        settle(20);
        if (shot(L"studio_header_1.png")) ++written;
        const bool c = clickText(L"CHARACTER") || clickText(L"CHARACTER  \x00B7  coming");
        settle(20);
        if (shot(L"studio_header_2.png")) ++written;
        const bool m = clickText(L"INSPECT");
        settle(20);
        if (shot(L"studio_header_3.png")) ++written;
        logf("studio tabs: character %d, models %d", c, m);
        press(VK_ESCAPE);
        settle(20);
    } else logf("studio tabs: no button");
    // The vehicle workshop studio (2026-12-21): VEHICLE > Workshop > Vehicle workshop > Open the workshop studio.
    if (clickText(L"VEHICLE") && clickEither(L"WORKSHOP", L"Workshop") && clickText(L"Vehicle workshop")) {
        press(VK_NUMPAD5);
        settle(25);
        if (clickText(L"Open the workshop studio")) {
            press(VK_NUMPAD5);
            settle(30);
            if (frameHas(L"NUM 4/6 moves along the shelf")) {
                if (shot(L"studio_vehicle.png")) ++written;
                press(VK_NUMPAD9);
                press(VK_NUMPAD2);
                settle(10);
                if (shot(L"studio_vehicle_2.png")) ++written;
            } else if (signature(g_frame).find(L"pieces on") != std::wstring::npos ||
                       signature(g_frame).find(L"tried on") != std::wstring::npos) {  // VINCO_STUDIO_START=wardrobe
                if (shot(L"studio_wardrobe.png")) ++written;
                press(VK_NUMPAD9);
                press(VK_NUMPAD2);
                settle(10);
                if (shot(L"studio_wardrobe_2.png")) ++written;
            } else if (signature(g_frame).find(L"Inspector") != std::wstring::npos) {  // VINCO_STUDIO_START=inspect
                if (shot(L"studio_inspect.png")) ++written;
                press(VK_NUMPAD9);
                press(VK_NUMPAD2);
                settle(10);
                if (shot(L"studio_inspect_2.png")) ++written;
            } else if (wchar_t st[16] = {}; GetEnvironmentVariableW(L"VINCO_STUDIO_START", st, 16) && !wcsncmp(st, L"status", 6)) {
                wchar_t name[64];  // the Arrange screen with the status widget (menu/status_widget.inc)
                swprintf(name, 64, L"widget_%ls.png", st);
                if (shot(name)) ++written;
            } else logf("studio: not opened");
            press(VK_NUMPAD0);
            settle(10);
        }
    }
    // SETTINGS > Menu (2026-12-21): the rows other files put into Settings (language, launch screen, sharp drawing).
    press(VK_ESCAPE);
    settle(10);
    if (clickText(L"SETTINGS")) {
        settle(25);
        if (shot(L"settings_menu.png")) ++written;
    } else logf("settings: no tab to click");
    logf("%d pages written", written);
    return written > 0 ? 0 : 4;
}

void writeTexts(const std::wstring& path) {
    FILE* const texts = _wfopen(path.c_str(), L"wb");
    if (!texts) return;
    for (std::string t : g_seenTexts) {
        for (size_t at = t.find('\n'); at != std::string::npos; at = t.find('\n', at)) t.replace(at, 1, "\\n");
        fprintf(texts, "%s\n", t.c_str());
    }
    fclose(texts);
}

int render(const wchar_t* asi, const wchar_t* outFolder, bool (*load)(const wchar_t*, Menu&), bool asBefore) {
    std::error_code e;
    const std::wstring out = std::filesystem::absolute(outFolder, e).wstring();
    g_dir = std::filesystem::absolute(asi, e).parent_path().wstring();
    g_mainThread = GetCurrentThreadId();
    std::filesystem::create_directories(out, e);
    g_log = _wfopen((out + L"\\render.log").c_str(), L"w");
    if (!g_log) return 4;
    static Painter* const painter = new Painter;  // never ends: a thread of the menu may still ask for a picture while the program does
    if (!painter->init(asBefore)) return logf("Direct2D/WIC unavailable"), 2;
    g_painter = painter;
    g_window = CreateWindowExW(0, L"STATIC", L"VINCO page renderer", WS_POPUP, 0, 0, painter->stage.w, painter->stage.h, nullptr, nullptr, nullptr, nullptr);
    g_mainFiber = ConvertThreadToFiber(nullptr);
    loadMadeUpGame();
    g_testByItself = std::filesystem::exists(std::filesystem::path(g_dir) / L"VINCO_ReleaseTest.txt");
    if (wchar_t hand[16] = {}; GetEnvironmentVariableW(L"VH_RENDER_RELEASETEST", nullptr, 0) && GetEnvironmentVariableW(L"VH_RENDER_WEAPON", hand, 16))
        weaponrig::build(static_cast<uint32_t>(wcstoul(hand, nullptr, 16)));
    loadStandInVehicle();

    Menu menu;
    int result = 3;
    if (load(asi, menu)) {
        settle(30);  // start-up: build pages, load lists and the picture index
        for (int i = 0; g_game && !g_listsRead && !g_scriptEnded && i < 1500; ++i) settle(1);  // some seconds after the start, as in the game
        if (g_game && !g_listsRead) logf("the menu did not read the lists of the made-up game");
        press(VK_F4);
        settle(40);
        const Shots shot{*painter, out, _wfopen((out + L"\\pages.tsv").c_str(), L"w, ccs=UTF-8")};
        result = walk(shot);
        logf("check: %d faults, %d texts cut", pagecheck::g_faults, pagecheck::g_cuts);
        g_shownNames.tell();
        if (shot.index) fclose(shot.index);
        writeTexts(out + L"\\texts.txt");
    }
    if (menu.stop) menu.stop();  // in every case: it ends the menu's threads and writes its files
    std::filesystem::remove_all(vtest::hook_stand::folders().root, e);  // the stand-in table made a folder that nothing here uses
    std::lock_guard<std::mutex> hold(g_logLock);
    fclose(g_log);
    g_log = nullptr;
    return result;
}

}  // namespace

int renderPages(const wchar_t* asi, const wchar_t* outFolder) { return render(asi, outFolder, startMenu, false); }
