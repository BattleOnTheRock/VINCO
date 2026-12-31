// Release test: what a run owes you when the game closes in the middle of a booking. release_owes.h has the rules and says why nothing
// is paid twice; here is the file beside the menu (VINCO_ReleaseTestOwes.txt, a file of the player: the packer and the installer leave
// it alone) and the look at the save that is played after the next start. Included by release_test.inc after estate_probe.inc.
//   owesBooking, owesPurchase   before a part asks the game for a booking: written and on the disk, or the booking is not made
//   owesStrike                  the money was seen back
//   owesLeave                   the part gave up: the debt stays in the file as it stands, for the next time a save that holds it is loaded
//   owesWatch                   while a debt of this run is open: how the money stands now, so that a save written now is known later
//   owesTick                    while no run is on: a save that holds a debt no part pays any more is played, the money goes back (vhowes::Settle)
// Lines of the log begin with "release test: owes:".
#include "release_owes.h"

namespace vhrt {
struct OwesNow {
    vhowes::Book book;
    bool read = false;
    std::set<int> mine;     // of this start of the game and not given up: their parts give the money back themselves, also after a stop
    std::set<int> watched;  // of them: the part is still at work, so the money as it stands now is what a save of now holds
    ULONGLONG readAt = 0, watchAt = 0;
} g_owes;
std::filesystem::path owesFile() { return menuFile(L"VINCO_ReleaseTestOwes.txt"); }
int64_t owesDay() { return static_cast<int64_t>(std::time(nullptr) / 86400); }
bool owesRead() {  // once; false: another program holds the file, and then nothing is added to it either (the old debts would be lost)
    OwesNow& o = g_owes;
    if (o.read) return true;
    const ULONGLONG now = GetTickCount64();
    if (now < o.readAt) return false;
    o.readAt = now + 2000;
    if (owesFile().empty()) return false;
    std::string text;
    const filecore::Read how = filecore::readWhole(owesFile(), text, 1 << 20);
    if (how == filecore::Read::held || how == filecore::Read::tooBig) return false;
    o.book.read(text), o.read = true;
    return true;
}
bool owesWrite() {
    if (!g_owes.book.debts.empty()) return filecore::writeWhole(owesFile(), g_owes.book.text());  // on the disk when this comes back
    std::error_code ec;
    filecore::forget(owesFile());
    std::filesystem::remove(owesFile(), ec);
    return !ec;
}
int owesAdd(vhowes::Debt d) {  // 0: not written down, so the booking it stands for is not made
    if (!owesRead()) return 0;
    const int id = g_owes.book.add(std::move(d));
    if (!id) return 0;
    if (!owesWrite()) return g_owes.book.strike(id), 0;
    g_owes.mine.insert(id), g_owes.watched.insert(id);
    line(fmt("owes: debt %d written down before the booking", id));
    return id;
}
// The test books CHANGE dollars into the wallet (or the account) and books them back afterwards.
int owesBooking(const char* part, bool account, int64_t change, int64_t wallet, int64_t bank) {
    return owesAdd(vhowes::booking(part, host::bodyWho(), vhsaves::gameMinute(), wallet, bank, account, change, owesDay()));
}
// A mod takes PRICE dollars for something the test buys; SALE: what selling it again puts into the wallet at most.
int owesPurchase(const char* part, int64_t price, int64_t sale, int64_t wallet, int64_t bank) {
    return owesAdd(vhowes::purchase(part, host::bodyWho(), vhsaves::gameMinute(), wallet, bank, price, sale, owesDay()));
}
int owesArrest(int64_t fee, int64_t most, int64_t wallet, int64_t bank) {
    return owesAdd(vhowes::arrested(host::bodyWho(), vhsaves::gameMinute(), wallet, bank, fee, most, owesDay()));
}
void owesStrike(int id) {
    if (!id || !g_owes.book.strike(id)) return;
    g_owes.mine.erase(id), g_owes.watched.erase(id);
    line(fmt("owes: debt %d is struck: the money is back", id) + (owesWrite() ? "" : ", but the file could not be written: the next start finds the money as before and books nothing"));
}
void owesLeave(int id) {  // what the player does with his money from now on is not the debt's; it is no longer its part's to pay either
    if (!id || !g_owes.watched.erase(id)) return;
    g_owes.mine.erase(id);
    line(fmt("owes: debt %d stays in the file: its money was not seen back. When a save that holds it is loaded, now or after the next start of the game, it goes back", id));
}
size_t owesOld() { return g_owes.book.debts.size() - std::min(g_owes.book.debts.size(), g_owes.mine.size()); }
void owesWatch() {  // every frame; nothing while this run owes nothing
    OwesNow& o = g_owes;
    if (o.watched.empty()) return;
    const ULONGLONG now = GetTickCount64();
    if (now < o.watchAt) return;
    o.watchAt = now + 1000;
    if (!vhgs::playing()) return;
    const int64_t minute = vhsaves::gameMinute(), cash = vinco::ledger::cash(), bank = vinco::ledger::accountAndSavings();
    bool more = false;
    for (vhowes::Debt& d : o.book.debts)
        if (o.watched.count(d.id)) more = d.saw(minute, cash, bank) || more;
    if (more) owesWrite();
}

// ---- after the next start: is the save that is played one that was written in the middle of a booking? The rules: vhowes::Settle.
vhowes::Settle g_owesSettle;
bool owesPays() { return g_owesSettle.pays(); }
// Economy sees only that money moved. 2026-12-28: $2,000 from the account into the wallet, booked in two halves, cost 7 % sales tax.
void notTrade(int64_t change) {
    if (change) g_lua.event("untaxed", "{\"from\":\"release-test\",\"what\":\"a booking of the test\",\"amount\":" + std::to_string(change) + "}");
}
void owesTick() {  // every frame while no run is on; nothing while the file holds no debt of an earlier start
    static bool begun = false;
    static ULONGLONG next = 0;
    if (!begun) {
        if (!owesRead()) return;
        begun = true;
        if (const int old = g_owes.book.tooOld(owesDay())) owesWrite(), line(fmt("owes: %d debts were older than %d days and are not looked for any more", old, static_cast<int>(vhowes::kDaysKept)));
        if (owesOld()) line(fmt("owes: %d debts of a run that the game closed in: after every load the save is looked at, whether it holds one", static_cast<int>(owesOld())));
    }
    if (!owesOld()) return;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 1000;
    if (!me().valid() || vhgs::screen() || vhsaves::g_keeper.holds() || !vhgs::playing()) return;  // as release_keep.inc looks at a save
    if (vhrules::missionStops(vinco::weather::missionNow(), vinco::weather::activityNow(), false)) return;  // a mission is never disturbed: no booking, no save by the game
    vhowes::Now n;
    n.ms = now, n.load = static_cast<int>(vhsaves::g_keeper.loads()), n.who = host::bodyWho(), n.minute = vhsaves::gameMinute();
    n.cash = vinco::ledger::cash(), n.bank = vinco::ledger::accountAndSavings(), n.busy = vinco::ledger::busy() || g_estateMoney.on || g_bailMoney.on || g_arrestMoney.on;
    const vhowes::Act act = g_owesSettle.look(g_owes.book, g_owes.mine, n);
    const auto dollars = [](int64_t v) { return fmt("$%lld", static_cast<long long>(v)); };
    using Act = vhowes::Act;
    if (act.what == Act::FOUND) {
        const vhowes::Debt* d = g_owes.book.find(act.debt);
        line(fmt("owes: debt %d of the part %s: this save was written in the middle of a booking, wallet ", act.debt, d ? d->part.c_str() : "?") + dollars(n.cash) + " of " + dollars(d ? d->wallet : -1) + ", account " + dollars(n.bank) +
             " of " + dollars(d ? d->bank : -1) + ": it goes back");
    } else if (act.what == Act::BANK || act.what == Act::WALLET) {
        const vhsaves::GivesBack ours;
        const vinco::Answer a = act.what == Act::BANK ? vinco::ledger::accountForMod(act.amount) : vinco::ledger::walletForMod(act.amount, vinco::ledger::kWalletLimit);
        const bool ok = a.ok() || a.outcome == vinco::Outcome::waiting;
        line(fmt("owes: debt %d: %s ", act.debt, act.amount < 0 ? "minus" : "plus") + dollars(std::llabs(act.amount)) + (act.what == Act::BANK ? " into the account: " : " into the wallet: ") + (ok ? "asked" : "not taken, asked again: " + a.text));
        if (ok) notTrade(act.amount);
        else g_owesSettle.refused(now);
    } else if (act.what == Act::PAID) {
        line(fmt("owes: debt %d is paid and struck: wallet ", act.debt) + dollars(n.cash) + ", account " + dollars(n.bank));
        notify("Release test: the money of the run that broke off is as it was before");
    } else if (act.what == Act::NOT_PAID) {
        line(fmt("owes: debt %d is NOT paid within a minute, it stays in the file and is tried again: wallet ", act.debt) + dollars(n.cash) + ", account " + dollars(n.bank));
        notify("Release test: money of the run that broke off could not be put back yet. It is tried again the next time this save is loaded");
    } else if (act.what == Act::MOVED) {
        line(fmt("owes: debt %d: the money moved otherwise meanwhile, so what is owed cannot be told from your own money any more. It stays in the file for the save that holds it", act.debt));
    }
    if (act.write && !owesWrite()) line("owes: the file could not be written");
}
}  // namespace vhrt
