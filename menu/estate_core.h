// Release test, part "homes": what needs no game (tests/estatetest.cpp tries it). Which way leads out of a door, and how the money
// of a test purchase goes back: never more than was paid, one booking at a time.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace vhestate {
constexpr int kRound = 16;  // points in a circle round the door, from east, counter-clockwise
// inside[i]: that point lies in an interior. The angle that leads out, in radians; false: the circle does not tell inside from outside.
inline bool outward(const bool (&inside)[kRound], float* angle) {
    float x = 0.f, y = 0.f;
    int in = 0;
    for (int i = 0; i < kRound; ++i) {
        const float a = 6.2831853f * static_cast<float>(i) / kRound, s = inside[i] ? -1.f : 1.f;
        x += std::cos(a) * s, y += std::sin(a) * s, in += inside[i];
    }
    if (in < 3 || in > kRound - 3 || std::hypot(x, y) < 3.f) return false;
    return *angle = std::atan2(y, x), true;
}
inline int64_t dollars(const std::string& s) {  // "$4,800" -> 4800, -1: no number in it
    int64_t v = -1;
    for (const char c : s) if (c >= '0' && c <= '9') { v = std::max<int64_t>(0, v) * 10 + (c - '0'); if (v > 100000000) return -1; }
    return v;
}
// The wallet and the account go back to what they held before the purchase. The sale put SALE into the wallet.
struct GiveBack {
    int64_t wallet = 0, bank = 0;  // before the purchase
    int64_t most = 0;              // the price: more than this is never given
    int64_t sale = 0;              // and more than this is never taken out of the wallet again
    int64_t given = 0, taken = 0;
    bool bankAsked = false;        // the account is booked a moment later: asked once only
    struct Step { enum What { WAIT, WALLET, BANK, DONE, GIVE_UP } what = WAIT; int64_t amount = 0; };
    Step next(int64_t walletNow, int64_t bankNow) {
        if (walletNow < 0 || bankNow < 0) return {};
        const int64_t w = wallet - walletNow, b = bank - bankNow;
        if (b > 0) {
            if (bankAsked) return {};
            if (given + b > most) return {Step::GIVE_UP, b};
            return bankAsked = true, given += b, Step{Step::BANK, b};
        }
        if (w > 0) {
            if (given + w > most) return {Step::GIVE_UP, w};
            return given += w, Step{Step::WALLET, w};
        }
        if (w < 0 && taken < sale) {
            const int64_t out = std::min(-w, sale - taken);
            return taken += out, Step{Step::WALLET, -out};
        }
        return {Step::DONE, -w};  // what is left over is not from the test: a rent, a wage
    }
    void refused(const Step& s) {  // not booked: it may be asked again
        if (s.what == Step::BANK) bankAsked = false, given -= s.amount;
        else if (s.what == Step::WALLET) (s.amount > 0 ? given : taken) -= std::llabs(s.amount);
    }
};
}  // namespace vhestate
