// What a menu that is being unloaded had lent to somebody (borrowed_guard.h) or still held, and could not give back: the hook runs no
// natives for it at that moment. It leaves a note in the environment of the game's process; the menu that is loaded next reads it and
// gives back. The note ends with the game, and so do the handles in it.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <iterator>
#include <string>
#include <vector>

#include "borrowed_guard.h"

namespace vinco::leftbehind {

constexpr wchar_t kNote[] = L"VINCO_LEFT_BEHIND";
constexpr std::size_t kMostText = 30000;  // some 700 people and vehicles; Windows takes 32,767 characters

inline std::wstring note() {
    std::wstring text(kMostText + 1, L'\0');
    const DWORD length = GetEnvironmentVariableW(kNote, text.data(), static_cast<DWORD>(text.size()));
    text.resize(length < text.size() ? length : 0);
    return text;
}
// One more line, behind what is there already.
inline bool leave(const Left& l) {
    if (!l.who.valid() || !l.any()) return true;
    const unsigned more = (l.ghost ? 1u : 0u) | (l.unseen ? 2u : 0u) | (l.onward ? 4u : 0u) | (l.away ? 8u : 0u) | (l.own ? 16u : 0u) | (l.row ? 32u : 0u) | (l.unhurt ? 64u : 0u) |
                          (l.ignored ? 128u : 0u);
    wchar_t line[200];
    swprintf_s(line, L"%llx %llx %d %d %x %lld %.2f %.2f %.2f;", static_cast<unsigned long long>(l.who.a), static_cast<unsigned long long>(l.who.b), l.whole ? 1 : 0, l.still ? 1 : 0,
               more, l.proofs, l.onward ? l.goal.x : 0.f, l.onward ? l.goal.y : 0.f, l.onward ? l.goal.z : 0.f);
    const std::wstring all = note() + line;
    return all.size() <= kMostText && SetEnvironmentVariableW(kNote, all.c_str());
}
// All of them, and the note is gone. What does not read as a line of ours is left out.
inline std::vector<Left> take() {
    const std::wstring text = note();
    SetEnvironmentVariableW(kNote, nullptr);
    std::vector<Left> all;
    for (std::size_t from = 0, end; (end = text.find(L';', from)) != std::wstring::npos; from = end + 1) {
        unsigned long long a = 0, b = 0;
        int whole = 0, still = 0;
        unsigned more = 0;
        Left l;
        // The first four are what older menus wrote.
        const int read = swscanf_s(text.substr(from, end - from).c_str(), L"%llx %llx %d %d %x %lld %f %f %f", &a, &b, &whole, &still, &more, &l.proofs, &l.goal.x, &l.goal.y, &l.goal.z);
        if (read != 4 && read != 9) continue;
        l.who = Entity{a, b}, l.whole = whole != 0, l.still = still != 0;
        l.ghost = more & 1, l.unseen = more & 2, l.onward = more & 4, l.away = more & 8, l.own = more & 16, l.row = more & 32, l.unhurt = more & 64, l.ignored = more & 128;
        if (l.who.valid() && l.any()) all.push_back(l);
    }
    return all;
}

// What concerns the whole world and nobody in it, each a note of its own without anything in it but that.
constexpr wchar_t kCameraNote[] = L"VINCO_LEFT_CAMERA";  // the picture came from a camera of the menu's own
constexpr wchar_t kTimeNote[] = L"VINCO_LEFT_TIME";      // the world went slower or faster, or stood still
inline void leaveSign(const wchar_t* name) { SetEnvironmentVariableW(name, L"1"); }
inline bool takeSign(const wchar_t* name) {
    const bool was = GetEnvironmentVariableW(name, nullptr, 0) != 0;
    SetEnvironmentVariableW(name, nullptr);
    return was;
}
inline void leaveCamera() { leaveSign(kCameraNote); }
inline bool takeCamera() { return takeSign(kCameraNote); }
inline void leaveTime() { leaveSign(kTimeNote); }
inline bool takeTime() { return takeSign(kTimeNote); }

// The game drives you by a task the menu gave. The car may be nobody: whichever you drive then.
constexpr wchar_t kDriveNote[] = L"VINCO_LEFT_DRIVE";
inline void leaveDrive(const Entity& you, const Entity& car) {
    wchar_t line[80];
    swprintf_s(line, L"%llx %llx %llx %llx", static_cast<unsigned long long>(you.a), static_cast<unsigned long long>(you.b), static_cast<unsigned long long>(car.a),
               static_cast<unsigned long long>(car.b));
    SetEnvironmentVariableW(kDriveNote, line);
}
inline bool takeDrive(Entity& you, Entity& car) {
    wchar_t line[80] = {};
    const DWORD length = GetEnvironmentVariableW(kDriveNote, line, static_cast<DWORD>(std::size(line)));
    SetEnvironmentVariableW(kDriveNote, nullptr);
    unsigned long long n[4] = {};
    if (!length || length >= std::size(line) || swscanf_s(line, L"%llx %llx %llx %llx", &n[0], &n[1], &n[2], &n[3]) != 4) return false;
    you = Entity{n[0], n[1]}, car = Entity{n[2], n[3]};
    return you.valid();
}

// The game's clock ran slower ("Longer sunsets"): what a minute took before, and what we had made of it.
constexpr wchar_t kClockNote[] = L"VINCO_LEFT_CLOCK";
inline void leaveClock(int before, int ours) {
    wchar_t line[40];
    swprintf_s(line, L"%d %d", before, ours);
    SetEnvironmentVariableW(kClockNote, line);
}
inline bool takeClock(int& before, int& ours) {
    wchar_t line[40] = {};
    const DWORD length = GetEnvironmentVariableW(kClockNote, line, static_cast<DWORD>(std::size(line)));
    SetEnvironmentVariableW(kClockNote, nullptr);
    return length && length < std::size(line) && swscanf_s(line, L"%d %d", &before, &ours) == 2 && before > 0 && ours > 0;
}

// The car you sit in had the power and the top speed kept for its model (model_drive.inc). The next menu knows only the rows.
constexpr wchar_t kPowerNote[] = L"VINCO_LEFT_POWER";
inline void leavePower(const Entity& car) {
    wchar_t line[40];
    swprintf_s(line, L"%llx %llx", static_cast<unsigned long long>(car.a), static_cast<unsigned long long>(car.b));
    SetEnvironmentVariableW(kPowerNote, line);
}
inline bool takePower(Entity& car) {
    wchar_t line[40] = {};
    const DWORD length = GetEnvironmentVariableW(kPowerNote, line, static_cast<DWORD>(std::size(line)));
    SetEnvironmentVariableW(kPowerNote, nullptr);
    unsigned long long n[2] = {};
    if (!length || length >= std::size(line) || swscanf_s(line, L"%llx %llx", &n[0], &n[1]) != 2) return false;
    car = Entity{n[0], n[1]};
    return car.valid();
}

// What mods have done to people and vehicles by the game's own natives, and not taken back, and whether one of them has changed how fast
// the world goes. A mod's own ending does that when it is
// switched off; in a reload its ending reaches the game no more.
class Tally {
public:
    static constexpr std::size_t kMost = 96;
    static constexpr std::uint64_t kPace = 0xAF7AB7A9697D509Full;  // SET_TIME_SCALE; its one value goes to paced()
    void paced(float scale) { otherPace_ = !(scale == 1.f); }
    bool otherPace() const { return otherPace_; }
    static bool concerns(std::uint64_t native) { return native == kStill || native == kSolid || native == kWhole || native == kSeen; }
    // A native did its work, `on` as it was told. counts(who): it is a person or a vehicle; there(who): the game still knows it.
    template <class Counts, class There>
    void told(const Entity& who, std::uint64_t native, bool on, Counts counts, There there) {
        const bool lent = native == kStill || native == kWhole ? on : !on;
        auto it = std::find_if(all_.begin(), all_.end(), [&](const Left& l) { return l.who == who; });
        if (it == all_.end()) {
            if (!lent || !counts(who)) return;
            if (all_.size() >= kMost) all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const Left& l) { return !there(l.who); }), all_.end());
            if (all_.size() >= kMost) return;
            Left fresh;
            fresh.who = who;
            it = all_.insert(all_.end(), fresh);
        }
        (native == kStill ? it->still : native == kSolid ? it->ghost : native == kWhole ? it->whole : it->unseen) = lent;
        if (!it->any()) all_.erase(it);
    }
    Left of(const Entity& who) const {
        for (const Left& l : all_)
            if (l.who == who) return l;
        return {};
    }
    const std::vector<Left>& all() const { return all_; }

private:
    static constexpr std::uint64_t kStill = 0x294E68AB82610485ull,  // FREEZE_ENTITY_POSITION
        kSolid = 0xF6BAC47309907DF6ull,                             // SET_ENTITY_COLLISION
        kWhole = 0x3BD903475A3C78C9ull,                             // SET_ENTITY_INVINCIBLE
        kSeen = 0x37B27ED0E86B4B03ull;                              // SET_ENTITY_VISIBLE
    std::vector<Left> all_;
    bool otherPace_ = false;
};

}  // namespace vinco::leftbehind
