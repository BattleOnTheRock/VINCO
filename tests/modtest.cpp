// The mods' own tests (mods-builtin/scripts/*/test.lua and better-life/parts/*/test.lua) without the game: the real host with a
// small stand-in world and a clock of its own, so minutes pass in a moment. What only the game can answer is skipped (T.game).
//   modtest <mods-builtin/scripts> <work folder> [only this mod or part] [-v]     exit code 1: something failed, or there was nothing to test
// A mod is <name>/main.lua or, as it lies in a package, <name>/mod/main.lua. It runs from a copy in <work folder>/scripts. modtest.txt beside
// it says that modtest made that folder: only then it is emptied at the start, a folder of somebody else is never touched.
//   ... -frame 35-150   how long a frame lasts, in ms: one number or from-to. The game is not even; 50 without it
//   ... -imperial       feet, yards and miles, as a player who set the game to them has it; metres without it
//   ... -slow           somebody or something that is made takes 0.6 s, as in the game
//   ... -case "<beginning>"   only the cases whose name begins like this; again for more of them
//   ... -keep     takes what lies in the work folder as it is (tests/lua-contract/locked_files.py puts a file there that is held)
// Also refuses a mod or part without a test.lua: what is built gets its test in the same change (docs/mod-tests.md).
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "../menu/features/weather_names.h"
#include "../menu/game/goods_for_mods.h"
#include "../menu/host.h"
#include "../menu/luahost.h"
#include "../menu/luanatives.h"
#include "../menu/money_queue.h"
#include "../menu/release_rounds.h"
#include "sample_goods.h"

namespace host {  // what the live list of goods asks the menu for (menu/host.h)
void logLine(const std::string&) {}
void notify(const std::string&) {}
Away away() { return Away::no; }
}  // namespace host

namespace fs = std::filesystem;
namespace {
// What reaches the game from the mods, second by second: the calls, and two sums over their ids and cells. One depends on the order, the
// other does not: another host may ask the same things in another order inside one second. The tools that compare two runs read the
// lines "cells <second> <calls> <sum> <sum>".
struct CellRecord {
    struct Second { uint32_t calls = 0; uint64_t inOrder = 0, any = 0; };
    std::map<uint64_t, Second> seconds;
    uint64_t from = 0;
    static uint64_t mix(uint64_t h, uint64_t v) {  // scatters 64 bits (splitmix64)
        h += v + 0x9E3779B97F4A7C15ull;
        h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ull;
        h = (h ^ (h >> 27)) * 0x94D049BB133111EBull;
        return h ^ (h >> 31);
    }
    static bool isAddress(uint64_t id, int cell) {  // these cells hold an address, another one in each run
        switch (id) {
        case 0x42E65B68B32C7387ull: return cell == 0;
        case 0x465FE2ABC5781BB4ull: case 0x42615B6328A69F09ull: case 0xD72BDB9D71FB0122ull:
        case 0x54B629567F80CD9Aull: case 0xB818030E885E113Aull: return cell == 2;
        case 0x34DBCCABDC3002B3ull: case 0x4B3E1B3FD14BEF8Dull: return cell == 2 || cell == 3;
        }
        return false;
    }
    void call(uint64_t id, const uint64_t* c, int count, uint64_t now) {
        if (!from) from = now;
        uint64_t one = mix(id, static_cast<uint64_t>(count));
        for (int i = 0; i < count; ++i) one = mix(one, isAddress(id, i) ? 0xADD2E55ull : c[i]);
        Second& s = seconds[(now - from) / 1000];
        ++s.calls, s.inOrder = mix(s.inOrder, one), s.any += one;
    }
    void print() {
        for (const auto& s : seconds)
            printf("cells %llu %u %016llX %016llX\n", static_cast<unsigned long long>(s.first), s.second.calls,
                   static_cast<unsigned long long>(s.second.inOrder), static_cast<unsigned long long>(s.second.any));
        seconds.clear(), from = 0;
    }
};

struct World : lh::Game {
    uint64_t now = 100000;
    double minutes = 8 * 60 + 5 * 1440;  // the game's clock: two seconds a minute
    int health = 200, wanted = 0;
    bool imperial = false, slow = false, verbose = false;
    CellRecord cells;
    Vector3 at{100.f, 200.f, 10.f};
    static std::string_view nameOf(uint64_t id) {  // without the group in front of "::"
        static const std::map<uint64_t, std::string_view> all = [] {
            std::map<uint64_t, std::string_view> m;
            for (const NativeRow& row : kNativeRows) {
                const std::string_view name = row.name;
                const size_t group = name.find("::");
                m[row.id] = group == std::string_view::npos ? name : name.substr(group + 2);
            }
            return m;
        }();
        const auto it = all.find(id);
        return it == all.end() ? std::string_view() : it->second;
    }
    static void put(uint64_t* r, float v) { memcpy(r, &v, 4); }
    static void put(uint64_t* r, int v) { memcpy(r, &v, 4); }
    static void place(uint64_t* r, const Vector3& v) { memcpy(r, &v, 16); }
    static float f(const uint64_t* c, int i) { float v; memcpy(&v, c + i, 4); return v; }
    static int n(const uint64_t* c, int i) { return static_cast<int>(c[i]); }
    int64_t minute() override { return (739922LL + static_cast<int>(minutes / 1440) % 30) * 1440 + static_cast<int>(minutes) % 1440; }  // the first of January 2026, as stage.lua counts
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* given, int count) override {
        cells.call(id, given, count, now);
        lh::NativeAnswer answer;
        uint64_t* const r = answer.cell;
        uint64_t c[32] = {};  // a call with fewer cells than one below looks at
        for (int i = 0; i < count && i < 32; ++i) c[i] = given[i];
        const std::string_view s = nameOf(id);
        const bool mine = c[0] == 1;
        if (s == "PLAYER_PED_ID") r[0] = r[1] = 1;
        else if (s == "DOES_ENTITY_EXIST") put(r, c[0] ? 1 : 0);
        else if (s == "IS_ENTITY_A_PED") put(r, c[0] && c[0] < 100 ? 1 : 0);
        else if (s == "GET_ENTITY_HEALTH") put(r, mine ? health : 200);
        else if (s == "GET_ENTITY_MAX_HEALTH") put(r, 200);
        else if (s == "SET_ENTITY_HEALTH") { if (mine) health = n(c, 2); }
        else if (s == "GET_ENTITY_COORDS") place(r, at);
        else if (s == "GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS") { Vector3 o; memcpy(&o, c + 2, 16); o.x += at.x, o.y += at.y, o.z += at.z; place(r, o); }
        else if (s == "GET_ENTITY_FORWARD_VECTOR") place(r, Vector3{0.f, 1.f, 0.f});
        else if (s == "GET_CLOCK_DAY_OF_MONTH") put(r, static_cast<int>(minutes / 1440) % 30 + 1);
        else if (s == "GET_CLOCK_DAY_OF_WEEK") put(r, static_cast<int>(minutes / 1440) % 7);
        else if (s == "GET_CLOCK_HOURS") put(r, static_cast<int>(minutes / 60) % 24);
        else if (s == "GET_CLOCK_MINUTES") put(r, static_cast<int>(minutes) % 60);
        else if (s == "GET_CLOCK_YEAR") put(r, 2026);
        else if (s == "SET_CLOCK_TIME") minutes = std::floor(minutes / 1440) * 1440 + n(c, 0) * 60 + n(c, 1);
        else if (s == "GET_GAME_TIMER") put(r, static_cast<int>(now));
        else if (s == "IS_PED_ON_FOOT" || s == "IS_PED_HUMAN" || s == "HAS_COLLISION_LOADED_AROUND_ENTITY") put(r, 1);
        else if (s == "GET_PLAYER_WANTED_LEVEL") put(r, wanted);
        else if (s == "SET_PLAYER_WANTED_LEVEL") wanted = n(c, 2);
        else if (s == "CLEAR_PLAYER_WANTED_LEVEL") wanted = 0;
        else if (s == "GET_VEHICLE_ENGINE_HEALTH" || s == "GET_VEHICLE_BODY_HEALTH" || s == "GET_PED_TO_PLAYER_WEAPON_DAMAGE_MODIFIER_F51D") put(r, 1.0f);
        else if (s == "GET_PED_ACCURACY") put(r, 40);
        return answer;
    }
    void notify(const std::string& t) override { if (verbose) printf("      note  %s\n", t.c_str()); }
    void log(const std::string& t) override { if (verbose) printf("      log   %s\n", t.c_str()); if (t.find("error") != std::string::npos) errors.push_back(t); }
    std::vector<std::string> errors;
    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 0x6A3D81F5C27Bull; }
    bool imperialUnits() override { return imperial; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    int made = 0;
    // Anybody of the street can be taken over and is given back; the player (1) never.
    std::string adopt(Entity e) override { return !e.valid() ? "gone" : e.a == 1 ? "you" : ""; }
    bool giveBack(Entity e, bool) override { return e.valid(); }
    Entity create(uint64_t, lh::ModelKind kind, Vector3, float) override {  // vehicles above 200, all others above 20
        if (slow) now += 600;  // as long as the game takes for it (measured 2026-12-25: 0.4 to 0.6 s)
        Entity e{};
        e.a = e.b = (kind == lh::VEHICLE ? 200u : 20u) + ++made;
        return e;
    }
    std::map<uint32_t, int> asked;  // ticket -> how often it was looked for: there at the second look
    uint32_t askObject(uint64_t, Vector3, std::string*) override { return asked[static_cast<uint32_t>(++made)] = 0, static_cast<uint32_t>(made); }
    int askedObject(uint32_t ticket, Entity* out) override {
        const auto it = asked.find(ticket);
        if (it == asked.end()) return 3;
        if (!it->second++) return 1;
        asked.erase(it);
        return *out = create(0, lh::OBJECT, {}, 0.f), 2;
    }
    void forgetObject(uint32_t ticket) override { asked.erase(ticket); }
    lh::Model modelOf(uint64_t key) override { return key ? lh::Model{key, "Test model", lh::VEHICLE} : lh::Model{}; }
    lh::Model modelNamed(const std::string&) override { return modelOf(0xC7E4936B5A1D08F2ull); }
    lh::FittedParts partsOn(Entity) override { return {{11, 22}, true}; }
    bool setPart(Entity, uint32_t, bool) override { return true; }  // every part can be put on and taken off
    std::map<int, Vector3> markers;
    int nextMarker = 100;
    int markerMake(Vector3 pos, uint32_t, Entity) override { return markers[++nextMarker] = pos, nextMarker; }
    bool markerTo(int id, Vector3 pos) override { return markers.count(id) ? (markers[id] = pos, true) : false; }
    bool markerGone(int id) override { return markers.erase(id) != 0; }
    bool markerLook(int, Look, uint32_t) override { return true; }
    bool markerSize(int, float) override { return true; }
    bool mapPlaces(const std::string&, const std::vector<MapPlace>&) override { return true; }
    bool holdLights(const std::vector<HeldLight>&, int, uint32_t* frames, uint32_t*) override { return *frames = 1, true; }
    bool holdCamera(const CameraWish& w, int, CameraNow* seen, std::string*) override { return *seen = {w.at, w.pitch, w.yaw, w.lens, 0.f, 0.f, true}, true; }
    // A ride by the world's own time; the mod's clock is a made-up one, so the ride goes by it as well.
    vinco::film::Path way;
    bool rides = false;
    uint64_t rodeFrom = 0;
    bool playCamera(const std::string&, const RideWish* wish, int, RideNow* seen, std::string* why) override {
        if (!wish && !rides) return *why = "no ride runs", false;
        if (wish) {
            if (*why = vinco::film::wrong(wish->ride, at, kRideReach); !why->empty()) return false;
            way.set(wish->ride), rides = true, rodeFrom = ticks() + static_cast<uint64_t>(wish->wait) - static_cast<uint64_t>(way.msOf(static_cast<size_t>(wish->from)));
        }
        const double ms = std::clamp(static_cast<double>(static_cast<int64_t>(ticks() - rodeFrom)), 0.0, way.ms());
        const vinco::film::Shot s = way.at(ms);
        return *seen = {s.at, s.pitch, s.yaw, s.lens, static_cast<int>(ms), static_cast<int>(way.ms()), true, ms >= way.ms()}, true;
    }
    void cameraBack(const std::string&) override { rides = false; }
    bool ray(Vector3 from, Vector3 to, Entity, int, RayHit* o) override {  // a floor at the player's feet, and nothing else
        const float floor = at.z - 1.f;
        if (!(from.z > floor && to.z < floor)) return false;
        const float share = (from.z - floor) / (from.z - to.z), x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
        return *o = {Vector3{from.x + x * share, from.y + y * share, floor}, Vector3{0.f, 0.f, 1.f}, {}, share * std::sqrt(x * x + y * y + z * z)}, true;
    }
    bool modelSize(uint64_t, Vector3* low, Vector3* high) override { return *low = Vector3{-0.5f, -0.5f, 0.f}, *high = Vector3{0.5f, 0.5f, 1.f}, true; }
    bool arm(Entity, uint32_t) override { return true; }
    bool phoneApp(vhphone::App) override { return true; }
    bool screenAdd(vhscreen::Def) override { return true; }
    int64_t cash() override { return 100; }
    int64_t bank() override { return 500; }
    int mission() override { return 0; }
    bool outfit(Entity, Outfit* o) override { return *o = {3, 2, 0.5f, false, false, ""}, true; }
    bool wears(Entity, std::vector<uint32_t>* o) override { return *o = {0x11}, true; }
    bool goods(const std::string& group, std::vector<Good>* out, std::string* why) override { return vinco::goods::forMods(group, out, why); }
    std::string weatherName(uint32_t hash) override { return vinco::weather::wordsOf(hash); }
    bool runRow(const std::string&, const std::string&, int, int value, int* state, std::string*) override { return *state = value > 0, true; }
    bool widgetLook(const std::string&, int* s, int* o, int* d) override { return *s = 2, *o = 2, *d = 0, true; }
};
std::string whole(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string();
}
void write(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }

bool within(const fs::path& inner, const fs::path& outer) {  // the same folder, or somewhere below it
    std::error_code ec;
    for (fs::path p = inner; !p.empty(); p = p.parent_path()) {
        if (fs::equivalent(p, outer, ec)) return true;
        if (p == p.parent_path()) break;
    }
    return false;
}
// The work folder, for this run alone: <work>/modtest.txt stays open until the program ends, so a second one cannot use it at the same time.
// Leftovers of an earlier run go, or its mods and files would count in this one. nullptr, or what is wrong.
const char* takeWork(const fs::path& from, const fs::path& work, bool keep) {
    std::error_code ec;
    const fs::path scripts = work / "scripts", mark = work / "modtest.txt";
    if (within(work, from) || within(from, scripts)) return "lies in the folder of the mods, or they lie in it: take another one";
    if (keep) return fs::create_directories(scripts, ec), fs::is_directory(scripts, ec) ? nullptr : "cannot be written";
    if (!fs::exists(mark, ec) && fs::exists(scripts, ec) && !fs::is_empty(scripts, ec)) return "has a folder scripts that modtest did not make: take an empty one";
    fs::create_directories(work, ec);
    HANDLE held = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 20 && held == INVALID_HANDLE_VALUE; ++i) {  // a virus scanner looks at a new file for a moment
        if (i) Sleep(100);
        held = CreateFileW(mark.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);  // closed by the end of the program
        if (held == INVALID_HANDLE_VALUE && GetLastError() != ERROR_SHARING_VIOLATION) break;
    }
    if (held == INVALID_HANDLE_VALUE) return "is in use by another modtest, or cannot be written";
    static const char kSays[] = "modtest made the folder scripts beside this file, and empties it at each start.\r\n";
    DWORD done = 0;
    WriteFile(held, kSays, sizeof kSays - 1, &done, nullptr);
    for (int i = 0; i < 20; ++i) {
        if (i) Sleep(100);
        fs::remove_all(scripts, ec);
        if (!fs::exists(scripts, ec)) break;
        if (i == 19) return "cannot be emptied: another program holds a file in it";
    }
    fs::create_directories(scripts, ec);
    return fs::is_directory(scripts, ec) ? nullptr : "cannot be written";
}

// The bookings of the mods wait for each other (menu/money_queue.h).
const char* moneyQueue() {
    vhqueue::Queue q;
    int64_t wallet = 1000;
    uint64_t freeAt = 0;
    auto book = [&](uint64_t now) { return [&, now](int64_t a) { if (now < freeAt) return 0; if (wallet + a < 0) return -1; wallet += a; freeAt = now + 4000; return 1; }; };
    if (!q.add(500, wallet, 0).empty() || !q.add(-1400, wallet, 0).empty()) return "two bookings wait";
    if (q.add(-200, wallet, 0).empty() || q.list.size() != 2) return "what is spoken for cannot be spent twice";
    if (q.tick(0, book(0)) || wallet != 1500) return "the first is made";
    if (q.tick(3000, book(3000)) || wallet != 1500) return "the second waits";
    if (q.tick(4000, book(4000)) || wallet != 100 || !q.list.empty()) return "and follows";
    if (!q.add(-100, wallet, 5000).empty()) return "all of it";
    wallet = 50;
    if (q.tick(9000, book(9000)) != -100 || wallet != 50 || !q.list.empty()) return "no money any more: given up and told";
    for (int i = 0; i < 8; ++i) if (!q.add(1, wallet, 10000).empty()) return "eight wait";
    if (q.add(1, wallet, 10000).empty()) return "a ninth does not";
    auto never = [](int64_t) { return 0; };
    if (q.tick(29000, never) || q.list.size() != 8) return "patience for 20 s";
    if (q.tick(30000, never) != 1 || q.list.size() != 7) return "then given up";
    if (!vhqueue::Queue{}.add(5, 19999, 0).empty() || vhqueue::Queue{}.add(5, 20000, 0).empty()) return "a full wallet";
    return nullptr;
}
}  // namespace

#ifndef ONLY_THE_WORLD  // tests/lifecycletest.cpp takes the pretend world from here
int main(int argc, char** argv) {
    if (const char* wrong = moneyQueue()) return printf("modtest: FAIL - money queue: %s\n", wrong), 1;
    if (argc < 3) return printf("modtest <mods-builtin/scripts> <work folder> [only] [-v]\n"), 2;
    std::string only;
    vhround::ModAsk wanted;
    bool verbose = false, imperial = false, slow = false, keep = false;
    int shortest = 50, longest = 50;
    for (int i = 3; i < argc; ++i) {
        const std::string word = argv[i];
        if (word == "-v") verbose = true;
        else if (word == "-imperial") imperial = true;
        else if (word == "-slow") slow = true;
        else if (word == "-keep") keep = true;
        else if (word == "-case" && i + 1 < argc) wanted.cases.push_back(argv[++i]);
        else if (word == "-frame" && i + 1 < argc) {
            const int got = sscanf_s(argv[++i], "%d-%d", &shortest, &longest);
            if (got == 1) longest = shortest;
            if (got < 1 || shortest < 5 || longest < shortest || longest > 1000) return printf("modtest: -frame 5 to 1000, or from-to\n"), 2;
        }
        else only = word;
    }
    SetConsoleOutputCP(CP_UTF8);
    vinco::sample::Game sample;  // vh.goods gives the made-up goods of sample_goods.h
    sample.use();
    for (uint64_t ms = 0; ms < 60000 && !vinco::goods::list(); ms += 100) vinco::goods::tick(ms);
    if (!vinco::goods::list()) return printf("modtest: FAIL - the made-up list of goods was not read\n"), 1;
    const fs::path from = fs::absolute(argv[1]), base = fs::absolute(argv[2]), work = base / "scripts";
    if (const char* wrong = takeWork(from, base, keep)) return printf("modtest: FAIL - the work folder %s %s\n", base.u8string().c_str(), wrong), 2;
    struct One { std::string folder, part; };
    std::vector<One> all;  // what lies in the folder that is tested, whatever else is in the work folder
    std::error_code ec;
    for (fs::directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path& dir = it->path();
        const std::string folder = dir.filename().u8string();
        const fs::path to = work / dir.filename();
        if (!it->is_directory() || folder[0] == '.') continue;  // the host leaves folders with a dot in front out, too
        const bool packed = !fs::exists(dir / "main.lua") && fs::exists(dir / "mod" / "main.lua");
        std::error_code failed;
        fs::copy(packed ? dir / "mod" : dir, to, fs::copy_options::recursive | fs::copy_options::overwrite_existing, failed);
        if (failed) return printf("modtest: %s could not be copied: %s\n", folder.c_str(), failed.message().c_str()), 2;
        all.push_back({folder, ""});
        if (std::error_code none; fs::is_directory(to / "parts", none))  // a bundle: Better Life, or one made with vh.bundle
            for (const auto& p : fs::directory_iterator(to / "parts")) if (fs::exists(p.path() / "main.lua")) all.push_back({folder, p.path().filename().u8string()});
    }
    if (ec) return printf("modtest: the mods could not be copied: %s\n", ec.message().c_str()), 2;
    const auto nameOf = [](const One& m) { return m.part.empty() ? m.folder : m.part; };
    if (std::none_of(all.begin(), all.end(), [&](const One& m) { return only.empty() || nameOf(m) == only; })) {  // a mistyped name has passed nothing
        std::string there;
        for (const One& m : all) there += (there.empty() ? "" : ", ") + nameOf(m);
        if (all.empty()) printf("modtest: FAIL - no mod in %s: each is a folder with a main.lua or mod/main.lua\n", from.u8string().c_str());
        else printf("modtest: FAIL - no mod or part is called \"%s\". There are: %s\n", only.c_str(), there.c_str());
        return 1;
    }
    int n[4] = {}, tests = 0, total = 0;
    static const char* const kSay[] = {"pass", "FAIL", "look", "skip"};
    for (const One& m : all) {
        const std::string name = nameOf(m);
        if (!only.empty() && name != only) continue;
        const fs::path dir = work / fs::u8path(m.folder), code = m.part.empty() ? dir : dir / "parts" / fs::u8path(m.part);
        std::string test = whole(code / "test.lua");
        if (test.empty()) { printf("FAIL %s: no test.lua beside its main.lua (docs/mod-tests.md)\n", name.c_str()), ++n[1]; }
        // Where the rounds ask the cases of a mod in several questions, each of them has a time of its own: the menu starts them one by one.
        std::vector<vhround::ModAsk> asks;
        for (const auto& q : vhround::readList(whole(work / "probe" / "rounds.txt")))
            if (const auto a = vhround::modAsk(q.who); a.id == name) asks.push_back(a);
        const auto questionOf = [&](const std::string& what) {
            for (size_t i = 0; i < asks.size(); ++i) {
                const bool named = std::any_of(asks[i].cases.begin(), asks[i].cases.end(), [&](const std::string& c) { return what.rfind(c, 0) == 0; });
                if (named != asks[i].without) return static_cast<int>(i);
            }
            return -1;                             // in no question, or before the first case
        };
        std::map<int, int> spent;                  // ms by question
        test = vhround::only(wanted) + test;
        World w;
        w.verbose = verbose, w.imperial = imperial, w.slow = slow;
        lh::Host host(w);
        const std::string mark = m.folder == "better-life" ? "on." : "on:";  // the switches of the parts: only the one under test is on
        std::string parts;
        for (const One& x : all)
            if (x.folder == m.folder && !x.part.empty()) parts += (parts.empty() ? "\"" : ",\"") + mark + x.part + "\":" + (x.part == m.part ? "true" : "false");
        write(dir / "store.json", "{" + (m.folder == "better-life" ? parts : std::string()) + "}");
        write(dir / "settings.json", "{" + (m.folder == "better-life" ? std::string() : parts) + "}");
        std::map<std::string, bool> on;
        for (const One& x : all) on[x.folder] = x.folder == m.folder;
        host.setChoices(on);
        host.loadAll(work.wstring());
        size_t at = SIZE_MAX;
        for (size_t i = 0; i < host.mods().size(); ++i) if (host.mods()[i]->folder == m.folder) at = i;
        unsigned dice = 7;
        auto run = [&](int ms) {
            for (int t = 0; t < ms;) {
                dice = dice * 1103515245u + 12345u;  // uneven, and the same in every run
                const int frame = shortest + static_cast<int>((dice >> 16) % static_cast<unsigned>(longest - shortest + 1));
                t += frame, w.now += frame, w.minutes += frame / 2000.0, host.frame(false);
            }
        };
        auto bad = [&](const std::string& what) { printf("FAIL %s: %s\n", name.c_str(), what.c_str()), ++n[1]; };
        if (at == SIZE_MAX || !host.mods()[at]->on) { bad("does not start: " + (at == SIZE_MAX ? std::string("not found") : host.mods()[at]->error)); continue; }
        run(1500);
        std::string why;
        host.tap.rehearsal = true;
        if (!host.testStart(at, m.part.empty() ? "@" + m.folder + "/main.lua" : "=" + m.part, name, test, m.part, &why)) { bad(why); continue; }
        ++tests;
        int guard = 0;
        const uint64_t began = w.now;
        uint64_t since = w.now;
        std::string current;
        const auto book = [&] { spent[current.empty() ? -1 : questionOf(current)] += static_cast<int>(w.now - since), since = w.now; };
        while (host.tap.busy && host.mods()[at]->on && ++guard < 200000 && w.now - began < 2000000) {
            run(1);
            host.tap.shot.clear();
            if (host.tap.tap.key) host.tap.tap.key = 0, host.tap.tap.pressed = true;
            for (const auto& l : host.tap.log) {
                if (l.kind == "case") book(), current = l.text;
                if (verbose) printf("      %-7s %s\n", l.kind.c_str(), l.text.c_str());
            }
            host.tap.log.clear();
            for (const auto& s : host.tap.said) {
                ++n[s.verdict];
                if (s.verdict != 0 || verbose || !only.empty()) printf("%s %s%s%s\n", kSay[s.verdict], s.name.c_str(), s.detail.empty() ? "" : " - ", s.detail.c_str());
            }
            host.tap.said.clear();
        }
        for (const auto& s : host.tap.said) ++n[s.verdict], printf("%s %s - %s\n", kSay[s.verdict], s.name.c_str(), s.detail.c_str());
        if (!host.mods()[at]->on) bad("went off in the middle of its test: " + host.mods()[at]->error);
        else if (host.tap.busy) bad("its test did not come to an end");
        // in the game the same test takes this long: the menu ends one after 400 s, and the player waits for all of them
        const int seconds = static_cast<int>((w.now - began) / 1000);
        total += seconds;
        book();
        if (asks.size() < 2) { if (seconds > 300) bad("its test takes " + std::to_string(seconds) + " s in the game, 300 at most"); }
        else for (const auto& [i, ms] : spent)
            if (ms > 300000) bad("question " + (i < 0 ? std::string("(none)") : (asks[i].without ? "all but " : "") + asks[i].cases.front()) + " takes " + std::to_string(ms / 1000) + " s in the game, 300 at most");
        if (verbose) w.cells.print();
        if (verbose || !only.empty()) printf("time %s: %d s in the game\n", name.c_str(), seconds);
        if (asks.size() > 1 && (verbose || !only.empty()))
            for (const auto& [i, ms] : spent) printf("time   question %s: %d s\n", i < 0 ? "(none)" : ((asks[i].without ? "all but " : "") + asks[i].cases.front()).c_str(), ms / 1000);
        for (size_t i = 0; i < w.errors.size() && i < 3; ++i) bad("in the log: " + w.errors[i]);
        host.setOn(at, false);
    }
    printf("modtest: %s - %d mods and parts, %d pass, %d fail, %d to look at, %d only in the game, %d min in the game\n", n[1] ? "FAIL" : "PASS", tests, n[0], n[1], n[2], n[3], total / 60);
    return n[1] ? 1 : 0;
}
#endif
