// Whatever a mod sells you stays yours, and the money is right: every thing of mods-builtin/scripts/better-life/keep.lua goes through a whole life in a
// pretend game that has a real wallet and account, a bag, weapons, two characters, saves in slots, deaths and arrests.
//   keeptest <mods-builtin/scripts> <keep.lua> <work folder> [only things that begin with this] [-v] [-part n/m]
// The life of a thing: bought with the key pressed twice, saved, a death, an arrest, the other character and back, the mod off and on, a new
// start of the program, an earlier save, the later save again, sold with the key pressed twice, and once more with an empty purse.
// Money is counted twice at every step: what the game holds, and what the account book of all mods says.
// Before the things a small stall is tried that does one thing wrong at a time: each of its faults has to be found, or the test itself fails.
#define ONLY_THE_WORLD
#include "modtest.cpp"

#include <deque>
#include <set>

#include "../menu/file_core.h"
#include "../menu/keep_round.h"
#include "../menu/late_writer.h"
#include "../menu/lua/inside.h"
#include "../menu/save_states.h"

namespace {

using Fields = std::map<std::string, std::string>;
struct Thing {
    std::string id, mod, part;       // part: of Better Life, else the mod itself
    std::vector<std::string> with;   // further mods and parts that are on
    Fields say;                      // what the entry says about itself: one, sells, death, arrest, other, off ...
    std::string word(const char* key) const { const auto it = say.find(key); return it == say.end() ? std::string() : it->second; }
    std::string name() const { return part.empty() ? mod : part; }
};
struct Pocket { int64_t cash = 0, bank = 0; };

struct Life final : World, vhsave::Side {
    struct Slot { vhsave::World at; Pocket pocket[2]; std::map<uint32_t, int> bag; std::set<uint32_t> guns[2]; double minutes; int who; };
    const fs::path root, scripts = root / "scripts", saves = root / "data" / "title" / "saves", states = root / "VINCO";
    std::unique_ptr<lh::Host> host;
    std::unique_ptr<vhsave::Keeper> keeper;
    vhsave::Look look;
    Pocket pocket[2], first[2];
    int is = 0;                      // whom you play: 0 Jason, 1 Lucia
    uint64_t body = 1, runs = 0;
    std::map<uint32_t, int> bag;
    std::set<uint32_t> guns[2];  // of each of the two
    std::set<uint64_t> alive;        // what the mods made since the last load
    bool faded = false, arrested = false, loadedAll = false;
    vhqueue::Queue queue;            // the wallet: one booking in four seconds
    std::deque<uint32_t> tickets;
    std::vector<std::pair<uint32_t, int64_t>> came;
    uint64_t freeAt = 0;
    struct { int64_t sum = 0; uint32_t ticket = 0; uint64_t at = 0; } account;  // the account books a moment later, one at a time
    std::deque<std::pair<int64_t, uint32_t>> toAccount;
    std::deque<std::pair<uint64_t, std::pair<uint32_t, int>>> toBag;
    uint32_t next = 0;
    std::map<int, Slot> slots;
    std::map<std::string, bool> on;
    std::string book, waiting;
    int version = 0;

    explicit Life(const fs::path& folder) : root(folder) {}

    // ---- the game
    uint64_t runNumber() override { return 0x6A3D81F5C27Bull + runs; }
    int who() override { return is; }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* given, int count) override {
        uint64_t c[32] = {};
        for (int i = 0; i < count && i < 32; ++i) c[i] = given[i];
        const bool mine = c[0] == body;
        lh::NativeAnswer a;
        const std::string_view s = nameOf(id);
        if (s == "PLAYER_PED_ID") return a.cell[0] = a.cell[1] = body, a;
        if (s == "DOES_ENTITY_EXIST") return put(a.cell, mine || alive.count(c[0]) || (c[0] >= 1000) ? 1 : 0), a;
        if (s == "GET_ENTITY_MODEL") return a.cell[0] = mine ? 0xA1ull + static_cast<uint64_t>(is) : c[0] >= 200 ? 0xCA7ull : 0xB0Bull, a;
        if (s == "IS_ENTITY_DEAD") return put(a.cell, mine && health <= 0 ? 1 : 0), a;
        if (s == "IS_PLAYER_BEING_ARRESTED") return put(a.cell, arrested ? 1 : 0), a;
        if (s == "GET_IS_LOADING_SCREEN_ACTIVE") return put(a.cell, look.loading ? 1 : 0), a;
        if (s == "IS_SCREEN_FADED_OUT") return put(a.cell, faded || look.loading ? 1 : 0), a;
        if (s == "HAS_PED_GOT_WEAPON") return put(a.cell, mine && guns[is].count(static_cast<uint32_t>(c[2])) ? 1 : 0), a;
        if (s == "_INVENTORY_GET_INVENTORY_ID_FROM_PED") return put(a.cell, 1), a;
        if (s == "_INVENTORY_GET_INVENTORY_IS_VALID") return put(a.cell, 1), a;
        if (s == "_INVENTORY_GET_INVENTORY_ITEM_COUNT_WITH_ITEMID") {
            const auto it = bag.find(static_cast<uint32_t>(c[1]));
            return put(a.cell, it == bag.end() ? 0 : it->second), a;
        }
        if (mine) c[0] = c[1] = 1;  // the pretended world knows you as number 1
        else if (c[0] == 1) c[0] = c[1] = 99;
        return World::callNative(id, c, count);
    }
    Entity create(uint64_t model, lh::ModelKind kind, Vector3 where, float turn) override {
        const Entity e = World::create(model, kind, where, turn);
        return alive.insert(e.a), e;
    }
    lh::Model modelOf(uint64_t key) override {
        if (key == 0xA1) return {key, "player_jason", lh::PED};
        if (key == 0xA2) return {key, "player_lucia", lh::PED};
        return World::modelOf(key);
    }
    bool arm(Entity e, uint32_t gun) override { if (e.a == body) guns[is].insert(gun); return true; }
    void notify(const std::string& t) override { World::notify(t), notes.push_back(t); }
    std::vector<std::string> notes;

    // ---- money, as menu/game/ledger.cpp books it
    int64_t cash() override { return queue.after(pocket[is].cash); }
    int64_t bank() override { return pocket[is].bank; }
    bool ticket(uint32_t n) override { return next = n, true; }
    int64_t bookCash(int64_t change) {
        int64_t& w = pocket[is].cash;
        const int64_t moves = change > 0 ? std::min(change, std::max<int64_t>(0, vhqueue::kWallet - w)) : w + change < 0 ? 0 : change;
        return w += moves, moves;
    }
    bool cashMove(int64_t change, std::string* why) {
        if (queue.list.empty() && look.ms >= freeAt) {
            const int64_t moves = bookCash(change);
            if (!moves) return *why = change > 0 ? "Wallet: full ($20,000 is the game's wallet limit) - nothing added" : "Wallet: not enough cash", false;
            return freeAt = look.ms + 4000, host->booked(next, moves), true;
        }
        *why = queue.add(change, pocket[is].cash, look.ms);
        return why->empty() && (tickets.push_back(next), true);
    }
    bool cashAdd(int64_t n, std::string* why) override { return cashMove(n, why); }
    bool cashTake(int64_t n, std::string* why) override { return cashMove(-n, why); }
    bool bankMove(int64_t n, std::string* why) override {
        if (account.sum && n > 0) return toAccount.emplace_back(n, next), true;
        if (account.sum) return *why = "Bank: the last booking is still being processed", false;
        if (pocket[is].bank + n < 1) return *why = "Bank: not enough money", false;
        return account = {n, next, look.ms + 2500}, true;
    }
    bool itemMove(uint32_t item, int count, std::string* why) override {
        if (count < 0 && bag[item] + count < 0) return *why = "you do not have it", false;
        return toBag.push_back({look.ms + 1000, {item, count}}), true;
    }
    void tickMoney() {
        const size_t before = queue.list.size();
        int64_t moved = 0;
        queue.tick(look.ms, [&](int64_t change) { return look.ms < freeAt ? 0 : (moved = bookCash(change)) ? (freeAt = look.ms + 4000, 1) : -1; });
        if (queue.list.size() < before) came.emplace_back(tickets.front(), moved), tickets.pop_front();
        if (account.sum && look.ms >= account.at) {
            pocket[is].bank += account.sum, came.emplace_back(account.ticket, account.sum), account = {};
            if (!toAccount.empty()) account = {toAccount.front().first, toAccount.front().second, look.ms + 2500}, toAccount.pop_front();
        }
        while (!toBag.empty() && look.ms >= toBag.front().first) {
            const auto [item, count] = toBag.front().second;
            if ((bag[item] += count) <= 0) bag.erase(item);
            toBag.pop_front();
        }
        for (const auto& [t, sum] : std::exchange(came, {})) host->booked(t, sum);
    }
    // The game saves by itself 0.1 s after a booking of the account was taken. PAID: that save holds the new balance, although it still reads as before.
    enum { NO, PAID, UNPAID } autosaves = NO;
    uint64_t autoAt = 0, autoWrites = 0, autoEnds = 0;
    static constexpr int kAuto = 4;
    void tickAutosave() {
        if (!autosaves || look.loading) return;
        if (account.sum && !autoAt && !look.saving && account.at - look.ms > 2300) autoAt = look.ms + 100;
        if (autoAt && look.ms >= autoAt) autoAt = 0, look.saving = true, autoWrites = look.ms + 700, autoEnds = look.ms + 1600;
        if (autoWrites && look.ms >= autoWrites) {
            autoWrites = 0, files(kAuto);
            Slot& s = slots[kAuto] = {look.now, {pocket[0], pocket[1]}, bag, {guns[0], guns[1]}, minutes, is};
            if (autosaves == PAID && account.sum) s.pocket[is].bank += account.sum, s.at.bank += account.sum;
        }
        if (autoEnds && look.ms >= autoEnds) autoEnds = 0, look.saving = false;
    }
    bool moneyMoves() const { return !queue.list.empty() || account.sum || !toBag.empty(); }
    int64_t total(int w) const { return pocket[w].cash + pocket[w].bank; }
    int64_t written(int w) const {  // what the account book says about this one since the beginning
        int64_t sum = 0;
        for (const auto& e : host->book().entries()) if (e.who == w && (e.pot == vhbook::CASH || e.pot == vhbook::BANK)) sum += e.sum;
        return sum;
    }

    // ---- the menu, as menu/save_pages.inc does it
    std::string saveState() override { return keeper->answer(); }
    vhsave::Texts stores() override {
        auto all = host->stores(scripts.wstring());
        return all[vhbook::kStoreName] = host->book().text(), all;
    }
    void putStores(const vhsave::Texts& texts) override {
        auto mods = texts;
        if (const auto b = mods.extract(vhbook::kStoreName); !b.empty() && !host->book().read(b.mapped())) errors.push_back("the account book of a save cannot be read");
        host->putStores(scripts.wstring(), mods);
    }
    bool files(vhsave::Slots& out) override { return vhsave::listSaves(saves, out); }
    void event(const std::string& json) override { waiting = json; }
    bool ask(const vhsave::Question&, std::function<void(const std::string&, bool)>) override { return true; }
    void tell(const std::string&) override {}
    void log(const std::string& t) override { World::log(t); }

    void run(int ms) {
        for (int gone = 0; gone < ms; gone += 50) {
            look.ms += 50;
            if (!look.loading) now += 50, minutes += 0.025, tickMoney(), tickAutosave();
            if (!look.loading) look.now = {is, minute(), cash(), bank()};
            if (look.ms % 100 == 0) keeper->tick(look);
            if (!loadedAll && keeper->holds()) continue;
            if (!loadedAll) loadedAll = true, host->setChoices(on), host->loadAll(scripts.wstring());
            if (!waiting.empty()) host->event("save_loaded", std::exchange(waiting, {}));
            host->frame(keeper->holds() || look.loading);
        }
    }
    void calm() { for (int i = 0; i < 200 && moneyMoves(); ++i) run(250); }
    void newBody() { body = body % 18 + 1, look.body = std::to_string(runs) + "." + std::to_string(body); }
    void start(const vhsave::World* save) {  // the program starts; a save is loaded
        ++runs, loadedAll = false, host = std::make_unique<lh::Host>(*this), keeper = std::make_unique<vhsave::Keeper>();
        keeper->begin(*this, states, scripts);
        if (!book.empty()) host->book().read(book);
        if (!save) return newBody(), run(3000);
        look.now = {}, look.body.clear(), look.loading = look.screen = true;
        run(2000);
    }
    void end() { calm(), book = host->book().text(), host.reset(), keeper.reset(), alive.clear(); }
    void save(int slot) {
        calm(), look.saving = true;
        run(700);
        files(slot);
        slots[slot] = {look.now, {pocket[0], pocket[1]}, bag, {guns[0], guns[1]}, minutes, is};
        run(900), look.saving = false;
        run(4000), filecore::settle();
    }
    void files(int slot) {
        const fs::path home = saves / "0009" / "u-1" / ("SARC000" + std::to_string(slot) + "~ab12");
        std::error_code e;
        fs::remove_all(home, e);
        const fs::path in = home / ("v" + std::to_string(++version));
        fs::create_directories(in);
        filecore::writeWhole(in / "blobs", std::string(1000, 'x') + std::to_string(version)), filecore::writeWhole(in / "manifest", "m" + std::to_string(version));
    }
    void load(int slot, bool newStart = false) {
        const Slot s = slots[slot];
        if (newStart) start(&s.at);
        else look.loading = look.screen = true, run(3000);
        pocket[0] = s.pocket[0], pocket[1] = s.pocket[1], bag = s.bag, guns[0] = s.guns[0], guns[1] = s.guns[1], minutes = s.minutes, is = s.who;
        queue = {}, tickets.clear(), account = {}, toAccount.clear(), toBag.clear(), alive.clear(), health = 200, wanted = 0;
        newBody(), look.now = s.at, look.loading = look.screen = false;
        run(1500), host->event("player_spawned", "{}");
        run(6000);
    }
    void die() {
        health = 0, host->event("player_died", "{}"), run(5000);
        faded = true, run(2000);
        health = 200, wanted = 0, newBody(), run(1000);
        faded = false, host->event("player_spawned", "{}");
        run(8000), calm();
    }
    void arrest() {
        wanted = 1, host->event("wanted_changed", R"({"level":1,"was":0})"), run(1000);
        arrested = true, run(5000), faded = true, run(2000);
        arrested = false, wanted = 0, host->event("wanted_changed", R"({"level":0,"was":1})"), run(1000);
        faded = false, host->event("player_spawned", "{}");
        run(8000), calm();
    }
    void turn(int to) {  // the other character
        look.loading = true, run(2000);
        is = to, newBody(), look.loading = false;
        run(500), host->event("player_spawned", "{}");
        run(6000);
    }
};

struct Trial {
    const fs::path from, work;
    std::string things;  // the text of keep.lua
    bool verbose = false;
    std::vector<std::string> wrong;  // of the thing that is tried now
    int good = 0;
    std::unique_ptr<Life> life;
    const Thing* t = nullptr;
    Fields memo;  // what a step wants the later ones to know

    void check(bool ok, const std::string& what, const std::string& detail = {}) {
        if (ok) ++good;
        else wrong.push_back(what + (detail.empty() ? "" : "  -> " + detail));
        if (verbose) printf("    %s %s%s\n", ok ? "ok  " : "BAD ", what.c_str(), detail.empty() ? "" : ("  (" + detail + ")").c_str());
    }
    size_t number(const std::string& folder) const {
        for (size_t i = 0; i < life->host->mods().size(); ++i) if (life->host->mods()[i]->folder == folder) return i;
        return SIZE_MAX;
    }
    bool inMod(const std::string& source, const std::string& label, const std::string& part, const std::string& text, Fields* out) {
        lh::Host& host = *life->host;
        const size_t at = number(t->mod);
        std::string why;
        if (at == SIZE_MAX || !host.mods()[at]->on) return check(false, "the mod runs", at == SIZE_MAX ? "not there" : host.mods()[at]->error), false;
        host.tap.rehearsal = host.tap.gameMoney = true;
        if (!host.testStart(at, source, label, text, part, &why)) return check(false, "the step begins", why), false;
        const auto take = [&] {
            for (const auto& l : host.tap.log) {
                if (verbose && l.kind != "keep") printf("        %-7s %s\n", l.kind.c_str(), l.text.c_str());
                if (l.kind != "keep") continue;
                const size_t eq = l.text.find('=');
                (*out)[l.text.substr(0, eq)] = l.text.substr(eq + 1);
            }
            host.tap.log.clear();
            for (const auto& s : host.tap.said) if (s.verdict == 1) check(false, s.name, s.detail);
            host.tap.said.clear();
        };
        int guard = 0;
        while (host.tap.busy && host.mods()[at]->on && ++guard < 8000) life->run(50), host.tap.shot.clear(), take();
        take();
        if (!host.mods()[at]->on) check(false, "the mod stays on", host.mods()[at]->error);
        else if (host.tap.busy) check(false, "the step comes to an end");
        host.tap = {};
        return true;
    }
    Fields step(const std::string& what) {
        const std::string head = vhround::stepHead(t->id, what, memo);
        Fields out;
        inMod(t->part.empty() ? "@" + t->mod + "/main.lua" : "=" + t->part, t->id, t->part, head + things, &out);
        for (const auto& [key, value] : out) if (key.rfind("memo.", 0) == 0) memo[key.substr(5)] = value;
        life->calm();
        return out;
    }
    void book(const std::string& when) {  // the account book tells the same as the purse
        for (int w = 0; w < 2; ++w) {
            const int64_t moved = life->total(w) - (life->first[w].cash + life->first[w].bank), says = life->written(w);
            check(moved == says, when + ": the account book says what the purse says", std::string(w ? "Lucia" : "Jason") + " " + std::to_string(moved) + " in the purse, " + std::to_string(says) + " in the book");
        }
    }
    static int64_t num(const Fields& f, const char* key, int64_t none = 0) {
        const auto it = f.find(key);
        return it == f.end() ? none : std::strtoll(it->second.c_str(), nullptr, 10);
    }
    // Is the thing as expected, and did the money of the one who is played move by MOVED?
    // turns = true: the thing may have become the same sum of money by itself (chips that nobody plays with)
    int64_t turned(const Fields& now, const std::string& has) const {
        const auto it = now.find("has");
        return t->word("turns") == "true" && it != now.end() && it->second == "0" ? std::strtoll(has.c_str(), nullptr, 10) : 0;
    }
    void same(const std::string& when, const std::string& has, int64_t before, int64_t moved) {
        const Fields now = step("look");
        const auto it = now.find("has");
        const int64_t money = turned(now, has);
        if (money) return check(life->total(life->is) - before == moved + money, when + ": the thing or its money", std::to_string(life->total(life->is) - before) + ", wanted " + std::to_string(moved + money)), book(when);
        check(it != now.end() && it->second == has, when + ": the thing", (it == now.end() ? "?" : it->second) + ", wanted " + has);
        const int64_t is = life->total(life->is) - before;
        check(is == moved, when + ": the money", std::to_string(is) + ", wanted " + std::to_string(moved));
        book(when);
    }
    void clean(const Thing& one) {
        std::error_code ec;
        fs::remove_all(work / "scripts", ec), fs::remove_all(work / "data", ec), fs::remove_all(work / "VINCO", ec);
        fs::create_directories(work / "scripts"), fs::create_directories(work / "data" / "title" / "saves"), fs::create_directories(work / "VINCO");
        std::set<std::string> parts, mods{one.mod};
        if (!one.part.empty()) parts.insert(one.part);
        for (const std::string& w : one.with) (fs::exists(from / w) ? mods : parts).insert(w);
        if (!parts.empty()) mods.insert("better-life");
        for (const std::string& m : mods) {
            fs::copy(from / m, work / "scripts" / m, fs::copy_options::recursive, ec), life->on[m] = true;
            if (!fs::is_directory(work / "scripts" / m / "parts")) continue;
            const bool better = m == "better-life";
            std::string text = "{";
            for (const auto& p : fs::directory_iterator(work / "scripts" / m / "parts")) {
                const std::string id = p.path().filename().u8string();
                text += (text.size() > 1 ? ",\"" : "\"") + std::string(better ? "on." : "on:") + id + "\":" + (parts.count(id) ? "true" : "false");
            }
            if (better && !one.word("store").empty()) text += "," + one.word("store");
            write(work / "scripts" / m / (better ? "store.json" : "settings.json"), text + "}");
        }
    }

    void whole(const Thing& one) {
        t = &one, wrong.clear(), memo.clear();
        life = std::make_unique<Life>(work);
        life->verbose = verbose;
        clean(one);
        Life& l = *life;
        const auto sum = [&](const char* key, int64_t none) { const std::string w = one.word(key); return w.empty() ? none : std::strtoll(w.c_str(), nullptr, 10); };
        for (int w = 0; w < 2; ++w) l.pocket[w] = l.first[w] = {sum("wallet", 18000), sum("bank", 900000)};
        l.minutes = 5 * 1440 + static_cast<double>(sum("hour", 11)) * 60;
        l.look.ms = 1000;
        l.start(nullptr);
        l.run(3000);
        const Fields made = step("ready");
        const auto here = [&l] { return l.total(l.is); };
        l.save(1);
        const int64_t early = here();
        const Fields before = step("look");
        const std::string none = before.count("has") ? before.at("has") : "?";
        // ---- bought, and the key is pressed twice
        const Fields bought = step("buy");
        const std::string has = bought.count("has") ? bought.at("has") : "?";
        const int64_t price = num(bought, "price", -1), got = std::max<int64_t>(1, num(bought, "got", 1)), paid = early - here();
        const bool gives = one.word("gives") == "true";      // money comes with it: a loan, the advance of a sponsor
        check(gives ? price < 0 : price > 0 || (price == 0 && one.word("free") == "true"), "it has a price", std::to_string(price));
        const bool service = one.word("service") == "true";  // paid and used up: a taxi ride, a fine, a donation
        if (!service) check(has != none, "bought: it is there", has);
        check(paid == price * got, "bought: the price, once, also when the key is pressed twice", "paid " + std::to_string(paid) + ", the price is " + std::to_string(price) + (got > 1 ? ", got " + std::to_string(got) : ""));
        book("bought");
        if (one.word("works") == "true") check(step("works")["works"] == "true", "bought: it does what it is for");
        if (one.word("free") == "true") l.minutes += 30;     // with the same money two saves are told apart by the clock alone, from ten minutes on (save_core.h, kJump)
        l.save(2);
        const int64_t late = here();
        if (one.word("every") == "true") {  // all the articles of a counter, one after the other
            l.load(1);
            int all = 0;
            for (const auto& [key, how] : step("every"))
                if (key.rfind("every.", 0) == 0) ++all, check(how == "ok", "bought: " + key.substr(6), how);
            check(all > 0, "it has articles", std::to_string(all)), book("all articles");
            l.load(2);
        }
        if (service) return l.load(1), check(here() == early, "an earlier save: the money of then", std::to_string(here() - early)), book("an earlier save"), refused(one, none);
        // ---- what may happen to somebody
        const auto after = [&](const char* key) { const std::string w = one.word(key); return w.empty() || w == "kept" ? has : w == "lost" ? none : w; };
        if (one.word("death") != "skip") {
            const int64_t at = here();
            l.die(), same("after a death", after("death"), at, -sum("death_costs", 0));
            if (after("death") != has || here() != late) l.load(2);
        }
        if (one.word("arrest") != "skip") {
            const int64_t at = here();
            l.arrest(), same("after an arrest", after("arrest"), at, -sum("arrest_costs", 0));
            if (after("arrest") != has || here() != late) l.load(2);
        }
        {
            const int64_t mine = here();
            l.turn(1);
            const int64_t theirs = here();
            const Fields other = step("look");
            const std::string is = other.count("has") ? other.at("has") : "?", wants = one.word("other") == "own" ? none : one.word("other").empty() ? has : one.word("other");
            check(is == wants, "as the other character: " + std::string(one.word("other").empty() ? "both have it" : "it is not theirs"), is + ", wanted " + wants);
            check(here() == theirs, "the other character pays nothing", std::to_string(here() - theirs));
            l.turn(0), same("back as the first one", has, mine, 0);
        }
        if (one.word("off") != "skip") {
            const int64_t at = here();
            if (one.part.empty()) {
                l.host->setOn(number(one.mod), false), l.run(3000), l.host->setOn(number(one.mod), true), l.run(3000);
            } else {
                Fields out;
                inMod("@better-life/main.lua", "switch", "", "T.noSweep = true T.case('off and on', function() local s = T.need('switchPart') s('" + std::string(one.part) + "'" + ", false) T.wait(3000) s('" + std::string(one.part) + "'" +
                                                                  ", true) T.wait(3000) end)", &out);
            }
            l.calm(), same("switched off and on", after("off"), at, sum("off_pays", 0));
            if (after("off") != has || here() != late) l.load(2);
        }
        // ---- the saves
        l.end(), l.load(2, true);
        const Fields again = step("look");
        check(again.count("has") && (again.at("has") == has || turned(again, has)), "after a new start: the thing", (again.count("has") ? again.at("has") : "?") + ", wanted " + has);
        check(here() == late + turned(again, has), "after a new start: the money", std::to_string(here() - late)), book("after a new start");
        l.load(1);
        const Fields then = step("look");
        check(then.count("has") && then.at("has") == none, "an earlier save: it was not bought yet", (then.count("has") ? then.at("has") : "?") + ", wanted " + none);
        check(here() == early, "an earlier save: the money of then", std::to_string(here() - early)), book("an earlier save");
        l.load(2);
        const Fields back = step("look");
        check(back.count("has") && (back.at("has") == has || turned(back, has)), "the later save again: the thing", (back.count("has") ? back.at("has") : "?") + ", wanted " + has);
        check(here() == late + turned(back, has), "the later save again: the money", std::to_string(here() - late)), book("the later save again");
        // ---- the booking itself makes the game save, and it is loaded right after it
        for (const auto how : {Life::PAID, Life::UNPAID}) {
            l.load(1), l.slots.erase(Life::kAuto), l.autosaves = how;
            step("buy");
            l.run(6000), l.autosaves = Life::NO, l.calm(), filecore::settle();
            if (!l.slots.count(Life::kAuto)) break;          // paid from the wallet: the game does not save then
            const std::string when = how == Life::PAID ? "saved while it was booked" : "saved just before it was booked";
            const int64_t held = l.slots[Life::kAuto].pocket[0].cash + l.slots[Life::kAuto].pocket[0].bank;
            l.end(), l.load(Life::kAuto, true), l.run(8000), l.calm();
            const Fields mid = step("look");
            const std::string is = mid.count("has") ? mid.at("has") : "?";
            const int64_t moved = here() - held;
            // Either all of it or nothing, wherever the money was at that moment; of two that are bought one after the other one may be there, and paid.
            const double n0 = atof(none.c_str()), n1 = atof(has.c_str()), n = atof(is.c_str());
            const bool half = n1 > n0 && n > n0 && n < n1 && (n - n0) * double(late - early) == (n1 - n0) * double(here() - early);
            check(half || (is == has && here() == late) || (is == none && here() == early) || (turned(mid, has) && here() == late + turned(mid, has)), when + ": the thing and its price, or neither",
                  is + ", the money " + std::to_string(here() - early) + " from before, " + std::to_string(moved) + " since the load");
            l.end(), l.load(2, true);
        }
        // ---- sold
        if (one.word("sells") == "true") {
            if (one.word("turns") == "true") l.load(1), step("buy");
            const int64_t at = here();
            const Fields sold = step("sell");
            const int64_t worth = num(sold, "worth", -1), in = here() - at;
            check(worth >= 0, "it can be sold", std::to_string(worth));
            check(in == worth, "sold: the price that was shown, once", "came " + std::to_string(in) + ", shown " + std::to_string(worth));
            const std::string left = sold.count("has") ? sold.at("has") : "?", wants = one.word("left").empty() ? none : one.word("left");
            check(left == wants, "sold: it is gone", left + ", wanted " + wants);
            book("sold");
            l.save(3), l.load(3);
            same("the save after the sale", left, here(), 0);
        }
        l.load(1), refused(one, none);
    }
    void refused(const Thing& one, const std::string& none) {  // no money, no permit: nothing happens and nothing is booked
        if (one.word("gives") == "true") return;
        Life& l = *life;
        const auto here = [&l] { return l.total(l.is); };
        const int64_t left = one.word("poor").empty() ? 0 : std::strtoll(one.word("poor").c_str(), nullptr, 10);
        if (one.word("free") != "true") {
            l.first[0] = {l.first[0].cash - l.pocket[0].cash + left, l.first[0].bank - l.pocket[0].bank + 1};
            l.pocket[0] = {left, 1};
            const int64_t at = here();
            const Fields poor = step("poor");
            check(poor.count("has") && poor.at("has") == none, "without money: nothing", (poor.count("has") ? poor.at("has") : "?") + ", wanted " + none);
            check(here() == at, "without money: nothing is booked", std::to_string(here() - at)), book("without money");
        }
        if (one.word("permit") == "true") {
            l.load(1);
            const int64_t at = here();
            const Fields no = step("denied");
            check(no.count("has") && no.at("has") == none, "without the permit: nothing", (no.count("has") ? no.at("has") : "?") + ", wanted " + none);
            check(here() == at, "without the permit: nothing is booked", std::to_string(here() - at));
        }
        for (size_t i = 0; i < l.errors.size() && i < 3; ++i) check(false, "no error in the log", l.errors[i]);
        life->end(), life.reset();
    }
};

// ---- The round in the game (menu/keep_round.h, menu/release_keep.inc), played here with the real mods -------------------------
struct RoundStage final : vhround::Side {
    const fs::path from, work;
    const std::string things;
    std::unique_ptr<Life> life;
    vhround::Aside aside_;
    vhround::Owed owed;
    std::vector<std::string> lines;
    std::string mark;
    std::map<std::string, std::string> mine;  // the player's data as they went aside
    bool same = false;
    int64_t deathCosts = 0;
    bool dies = false, verbose = false;
    RoundStage(const fs::path& mods, const fs::path& folder, const std::string& text) : from(mods), work(folder), things(text), aside_{folder, folder / "keep-round"} {
        std::error_code e;
        fs::remove_all(work, e);
        fs::create_directories(work / "scripts"), fs::create_directories(work / "data" / "title" / "saves"), fs::create_directories(work / "VINCO");
        for (const char* m : {"better-life", "pet"}) fs::copy(from / m, work / "scripts" / m, fs::copy_options::recursive, e);
        write(work / "scripts" / "better-life" / "store.json", R"({"on.outdoors":true,"on.economy":true,"outdoors.my":{"gear":2,"wear":71,"food":9}})");
        write(work / "scripts" / "pet" / "store.json", R"({"mine":"a dog"})");
        write(work / "VINCO" / "VINCO_People.txt", "somebody\n"), write(work / "VINCO" / "VINCO_LuaMods.ini", "better-life=on\npet=off\n");
        life = std::make_unique<Life>(work);
        life->on = {{"better-life", true}, {"pet", false}};
        for (int w = 0; w < 2; ++w) life->pocket[w] = life->first[w] = {15000, 700000};
        life->minutes = 5 * 1440 + 660, life->look.ms = 1000;
        life->start(nullptr), life->run(4000), life->save(1);
        writeBook();
    }
    void writeBook() { write(work / "VINCO" / "account-book.txt", life->host->book().text()); }
    size_t mod(const std::string& folder) const {
        for (size_t i = 0; i < life->host->mods().size(); ++i) if (life->host->mods()[i]->folder == folder) return i;
        return SIZE_MAX;
    }
    void allOff() { for (size_t i = 0; i < life->host->mods().size(); ++i) if (life->host->mods()[i]->on) life->host->setOn(i, false); filecore::settle(); }
    std::map<std::string, std::string> files() const {
        std::map<std::string, std::string> all;
        filecore::settle();
        for (const std::string& way : vhround::Aside::listOf(work)) if (way != "VINCO/account-book.txt") all[way] = whole(work / fs::u8path(way));
        return all;
    }
    void line(const std::string& text) override { lines.push_back(text); if (verbose) printf("        %s\n", text.c_str()); }
    std::string ready() override { return {}; }
    bool aside(std::string* why) override {
        allOff(), writeBook();
        if (!aside_.take(why)) return false;
        mine = files();
        std::vector<std::string> parts;
        for (const auto& p : fs::directory_iterator(work / "scripts" / "better-life" / "parts")) parts.push_back(p.path().filename().u8string());
        std::error_code e;
        for (const std::string& way : vhround::Aside::listOf(work)) if (way.rfind("scripts/", 0) == 0) fs::remove(work / fs::u8path(way), e);
        write(work / "scripts" / "better-life" / "store.json", vhround::partsStore(parts));
        life->on = {{"better-life", true}, {"pet", false}}, life->loadedAll = false;
        return true;
    }
    void again() {  // the files are the player's: everything that knows them reads them once more
        life->keeper->turn(false), life->keeper->begin(*life, life->states, life->scripts), life->keeper->turn(true);
        life->host->book().read(whole(work / "VINCO" / "account-book.txt")), life->loadedAll = false;
    }
    bool back(std::string* why) override { 
        allOff();
        if (!aside_.back(why)) return false;
        same = files() == mine, again();  // looked at before the player's own mods run on
        return true;
    }
    bool begin(const vhround::Thing& t, const std::string& step, const Fields& memo, std::string* why) override {
        lh::Tap& tap = life->host->tap;
        tap = {}, tap.rehearsal = false, tap.gameMoney = true;
        return life->host->testStart(mod("better-life"), "=" + std::string(t.part), t.part, vhround::stepHead(t.id, step, memo) + things, t.part, why);
    }
    int state(Fields* out, std::string* why) override {
        lh::Tap& tap = life->host->tap;
        for (const auto& l : tap.log) if (l.kind == "keep") (*out)[l.text.substr(0, l.text.find('='))] = l.text.substr(l.text.find('=') + 1);
        tap.log.clear();
        int is = tap.busy ? 0 : 1;
        for (const auto& s : tap.said) if (s.verdict == 1) *why = s.detail, is = -1;
        if (is) tap = {};
        return is;
    }
    bool canDie() override { return true; }
    void die() override { dies = true; }
    bool pay(int64_t change, std::string* why) override { return life->bankMove(change, why); }
    bool pocket(int64_t change, std::string* why) override { return life->cashMove(change, why); }
    int64_t others(uint32_t since, const std::string& part, uint32_t* last) override { return vhround::others(life->host->book().entries(), life->is, since, part, last); }
    bool write(const std::string& text) override { return mark = text, true; }
    static void write(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }
    void owe(const vhround::Owed::One& one) override { owed.add(one); }

    // The round to its end, or until a line has TEXT in it.
    void play(int number, const std::string& until = {}) {
        vhround::Mark m;
        m.read(mark);
        vhround::Round round(*this, number, m);
        bool saved = false;
        for (int i = 0; i < 60000 && !round.over(); ++i) {
            const bool down = std::exchange(dies, false);
            if (down) life->health = 0, life->host->event("player_died", "{}");
            for (int n = 0; n < (down ? 150 : 1); ++n) {
                if (down && n == 40) life->faded = true;
                if (down && n == 60) life->health = 200, life->newBody(), life->pocket[life->is].cash -= deathCosts;
                if (down && n == 70) life->faded = false, life->host->event("player_spawned", "{}");
                life->run(100);
                if (!down || n % 3 == 0) round.tick(look());
            }
            if (!saved && number == 1 && !lines.empty() && lines.back().find("question buy-" + vhround::nameOf(std::end(vhround::kThings)[-1].id) + " done") != std::string::npos) {
                life->run(9000), round.tick(look()), life->save(2), saved = true;
            }
            if (!until.empty() && !lines.empty() && lines.back().find(until) != std::string::npos) return;
        }
    }
    vhround::Now look() const {
        vhround::Now n;
        n.ms = life->look.ms, n.playing = life->loadedAll && !life->look.loading && !life->faded, n.alive = life->health > 0, n.holds = life->keeper->holds();
        n.busy = life->moneyMoves() || life->look.ms < life->freeAt, n.minute = life->minute(), n.cash = life->cash(), n.bank = life->bank();
        for (const auto& s : life->keeper->book().states) if (!s.left && !s.stamp.empty() && s.no > n.save) n.save = s.no, n.saveMinute = s.at.minute, n.saveCash = s.at.cash, n.saveBank = s.at.bank;
        return n;
    }
    int count(const std::string& text) const { return static_cast<int>(std::count_if(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(text) != std::string::npos; })); }
    std::string last() const { return lines.empty() ? "" : lines.back(); }
};
int playRounds(const fs::path& from, const fs::path& base, const std::string& things, bool verbose) {
    int bad = 0, good = 0;
    const auto check = [&](bool ok, const std::string& what, const std::string& detail = {}) { (ok ? good : bad) += 1; if (!ok || verbose) printf("%s the round: %s%s\n", ok ? "pass" : "FAIL", what.c_str(), detail.empty() ? "" : ("  (" + detail + ")").c_str()); };
    const int all = static_cast<int>(std::size(vhround::kThings));
    {   // as it should be
        RoundStage s(from, base / "round", things);
        s.verbose = verbose;
        const int64_t money = s.life->total(0);
        s.play(1);
        check(s.last() == "ROUND k1 over: " + std::to_string(all + 2) + " answered, 0 unclear, 0 skipped, 0 left", "the first half", s.last());
        check(!s.count("DIFFERENT"), "each thing cost its price", std::to_string(s.count("DIFFERENT")));
        check(s.life->total(0) < money, "something was bought", std::to_string(s.life->total(0) - money));
        s.life->end(), s.life->load(2, true), s.lines.clear();
        s.play(2);
        check(s.last().find(" 0 unclear, ") != std::string::npos && s.last().find(" 0 left") != std::string::npos && s.count(" answered ") >= 2 * all, "the second half", s.last());
        check(!s.count("DIFFERENT"), "everything stayed, through a new start and a death", std::to_string(s.count("DIFFERENT")) + " differ");
        check(s.life->total(0) == money, "the money is back to the dollar", std::to_string(s.life->total(0) - money));
        check(!s.mine.empty() && s.same, "the player's data are as they were", std::to_string(s.mine.size()) + " files");
        check(s.mark.empty(), "no mark is left");
        s.life->run(8000);
        const Life::Slot& save = s.life->slots[2];
        check(s.owed.of(save.at.minute, save.at.cash, save.at.bank) == money - save.at.cash - save.at.bank, "the save of the round is known, and what it lacks", s.owed.text());
        check(!s.owed.of(save.at.minute, save.at.cash + 1, save.at.bank), "another save is not");
        s.life->end();
    }
    {   // no cash at all, as in the save the first run in the game had: it comes from the account, and all of it goes back
        RoundStage s(from, base / "round", things);
        s.verbose = verbose;
        const int64_t money = s.life->total(0);
        s.life->pocket[0] = {0, money};
        s.play(1);
        check(s.count("taken from the account as cash") == 1 && !s.count("DIFFERENT") && !s.count("was not bought"), "without cash: taken from the account first", s.last());
        s.life->end(), s.life->load(2, true), s.lines.clear();
        s.play(2);
        check(!s.count("DIFFERENT") && s.life->total(0) == money, "and the money is back to the dollar", std::to_string(s.life->total(0) - money));
        s.life->end();
    }
    {   // the game was loaded to a save from before the round
        RoundStage s(from, base / "round", things);
        const int64_t money = s.life->total(0);
        s.play(1), s.life->end(), s.life->load(1, true), s.lines.clear(), s.play(2);
        check(!s.count(" answered ") || s.count(" answered ") == 1, "a save from before it: unclear, no failure", s.last());
        check(!s.count("DIFFERENT") && s.count(" done: unclear ") > all, "and nothing is called different");
        check(s.life->total(0) == money && s.same && s.mark.empty(), "and data and money are the player's", std::to_string(s.life->total(0) - money));
        s.life->end();
    }
    {   // a death that costs money, and a mod that forgets: both are seen, and the money comes back all the same
        RoundStage s(from, base / "round", things);
        const int64_t money = s.life->total(0);
        s.deathCosts = 250;
        s.play(1);
        s.life->end(), s.life->load(2, true), s.lines.clear();
        s.play(2, "question start-outdoors-provisions done");
        check(s.count("DIFFERENT") == 0, "nothing is different yet");
        s.life->end();  // ends in the middle, as a crash does: the second half is begun once more
        s.life->load(2, true), s.lines.clear();
        s.life->host->setOn(s.mod("better-life"), false), filecore::settle();
        std::string store = whole(s.work / "scripts" / "better-life" / "store.json");
        const size_t at = store.find("\"outdoors.my\"");
        check(at != std::string::npos, "the store has the food");
        if (at != std::string::npos) store.replace(at, 13, "\"outdoors.lost\"");
        RoundStage::write(s.work / "scripts" / "better-life" / "store.json", store), s.life->host->setOn(s.mod("better-life"), true), s.life->run(3000);
        s.play(2);
        check(s.count("outdoors:provisions, after the new start") == 1 && s.count("DIFFERENT") >= 2, "a thing that is gone is found out", std::to_string(s.count("DIFFERENT")));
        check(std::any_of(s.lines.begin(), s.lines.end(), [](const std::string& l) { return l.find("the money, after the death: before") != std::string::npos && l.find("DIFFERENT") != std::string::npos; }), "the bill of a death is seen");
        check(s.life->total(0) == money, "the money is back to the dollar", std::to_string(s.life->total(0) - money));
        s.life->end();
    }
    {   // the program ended in the middle of the first half: the next start puts everything back
        RoundStage s(from, base / "round", things);
        s.play(1, "question buy-shops-goods done");
        s.life->end(), filecore::settle();
        check(s.files() != s.mine, "the mods of the round had their own data");
        vhround::Mark m;
        std::string said;
        m.read(s.mark);
        check(vhround::undoBroken(s.aside_, 0, &m, &said) && s.files() == s.mine && m.empty(), "a round that was broken off is undone", said);
        check(!vhround::undoBroken(s.aside_, 0, &m, &said), "once");
    }
    printf("the round in the game, played here: %d right, %d wrong\n", good, bad);
    return bad;
}

// ---- The list ---------------------------------------------------------------------------------------------------------------
std::vector<Thing> listOf(const std::string& text, std::string* why) {
    std::vector<Thing> all;
    lua_State* const L = luaL_newstate();
    luaL_openlibs(L);
    if (luaL_loadstring(L, ("local LIST = true " + text).c_str()) != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK) return *why = lua_tostring(L, -1), lua_close(L), all;
    for (lua_Integer i = 1; lua_rawgeti(L, -1, i) == LUA_TTABLE; ++i, lua_pop(L, 1)) {
        Thing t;
        for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
            const std::string key = lua_tostring(L, -2);
            if (lua_istable(L, -1)) {
                for (lua_Integer n = 1; lua_rawgeti(L, -1, n) == LUA_TSTRING; ++n, lua_pop(L, 1)) t.with.push_back(lua_tostring(L, -1));
                lua_pop(L, 1);
            } else if (lua_isboolean(L, -1) || lua_type(L, -1) == LUA_TNUMBER || lua_type(L, -1) == LUA_TSTRING) {
                t.say[key] = lua_isboolean(L, -1) ? lua_toboolean(L, -1) ? "true" : "false" : lua_tostring(L, -1);
            } else if (lua_isfunction(L, -1)) {
                t.say[key] = "true";  // the entry has this step
            }
        }
        t.id = t.word("id"), t.mod = t.word("mod"), t.part = t.word("part");
        all.push_back(std::move(t));
    }
    lua_close(L);
    return all;
}

// A stall with one fault at a time. {fault, the words of the complaint that has to come}
const std::pair<const char*, const char*> kFaults[] = {
    {"", ""}, {"twice", "bought: the price, once"}, {"dear", "bought: the price, once"}, {"forgets", "after a new start: the thing"}, {"file", "an earlier save: it was not bought yet"},
    {"death", "after a death: the thing"}, {"bill", "after an arrest: the money"}, {"other", "as the other character"}, {"off", "switched off and on: the thing"}, {"sells twice", "sold: the price that was shown"},
    {"keeps", "sold: it is gone"}, {"credit", "without money: nothing"}, {"refund", "after a new start: the money"}};
const char* const kStall = R"(
local cars = vh.store.get("cars", 0)
if BAD == "file" then cars = tonumber(vh.read_file("cars.txt") or "") or cars end
local function keep() if BAD ~= "forgets" then vh.store.set("cars", cars) end if BAD == "file" then vh.write_file("cars.txt", tostring(cars)) end end
local busy = false
local function buy()
  if busy and BAD ~= "twice" or cars > 0 and BAD ~= "twice" then return end
  busy = true
  local sum = BAD == "dear" and 401 or 400
  if not vh.cash_take(sum, "a car") and BAD ~= "credit" then busy = false return end
  cars, busy = 1, false
  keep()
end
local function sell()
  if cars < 1 and BAD ~= "sells twice" then return end
  if not vh.cash_add(250, "a car") then return end
  if BAD ~= "keeps" then cars = 0 end
  keep()
end
vh.on("player_died", function() if BAD == "death" then cars = 0 keep() end end)
vh.on("wanted_changed", function() if BAD == "bill" then vh.cash_take(7, "a bill") end end)
vh.on("player_spawned", function() if BAD == "other" then local k = vh.model_name(vh.model_key(vh.native("PLAYER::PLAYER_PED_ID"))) if k == "player_lucia" then cars = 0 end end end)
vh.on_stop(function() if BAD == "off" then vh.store.set("cars", 0) end end)
if BAD == "refund" and cars > 0 then vh.after(2000, function() vh.cash_add(9, "again") end) end
local page = vh.page("Stall")
page:action("Buy a car, $400", buy)
page:action("Sell the car, $250", sell)
)";

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) return printf("keeptest <mods-builtin/scripts> <keep.lua> <work folder> [only] [-v] [-part n/m]\n"), 2;
    std::string only;
    bool verbose = false;
    int part = 0, of = 1;
    for (int i = 4; i < argc; ++i) {
        const std::string word = argv[i];
        if (word == "-v") verbose = true;
        else if (word == "-part" && i + 1 < argc) (void)sscanf_s(argv[++i], "%d/%d", &part, &of), --part;
        else only = word;
    }
    SetConsoleOutputCP(CP_UTF8);
    vinco::sample::Game sample;
    sample.use();
    for (uint64_t ms = 0; ms < 60000 && !vinco::goods::list(); ms += 100) vinco::goods::tick(ms);
    const fs::path from = fs::absolute(argv[1]), base = fs::absolute(argv[3]);
    if (const char* no = takeWork(from, base, false)) return printf("keeptest: FAIL - the work folder %s\n", no), 2;
    printf("keeptest: the mods of %s\n", from.u8string().c_str());
    int bad = 0, good = 0, tried = 0;

    if (part == 0 && only.empty() || only == "round") bad += playRounds(from, base, whole(fs::path(argv[2])), verbose);

    // ---- the test itself: it has to find each of these faults, and none in the honest stall
    const std::string text = whole(fs::path(argv[2]));
    if (part == 0 && only.empty() || only == "stall") {
        for (const auto& [fault, wants] : kFaults) {
            const fs::path mods = base / "stall" / "mods";
            std::error_code ec;
            fs::remove_all(base / "stall", ec), fs::create_directories(mods / "stall");
            write(mods / "stall" / "main.lua", "local BAD = '" + std::string(fault) + "'" + kStall);
            write(mods / "stall" / "manifest.ini", "name = Stall\npermissions = files, natives, cash\n");
            Trial t{mods, base / "stall" / "run", text};
            t.verbose = verbose;
            Thing one;
            one.id = "stall:car", one.mod = "stall", one.say = {{"sells", "true"}};
            t.whole(one);
            const bool found = std::any_of(t.wrong.begin(), t.wrong.end(), [&, w = std::string(wants)](const std::string& s) { return s.find(w) != std::string::npos; });
            const bool ok = *fault ? found : t.wrong.empty();
            ok ? ++good : ++bad;
            if (!ok || verbose) printf("%s the test itself: %s\n", ok ? "pass" : "FAIL", *fault ? ("a stall that is wrong in \"" + std::string(fault) + "\" is found out").c_str() : "an honest stall passes");
            if (!ok) for (const std::string& w : t.wrong) printf("       %s\n", w.c_str());
        }
        printf("the test itself: %d faults of a stall, %s\n", static_cast<int>(std::size(kFaults)) - 1, bad ? "NOT all found" : "all found");
    }

    std::string why;
    const std::vector<Thing> all = listOf(text, &why);
    if (all.empty()) return printf("keeptest: FAIL - the list: %s\n", why.c_str()), 1;
    int number = -1;
    for (const Thing& one : all) {
        if (one.id == "stall:car") continue;
        if (!only.empty() ? one.id.rfind(only, 0) != 0 && one.name() != only : ++number % of != part) continue;
        if (!fs::exists(from / one.mod) || !one.part.empty() && !fs::exists(from / one.mod / "parts" / one.part)) { printf("FAIL %s: there is no %s\n", one.id.c_str(), one.name().c_str()), ++bad; continue; }
        Trial t{from, base / "run", text};
        t.verbose = verbose;
        t.whole(one);
        ++tried, good += t.good;
        const std::string fault = one.word("fault");  // known, and written down: somebody else's to repair
        std::vector<std::string> left;
        bool stillThere = false;
        for (const std::string& w : t.wrong) {
            if (!fault.empty() && w.find(fault) != std::string::npos) stillThere = true;
            else left.push_back(w);
        }
        if (!fault.empty()) printf("%s %s: known fault \"%s\"%s\n", stillThere ? "KNOWN" : "FAIL", one.id.c_str(), fault.c_str(), stillThere ? "" : " is not there any more: take it out of the list"), bad += !stillThere;
        printf("%s %s: %d right, %d wrong\n", left.empty() ? "pass" : "FAIL", one.id.c_str(), t.good, static_cast<int>(left.size()));
        for (const std::string& w : left) printf("       %s\n", w.c_str()), ++bad;
        fflush(stdout);
    }
    if (!tried && only != "stall" && only != "round") return printf("keeptest: FAIL - nothing is called \"%s\"\n", only.c_str()), 1;
    printf("keeptest: %s - %d things, %d right, %d wrong\n", bad ? "FAIL" : "PASS", tried, good, bad);
    return bad ? 1 : 0;
}
