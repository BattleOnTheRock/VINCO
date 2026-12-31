// What the game shows and its own notices, on a made-up image of the game.
//  - menu/forward/M3.state.h: which part of the display is up, what covers the world, a car's mass, a page near the game.
//  - menu/hud.inc, the real file: functions of ours stand where the game has its own (support/stand_in.h, the bytes come from the table);
//    then the order of the calls, every number in the message, the lock after a fault, and the menu's notification in place of the box.
//  - With VINCO_GAME_EXE (the user's own game file, only read): the addresses and first bytes of hud.inc against that file.
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "../menu/forward/M3.state.h"
#include "../menu/game/image.h"
#include "../menu/parts_read.h"
#include "../sdk/vinco/invoke.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "support/stand_in.h"

namespace {
VincoHook g_table;
std::vector<std::string> g_log, g_notes, g_calls;
std::string g_from, g_to;  // one text that the languages know
bool g_knownBuild = true;
void logLine(const char* s) { g_log.push_back(s); }
void notify(const std::string& s) { g_notes.push_back(s); }
namespace vhlang { std::string tr(const std::string& s) { return !g_from.empty() && s == g_from ? g_to : s; } }
namespace vhcompat { bool known() { return g_knownBuild; } }
}  // namespace
namespace {
#include "../menu/hud.inc"

constexpr uint32_t kImageSize = 0xB06D000;  // as the game's
struct Image {
    uint8_t* at = nullptr;
    Image() {
        at = static_cast<uint8_t*>(VirtualAlloc(nullptr, kImageSize, MEM_RESERVE, PAGE_NOACCESS));
        g_table.gameBase = at, g_table.gameSize = at ? kImageSize : 0;
        vinco::image::startAnew();
    }
    ~Image() {
        g_table.gameBase = nullptr, g_table.gameSize = 0;
        vinco::image::startAnew();
        if (at) vtest::nobodyIn(at, kImageSize), VirtualFree(at, 0, MEM_RELEASE);
    }
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    uint64_t base() const { return reinterpret_cast<uint64_t>(at); }
    template <class T>
    void put(uint32_t rva, T v) {
        VirtualAlloc(at + rva, sizeof v, MEM_COMMIT, PAGE_READWRITE);  // nothing in here may run: that is how the stand-ins are reached
        std::memcpy(at + rva, &v, sizeof v);
    }
    uint32_t hex(uint32_t rva, const char* bytes) {  // the place behind them
        for (; *bytes; bytes += *bytes == ' ' ? 1 : 2)
            if (*bytes != ' ') put(rva++, static_cast<uint8_t>(std::strtoul(std::string(bytes, 2).c_str(), nullptr, 16)));
        return rva;
    }
    void leads(uint32_t distanceAt, uint32_t to) { put(distanceAt, static_cast<int32_t>(static_cast<int64_t>(to) - distanceAt - 4)); }
};

// ---- What the game shows --------------------------------------------------------------------------------------------------------------
struct Display {  // its manager with a few parts
    static constexpr uint32_t kManager = 0x100000, kList = 0x101000, kParts = 0x120000, kKind = 0x140000;
    Image& game;
    uint16_t count = 0;
    explicit Display(Image& g) : game(g) {
        game.put(vhstate::kHudMgr, game.base() + kManager), game.put(kManager + 0x20, game.base() + kList), game.put(kManager + 0x28, count);
        game.put(kKind + 0x28, game.base() + vhstate::kHudStdStateVfn);
        game.put(kList, uint8_t{0}), game.put(kList + 0x10000 - 1, uint8_t{0});
    }
    uint32_t add(uint32_t hash, uint8_t state, uint32_t bits) {
        const uint32_t part = kParts + count * 0x40u;
        game.put(kList + count * 16u, hash), game.put(kList + count * 16u + 8, game.base() + part);
        game.put(part, game.base() + kKind), game.put(part + 0x3A, state), game.put(part + 0x34, bits), game.put(part + 0x38, uint16_t{0});
        game.put(kManager + 0x28, ++count);
        return part;
    }
    int shown(uint32_t hash) const { return vhstate::partShown(vinco::image::copyOut, game.base(), hash); }
};
void parts() {
    Image g;
    check("part: no manager yet", vhstate::partShown(vinco::image::copyOut, g.base(), 5) == -1);
    Display d(g);
    check("part: an empty list", d.shown(5) == -1);
    const uint32_t up = d.add(10, 2, 0);
    check("part: a list of one", d.shown(10) == 1 && d.shown(5) == -1);
    d.add(20, 2, 1), d.add(30, 2, 3), d.add(40, 1, 0), d.add(50, 3, 2);
    check("part: active and not hidden", d.shown(10) == 1);
    check("part: hidden", d.shown(20) == 0);
    check("part: hidden, but wanted all the same", d.shown(30) == 1);
    check("part: not active", d.shown(40) == 0 && d.shown(50) == 0);
    check("part: there is none", d.shown(60) == -1);
    g.put(up + 0x38, uint16_t{1});
    check("part: active, but busy", d.shown(10) == 0);
    g.put(up + 0x38, uint16_t{0});
    for (uint32_t h = 1000; d.count < 300; ++h) d.add(h, 2, 0);
    d.add(7, 2, 0);  // at the end, out of order: the list is being changed
    std::vector<uint32_t> all;
    check("parts: every one that is up, in the order of the list", vhstate::partsShown(vinco::image::copyOut, g.base(), all) && all.size() == 298 && all[0] == 10 && all[1] == 30 && all.back() == 7, std::to_string(all.size()));
    check("part: far behind in the list, and out of order", d.shown(7) == 1 && d.shown(1063) == 1 && d.shown(1064) == 1);
    g.put(Display::kKind + 0x28, g.base() + 0x1234);
    check("part: another kind of part", d.shown(10) == -1);
    std::vector<uint32_t> up_;
    check("parts: none of another kind", vhstate::partsShown(vinco::image::copyOut, g.base(), up_) && up_.empty());
    g.put(Display::kKind + 0x28, g.base() + vhstate::kHudStdStateVfn), g.put(Display::kList + 8, uint64_t{0x999000000000});
    check("part: a pointer to nowhere", d.shown(10) == -1 && d.shown(20) == 0);
    g.put(Display::kList + 8, g.base() + up);
    for (uint32_t i = d.count; i < 4097; ++i) g.put(Display::kList + i * 16, 0x5000 + i), g.put(Display::kList + i * 16 + 8, g.base() + up);
    g.put(Display::kManager + 0x28, uint16_t{4096});
    check("part: 4,096 entries, all of them are looked at", d.shown(10) == 1 && d.shown(0x5000 + 4095) == 1);
    check("part: 4,096 entries, not one more", d.shown(0x5000 + 4096) == -1);
    g.put(Display::kManager + 0x28, uint16_t{4097});
    check("part: 4,097 entries are no list", d.shown(10) == -1 && d.shown(0x5000 + 4096) == -1);
    g.put(Display::kManager + 0x28, d.count), g.put(Display::kManager + 0x20, uint64_t{0});
    check("part: no list", d.shown(10) == -1);
    check("parts: no list, so it cannot tell", !vhstate::partsShown(vinco::image::copyOut, g.base(), all) && all.empty());
}
void names() {
    const auto joaat = [](const char* s) {
        uint32_t h = 0;
        for (; *s; ++s) h += static_cast<uint8_t>(*s), h += h << 10, h ^= h >> 6;
        return h += h << 3, h ^= h >> 11, h += h << 15;
    };
    for (const auto& p : vhstate::kPartNames) {
        check("names: the hash of the word", joaat(p.name) == p.hash, p.name);
        check("names: there and back", vhstate::partHash(p.name) == p.hash && vhstate::partName(p.hash) == p.name, p.name);
    }
    check("names: one without a word", vhstate::partName(0x04802F75) == "0x04802F75" && vhstate::partHash("0x04802F75") == 0x04802F75);
    check("names: no part", !vhstate::partHash("") && !vhstate::partHash("shop") && !vhstate::partHash("0x4802F75") && !vhstate::partHash("0x04802F7G"));
}
void covers() {
    Image g;
    const auto word = [&] { const char* const s = vhstate::coveredBy(vinco::image::copyOut, g.base()); return std::string(s ? s : "-"); };
    check("covers: a player that cannot be read is none", word() == "no player yet");
    g.put(vhstate::kLocalPlayer, uint64_t{0});
    check("covers: no player", word() == "no player yet");
    g.put(vhstate::kLocalPlayer, g.base());
    check("covers: nothing, though most of it cannot be read", word() == "-", word());
    for (const uint32_t at : {vhstate::kUiFrontend, vhstate::kUserPause, vhstate::kMenuPause, vhstate::kSysPause}) g.put(at, uint8_t{0});
    g.put(vhstate::kExtraPause, uint32_t{0}), g.put(vhstate::kModalMgr, uint64_t{0});
    check("covers: nothing", word() == "-");
    Display d(g);
    g.put(vhstate::kModalMgr, g.base() + 0x200000), g.put(0x200014, uint32_t{0});
    check("covers: a manager of boxes without a box", word() == "-");
    // from the last line to the first: each new one goes before those that are on already
    g.put(0x200014, uint32_t{1});
    check("covers: a message box", word() == "message box");
    g.put(vhstate::kExtraPause, uint32_t{0x10000});
    check("covers: the fourth pause, all four bytes of it", word() == "paused");
    d.add(vhstate::kHudShopMenu, 2, 0);
    check("covers: a shop's menu", word() == "shop menu");
    const uint32_t menu = d.add(vhstate::kHudPauseMenu, 2, 0);
    check("covers: the pause menu as a part of the display", word() == "pause menu");
    g.put(vhstate::kLocalPlayer, uint64_t{0});
    check("covers: no player goes before the parts", word() == "no player yet");
    g.put(vhstate::kSysPause, uint8_t{1});
    check("covers: the system's pause", word() == "system pause");
    g.put(vhstate::kMenuPause, uint8_t{1});
    check("covers: the pause menu's pause", word() == "pause menu");
    g.put(vhstate::kUserPause, uint8_t{0x80});
    check("covers: the player's pause", word() == "paused");
    g.put(vhstate::kUiFrontend, uint8_t{1});
    check("covers: the front end first of all", word() == "front end");
    for (const uint32_t at : {vhstate::kUiFrontend, vhstate::kUserPause, vhstate::kMenuPause, vhstate::kSysPause}) g.put(at, uint8_t{0});
    g.put(vhstate::kLocalPlayer, g.base()), g.put(menu + 0x3A, uint8_t{1});
    check("covers: a pause menu that is closing is none", word() == "shop menu");
}
// What vhgs::gamePhases() asks in one frame (menu/parts_read.h): ten parts, then what covers the world. The same answers as asking one by
// one, with one walk through the game's list in place of twelve.
void readOnce() {
    Image g;
    g.put(vhstate::kLocalPlayer, g.base());
    for (const uint32_t at : {vhstate::kUiFrontend, vhstate::kUserPause, vhstate::kMenuPause, vhstate::kSysPause}) g.put(at, uint8_t{0});
    g.put(vhstate::kExtraPause, uint32_t{0}), g.put(vhstate::kModalMgr, uint64_t{0});
    Display d(g);
    const uint32_t asked[] = {vhstate::kHudPauseMenu, 0x8646B488u, 0x72417E17u, 0xD18A333Eu, 0x40F57733u, 0x89979773u, 0xA053BDA2u, vhstate::kHudShopMenu, 0x81B00DFBu, 0x2C790E9Cu};
    for (uint32_t h = 1000; d.count < 290; ++h) d.add(h, 2, 0);  // the other parts of the display, all of them up
    std::map<uint32_t, uint32_t> at;
    for (const uint32_t h : asked) at[h] = d.add(h, 1, 0);  // the player plays: none of the ten is up; 300 entries are five pieces of the list
    int reads = 0;
    const auto counted = [&](uint64_t address, void* out, std::size_t bytes) { return ++reads, vinco::image::copyOut(address, out, bytes); };
    struct Frame { std::vector<int> parts; std::string word; int reads = 0; };
    const auto oneByOne = [&] {  // as it was
        Frame f;
        reads = 0;
        for (const uint32_t h : asked) f.parts.push_back(vhstate::partShown(counted, g.base(), h));
        const char* const s = vhstate::coveredBy(counted, g.base());
        return f.word = s ? s : "-", f.reads = reads, f;
    };
    vhstate::PartsRead once(counted);
    const auto readOnce = [&] {
        Frame f;
        reads = 0, once.again(g.base());
        for (const uint32_t h : asked) f.parts.push_back(once.shown(h));
        const char* const s = once.coveredBy();
        return f.word = s ? s : "-", f.reads = reads, f;
    };
    const auto same = [](const Frame& a, const Frame& b) { return a.parts == b.parts && a.word == b.word; };
    const auto both = [](const Frame& a, const Frame& b) { return std::to_string(a.reads) + " reads one by one, " + std::to_string(b.reads) + " with the list read once, " + a.word + " / " + b.word; };
    Frame old = oneByOne(), now = readOnce();
    check("read once: the player plays, the same answers", same(old, now) && now.word == "-" && now.parts == std::vector<int>(10, 0), both(old, now));
    // one by one: twelve walks (manager, list, five pieces, the part's two) and the seven places of the cover; once: one walk, ten parts
    check("read once: 115 reads of the game's memory became 34", old.reads == 12 * (2 + 5 + 2) + 7 && now.reads == 2 + 5 + 10 * 2 + 7, both(old, now));
    g.put(at[0x8646B488u] + 0x3A, uint8_t{2}), g.put(at[vhstate::kHudShopMenu] + 0x3A, uint8_t{2});
    old = oneByOne(), now = readOnce();
    check("read once: the map and a shop are up", same(old, now) && now.word == "shop menu" && now.parts[1] == 1 && now.parts[7] == 1 && now.parts[0] == 0, both(old, now));
    g.put(at[vhstate::kHudPauseMenu] + 0x3A, uint8_t{2});
    check("read once: within one frame the answer stays", once.shown(vhstate::kHudPauseMenu) == 0);
    old = oneByOne(), now = readOnce();
    check("read once: the next frame sees the pause menu", same(old, now) && now.word == "pause menu" && now.parts[0] == 1, both(old, now));
    check("read once: a part that is not in the list", once.shown(60) == -1 && vhstate::partShown(counted, g.base(), 60) == -1);
    g.put(Display::kList + 290 * 16 + 8, uint64_t{0x999000000000});  // the pause menu's part
    old = oneByOne(), now = readOnce();
    check("read once: a part that leads nowhere cannot be told, the others can", same(old, now) && now.parts[0] == -1 && now.parts[1] == 1 && now.word == "shop menu", both(old, now));
    g.put(Display::kList + 290 * 16 + 8, g.base() + at[vhstate::kHudPauseMenu]);
    g.put(Display::kManager + 0x20, uint64_t{0});
    old = oneByOne(), now = readOnce();
    check("read once: no list, nothing can be told", same(old, now) && now.parts == std::vector<int>(10, -1) && now.word == "-" && now.reads < old.reads, both(old, now));
    Image none;
    once.again(none.base());
    check("read once: no game yet", once.shown(vhstate::kHudPauseMenu) == -1 && std::string(once.coveredBy() ? once.coveredBy() : "-") == "no player yet");
}

// ---- A car's mass ---------------------------------------------------------------------------------------------------------------------
struct Car { uint8_t *object = nullptr, *part = nullptr; bool has = true; int asked = 0; } g_car;
void mass() {
    alignas(16) uint8_t object[0x100] = {}, part[0x40] = {}, body[0x40] = {}, physics[0x240] = {};
    const auto put = [](uint8_t* at, auto v) { std::memcpy(at, &v, sizeof v); };
    const auto weigh = [&](float m, float inverse) {
        put(physics + 0x22C, m), put(physics + 0x23C, inverse);
        const int vehicle = 1;
        return vhstate::massOf(&vehicle, +[](const int*) -> uint8_t* { return g_car.object; }, +[](uint32_t id) { return ++g_car.asked, g_car.has && (id == 77 || !id); },
                               +[](uint32_t id) -> uint8_t* { return ++g_car.asked, id == 77 || !id ? g_car.part : nullptr; });  // 0 is a place in the game's table like any other
    };
    g_car = {object, part, true};
    put(object + 0x9C, 77u), put(part + 0x8, static_cast<uint8_t*>(body)), put(body + 0x38, static_cast<uint8_t*>(physics));
    check("mass: a car of 1,600 kg", weigh(1600.f, 1.f / 1600.f) == reinterpret_cast<float*>(physics + 0x22C));
    check("mass: the two numbers do not fit", !weigh(1600.f, 1.f / 1500.f) && !weigh(1600.f, 0.f));
    check("mass: a little rounding is no fault", weigh(1600.f, 1.005f / 1600.f) != nullptr);
    check("mass: the limits", !weigh(1.f, 1.f) && !weigh(1000000.f, 1e-6f) && !weigh(NAN, NAN) && !weigh(-1600.f, -1.f / 1600.f));
    put(object + 0x9C, 0u), g_car.asked = 0;
    check("mass: a vehicle that is being removed has no number, and 0 is not looked up", !weigh(1600.f, 1.f / 1600.f) && !g_car.asked);
    put(object + 0x9C, 77u);
    check("mass: with its number it is there again", weigh(1600.f, 1.f / 1600.f) != nullptr && g_car.asked == 2);
    g_car.has = false;
    check("mass: no such part", !weigh(1600.f, 1.f / 1600.f));
    g_car.has = true, put(body + 0x38, uint64_t{0});
    check("mass: a car that is not in motion yet", !weigh(1600.f, 1.f / 1600.f));
    put(body + 0x38, uint64_t{0x10});
    check("mass: a pointer to nowhere is no crash", !weigh(1600.f, 1.f / 1600.f));
    g_car.object = nullptr;
    check("mass: no car", !weigh(1600.f, 1.f / 1600.f));
}

// ---- A number the game reads from us ----------------------------------------------------------------------------------------------------
void reader() {
    using vhstate::Reader;
    constexpr uint32_t kGetter = 0x500000, kGame = 0x510000, kOurs = 0x520000;
    Image g;
    const auto bytes = [&](uint32_t to) { g.leads(g.hex(kGetter, "C5 FA 10 05"), to), g.hex(kGetter + 8, "C3"); };
    const auto get = [](const uint8_t* f) { int32_t d; return std::memcpy(&d, f + 4, 4), *reinterpret_cast<const float*>(f + 8 + d); };  // as the instruction does
    const auto game = [&] { return get(g.at + kGetter); };
    bool refuse = false;
    const auto lead = [&](uint64_t at, int32_t from, int32_t to) {
        int32_t now;
        std::memcpy(&now, reinterpret_cast<const void*>(at), 4);
        if (refuse || now != from) return false;
        return std::memcpy(reinterpret_cast<void*>(at), &to, 4), true;
    };
    const auto copy = vinco::image::copyOut;
    float* const ours = reinterpret_cast<float*>(g.at + kOurs);
    const uint64_t f = g.base() + kGetter;
    g.put(kGame, 0.8f), g.put(kOurs, -1.f), bytes(kGame);

    Reader r;
    r.follow(copy, 0.f);
    check("reader: nothing before it is led", *ours == -1.f && r.giveBack(copy, lead) == Reader::Back::never);
    check("reader: led to our number, the game's own at first", !r.take(copy, lead, f, ours) && r.leads() && game() == 0.8f && *ours == 0.8f);
    r.follow(copy, 0.5f);
    check("reader: times the factor", game() == 0.4f);
    g.put(kGame, NAN), r.follow(copy, 0.5f);
    check("reader: no number counts as 1", game() == 0.5f);
    g.put(kGame, 0.8f);
    check("reader: given back", r.giveBack(copy, lead) == Reader::Back::done && !r.leads() && (*ours = 9.f, game() == 0.8f));

    // Another program takes the function over while ours is on: a jump at its start, and our instruction kept for itself.
    r.take(copy, lead, f, ours), r.follow(copy, 0.f);
    const float* const kept = ours;  // where the kept instruction reads
    g.hex(kGetter, "E9 11 22 33 44 90 90 90 90");
    check("reader: somebody else's jump stays", r.giveBack(copy, lead) == Reader::Back::elsewhere && !r.leads() && g.at[kGetter] == 0xE9 && g.at[kGetter + 4] == 0x44);
    check("reader: and they read the game's own value at once, not the last factor", *kept == 0.8f, std::to_string(*kept));
    g.put(kGame, 0.3f), r.follow(copy, 1.f);
    check("reader: also when the game changes it later", *kept == 0.3f, std::to_string(*kept));
    check("reader: their code is not led", r.take(copy, lead, f, ours) != nullptr && !r.leads() && g.at[kGetter] == 0xE9);
    bytes(kOurs);  // they go and put back what they found: ours
    r.follow(copy, 1.f);
    check("reader: their going changes nothing", game() == 0.3f);
    check("reader: led again without losing the game's own", !r.take(copy, lead, f, ours) && (r.follow(copy, 0.5f), r.follow(copy, 0.5f), game() == 0.15f), std::to_string(game()));

    refuse = true;
    check("reader: not to be changed back: the game's own value all the same", r.giveBack(copy, lead) == Reader::Back::refused && r.leads() && game() == 0.3f);
    refuse = false;
    check("reader: and later it goes back", r.giveBack(copy, lead) == Reader::Back::done && (*ours = 9.f, game() == 0.3f));

    Reader other;
    check("reader: no room near the game", other.take(copy, lead, f, nullptr) != nullptr);
    refuse = true;
    check("reader: not to be changed", other.take(copy, lead, f, ours) != nullptr && !other.leads() && game() == 0.3f);
    refuse = false;
    g.hex(kGetter + 8, "90");
    check("reader: another function", other.take(copy, lead, f, ours) != nullptr);
}

// ---- A page near the game -------------------------------------------------------------------------------------------------------------
void page() {
    const Image g;
    const uint64_t start = g.base(), end = start + kImageSize;
    const auto fits = [&](const uint8_t* p) {
        const int64_t first = static_cast<int64_t>(reinterpret_cast<uint64_t>(p) - start), last = static_cast<int64_t>(reinterpret_cast<uint64_t>(p) + 0x1000 - end);
        return first >= INT32_MIN && first <= INT32_MAX && last >= INT32_MIN && last <= INT32_MAX && first - static_cast<int64_t>(kImageSize) >= INT32_MIN && reinterpret_cast<uint64_t>(p) % 0x10000 == 0;
    };
    uint8_t* const p = vhstate::pageNear(start, kImageSize);
    if (!check("page: there is one, and all of the game reaches it", p && fits(p))) return;
    const uint8_t answer[] = {0xB8, 42, 0, 0, 0, 0xC3};
    std::memcpy(p, answer, sizeof answer), p[4095] = 1;
    check("page: to write and to run", reinterpret_cast<int (*)()>(p)() == 42);
    VirtualFree(p, 0, MEM_RELEASE);
    check("page: an image of 2 GB has no near memory", !vhstate::pageNear(start, 0x80000000ull));

    // all room within 2 GB is taken away, then one place far away is given back
    std::vector<uint8_t*> taken;
    const uint64_t from = end > 0x80000000ull ? end - 0x80000000ull : 0x10000, to = start + 0x80000000ull;
    for (uint64_t at = from & ~0xFFFFull; at < to;) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<void*>(at), &m, sizeof m)) break;
        const uint64_t next = reinterpret_cast<uint64_t>(m.BaseAddress) + m.RegionSize, first = (std::max(at, reinterpret_cast<uint64_t>(m.BaseAddress)) + 0xFFFF) & ~0xFFFFull;
        if (m.State == MEM_FREE)
            for (uint64_t a = first; a < next && a < to;) {
                const uint64_t bytes = std::min({next - a, uint64_t{0x1000000}, to + 0x10000 - a});
                if (void* const t = VirtualAlloc(reinterpret_cast<void*>(a), bytes, MEM_RESERVE, PAGE_NOACCESS)) taken.push_back(static_cast<uint8_t*>(t));
                a += 0x1000000;
            }
        at = next;
    }
    check("page: no room, no page", vhstate::pageNear(start, kImageSize) == nullptr);
    const auto high = std::find_if(taken.begin(), taken.end(), [&](uint8_t* t) { return reinterpret_cast<uint64_t>(t) > end + 0x20000000ull && fits(t); });
    const auto low = std::find_if(taken.begin(), taken.end(), [&](uint8_t* t) { return reinterpret_cast<uint64_t>(t) + 0x20000000ull < start && fits(t); });
    for (const auto& one : {high, low}) {
        if (one == taken.end()) continue;
        uint8_t* const free = *one;
        MEMORY_BASIC_INFORMATION m{};
        VirtualQuery(free, &m, sizeof m);
        const std::size_t bytes = m.RegionSize;
        VirtualFree(free, 0, MEM_RELEASE);
        uint8_t* const found = vhstate::pageNear(start, kImageSize);
        check("page: the only place left is found", found && found >= free && found < free + 0x1000000 && fits(found),
              std::to_string(static_cast<int64_t>(reinterpret_cast<uint64_t>(free) - start) / 65536) + " " + std::to_string(static_cast<int64_t>(reinterpret_cast<uint64_t>(found) - start) / 65536) + " times 64 KB behind the start");
        if (found) VirtualFree(found, 0, MEM_RELEASE);
        VirtualAlloc(free, bytes, MEM_RESERVE, PAGE_NOACCESS);
    }
    for (uint8_t* t : taken) VirtualFree(t, 0, MEM_RELEASE);
}

// ---- The game's own notices -------------------------------------------------------------------------------------------------------------
namespace stand {  // what the game's functions do here
constexpr uint32_t kLockObject = 0xAAD44E0, kTable = 0x61C9710, kSecondTable = 0x61C97C8;
void* theManager = nullptr;
int held = 0, number = 41;
bool memory = true, faultInText = false;
uint8_t message[0x100];
std::map<const void*, std::string> texts;
uint64_t offset(const void* p) { return static_cast<uint64_t>(static_cast<const uint8_t*>(p) - message); }
void say(const char* what, uint64_t n) {
    char s[60];
    std::snprintf(s, sizeof s, "%s %llX", what, static_cast<unsigned long long>(n));
    g_calls.push_back(s);
}
void crash() { *reinterpret_cast<volatile int*>(uintptr_t{16}) = 1; }
void lock(void* object) { ++held, say("lock", reinterpret_cast<uint64_t>(object) - reinterpret_cast<uint64_t>(g_table.gameBase)); }
void unlock(void* object) { --held, say("unlock", reinterpret_cast<uint64_t>(object) - reinterpret_cast<uint64_t>(g_table.gameBase)); }
void* manager() { return theManager; }
void* allocate(uint64_t bytes) {
    say("allocate", bytes);
    std::memset(message, 0xCC, sizeof message);  // the game does not clean it
    return memory ? message : nullptr;
}
void baseInit(void* m, uint32_t type, void* const* nothing, void* none) { say("base", type), check("hint: the front gets a pointer to nothing and nothing", nothing && !*nothing && !none && m == message); }
void partInit(void* p) { say("part", offset(p)), std::memset(p, 0, 16); }
void setText(void* at, const char* text) {
    if (faultInText) crash();
    say("text", offset(at)), texts[at] = text;
}
void makeTip(void* m) { say("tip", offset(m)), std::memset(m, 0, 0x68); }
void makeToast(void* m) { say("toast", offset(m)), std::memset(m, 0, 0x68); }
int post(void* manager, int type, void* m) { return say("post", static_cast<uint64_t>(type)), check("notice: handed to the manager", manager == g_table.gameBase && m == message), number; }
}  // namespace stand

// What hud.inc needs of the game: our functions under the names of the table, and the instructions that lead to the lock and to the tables.
constexpr uint32_t kUsed[] = {0x0004B40, 0x4D9DAB0, 0x1390610, 0x4F97130, 0x1CA1CD0, 0x23C0400, 0x58B8960, 0x58E5090, 0x0C1B970, 0x237EA50, 0x5A7A130};
constexpr uint32_t kUsedLinks[] = {0x44CD502, 0x23C0425, 0x23C0433};
void functions(Image& g) {
    using vtest::standIn;
    bool all = standIn(g.at, 0x0004B40, &stand::lock) && standIn(g.at, 0x4D9DAB0, &stand::unlock) && standIn(g.at, 0x1390610, &stand::manager) && standIn(g.at, 0x4F97130, &stand::allocate);
    all = all && standIn(g.at, 0x1CA1CD0, &stand::post) && standIn(g.at, 0x58B8960, &stand::baseInit) && standIn(g.at, 0x58E5090, &stand::partInit);
    all = all && standIn(g.at, 0x0C1B970, &stand::setText) && standIn(g.at, 0x237EA50, &stand::makeTip) && standIn(g.at, 0x5A7A130, &stand::makeToast);
    check("notices: every stand-in has its row", all && vtest::putFirstBytes(g.at, 0x23C0400));  // nobody calls the last one
    for (const uint32_t id : kUsedLinks)
        for (std::size_t i = 0; i < vinco::image::kLinkCount; ++i)
            if (const auto& l = vinco::image::kLinks[i].build[0]; vinco::image::kLinks[i].id == id) g.leads(l.rva + l.distanceAt, l.target);
    stand::theManager = g.at;
}
std::string calls() {
    std::string s;
    for (const auto& c : g_calls) s += (s.empty() ? "" : ", ") + c;
    return s;
}
template <class T>
T in(std::size_t at) { T v; std::memcpy(&v, stand::message + at, sizeof v); return v; }
void anew() {
    vinco::image::startAnew(), vhhud::g_state = vhhud::State::notAsked;
    g_log.clear(), g_notes.clear(), g_calls.clear(), stand::texts.clear();
    stand::held = 0, stand::number = 41, stand::memory = true, stand::faultInText = false;
}
std::string lastNote() { return g_notes.empty() ? "" : g_notes.back(); }

void notices() {
    Image g;
    functions(g);
    anew();
    vhhud::Functions f{};
    const char* const missing = vhhud::findFunctions(f);
    if (!check("notices: all functions are found", !missing && vhhud::ready() && g_log.empty(), missing ? missing : "")) return;

    int id = vhhud::hint("Title", "Body", 6.f);
    check("hint: the game's number", id == 41 && g_notes.empty(), lastNote());
    check("hint: the order", calls() == "lock AAD44E0, allocate F8, base 7, part 78, part 88, part 98, part A8, part B8, part C8, part D8, part E8, text 60, text 70, post 7, unlock AAD44E0", calls());
    check("hint: the two tables", in<uint64_t>(0) == g.base() + stand::kTable && in<uint64_t>(0x10) == g.base() + stand::kSecondTable);
    check("hint: the numbers", in<uint32_t>(0x34) == 0xF77A5ECE && in<uint32_t>(0x38) == 0 && in<uint32_t>(0x3C) == 0 && in<uint32_t>(0x40) == 0 && in<uint32_t>(0x48) == 7 && in<float>(0x4C) == 6.f);
    check("hint: the fields of the texts are empty before the texts", in<uint32_t>(0x58) == 0 && in<uint64_t>(0x60) == 0 && in<uint32_t>(0x68) == 0 && in<uint64_t>(0x70) == 0);
    check("hint: the texts", stand::texts[stand::message + 0x60] == "Title" && stand::texts[stand::message + 0x70] == "Body");
    g_calls.clear();
    vhhud::hint("", "Body", 0.f);
    check("hint: without a title its text stays empty", calls().find("text 60") == std::string::npos && calls().find("text 70") != std::string::npos);
    check("hint: not shorter than a second", in<float>(0x4C) == 1.f);
    vhhud::hint("", "Body", 999.f);
    check("hint: not longer than a minute", in<float>(0x4C) == 60.f);
    vhhud::hint("", "Body", NAN);
    check("hint: a time that is no number", in<float>(0x4C) == 1.f);

    g_calls.clear();
    check("tip: number, order", vhhud::notice(4, "Text", 5.f) == 41 && calls() == "lock AAD44E0, allocate 68, tip 0, text 60, post 4, unlock AAD44E0", calls());
    check("tip: the numbers", in<uint32_t>(0x34) == 0xEDE11BCF && in<uint32_t>(0x48) == 4 && in<float>(0x4C) == 5.f && in<uint32_t>(0x38) == 0);
    g_calls.clear();
    check("toast: number, order", vhhud::notice(11, "Text", 5.f) == 41 && calls() == "lock AAD44E0, allocate 68, toast 0, text 60, post B, unlock AAD44E0", calls());
    check("toast: its sort stays as the game made it", in<uint32_t>(0x34) == 0 && in<uint32_t>(0x48) == 11);
    g_calls.clear();
    check("notice: other kinds are nothing", vhhud::notice(7, "Text", 5.f) == 0 && vhhud::notice(0, "Text", 5.f) == 0 && g_calls.empty() && g_notes.empty());
    check("notice: without a text nothing is shown", vhhud::hint("Title", "", 5.f) == 0 && vhhud::notice(4, "", 5.f) == 0 && g_calls.empty() && g_notes.empty());

    const auto shown = [](const std::string& s) { return vhhud::hint("", s, 5.f), stand::texts[stand::message + 0x70]; };
    g_from = "Hello", g_to = "Hallo";
    check("text: in the player's language", shown("Hello") == "Hallo");
    g_from.clear();
    check("text: one line", shown("a\nb\tc") == "a b c");
    check("text: 255 bytes go in whole", shown(std::string(255, 'x')) == std::string(255, 'x'));
    check("text: 256 are cut", shown(std::string(256, 'x')) == std::string(252, 'x') + "...");
    check("text: never inside a letter", shown(std::string(251, 'x') + "\xC3\xA4\xC3\xA4\xC3\xA4") == std::string(251, 'x') + "...");

    check("the manager, for whoever only reads", vhhud::managerNow() == g.base());

    // the menu's own notification in place of it
    stand::number = 0;
    check("not taken: the menu's notification", vhhud::hint("Title", "Body", 5.f) == 0 && lastNote() == "Title: Body");
    check("not taken: a tip without a title", vhhud::notice(4, "Tip", 5.f) == 0 && lastNote() == "Tip");
    stand::number = 41, stand::memory = false, g_calls.clear();
    check("no memory: nothing handed in, the lock is back", vhhud::hint("Title", "Body", 5.f) == 0 && stand::held == 0 && calls() == "lock AAD44E0, allocate F8, unlock AAD44E0" && g_notes.size() == 3, calls());
    stand::memory = true, stand::theManager = nullptr, g_calls.clear();
    check("no manager: no message is made", vhhud::hint("Title", "Body", 5.f) == 0 && calls() == "lock AAD44E0, unlock AAD44E0" && g_notes.size() == 4, calls());
    stand::theManager = g.at;
    check("and it works again", vhhud::hint("Title", "Body", 5.f) == 41 && g_notes.size() == 4 && g_log.empty() && stand::held == 0);

    stand::faultInText = true, g_calls.clear();
    check("fault: the notification", vhhud::hint("Title", "Body", 5.f) == 0 && lastNote() == "Title: Body" && g_notes.size() == 5);
    check("fault: the lock is given back, nothing is handed in", stand::held == 0 && calls().find("part E8, unlock AAD44E0") != std::string::npos, calls());
    check("fault: one line in the log", g_log.size() == 1 && g_log[0].find("0xC0000005") != std::string::npos, g_log.empty() ? "" : g_log[0]);
    stand::faultInText = false, g_calls.clear();
    check("fault: not tried again", !vhhud::ready() && vhhud::hint("", "Body", 5.f) == 0 && lastNote() == "Body" && g_calls.empty() && g_log.size() == 1);

    static std::vector<uint64_t> native;
    g_table.callNative = [](uint64_t id, const uint64_t* args, int count, uint64_t* result, uint32_t* fault) -> int {
        native = {id, args[0], args[1], static_cast<uint64_t>(count)};
        std::memset(result, 0, 16 * sizeof(uint64_t));
        if (fault) *fault = 0;
        return VINCO_CALL_DONE;
    };
    vhhud::hintClear(0), vhhud::hintClear(-1);
    check("clear: no number, nothing", native.empty());
    vhhud::hintClear(41);
    check("clear: the hint with this number", native == std::vector<uint64_t>{0x028F05B3DB4CB0FAull, 7, 41, 2});
}
void otherCode() {
    Image g;
    functions(g);
    anew();
    g_knownBuild = false;
    check("another build: the menu's notification, one line in the log", !vhhud::ready() && vhhud::hint("Title", "Body", 5.f) == 0 && vhhud::hint("Title", "Body", 5.f) == 0 && g_notes.size() == 2 && g_log.size() == 1 && g_calls.empty());
    g_knownBuild = true;
    // One byte that differs, any of the sixteen of any of them, and none of it is used.
    const auto off = [&](uint32_t rva) {
        g.at[rva] ^= 0x40;
        anew();
        const bool ok = !vhhud::ready() && vhhud::hint("", "Body", 5.f) == 0 && g_calls.empty() && g_log.size() == 1 && g_notes.size() == 1;
        g.at[rva] ^= 0x40;
        return ok;
    };
    for (const uint32_t id : kUsed) {
        const vinco::image::Row* const row = vinco::image::rowOf(id);
        int wrong = 0;
        for (uint32_t i = 0; i < vinco::image::kFirstBytes; ++i) wrong += (row->build[0].first.open >> i & 1u) == 0 && !off(row->build[0].rva + i);
        check(std::string("another code: off: ") + row->name, !wrong, std::to_string(wrong) + " bytes make no difference");
    }
    for (const uint32_t id : kUsedLinks) check("a way that leads elsewhere: off", off(id + 3), std::to_string(id));
    anew();
    check("and with all of it as it was: on", vhhud::ready() && vhhud::hint("", "Body", 5.f) == 41 && g_notes.empty());
}

void realGame() {
    wchar_t path[1024];
    const DWORD n = GetEnvironmentVariableW(L"VINCO_GAME_EXE", path, 1024);
    if (!n || n >= 1024) return void(std::puts("not run: the functions against the real game file (VINCO_GAME_EXE is not set)"));
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    LARGE_INTEGER size{};
    const HANDLE map = file != INVALID_HANDLE_VALUE && GetFileSizeEx(file, &size) ? CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr) : nullptr;
    const auto* const at = map ? static_cast<const uint8_t*>(MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0)) : nullptr;  // for reading, never run
    if (check("game file: readable", at && size.QuadPart > 0x1000)) {
        const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(at + reinterpret_cast<const IMAGE_DOS_HEADER*>(at)->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != g_table.gameBuild) std::puts("not run: the game file is another build");
        else {
            Image g;
            const IMAGE_SECTION_HEADER* const sections = IMAGE_FIRST_SECTION(nt);
            for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
                const IMAGE_SECTION_HEADER& s = sections[i];
                const uint64_t bytes = s.Misc.VirtualSize ? std::min<uint64_t>(s.SizeOfRawData, s.Misc.VirtualSize) : s.SizeOfRawData;
                if (!bytes || s.PointerToRawData + bytes > static_cast<uint64_t>(size.QuadPart) || s.VirtualAddress + bytes > kImageSize) continue;
                if (VirtualAlloc(g.at + s.VirtualAddress, static_cast<SIZE_T>(bytes), MEM_COMMIT, PAGE_READWRITE)) std::memcpy(g.at + s.VirtualAddress, at + s.PointerToRawData, static_cast<std::size_t>(bytes));
            }
            vhhud::Functions f{};
            const char* const missing = vhhud::findFunctions(f);
            check("game file: every function of the notices is there", !missing, missing ? missing : "");
        }
    }
    if (at) UnmapViewOfFile(at);
    if (map) CloseHandle(map);
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
}

}  // namespace

int main() {
    g_table = vtest::makeHook();
    vinco::hook = &g_table;
    parts();
    names();
    covers();
    readOnce();
    mass();
    reader();
    page();
    notices();
    otherCode();
    realGame();
    return vtest::finish("screentest");
}
