// Tests of menu/bank_later.h: money a mod gives back while the bank still books the move before.
#include <cstdio>
#include "../menu/bank_later.h"

static int bad = 0, all = 0;
static void check(const char* what, bool ok) { ++all; if (!ok) ++bad; printf("%s: %s\n", ok ? "PASS" : "FAIL", what); }

int main() {
    BankLater b;
    check("nothing waits", b.step(1000, 1, 500) == BankLater::NOTHING);
    b.hold(49999, 50000, 1, 1000);
    check("not at once", b.step(1200, 1, 1) == BankLater::WAIT);
    check("the money has left the account: pay it back", b.step(1600, 1, 1) == BankLater::PAY && b.amount == 49999);
    check("refused: again a second later, not before", b.step(1700, 1, 1) == BankLater::WAIT && b.step(2700, 1, 1) == BankLater::PAY);
    b.paid();
    check("once", b.step(9000, 1, 1) == BankLater::NOTHING);
    b.hold(49999, 50000, 1, 1000);
    check("still being taken: wait", b.step(2000, 1, 50000) == BankLater::WAIT);
    check("then it is gone: pay", b.step(3100, 1, 1) == BankLater::PAY);
    b.hold(49999, 50000, 1, 1000);
    check("never taken: no money out of nothing", b.step(2000, 1, 50000) == BankLater::WAIT && b.step(16500, 1, 50000) == BankLater::DROP && !b.amount);
    b.hold(49999, 50000, 1, 1000);
    check("the other character waits, however long", b.step(2000, 0, 1) == BankLater::WAIT && b.step(900000, 0, 1) == BankLater::WAIT);
    check("an account that can't be read waits", b.step(902000, 1, -1) == BankLater::WAIT);
    check("back again: pay", b.step(904000, 1, 1) == BankLater::PAY);
    b.hold(200, 0, 1, 1000);
    check("after a move in: pay in any case", b.step(1600, 1, 90000) == BankLater::PAY);
    printf("%d of %d passed\n", all - bad, all);
    return bad ? 1 : 0;
}
