// Release test, part "money": the booking module (menu/game/ledger.h) once in the game, by script.
//   wallet    a dollar in and out again (out and in when the wallet is full)
//   account   a hundred dollars out and in again
//   bag       one apple in and out again
// After each booking the number the game itself gives is compared; at the end all three are as before. What was moved goes back even when the
// test is stopped in the middle (moneyTick), and when the game closes in the middle: what is owed is written down before each booking
// of money and struck when it is seen back (release_owes.inc). The apple is no money: one apple more is all a closed game leaves.
// The log lines "ledger: ..." say what was asked, offered and booked.
// Part of the release test, which stays for good. Included by release_test.inc before estate_probe.inc.
namespace vhrt {
struct MoneyWay {
    const char* name;
    vinco::Answer (*book)(int64_t change);
    int64_t (*read)();  // -1: cannot be read
    int64_t change, least;  // least: so much has to be there before
};
const MoneyWay kMoneyWays[] = {
    {"Wallet", [](int64_t n) { return vinco::ledger::walletForMod(n); }, [] { return vinco::ledger::cash(); }, 1, 0},
    {"Account", [](int64_t n) { return vinco::ledger::accountForMod(n); }, [] { return vinco::ledger::accountAndSavings(); }, -100, 200},
    {"An apple", [](int64_t n) { return vinco::ledger::moveGoods(0xF7680B7A, static_cast<int>(n)); }, [] { return static_cast<int64_t>(vinco::ledger::count(0xF7680B7A)); }, 1, 0}};
constexpr size_t kMoneyWayCount = std::size(kMoneyWays);
struct MoneyRun {
    bool on = false;  // the steps are at work; else moneyTick gives back what is owed
    int64_t before[kMoneyWayCount] = {}, owed[kMoneyWayCount] = {};
    int debt[kMoneyWayCount] = {};         // its line in the file of what the test owes; 0: none
    ULONGLONG seenAt[kMoneyWayCount] = {};  // after a stop: when to look whether what was booked back shows
    ULONGLONG next = 0, until = 0;
} g_money;
int owesBooking(const char* part, bool account, int64_t change, int64_t wallet, int64_t bank);  // release_owes.inc
void owesStrike(int id), owesLeave(int id);
bool moneyBackRuns();  // estate_probe.inc

void moneyEnd() {
    if (g_money.on) g_money.on = false, g_money.next = GetTickCount64(), g_money.until = GetTickCount64() + 60000;
}
bool moneyOwed() {
    return std::any_of(std::begin(g_money.owed), std::end(g_money.owed), [](int64_t n) { return n != 0; });
}
bool moneyLooks() {  // booked back after a stop, not seen back yet
    return std::any_of(std::begin(g_money.seenAt), std::end(g_money.seenAt), [](ULONGLONG at) { return at != 0; });
}
void moneyTick() {  // every frame, also after the test
    MoneyRun& m = g_money;
    const ULONGLONG now = GetTickCount64();
    if (m.on || now < m.next || !(moneyOwed() || moneyLooks())) return;
    m.next = now + 1000;
    if (!vhgs::playing()) { m.until += 1000; return; }  // a pause, a load: its minute does not run
    for (size_t i = 0; i < kMoneyWayCount; ++i)  // struck only when it is seen: until then the file says it for the next start
        if (m.seenAt[i] && now >= m.seenAt[i] && !vinco::ledger::busy()) {
            if (kMoneyWays[i].read() == m.before[i]) owesStrike(m.debt[i]);
            else owesLeave(m.debt[i]);
            m.seenAt[i] = 0, m.debt[i] = 0;
        }
    if (!moneyOwed()) return;
    if (vinco::ledger::busy() && now < m.until) return;
    for (size_t i = 0; i < kMoneyWayCount; ++i) {
        if (!m.owed[i]) continue;
        const vinco::Answer a = now < m.until ? kMoneyWays[i].book(m.owed[i]) : vinco::Answer{vinco::Outcome::failed, 0, "not within a minute"};
        if (!a.ok() && now < m.until) return;  // the next second, then
        line(fmt("money: stopped in the middle, %+lld of \"%s\" %s: ", static_cast<long long>(m.owed[i]), kMoneyWays[i].name, a.ok() ? "goes back" : "could NOT be given back") + a.text);
        m.owed[i] = 0;
        if (a.ok() && m.debt[i]) m.seenAt[i] = now + 5000;
        else owesLeave(std::exchange(m.debt[i], 0));
        return;
    }
}
void moneyStep(size_t i, bool back) {
    add(std::string("money: ") + kMoneyWays[i].name + (back ? ", and back" : ""), 14000, [i, back](ULONGLONG t) {
        MoneyRun& m = g_money;
        const MoneyWay& w = kMoneyWays[i];
        static vinco::Answer said;
        const std::string name = std::string("Money and goods: ") + w.name + (back ? ", and back" : "");
        if (!m.on || (back && !m.owed[i])) return true;
        if (g_phase == 0) {
            if (vinco::ledger::busy()) {
                if (t < 9000) return false;
                return result(back ? FAIL : SKIP, name, "another booking ran the whole time"), true;  // on the way back moneyTick goes on trying
            }
            if (!back) m.before[i] = w.read();
            if (m.before[i] < w.least) return result(SKIP, name, m.before[i] < 0 ? "cannot be read right now" : fmt("only $%lld there", static_cast<long long>(m.before[i]))), true;
            const bool full = i == 0 && m.before[i] >= vinco::ledger::kWalletLimit;
            const int64_t change = back ? m.owed[i] : full ? -w.change : w.change;
            if (!back && i < 2) {  // money: written down before it is booked, for the case that the game closes before it is back
                const int64_t wallet = vinco::ledger::cash(), bank = vinco::ledger::accountAndSavings();
                m.debt[i] = wallet < 0 || bank < 0 ? 0 : owesBooking("money", i == 1, change, wallet, bank);
                if (!m.debt[i]) return result(SKIP, name, "not run: what the test would owe you could not be written down first"), true;
            }
            said = w.book(change);
            if (!said.ok() && !back) owesStrike(std::exchange(m.debt[i], 0));  // nothing was booked
            if (!said.ok()) return result(!back && said.outcome == vinco::Outcome::refused ? SKIP : FAIL, name, said.text), true;
            m.owed[i] = back ? 0 : -change;
            g_phase = 1;
            return false;
        }
        if (vinco::ledger::busy() && t < 13000) return false;
        const int64_t now = w.read(), want = back ? m.before[i] : m.before[i] - m.owed[i];
        if (back && now == want) owesStrike(std::exchange(m.debt[i], 0));  // seen back
        else if (back) owesLeave(std::exchange(m.debt[i], 0));           // booked, not seen: the file keeps it for the save that holds it
        result(now == want ? PASS : FAIL, name, fmt("%lld before, %lld wanted, %lld read: ", static_cast<long long>(m.before[i]), static_cast<long long>(want), static_cast<long long>(now)) + said.text);
        return true;
    });
}
void addMoney() {
    if (rehearsal()) { once("money and goods", [] { result(SKIP, "Money and goods", "only in the game"); }); return; }
    once("money: before", [] {
        if (moneyOwed() || moneyLooks() || moneyBackRuns()) return result(SKIP, "Money and goods", "not run: something of the last run is still on its way back");
        g_money = {};
        g_money.on = true;
        line("money: before: " + vinco::ledger::balancesText());
    });
    for (size_t i = 0; i < kMoneyWayCount; ++i) moneyStep(i, false), moneyStep(i, true);
    once("money: after", [] {
        if (!g_money.on) return;
        line("money: after: " + vinco::ledger::balancesText());
        std::string where;
        const std::string why = vinco::ledger::copySaves(&where, L"test");  // once a session: this one was made before the first booking
        result(why.empty() ? PASS : FAIL, "Money and goods: the saves were copied first", why.empty() ? where : why);
        if (why.empty()) {  // at the very end, and byte by byte: a copy nobody compared is a hope
            const vinco::ledger::SavesNow n = vinco::ledger::compareSaves();
            const bool compared = n.same && !n.unread;  // what the game wrote since the copy was made says nothing about it
            result(n.wrong || !(n.same + n.written + n.unread) ? FAIL : compared ? PASS : SKIP, "Money and goods: the copy is what was there",
                   fmt("%d files the same, %d written by the game since, %d could not be read, %d wrong", n.same, n.written, n.unread, n.wrong) + (n.first.empty() ? "" : ", first " + n.first));
        }
        moneyEnd();
    });
}
}  // namespace vhrt
