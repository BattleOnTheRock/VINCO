// The account book of all mods (menu/account_book.h) alone, then in the real host: two mods that book at once, a hundred days in fast
// motion with a wallet that lets bookings wait, fits them in part or gives them up, and saves that are loaded again.
#include <windows.h>

#include <deque>
#include <random>

#include "../menu/account_book.h"
#include "../menu/file_core.h"
#include "../menu/lua/inside.h"
#include "../menu/money_queue.h"
#include "../menu/save_guard.h"
#include "../menu/save_states.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using namespace vhbook;
using vtest::check;
namespace {

std::string num(int64_t n) { return std::to_string(n); }
Entry entry(int64_t sum, const char* mod = "a", int pot = CASH, int64_t minute = 100, int who = 0) {
    Entry e;
    e.sum = sum, e.mod = mod, e.pot = pot, e.minute = minute, e.who = who;
    return e;
}
int64_t sumOf(const Book& b, int pot, int who = -2) {
    Wish w;
    w.who = who;
    Sums s;
    b.look(w, 0, &s);
    return s.pot[pot];
}

void rules() {
    Book b;
    check("an empty book has no text", b.text().empty() && b.empty());
    b.add(entry(100)), b.add(entry(-30, "b", BANK, 2000, 1)), b.add(entry(500, "a", TIED, 3000));
    Entry odd = entry(5, "tab\there\nline");
    odd.why = std::string(300, 'x') + "\xC3\xA4";
    b.add(odd);
    check("control characters and length", b.entries().back().mod == "tab here line" && b.entries().back().why.size() == kWhyMost);
    Entry umlaut = entry(1);
    umlaut.why = std::string(kWhyMost - 1, 'x') + "\xC3\xA4";
    b.add(umlaut);
    check("never cut inside a character", b.entries().back().why == std::string(kWhyMost - 1, 'x'));
    Sums s;
    Wish w;
    check("newest first, at most so many", b.look(w, 2, &s).size() == 2 && b.look(w, 2)[0]->id == 5 && s.count == 5 && s.pot[CASH] == 106 && s.pot[BANK] == -30 && s.pot[TIED] == 500);
    w.mod = "b";
    check("one mod", b.look(w, 9, &s).size() == 1 && s.pot[BANK] == -30 && s.pot[CASH] == 0);
    w = {}, w.since = 2000, w.until = 2999;
    check("a time", b.look(w, 9).size() == 1);
    w = {}, w.pot = CASH, w.who = 1;
    check("the wallet of the other one", b.look(w, 9).empty());

    const std::string text = b.text();
    Book again;
    check("the text brings all of it back", again.read(text) && again.text() == text && again.entries().size() == 5 && again.add(entry(1)) == 6);
    int taken = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        std::string bad = text;
        bad[i] ^= 1;
        taken += again.read(bad);
        taken += i && again.read(text.substr(0, i));
    }
    check("one changed byte or a cut text: nothing of it is taken", taken == 0 && again.entries().size() == 6, num(taken));
    const auto sealed = [](const std::string& t) { return t + "end " + vhsave::blobName(t) + "\n"; };
    const std::string head = std::string(kHead) + "\nlast 3\n";
    check("whole, but not a book", !again.read(sealed("")) && !again.read(sealed("hello\n")) && !again.read(sealed(std::string(kHead) + "\n")) && !again.read(sealed(head + "4 1 0 0 5\ta\t\n")) &&
                                       !again.read(sealed(head + "3 1 0 9 5\ta\t\n")) && !again.read(sealed(head + "3 1 7 0 5\ta\t\n")) && !again.read(sealed(head + "3 1 0 0\ta\t\n")) && !again.read(sealed(head + "3 1 0 0 x\ta\t\n")) &&
                                       !again.read(sealed(head + "before 5 1 0 0 0 0\n")) && !again.read(sealed(head + "3 1 0 0 5 a\n")));
    check("an entry of that kind is taken", again.read(sealed(head + "3 1 0 0 5\ta\t\n")) && sumOf(again, CASH) == 5);
    check("no text: the save is older than the book", again.read("") && again.empty() && again.text().empty());
}

void bounds() {
    Book b;
    int64_t cash = 0, bank = 0;
    for (int i = 1; i <= 3 * static_cast<int>(kMost); ++i) {
        const int who = i % 3 - 1;
        b.add(entry(i % 7 - 3, i % 2 ? "one" : "two", i % 2 ? CASH : BANK, i, who));
        (i % 2 ? cash : bank) += i % 7 - 3;
    }
    check("never more than so many", b.entries().size() == kMost);
    check("the sums keep what is gone", sumOf(b, CASH) == cash && sumOf(b, BANK) == bank, num(sumOf(b, CASH)) + " " + num(cash));
    check("for each person", sumOf(b, CASH, 0) + sumOf(b, CASH, 1) + sumOf(b, CASH, -1) == cash);
    Book again;
    check("and after the file as well", again.read(b.text()) && sumOf(again, CASH) == cash && sumOf(again, BANK, 1) == sumOf(b, BANK, 1) && again.text() == b.text());
    Book full;
    Entry longest = entry(-2000000, "", CASH, 9999999999);
    longest.mod.assign(200, 'm'), longest.why.assign(200, 'w');
    for (size_t i = 0; i < kMost + 5; ++i) full.add(longest);
    check("the largest text has room", full.text().size() < kTextMost && again.read(full.text()), num(static_cast<int64_t>(full.text().size())));
}

void settling() {
    Book b;
    b.add(entry(100), 1), b.add(entry(200), 2), b.add(entry(300), 3);
    check("what waits counts at once, but is in no text", sumOf(b, CASH) == 600 && b.text().find("\t") == std::string::npos);
    check("all of it came", b.settle(1, 100) == 0 && sumOf(b, CASH) == 600);
    const uint32_t part = b.settle(2, 150);
    check("only a part fitted", part && b.find(part)->sum == -50 && b.find(part)->why == kNotBooked && b.find(part)->mod == "a" && sumOf(b, CASH) == 550);
    b.settle(3, 0);
    check("given up", sumOf(b, CASH) == 250 && b.settle(3, 0) == 0 && b.settle(77, 5) == 0);
    Book saved;
    check("the text agrees again", saved.read(b.text()) && sumOf(saved, CASH) == 250);
    // A save is loaded while something waits: its book has no such entry, and gets one when the money comes after all.
    b.add(entry(40, "late"), 4), b.add(entry(50, "never"), 5);
    const std::string before = saved.text();
    check("a load meanwhile", b.read(before) && sumOf(b, CASH) == 250);
    const uint32_t late = b.settle(4, 40);
    check("it comes in the loaded save", late && b.find(late)->mod == "late" && sumOf(b, CASH) == 290 && b.settle(5, 0) == 0 && sumOf(b, CASH) == 290);
    Book crowded;
    crowded.add(entry(1), 9);
    for (size_t i = 0; i < kMost + 10; ++i) crowded.add(entry(1));
    check("what waits is never dropped for its age", crowded.entries().front().ticket == 9 && crowded.settle(9, 1) == 0 && sumOf(crowded, CASH) == static_cast<int64_t>(kMost) + 11);
}

void held() {  // pay while the save protection asks (save_guard.h)
    vhsave::Held h;
    std::map<uint32_t, int64_t> told;
    const auto settle = [&](uint32_t t, int64_t came) { told[t] = came; };
    h.add(1, 4000, false), h.add(2, 4000, false), h.add(3, 100, true);
    int turn = 0;
    const auto book = [&](const vhsave::Held::One& one, int64_t* amount) { return one.account ? vhsave::Held::refused : turn++ == 0 ? (*amount = one.amount, vhsave::Held::came) : vhsave::Held::busy; };
    check("held: each by itself", h.sum() == 8100 && h.pay(5, book, settle) == 100 && told[1] == 4000 && told[3] == 0 && h.list.size() == 1);
    check("held: busy is tried again, not for ever", h.pay(6, book, settle) == 0 && h.pay(5 + vhsave::Held::kPatience, book, settle) == 4000 && told[2] == 0 && !h.any());
    h.add(4, 7, false);
    check("held: a no", h.drop(settle) == 7 && told[4] == 0 && !h.any());
}

// ---- In the host ----------------------------------------------------------------------------------------------------------------
// Two mods: one with parts of several files, as Better Life has them, one alone.
const char* const kLife = R"(
local real = vh
local running = {}
local function call(run, fn, ...) return (function(ok, ...) return ... end)(pcall(fn, ...)) end
local function guard(run, fn) return function(...) return call(run, fn, ...) end end
local PART = [==[
  vh.cash_add(1, "while the part starts")
  local more = load("return function(n, why) return vh.cash_take(n, {why = why}) end", "=more", "t", _ENV)()
  vh.on("pay", function(_, v) if v.sum > 0 then vh.cash_add(v.sum, v.why) else more(-v.sum, v.why) end end)
  vh.on("bank", function(_, v) if v.sum > 0 then vh.bank_add(v.sum) else vh.bank_take(-v.sum, 7) end end)
]==]
local run = {part = {id = "economy"}}
local own = setmetatable({on = function(name, fn) return real.on(name, guard(run, fn)) end}, {__index = real})
load(PART, "=economy", "t", setmetatable({vh = own}, {__index = _G}))()
)";
const char* const kAlone = R"(
heard = {n = 0, sum = 0}
vh.on("pay2", function(_, v) local ok, why = vh.cash_add(v.sum) vh.log(("paid %d %s%s"):format(v.sum, ok, why)) end)
vh.on("ledger_new", function(_, v) heard.n = heard.n + 1; heard.sum = heard.sum + v.sum; heard.last = v end)
vh.on("ask", function(_, v)
  local list, sums = vh.ledger(v.wish)
  local one = list[1] or {}
  vh.log(("%d of %d: %s %s %s %s %s"):format(#list, sums.count, one.mod, one.pot, one.sum, one.day, one.why))
end)
vh.on("sums", function() local _, s = vh.ledger{max = 0} vh.log(("sums %d %d"):format(s.cash, s.bank)) end)
vh.on("told", function() vh.log(("told %d %d %s"):format(heard.n, heard.sum, heard.last and heard.last.mod)) end)
vh.on("note", function() vh.ledger_note("tied", 700, "Bail"); vh.ledger_note("tied", -700, "Bail") local ok, why = pcall(vh.ledger_note, "cash", 5) vh.log(tostring(ok)) end)
)";

struct Stage final : lh::Game, vhsave::Side {  // a wallet as ledger.cpp has it: one booking at a time, the next ones wait
    const fs::path root, scripts = root / "scripts", saves = root / "saves";
    std::unique_ptr<lh::Host> host;
    vhsave::Keeper keeper;
    vhsave::Look look;
    std::vector<std::string> lines;
    std::string waiting;
    int64_t wallet = 1000, account = 5000;
    uint32_t next = 0;
    uint64_t free = 0;          // the wallet books again from then on
    bool never = false;         // the game refuses everything
    bool reads = false;         // the host can read what the wallet holds
    bool shut = false;          // the account refuses
    vhqueue::Queue queue;
    std::deque<uint32_t> tickets;
    std::vector<std::pair<uint32_t, int64_t>> came;
    std::map<int, vhsave::World> inSlot;
    int version = 0;

    explicit Stage(const fs::path& folder) : root(folder) {
        fs::create_directories(root / "VINCO"), fs::create_directories(saves);
        for (const auto& [name, text] : {std::pair{"life", kLife}, std::pair{"alone", kAlone}}) {
            fs::create_directories(scripts / name);
            filecore::writeWhole(scripts / name / "main.lua", text);
            filecore::writeWhole(scripts / name / "manifest.ini", "permissions = cash\n");
        }
        look.now = {0, 1000 * 1440, wallet, account}, look.body = "1.1", look.ms = 1000;
        host = std::make_unique<lh::Host>(*this);
        keeper.begin(*this, root / "VINCO", scripts);
        host->loadAll(scripts.wstring());
    }
    uint64_t ticks() override { return look.ms; }
    uint64_t runNumber() override { return 1; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& line) override { lines.push_back(line); }
    void notify(const std::string& words) override { lines.push_back(words); }
    lh::NativeAnswer callNative(uint64_t, const uint64_t*, int) override { return {}; }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    // ---- money
    int64_t cash() override { return reads ? queue.after(wallet) : -1; }
    int who() override { return look.now.who; }
    int64_t minute() override { return look.now.minute; }
    bool ticket(uint32_t n) override { return next = n, true; }
    int64_t bookNow(int64_t change) {  // what of it really moves
        const int64_t is = change > 0 ? std::min(change, std::max<int64_t>(0, vhqueue::kWallet - wallet)) : wallet + change < 0 ? 0 : change;
        return wallet += is, is;
    }
    bool walletMove(int64_t change, std::string* why) {
        if (queue.list.empty() && look.ms >= free && !never) {
            const int64_t is = bookNow(change);
            if (!is) return *why = "no", false;
            free = look.ms + 4000;
            return host->booked(next, is), true;
        }
        *why = queue.add(change, wallet, look.ms);
        if (!why->empty()) return false;
        return tickets.push_back(next), true;
    }
    bool cashAdd(int64_t n, std::string* why) override { return walletMove(n, why); }
    bool cashTake(int64_t n, std::string* why) override { return walletMove(-n, why); }
    bool bankMove(int64_t n, std::string* why) override {
        if (shut || account + n < 0) return *why = "no", false;
        return account += n, host->booked(next, n), true;
    }
    void tickMoney() {
        const size_t before = queue.list.size();
        int64_t is = 0;
        if (!keeper.holds()) queue.tick(look.ms, [&](int64_t change) { return never || look.ms < free ? 0 : (is = bookNow(change)) ? (free = look.ms + 4000, 1) : -1; });
        if (queue.list.size() < before) came.emplace_back(tickets.front(), is), tickets.pop_front();
        if (!keeper.holds()) for (const auto& [t, sum] : std::exchange(came, {})) host->booked(t, sum);
    }
    // ---- the menu, as save_pages.inc does it
    vhsave::Texts stores() override {
        auto all = host->stores(scripts.wstring());
        all[kStoreName] = host->book().text();
        return all;
    }
    void putStores(const vhsave::Texts& texts) override {
        auto mods = texts;
        if (const auto book = mods.extract(kStoreName); !book.empty()) check("the book of a save is whole", host->book().read(book.mapped()));
        host->putStores(scripts.wstring(), mods);
    }
    bool files(vhsave::Slots& out) override { return vhsave::listSaves(saves, out); }
    void event(const std::string& json) override { waiting = json; }
    bool ask(const vhsave::Question&, std::function<void(const std::string&, bool)>) override { return true; }
    void tell(const std::string&) override {}
    void run(int ms) {
        for (int gone = 0; gone < ms; gone += 100) {
            look.ms += 100;
            if (!look.loading && look.ms % 2000 == 0) ++look.now.minute;
            if (!look.loading) look.now.cash = wallet, look.now.bank = account;
            keeper.tick(look), tickMoney();
            if (!waiting.empty()) host->event("save_loaded", std::exchange(waiting, {}));
            host->frame(keeper.holds());
        }
    }
    void save(int slot) {
        look.saving = true;
        run(700);
        char name[16];
        snprintf(name, sizeof name, "SARC%04d", slot);
        const fs::path in = saves / name;
        fs::create_directories(in);
        filecore::writeWhole(in / "blobs", std::string(100 + static_cast<size_t>(++version), 'x'));
        inSlot[slot] = look.now, inSlot[slot].cash = savedCash, inSlot[slot].bank = savedBank;
        look.saving = false;
        run(4000);
    }
    int64_t savedCash = 0, savedBank = 0;
    void load(int slot) {
        look.loading = look.screen = true;
        run(3000);
        look.now = inSlot[slot], wallet = look.now.cash, account = look.now.bank, look.body = "1." + std::to_string(look.ms);
        look.loading = look.screen = false;
        run(6000);
    }
    void say(const std::string& event, const std::string& json = "{}") { host->event(event, json), run(100); }
    std::string last() const { return lines.empty() ? "" : lines.back(); }
    bool agrees() const { return 1000 + sumOf(host->book(), CASH) == wallet && 5000 + sumOf(host->book(), BANK) == account; }
    std::string both() const { return "wallet " + num(wallet) + " book " + num(1000 + sumOf(host->book(), CASH)) + ", account " + num(account) + " book " + num(5000 + sumOf(host->book(), BANK)); }
};
bool ends(const std::string& text, const std::string& with) { return text.size() >= with.size() && text.compare(text.size() - with.size(), with.size(), with) == 0; }

void mods(const fs::path& folder) {
    Stage s(folder / "mods");
    s.run(5000);
    const auto& list = s.host->book().entries();
    check("while a part starts: its own name", list.size() == 1 && list[0].mod == "economy" && list[0].why == "while the part starts" && list[0].who == 0 && list[0].minute >= 1000 * 1440, s.last());
    s.say("pay", R"({"sum":-20,"why":"Rent"})");
    check("from a second file of the part: the part", list.size() == 2 && list[1].mod == "economy" && list[1].why == "Rent" && list[1].sum == -20, list.back().mod);
    s.run(5000), s.say("pay2", R"({"sum":7})");
    check("a mod alone, without a reason", list.size() == 3 && list[2].mod == "alone" && list[2].why.empty());
    s.run(5000), s.say("bank", R"({"sum":250})"), s.say("bank", R"({"sum":-50})");
    check("the account; a number is no reason", list.size() == 5 && list[4].pot == BANK && list[4].sum == -50 && list[4].why.empty() && s.agrees(), s.both());
    s.say("bank", R"({"sum":-99999})");
    check("what is refused is not written down", list.size() == 5);
    s.say("told");
    check("ledger_new for every booking", ends(s.last(), "told 4 187 economy") || ends(s.last(), "told 5 188 economy"), s.last());
    s.say("ask", R"({"wish":{"from":"economy","pot":"cash","since":1000}})");
    check("vh.ledger", ends(s.last(), "2 of 2: economy cash -20 1000 Rent"), s.last());
    s.say("ask", R"({"wish":{"from":"nobody"}})");
    check("vh.ledger: nothing", ends(s.last(), "0 of 0: nil nil nil nil nil"), s.last());
    s.say("note");
    check("notes move nothing, and only the two pots take one", ends(s.last(), "false") && list.size() == 7 && list[5].pot == TIED && s.agrees(), s.last());
    // Two at once
    s.run(5000);
    s.host->event("pay", R"({"sum":100,"why":"Wage"})"), s.host->event("pay2", R"({"sum":30})"), s.host->event("pay", R"({"sum":-5,"why":"Coffee"})");
    s.run(100);
    check("two mods at once: all three are written, two wait", list.size() == 10 && !list[7].ticket && list[8].ticket && list[9].ticket);
    s.run(15000);
    check("and in the end it agrees", s.agrees() && !list[9].ticket, s.both());
    check("no error of the mods", std::none_of(s.lines.begin(), s.lines.end(), [](const std::string& l) { return l.find("error") != std::string::npos; }));
}

// The wallet holds $20,000. What a mod pays in and what no longer fits there is not lost: it goes into the account.
void fullWallet(const fs::path& folder) {
    Stage s(folder / "full");
    s.reads = true, s.run(5000);
    const auto pay = [&](int64_t has, int64_t sum) { s.wallet = has, s.run(5000), s.say("pay2", "{\"sum\":" + std::to_string(sum) + "}"), s.run(5000); };
    const size_t before = s.host->book().entries().size();
    pay(18000, 2240);
    const auto& list = s.host->book().entries();
    check("what does not fit goes into the account", s.wallet == 20000 && s.account == 5240, s.both());
    check("and both stand in the book, with the same mod", list.size() == before + 2 && list[before].sum + list[before + 1].sum == 2240 && list[before].mod == "alone" && list[before + 1].mod == "alone");
    pay(20000, 50);
    check("a full wallet refuses", s.wallet == 20000 && s.account == 5240, s.both());
    pay(17760, 2240);
    check("to the brim: nothing for the account", s.wallet == 20000 && s.account == 5240, s.both());
    // The account refuses the rest: "no" means that nothing came. Before (2026-12-26) the wallet kept its part and the answer was "ok",
    // with the missing part only in the message: a mod believed all of it was paid, and the player was $150 short.
    const size_t lines = s.host->book().entries().size();
    s.shut = true, pay(19900, 250);
    check("the account refuses: the mod hears no, and why", ends(s.last(), "paid 250 false$150 did not fit into the wallet, and the account did not take it: no. The $100 the wallet took are taken out again: nothing is booked"), s.last());
    check("... and nothing came: the wallet has what it had", s.wallet == 19900 && s.account == 5240, s.both());
    check("... the book shows both ways of the $100, and they add up to nothing", list.size() == lines + 2 && list[lines].sum == 100 && list[lines + 1].sum == -100, s.both());
    // the wallet does not give it back (its queue is full): the answer of before, so that the mod at least reads what is missing
    s.wallet = 19000, s.run(5000), s.never = true;
    for (size_t i = 0; i + 1 < vhqueue::kMost; ++i) s.say("pay2", R"({"sum":1})");
    s.say("pay2", R"({"sum":5000})");
    check("the wallet does not give it back: ok as before, and the message says what is missing",
          s.last().find("paid 5000 true") != std::string::npos && s.last().find(", but $") != std::string::npos && ends(s.last(), "did not fit into the wallet, and the account did not take it: no"), s.last());
    s.never = false, s.run(120000);
    // The wallet takes nothing more on, although it has room: a mod that hears "no" tries again, so nothing may have been booked.
    s.shut = false, s.wallet = 16000, s.run(5000), s.never = true;
    for (size_t i = 0; i < vhqueue::kMost; ++i) s.say("pay2", R"({"sum":1})");
    const int64_t account = s.account;
    const size_t entries = list.size();
    s.say("pay2", R"({"sum":4900})"), s.say("pay2", R"({"sum":4900})");
    check("a no means that nothing was booked, not in the account either", s.last().find("paid 4900 false") != std::string::npos && s.account == account && list.size() == entries, s.last() + ", " + s.both());
}

void hundredDays(const fs::path& folder, unsigned seed) {
    Stage s(folder / ("days" + std::to_string(seed)));
    std::mt19937 dice(seed);
    const auto roll = [&](int from, int to) { return from + static_cast<int>(dice() % static_cast<unsigned>(to - from + 1)); };
    int wrong = 0, loads = 0, loadsWrong = 0, partly = 0, given = 0;
    std::string first;
    std::map<int, std::string> bookAt;
    for (int day = 0; day < 100; ++day) {
        for (int n = roll(2, 12); n > 0; --n) {
            const int kind = roll(0, 9);
            if (kind < 4) s.host->event("pay", "{\"sum\":" + num(roll(1, 5000)) + ",\"why\":\"Wage\"}");
            else if (kind < 7) s.host->event("pay", "{\"sum\":" + num(-roll(1, 9000)) + ",\"why\":\"Rent\"}");
            else if (kind == 7) s.host->event("pay2", "{\"sum\":" + num(roll(1, 5000)) + "}");
            else s.host->event("bank", "{\"sum\":" + num(roll(-4000, 4000) | 1) + "}");
            s.run(100 * roll(1, 60));
        }
        if (roll(0, 9) == 0) s.never = true, s.run(26000), s.never = false;  // a long cutscene: the wallet refuses, bookings are given up
        s.look.now.minute += 1200;
        if (day % 7 == 3) {
            // The game writes the money it has the moment it begins to save.
            s.savedCash = s.wallet, s.savedBank = s.account;
            const uint64_t was = s.free;
            s.free = s.look.ms + 1000;  // nothing is booked while it saves
            s.save(day % 21);
            s.free = std::max(was, s.free);
        }
        if (day % 17 == 16) {
            const auto it = std::next(s.inSlot.begin(), roll(0, static_cast<int>(s.inSlot.size()) - 1));
            s.load(it->first), ++loads;
            s.run(60000);  // what still waited has had its turn, in the loaded save
            if (!s.agrees()) ++loadsWrong, first += " load on day " + num(day) + ": " + s.both();
        }
        s.run(45000);
        if (!s.agrees()) ++wrong, first += first.empty() ? " day " + num(day) + ": " + s.both() : "";
    }
    for (const Entry& e : s.host->book().entries()) partly += e.why == kNotBooked;
    given = partly;
    check("a hundred days: book and money agree to the dollar, every evening", wrong == 0, first);
    check("after each load as well", loads == 5 && loadsWrong == 0, first);
    check("and there was something to agree on", s.host->book().entries().size() > 200 && given > 0, num(static_cast<int64_t>(s.host->book().entries().size())) + " entries, " + num(given) + " taken back");
}

void olderSave(const fs::path& folder) {
    Stage s(folder / "older");
    s.run(5000);
    s.savedCash = s.wallet, s.savedBank = s.account;
    s.save(1);
    const std::string then = s.host->book().text();
    s.say("bank", R"({"sum":900})"), s.run(3000);
    s.look.now.minute += 5000;
    s.savedCash = s.wallet, s.savedBank = s.account;
    s.save(2);
    s.load(1);
    check("an older save: its book", s.host->book().text() == then && s.agrees(), s.both());
    s.host.reset();  // the game is started again with the newer one
    s.host = std::make_unique<lh::Host>(s);
    s.wallet = s.inSlot[2].cash, s.account = s.inSlot[2].bank, s.look.now = s.inSlot[2], s.look.body = "2.1";
    s.keeper.~Keeper(), new (&s.keeper) vhsave::Keeper;
    s.keeper.begin(s, s.root / "VINCO", s.scripts);
    s.run(6000), s.host->loadAll(s.scripts.wstring()), s.run(1000);
    check("a new start with the newer one", s.host->book().entries().size() == 3 && s.host->book().entries()[1].sum == 900 && s.agrees(), s.both());
}

}  // namespace

int main() {
    const vtest::TempFolder folder("accountbook");
    rules(), bounds(), settling(), held(), olderSave(folder.path()), mods(folder.path()), fullWallet(folder.path());
    for (const unsigned seed : {1u, 2u, 3u}) hundredDays(folder.path(), seed);
    return vtest::finish("accountbooktest");
}
