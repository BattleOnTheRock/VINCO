// A mod gives money back while the game still books its last move (2026-12-22): Economy & money balancer pays back what the
// bank holds when it is switched off, and can't wait for the 2.5 seconds between two moves itself. So the menu keeps that one
// amount and books it when its turn comes. No game calls in here (tests/banklatertest.cpp).
#pragma once
#include <cstdint>

struct BankLater {
    enum Step { NOTHING, WAIT, PAY, DROP };
    int64_t amount = 0;                 // dollars that wait, 0: none
    int64_t below = 0;                  // the account before the move that runs took money out; 0: it brought money in
    int who = -1;                       // whose account
    unsigned long long next = 0, until = 0;

    void hold(int64_t dollars, int64_t accountBefore, int person, unsigned long long now) {
        amount = dollars, below = accountBefore, who = person, next = now + 500, until = now + 15000;
    }
    // account: what the game says now, below 0 while it can't be read
    Step step(unsigned long long now, int person, int64_t account) {
        if (!amount) return NOTHING;
        if (now < next) return WAIT;
        next = now + 1000;
        if (person != who || account < 0) return WAIT;  // the other character, a loading screen: it waits as long as it takes
        if (below > 0 && account >= below) {            // what was taken is (still or again) there
            if (now < until) return WAIT;
            amount = 0;
            return DROP;  // it never left the account, or an older save was loaded: nothing to give back
        }
        return PAY;
    }
    void paid() { amount = 0; }
};
