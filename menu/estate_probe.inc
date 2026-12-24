// Release test, part "homes" (2026-12-22): the real doors and the homes of Better Life once in the game, by script.
//   door      the first of a few cheap homes that has a door with a lock: read, unlocked, read afresh, walked into (does it swing open?),
//             locked again, read afresh, walked into once more. Pictures of the door shut and open
//   homes     a viewing (does the agency open that door?), bought at the door, looked at in the app Homes, sold on the Homes page
//   money     wallet and account are read before; afterwards both are brought back to the same dollar (menu/estate_core.h: never more
//             than the price, the account asked once). Is the price in neither of them, buying is left out with a SKIP
// Better Life runs with a copy of the player's settings and store meanwhile (lifeBegin), so nothing stays bought. Costs nothing. If the
// game ends in the middle, the store comes back at the next start (lifeRecover); the price does not, unless an older save is loaded.
// Part of the release test, which stays for good. Included by release_test.inc after release_new.inc, whose helpers it uses.
#include "estate_core.h"
namespace vhrt {
const char* const kEstateApp = "better-life:home.estate";
struct EstateHome { const char* id; const char* name; float x, y, z, reach; };  // as homes.txt has them; reach as estate.lua looks for doors
constexpr EstateHome kEstateHomes[] = {
    {"manatee", "Manatee Motel room", -2670.7f, -4756.1f, 2.f, 7.f}, {"kingfisher", "Kingfishers Trailer", -3480.2f, -4788.f, 0.f, 9.3f},
    {"sunrise", "Sunrise Motel room", -962.1f, -841.f, 2.f, 7.f}, {"starlet", "Starlet Motel room", -5313.2f, 3513.f, 65.f, 7.f}};
constexpr ULONGLONG kEstateMost = 330000;  // the whole part; after that only the way back is left
struct EstateRun {
    bool on = false, life = false, opened = false, wasLocked = false, bought = false, never = false;
    const EstateHome* home = nullptr;
    vhdoors::Door door{};
    Vector3 out{};            // where you stand, on the ground before the door
    float way = 0.f;          // out of the door, radians from east
    ULONGLONG began = 0, next = 0, tryAt = 0;
    int tries = 0, best = 0, relocked = 0;
    float shut = 0.f, widest = 0.f, from = 0.f, nearest = 1e9f, walked = 0.f;
    int64_t price = 0;
} g_estate;
struct EstateMoney { bool on = false, bought = false; vhestate::GiveBack back; ULONGLONG next = 0, until = 0; std::string says; bool good = false; } g_estateMoney;

int64_t estateBank() { return vinco::ledger::accountAndSavings(); }
// Called every frame, also after the test: a stop right after the purchase must not cost the price.
void estateTick() {
    EstateMoney& m = g_estateMoney;
    const ULONGLONG now = GetTickCount64();
    if (!m.on || now < m.next) return;
    m.next = now + 1000;
    if (!vhgs::playing() && !rehearsal()) { m.until += 1000; return; }  // a pause, a load: its minute does not run
    const auto over = [&m](bool good, const std::string& says) { m.on = false, m.good = good, m.says = says; line("homes: the money: " + says); };
    if (now > m.until) return over(false, fmt("not back within a minute: the wallet holds $%lld of $%lld, the account $%lld of $%lld", static_cast<long long>(cashNow()), static_cast<long long>(m.back.wallet), static_cast<long long>(estateBank()), static_cast<long long>(m.back.bank)));
    if (vinco::ledger::busy()) return;
    const auto s = m.back.next(cashNow(), estateBank());
    using Step = vhestate::GiveBack::Step;
    if (s.what == Step::WAIT) return;
    if (s.what == Step::DONE) return over(true, s.amount ? fmt("back, and $%lld more came in meanwhile", static_cast<long long>(s.amount)) : fmt("wallet $%lld and account $%lld as before", static_cast<long long>(m.back.wallet), static_cast<long long>(m.back.bank)));
    if (s.what == Step::GIVE_UP) return over(false, fmt("$%lld are missing, more than the price of $%lld: nothing given back", static_cast<long long>(s.amount), static_cast<long long>(m.back.most)));
    const vinco::Answer a = s.what == Step::BANK ? vinco::ledger::accountForMod(s.amount) : vinco::ledger::walletForMod(s.amount, vinco::ledger::kWalletLimit);
    const bool ok = a.ok() || a.outcome == vinco::Outcome::waiting;
    line(fmt("homes: the money: %s $%lld into the %s: ", s.amount < 0 ? "minus" : "plus", static_cast<long long>(std::llabs(s.amount)), s.what == Step::BANK ? "account" : "wallet") + (ok ? "asked" : a.text));
    if (!ok) m.back.refused(s);
    m.next = now + 6000;  // the game books a moment later: only then it is read again
}
std::string estateRight() {  // the first line of that home's page: its price, or "yours"
    vhphone::Page p;
    if (g_estate.home && phonePage(kEstateApp, std::string("h:") + g_estate.home->id, &p) && !p.items.empty()) return p.items[0].right;
    return {};
}
bool estateHas(const char* text) {
    vhphone::Page p;
    if (g_estate.home && phonePage(kEstateApp, std::string("h:") + g_estate.home->id, &p)) for (const auto& i : p.items) if (i.text.find(text) != std::string::npos) return true;
    return false;
}
bool estateDoor(vhdoors::Door* out) {  // a fresh read of that one door
    std::vector<vhdoors::Door> all;
    const vhdoors::Door& d = g_estate.door;
    if (!doorsAround(vec(d.x, d.y, d.z), 4.f, &all)) return false;
    for (const auto& x : all) if (x.id == d.id) return *out = x, true;
    return false;
}
bool homesPress(const char* label) {
    const ModRow r = modRow("Homes", label);
    return r.it && (g_lua.select(g_lua.generation(), r.mod, r.page, r.item), true);
}
bool estateGoes() { return g_estate.on && GetTickCount64() - g_estate.began < kEstateMost; }
bool estateReady() { return estateGoes() && g_estate.home; }
void estateFace(float way) { ENTITY::SET_ENTITY_HEADING(me(), std::atan2(-std::cos(way), std::sin(way))); }  // heading 0 is north, growing left
void estateStand() {  // before the door, facing it
    const EstateRun& e = g_estate;
    TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
    holdAt(vec(e.out.x, e.out.y, e.out.z + 1.f));
    estateFace(e.way + 3.1415927f);
}
void estateEnd() {
    EstateRun& e = g_estate;
    if (!e.on) return;
    if (const Ped p = me(); p.valid()) TASK::CLEAR_PED_TASKS(p, FALSE, FALSE), letGo();
    if (e.life) lifeEnd();  // first: the mod locks what it opened
    vhdoors::Door d;
    std::string why;
    if (e.home && estateDoor(&d) && d.locked() != e.wasLocked) doorLockOf(d.id, e.wasLocked, &why);
    g_wish.law.noStars = e.never, limitStars();
    if (g_estateMoney.bought && !g_estateMoney.on) {  // stopped after the purchase: the money comes back by itself
        g_estateMoney.on = true, g_estateMoney.next = GetTickCount64() + 8000, g_estateMoney.until = GetTickCount64() + 70000;
        g_estateMoney.back.sale = std::max(g_estateMoney.back.sale, e.price / 2);
    }
    g_estateMoney.bought = false;
    e = EstateRun{};
}
// The way out of the door and the ground before it. False: no place to stand there.
bool estatePlace() {
    EstateRun& e = g_estate;
    const vhdoors::Door& d = e.door;
    bool in[vhestate::kRound] = {};
    std::string seen;
    for (int i = 0; i < vhestate::kRound; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / vhestate::kRound;
        in[i] = INTERIOR::GET_INTERIOR_AT_COORDS(vec(d.x + std::cos(a) * 1.8f, d.y + std::sin(a) * 1.8f, d.z + 0.8f)) != 0;
        seen += in[i] ? 'i' : 'o';
    }
    const bool told = vhestate::outward(in, &e.way);
    const float dx = d.x - e.home->x, dy = d.y - e.home->y;
    if (!told && std::hypot(dx, dy) < 0.8f) return line("homes: which side of the door is outside cannot be told (" + seen + ")"), false;
    if (!told) e.way = std::atan2(dy, dx);
    for (const float turn : {0.f, 0.35f, -0.35f}) {  // straight before it, or a little to a side when something stands there
        const float x = d.x + std::cos(e.way + turn) * 2.2f, y = d.y + std::sin(e.way + turn) * 2.2f;
        const Hit down = ray(vec(x, y, d.z + 0.4f), vec(x, y, d.z - 3.f));  // from the middle of the door: from above it was the roof (2026-12-22, twice)
        if (!down.any) continue;
        e.out = vec(x, y, d.z + 0.4f - down.dist);
        return line(fmt("homes: the door at %.2f %.2f %.2f, out is %.0f degrees from east (%s, %s), you stand at %.2f %.2f %.2f", d.x, d.y, d.z, e.way * 57.29578f, seen.c_str(), told ? "by the interior" : "away from the middle", x, y, e.out.z)), true;
    }
    return line("homes: no ground before the door"), false;
}
// One try to walk through the door. 0: the game's own walk task; 1 to 3: the stick, straight, then half a metre to either side of the hinge.
void estateTry(int no) {
    EstateRun& e = g_estate;
    letGo();
    estateFace(e.way + 3.1415927f);
    e.nearest = 1e9f, e.walked = 0.f;
    if (no == 0) TASK::TASK_GO_TO_COORD_ANY_MEANS(me(), vec(e.door.x - std::cos(e.way) * 2.f, e.door.y - std::sin(e.way) * 2.f, e.out.z + 1.f), 1.5f, Entity{}, FALSE, 0, -1.f);
}
void estateStick(int no, ULONGLONG t) {  // every frame of a try with the stick; does it lead away, the direction turns by a quarter
    static float turn = 0.f;
    static ULONGLONG turned = 0;
    if (no == 0) return;
    if (t < 50) turned = t;
    const EstateRun& e = g_estate;
    const float side = no == 2 ? 0.5f : no == 3 ? -0.5f : 0.f;
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    const float tx = e.door.x - std::cos(e.way) * 1.5f - std::sin(e.way) * side, ty = e.door.y - std::sin(e.way) * 1.5f + std::cos(e.way) * side;
    const float far_ = std::hypot(tx - at.x, ty - at.y);
    if (far_ > g_estate.from + 0.4f && t - turned > 500) turn += 1.5707963f, turned = t, g_estate.from = far_, line(fmt("homes: the stick led away, turned to %.0f degrees", turn * 57.29578f));
    g_estate.from = std::min(g_estate.from, far_);
    const float want = std::atan2(-(tx - at.x), ty - at.y), cam = ENTITY::GET_ENTITY_HEADING(me()) + CAM::GET_GAMEPLAY_CAM_RELATIVE_HEADING();
    const float a = want - cam + turn;  // 0 straight on, growing left
    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_MOVE_LR"), -std::sin(a));
    PAD::SET_CONTROL_VALUE_NEXT_FRAME(0, joaat("INPUT_MOVE_UD"), -std::cos(a));
}
// Walks into the door for at most 4 s a try -> true when all is done; e.widest is how far it moved. OPEN: the door is meant to give way.
bool estateWalk(ULONGLONG t, bool open) {
    EstateRun& e = g_estate;
    constexpr ULONGLONG kStand = 900, kWalk = 4000;
    if (t == 0) {
        vhdoors::Door d;
        e.widest = 0.f, e.tries = open ? 0 : e.best, e.tryAt = t, e.next = 0;
        if (estateDoor(&d)) e.shut = d.open;
        g_phase = 0;
    }
    if (g_phase == 0) {  // before the door again
        estateStand();
        if (t - e.tryAt < kStand) return false;
        g_phase = 1, e.tryAt = t, e.from = 1e9f;
        estateTry(e.tries);
    }
    estateStick(e.tries, t - e.tryAt);
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(me(), FALSE);
    e.nearest = std::min(e.nearest, std::hypot(at.x - e.door.x, at.y - e.door.y));
    e.walked = std::max(e.walked, std::hypot(at.x - e.out.x, at.y - e.out.y));
    if (t >= e.next) {
        e.next = t + 100;
        vhdoors::Door d;
        if (estateDoor(&d)) {
            e.widest = std::max(e.widest, std::fabs(d.open - e.shut));
            std::string why;
            if (open && d.locked()) ++e.relocked, doorLockOf(d.id, false, &why), e.next = t + 800;  // a script of the game locks some doors again
        }
    }
    const bool wide = open && e.widest > 0.3f;
    if (!wide && t - e.tryAt < kWalk) return false;
    static const char* const kHow[] = {"the walk task", "the stick, straight", "the stick, half a metre to the left", "the stick, half a metre to the right"};
    line(fmt("homes: walked into it %.1f s with ", static_cast<double>(t - e.tryAt) / 1000.0) + kHow[e.tries] + fmt(": %.1f m walked, %.1f m from the door at the nearest, it moved by %.2f", e.walked, e.nearest, e.widest));
    if (wide || !open || e.widest > 0.1f || e.tries >= 3) {
        e.best = e.tries;
        TASK::CLEAR_PED_TASKS(me(), FALSE, FALSE);
        return true;
    }
    ++e.tries, g_phase = 0, e.tryAt = t;
    return false;
}
void estateHold(const char* say, ULONGLONG ms) {  // back before the door
    add(say, ms + 9000, [ms](ULONGLONG t) {
        if (!g_estate.on || !g_estate.home) return true;
        estateStand();
        if (t < ms || (t < ms + 7000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        return true;
    });
}
void addEstate() {
    if (rehearsal()) { once("homes", [] { result(SKIP, "Homes and real doors", "only in the game"); }); return; }
    add("homes: ready", 9000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        if (t == 0) {
            e = EstateRun{};
            if (g_estateMoney.on) return result(SKIP, "Homes and real doors", "the money of the last run is still on its way back"), true;
            g_estateMoney = EstateMoney{};
            setMenuOpen(false);
            e.on = true, e.began = GetTickCount64(), e.never = g_wish.law.noStars;
            g_wish.law.noStars = true, PLAYER::SET_MAX_WANTED_LEVEL(0);
            e.life = lifeBegin();
            // nobody else may book money meanwhile
            for (const char* part : {"Economy & money balancer", "Small businesses", "Rides", "Backroom"}) if (e.life) modToggle("Better Life", part, false);
            if (e.life) e.life = modToggle("Better Life", "Home and sleep", true) || (lifeEnd(), false), modToggle("Better Life", "Map markers", true);
            if (!e.life) line("homes: Better Life > Home and sleep does not run: only the door itself is tried");
        }
        return t > 2500;
    });
    // ---- a home with such a door
    add("homes: looking for a door with a lock", 62000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        if (!estateGoes()) return true;
        if (t == 0) g_phase = 0, e.tryAt = 0, e.next = 0;
        if (g_phase >= static_cast<int>(std::size(kEstateHomes)) || t > 60000) {
            e.home = nullptr;
            result(SKIP, "Real doors", "no door with a lock was found at " + std::to_string(g_phase) + " homes, the lines \"homes:\" say what was read there");
            return true;
        }
        const EstateHome& h = kEstateHomes[g_phase];
        holdAt(vec(h.x, h.y, h.z + 0.6f));
        if (t < e.next) return false;
        e.next = t + 500;
        const ULONGLONG on = t - e.tryAt;
        std::vector<vhdoors::Door> all;
        const bool read = on > 2500 && doorsAround(vec(h.x, h.y, h.z), h.reach, &all);
        size_t lockable = 0;
        const vhdoors::Door* found = nullptr;
        for (const auto& d : all) if (d.lockable() && std::fabs(d.z - h.z) <= 7.f) { if (!lockable++) found = &d; }
        if (found && on > 5000) {
            e.home = &h, e.door = *found, e.wasLocked = found->locked();
            const std::string has = estateRight();
            line(fmt("homes: %s: %zu doors, %zu with a lock, taken %016llX, flags %08X, open %.2f, ", h.name, all.size(), lockable, static_cast<unsigned long long>(found->id), found->flags, found->open) + "its page says \"" + has + "\"");
            if (has != "yours" && estatePlace()) return result(PASS, "Real doors: found", fmt("%s, %.1f m from its middle, %s", h.name, found->away, e.wasLocked ? "locked" : "not locked")), true;
            e.home = nullptr;
        }
        if (on > (found ? 5000u : 12000u)) {
            if (!found) line(fmt("homes: %s: ", h.name) + (read ? fmt("%zu doors near, none with a lock", all.size()) : std::string("the list of doors cannot be read")));
            ++g_phase, e.tryAt = t, e.next = 0;
        }
        return false;
    });
    estateHold("homes: before the door", 2500);
    // ---- the door itself, without the mod
    add("homes: locked to begin with", 4000, [](ULONGLONG t) {
        std::string why;
        if (!estateReady()) return true;
        vhdoors::Door d;
        if (t == 0 && estateDoor(&d) && !d.locked()) doorLockOf(d.id, true, &why);
        return t > 1500;
    });
    shot("homes-door-shut", estateReady);
    add("homes: unlock it", 6000, [](ULONGLONG t) {
        if (!estateReady()) return true;
        vhdoors::Door d;
        static uint32_t before = 0;
        static bool was = false;
        std::string why = "not in the list any more";
        if (t == 0) {
            const bool read = estateDoor(&d);
            before = d.flags, was = read && d.locked();
            if (!read || !doorLockOf(d.id, false, &why)) { result(FAIL, "Real doors: unlocked", why); return true; }
            return false;
        }
        const bool now = estateDoor(&d) && !d.locked();
        if (!now && t < 4000) return false;
        result(!was ? SKIP : now ? PASS : FAIL, "Real doors: unlocked", (!was ? std::string("it could not be locked before, so a change cannot be seen; ") : std::string()) + fmt("flags %08X, then %08X after %.1f s", before, d.flags, static_cast<double>(t) / 1000.0));
        return true;
    });
    add("homes: walk into it", 25000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        if (!estateReady()) return true;
        if (!estateWalk(t, true)) return false;
        e.opened = e.widest > 0.1f;
        const std::string how = fmt("it moved by %.2f (0 shut, 1 wide open), the game locked it again %d times", e.widest, e.relocked);
        // never near it: that says something about the walk, nothing about the door
        result(e.opened ? PASS : e.nearest > 1.3f ? SKIP : FAIL, "Real doors: it opens when you walk into it", e.opened || e.nearest <= 1.3f ? how : fmt("you never got to it, %.1f m at the nearest; ", e.nearest) + how);
        return true;
    });
    shot("homes-door-open", [] { return estateReady() && g_estate.opened; });
    estateHold("homes: away from the door", 1500);
    add("homes: lock it again", 14000, [](ULONGLONG t) {
        if (!estateReady()) return true;
        static ULONGLONG asked = 0;
        vhdoors::Door d;
        std::string why;
        if (t == 0) asked = 0;
        const bool read = estateDoor(&d), shut = read && std::fabs(d.open - g_estate.shut) < 0.05f;
        if (!asked) {
            if (!shut && t < 8000) return false;  // it falls shut by itself first
            asked = std::max<ULONGLONG>(1, t);
            if (!read || !doorLockOf(d.id, true, &why)) { result(FAIL, "Real doors: locked again", why.empty() ? "not in the list any more" : why); return true; }
            return false;
        }
        if (t < asked + 300 || (!(read && d.locked()) && t < asked + 4000)) return false;
        result(read && d.locked() ? PASS : FAIL, "Real doors: locked again", fmt("flags %08X %.1f s after it was asked, open %.2f", d.flags, static_cast<double>(t - asked) / 1000.0, d.open));
        return true;
    });
    add("homes: walk into the locked door", 7000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        if (!estateReady() || !e.opened) return true;  // did it not open before, this says nothing
        if (!estateWalk(t, false)) return false;
        result(e.nearest > 1.3f ? SKIP : e.widest < 0.1f ? PASS : FAIL, "Real doors: locked, it stays shut", fmt("it moved by %.2f, you were %.1f m from it", e.widest, e.nearest));
        return true;
    });
    // ---- the viewing: from the place of the test to the door, as a player would
    add("homes: away, for the viewing", 14000, [](ULONGLONG t) {
        if (!estateReady() || !g_estate.life) return true;
        holdAt(g_home.at);
        if (t < 2500 || (t < 12000 && !ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(me()))) return false;
        letGo();
        return true;
    });
    add("homes: an appointment", 5000, [](ULONGLONG t) {
        if (!estateReady()) return true;
        if (!g_estate.life) return result(SKIP, "Homes: viewing, buying and selling", "Better Life > Home and sleep does not run"), true;
        static std::string why;
        if (t == 0) why = phoneUse(kEstateApp, std::string("h:") + g_estate.home->id, "Go and see it");
        if (t < 1500) return false;
        const bool on = estateHas("Call the viewing off");
        result(on ? PASS : FAIL, "Viewing: made on the phone", on ? "the page offers to call it off" : why.empty() ? "the page does not know of it" : why);
        return true;
    });
    shot("homes-viewing", [] { return estateReady() && g_estate.life; });
    estateHold("homes: to the viewing", 2500);
    add("homes: the agency opens", 9000, [](ULONGLONG t) {
        if (!estateReady() || !g_estate.life) return true;
        vhdoors::Door d;
        const bool there = !estateHas("Call the viewing off"), open = estateDoor(&d) && !d.locked();
        if (!(there && open) && t < 8000) return false;
        result(there ? PASS : FAIL, "Viewing: you arrive", there ? "the appointment is done" : "it still waits for you");
        result(open ? PASS : FAIL, "Viewing: the door is unlocked for you", fmt("flags %08X after %.1f s", d.flags, static_cast<double>(t) / 1000.0));
        return true;
    });
    // ---- bought, looked at, sold
    add("homes: buy it", 30000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        vhestate::GiveBack& b = g_estateMoney.back;
        if (!estateReady() || !e.life) return true;
        if (t == 0) {
            e.price = vhestate::dollars(estateRight()), b = {}, b.wallet = cashNow(), b.bank = estateBank(), b.most = e.price;
            const std::string has = fmt("price $%lld, wallet $%lld, account $%lld", static_cast<long long>(e.price), static_cast<long long>(b.wallet), static_cast<long long>(b.bank));
            line("homes: " + has);
            const char* no = e.price <= 0 || e.price > 20000 ? "its price cannot be read or is above $20,000" : b.wallet < 0 || b.bank < 0 ? "wallet or account cannot be read, so the money could not be given back exactly"
                           : vinco::ledger::busy() ? "another booking runs" : b.wallet < e.price && b.bank <= e.price ? "not enough money" : nullptr;
            if (no) return result(SKIP, "Buying and selling a home", std::string(no) + ": " + has), true;
            if (!homesPress("Buy the home I am standing at")) return result(FAIL, "Buying: the home is yours", "the Homes page has no such row"), true;
            g_estateMoney.bought = true;
            return false;
        }
        const int64_t paid = b.wallet + b.bank - cashNow() - estateBank();
        const bool mine = estateRight() == "yours";
        if (!(mine && paid == e.price) && t < 28000) return false;
        e.bought = mine;
        result(mine ? PASS : FAIL, "Buying: the home is yours", fmt("after %.1f s, the app says \"", static_cast<double>(t) / 1000.0) + estateRight() + "\"");
        result(paid == e.price ? PASS : FAIL, "Buying: exactly the price is paid", fmt("$%lld gone of $%lld, wallet $%lld to $%lld, account $%lld to $%lld", static_cast<long long>(paid), static_cast<long long>(e.price), static_cast<long long>(b.wallet),
                                                                                       static_cast<long long>(cashNow()), static_cast<long long>(b.bank), static_cast<long long>(estateBank())));
        return true;
    });
    shot("homes-bought", [] { return estateReady() && g_estate.bought; });
    add("homes: your own door", 6000, [](ULONGLONG t) {
        if (!estateReady() || !g_estate.bought) return true;
        vhdoors::Door d;
        const bool open = estateDoor(&d) && !d.locked();
        if (t < 2500 || (!open && t < 5000)) return false;
        result(open ? PASS : FAIL, "Your home: its door is unlocked for you", fmt("flags %08X", d.flags));
        return true;
    });
    add("homes: sell it", 20000, [](ULONGLONG t) {
        EstateRun& e = g_estate;
        if (!estateReady() || !e.bought) return true;
        static int64_t before = 0;
        if (t < 5000) return false;  // the wallet takes one booking after the other
        if (g_phase == 0) {
            g_phase = 1, before = cashNow();
            if (!homesPress("Sell this home")) return result(FAIL, "Selling", "the Homes page has no such row"), true;
            g_estateMoney.back.sale = e.price / 2;
            return false;
        }
        const int64_t got = cashNow() - before;
        const bool mine = estateRight() == "yours", good = !mine && got == std::min<int64_t>(5000, e.price / 2);
        if (!good && t < 18000) return false;
        result(good ? PASS : FAIL, "Selling: half its price, and it is not yours any more", fmt("$%lld into the wallet of a price of $%lld, the app says \"", static_cast<long long>(got), static_cast<long long>(e.price)) + estateRight() + "\"");
        return true;
    });
    add("homes: the money goes back", 75000, [](ULONGLONG t) {
        EstateMoney& m = g_estateMoney;
        if (!g_estate.on || !m.bought) return true;
        if (t == 0) return m.on = true, m.next = GetTickCount64() + 4500, m.until = GetTickCount64() + 65000, false;
        if (m.on) return false;
        m.bought = false;
        result(m.good ? PASS : FAIL, "Homes: your money is as before", m.says);
        return true;
    });
    once("homes: over", [] {
        if (g_estate.on && !estateGoes()) result(LOOK, "Homes and real doors", "the part's own time was up before its end");
        estateEnd();
    });
}
}  // namespace vhrt
