#pragma once
// Bookings of the Lua mods, one after the other (2026-12-22). The game books an amount a moment later, so the wallet takes the
// next one only after about four seconds. Until now a mod that paid in or took money within that time was refused, and with
// two mods at once a wage or a bill was lost. Now the second one waits here and is made as soon as the wallet is free.
// No game code in here: tests/modtest.cpp tries it.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
namespace vhqueue {
constexpr int64_t kWallet = 20000;      // the game's wallet
constexpr size_t kMost = 8;
constexpr uint64_t kPatience = 20000;   // ms the first one may be refused before it is given up (a load, a cutscene)
struct Queue {
    std::deque<int64_t> list;           // above 0: into the wallet, below 0: out of it
    uint64_t firstAt = 0;               // since when the first one is tried
    // What a wallet with so much in it holds once all of these had their turn. What it cannot pay by then is given up, so it takes nothing
    // from the others; and more than the wallet holds does not go in.
    int64_t after(int64_t wallet) const {
        for (const int64_t a : list) {
            if (a > 0) wallet = std::max(wallet, std::min(wallet + a, kWallet));
            else if (wallet + a >= 0) wallet += a;
        }
        return wallet;
    }
    // wallet: what it holds once the running booking is through. "" = taken on, otherwise why not.
    std::string add(int64_t amount, int64_t wallet, uint64_t now) {
        if (wallet < 0) return "Wallet: balance not readable";
        if (list.size() < kMost) {
            const int64_t then = after(wallet);
            if (amount < 0 && then + amount < 0) return "Wallet: not enough cash ($" + std::to_string(then) + " of $" + std::to_string(-amount) + ")";
            if (amount > 0 && then >= kWallet) return "Wallet: full ($20,000 is the game's wallet limit) - nothing added";
        }
        return wait(amount, now);
    }
    // The same while nobody can know what the wallet holds: whether it can be paid is asked when its turn comes.
    std::string wait(int64_t amount, uint64_t now) {
        if (list.size() >= kMost) return "Wallet: too many bookings are waiting - try again in a few seconds";
        if (list.empty()) firstAt = now;
        list.push_back(amount);
        return "";
    }
    // book(amount) -> 1 booked, 0 not now, -1 never. Returns what was given up, 0 otherwise.
    template <class Book> int64_t tick(uint64_t now, Book book) {
        if (list.empty()) return 0;
        const int64_t amount = list.front();
        const int r = book(amount);
        if (r == 0 && now - firstAt < kPatience) return 0;
        list.pop_front(), firstAt = now;
        return r == 1 ? 0 : amount;
    }
};
}  // namespace vhqueue
