// The names on the world map without the game (menu/map_labels.h, map_camera.h, docs/map-names.md): the pack can be read,
// strange packs do no harm, the map's view is read out of a made-up piece of memory, names never overlap or stand upside
// down and do not come and go while the map moves. mapnamestest <pack.tsv>
#include <windows.h>
#include <dwrite.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

#include "../menu/fault_guard.h"
#include "../menu/launch_ui.h"
#include "../menu/map_camera.h"
#pragma comment(lib, "dwrite")
using namespace vhmaplabels;

int g_ok = 0, g_bad = 0;
void check(const char* what, bool ok, const std::string& got = "") {
    ++(ok ? g_ok : g_bad);
    std::printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", what, got.empty() ? "" : "  ", got.c_str());
}
std::string num(double v, int digits = 2) { char b[40]; std::snprintf(b, sizeof(b), "%.*f", digits, v); return b; }

// A camera above a point, turned and with a real perspective, as separate matrices like the game's: world, view, projection, screen.
struct Fake { float world[16], view[16], projection[16], screen[16], w, h; };
Fake fake(float cx, float cy, float height, float headingDeg, float tiltDeg, float w, float h) {
    Fake f{};
    f.w = w, f.h = h;
    for (int i = 0; i < 4; ++i) f.world[i * 5] = 1;
    const float a = headingDeg * 3.14159265f / 180, t = tiltDeg * 3.14159265f / 180, ca = std::cos(a), sa = std::sin(a), ct = std::cos(t), st = std::sin(t);
    // rows: right, up, back; the camera looks at (cx, cy, 0) from `height` away
    const float right[3] = {ca, sa, 0}, up[3] = {-sa * ct, ca * ct, st}, back[3] = {sa * st, -ca * st, ct};
    const float eye[3] = {cx + back[0] * height, cy + back[1] * height, back[2] * height};
    const float* rows[3] = {right, up, back};
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) f.view[c * 4 + r] = rows[r][c];
        f.view[12 + r] = -(rows[r][0] * eye[0] + rows[r][1] * eye[1] + rows[r][2] * eye[2]);
    }
    f.view[15] = 1;
    const float focal = 1.f / std::tan(25.f * 3.14159265f / 180);
    f.projection[0] = focal * h / w, f.projection[5] = focal, f.projection[10] = -1, f.projection[11] = -1, f.projection[14] = -1;
    f.screen[0] = w / 2, f.screen[5] = -h / 2, f.screen[10] = 1, f.screen[12] = w / 2, f.screen[13] = h / 2, f.screen[15] = 1;
    return f;
}
View viewOf(const Fake& f) {
    View v;
    float m[16];
    camera::times(f.projection, f.view, m), camera::times(m, f.world, m), camera::times(f.screen, m, m);
    std::memcpy(v.c, m, sizeof(m)), v.w = f.w, v.h = f.h;
    return v;
}

// The game's memory as far as the reader looks at it. Only the pages needed exist; everything else would crash without the guard.
struct PretendMemory {
    uint8_t* base = nullptr;
    uint8_t* heap = nullptr;
    static constexpr std::size_t kSize = 0x7F10000;
    template <class T> static void put(uint8_t* p, T v) { std::memcpy(p, &v, sizeof(v)); }
    PretendMemory() {
        base = static_cast<uint8_t*>(VirtualAlloc(nullptr, kSize, MEM_RESERVE, PAGE_READWRITE));
        for (const uintptr_t rva : {uintptr_t{0}, camera::kMapManager, camera::kEventHub, uintptr_t{camera::kCheckCode}}) VirtualAlloc(base + rva, 16, MEM_COMMIT, PAGE_READWRITE);
        put<uint16_t>(base, IMAGE_DOS_SIGNATURE), put<uint32_t>(base + 0x3C, 0x80), put<uint32_t>(base + 0x80, IMAGE_NT_SIGNATURE);
        put<uint32_t>(base + 0x80 + offsetof(IMAGE_NT_HEADERS64, OptionalHeader.SizeOfImage), kSize);
        std::memcpy(base + camera::kCheckCode, vinco::image::rowOf(camera::kCheckCode)->build[0].first.byte, vinco::image::kFirstBytes);
        heap = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x40000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        // manager 0, hub 0x1000, table 0x2000, entries 0x3000, camera 0x4000, context 0x8000
        put(base + camera::kMapManager, heap), put(base + camera::kEventHub, heap + 0x1000);
        put(heap + 0x1020, heap + 0x2000), put<uint32_t>(heap + 0x1028, 16);
        put(heap + 0x2000 + camera::kChannel % 16 * 8, heap + 0x3000);
        put<uint32_t>(heap + 0x3000, 0x13), put(heap + 0x3028, heap + 0x3100);  // another channel first, ours behind it
        put<uint32_t>(heap + 0x3100, camera::kChannel), put(heap + 0x3108, heap + 0x4000 + 0x2B0);
        uint8_t* cam = heap + 0x4000;
        put(cam, heap), put(cam + 0x1C0, heap + 0x8000), cam[0x153] = 1, cam[0x155] = 1;
        heap[0x8000 + 0x1ABF4] = 1;
    }
    void show(const Fake& f, float cx, float cy, float sayW, float sayH) {
        heap[0x40D] = 1;
        uint8_t *c = heap + 0x8000, *cam = heap + 0x4000;
        put(c + 0x19A44, sayW), put(c + 0x19A48, sayH), put(c + 0x19A58, sayW / 2 + 9), put(c + 0x19A5C, sayH / 2);  // the pointer: beside the middle
        std::memcpy(c + 0x1A4E0, f.world, 64), std::memcpy(c + 0x1A4E0 + 0x40, f.view, 64), std::memcpy(c + 0x1A4E0 + 0x80, f.projection, 64);
        std::memcpy(c + 0x1A4E0 + 0x200, f.screen, 64);
        put(cam + 0x300, cx), put(cam + 0x304, cy), put(cam + 0x308, 0.f);
    }
};

// ---- the layer itself (menu/map_names.inc) with stand-ins for what the menu gives it, on a hook that has only what the
// layer uses
#include <atomic>
#include <filesystem>
#include <mutex>
#include <optional>
#include <thread>
#include "../menu/folders.h"
#include "../menu/kept_file.h"
#include "../menu/lang.h"
#include "../menu/map_places_draw.h"
#include "../menu/page_rows.h"
#include "../menu/theme.h"
namespace stand {
PretendMemory* game = nullptr;
bool front = true, known = true;
std::mutex lock;
std::vector<std::string> building, shown, notes, log;  // what was drawn: under way, handed in
std::vector<std::string> writing, written;             // the same for all that is no name on the map: the card and the legend
std::atomic<int> plates{0};
std::vector<std::array<float, 2>> places;
std::vector<VincoTextLook> looks;
int crosses = 0, frames = 0;
void begin() { std::lock_guard<std::mutex> l(lock); building.clear(), writing.clear(), places.clear(), looks.clear(), crosses = 0, plates = 0; }
void end() { std::lock_guard<std::mutex> l(lock); shown = building, written = writing, ++frames; }
void text(const char* utf8, float x, float y, const VincoTextLook* look) {
    std::lock_guard<std::mutex> l(lock);
    if (look->side != VINCO_TEXT_AROUND) return writing.push_back(utf8);  // a name lies round its place
    building.push_back(utf8), places.push_back({x, y}), looks.push_back(*look);
}
std::vector<std::string> names() { std::lock_guard<std::mutex> l(lock); return shown; }  // what is on the map now
bool has(const char* n) { const auto s = names(); return std::find(s.begin(), s.end(), n) != s.end(); }
// Over as soon as it holds. The half minute only says when nothing will come any more: the names have a thread of their own, and on a full computer that one
// waits for its turn. How fast they go is measured once, by the best of some rounds ("gone with the map").
template <class F> bool within(F f) { for (int i = 0; i < 3000; ++i) { if (f()) return true; Sleep(10); } return f(); }
HWND window() { return reinterpret_cast<HWND>(1); }
BOOL clientRect(HWND, RECT* r) { *r = {0, 0, 1920, 1080}; return TRUE; }
void logged(const char* utf8) { std::lock_guard<std::mutex> l(lock); log.push_back(utf8); }
bool wrote(const char* n) { std::lock_guard<std::mutex> l(lock); return std::find(written.begin(), written.end(), n) != written.end(); }
void fill(const VincoArea*, uint32_t) { ++crosses; }
void polygon(const float*, int, uint32_t) { ++plates; }
std::wstring folder;
VincoHook table{};
void useHook(uint8_t* gameBase, const std::filesystem::path& data) {
    folder = data.wstring();
    table.size = sizeof(table), table.version = table.oldest = VINCO_VERSION;
    table.gameBase = gameBase, table.folder = folder.c_str();
    table.directBegin = begin, table.directEnd = end, table.text = text, table.fill = fill, table.polygon = polygon, table.log = logged;
    table.keyDown = [](int) { return 0; };
    vinco::hook = &table;
}
}  // namespace stand
MenuBook g_book;
constexpr int MISC_P = 0;
bool g_open = false;
std::filesystem::path g_dir;
void notify(const std::string& s) { stand::notes.push_back(s); }
bool gameInFront() { return stand::front; }
namespace vhgs { bool ready() { return stand::known; } }
std::filesystem::path menuFile(const wchar_t* name) { return g_dir / name; }
namespace ENTITY { Vector3 GET_ENTITY_COORDS(int, int) { return {}; } }
namespace PLAYER { int PLAYER_PED_ID() { return 1; } }
namespace _UNNAMED { void _SET_BLIP_CATEGORY_FLAG_BY_KEY(uint32_t, int) {} }
template <class T> bool readGame(uint64_t, T&) { return false; }  // no game, no table of its symbols
namespace MAP { void _SET_PAUSEMAP_COORDS_WITH_RADIUS(Vector3, float, int) {} }
#define GetForegroundWindow stand::window
#define GetClientRect stand::clientRect
#include "../menu/map_places.inc"
#include "../menu/map_names.inc"
#undef GetForegroundWindow
#undef GetClientRect

void layerTest(PretendMemory& game) {
    using namespace std::chrono_literals;
    stand::game = &game;
    std::error_code ec;
    g_dir = std::filesystem::temp_directory_path(ec) / ("vinco-mapnames-" + std::to_string(GetCurrentProcessId()));
    std::filesystem::create_directories(g_dir / "mapnames", ec);
    stand::useHook(game.base, g_dir);
    const auto write = [](const char* file, const std::string& text) { std::ofstream(g_dir / "mapnames" / file, std::ios::binary) << text; };
    const std::string head = "kind\tx\ty\tsize\tname\tname_de\n";
    write("10-a.tsv", head + "town\t-500\t700\t2\tHarbour\tHafen\nstreet\t-300\t300\t3\tShore Drive\t\nbad line\n");
    g_book.sheets.resize(1);
    g_book.sheets[0].rows = {oneOf("Money widget", nullptr, {}), oneOf("Street names", nullptr, {}), oneOf("Rear-view widget", nullptr, {})};
    game.heap[0x40D] = 0;
    const auto shut = [&] { game.heap[0x40D] = 0; };
    const auto open = [&](float x) { game.show(fake(x, 700, 3000, 0, 0, 1920, 1080), x, 700, 1920, 1080); };
    vhmap::tick();
    auto& items = g_book.sheets[0].rows;
    check("rows: three for the names, after the street names, on from the start", items.size() == 7 && items[2].caption == "Names on the world map" && !items[2].held.locked && vhmap::g_on == 1);
    check("rows: the places, open to everybody, with the legend from the start", items[5].caption == "Places on the world map" && !items[5].held.locked && !items[5].held.lab && items[5].oneOf.at == &vhmap::g_places && vhmap::g_places == 2);
    vhmap::g_on = 0;
    open(-500);
    vhmap::tick();
    check("rows: nothing runs while the row is off", !vhmap::g_want && stand::within([] { return !vhmap::g_running; }));
    vhmap::g_on = 1;
    vhmap::tick();
    check("layer: the names appear on the open map", stand::within([] { return stand::has("Harbour") && stand::has("Shore Drive"); }));
    {
        std::lock_guard<std::mutex> l(stand::lock);
        const auto at = std::find(stand::building.begin(), stand::building.end(), "Harbour") - stand::building.begin();
        check("layer: a name lies on its place", at < static_cast<long long>(stand::places.size()) && std::fabs(stand::places[at][0] - 0.5f) < 0.001f && std::fabs(stand::places[at][1] - 0.5f) < 0.001f);
        const auto dressed = [](const char* name, vhmap::ml::Kind kind) {  // as map_labels.h has it for its kind
            const auto one = std::find(stand::building.begin(), stand::building.end(), name) - stand::building.begin();
            if (one >= static_cast<long long>(stand::looks.size())) return false;
            const VincoTextLook& is = stand::looks[one];
            const vhmap::ml::Look want = vhmap::ml::lookOf(kind);
            return is.rgba >> 8 == want.ink && is.weight == want.weight && is.height > 0 && is.edge == (want.plate ? vhmap::ml::kPlate : vhmap::ml::kEdge) &&
                   is.flags == ((want.italic ? VINCO_TEXT_ITALIC : 0u) | (want.plate ? VINCO_TEXT_PLATE : 0u));
        };
        check("layer: a name wears the look of its kind", dressed("Harbour", vhmap::ml::Kind::TOWN) && dressed("Shore Drive", vhmap::ml::Kind::STREET));
    }
    vhmap::tick();
    check("packs: a line that cannot be read is told", !stand::notes.empty() && stand::notes.back() == "World map: 2 names from 1 packs, 1 lines left out", stand::notes.empty() ? "" : stand::notes.back());
    vhlang::current() = 1;
    vhmap::tick();
    check("layer: another language at once", stand::within([] { return stand::has("Hafen") && !stand::has("Harbour"); }));
    vhlang::current() = 0;
    vhmap::g_what = 1, vhmap::tick();
    check("layer: places only", stand::within([] { return stand::has("Harbour") && !stand::has("Shore Drive"); }));
    vhmap::g_what = 0;
    write("20-b.tsv", head + "town\t-500\t900\t2\tNew Town\t\ntown\t0\t0\t2\t-Harbour\t\n");
    vhmap::tick();
    check("packs: a new file is read by itself, its names over the first ones", stand::within([] { return stand::has("New Town") && !stand::has("Harbour"); }));
    vhmap::tick();
    check("packs: the choice lists the files", items[4].oneOf.texts.size() == 3 && items[4].oneOf.texts[2] == "20-b.tsv");
    vhmap::g_pack = 1, items[4].oneOf.then(1);
    check("packs: one by itself", stand::within([] { return stand::has("Harbour") && !stand::has("New Town"); }));
    write("05-first.tsv", head + "town\t-500\t500\t2\tFirst\t\n");
    stand::within([] { vhmap::tick(); return g_book.sheets[0].rows[4].oneOf.texts.size() == 4; });
    check("packs: the chosen one stays chosen when another file comes", vhmap::g_pack == 2 && items[4].oneOf.texts[2] == "10-a.tsv", std::to_string(vhmap::g_pack));
    std::filesystem::remove(g_dir / "mapnames" / "10-a.tsv", ec);
    check("packs: all of them again when the chosen one goes", stand::within([] { vhmap::tick(); return vhmap::g_pack == 0 && stand::has("First") && stand::has("New Town"); }));
    g_open = true, vhmap::tick();
    check("layer: gone while the menu is open", stand::within([] { return stand::names().empty(); }));
    g_open = false, vhmap::tick();
    check("layer: back afterwards", stand::within([] { return stand::has("First"); }));
    game.heap[0x4000 + 0x3CC] = 1;
    check("layer: not on the plan of a building", stand::within([] { return stand::names().empty(); }));
    game.heap[0x4000 + 0x3CC] = 0;
    stand::within([] { return stand::has("First"); });
    stand::front = false;
    check("layer: gone while another program is in front", stand::within([] { return stand::names().empty(); }));
    stand::front = true;
    stand::within([] { return stand::has("First"); });
    {
        std::lock_guard<std::mutex> l(vhmap::g_lock);
        vhmap::g_crosses = {{-500, 700, "you"}};
    }
    check("layer: the test's cross", stand::within([] { return stand::has("you"); }) && stand::crosses == 2);
    double ms = 1e9;
    for (int round = 0; round < 12 && ms >= 100; ++round) {  // the best of some: on a full computer the layer's thread waits for its turn
        if (round) open(-500), stand::within([] { return stand::has("First"); });
        const auto t0 = std::chrono::steady_clock::now();
        shut();
        if (stand::within([] { return stand::names().empty(); })) ms = std::min(ms, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    check("layer: gone with the map", ms < 100, num(ms, 0) + " ms");
    const int before = stand::frames;
    Sleep(400);
    check("layer: hands in nothing while the map is closed", stand::frames == before);
    open(-500);
    stand::within([] { return stand::has("First"); });
    // the places of the mods, without the names and without Labs
    vhmap::g_on = 0, vhmap::g_places = 3;  // with the legend
    vhmapplaces::Place cafe, shop;
    cafe.name = "Bean There", cafe.group = "Cafes", cafe.note = "usually open", cafe.x = -500, cafe.y = 700, cafe.inside = true;
    shop.name = "Far Shop", shop.group = "Shops", shop.x = 200, shop.y = 900;
    check("places: taken from a mod", vhmap::placesSet("m\na", {cafe, shop}) && vhmap::placesSet("m\nb", {shop}) && vhmap::placesSet("m\nb", {}));
    check("places: no more than there is room for", !vhmap::placesSet("m\nc", std::vector<vhmapplaces::Place>(vhmapplaces::kMost - 1)) && vhmap::g_placesOf.size() == 1);
    vhmap::tick();
    check("places: the legend, and no name of the map", stand::within([] { return stand::wrote("Cafes") && stand::wrote("Shops") && stand::wrote("On this part of the map") && stand::wrote("You can walk in"); }) && !stand::has("First") && stand::plates > 10);
    check("places: the pointer is on one: its card", stand::within([] { return stand::wrote("Bean There") && stand::wrote("usually open"); }) && !stand::wrote("Far Shop"));
    {
        std::lock_guard<std::mutex> l(vhmap::g_placesLock);
        const auto& s = vhmap::g_placesSeen;
        check("places: what the release test reads", s.places == 2 && s.symbols == 2 && s.pointed == "Bean There" && s.aimed == "Bean There" && s.rows == 2 && s.legend[2] > s.legend[0] && s.card[2] > s.card[0]);
    }
    vhmap::g_places = 1, vhmap::tick();
    check("places: without the legend", stand::within([] { return !stand::wrote("Shops") && stand::wrote("Bean There"); }));
    vhmap::g_placesForce = 0;
    check("places: the release test looks at the map without them, at once", stand::within([] { return !stand::wrote("Bean There"); }));
    vhmap::g_placesForce = -1, g_open = true, vhmap::tick();
    check("places: gone while the menu is open", stand::within([] { return !vhmap::g_shown; }));
    g_open = false, vhmap::tick();
    check("places: back afterwards", stand::within([] { return stand::wrote("Bean There"); }));
    vhmap::placesSet("m\na", {}), vhmap::tick();
    check("places: the last list goes, and with it the thread", stand::within([] { return !vhmap::g_running && !stand::wrote("Bean There"); }));
    vhmap::placesSet("m\na", {cafe}), vhmap::g_places = 0, vhmap::tick();
    check("places: off: nothing runs", !vhmap::g_want);
    vhmap::placesSet("m\na", {}), vhmap::g_places = 2, vhmap::g_on = 1, vhmap::tick();
    stand::within([] { return stand::has("First"); });
    vhmap::g_on = 0, vhmap::tick();
    check("layer: switched off, the names and the thread go", stand::within([] { return stand::names().empty() && !vhmap::g_running; }));
    vhmap::g_probe = true, vhmap::tick();
    check("layer: the release test can have it with the row off", stand::within([] { return stand::has("First"); }));
    vhmap::shutdown();
    check("layer: ends with the menu", stand::within([] { return !vhmap::g_running && stand::names().empty(); }));
    // a hook that cannot draw text at an angle: the rows say so, nothing runs, nothing else is said
    vhmap::g_probe = false, vhmap::tick();  // what the packs still had to say. Nobody asks for the names, else a new thread would begin to read them
    Sleep(100);
    vhmap::g_probe = true;
    check("layer: no thread is left or begun anew", !vhmap::g_running && !vhmap::g_want);
    stand::table.text = nullptr, vhmap::g_usable.reset();
    items = {oneOf("Street names", nullptr, {})};
    const size_t told = stand::notes.size(), logged = stand::log.size();
    vhmap::rows(), vhmap::rows();
    vhmap::g_on = 1;
    for (int i = 0; i < 130; ++i) vhmap::tick();
    check("hook without turned text: four rows, all off, with the reason", items.size() == 5 && std::all_of(items.begin() + 1, items.end(), [](const MenuRow& r) {
        return r.held.locked && !r.held.lab && r.help == "Not in this version: the names need text that is drawn at an angle."; }));
    check("hook without turned text: nothing runs and nothing more is said", !vhmap::g_running && !vhmap::g_want && stand::notes.size() == told && stand::log.size() == logged);
    std::filesystem::remove_all(g_dir, ec);
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);  // a crash shows how far it came
    if (argc < 2) return std::printf("a pack, please\n"), 2;
    std::stringstream s;
    s << std::ifstream(argv[1], std::ios::binary).rdbuf();
    int bad = 0;
    const std::vector<Row> rows = mergePacks({readPack(s.str(), &bad)});
    int labelled = 0;
    for (const Row& r : rows) labelled += r.label != 0;
    check("pack: every line can be read", bad == 0 && rows.size() > 700, std::to_string(rows.size()) + " names, " + std::to_string(labelled) + " with a label of the game");

    bad = 0;
    const auto first = readPack("kind\tx\ty\tname\tname_de\r\ntown\t0\t0\tA\t\xC3\x84\r\ntown\t9\t9\tB\nstreet\tnan\t0\tC\ntown\t1e30\t0\tD\nboat\t1\t1\tE\ntown\t1\n", &bad);
    const auto merged = mergePacks({first, readPack("\xEF\xBB\xBFkind\tname\ty\tx\ntown\t-B\t0\t0\ntown\tA\t7\t5")});
    check("packs: a later one moves A and takes B away, four bad lines are left out", bad == 4 && merged.size() == 1 && merged[0].x == 5 && merged[0].y == 7);
    std::string noise = "kind\tx\ty\tsize\tname\n";
    unsigned seed = 7;
    for (int i = 0; i < 200000; ++i) noise += static_cast<char>((seed = seed * 1103515245u + 12345u) >> 16);
    check("packs: 200,000 bytes of noise do no harm", readPack(noise).size() < 20000);

    // ---- how a name is written and how wide it is
    check("writing: a county in spaced capitals, letters with marks too", drawnAs("K\xC3\xBCste", COUNTY) == "K\xE2\x80\x89\xE2\x80\x8A\xC3\x9C\xE2\x80\x89\xE2\x80\x8AS\xE2\x80\x89\xE2\x80\x8AT\xE2\x80\x89\xE2\x80\x8A" "E" && drawnAs("K\xC3\xBCste", TOWN) == "K\xC3\xBCste");
    check("writing: a broken letter at the end does no harm", !drawnAs("A\xC3", STATE).empty() && drawnAs("", STATE).empty());
    const Measure measure = [](const std::string& t, const Row& r) { return widthOf(drawnAs(t, r.kind), r.kind, vhlaunchui::advance); };
    IDWriteFactory* dw = nullptr;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw));
    IDWriteFontCollection* fonts = nullptr;
    UINT32 family = 0;
    BOOL there = FALSE;
    if (dw && SUCCEEDED(dw->GetSystemFontCollection(&fonts)) && fonts) fonts->FindFamilyName(L"Segoe UI", &family, &there), fonts->Release();
    if (there) {  // the table against the letters themselves
        double low = 9, high = 0;
        std::string worst;
        for (const Row& r : rows) {
            const Look look = lookOf(r.kind);
            const std::string text = drawnAs(r.name, r.kind);
            wchar_t w[512];
            const int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), w, 512);
            IDWriteTextFormat* f = nullptr;
            IDWriteTextLayout* l = nullptr;
            dw->CreateTextFormat(L"Segoe UI", nullptr, static_cast<DWRITE_FONT_WEIGHT>(look.weight), look.italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 100.f, L"", &f);
            if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP), dw->CreateTextLayout(w, static_cast<UINT32>(n), f, 20000.f, 200.f, &l), f->Release();
            DWRITE_TEXT_METRICS m{};
            if (l) l->GetMetrics(&m), l->Release();
            const double share = measure(r.name, r) * 100 / std::max(1.f, m.width);
            if (share > high) worst = r.name;
            low = std::min(low, share), high = std::max(high, share);
        }
        check("writing: the table of widths is right to a tenth", low > 0.90 && high < 1.10, num(low) + " to " + num(high) + " of the real width, " + worst);
    } else std::printf("     no Segoe UI here: widths not compared\n");

    // ---- the camera, out of made-up memory
    PretendMemory game;
    MapCamera cam;
    cam.start(reinterpret_cast<uintptr_t>(game.base));
    check("camera: the build is known", cam.ready());
    check("camera: map closed, nothing to draw", !cam.now(1920, 1080).open && cam.now(1920, 1080).step == CLOSED);
    const Fake f = fake(-500, 700, 3000, 30, 20, 1920, 1080);
    game.show(f, -500, 700, 1920, 1080);
    Seen seen = cam.now(1920, 1080);
    float x = 0, y = 0;
    seen.view.project(-500, 700, 1920, 1080, x, y);
    check("camera: the middle of the map is the middle of the picture", seen.usable && std::fabs(x - 960) < 0.1f && std::fabs(y - 540) < 0.1f, num(x) + " " + num(y));
    // the same place worked out by hand: right 100 m along the camera's right hand
    const double ca = std::cos(30 * 3.14159265 / 180), sa = std::sin(30 * 3.14159265 / 180), want = 960 + 100.0 / 3000 / std::tan(25 * 3.14159265 / 180) * 540;
    seen.view.project(static_cast<float>(-500 + 100 * ca), static_cast<float>(700 + 100 * sa), 1920, 1080, x, y);
    check("camera: 100 m to the right lie where the lens puts them", std::fabs(x - want) < 0.05 && std::fabs(y - 540) < 0.05, num(x) + " wanted " + num(want));
    game.show(f, -500, 700, 3440, 1440);
    check("camera: a wrong size from the game is put right", cam.now(1920, 1080).usable && cam.now(1920, 1080).view.w == 1920);
    game.show(f, 5000, 700, 1920, 1080);
    check("camera: a view that cannot be right is not used", !cam.now(1920, 1080).usable && cam.now(1920, 1080).open && cam.now(1920, 1080).step == READ);
    game.show(f, -500, 700, 1920, 1080);
    PretendMemory::put<uint64_t>(game.heap + 0x1020, 0x00007000DEAD0000ull);
    check("camera: a dead pointer gives nothing, no crash", !cam.now(1920, 1080).usable);
    PretendMemory::put(game.heap + 0x1020, game.heap + 0x2000);
    PretendMemory::put(game.heap + 0x3028, game.heap + 0x3000);
    check("camera: a list in a circle ends", !cam.now(1920, 1080).usable && cam.now(1920, 1080).step == NO_CHANNEL);
    PretendMemory::put(game.heap + 0x3028, game.heap + 0x3100);
    game.base[camera::kCheckCode] ^= 1;
    MapCamera other;
    other.start(reinterpret_cast<uintptr_t>(game.base));
    check("camera: another build is left alone", !other.ready() && !other.now(1920, 1080).open);
    game.base[camera::kCheckCode] ^= 1;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10000; ++i) seen = cam.now(1920, 1080);
    std::printf("     reading the camera once: %.2f microseconds\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 10000);

    // ---- the delay: at 60 pictures a second and 40 ms the mixed view lies on the line the map moved along
    {
        ViewDelay delay;
        double most = 0;
        for (int i = 0; i < 60; ++i) {
            Seen a;
            a.usable = true, a.view = viewOf(fake(static_cast<float>(i) * 30, 0, 3000, 0, 0, 1920, 1080));
            delay.add(i / 60.0, a);
            if (i < 10) continue;
            Seen got;
            delay.at(i / 60.0 - 0.040, got);
            const View right = viewOf(fake(static_cast<float>((i / 60.0 - 0.040) * 60 * 30), 0, 3000, 0, 0, 1920, 1080));
            float gx, gy, rx, ry;
            got.view.project(300, 200, 1920, 1080, gx, gy), right.project(300, 200, 1920, 1080, rx, ry);
            most = std::max(most, static_cast<double>(std::hypot(gx - rx, gy - ry)));
        }
        check("delay: the names stay with a moving map", most < 0.1, "at most " + num(most, 3) + " px off");
    }

    // ---- layout
    int views = 0, overlaps = 0, upsideDown = 0, most = 0, least = 9999;
    Options opt;
    for (const float height : {500.f, 1500.f, 4000.f, 9000.f, 20000.f})
        for (const float heading : {0.f, 45.f, 133.f, 250.f})
            for (const float tilt : {0.f, 25.f})
                for (const char* language : {"en", "de", "es"}) {
                    opt.language = language;
                    const auto out = layout(rows, viewOf(fake(0, 500, height, heading, tilt, 1920, 1080)), 1920, 1080, opt, measure);
                    ++views, most = std::max(most, static_cast<int>(out.size())), least = std::min(least, static_cast<int>(out.size()));
                    for (std::size_t i = 0; i < out.size(); ++i) {
                        upsideDown += out[i].degrees > 90 || out[i].degrees <= -90;
                        for (std::size_t k = 0; k < i; ++k) overlaps += !apart(out[i].corner, out[k].corner);
                    }
                }
    check("layout: no overlap, nothing upside down", overlaps == 0 && upsideDown == 0, std::to_string(views) + " views, " + std::to_string(least) + " to " + std::to_string(most) + " names");

    // Moving the map must not make names in the middle of the picture come and go.
    opt.language = "en";
    int flicker = 0;
    const auto inner = [&](float cx) {
        std::set<const Row*> in;
        for (const Placed& p : layout(rows, viewOf(fake(cx, 500, 4000, 0, 0, 1920, 1080)), 1920, 1080, opt, measure))
            if (p.x > 500 && p.x < 1420 && p.y > 0 && p.y < 1080) in.insert(p.row);
        return in;
    };
    std::set<const Row*> before = inner(0);
    for (int step = 1; step <= 200; ++step) {
        const auto now = inner(static_cast<float>(step) * 5);
        // of those that were away from the edge of the watched part in both views
        const View v = viewOf(fake(static_cast<float>(step) * 5, 500, 4000, 0, 0, 1920, 1080));
        for (const std::set<const Row*>* set : {static_cast<const std::set<const Row*>*>(&before), &now})
            for (const Row* r : *set) {
                float px, py;
                v.project(r->x, r->y, 1920, 1080, px, py);
                if (px > 520 && px < 1400 && py > 5 && py < 1075) flicker += !(before.count(r) && now.count(r));
            }
        before = now;
    }
    check("layout: no name comes or goes in the middle while the map moves", flicker == 0, "200 steps, " + std::to_string(flicker) + " changes");

    // the page of the game: nothing over its tabs, its lists and its prompts, on any shape of window; the others stay where they were
    for (const auto& [w, h] : {std::pair{1920.f, 1080.f}, {2560.f, 1440.f}, {3840.f, 2160.f}, {3440.f, 1440.f}, {1600.f, 1200.f}}) {
        int over = 0, moved = 0, half = 0, gone = 0;
        for (int step = 0; step < 60; ++step) {
            const View v = viewOf(fake(static_cast<float>(step) * 40 - 1200, 300, step % 3 ? 4000.f : 9000.f, 0, 0, w, h));
            Options with = opt;
            const auto free = layout(rows, v, w, h, opt, measure);
            with.taken = mapPage(w, h);
            const auto now = layout(rows, v, w, h, with, measure);
            gone += static_cast<int>(free.size() - now.size());
            for (const Placed& p : now) {
                for (const Taken& t : with.taken) {
                    const float box[4][2] = {{t.left, t.top}, {t.right, t.top}, {t.right, t.bottom}, {t.left, t.bottom}};
                    over += !apart(p.corner, box);
                }
                half += p.opacity < 1;
                moved += std::none_of(free.begin(), free.end(), [&](const Placed& q) { return q.row == p.row && q.x == p.x && q.y == p.y; });
            }
        }
        check("layout: no name over the game's own page", over == 0 && moved == 0 && gone > 0 && half > 0,
              std::to_string(static_cast<int>(w)) + " x " + std::to_string(static_cast<int>(h)) + ": " + std::to_string(over) + " over it, " + std::to_string(moved) + " moved, " + std::to_string(gone) + " left out, " +
                  std::to_string(half) + " fading");
    }
    {
        const View whole = viewOf(fake(0, 500, 30000, 0, 0, 1920, 1080));
        const auto twice = [](const std::vector<Placed>& l) { return std::count_if(l.begin(), l.end(), [](const Placed& p) { return p.row->kind == COUNTY || p.row->name == "Atlantic Ocean"; }); };
        Options with = opt;
        with.gameWrites = true;
        const auto all = layout(rows, whole, 1920, 1080, opt, measure), rest = layout(rows, whole, 1920, 1080, with, measure);
        check("layout: what the game writes itself is not written twice", twice(all) > 0 && twice(rest) == 0 && !rest.empty(), std::to_string(twice(all)) + " before, " + std::to_string(rest.size()) + " names left");
    }

    opt.kinds = 1u << STREET;
    const auto only = layout(rows, viewOf(fake(0, 500, 1500, 0, 0, 1920, 1080)), 1920, 1080, opt, measure);
    check("layout: only the kinds that are switched on", !only.empty() && std::all_of(only.begin(), only.end(), [](const Placed& p) { return p.row->kind == STREET; }));
    opt.kinds = 0xFFFFFFFFu;
    const View busy = viewOf(fake(0, 500, 4000, 20, 10, 2560, 1440));
    const auto t1 = std::chrono::steady_clock::now();
    std::size_t n = 0;
    for (int i = 0; i < 300; ++i) n = layout(rows, busy, 2560, 1440, opt, measure).size();
    std::printf("     one layout of %zu names: %.0f microseconds\n", n, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t1).count() / 300);

    PretendMemory second;  // the first one has been broken on purpose
    layerTest(second);
    std::printf("\n%d passed, %d failed\n", g_ok, g_bad);
    return g_bad != 0;
}
