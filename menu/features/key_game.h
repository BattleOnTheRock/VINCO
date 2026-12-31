// The games of one key: cloning a car's key, breaking a lock, forcing a driver out. While one runs the game has no hint in its list any more, so
// with the HUD hidden nobody saw what to press (2026-12-29). They begin with a hint that names them and goes while its key is down; how long they
// take the game does not say. So the HUD stands for a while then, until you walk or drive away. No game, no window: tests/gamehintstest.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game_hints.h"

namespace vinco::gamehints {
class KeyGame {
public:
    static constexpr uint64_t kLasts = 25000, kPressed = 900, kGone = 250;
    // The words of the game in German are from its log; those of the other languages are only likely ones.
    static bool names(const std::string& text) {
        for (const char* w : {"klonen", "Aufbrechen", "Einbrechen", "Pickpistole", "Dietrich", "urzschlie", "zum Aussteigen zwingen", "Clone", "clone", "Break in", "Break Into", "Break into", "Pick lock", "Pick Lock",
                              "ock pick", "Lockpick", "otwire", "orce driver", "orce Driver", "Pry", "Clonar", "clonar", "Forzar", "Cloner", "Crocheter", "Forcer", "Clona", "Scassina", "Forza", "Sklonuj", "Arrombar"})
            if (text.find(w) != std::string::npos) return true;
        return false;
    }
    // KEY: the action key that is down now, 0: none. MOVED: metres since the hint stood last. True: the game's display has to stand.
    bool tick(uint64_t now, const std::vector<Hint>* list, int key, float moved, bool driving) {
        if (!list) return up_;
        bool names_ = false;
        for (const Hint& h : *list) names_ = names_ || names(h.text);
        if (key) key_ = key, keyAt_ = now;
        if (names_) return seen_ = now, up_ = false;
        if (seen_ && now - seen_ >= kGone) {
            up_ = keyAt_ && keyAt_ + kPressed >= seen_, began_ = seen_, with_ = up_ ? key_ : 0;
            seen_ = 0;
        }
        if (up_ && (now - began_ > kLasts || moved > 6.f || driving)) up_ = false;
        return up_;
    }
    bool waits() const { return seen_ != 0; }   // the hint stands: this is where you are
    bool up() const { return up_; }
    int with() const { return up_ ? with_ : 0; }  // the key it was begun with
    uint64_t began() const { return began_; }
private:
    uint64_t seen_ = 0, keyAt_ = 0, began_ = 0;
    int key_ = 0, with_ = 0;
    bool up_ = false;
};
}  // namespace vinco::gamehints
