// Parts on a gun: a made-up inventory in memory, made-up goods (sample_goods.h), a game that puts things on and off, and a ledger that
// says whatever the test wants. And what the page "Give items" shows of the same goods.
#pragma warning(disable : 4459)  // our `g`, and the short names inside the menu files that are pulled in below
#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../menu/page_rows.h"
#include "../menu/features/goods_page.h"
#include "../menu/features/gunsmith.h"
#include "../menu/game/goods.h"
#include "../menu/game/ledger.h"
#include "../menu/host.h"
#include "../menu/lang.h"
#include "../menu/slot_tabs.h"
#include "sample_goods.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "vinco/calls.h"

namespace gunsmith = vinco::gunsmith;
namespace goodspage = vinco::goodspage;
namespace goods = vinco::goods;
namespace ledger = vinco::ledger;
namespace sample = vinco::sample;
using gunsmith::Phase;
using ledger::Booked;
using vinco::Bag;
using vinco::Guid;
using vinco::Outcome;

namespace {

constexpr uint32_t kPistol = sample::kPistol, kKit = sample::kPistolSlot, kBase = sample::kPistolBase, kHarbour = goods::joaat("weaponkit_pistol_service_shop_sample"),
                   kMag = goods::joaat("slotid_weaponmod_pistol_service_mag"), kMuzzle = goods::joaat("slotid_weaponmod_pistol_service_muzzle"),
                   kStandardMag = goods::joaat("weaponmod_pistol_service_mag_regular_01"), kLongMag = goods::joaat("weaponmod_pistol_service_mag_long_01"),
                   kSuppressor = goods::joaat("weaponmod_pistol_service_muzzle_suppressor_01"), kRed = goods::joaat("sample_finish_red"),
                   kHolster = gunsmith::kCarried[0], kSecond = gunsmith::kCarried[1], kChest = 0x0C4E57;
constexpr int kInventory = 77, kInMemory = 12;  // the number the natives know, and another one that stands in the memory

// ---- The things you have ----------------------------------------------------------------------------------------------
struct Thing {
    uint32_t goods = 0, slot = 0;
    int owner = -1;  // its place in the list, -1: none
    bool worn = false;
    int64_t count = 1;
    bool there = true;
    int hidden = 0;  // looks at the inventory until it shows
};
Guid nameOf(int n) { return {0x1111111100000000ull + static_cast<uint64_t>(n), 0x2222222200000000ull + static_cast<uint64_t>(n)}; }

struct World {
    std::vector<Thing> things;
    Ped you{5, 6};
    int who = 0;
    uint32_t hand = kPistol;
    std::vector<uint32_t> drawn;    // what was put into the hand
    std::vector<std::string> wear;  // "3 on 1234", "4 off 0"
    bool playing = true, alive = true, saving = false, natives = true, faults = false, handFollows = true;
    bool loads = false, dark = false, studio = false, began = true;  // what host::away() looks at, beside `playing`
    int faultIn = -1;               // so many more questions about one thing are answered, then one faults
    uint64_t faulty = 0;            // this native faults
    int deaf = -1;                  // this thing does not listen to on and off, -2: none does
    // the ledger
    bool open = true;
    Outcome closed = Outcome::unreadable;
    Booked first = Booked::done, second = Booked::refused;
    bool may = true, arrives = true;
    int hidden = 0, bookings = 0, requests = 0, copies = 0;
    std::string copyWhy;
    std::vector<ledger::In> asked;
    Guid askedOwner;
    uint64_t ms = 1000;
    std::string told, log;
    std::vector<std::unique_ptr<uint8_t[]>> memory;

    int add(uint32_t goods, uint32_t slot, int owner, bool worn = false, int64_t count = 1) {
        Thing t;
        t.goods = goods, t.slot = slot, t.owner = owner, t.worn = worn, t.count = count;
        things.push_back(t);
        return static_cast<int>(things.size()) - 1;
    }
    uint8_t* take(std::size_t bytes) {
        memory.push_back(std::make_unique<uint8_t[]>(bytes));
        std::memset(memory.back().get(), 0, bytes);
        return memory.back().get();
    }
    uint64_t inventory() {  // as it stands in the game's memory, bag.cpp knows how
        const auto put = [](uint8_t* at, std::size_t offset, const auto& value) { std::memcpy(at + offset, &value, sizeof value); };
        const auto address = [](const uint8_t* p) { return reinterpret_cast<uint64_t>(p); };
        memory.clear();
        std::vector<uint8_t*> at;
        for (std::size_t n = 0; n < things.size(); ++n) at.push_back(take(0x90));
        const uint32_t groups = static_cast<uint32_t>((things.size() + 15) / 16);
        uint8_t *const inv = take(0x200), *const map = take(0x80), *const table = take(groups * 400u + 1);
        for (uint32_t i = 0; i < groups * 16; ++i) table[i / 16 * 400 + i % 16] = 0xFF;
        for (std::size_t n = 0; n < things.size(); ++n) {
            Thing& t = things[n];
            if (!t.there || (t.hidden > 0 && t.hidden--)) continue;
            uint8_t* const definition = take(0x10);
            put(definition, 8, t.goods);
            put(at[n], 0x18, t.count), put(at[n], 0x20, nameOf(static_cast<int>(n))), put(at[n], 0x30, t.owner < 0 ? uint64_t{0} : address(at[static_cast<std::size_t>(t.owner)]));
            put(at[n], 0x38, address(definition)), put(at[n], 0x40, t.slot);
            uint8_t* const group = table + n / 16 * 400;
            group[n % 16] = static_cast<uint8_t>(n % 128), put(group, 16 + n % 16 * 24 + 16, address(at[n]));
        }
        put(map, 0x60, groups), put(map, 0x68, address(table)), put(inv, 0x10, address(map));
        return address(inv);
    }
    const Thing* named(const Guid& guid) {
        for (std::size_t n = 0; n < things.size(); ++n)
            if (vinco::sameName(nameOf(static_cast<int>(n)), guid)) return &things[n];
        return nullptr;
    }
};
World g;

int native(uint64_t id, const uint64_t* cells, int count, uint64_t* result, uint32_t* fault) {
    std::memset(result, 0, 16 * sizeof(uint64_t));
    if (fault) *fault = 0;
    const auto known = [&](uint64_t cell) -> Thing* {  // the natives spell names the other way round than the memory
        Guid name;
        std::memcpy(&name, reinterpret_cast<const void*>(cell), sizeof name);
        for (std::size_t n = 0; n < g.things.size(); ++n)
            if (name == nameOf(static_cast<int>(n)).turned()) return &g.things[n];
        return nullptr;
    };
    if (id == g.faulty || (id == 0x3B546F7668FF1710ull && g.faultIn >= 0 && !g.faultIn--)) {
        if (fault) *fault = 0xC0000005u;
        return VINCO_CALL_FAULT;
    }
    switch (id) {
    case 0x465FE2ABC5781BB4ull:  // the weapon in the hand
        std::memcpy(reinterpret_cast<void*>(cells[2]), &g.hand, 4), result[0] = g.hand != 0;
        break;
    case 0xAB6883F352096D4Dull:
        g.drawn.push_back(static_cast<uint32_t>(cells[2]));
        if (g.handFollows) g.hand = static_cast<uint32_t>(cells[2]);
        break;
    case 0x5C09919CEC2DCB5Dull: result[0] = kInventory; break;
    case 0x650F4A03C4C6F56Cull: result[0] = 9, result[1] = 9; break;  // the thing in the hand
    case 0x0BBE7D0D80981DB3ull: result[0] = count == 3 && cells[0] == 9 && static_cast<uint32_t>(cells[2]) == kStandardMag; break;
    case 0x15769D055C723003ull: result[0] = 17; break;
    case 0x3B546F7668FF1710ull:
        if (const Thing* const t = known(cells[1]); t && t->there && cells[0] == kInventory && count == 4) {
            vinco::bag::Record r{};
            std::memcpy(&r.guid, reinterpret_cast<const void*>(cells[1]), sizeof r.guid);
            r.goods = t->goods, r.slot = t->slot, r.worn = t->worn;
            std::memcpy(reinterpret_cast<void*>(cells[2]), &r, sizeof r), result[0] = 1;
        }
        break;
    case 0x7AD89F2F8CBCEE1Dull:
        if (g.faults) {
            if (fault) *fault = 0xC0000005u;
            return VINCO_CALL_FAULT;
        }
        if (Thing* const t = known(cells[1]); t && count == 4) {
            const int at = static_cast<int>(t - g.things.data());
            g.wear.push_back(std::to_string(at) + (cells[2] ? " on " : " off ") + std::to_string(static_cast<uint32_t>(cells[3])));
            if (g.deaf != at && g.deaf != -2) t->worn = cells[2] != 0;
            result[0] = 1;
        }
        break;
    default: break;
    }
    return VINCO_CALL_DONE;
}

}  // namespace

// ---- What the parts ask the menu for ----------------------------------------------------------------------------------
namespace host {
Ped me() { return g.you; }
int bodyWho() { return g.who; }
bool playing() { return g.playing; }
Away away() {
    Moment m;
    m.loads = g.loads, m.dark = g.dark, m.plays = g.playing, m.studio = g.studio, m.began = g.began;
    return awayIn(m);
}
bool gameIsSaving() { return g.saving; }
bool alivePed(const Ped& ped) { return ped.valid() && g.alive; }
bool nativeExists(uint64_t) { return g.natives; }
void notify(const std::string& text) { g.told += text + "\n"; }
void logLine(const std::string& text) { g.log += text + "\n"; }
}  // namespace host

// ---- A ledger that says what the test wants ---------------------------------------------------------------------------
namespace vinco::ledger {
Access open(const char* who) {
    Access a;
    if (!g.open) return a.outcome = g.closed, a.text = std::string(who) + ": closed", a;
    a.ok = true, a.outcome = Outcome::done, a.inv = g.inventory(), a.query = 1, a.id = kInMemory;
    return a;
}
bool mayBook(Kind kind, std::string* why) {
    if (!g.may && why) *why = "Weapon: another booking is under way";
    return g.may && kind == Kind::parts;
}
bool g_books = false;  // a booking is under way
bool busy() { return g_books; }
std::string copySaves(std::string*, const wchar_t*) { return ++g.copies, g.copyWhy; }
std::string stopped(const char* who) { return std::string(who) + ": do not save"; }
Result answered(Booked what, uint32_t part, uint32_t slot, const Guid& owner) {
    Result r;
    r.what = what, r.rooms = 2, r.text = what == Booked::done ? "" : "the ledger's word";
    if (what != Booked::done) return r;
    r.amount = 1, r.number = 9;
    if (!g.arrives) return r;
    for (std::size_t n = 0; n < g.things.size(); ++n)
        if (nameOf(static_cast<int>(n)) == owner) {
            g.things[static_cast<std::size_t>(g.add(part, slot, static_cast<int>(n)))].hidden = g.hidden;
            break;
        }
    return r;
}
Result bookIn(uint64_t inv, uint64_t query, const std::vector<In>& list, uint32_t reason, Kind kind) {
    ++g.bookings, g.asked = list, g.askedOwner = list.size() == 1 && list[0].owner ? *list[0].owner : Guid{};
    if (!inv || query != 1 || reason != kReasonIn || kind != Kind::parts || list.size() != 1) return {};
    return answered(g.first, list[0].goods, list[0].slot, g.askedOwner);
}
Result requestInto(uint32_t part, int count, const Guid& owner, uint32_t slot, Kind kind) {
    ++g.requests;
    return answered(count == 1 && kind == Kind::parts ? g.second : Booked::notReady, part, slot, owner);
}
}  // namespace vinco::ledger

namespace {

// Jason with two of the same pistol, one in a chest and one in the holster, and Lucia with a third.
enum { kRoot, kYou, kWardrobe, kBody, kHer, kHerWardrobe, kHerBody, kHerGun, kSpare, kSpareKit, kGun, kGunKit, kStandardOn, kLongIn, kGunRed, kAmmo };
void anew() {
    g = {};
    gunsmith::startAnew(), vinco::bag::startAnew();
    g.add(0xAAAA, 1, -1);
    g.add(Bag::kCharacter, 7, kRoot), g.add(Bag::kWardrobe, Bag::kWardrobeSlot, kYou), g.add(Bag::kBodyMan, 3, kWardrobe, true);
    g.add(Bag::kCharacter, 7, kRoot), g.add(Bag::kWardrobe, Bag::kWardrobeSlot, kHer), g.add(Bag::kBodyWoman, 3, kHerWardrobe, true);
    g.add(kPistol, kHolster, kHer, true);
    g.add(kPistol, kChest, kYou, true), g.add(kBase, kKit, kSpare, true);
    g.add(kPistol, kHolster, kYou, true), g.add(kBase, kKit, kGun, true);
    g.add(kStandardMag, kMag, kGunKit, true), g.add(kLongMag, kMag, kGunKit);
    g.add(kRed, sample::kFrameColour, kGunKit, true);
    g.add(0xAAA0, 0x55, kGun, false, 40);
}
void ticks(int count, uint64_t step = 50) {
    for (int n = 0; n < count; ++n) gunsmith::tick(g.ms += step);
}
int run(int most = 200) {  // ticks until the job is over
    for (int n = 1; n <= most; ++n) {
        ticks(1);
        if (!gunsmith::busy()) return n;
    }
    return -1;
}
bool begun(const vinco::Answer& a) { return a.outcome == Outcome::waiting && a.text.empty() && gunsmith::busy(); }
bool holds(const std::string& text, const char* piece) { return text.find(piece) != std::string::npos; }
bool told(const char* text) { return g.told == std::string(text) + "\n"; }
int lines(const std::string& text) { return static_cast<int>(std::count(text.begin(), text.end(), '\n')); }
bool worn(int n) { return g.things[static_cast<std::size_t>(n)].worn; }
std::string all(const std::vector<std::string>& list) {
    std::string text;
    for (const std::string& s : list) text += "[" + s + "]";
    return text;
}
std::string on(int n, uint32_t reason) { return std::to_string(n) + " on " + std::to_string(reason); }
std::string off(int n) { return std::to_string(n) + " off 0"; }

// ---- Reading ----------------------------------------------------------------------------------------------------------
void reading() {
    anew();
    std::string why;
    auto gun = gunsmith::read(kPistol, &why);
    check("read: the carried and worn copy, not the first one", gun && gun->guid == nameOf(kGun) && gun->slot == kHolster && why.empty(), why);
    check("read: hers does not count", gun && gun->copies == 2);
    check("read: its own place and the part it is sold with", gun && gun->own == kKit && gun->standard == kBase && gunsmith::ownSlot(kPistol) == kKit && !gunsmith::ownSlot(0x1234));
    check("read: everything below it, with places and levels", gun && gun->parts.size() == 5 && [&] {
        for (const auto& p : gun->parts) {
            const bool top = p.goods == kBase || p.goods == 0xAAA0;
            if (p.level != (top ? 1 : 2) || p.owner != nameOf(top ? kGun : kGunKit) || p.top != (p.goods == 0xAAA0 ? 0x55 : kKit)) return false;
        }
        return true;
    }());
    if (gun) {
        check("read: the base part", gunsmith::basePart(*gun) && gunsmith::basePart(*gun)->guid == nameOf(kGunKit));
        check("read: what a place holds, a worn part first", gunsmith::inPlace(*gun, kMag) && gunsmith::inPlace(*gun, kMag)->goods == kStandardMag);
        check("read: the own place", gunsmith::inPlace(*gun, kKit) && gunsmith::inPlace(*gun, kKit)->goods == kBase);
        check("read: an empty place", !gunsmith::inPlace(*gun, kMuzzle) && !gunsmith::inPlace(*gun, 0));
    }
    g.things[kStandardOn].worn = false;
    gun = gunsmith::read(kPistol, &why);
    check("read: one that only lies there", gun && gunsmith::inPlace(*gun, kMag) && !gunsmith::inPlace(*gun, kMag)->worn);

    g.things[kGun].worn = false;
    check("read: carried before one in a chest that is worn", (gun = gunsmith::read(kPistol, &why)) && gun->guid == nameOf(kGun));
    const int second = g.add(kPistol, kSecond, kYou, true);
    check("read: of two carried ones the worn one", (gun = gunsmith::read(kPistol, &why)) && gun->guid == nameOf(second) && gun->copies == 3);
    g.things[kGun].there = g.things[static_cast<std::size_t>(second)].there = false;
    check("read: any at the end", (gun = gunsmith::read(kPistol, &why)) && gun->guid == nameOf(kSpare) && gun->copies == 1);
    g.things[kSpare].there = false;
    check("read: hers is not yours", !gunsmith::read(kPistol, &why) && why == "this weapon is not in your inventory", why);
    check("read: empty hands", !gunsmith::read(gunsmith::kUnarmed, &why) && why == "this weapon is not in your inventory");

    anew();
    g.who = -1;
    check("read: in another body", !gunsmith::read(kPistol, &why) && why == "only as Jason or Lucia");
    g.who = 1;
    check("read: as Lucia hers", (gun = gunsmith::read(kPistol, &why)) && gun->guid == nameOf(kHerGun) && gun->copies == 1 && gun->parts.empty());
    g.who = 0, g.open = false;
    check("read: no inventory", !gunsmith::read(kPistol, &why) && why == "no inventory" && !gunsmith::read(kPistol, nullptr));
    g.open = true, g.things[kBody].there = false;
    check("read: yours is not guessed", !gunsmith::read(kPistol, &why) && why == "no inventory");
    g.natives = false;
    check("read: natives missing", !gunsmith::read(kPistol, &why) && why == "inventory natives missing");

    // The same place on the gun itself and on the base part: the base part's counts, without one any.
    anew();
    const int onGun = g.add(kSuppressor, kMuzzle, kGun, true), onKit = g.add(kSuppressor, kMuzzle, kGunKit);
    gun = gunsmith::read(kPistol, &why);
    check("place: that of the base part, though the other one is worn", gun && gunsmith::inPlace(*gun, kMuzzle)->guid == nameOf(onKit));
    g.things[kGunKit].there = false;
    gun = gunsmith::read(kPistol, &why);
    check("place: without a base part any thing in it", gun && !gunsmith::basePart(*gun) && gunsmith::inPlace(*gun, kMuzzle)->guid == nameOf(onGun));
    // A named version is on, the normal part lies with the gun.
    anew();
    const int harbour = g.add(kHarbour, kKit, kGun, true);
    g.things[kGunKit].worn = false;
    gun = gunsmith::read(kPistol, &why);
    check("base part: the one that is on", gun && gunsmith::basePart(*gun)->guid == nameOf(harbour) && !gunsmith::inPlace(*gun, kMag));
    g.things[static_cast<std::size_t>(harbour)].worn = false;
    check("base part: the normal one when none is", (gun = gunsmith::read(kPistol, &why)) && gunsmith::basePart(*gun)->guid == nameOf(kGunKit));
    g.things[kGunKit].goods = 0x77;
    check("base part: else any", (gun = gunsmith::read(kPistol, &why)) && gunsmith::basePart(*gun));

    anew();
    int below = kGunKit;
    for (int n = 0; n < 5; ++n) below = g.add(0xB0 + static_cast<uint32_t>(n), 0x60, below);
    gun = gunsmith::read(kPistol, &why);
    check("read: three levels", gun && std::none_of(gun->parts.begin(), gun->parts.end(), [](const auto& p) { return p.level > 3 || (p.goods >= 0xB2 && p.goods <= 0xB4); }) && gun->parts.size() == 7);
    for (int n = 0; n < 400; ++n) g.add(0xC0, 0x61, kGun);
    check("read: 256 parts at most", (gun = gunsmith::read(kPistol, &why)) && gun->parts.size() == gunsmith::kMostParts);
}

// ---- What counts as fitted --------------------------------------------------------------------------------------------
// The gun of the run of 2026-12-24: all its parts lie with it, it shoots, and the game calls none of them worn.
void silent() {
    const auto quiet = [] {
        for (Thing& t : g.things) t.worn = false;
    };
    const auto counts = [](std::vector<uint32_t> parts) {  // exactly these count as fitted
        std::vector<uint32_t> on;
        if (const auto gun = gunsmith::read(kPistol, nullptr))
            for (const auto& p : gun->parts)
                if (p.worn) on.push_back(p.goods);
        std::sort(on.begin(), on.end()), std::sort(parts.begin(), parts.end());
        return on == parts;
    };
    anew();
    check("fitted: where the game marks the base part, its word counts", counts({kBase, kStandardMag, kRed}));
    g.things[kStandardOn].worn = false;
    check("fitted: also for a place in which it marks none", counts({kBase, kRed}));

    anew(), quiet();
    auto gun = gunsmith::read(kPistol, nullptr);
    check("fitted: the game marks nothing, the standard part counts, or the only one", counts({kBase, kStandardMag, kRed}));
    check("fitted: what the game says is kept beside it", gun && std::none_of(gun->parts.begin(), gun->parts.end(), [](const auto& p) { return p.said; }) && gunsmith::inPlace(*gun, kMag)->goods == kStandardMag);
    g.things[kStandardOn].there = false;
    check("fitted: a part alone in its place, though it is not the standard one", counts({kBase, kLongMag, kRed}));
    const int second = g.add(kRed, sample::kFrameColour, kGunKit);
    check("fitted: of two without a standard one none is guessed", counts({kBase, kLongMag}));
    g.things[static_cast<std::size_t>(second)].worn = true;
    check("fitted: the one the game names there", counts({kBase, kLongMag, kRed}));

    anew(), quiet();
    check("silent gun: another magazine", begun(gunsmith::fit(kLongMag, kMag, "Long", false)) && run() > 0 && told("Long: fitted") && all(g.wear) == "[" + on(kLongIn, kMag) + "][" + off(kStandardOn) + "]",
          g.told + all(g.wear));
    check("silent gun: it is on, the other one is not", counts({kBase, kLongMag, kRed}));
    check("silent gun: the log says why the other one counted", holds(g.log, "(counts as fitted, the game does not call it worn)"), g.log);
    quiet();
    check("silent gun: also when the game forgets its mark afterwards", counts({kBase, kLongMag, kRed}));
    g.told.clear();
    check("silent gun: off again", begun(gunsmith::fit(kLongMag, kMag, "Long", true)) && run() > 0 && told("Long: taken off") && counts({kBase, kRed}), g.told);
    g.told.clear();
    check("silent gun: taken off is taken off", gunsmith::fit(kLongMag, kMag, "Long", true).text == "Long: not fitted on this gun");
    check("silent gun: the first one back", begun(gunsmith::fit(kStandardMag, kMag, "Standard", false)) && run() > 0 && told("Standard: fitted") && counts({kBase, kStandardMag, kRed}), g.told);
    quiet(), gunsmith::fit(kLongMag, kMag, "Long", false), run(), quiet();
    g.you = {8, 8};
    check("silent gun: with a new body nothing is remembered", counts({kBase, kStandardMag, kRed}));

    // The parts of a version that is off do not count, and its place is the one of the base part.
    anew();
    const int harbour = g.add(kHarbour, kKit, kGun), hers = g.add(kLongMag, kMag, harbour);
    quiet(), gun = gunsmith::read(kPistol, nullptr);
    check("fitted: the normal base part, not a version that lies there", gun && gunsmith::basePart(*gun)->guid == nameOf(kGunKit) && counts({kBase, kStandardMag, kRed}) && !worn(hers));

    // 65 guns, each with a place of its own for the magazine: what we left is known for the newest 64 places.
    anew(), g.things[kGun].there = false;
    std::vector<std::size_t> guns;
    for (int n = 0; n < 65; ++n) {
        const int one = g.add(kPistol, kHolster, kYou), kit = g.add(kBase, kKit, one);
        g.add(kStandardMag, kMag, kit), g.add(kLongMag, kMag, kit);
        guns.push_back(static_cast<std::size_t>(one));
    }
    const auto carry = [&guns](std::size_t which) {
        for (const std::size_t one : guns) g.things[one].there = one == guns[which];
    };
    const auto change = [&carry](std::size_t which, bool takeOff) {
        carry(which);
        return begun(gunsmith::fit(kLongMag, kMag, "Long", takeOff)) && run() > 0;
    };
    const auto holdsNow = [&carry, &counts](std::size_t which, const std::vector<uint32_t>& parts) { return carry(which), counts(parts); };
    bool done = true;
    for (std::size_t n = 0; n < 64; ++n) done &= change(n, false);
    done &= change(0, true) && change(64, false);  // the first place once more, then the 65th
    quiet();
    bool newest = true;
    for (std::size_t n = 2; n < 65; ++n) newest &= holdsNow(n, {kBase, kLongMag});
    check("remembered: the newest 64 places", done && newest);
    check("remembered: the oldest one is forgotten", holdsNow(1, {kBase, kStandardMag}));
    check("remembered: a place changed again is a new one, with what it holds now", holdsNow(0, {kBase}));
}

// ---- When something may be done ---------------------------------------------------------------------------------------
void moments() {
    using host::Away;
    const auto in = [](bool loads, bool dark, bool plays, bool studio, bool began) {
        host::Moment m;
        m.loads = loads, m.dark = dark, m.plays = plays, m.studio = studio, m.began = began;
        return host::awayIn(m);
    };
    check("moment: you play", in(false, false, true, false, true) == Away::no);
    check("moment: the camera of a studio films you", in(false, false, false, true, true) == Away::no);
    check("moment: a scene", in(false, false, false, false, true) == Away::scene);
    check("moment: the picture goes dark, in a studio as well", in(false, true, true, false, true) == Away::scene && in(false, true, false, true, true) == Away::scene);
    check("moment: a load or a switch of characters, in a studio as well", in(true, false, true, false, true) == Away::loading && in(true, true, false, true, true) == Away::loading);
    check("moment: after a load, until you play", in(false, false, false, false, false) == Away::loading);

    anew(), g.playing = false, g.studio = true;
    check("in a studio: a part is fitted, though the widgets rest", !host::playing() && begun(gunsmith::fit(kSuppressor, kMuzzle, "It", false)) && gunsmith::refusal().empty() && run() > 0 &&
                                                                         told("It: fitted") && g.hand == kPistol && g.drawn.size() == 2, g.told);
    g.told.clear();
    check("in a studio: taken off again", begun(gunsmith::fit(kSuppressor, kMuzzle, "It", true)) && run() > 0 && told("It: taken off"), g.told);
    anew(), g.playing = false, g.studio = true;
    gunsmith::fit(kSuppressor, kMuzzle, "It", false), ticks(1);
    g.studio = false;
    check("in a studio: a scene that takes the picture stops it, and says so", run(1) > 0 && told("It: stopped - a scene of the game began"), g.told);
}

// ---- What the release test uses ---------------------------------------------------------------------------------------
void readAnew(sample::Game& game);
void measuring(sample::Game& usual) {
    check("rounds: the first number of the name", gunsmith::roundsIn("20 rounds") == 20 && gunsmith::roundsIn("Magazine, 33 rounds, 2") == 33 && gunsmith::roundsIn("Extended") == 0 && gunsmith::roundsIn("") == 0 &&
                                                      gunsmith::roundsIn("0x1234ABCD") == 0 && gunsmith::roundsIn("99999999999999") == 0);
    sample::Game game;
    constexpr uint32_t kSame = goods::joaat("sample_mag_drilled");
    sample::Item same;
    for (sample::Item& i : game.items) {
        if (i.hash == kStandardMag) i.labels = {{goods::label::name, "17 rounds"}}, same = i;
        if (i.hash == kLongMag) i.labels = {{goods::label::name, "20 rounds"}};
    }
    same.hash = kSame, same.labels = {{goods::label::name, "17 rounds, drilled"}}, game.items.push_back(same);
    readAnew(game);
    anew();
    const auto gun = gunsmith::read(kPistol, nullptr);
    bool magazine = false, muzzle = false;
    if (gun)
        for (const goods::WeaponPlace& place : gunsmith::placesOn(*gun)) {
            if (place.slot == kMag)
                magazine = place.parts.size() == 3 && gunsmith::unlike(place, kStandardMag, 17) == kLongMag && gunsmith::unlike(place, kSame, 17) == kLongMag &&
                           gunsmith::roundsIn(goods::name(gunsmith::unlike(place, kLongMag, 20))) == 17;
            if (place.slot == kMuzzle) muzzle = gunsmith::unlike(place, 0, 0) == kSuppressor && !gunsmith::unlike(place, kSuppressor, 0);
        }
    check("another magazine: one for another number of rounds", magazine);
    check("another part: any other, or none", muzzle);

    anew();
    gunsmith::probe(kPistol, "as given");
    int right = 0;
    for (std::size_t at = 0; (at = g.log.find("probe: weapon part: as given: ", at)) != std::string::npos; ++at) right += !at || g.log[at - 1] == '\n';
    check("probe: a line for the gun, each copy and each part", right == 1 + 2 + 5 && lines(g.log) == right, g.log);
    check("probe: it changes nothing and says nothing to the player", g.wear.empty() && g.drawn.empty() && !g.bookings && !g.copies && g.told.empty() && !gunsmith::busy());
    check("probe: both numbers of the inventory", holds(g.log, "inventory 0x0000004D, in memory 0x0000000C") && holds(g.log, "17 rounds") && holds(g.log, "worn yes, by the number in memory unknown"), g.log);
    check("probe: which copy is read", holds(g.log, ("copy in place " + goods::hashText(kHolster) + " (this one is read)").c_str()) && holds(g.log, ("copy in place " + goods::hashText(kChest) + ":").c_str()));
    check("probe: what counts, and what the thing in the hand says", holds(g.log, "level 2: counts as fitted; worn yes") && holds(g.log, "level 2: does not count; worn no") && holds(g.log, "on the object yes") &&
                                                                        holds(g.log, "on the object no"));
    check("probe: the numbers of the record", holds(g.log, "; record +28=1"), g.log);
    g.log.clear(), g.hand = 0, g.open = false, gunsmith::probe(kPistol, "closed");
    check("probe: a gun that cannot be read", g.log == "probe: weapon part: closed: not read: no inventory\n", g.log);
    readAnew(usual);
}

// ---- What is refused --------------------------------------------------------------------------------------------------
void refused() {
    const auto no = [](const char* what, Outcome outcome, const char* text, uint32_t part = kSuppressor, uint32_t slot = kMuzzle, bool takeOff = false) {
        const vinco::Answer a = gunsmith::fit(part, slot, "It", takeOff);
        check(what, a.outcome == outcome && a.text == text && gunsmith::refusal() == text && !gunsmith::busy() && !g.bookings && g.wear.empty() && g.drawn.empty() && g.told.empty(), a.text);
    };
    anew(), g.hand = 0;
    no("refused: nothing in the hand", Outcome::refused, "Customize weapon: take the weapon in your hands first");
    g.hand = gunsmith::kUnarmed;
    no("refused: empty hands", Outcome::refused, "Customize weapon: take the weapon in your hands first");
    anew(), g.alive = false;
    no("refused: dead", Outcome::refused, "Customize weapon: take the weapon in your hands first");
    anew(), g.who = -1;
    no("refused: in another body", Outcome::refused, "Customize weapon: only as Jason or Lucia");
    anew(), g.saving = true;
    no("refused: a save is written", Outcome::busy, "Customize weapon: not while the game saves");
    anew(), g.loads = true;
    no("refused: a load", Outcome::busy, "Customize weapon: not while the game loads");
    anew(), g.playing = g.began = false;
    no("refused: after a load, until you play", Outcome::busy, "Customize weapon: not while the game loads");
    anew(), g.playing = false;
    no("refused: a scene", Outcome::busy, "Customize weapon: not during a scene of the game");
    anew(), g.dark = g.studio = true;
    no("refused: the picture goes dark", Outcome::busy, "Customize weapon: not during a scene of the game");
    anew(), g.open = false;
    no("refused: no inventory", Outcome::unreadable, "Customize weapon: player inventory not available (load a save first)");
    g.closed = Outcome::notHere;
    no("refused: another build", Outcome::notHere, "Customize weapon: game code differs - nothing changed");
    anew(), g.hand = sample::kRifle;
    no("refused: a gun you don't own", Outcome::unreadable, "Customize weapon: this weapon is not in your inventory");
    anew(), g.natives = false;
    no("refused: natives missing", Outcome::unreadable, "Customize weapon: inventory natives missing");
    anew(), g.may = false;
    no("refused: another booking", Outcome::busy, "Weapon: another booking is under way");
    anew();
    no("refused: a part that does not fit there", Outcome::refused, "It: the gun has no slot for this part", kSuppressor, kMag);
    no("refused: a part nobody knows", Outcome::refused, "It: the gun has no slot for this part", 0x1234, kMag);
    no("take off: a part that is not there", Outcome::nothing, "It: not fitted on this gun", kSuppressor, kMuzzle, true);
    no("take off: a part that only lies there", Outcome::nothing, "It: not fitted on this gun", kLongMag, kMag, true);
    no("take off: never the base part", Outcome::refused, "This is the standard part: pick another one instead.", kBase, kKit, true);
    no("take off: a version that is not on", Outcome::nothing, "It: not fitted on this gun", kHarbour, kKit, true);
    g.copyWhy = "save backup failed - nothing changed";
    no("refused: no copy of the save, also where nothing is booked", Outcome::refused, "Customize weapon: save backup failed - nothing changed", kLongMag, kMag);

    anew();
    check("one job at a time", begun(gunsmith::fit(kLongMag, kMag, "It", false)) && gunsmith::fit(kSuppressor, kMuzzle, "It", false).text == "Customize weapon: the last part is still being fitted - a moment" &&
                                   gunsmith::fit(kSuppressor, kMuzzle, "It", false).outcome == Outcome::busy && run() > 0);
    check("nothing to do", (ticks(5), !gunsmith::busy() && lines(g.log) == 1));
}

// ---- The whole way ----------------------------------------------------------------------------------------------------
void fitting() {
    anew(), g.hidden = 3;
    check("fit: begins", begun(gunsmith::fit(kSuppressor, kMuzzle, "", false)) && gunsmith::state() == Phase::booking && !g.bookings);
    ticks(1);
    check("fit: one piece into the place on the base part", g.bookings == 1 && !g.requests && g.asked[0].goods == kSuppressor && g.asked[0].amount == 1 && g.asked[0].slot == kMuzzle &&
                                                              g.asked[0].bucket == 0 && g.askedOwner == nameOf(kGunKit));
    ticks(5);
    check("fit: it is looked for every 100 ms", gunsmith::state() == Phase::booking && g.wear.empty());
    ticks(4);
    const int part = static_cast<int>(g.things.size()) - 1;
    check("fit: then worn, the place is the reason", gunsmith::state() == Phase::wearing && all(g.wear) == "[" + on(part, kMuzzle) + "]", all(g.wear));
    ticks(2);
    check("fit: empty hands first", gunsmith::state() == Phase::redrawing && g.drawn == std::vector<uint32_t>{gunsmith::kUnarmed});
    check("fit: then the gun", run() > 0 && g.drawn == std::vector<uint32_t>{gunsmith::kUnarmed, kPistol} && g.hand == kPistol);
    check("fit: the player is told, by the part's name in the game", told("Suppressor: fitted"), g.told);
    check("fit: one line in the log says it all", lines(g.log) == 1 && holds(g.log, "Sample pistol") && holds(g.log, "Suppressor") && holds(g.log, goods::hashText(kMuzzle).c_str()) &&
                                                    holds(g.log, "held nothing") && holds(g.log, "2 copies") && holds(g.log, "booking: taken, 2 rooms") && holds(g.log, "0x00000009") &&
                                                    holds(g.log, "putting on answered 1") && holds(g.log, "drawn again; fitted"), g.log);

    anew();
    check("already there: only worn, after a copy of the save", begun(gunsmith::fit(kLongMag, kMag, "Long", false)) && gunsmith::state() == Phase::wearing && g.copies == 1 && g.wear.empty());
    check("already there: not booked, and exactly the other one comes off", run() > 0 && !g.bookings && all(g.wear) == "[" + on(kLongIn, kMag) + "][" + off(kStandardOn) + "]", all(g.wear));
    check("one worn part for each place", worn(kLongIn) && !worn(kStandardOn) && worn(kGunKit) && worn(kGunRed) && worn(kSpareKit) && told("Long: fitted"));
    check("the log names what came off", holds(g.log, ("off came " + goods::hashText(kStandardMag)).c_str()) && holds(g.log, "with the gun already"));
    g.told.clear(), g.wear.clear();
    check("back again", begun(gunsmith::fit(kStandardMag, kMag, "Standard", false)) && run() > 0 && worn(kStandardOn) && !worn(kLongIn) && !g.bookings);

    // The same place on the gun itself: nothing may be worn there next to it.
    anew();
    const int stray = g.add(kSuppressor, kMuzzle, kGun, true);
    check("the same place on the gun itself is cleared, too", begun(gunsmith::fit(kSuppressor, kMuzzle, "It", false)) && run() > 0 && g.bookings == 1 && !worn(stray) && worn(stray + 1));

    anew();
    check("a version goes onto the gun itself", begun(gunsmith::fit(kHarbour, kKit, "Harbour", false)) && run() > 0 && g.askedOwner == nameOf(kGun) && worn(kGunKit + 5) && !worn(kGunKit));
    check("what hangs on the normal part stays as it is", worn(kStandardOn) && worn(kGunRed) && g.things[kGunKit].there);
    g.wear.clear();
    check("a part for the version: onto the version", begun(gunsmith::fit(kLongMag, kMag, "Long", false)) && run() > 0 && g.askedOwner == nameOf(kGunKit + 5) && worn(kStandardOn), all(g.wear));
    g.wear.clear(), g.told.clear();
    check("taking a version off puts the normal part on", begun(gunsmith::fit(kHarbour, kKit, "Harbour", true)) && run() > 0 && worn(kGunKit) && !worn(kGunKit + 5) && told("Normal version: fitted"), g.told);

    anew(), g.things[kGunKit].there = false;
    check("without a base part the gun is the owner", begun(gunsmith::fit(kSuppressor, kMuzzle, "It", false)) && run() > 0 && g.askedOwner == nameOf(kGun) && told("It: fitted"));

    anew();
    check("take off: begins without a booking", begun(gunsmith::fit(kStandardMag, kMag, "Standard", true)) && run() > 0 && !g.bookings && g.copies == 1);
    check("take off: it stays with the gun", !worn(kStandardOn) && g.things[kStandardOn].there && all(g.wear) == "[" + off(kStandardOn) + "]" && told("Standard: taken off") && g.drawn.size() == 2);
    anew(), g.things[kGunKit].there = false;
    const int loose = g.add(kSuppressor, kMuzzle, kAmmo, true);
    check("take off: without a base part wherever it is", begun(gunsmith::fit(kSuppressor, kMuzzle, "It", true)) && run() > 0 && !worn(loose));

    anew(), g.handFollows = false;
    gunsmith::fit(kLongMag, kMag, "Long", false);
    check("a gun that did not go away is drawn all the same", run() > 0 && g.drawn == std::vector<uint32_t>{gunsmith::kUnarmed, kPistol});
    anew();
    gunsmith::fit(kLongMag, kMag, "Long", false);
    while (gunsmith::state() != Phase::redrawing) ticks(1);
    g.hand = sample::kRifle;
    check("another gun you take in that moment stays in the hand", run() > 0 && g.hand == sample::kRifle && g.drawn.size() == 1 && told("Long: fitted"));
}

void answers() {
    const auto ends = [](const char* what, Booked first, Booked second, const char* text, int requests) {
        anew(), g.first = first, g.second = second;
        const bool went = begun(gunsmith::fit(kSuppressor, kMuzzle, "It", false)) && run() > 0;
        check(what, went && told(text) && g.requests == requests && g.bookings == 1 && lines(g.log) == 1, g.told);
        return went;
    };
    ends("ledger: done", Booked::done, Booked::fault, "It: fitted", 0);
    ends("ledger: full, the second way does it", Booked::full, Booked::done, "It: fitted", 1);
    ends("ledger: refused, the second way does it", Booked::refused, Booked::done, "It: fitted", 1);
    ends("ledger: refused both times", Booked::refused, Booked::refused, "It: the game did not take it", 1);
    check("ledger: then nothing was touched", g.wear.empty() && g.drawn.empty() && worn(kStandardOn));
    ends("ledger: full, then not ready", Booked::full, Booked::notReady, "It: the game did not take it", 1);
    ends("ledger: no room", Booked::noRoom, Booked::done, "It: the gun has no slot for this part", 0);
    ends("ledger: not ready", Booked::notReady, Booked::done, "It: the ledger's word", 0);
    ends("ledger: no transaction", Booked::noTransaction, Booked::done, "It: the ledger's word", 0);
    ends("ledger: other code", Booked::notHere, Booked::done, "Customize weapon: game code differs - nothing changed", 0);
    ends("ledger: other code on the second way", Booked::full, Booked::notHere, "Customize weapon: game code differs - nothing changed", 1);
    check("another try is allowed after all of these", begun(gunsmith::fit(kSuppressor, kMuzzle, "It", false)));
    ends("ledger: a fault", Booked::fault, Booked::done, "Customize weapon: do not save", 0);
    const vinco::Answer a = gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    check("a fault: nothing more in this session", a.outcome == Outcome::fault && a.text == "Customize weapon: switched off for this session after a fault (see the VINCOHook log)" && !gunsmith::busy());
    ends("ledger: a fault on the second way", Booked::refused, Booked::fault, "Customize weapon: do not save", 1);
    check("a fault there: the same", gunsmith::fit(kLongMag, kMag, "It", false).outcome == Outcome::fault);

    anew(), g.arrives = false;
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    check("booked, never seen: 20 looks", run() == 1 + 2 * 20 && told("It: booked, but it never showed on the gun"), g.told);
    anew(), g.deaf = -2;
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    check("booked, not worn: 10 looks", run() == 1 + 2 + 2 * 10 && told("It: booked but not fitted") && g.wear.size() == 1 && g.drawn.empty(), g.told);
    anew(), g.deaf = -2;
    gunsmith::fit(kLongMag, kMag, "It", false);
    check("there already, not worn", run() == 1 + 2 * 10 && told("It: the game did not take it"), g.told);
    anew(), g.deaf = -2;
    gunsmith::fit(kStandardMag, kMag, "It", true);
    check("still on", run() > 0 && told("It: still on") && g.drawn.empty(), g.told);
    anew(), g.faults = true;
    gunsmith::fit(kLongMag, kMag, "It", false);
    check("the native faults", run() == 1 && told("Customize weapon: the game's inventory call faulted - switched off for this session") && gunsmith::fit(kLongMag, kMag, "It", false).outcome == Outcome::fault, g.told);
    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    g.open = false;
    check("the inventory goes in the middle", run() == 1 && told("Customize weapon: closed"));
}

void stopping() {
    const auto stops = [](const char* what, const std::function<void()>& change, const char* text, int most) {
        for (const Phase at : {Phase::booking, Phase::wearing, Phase::redrawing}) {
            anew();
            gunsmith::fit(kSuppressor, kMuzzle, "It", false);
            for (int n = 0; n < 50 && gunsmith::state() != at; ++n) ticks(1);
            const auto wear = g.wear;
            const auto drawn = g.drawn;
            const int bookings = g.bookings;
            const bool right = gunsmith::state() == at;
            change();
            if (at == Phase::redrawing && host::away() != host::Away::no) continue;  // the hands are empty then: see handsBack()
            const int needed = run();
            check(what, right && needed > 0 && needed <= most && told(text) && g.wear == wear && g.drawn == drawn && g.bookings == bookings, g.told + all(g.wear));
        }
    };
    // each stop with its reason: "stopped" alone would read like a fault of the menu
    stops("stop: dead", [] { g.alive = false; }, "It: stopped - you died", 1);
    stops("stop: no body", [] { g.you = {}; }, "It: stopped - your character changed", 1);
    stops("stop: another body of yours", [] { g.you = {8, 8}; }, "It: stopped - your character changed", 1);
    stops("stop: the other character", [] { g.who = 1; }, "It: stopped - your character changed", 1);
    stops("stop: a load", [] { g.loads = true; }, "It: stopped - the game loads", 1);
    stops("stop: a scene", [] { g.playing = false; }, "It: stopped - a scene of the game began", 1);

    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    ticks(1);
    g.hand = sample::kRifle;
    const int needed = run();
    check("stop: another weapon in the hand", needed > 0 && needed <= 8 && told("It: stopped - the weapon is no longer in your hands") && g.wear.empty() && g.drawn.empty(), g.told);
    check("stop: what was booked stays with the gun", g.things.back().goods == kSuppressor && g.things.back().there);
    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    ticks(1), g.hand = 0, ticks(3), g.hand = kPistol;
    check("no stop: the gun was away for a blink", run() > 0 && told("It: fitted"));

    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    g.saving = true;
    ticks(40);
    check("a save is written: the job waits", gunsmith::busy() && !g.bookings);
    g.saving = false;
    check("and goes on", run() > 0 && told("It: fitted"));
    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    g.saving = true;
    check("but not for ever, and it says why", run(400) > 0 && told("It: stopped - the game saved for too long") && !g.bookings, g.told);
}

// The part is on and the hands are empty: whatever comes in between, the gun is back in them at the end.
void handsBack() {
    const auto redrawing = [] {
        anew();
        gunsmith::fit(kLongMag, kMag, "Long", false);
        for (int n = 0; n < 50 && gunsmith::state() != Phase::redrawing; ++n) ticks(1);
        return gunsmith::state() == Phase::redrawing && g.hand == gunsmith::kUnarmed;
    };
    bool right = redrawing();
    g.saving = true;
    check("a save in that moment: the gun is drawn all the same", right && run(10) > 0 && g.hand == kPistol && told("Long: fitted"), g.told);
    right = redrawing(), g.playing = false, ticks(1);
    check("a scene for one tick: the gun waits for you", right && gunsmith::busy() && g.hand == gunsmith::kUnarmed && g.told.empty());
    g.playing = true;
    check("then it is drawn", run(10) > 0 && g.hand == kPistol && worn(kLongIn) && told("Long: fitted"), g.told);
    right = redrawing(), g.playing = false;
    check("a long scene: the job ends and says what is so", right && run(400) > 0 && told("Long: fitted") && g.drawn.size() == 1 && holds(g.log, "not drawn again"), g.told);
    right = redrawing(), g.playing = false, ticks(3), g.you = {8, 8};
    check("a load: nothing more is done", right && run(1) > 0 && told("Long: stopped - your character changed") && g.drawn.size() == 1, g.told);
}

// A fault may be anywhere in a row of calls, and the calls after it are good ones.
void faults() {
    const char* const off = "Customize weapon: the game's inventory call faulted - switched off for this session";
    const auto isOff = [] { return gunsmith::fit(kSuppressor, kMuzzle, "It", false).outcome == Outcome::fault && !gunsmith::busy(); };
    int asked = 0;
    for (;; ++asked) {  // the n-th question after the part was put on, until the job asks no more
        anew();
        gunsmith::fit(kLongMag, kMag, "Long", false), ticks(1);
        const std::size_t before = g.wear.size();
        g.faultIn = asked;
        const bool over = run() > 0;
        if (g.faultIn >= 0) break;
        const bool right = over && before == 1 && told(off) && lines(g.log) == 1 && holds(g.log, "0xC0000005") && holds(g.log, "0x3B546F7668FF1710");
        if (!check("a fault anywhere while the gun is looked at ends it for the session", right && isOff(), std::to_string(asked) + ": " + g.told + g.log)) break;
    }
    check("the look asks many times", asked > 10, std::to_string(asked));

    for (int n = 0; n < 6; ++n) {
        anew(), g.faultIn = n;
        const vinco::Answer a = gunsmith::fit(kSuppressor, kMuzzle, "It", false);
        const std::string log = g.log;
        ticks(20);
        check("a fault while the gun is read for a job: none begins", a.outcome == Outcome::fault && a.text == off && !g.bookings && g.wear.empty() && g.drawn.empty() && lines(log) == 1 &&
                                                                         holds(log, "0xC0000005") && isOff(), a.text + log);
    }
    anew();
    gunsmith::fit(kSuppressor, kMuzzle, "It", false), ticks(1);
    g.faultIn = 2;
    check("a fault while the booked part is looked for", run() > 0 && told(off) && g.wear.empty() && isOff(), g.told);

    anew(), g.faultIn = 1;
    std::string why;
    check("a page reads the gun: not readable, said once", !gunsmith::read(kPistol, &why) && why == "the game's inventory call faulted - switched off for this session" && told(off) && lines(g.log) == 1);
    g.told.clear(), why.clear();
    check("after that the game is not asked again", !gunsmith::read(kPistol, &why) && !why.empty() && g.told.empty() && lines(g.log) == 1 && isOff());
    anew(), gunsmith::fit(kLongMag, kMag, "Long", false), g.faultIn = 1, gunsmith::read(kPistol, nullptr);
    check("a page reads it in the middle of a job: that is over, too", !gunsmith::busy() && told(off) && isOff(), g.told);

    for (const uint64_t native : {0xAB6883F352096D4Dull, 0x465FE2ABC5781BB4ull}) {  // drawing, and what is in the hand
        anew();
        gunsmith::fit(kLongMag, kMag, "Long", false);
        g.faulty = native;
        check("a fault of the natives for the hand", run() > 0 && told(off) && holds(g.log, "0xC0000005") && isOff(), g.told + g.log);
    }
    int probed = 0;
    for (;; ++probed) {  // the measurement asks more than anybody else
        anew(), g.faultIn = probed, gunsmith::probe(kPistol, "test");
        if (g.faultIn >= 0) break;
        if (!check("a fault while it is measured: told, and no more jobs", told(off) && isOff() && g.wear.empty(), std::to_string(probed) + ": " + g.told + g.log)) break;
    }
    check("the measurement asks many times", probed > 20, std::to_string(probed));
    anew(), g.faultIn = 0, vinco::bag::worn(kInventory, nameOf(kGun));
    check("somebody else's fault is not ours", begun(gunsmith::fit(kLongMag, kMag, "Long", false)) && run() > 0 && told("Long: fitted"), g.told);
}

// A named version with other places than the normal base part: a light, and no muzzle.
constexpr uint32_t kLight = goods::joaat("slotid_weaponmod_pistol_service_light"), kGuard = goods::joaat("slotid_weaponmod_autorifle_assault_hguard"),
                   kLamp = goods::joaat("sample_lamp");
void readAnew(sample::Game& game) {
    game.use(), goods::startAnew();
    g.playing = true;
    for (uint64_t ms = 0; ms < 20000 && goods::state() != goods::State::ready; ms += 50) goods::tick(ms);
    check("the changed goods are read", goods::state() == goods::State::ready);
}
void versions(sample::Game& usual) {
    const auto has = [](const std::vector<goods::WeaponPlace>& places, uint32_t slot) { return std::any_of(places.begin(), places.end(), [&](const auto& p) { return p.slot == slot; }); };
    sample::Game game;
    for (sample::Item& i : game.items)
        if (i.hash == kHarbour) i.offers.push_back(kLight), i.offers.erase(std::remove(i.offers.begin(), i.offers.end(), kMuzzle), i.offers.end());
    sample::Item lamp;
    lamp.hash = kLamp, lamp.cls = goods::cls::weaponPart, lamp.type = 0x7701, lamp.tags = {0x29C82683}, lamp.fits = {kLight}, lamp.labels = {{goods::label::name, "Lamp"}};
    game.items.push_back(lamp);
    readAnew(game);
    anew();
    auto gun = gunsmith::read(kPistol, nullptr);
    check("places: those of the normal part", gun && has(gunsmith::placesOn(*gun), kMuzzle) && !has(gunsmith::placesOn(*gun), kLight));
    check("a place only the version has: refused without it", gunsmith::fit(kLamp, kLight, "Lamp", false).text == "Lamp: the gun has no slot for this part" && !gunsmith::busy());
    g.add(kHarbour, kKit, kGun, true), g.things[kGunKit].worn = false;
    gun = gunsmith::read(kPistol, nullptr);
    check("places: those of the version that is on", gun && !has(gunsmith::placesOn(*gun), kMuzzle) && has(gunsmith::placesOn(*gun), kLight) && has(gunsmith::placesOn(*gun), kKit));
    const vinco::Answer a = gunsmith::fit(kSuppressor, kMuzzle, "It", false);
    check("a place the version lacks: refused, not booked", a.outcome == Outcome::refused && a.text == "It: the gun has no slot for this part" && !gunsmith::busy() && !g.bookings, a.text);
    check("a place only the version has: fitted onto it", begun(gunsmith::fit(kLamp, kLight, "Lamp", false)) && run() > 0 && g.askedOwner == nameOf(kGunKit + 5) && told("Lamp: fitted"), g.told);

    // The list does not know the normal part: two base parts without a name, none under the game's usual word.
    sample::Game odd;
    constexpr uint32_t kPlain = 0x77001, kOther = 0x77002;
    sample::Item other;
    for (sample::Item& i : odd.items)
        if (i.hash == kBase) i.hash = kPlain, other = i;
    other.hash = kOther, odd.items.push_back(other);
    readAnew(odd);
    anew(), g.things[kGunKit].goods = kPlain;
    gun = gunsmith::read(kPistol, nullptr);
    check("normal part: not known to the list, but it is on the gun", gun && !gun->standard && gunsmith::normalPart(*gun) == kPlain);
    check("and it is never taken off", gunsmith::fit(kPlain, kKit, "It", true).text == "This is the standard part: pick another one instead.");
    const int harbour = g.add(kHarbour, kKit, kGun, true);
    g.things[kGunKit].worn = false;
    check("a version comes off, back to the part that lies with the gun", begun(gunsmith::fit(kHarbour, kKit, "Harbour", true)) && run() > 0 && worn(kGunKit) && !worn(harbour) && !g.bookings &&
                                                                               told("Normal version: fitted"), g.told);
    g.things[kGunKit].there = false, g.things[static_cast<std::size_t>(harbour)].worn = true, g.told.clear();
    const vinco::Answer none = gunsmith::fit(kHarbour, kKit, "Harbour", true);
    check("no normal part anywhere: said as it is", none.outcome == Outcome::refused && none.text == "The normal version of this gun is not known: pick another version instead." && !gunsmith::busy() &&
                                                        worn(harbour), none.text);
    readAnew(usual);
    gun = gunsmith::read(kPistol, nullptr);
    check("normal part: the one of the list", gun && gunsmith::normalPart(*gun) == kBase);
}

// The tab of a place in the weapon workshop must not depend on the player's language.
void tabs(sample::Game& usual) {
    using namespace vhslots;
    const auto tab = [](uint32_t slot, const char* words) { return tabOfPlace(goods::placeWords(slot), words); };
    const auto place = [](const char* what) { return goods::joaat((std::string("slotid_weaponmod_") + what).c_str()); };
    check("tab: a handguard in German and Spanish", tab(kGuard, "handschutz") == HANDGUARD && tab(kGuard, "guardamanos") == HANDGUARD && tab(kGuard, "") == HANDGUARD);
    check("tab: other places by the game's word", tab(place("smg_compact_stock_default"), "schulterst\xC3\xBCtze") == STOCK && tab(place("shotgun_pumpaction_forend"), "vorderschaft") == HANDGUARD &&
                                                      tab(place("pistol_service_slide"), "schlitten") == MORE && tab(place("pistol_service_magwell"), "") == MAGAZINE);
    check("tab: a place without a known word by its name", !*goods::placeWords(0x1234) && !*goods::placeWords(0) && tab(0x1234, "rail plate") == RAIL && tab(0x1234, "?") == MORE);
    check("the name of a place: none", goods::placeName(kGuard).empty() && goods::placeName(0).empty());
    usual.words[kGuard] = "Handschutz";
    check("the name of a place: its number is that of its text", goods::placeName(kGuard) == "Handschutz");
    usual.words.erase(kGuard);
}

// ---- The page of goods ------------------------------------------------------------------------------------------------
std::string names(const std::vector<uint32_t>& list) {
    std::string text;
    for (const uint32_t item : list) text += (text.empty() ? "" : ", ") + goodspage::nameOf(item);
    return text;
}
void page() {
    const int food = static_cast<int>(goods::Group::food), cards = static_cast<int>(goods::Group::cards);
    const std::string nameless = "no name in the game (" + goods::hashText(goods::joaat("sample_nameless_drink")) + ")";
    goodspage::List list;
    check("goods: before it starts", list.done() && list.nothing() && list.next().empty());
    list.start(food);
    const auto all = list.next();
    check("goods: a group by name, those without a name last", names(all) == "Apple, \xC3\x89" "clair, Water, " + nameless && list.done() && !list.nothing(), names(all));
    list.start(food, {sample::kApple, goods::joaat("sample_nameless_drink")});
    check("goods: only what you don't have", names(list.next()) == "\xC3\x89" "clair, Water" && list.done() && !list.nothing());
    list.start(cards);
    const auto first = list.next(2);
    check("goods: a part at a time", first.size() == 2 && !list.done() && list.next(2).size() == 1 && list.done() && list.inGroup() == 3 && list.next().empty());
    list.start(food, goodspage::Held(all.begin(), all.end()));
    check("goods: you have them all", list.next().empty() && list.nothing());
    list.start(99);
    check("goods: a group that is not there", list.next().empty() && list.nothing());
    check("goods: what is said about one", goodspage::aboutOf(sample::kApple) == "Red and sweet." && goodspage::aboutOf(goods::joaat("sample_card_gull")) == "Birds." &&
                                              goodspage::aboutOf(goods::joaat("sample_water")).empty());

    anew();
    const int pocket = g.add(0x900, 1, kYou);
    g.add(sample::kApple, 1, pocket, false, 3), g.add(goods::joaat("sample_water"), 1, kHer), g.add(goods::joaat("sample_eclair"), 1, kYou, false, 0), g.add(goods::joaat("sample_pass"), 1, kRoot);
    auto held = goodspage::held();
    check("have: yours and what belongs to nobody", held && held->count(sample::kApple) && held->count(goods::joaat("sample_pass")));
    check("have: not hers, and not a stack of 0", held && !held->count(goods::joaat("sample_water")) && !held->count(goods::joaat("sample_eclair")));
    g.who = 1, held = goodspage::held();
    check("have: as Lucia the other way round", held && !held->count(sample::kApple) && held->count(goods::joaat("sample_water")));
    g.who = -1, held = goodspage::held();
    check("have: in another body whatever is there", held && held->count(sample::kApple) && held->count(goods::joaat("sample_water")));
    g.open = false;
    check("have: cannot be read", !goodspage::held());

    sample::Game big;  // a group longer than one tick may take
    for (int n = 0; n < 700; ++n) {
        sample::Item i;
        i.hash = goods::joaat(("sample dish " + std::to_string(n)).c_str()), i.cls = goods::cls::consumable, i.type = goods::type::food;
        i.labels.push_back({goods::label::name, "Dish " + std::to_string(n)});
        big.items.push_back(std::move(i));
    }
    g.open = true, big.use(), goods::startAnew();
    for (uint64_t ms = 0; ms < 20000 && goods::state() != goods::State::ready; ms += 50) goods::tick(ms);
    list.start(food);
    check("goods: 700 in three ticks", list.next().size() == 300 && list.next().size() == 300 && !list.done() && list.next().size() == 104 && list.done());
    list.start(food), list.next();
    goods::startAnew();  // the game's list goes while the page is still at work on it
    check("goods: a list that is under way keeps what it began with", !goods::list() && list.next().size() == 300 && list.next().size() == 104);
}

// Rows made while their words were still being looked up get them later: the way the page does it (menu/forward/K4.pages.inc).
void lateWords() {
    constexpr int kDishes = 601;
    sample::Game big;
    big.items.erase(std::remove_if(big.items.begin(), big.items.end(), [](const sample::Item& i) { return i.type == goods::type::food; }), big.items.end());
    for (int n = 0; n < kDishes; ++n) {
        sample::Item i;
        i.hash = goods::joaat(("sample dish " + std::to_string(n)).c_str()), i.cls = goods::cls::consumable, i.type = goods::type::food;
        i.labels = {{goods::label::name, "Dish " + std::to_string(n)}, {goods::label::description, "About dish " + std::to_string(n)}};
        big.items.push_back(std::move(i));
    }
    readAnew(big);
    const auto about = [](uint32_t dish) { return goods::list()->label(dish, goods::label::description); };
    for (int n = 0; n < kDishes; ++n)
        if (n % 3) big.late.insert(about(goods::joaat(("sample dish " + std::to_string(n)).c_str())));
    const std::size_t missing = big.late.size();
    const unsigned version = goods::version();

    std::vector<std::string> rows;
    std::vector<uint32_t> shown;
    goodspage::List list;
    goodspage::Late late;
    list.start(static_cast<int>(goods::Group::food));
    while (!list.done())
        for (const uint32_t item : list.next()) rows.push_back(goodspage::aboutOf(item)), shown.push_back(item), late.made(rows.size() - 1, item);
    const auto without = [&] { return static_cast<std::size_t>(std::count(rows.begin(), rows.end(), std::string())); };
    check("late: rows without their words are noted", rows.size() == kDishes && without() == missing && late.count() == missing && missing == 400);
    check("late: nothing has come", late.come().empty() && late.come().empty() && late.count() == missing);
    int ticksUsed = 0;
    bool few = true;
    for (; late.count() && ticksUsed < 100; ++ticksUsed) {
        for (int n = 0; n < 50 && !big.late.empty(); ++n) big.late.erase(std::next(big.late.begin(), static_cast<std::ptrdiff_t>(big.late.size() / 2)));
        const auto come = late.come();
        few &= come.size() <= goodspage::kAtOnce;
        for (const auto& row : come) rows[row.at] = goodspage::aboutOf(row.goods), late.made(row.at, row.goods);
    }
    bool right = !without();
    for (std::size_t n = 0; right && n < rows.size(); ++n) right = rows[n] == goods::about(shown[n]);
    check("late: every row has its own words in the end", right && few && ticksUsed < 20, std::to_string(ticksUsed) + " ticks, " + std::to_string(without()) + " without");
    check("late: though the list says nothing of it", goods::version() == version);
    big.late.insert(about(shown[5])), late.made(5, shown[5]), late.made(6, shown[6]);
    check("late: only what waits is noted", late.count() == 1);
    late.clear();
    check("late: a new page begins with none", !late.count() && late.come().empty());
    goods::startAnew();
    check("late: without a list nothing waits", !goodspage::wordsWait(shown[5]));
}

// Where the chosen row is after a page was made anew.
void stays() {
    goodspage::Stays s;
    check("stays: the first rows", s.follow({1, 2, 3, 4, 5, 6}, 9) == 5 && s.follow({}, 5) == 0 && s.follow({1, 2, 3, 4, 5, 6}, 0) == 0);
    check("stays: with its row, wherever that is now", s.follow({9, 1, 2, 3, 4, 5, 6}, 3) == 4 && s.follow({4, 3, 9, 1, 5, 6}, 4) == 0);
    check("stays: gone, the next one", s.follow({4, 9, 5, 6}, 1) == 1 && s.follow({4, 6}, 1) == 1);
    check("stays: nothing after it, the one before", s.follow({7, 4, 8}, 1) == 1 && s.follow({1, 2, 3}, 2) == 2);
    check("stays: back when the rows are", s.follow({1, 50}, 2, true) == 0 && s.follow({1, 51}, 0, true) == 0 && s.follow({1, 2, 3}, 0) == 2);
    check("stays: but not when you chose another one", s.follow({1, 50}, 2, true) == 0 && s.follow({1, 2, 3, 50}, 1) == 3);
}

}  // namespace

// ---- The pages themselves ---------------------------------------------------------------------------------------------
// menu/forward/K4.*.inc as the menu pulls them in, between small stand-ins for what they use of it.
namespace {
enum { ITEMS_P, WEAPON_CUSTOM_P };
MenuBook g_book{std::vector<MenuSheet>(2), {ITEMS_P}, std::vector<int>(2)};
struct { bool open = false; int page = 0, item = 0; } g_confirm;
MenuRow risky(MenuRow i, std::string risk, std::string question = "") { return i.held.reach = std::move(risk), i.held.question = std::move(question), i; }
std::string wsHex(uint32_t n) { return goods::hashText(n); }
void tellAnswer(const vinco::Answer& a) { g.told += a.text; }
namespace vhx { void topUpFood() {} }
namespace vhports {
struct WmWeapon {};
const WmWeapon* wmWeapon(uint32_t, uint32_t = 0) { return nullptr; }
const std::vector<const char*> kItemCats = {"Food and drinks", "Health and boosts"};
int g_itemCat = 0, g_itemAmount = 0, g_itemShow = 0;
bool g_itemsDirty = false;
std::string g_given;
void giveItem(uint32_t, const std::string& name) { g_given = name, g_itemsDirty = true; }  // as K2.items.inc does it
#include "../menu/forward/K4.gun.inc"
#include "../menu/forward/K4.fit.inc"
}  // namespace vhports
#include "../menu/forward/K4.pages.inc"

std::vector<MenuRow>& rows(int page) { return g_book.sheets[static_cast<std::size_t>(page)].rows; }
const MenuRow* row(int page, const std::string& label) {
    for (const MenuRow& i : rows(page))
        if (i.caption == label) return &i;
    return nullptr;
}
void look() {  // as tickPorts() does it for the page of the gun
    vhports::g_wmWeapon = gunsmith::inHand(), vhports::g_wmDirty = false;
    vhports::g_wmGunOk = vhports::readGun(vhports::g_wmWeapon, &vhports::g_wmGun, &vhports::g_wmGunWhy);
    buildWeaponCustomPage();
}
void goodsPage() {
    sample::Game big;
    for (int n = 0; n < 700; ++n) {
        sample::Item i;
        i.hash = goods::joaat(("sample dish " + std::to_string(n)).c_str()), i.cls = goods::cls::consumable, i.type = goods::type::food;
        i.labels = {{goods::label::name, "Dish " + std::to_string(n)}, {goods::label::description, "About dish " + std::to_string(n) + "."}};
        big.items.push_back(std::move(i));
    }
    readAnew(big);
    anew();
    for (int n = 0; n < 700; ++n) big.late.insert(goods::list()->label(goods::joaat(("sample dish " + std::to_string(n)).c_str()), goods::label::description));
    const auto right = [] {
        int with = 0;
        for (const MenuRow& i : rows(ITEMS_P))
            with += i.caption.rfind("Dish ", 0) == 0 && i.button.run && !i.held.question.empty() && holds(i.help, ("About dish " + i.caption.substr(5) + ". Item 0x").c_str());
        return with;
    };
    buildItemsPage();
    for (int n = 0; n < 5; ++n) vhports::tickPages(1000);
    check("page of goods: all rows, still without their descriptions", rows(ITEMS_P).size() == 4 + 704 && right() == 0, std::to_string(rows(ITEMS_P).size()));
    for (int n = 0; n < 300; ++n) big.late.erase(big.late.begin());
    for (int n = 0; n < 5; ++n) vhports::tickPages(1000);
    check("page of goods: a row gets its description when it is there", right() == 300, std::to_string(right()));
    big.late.clear();
    for (int n = 0; n < 5; ++n) vhports::tickPages(1000);
    check("page of goods: in the end every one", right() == 700 && rows(ITEMS_P).size() == 4 + 704, std::to_string(right()));
}
// Rows of a long category that is made anew: the one you are on and the one a question is open about.
void sameRow() {
    constexpr int kDishes = 517;
    sample::Game big;
    const auto hash = [](int n) { return goods::joaat(("sample dish " + std::to_string(n)).c_str()); };
    for (int n = 0; n < kDishes; ++n) {
        sample::Item i;
        i.hash = hash(n), i.cls = goods::cls::consumable, i.type = goods::type::food;
        i.labels = {{goods::label::name, "Dish " + std::to_string(n)}};
        big.items.push_back(std::move(i));
    }
    readAnew(big), anew();
    int& at = g_book.chosen[ITEMS_P];
    const auto tick = [&at] {  // tickPorts(), then the menu's draw()
        vhports::tickPages(1000);
        if (vhports::g_itemsDirty) vhports::g_itemsDirty = false, buildItemsPage();
        at = std::clamp(at, 0, static_cast<int>(rows(ITEMS_P).size()) - 1);
    };
    const auto ticks = [&tick] { for (int n = 0; n < 5; ++n) tick(); };
    const auto on = [&at] { return rows(ITEMS_P)[static_cast<std::size_t>(at)].caption; };
    vhports::g_itemShow = 0, vhports::g_itemsDirty = true, ticks();
    const std::size_t all = rows(ITEMS_P).size();
    at = 450;
    const std::string dish = on();
    bool same = all > 500;
    rows(ITEMS_P)[450].button.run();
    for (int n = 0; n < 5; ++n) tick(), same &= on() == dish && rows(ITEMS_P).size() == all;
    check("page of goods: giving one far down the list leaves you on its row", same && vhports::g_given == dish, dish + " / " + on());
    vhports::g_itemsDirty = true, tick(), vhports::g_itemsDirty = true, tick();
    check("page of goods: also when it is asked for again before it was complete", on() == dish && rows(ITEMS_P).size() == all);

    vhports::g_itemShow = 1, vhports::g_itemsDirty = true, ticks();
    check("page of goods: only what you don't have, on the same row", on() == dish && rows(ITEMS_P).size() == all);
    const auto got = [&](int row) { g.add(goods::inGroup(static_cast<int>(goods::Group::food))[static_cast<std::size_t>(row) - 4], 1, kYou); };
    ledger::g_books = true, tick(), got(4);
    at = 20;
    const std::string asked = on(), question = rows(ITEMS_P)[20].held.question;
    g_confirm = {true, ITEMS_P, 20};
    ledger::g_books = false, ticks();
    check("page of goods: a question stays about its goods when a booking is over", on() == asked && rows(ITEMS_P)[20].held.question == question && holds(question, asked.c_str()), question + " / " + on());
    g_confirm.open = false, rows(ITEMS_P)[20].button.run();  // "yes"
    check("page of goods: yes gives what was asked", vhports::g_given == asked, vhports::g_given);
    ticks();
    check("page of goods: then the new list comes, and you stay on the row", rows(ITEMS_P).size() == all - 1 && at == 19 && on() == asked, on());
    const std::string next = rows(ITEMS_P)[20].caption;
    ledger::g_books = true, tick(), g.add(goods::inGroup(static_cast<int>(goods::Group::food))[16], 1, kYou), ledger::g_books = false, ticks();
    check("page of goods: the row you are on goes, the next one is chosen", rows(ITEMS_P).size() == all - 2 && on() == next, on());

    at = 300;
    const std::string there = on();
    readAnew(big);
    goods::startAnew(), vhports::g_itemsDirty = true, tick();
    check("page of goods: no list for a moment", rows(ITEMS_P).size() == 5 && at < 5);
    for (uint64_t ms = 0; ms < 20000 && goods::state() != goods::State::ready; ms += 50) goods::tick(ms);
    vhports::g_itemsDirty = true, ticks();
    check("page of goods: back on the row when it is there again", on() == there, on());
    vhports::g_itemShow = 0, at = 0, vhports::g_itemsDirty = true, ticks();
}
// The menu shows "Testing" beside a row: it cannot read that from a text in another language.
void marked(const char* source) {
    vhlang::load(source);
    check("the languages are there", vhlang::entries(1) > 0 && vhlang::entries(2) > 0);
    for (int l = 0; l < 3; ++l) {
        vhlang::current() = l, vhports::g_itemsDirty = false, buildItemsPage();
        for (int n = 0; n < 3; ++n) vhports::tickPages(1000);
        g.hand = kPistol, look();
        int of = 0, with = 0;
        for (const MenuRow& i : rows(ITEMS_P))
            if (i.button.run && holds(i.help, "0x")) ++of, with += i.testing;
        for (const MenuRow& i : rows(WEAPON_CUSTOM_P))
            if (i.button.run) ++of, with += i.testing;
        check("rows that change the save are marked as in testing, language " + std::to_string(l), of > 5 && with == of, std::to_string(with) + " of " + std::to_string(of));
    }
    vhlang::current() = 0, buildItemsPage(), look();
}
void gunPage(sample::Game& usual) {
    sample::Game game;
    for (sample::Item& i : game.items)
        if (i.hash == kHarbour)
            i.offers.push_back(kLight), i.offers.erase(std::remove_if(i.offers.begin(), i.offers.end(), [](uint32_t s) { return s == kMuzzle || s == kMag; }), i.offers.end()), i.labels.push_back({goods::label::description, "From the harbour."});
    sample::Item lamp;
    lamp.hash = kLamp, lamp.cls = goods::cls::weaponPart, lamp.type = 0x7701, lamp.tags = {0x29C82683}, lamp.fits = {kLight}, lamp.labels = {{goods::label::name, "Lamp"}};
    game.items.push_back(lamp);
    readAnew(game);
    const auto option = [](const char* begins) {
        const MenuRow* const i = row(WEAPON_CUSTOM_P, "Slot");
        for (std::size_t n = 0; i && n < i->oneOf.texts.size(); ++n)
            if (i->oneOf.texts[n].rfind(begins, 0) == 0) return static_cast<int>(n);
        return -1;
    };
    const auto choose = [](int n) {
        vhports::g_wmSlot = n;
        if (const MenuRow* const i = row(WEAPON_CUSTOM_P, "Slot")) std::function<void(int)>(i->oneOf.then)(n);
        look();
    };
    anew(), look();
    check("page of the gun: the places of the normal part", option("Muzzle") >= 0 && option("Light") < 0);
    choose(option("Unique versions"));
    check("page of the gun: its versions, and the way back", row(WEAPON_CUSTOM_P, "Harbour pistol") && row(WEAPON_CUSTOM_P, "[ON] Normal version"));
    const uint32_t about = goods::list()->label(kHarbour, goods::label::description);
    game.late.insert(about), look();
    const MenuRow* version = row(WEAPON_CUSTOM_P, "Harbour pistol");
    vhports::tickPages(1000);
    check("page of the gun: a description that is still to come", version && !holds(version->help, "From the harbour.") && !vhports::g_wmDirty);
    game.late.clear(), vhports::tickPages(1000);
    check("page of the gun: made anew when it is there", vhports::g_wmDirty && (look(), version = row(WEAPON_CUSTOM_P, "Harbour pistol")) && holds(version->help, "From the harbour."));
    g.add(kHarbour, kKit, kGun, true), g.things[kGunKit].worn = false, look();
    check("page of the gun: those of the version that is on", option("Muzzle") < 0 && option("Light") >= 0);
    check("page of the gun: the same place stays chosen", vhports::g_wmSlot == option("Unique versions") && row(WEAPON_CUSTOM_P, "[ON] Harbour pistol") && row(WEAPON_CUSTOM_P, "Normal version"));
    choose(option("Frame colour"));
    const int before = vhports::g_wmSlot;
    g.things[kGunKit].worn = true, g.things.back().worn = false, look();
    check("page of the gun: also where another number of places stands before it", before >= 0 && vhports::g_wmSlot != before && vhports::g_wmSlot == option("Frame colour"), std::to_string(before));
    g.things[kGunKit].worn = false, g.things.back().worn = true, look();
    choose(option("Light"));
    check("page of the gun: a part only this version takes", row(WEAPON_CUSTOM_P, "Lamp") != nullptr);

    choose(option("Unique versions"));
    int& at = g_book.chosen[WEAPON_CUSTOM_P];
    const auto to = [&at](const char* label) { at = static_cast<int>(row(WEAPON_CUSTOM_P, label) - rows(WEAPON_CUSTOM_P).data()); };
    to("Normal version");
    const int asked = at;
    g_confirm = {true, WEAPON_CUSTOM_P, asked}, vhports::g_wmGunOk = false, vhports::g_wmDirty = false, buildWeaponCustomPage();  // another number of rows above
    check("page of the gun: a question stays about its part", rows(WEAPON_CUSTOM_P)[static_cast<std::size_t>(asked)].caption == "Normal version" && vhports::g_wmDirty);
    g_confirm.open = false, buildWeaponCustomPage();
    check("page of the gun: the new rows come after it, and you stay on yours", at == asked + 1 && rows(WEAPON_CUSTOM_P)[static_cast<std::size_t>(at)].caption == "Normal version", std::to_string(at));
    look();
    const MenuRow part = *row(WEAPON_CUSTOM_P, "Normal version");
    g.hand = 0, g.told.clear(), part.button.run();
    check("page of the gun: its rows are for this gun only", holds(g.told, "take the weapon in your hands first") && !gunsmith::busy(), g.told);
    look(), g.hand = kPistol, look();
    check("page of the gun: put away and drawn again, the same row", rows(WEAPON_CUSTOM_P)[static_cast<std::size_t>(at)].caption == "Normal version", std::to_string(at));
    part.button.run();
    const bool begun = gunsmith::busy();
    g.hand = 0, g.told.clear(), part.button.run();  // the gun is out of your hand in the middle of a job
    check("page of the gun: pressed again while a part goes on", begun && holds(g.told, "still being fitted"), g.told);
    anew(), look();
    readAnew(usual);
}
}  // namespace

int main(int argc, char** argv) {
    VincoHook table = vtest::makeHook();
    table.callNative = native;
    vinco::hook = &table;
    sample::Game game;
    game.use();
    g.playing = true;
    for (uint64_t ms = 0; ms < 20000 && goods::state() != goods::State::ready; ms += 50) goods::tick(ms);
    if (!check("the made-up goods are read", goods::state() == goods::State::ready)) return vtest::finish("gunsmithtest");
    reading();
    silent();
    moments();
    measuring(game);
    refused();
    fitting();
    answers();
    stopping();
    handsBack();
    faults();
    versions(game);
    tabs(game);
    page();
    lateWords();
    stays();
    goodsPage();
    sameRow();
    marked(argc > 1 ? argv[1] : ".");
    gunPage(game);
    return vtest::finish("gunsmithtest");
}
