// Release test, "does it last?" (keep_round.h): the words keep-1 and keep-2 of VINCO_ReleaseTest.txt, for a run with nobody at the keyboard.
// It is a run of its own and no part of the release test: while that one runs, the mods' stores do not follow the saves, and this is what
// is to be seen here. So the word is taken out of the file before release_auto.inc looks at it, and the save protection says yes for as long as
// the round lasts; "Locked" stays locked, then the round says that it is not possible.
// Beside the menu, only while there is something to give back: keep-round.txt (the mark), keep-round\ (the player's data), keep-round-owed.txt
// (saves the round has left behind with less money in them). Nothing in here saves or loads the game or writes into its folder.
#include "keep_round.h"

namespace vhkeep {
constexpr const char* kLifeMod = "better-life";
std::filesystem::path markFile() { return dataFolder() / L"keep-round.txt"; }
std::filesystem::path owedFile() { return dataFolder() / L"keep-round-owed.txt"; }
vhround::Aside asideNow() { return {dataFolder().parent_path(), dataFolder() / L"keep-round"}; }

struct InGame final : vhround::Side {
    vhround::Owed owed;
    vinco::Guards guards;
    bool bare = false;                          // the player's protection is off for the death
    ULONGLONG upAt = 0;

    void line(const std::string& text) override { vhrt::line(text); }
    std::string ready() override {
        if (!vhsaves::g_statesOn || !vhsaves::g_keeper.ready()) return "the mods do not follow the saves (SETTINGS > System)";
        if (vhsaves::g_level == vhsave::Guard::LOCKED) return "the save protection is locked";
        if (modNumber(kLifeMod) == SIZE_MAX) return "Better Life is not there";
        if (g_luaChoicesUnread) return "VINCO_LuaMods.ini cannot be read";
        vhsaves::g_guard.yes(true);
        return {};
    }
    static void allOff() {
        g_lua.tap = {};
        for (size_t i = 0; i < g_lua.mods().size(); ++i) if (g_lua.mods()[i]->on) g_lua.setOn(i, false);
        filecore::settle();
    }
    // The files are the player's again: everything that knows them reads them once more.
    static void readAgain() {
        const bool known = g_luaLoaded;          // the mods ran already: which save is played is known, and nothing is to be decided (turn)
        if (known) vhsaves::g_keeper.turn(false);
        vhsaves::g_keeper.begin(vhsaves::g_side, dataFolder(), scriptsFolder());
        if (known) vhsaves::g_keeper.turn(vhsaves::g_statesOn);
        vhsaves::readAccountBook();
        if (known) g_lua.setChoices(readLuaChoices()), g_luaReload = true;
    }
    bool aside(std::string* why) override {
        const std::filesystem::path root = asideNow().from, life = scriptsFolder() / kLifeMod;
        std::map<std::string, bool> only;
        for (const auto& m : g_lua.mods()) only[m->folder] = m->folder == kLifeMod;
        std::vector<std::string> parts;
        std::error_code e;
        for (std::filesystem::directory_iterator it(life / L"parts", e), end; !e && it != end; it.increment(e)) parts.push_back(it->path().filename().u8string());
        allOff(), vhsaves::writeAccountBook();
        const bool ok = !parts.empty() && asideNow().take(why);
        if (ok) {
            for (const std::string& way : vhround::Aside::listOf(root)) if (way.rfind("scripts/", 0) == 0) std::filesystem::remove(root / std::filesystem::u8path(way), e);
            filecore::writeWhole(life / L"store.json", vhround::partsStore(parts));
            g_lua.setChoices(only);
        } else {
            if (parts.empty()) *why = "Better Life has no parts";
            g_lua.setChoices(readLuaChoices());
        }
        g_luaReload = true;
        return ok;
    }
    bool back(std::string* why) override {
        allOff();
        if (!asideNow().back(why)) return false;
        readAgain();
        return true;
    }
    bool begin(const vhround::Thing& t, const std::string& step, const vhround::Fields& memo, std::string* why) override {
        const size_t at = modNumber(kLifeMod);
        std::string list;
        if (at == SIZE_MAX || !g_lua.mods()[at]->on) return *why = "Better Life does not run", false;
        if (filecore::readWhole(scriptsFolder() / kLifeMod / L"keep.lua", list) != filecore::Read::done) return *why = "keep.lua is not there", false;
        g_lua.tap = {}, g_lua.tap.gameMoney = true;
        return g_lua.testStart(at, "=" + std::string(t.part), t.part, vhround::stepHead(t.id, step, memo) + list, t.part, why);
    }
    int state(vhround::Fields* out, std::string* why) override {
        lh::Tap& tap = g_lua.tap;
        for (const auto& l : tap.log) if (const size_t eq = l.text.find('='); l.kind == "keep" && eq != std::string::npos) (*out)[l.text.substr(0, eq)] = l.text.substr(eq + 1);
        tap.log.clear();
        int is = tap.busy ? 0 : 1;
        for (const auto& s : tap.said) if (s.verdict == 1) *why = s.name + " " + s.detail, is = -1;
        if (is > 0 && !tap.error.empty()) *why = tap.error, is = -1;
        if (is) tap = {};
        return is;
    }
    bool canDie() override { return me().valid() && vinco::weather::missionNow() != 1 && !PED::IS_PED_IN_ANY_VEHICLE(me(), FALSE, FALSE, FALSE); }
    void die() override {                       // as the row "Force mission fail" does it; outside a mission it is an ordinary death
        guards = guardsNow(), bare = true, upAt = 0;
        setGuards({});
        ENTITY::SET_ENTITY_HEALTH(me(), 0, Entity{}, FALSE, FALSE);
    }
    void dress(bool now) {                      // the protection comes back once you stand again
        if (!bare) return;
        const bool up = me().valid() && vhgs::playing() && !ENTITY::IS_ENTITY_DEAD(me());
        if (!up) upAt = 0; else if (!upAt) upAt = GetTickCount64();
        if (now || (upAt && GetTickCount64() - upAt > 5000)) bare = false, setGuards(guards);
    }
    static bool book(int64_t change, std::string* why) {
        vinco::Answer a = vinco::ledger::accountForMod(change);
        if (!a.ok() && a.outcome != vinco::Outcome::waiting && std::llabs(change) <= vinco::ledger::kModCashIn) a = vinco::ledger::walletForMod(change);
        return booked(change, a, why);
    }
    static bool booked(int64_t change, const vinco::Answer& a, std::string* why) {
        *why = a.text;
        if (!a.ok() && a.outcome != vinco::Outcome::waiting) return false;
        vhrt::notTrade(change);
        return true;
    }
    bool pay(int64_t change, std::string* why) override { return book(change, why); }
    bool pocket(int64_t change, std::string* why) override {
        return booked(change, vinco::ledger::walletForMod(change), why);
    }
    int64_t others(uint32_t since, const std::string& part, uint32_t* last) override { return vhround::others(g_lua.book().entries(), host::bodyWho(), since, part, last); }
    bool write(const std::string& mark) override {
        std::error_code e;
        if (!mark.empty()) return filecore::writeWhole(markFile(), mark);
        return std::filesystem::remove(markFile(), e), !e;
    }
    void owe(const vhround::Owed::One& one) override { owed.add(one), filecore::writeWhole(owedFile(), owed.text()); }
} g_side;
std::unique_ptr<vhround::Round> g_round;
vhround::Mark g_mark;
bool g_looked = false, g_wait = false;           // wait: what an earlier round owes is paid before a new one begins

vhround::Now look() {
    vhround::Now n;
    const Ped p = me();
    n.ms = GetTickCount64();
    n.alive = p.valid() && !ENTITY::IS_ENTITY_DEAD(p);
    n.playing = p.valid() && vhgs::playing() && g_luaLoaded && !g_luaReload && !g_restorePending && (vinco::weather::missionNow() != 1 || vinco::weather::activityNow() == 1);
    n.holds = vhsaves::g_keeper.holds(), n.busy = vinco::ledger::busy() || vhsaves::g_held.any();
    n.minute = vhsaves::gameMinute(), n.cash = vinco::ledger::cash(), n.bank = vinco::ledger::accountAndSavings();
    for (const auto& s : vhsaves::g_keeper.book().states)
        if (!s.left && !s.stamp.empty() && s.no > n.save) n.save = s.no, n.saveMinute = s.at.minute, n.saveCash = s.at.cash, n.saveBank = s.at.bank;
    return n;
}
void walk(ULONGLONG now) {  // after a load the game waits for a step, and nobody is there to make one (release_auto.inc)
    static ULONGLONG next = 0, end = 0;
    const Ped p = me();
    if (!p.valid()) return;
    if (end && now >= end) end = 0, TASK::CLEAR_PED_TASKS(p, FALSE, FALSE);
    const ULONGLONG since = vhgs::g_stage.waitSince;
    if (vhgs::playing() || !since || now - since < 30000 || now < next || vhgs::screen() || ENTITY::IS_ENTITY_DEAD(p) || !PED::IS_PED_ON_FOOT(p)) return;
    next = now + 40000, end = now + 4000;
    TASK::TASK_WANDER_STANDARD(p, 10.f, 10);
    vhrt::line("keep: nobody steers: the character walks a few steps by itself");
}
// A save that a round has left behind was loaded: it holds less money than the player had. That is given back, whenever it is loaded. It is
// known by its clock and its money, so it is looked for in the first seconds after the load. True: nothing is owed, or it is paid.
struct {
    uint32_t load = UINT32_MAX;                 // the load that was looked at
    int64_t sum = 0;
    ULONGLONG until = 0, next = 0;
    int64_t before = -1;                        // what you had when it was booked, -1: it is not booked
    int tries = 0;
} g_owed;
bool payOwed(ULONGLONG now) {
    if (g_side.owed.list.empty()) return true;
    if (!me().valid() || vhgs::screen() || vhsaves::g_keeper.holds()) return false;
    const auto n = look();
    if (n.minute < 0 || n.total() < 0) return false;
    if (g_owed.load != vhsaves::g_keeper.loads()) g_owed = {vhsaves::g_keeper.loads(), 0, now + 15000};
    if (!g_owed.sum && now < g_owed.until) {
        g_owed.sum = g_side.owed.of(n.minute, n.cash, n.bank);
        if (!g_owed.sum) return false;
        g_owed.until = 0, vhrt::line("keep: this save was left behind by a round, " + std::to_string(g_owed.sum) + " dollars are owed to the player");
    }
    if (!g_owed.sum) return true;
    if (now < g_owed.next || !n.playing || n.busy) return false;
    // "Taken" may also mean that it waits for its turn, and there it was given up on 2026-12-28 while the log said "paid back".
    if (g_owed.before >= 0) {
        const bool came = n.total() - g_owed.before >= g_owed.sum / 2;  // you may have bought something meanwhile
        vhrt::line("keep: the " + std::to_string(g_owed.sum) + " dollars " + (came ? "are back" : g_owed.tries < 3 ? "did not arrive, once more" : "did not arrive; they are tried again when this save is loaded"));
        g_owed.before = -1;
        if (came || g_owed.tries >= 3) return g_owed.sum = 0, true;
    }
    g_owed.next = now + 10000;
    const vhsaves::GivesBack ours;
    if (std::string why; InGame::book(g_owed.sum, &why)) g_owed.before = n.total(), g_owed.next = now + 2000, ++g_owed.tries, vhrt::line("keep: goes back: " + std::to_string(g_owed.sum) + " (" + why + ")");
    else vhrt::line("keep: " + std::to_string(g_owed.sum) + " dollars cannot go back now: " + why);
    return false;                               // one look later, when it is booked
}
// Before release_auto.inc, and as a rule before any mod has read its store. After a reload of the menu with you in the game they may run already.
void begin() {
    g_looked = true;
    if (dataFolder().empty()) return;
    std::string text, said;
    const std::filesystem::path file = dataFolder() / L"VINCO_ReleaseTest.txt";
    const int word = filecore::readWhole(file, text) == filecore::Read::done ? vhround::wordOf(text) : 0;
    std::error_code e;
    if (word) std::filesystem::remove(file, e);
    if (text.clear(); filecore::readWhole(markFile(), text) == filecore::Read::done) g_mark.read(text);
    if (text.clear(); filecore::readWhole(owedFile(), text) == filecore::Read::done) g_side.owed.read(text);
    const bool broken = asideNow().there() && !(word == 2 && !g_mark.word("phase").empty());
    if (broken && g_luaLoaded) InGame::allOff();
    if (vhround::undoBroken(asideNow(), word, &g_mark, &said) && vhsaves::g_keeper.ready()) InGame::readAgain();
    else if (broken && g_luaLoaded) g_lua.setChoices(readLuaChoices()), g_luaReload = true;
    if (!said.empty()) vhrt::line("keep: " + said);
    if (!asideNow().there() && !g_mark.empty()) g_mark.clear();   // a mark without data to it says nothing any more
    if (g_mark.empty()) std::filesystem::remove(markFile(), e);
    if (word) g_round = std::make_unique<vhround::Round>(g_side, word, g_mark), g_wait = word == 1, vhrt::line("AUTO the word keep-" + std::to_string(word) + " is there");
}
void tick() {
    if (!g_looked) begin();
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG next = 0;
    if (now < next) return;
    next = now + 200;
    g_side.dress(false);
    if (!g_round) return (void)payOwed(now);
    if (vhrt::running()) g_round->stop("the release test was started");
    vhrt::keepAwake(vhrt::clockNow());
    walk(now);
    // A mod may want to book something before the round has said its yes (ready()): then the question stood there, what was held kept the round
    // from beginning, and both waited for 18 minutes (2026-12-28). "Locked" and a no stay what they are.
    if (vhsaves::sayNow() == vhsave::Guard::ASKS && (vhsaves::g_held.any() || vhsaves::g_wantsAsk || (vhsaves::g_panel && vhsaves::g_panelIsGuards))) {
        if (vhsaves::g_panel && vhsaves::g_panelIsGuards) vhpanels::close(std::exchange(vhsaves::g_panel, 0));
        vhrt::line("keep: the save protection asks before the round has begun: yes, for the round");
        vhsaves::answered(true, true);
    }
    if (g_wait && !payOwed(now)) return;
    g_wait = false;
    if (!g_round->over()) g_round->tick(look());
    if (!g_round->over()) return;
    vhrt::keepAwake(vhrt::clockNow(), true);
    g_side.dress(true);
    vhsaves::g_guard.again();                                     // the player is asked again from here on
    g_owed = {vhsaves::g_keeper.loads()};                         // the save that is played now is this round's own matter
    g_round.reset();
}
}  // namespace vhkeep
