#include "gunsmith.h"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include "../../sdk/vinco/calls.h"
#include "../../sdk/vinco/invoke.h"
#include "../../sdk/vinco/natives.h"
#include "../fault_guard.h"
#include "../game/goods.h"
#include "../game/ledger.h"
#include "../host.h"

namespace vinco::gunsmith {
namespace {

constexpr const char* kWho = "Customize weapon";
constexpr uint64_t kWear = 0x7AD89F2F8CBCEE1Dull;  // the native that puts a thing on and takes it off; bag.cpp calls it
constexpr uint64_t kStep = 100;                      // ms between two looks
constexpr uint64_t kOtherGun = 300;                  // so long another weapon has to be in the hand before it counts
constexpr uint64_t kSaveTakes = 15000, kSceneTakes = 15000;
constexpr const char* kFaulted = "the game's inventory call faulted - switched off for this session";
constexpr int kFindTries = 20, kWearTries = 10;
constexpr std::size_t kMostLeft = 64;  // so many places are remembered, see remember()

struct Job {
    Phase phase = Phase::idle;
    uint32_t weapon = 0, part = 0, slot = 0;
    std::string name;
    bool takeOff = false, booked = false;
    Ped you;
    int who = -1;
    Guid owner, guid;  // where the part belongs, and the part itself once it is there
    Guid before;       // what counted as fitted in its place though the game did not call it worn
    int tries = 0;
    uint64_t next = 0, otherSince = 0, savingSince = 0, awaySince = 0;
    std::string log;
};
Job g_job;
struct {
    Ped you;
    std::vector<Left> places;
} g_left;  // for settle(): what this session's jobs left in which place
bool g_broken = false;  // the game's code faulted: no more jobs in this session
bool g_blind = false;   // it did so while the gun was looked at: no more looking either
std::string g_refusal;  // what the last fit() said when it began nothing
// Faults in the game's code are counted, and what counts is whether there are more than when our turn began: a good call after a bad one
// leaves nothing to see in vinco::lastCall.
struct {
    unsigned before = 0;                 // of the inventory's natives, until this turn
    uint32_t code = 0;                   // of the natives for the weapon in the hand, in this turn
} g_faults;

bool carried(uint32_t slot) { return std::find(std::begin(kCarried), std::end(kCarried), slot) != std::end(kCarried); }
bool below(const Bag& bag, const Bag::Thing& thing, const Bag::Thing& top) {
    const Bag::Thing* t = &thing;
    for (int up = 0; up < 16 && t; ++up, t = bag.ownerOf(*t))
        if (t->at == top.at) return true;
    return false;
}
const Part* named(const Gun& gun, const Guid& guid) {
    const auto it = std::find_if(gun.parts.begin(), gun.parts.end(), [&](const Part& p) { return p.guid == guid; });
    return it == gun.parts.end() ? nullptr : &*it;
}
// The part itself, where it belongs: in this owner and this place. A worn one before one that only lies there.
const Part* lying(const Gun& gun, uint32_t part, uint32_t slot, const Guid& owner) {
    const Part* found = nullptr;
    for (const Part& p : gun.parts)
        if (p.goods == part && p.slot == slot && p.owner == owner && (!found || (p.worn && !found->worn))) found = &p;
    return found;
}
Guid ownerFor(const Gun& gun, uint32_t slot) {
    const Part* const base = slot == gun.own ? nullptr : basePart(gun);
    return base ? base->guid : gun.guid;
}
bool onOther(const Gun& gun, const Part& p, const Part* base) {  // it hangs on a version that is off, and that one keeps its parts
    const Part* under = &p;  // on the gun itself
    while (under && under->level > 1) under = named(gun, under->owner);
    return base && under && under->slot == gun.own && under->guid != base->guid;
}
std::string number(uint32_t n) { return goods::hashText(n); }
Answer say(Outcome outcome, const std::string& text) { return {outcome, 0, std::string(kWho) + ": " + text}; }

const char* notNow() {  // null: now is fine
    switch (host::away()) {
    case host::Away::loading: return "not while the game loads";
    case host::Away::scene: return "not during a scene of the game";
    default: return host::gameIsSaving() ? "not while the game saves" : nullptr;
    }
}
const std::vector<Left>& leftByUs() {
    if (g_left.you != host::me()) g_left.you = host::me(), g_left.places.clear();
    return g_left.places;
}
void remember(const Guid& owner, uint32_t slot, const Guid& on) {
    leftByUs();
    std::vector<Left>& all = g_left.places;  // the newest last
    const auto known = std::find_if(all.begin(), all.end(), [&](const Left& l) { return l.owner == owner && l.slot == slot; });
    if (known != all.end()) {
        std::rotate(known, known + 1, all.end());
        all.back().on = on;
        return;
    }
    if (all.size() >= kMostLeft) all.erase(all.begin());
    all.push_back({owner, slot, on});
}

void turnBegins() { g_faults = {bag::faults().count, 0}; }
void heed() {  // right after a native for the weapon in the hand
    if (vinco::lastCall == VINCO_CALL_FAULT) g_faults.code = vinco::lastFault ? vinco::lastFault : ~0u;
}
std::string fault() {  // since the turn began, for the log; "": none
    const bag::Faults& in = bag::faults();
    char text[80];
    if (in.count != g_faults.before) snprintf(text, sizeof text, "exception 0x%08X in native 0x%016llX", in.code, static_cast<unsigned long long>(in.native));
    else if (g_faults.code) snprintf(text, sizeof text, "exception 0x%08X in a native for the weapon in the hand", g_faults.code);
    else return {};
    return text;
}
void draw(uint32_t weapon) { WEAPON::SET_CURRENT_PED_WEAPON(host::me(), weapon, TRUE, 0, FALSE, FALSE, 0), heed(); }

void end(const std::string& how, const std::string& text) {
    host::logLine("VINCO: customize weapon: " + g_job.log + "; " + how);
    g_job = {};
    host::notify(text);
}
void ends(const std::string& how) { end(how, g_job.name + ": " + how); }
bool faulted() {  // in a job, after calls of natives. True: the job is over, and there will be no other
    const std::string what = fault();
    if (what.empty()) return false;
    g_broken = g_blind = true, ::vhfault::guard(::vhfault::Guard::customizeWeapon);
    end("the game's code faulted: " + what, std::string(kWho) + ": " + kFaulted);
    return true;
}
bool faultedOutside() {  // the same without a job: the caller tells the player
    const std::string what = fault();
    if (what.empty()) return false;
    g_broken = g_blind = true, ::vhfault::guard(::vhfault::Guard::customizeWeapon);
    host::logLine("VINCO: customize weapon: the game's code faulted: " + what + "; switched off for this session");
    return true;
}
std::optional<Gun> readNow(uint32_t weapon, std::string* why) {  // whoever calls it asks for a fault afterwards
    const auto no = [why](const char* text) -> std::optional<Gun> {
        if (why) *why = text;
        return {};
    };
    if (!host::nativeExists(kWear)) return no("inventory natives missing");
    const int who = host::bodyWho();
    if (who < 0) return no("only as Jason or Lucia");
    const ledger::Access access = ledger::open(kWho);
    if (!access.ok) return no("no inventory");
    // The number the natives know, as look() below asks with it. access.id goes only to what reads the memory: see bag::inventoryId().
    const int id = bag::inventoryId();
    const auto worn = [id](const Guid& g) { return bag::faults().count == g_faults.before && bag::worn(id, g); };  // after a fault nothing more is asked
    std::optional<Gun> gun = gunIn(Bag::read(access.inv), who, weapon, goods::ownSlot(weapon), goods::standardPart(weapon), worn, why);
    if (!fault().empty()) return no(kFaulted);
    if (gun) settle(*gun, leftByUs());
    return gun;
}
void wear(uint64_t now) {
    Job& j = g_job;
    const int answer = bag::wear(bag::inventoryId(), j.guid, !j.takeOff, j.takeOff ? 0 : j.slot);
    if (faulted()) return;
    j.log += (j.takeOff ? "; taking off answered " : "; putting on answered ") + std::to_string(answer);
    j.phase = Phase::wearing, j.tries = 0, j.next = now + kStep;
}

void book(uint64_t now) {
    Job& j = g_job;
    const ledger::Access access = ledger::open(kWho);
    if (faulted()) return;
    if (!access.ok) return end("no inventory", access.text);
    ledger::In in;
    in.goods = j.part, in.amount = 1, in.owner = &j.owner, in.slot = j.slot;
    ledger::Result r = ledger::bookIn(access.inv, access.query, {in}, ledger::kReasonIn, ledger::Kind::parts);
    j.log += "; booking: " + (r.ok() ? "taken" : r.text) + ", " + std::to_string(r.rooms) + " rooms";
    if (r.what == ledger::Booked::full || r.what == ledger::Booked::refused) {
        const ledger::Result first = r;
        r = ledger::requestInto(j.part, 1, j.owner, j.slot, ledger::Kind::parts);
        j.log += "; request: " + (r.ok() ? "taken" : r.text);
        if (r.what == ledger::Booked::notReady) r = first;  // the inventory was there a moment ago: "load a save first" would send the player the wrong way
    }
    switch (r.what) {
    case ledger::Booked::done:
        j.log += ", transaction " + number(r.number);
        j.booked = true, j.tries = 0, j.next = now + kStep;
        return;
    case ledger::Booked::fault:
        g_broken = true;
        return end("the game's transaction faulted", ledger::stopped(kWho));
    case ledger::Booked::notHere: return end("other code", std::string(kWho) + ": game code differs - nothing changed");
    case ledger::Booked::noRoom: return ends("the gun has no slot for this part");
    case ledger::Booked::full:
    case ledger::Booked::refused: return ends("the game did not take it");
    default: return ends(r.text.empty() ? "the game did not take it" : r.text);
    }
}
void find(uint64_t now) {
    Job& j = g_job;
    const std::optional<Gun> gun = readNow(j.weapon, nullptr);
    if (faulted()) return;
    if (const Part* const p = gun ? lying(*gun, j.part, j.slot, j.owner) : nullptr) return j.guid = p->guid, wear(now);
    if (++j.tries >= kFindTries) return ends("booked, but it never showed on the gun");
    j.next = now + kStep;
}
void look(uint64_t now) {
    Job& j = g_job;
    const bool worn = bag::worn(bag::inventoryId(), j.guid);
    if (faulted()) return;
    if (worn == j.takeOff) {
        if (++j.tries >= kWearTries) return ends(j.takeOff ? "still on" : j.booked ? "booked but not fitted" : "the game did not take it");
        j.next = now + kStep;
        return;
    }
    // One worn part for each place: whatever else is worn there comes off. When a part goes on, also what only counted as fitted; when one
    // is taken off, that may be the very part that is back now.
    const std::optional<Gun> gun = readNow(j.weapon, nullptr);
    if (faulted()) return;
    if (gun) {
        std::vector<Guid> others = othersIn(*gun, j.slot, j.guid);
        if (!j.before.none() && j.before != j.guid && named(*gun, j.before) && std::find(others.begin(), others.end(), j.before) == others.end()) others.push_back(j.before);
        for (const Guid& other : others) {
            const Part* const p = named(*gun, other);
            if (j.takeOff && p && !p->said) continue;
            const int answer = bag::wear(bag::inventoryId(), other, false, 0);
            if (faulted()) return;
            j.log += "; off came " + number(p ? p->goods : 0) + ", answered " + std::to_string(answer);
        }
    }
    remember(j.owner, j.slot, j.takeOff ? Guid{} : j.guid);
    draw(kUnarmed);
    if (faulted()) return;
    j.phase = Phase::redrawing, j.next = now + kStep;
}
// The part is on, and we have emptied your hands: whatever comes now, the gun goes back into them as soon as you play. A save does not
// have to be waited for, nothing in it changes any more.
void drawAgain(uint64_t time) {
    Job& j = g_job;
    const char* const done = j.takeOff ? "taken off" : "fitted";
    if (host::away() != host::Away::no) {  // a scene, or a load that has begun
        if (!j.awaySince) j.awaySince = time;
        else if (time - j.awaySince > kSceneTakes) j.log += "; not drawn again, the scene goes on", ends(done);
        return;
    }
    j.awaySince = 0;
    if (time < j.next) return;
    const uint32_t now = inHand();
    const bool again = now == 0 || now == kUnarmed || now == j.weapon;  // you may have taken another one yourself
    if (again) draw(j.weapon);
    if (faulted()) return;
    j.log += again ? "; drawn again" : "; another weapon was drawn";
    ends(done);
}

}  // namespace

// ---- The gun ----------------------------------------------------------------------------------------------------------
std::optional<Gun> gunIn(const Bag& bag, int who, uint32_t weapon, uint32_t own, uint32_t standard, const IsWorn& worn, std::string* why) {
    const auto no = [why](const char* text) -> std::optional<Gun> {
        if (why) *why = text;
        return {};
    };
    if (why) why->clear();
    if (who != 0 && who != 1) return no("only as Jason or Lucia");
    const Bag::Thing* const you = bag.ok() ? bag.yours(who) : nullptr;
    if (!you) return no("no inventory");
    Gun gun;
    gun.weapon = weapon, gun.own = own, gun.standard = standard;
    const Bag::Thing* best = nullptr;
    int rank = -1;
    if (weapon != kUnarmed)
        for (const Bag::Thing* const t : bag.find(weapon)) {
            if (!below(bag, *t, *you)) continue;
            ++gun.copies;
            const int is = !carried(t->slot) ? 0 : rank < 2 && worn(t->guid) ? 2 : 1;
            if (is > rank) best = t, rank = is;
        }
    if (!best) return no("this weapon is not in your inventory");
    gun.slot = best->slot, gun.guid = best->guid;
    struct Open {
        const Bag::Thing* thing;
        int level;
        uint32_t top;
    };
    std::vector<Open> open{{best, 0, 0}};
    for (std::size_t n = 0; n < open.size(); ++n) {  // level by level
        const Open o = open[n];
        if (o.level == kDeepest) break;
        for (const Bag::Thing& t : bag.children(*o.thing)) {
            if (gun.parts.size() == kMostParts) break;
            const uint32_t top = o.level ? o.top : t.slot;
            const bool said = worn(t.guid);
            gun.parts.push_back({t.guid, o.thing->guid, t.goods, t.slot, top, o.level + 1, said, said});
            open.push_back({&t, o.level + 1, top});
        }
    }
    return gun;
}
void settle(Gun& gun, const std::vector<Left>& left) {
    const auto onGun = [&gun](const Part& p) { return gun.own && p.level == 1 && p.slot == gun.own; };
    for (Part& p : gun.parts) p.worn = p.said;
    const bool hasBase = std::any_of(gun.parts.begin(), gun.parts.end(), onGun);
    if (std::any_of(gun.parts.begin(), gun.parts.end(), [&](const Part& p) { return p.said && (!hasBase || onGun(p)); })) return;
    const auto decide = [&gun, &left](uint32_t slot, uint32_t standard, bool own, const Part* base) {
        std::vector<const Part*> done;  // one of each owner whose place it is
        for (const Part& first : gun.parts) {
            if (first.slot != slot || own != (first.level == 1 && slot == gun.own) || onOther(gun, first, base)) continue;
            if (std::any_of(done.begin(), done.end(), [&](const Part* p) { return p->owner == first.owner; })) continue;
            done.push_back(&first);
            std::vector<Part*> there;
            for (Part& p : gun.parts)
                if (p.slot == slot && p.owner == first.owner) there.push_back(&p);
            if (std::any_of(there.begin(), there.end(), [](const Part* p) { return p->said; })) continue;
            const auto with = [&there](const auto& is) {
                const auto at = std::find_if(there.begin(), there.end(), is);
                return at == there.end() ? nullptr : *at;
            };
            const auto ours = std::find_if(left.begin(), left.end(), [&](const Left& l) { return l.slot == slot && l.owner == first.owner; });
            if (ours != left.end() && ours->on.none()) continue;
            Part* on = ours == left.end() ? nullptr : with([&](const Part* p) { return p->guid == ours->on; });
            if (!on && standard) on = with([&](const Part* p) { return p->goods == standard; });
            if (!on && there.size() == 1) on = there.front();
            if (on) on->worn = true;
        }
    };
    if (gun.own) decide(gun.own, normalPart(gun), true, nullptr);  // first: which places there are depends on the base part
    const Part* const base = basePart(gun);
    for (const goods::WeaponPlace& place : placesOn(gun))
        if (!place.ownSlot) decide(place.slot, place.standard, false, base);
}
// Where a named version is on, the normal base part still lies with the gun. What hangs on that one is not on the gun you hold, so the
// worn one counts first, and the normal one only among equals.
const Part* basePart(const Gun& gun) {
    const Part* best = nullptr;
    int rank = -1;
    for (const Part& p : gun.parts) {
        if (p.level != 1 || !gun.own || p.slot != gun.own) continue;
        const int is = (p.worn ? 2 : 0) + (gun.standard && p.goods == gun.standard ? 1 : 0);
        if (is > rank) best = &p, rank = is;
    }
    return best;
}
const Part* inPlace(const Gun& gun, uint32_t slot) {
    const Part* const base = slot == gun.own ? nullptr : basePart(gun);
    const Part* best = nullptr;
    for (const Part& p : gun.parts) {
        if (p.slot != slot || !slot) continue;
        if (slot == gun.own ? p.level != 1 : base && p.owner != base->guid) continue;
        if (!best || (p.worn && !best->worn)) best = &p;
    }
    return best;
}
std::vector<Guid> othersIn(const Gun& gun, uint32_t slot, const Guid& stays) {
    std::vector<Guid> others;
    const Part* const base = slot == gun.own ? nullptr : basePart(gun);
    for (const Part& p : gun.parts) {
        if (p.worn && p.slot == slot && p.guid != stays && !onOther(gun, p, base)) others.push_back(p.guid);
    }
    return others;
}
uint32_t normalPart(const Gun& gun) {
    if (gun.standard || !gun.own) return gun.standard;
    const std::vector<uint32_t> named = goods::namedVersions(gun.weapon);
    const Part* best = nullptr;
    for (const Part& p : gun.parts) {
        if (p.level != 1 || p.slot != gun.own || std::find(named.begin(), named.end(), p.goods) != named.end()) continue;
        if (!best || (p.worn && !best->worn)) best = &p;
    }
    return best ? best->goods : 0;
}
std::vector<goods::WeaponPlace> placesOn(const Gun& gun) {
    const Part* const base = basePart(gun);
    return goods::placesOf(gun.weapon, base ? base->goods : 0);
}
std::optional<Gun> read(uint32_t weapon, std::string* why) {
    if (g_blind) {
        if (why) *why = kFaulted;
        return {};
    }
    turnBegins();
    std::optional<Gun> gun = readNow(weapon, why);
    if (busy()) faulted();
    else if (faultedOutside()) host::notify(std::string(kWho) + ": " + kFaulted);
    return gun;
}
uint32_t ownSlot(uint32_t weapon) { return goods::ownSlot(weapon); }
uint32_t inHand() {
    const Ped you = host::me();
    Out<Hash> weapon;
    if (!you.valid()) return 0;
    const bool any = WEAPON::GET_CURRENT_PED_WEAPON(you, weapon.cell(), 0, TRUE);
    heed();
    return any ? weapon.value() : 0;
}

// ---- For the release test ---------------------------------------------------------------------------------------------
int roundsIn(const std::string& name) {
    int n = 0;
    std::size_t at = name.find_first_of("0123456789");
    for (; at < name.size() && name[at] >= '0' && name[at] <= '9' && n < 1000; ++at) n = n * 10 + (name[at] - '0');
    return n < 1000 ? n : 0;
}
uint32_t unlike(const goods::WeaponPlace& place, uint32_t on, int rounds) {
    const uint32_t is = on ? on : place.standard;
    const goods::Change now = goods::changes(is);
    uint32_t best = 0;
    int rank = -1;
    for (const uint32_t part : place.parts) {
        if (!part || part == is) continue;
        const goods::Change c = goods::changes(part);
        const int holds = place.kind == goods::Kind::magazine ? roundsIn(goods::name(part)) : 0;
        const int differs = holds && holds != rounds ? 2 : c.handling != now.handling || c.accuracy != now.accuracy || c.range != now.range || c.damage != now.damage ? 1 : 0;
        if (differs > rank) best = part, rank = differs;
    }
    return best;
}
void probe(uint32_t weapon, const char* when) {
    const std::string head = std::string("probe: weapon part: ") + when + ": ";
    std::string why;
    const std::optional<Gun> gun = read(weapon, &why);  // says a fault itself, and after one nothing is asked
    const ledger::Access access = ledger::open(kWho);
    if (!gun || !access.ok) return host::logLine(head + "not read: " + (gun ? "no inventory" : why));
    turnBegins();
    const int id = bag::inventoryId(), inMemory = static_cast<int>(access.id);
    const Ped you = host::me();
    Object held = vh::invoke<Object>(0x650F4A03C4C6F56Cull, you, 0);  // GET_CURRENT_PED_WEAPON_ENTITY_INDEX
    heed();
    if (!held.valid()) held = vh::invoke<Object>(0x4BFA2EE339598764ull, you), heed();  // GET_WEAPON_OBJECT_FROM_PED
    const auto fine = [] { return fault().empty(); };  // after a fault nothing more is asked
    const auto word = [](bag::Word w) { return w == bag::Word::yes ? "yes" : w == bag::Word::no ? "no" : "unknown"; };
    const auto asked = [&](const Guid& guid) {  // the same question under both numbers of the inventory
        return std::string("worn ") + word(fine() ? bag::wornBy(id, guid) : bag::Word::unknown) + ", by the number in memory " + word(fine() ? bag::wornBy(inMemory, guid) : bag::Word::unknown);
    };
    host::logLine(head + goods::name(weapon) + " " + number(weapon) + ", " + std::to_string(WEAPON::GET_MAX_AMMO_IN_CLIP(you, weapon)) + " rounds, inventory " + number(static_cast<uint32_t>(id)) +
                  ", in memory " + number(access.id) + ", object in the hand " + (held.valid() ? "yes" : "no") + ", " + std::to_string(gun->parts.size()) + " parts");
    const Bag things = Bag::read(access.inv);
    const auto marked = [&things](const Guid& guid) {
        const Bag::Thing* const t = things.byName(guid);
        return std::string(", mark in memory ") + (!t ? "unknown" : Bag::marked(*t) ? "yes" : "no");
    };
    const Bag::Thing* const yours = things.yours(host::bodyWho());
    for (const Bag::Thing* const t : things.find(weapon))
        if (yours && below(things, *t, *yours))
            host::logLine(head + "copy in place " + number(t->slot) + (t->guid == gun->guid ? " (this one is read)" : "") + ": " + asked(t->guid) + marked(t->guid) + ", holds " +
                          std::to_string(things.children(*t).size()));
    for (const Part& p : gun->parts) {
        std::string out = head + number(p.goods) + " " + goods::name(p.goods) + ", place " + number(p.slot) + ", level " + std::to_string(p.level) + ": " + (p.worn ? "counts as fitted" : "does not count") + "; " +
                           asked(p.guid) + marked(p.guid);
        Guid owner, found;
        bag::Record r{};
        if (fine() && bag::nativeName(id, p.owner, &owner)) {
            const bool there = bag::nameOf(id, owner, p.goods, p.slot, &found);
            out += std::string(", found by its goods ") + (!there ? "no" : sameName(found, p.guid) ? "yes" : "another one");
            std::string child = "not there";
            for (int n = 0; fine() && n < 64 && bag::child(id, owner, n, &r); ++n)
                if (sameName(r.guid, p.guid)) {
                    child = r.worn ? "worn" : "not worn";
                    break;
                }
            out += ", as a child " + child;
        }
        const bool ask = held.valid() && fine(), onObject = ask && vh::invoke<bool>(0x0BBE7D0D80981DB3ull, held, static_cast<int>(p.goods));
        if (ask) heed();
        out += std::string(", on the object ") + (!ask ? "unknown" : onObject ? "yes" : "no");
        Guid name;
        if (fine() && bag::nativeName(id, p.guid, &name) && bag::record(id, name, &r)) {  // the numbers nobody knows the meaning of: one may be the answer
            uint32_t words[sizeof r / 4];
            std::memcpy(words, &r, sizeof r);
            out += "; record";
            char one[24];
            for (std::size_t n = offsetof(bag::Record, worn) / 4; n < std::size(words); ++n)
                if (words[n]) snprintf(one, sizeof one, " +%02zX=%X", n * 4, words[n]), out += one;
        }
        host::logLine(out);
    }
    if (busy()) faulted();
    else if (faultedOutside()) host::notify(std::string(kWho) + ": " + kFaulted);
}

// ---- The job ----------------------------------------------------------------------------------------------------------
Phase state() { return g_job.phase; }
void startAnew() { g_job = {}, g_left = {}, g_broken = g_blind = false, g_refusal.clear(); }
const std::string& refusal() { return g_refusal; }

namespace {
Answer tryFit(uint32_t part, uint32_t slot, const std::string& name, bool takeOff) {
    if (g_broken) return say(Outcome::fault, "switched off for this session after a fault (see the VINCOHook log)");
    if (busy()) return say(Outcome::busy, "the last part is still being fitted - a moment");
    const std::string called = name.empty() ? goods::name(part) : name;
    turnBegins();
    const uint32_t weapon = inHand();
    if (faultedOutside()) return say(Outcome::fault, kFaulted);
    if (!weapon || weapon == kUnarmed || !host::alivePed(host::me())) return say(Outcome::refused, "take the weapon in your hands first");
    if (host::bodyWho() < 0) return say(Outcome::refused, "only as Jason or Lucia");
    if (const char* const reason = notNow()) return say(Outcome::busy, reason);
    const ledger::Access access = ledger::open(kWho);
    if (!access.ok)
        return access.outcome == Outcome::notHere ? say(Outcome::notHere, "game code differs - nothing changed") : say(Outcome::unreadable, "player inventory not available (load a save first)");
    std::string why;
    const std::optional<Gun> gun = readNow(weapon, &why);
    if (faultedOutside()) return say(Outcome::fault, kFaulted);
    if (!gun) return say(Outcome::unreadable, why);

    if (takeOff && slot == gun->own) {  // a gun without its base part is no gun
        const Part* const base = lying(*gun, part, slot, gun->guid);
        if (!base || !base->worn) return {Outcome::nothing, 0, called + ": not fitted on this gun"};
        const uint32_t normal = normalPart(*gun);
        if (part == normal) return {Outcome::refused, 0, "This is the standard part: pick another one instead."};
        if (!normal) return {Outcome::refused, 0, "The normal version of this gun is not known: pick another version instead."};
        return tryFit(normal, slot, "Normal version", false);
    }
    Job j;
    j.weapon = weapon, j.part = part, j.slot = slot, j.name = called, j.takeOff = takeOff, j.you = host::me(), j.who = host::bodyWho();
    j.owner = ownerFor(*gun, slot);
    const Part* is = lying(*gun, part, slot, j.owner);
    if (takeOff && !is && !basePart(*gun)) {  // without a base part the place may be anywhere on the gun
        const Part* const p = inPlace(*gun, slot);
        is = p && p->goods == part ? p : nullptr;
    }
    if (takeOff && (!is || !is->worn)) return {Outcome::nothing, 0, called + ": not fitted on this gun"};
    if (is) j.owner = is->owner;
    if (!is) {  // it has to be booked
        const std::vector<goods::WeaponPlace> places = placesOn(*gun);
        const bool offered = std::any_of(places.begin(), places.end(), [slot](const goods::WeaponPlace& p) { return p.slot == slot; });
        if (!part || !slot || !offered || !goods::fits(part, slot)) return {Outcome::refused, 0, called + ": the gun has no slot for this part"};
        if (!ledger::mayBook(ledger::Kind::parts, &why)) return {Outcome::busy, 0, why};
    } else if (!(why = ledger::copySaves(nullptr, L"parts")).empty()) {  // a booking sees to its copy itself
        return say(Outcome::refused, why);
    }
    const Part* const held = inPlace(*gun, slot);
    if (held && held->worn && !held->said) j.before = held->guid;
    j.log = goods::name(weapon) + " " + number(weapon) + ", " + (takeOff ? "take off " : "fit ") + called + " " + number(part) + ", place " + number(slot) + " held " +
            (held ? number(held->goods) + (held->said ? "" : held->worn ? " (counts as fitted, the game does not call it worn)" : " (not worn)") : "nothing") + ", " + std::to_string(gun->copies) + (gun->copies == 1 ? " copy" : " copies");
    j.phase = is ? Phase::wearing : Phase::booking;
    if (is) j.guid = is->guid, j.tries = -1, j.log += takeOff ? "" : "; it is with the gun already";  // -1: not told to wear it yet
    g_job = std::move(j);
    return {Outcome::waiting, 0, {}};
}
}  // namespace
Answer fit(uint32_t part, uint32_t slot, const std::string& name, bool takeOff) {
    const Answer answer = tryFit(part, slot, name, takeOff);
    g_refusal = answer.outcome == Outcome::waiting ? std::string() : answer.text;
    return answer;
}

void tick(uint64_t now) {
    Job& j = g_job;
    if (j.phase == Phase::idle) return;
    turnBegins();
    const Ped you = host::me();
    // Every stop says why: "stopped" alone reads like a fault of the menu.
    if (!you.valid() || you != j.you || host::bodyWho() != j.who) return ends("stopped - your character changed");
    if (!host::alivePed(you)) return ends("stopped - you died");
    if (j.phase == Phase::redrawing) return drawAgain(now);
    if (const host::Away away = host::away(); away != host::Away::no) return ends(away == host::Away::loading ? "stopped - the game loads" : "stopped - a scene of the game began");
    const bool inYourHand = inHand() == j.weapon;
    if (faulted()) return;
    if (inYourHand) j.otherSince = 0;
    else if (!j.otherSince) return void(j.otherSince = now);
    else if (now - j.otherSince < kOtherGun) return;
    else return end("stopped, another weapon in the hand", j.name + ": stopped - the weapon is no longer in your hands");
    if (host::gameIsSaving()) {  // nothing moves while the save is written
        if (!j.savingSince) j.savingSince = now;
        else if (now - j.savingSince > kSaveTakes) ends("stopped - the game saved for too long");
        return;
    }
    j.savingSince = 0;
    if (now < j.next) return;
    switch (j.phase) {
    case Phase::booking: return j.booked ? find(now) : book(now);
    case Phase::wearing: return j.tries < 0 ? wear(now) : look(now);
    default: return;
    }
}

}  // namespace vinco::gunsmith
