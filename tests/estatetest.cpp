// menu/estate_core.h without the game: the way out of a door, and money that goes back exactly and never twice.
#include "../menu/estate_core.h"
#include <cstdio>
using vhestate::GiveBack;
int g_all = 0, g_bad = 0;
void check(bool ok, const std::string& what) { ++g_all; if (!ok) ++g_bad, std::printf("FAIL %s\n", what.c_str()); }
struct Bank {  // the game: the account shows a booking three looks later
    int64_t wallet, account, due = 0;
    int in = 0, refuse = 0, asked = 0;
};
std::string run(GiveBack& g, Bank& b, int looks = 40) {
    for (int i = 0; i < looks; ++i) {
        if (b.in && --b.in == 0) b.account += b.due, b.due = 0;
        const auto s = g.next(b.wallet, b.account);
        if (s.what == GiveBack::Step::DONE) return s.amount ? "more" : "done";
        if (s.what == GiveBack::Step::GIVE_UP) return "gave up";
        if (s.what == GiveBack::Step::WAIT) continue;
        ++b.asked;
        if (b.refuse > 0) { --b.refuse; g.refused(s); continue; }
        if (s.what == GiveBack::Step::BANK) b.due = s.amount, b.in = 3; else b.wallet += s.amount;
    }
    return "time";
}
int main() {
    bool in[vhestate::kRound] = {};
    float a = 0.f;
    check(!vhestate::outward(in, &a), "all outside: no way out known");
    for (int i = 0; i < 16; ++i) in[i] = i >= 5 && i <= 11;  // the house lies to the west
    check(vhestate::outward(in, &a) && std::fabs(a) < 0.01f, "house in the west: out is east");
    for (int i = 0; i < 16; ++i) in[i] = i <= 7;
    check(vhestate::outward(in, &a) && std::fabs(a + 1.767f) < 0.01f, "house in the north, a little east: out is south, a little west");
    for (int i = 0; i < 16; ++i) in[i] = i % 2 == 0;
    check(!vhestate::outward(in, &a), "every second point: no way out known");
    check(vhestate::dollars("$4,800") == 4800 && vhestate::dollars("yours") == -1 && vhestate::dollars("$0") == 0, "a price as the page writes it");
    { GiveBack g{12000, 90000, 4800, 2400}; Bank b{9600, 90000}; check(run(g, b) == "done" && b.wallet == 12000 && b.account == 90000, "paid from the wallet, sold for half: the rest comes back"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{7200, 90000}; b.refuse = 3; check(run(g, b) == "done" && b.wallet == 12000 && g.given == 4800, "not sold, and the wallet was busy three times"); }
    { GiveBack g{100, 90000, 4800, 2400}; Bank b{2500, 85200}; check(run(g, b) == "done" && b.wallet == 100 && b.account == 90000 && b.asked == 2, "paid from the account: asked once although it shows late, and the sale's money leaves the wallet"); }
    { GiveBack g{12000, 90000, 4800, 2400}; Bank b{100, 90000}; check(run(g, b) == "gave up" && b.wallet == 100, "more is gone than was paid: nothing is given"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{12300, 90000}; check(run(g, b) == "more" && b.wallet == 12300, "a rent that came meanwhile stays"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{12000, 90000}; check(run(g, b) == "done" && !b.asked, "nothing bought, nothing booked"); }
    { GiveBack g{12000, 90000, 4800, 0}; Bank b{-1, 90000}; check(run(g, b) == "time" && !b.asked, "not readable: nothing booked"); }
    { GiveBack g{19000, 90000, 4800, 2400}; Bank b{16600, 90000}; int64_t given = 0; for (int i = 0; i < 9; ++i) { const auto s = g.next(b.wallet, b.account); if (s.what == GiveBack::Step::WALLET) given += s.amount; }
      check(given <= 4800, "a wallet that never shows it: not more than the price, " + std::to_string(given)); }
    std::printf("%s: %d checks, %d failed\n", g_bad ? "FAIL" : "PASS", g_all, g_bad);
    return g_bad ? 1 : 0;
}
