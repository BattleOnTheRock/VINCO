// What you eat or drink straight from the hand (a bag of crisps from the shelf of a petrol station) never lies in your bag, so no part of ours heard
// of it and it filled nobody (2026-12-29). The game's own hints tell it: "Eat" and "Throw away" while you hold it, only "Eat" while you do, then none.
// Put down or thrown away, both go at once. The words are those of the game's languages. No game, no window: tests/gamehintstest.cpp.
#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

#include "game_hints.h"

namespace vinco::gamehints {
struct HandMeal {
    static constexpr uint64_t kBegun = 700, kGap = 600, kNameFor = 120000, kMost = 90000;
    struct Eaten { bool is = false, drink = false; std::string what; };
    // 0 no, 1 eat, 2 drink
    static int wordOf(const std::string& t) {
        for (const char* w : {"Eat", "Essen", "Comer", "Manger", "Mangia", "Mangiare", "Zjedz", "Jedz"}) if (t == w) return 1;
        for (const char* w : {"Drink", "Trinken", "Beber", "Boire", "Bevi", "Bere", "Wypij", "Pij"}) if (t == w) return 2;
        return 0;
    }
    Eaten tick(uint64_t now, const std::vector<Hint>* list) {  // null: not readable
        Eaten out;
        if (!list) return reset(), out;
        int eats = 0;
        for (const Hint& h : *list) {
            if (const int k = wordOf(h.text)) eats = k;
            // "Flaming Os Chili Chips (3 $)": what was taken from a shelf last
            const size_t open = h.text.rfind(" (");
            if (open != std::string::npos && open > 2 && h.text.back() == ')' && (h.text.find('$', open) != std::string::npos)) name_ = h.text.substr(0, open), nameAt_ = now;
        }
        if (eats) {
            seen_ = now, kind_ = eats;
            if (list->size() > 1) both_ = now, alone_ = 0;          // it can still be thrown away
            else if (both_ && !alone_) alone_ = now;                 // begun
            return out;
        }
        if (!seen_ || now - seen_ < kGap) return out;                // a blink of the hint is no end
        if (both_ && alone_ && seen_ - alone_ >= kBegun && seen_ - alone_ < kMost) {
            out.is = true, out.drink = kind_ == 2;
            if (!name_.empty() && now - nameAt_ < kNameFor) out.what = name_;
            name_.clear();
        }
        return reset(), out;
    }
private:
    void reset() { seen_ = both_ = alone_ = 0, kind_ = 0; }
    uint64_t seen_ = 0, both_ = 0, alone_ = 0, nameAt_ = 0;
    int kind_ = 0;
    std::string name_;
};
}  // namespace vinco::gamehints
