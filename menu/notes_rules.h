// What of all that is told stands on the screen, when, and for how long (2026-12-31). The user: "our notifications are often overloaded and fill
// the screen far too much". Before this there were three places with a limit each: three messages, two warnings and a result, each up to seven
// lines, beside two job lines, a question and a hint.
//
//   DANGER      what you have to know now (vh.note kind "alarm" or "error")          always, at once, also in a fight
//   ANSWER      the answer to what you just did (a row, a key, kind "receipt")      always, at once
//   NEWS        everything else a mod says                                          when there is room and the moment is calm
//   BACKGROUND  the same words again, or what a mod itself calls background         only in the list of past notes
//
// Two notes at once ("Everything": three) for all ranks together. The others wait their turn: a danger or an answer takes the seat of the
// newest message, news of one mod about one thing (the same title) take each other's place, and what has waited too long is read in the
// list of past notes (the phone: Today > Past notes) instead of coming up late. Money is never left out, a note that its sender can take down
// again neither, and nothing in here ever touches a question, a job line or the hint for a key.
//
// No game, no drawing, no language: tests/notesrulestest.cpp runs all of it. menu/notes_core.h asks it and keeps the queue.
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace vhnote::rules {

enum Rank { DANGER, ANSWER, NEWS, BACKGROUND };
enum Amount { EVERYTHING, NORMAL, LITTLE };            // the row "Amount of messages"
constexpr int kReceipt = 0, kInfo = 1, kAlarm = 2;     // vhnote::Kind

constexpr float kRead = 1.5f;       // so long a note stands at least before it makes room or runs faster
constexpr float kAgain = 120.f;     // the same words within this time say nothing new
constexpr float kAfterQuiet = 4.f;  // so long after a fight or a chase news still wait

// A sum of money stands in it: "$40", "40 $", or its own field at the right.
inline bool hasCost(const std::string& text, const std::string& amount = std::string()) {
    if (!amount.empty()) return true;
    const auto digit = [&text](size_t i) { return i < text.size() && text[i] >= '0' && text[i] <= '9'; };
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '$') continue;
        if (digit(i + 1)) return true;
        size_t k = i;
        while (k > 0 && text[k - 1] == ' ') --k;
        if (k > 0 && digit(k - 1)) return true;
    }
    return false;
}

// BACKGROUND: its sender says so. AGAIN: the same words stood on the screen a moment ago.
inline int rank(int kind, bool background, bool again) {
    if (kind == kAlarm) return DANGER;
    if (kind == kReceipt) return ANSWER;
    return background || again ? BACKGROUND : NEWS;
}

// False: it is only read in the list of past notes. COST: money is named in it. HELD: its sender takes it down again (a tip of the game).
inline bool shows(int rank, int amount, bool cost, bool held) {
    if (rank <= ANSWER || cost || held) return true;
    return rank == NEWS ? amount != LITTLE : amount == EVERYTHING;
}

// Notes on the screen at once, all ranks together, and of one rank. Only the answer to a key may come on top of two dangers.
inline int most(int amount) { return amount == EVERYTHING ? 3 : 2; }
inline int mostOf(int rank, int amount) { return rank == ANSWER ? 1 : rank == DANGER ? 2 : most(amount); }

// Lines of its text on the screen; the looks say how wide a line is. The whole text is in the list of past notes.
inline size_t rowsMost(int kind) { return kind == kInfo ? 4 : 3; }

// Seconds on the screen, before the player's "Panel time". ASKED: what its sender wants, 0: by the length of the text.
inline float seconds(int rank, size_t letters, float asked, bool held) {
    if (asked > 0.f) return std::clamp(asked, 1.f, held ? 60.f : rank == DANGER ? 12.f : 10.f);
    const float l = static_cast<float>(std::min<size_t>(letters, 400));
    if (rank == ANSWER) return std::clamp(1.2f + l * 0.030f, 2.f, 5.f);
    if (rank == DANGER) return std::clamp(3.5f + l * 0.045f, 5.f, 10.f);
    return std::clamp(2.4f + l * 0.045f, 3.5f, 8.f);
}

// So long a note has stood before a newer one of its subject takes its place: the time to read it. A line somebody says is not cut off.
inline float readTime(size_t letters) { return std::clamp(1.f + static_cast<float>(std::min<size_t>(letters, 400)) * 0.03f, kRead, 4.f); }

// Seconds it may wait for its turn. After that it is stale: it stays in the list and does not come up late.
// HELD_BACK: the menu is open, or it is no time for news (a fight, a mission, a question).
inline float patience(int rank, bool heldBack) {
    if (rank == ANSWER) return 2.f;
    if (rank == DANGER) return 60.f;
    if (rank == BACKGROUND) return heldBack ? 30.f : 10.f;
    return heldBack ? 90.f : 20.f;
}

// Two notes of one sender about one thing: the newer one takes the place of the older one instead of standing beside it.
// Never a warning, never money, never one that is taken down again or shows a bar.
struct Subject {
    int kind = kInfo;
    const std::string* from = nullptr;   // the mod's folder, "" the menu itself
    const std::string* title = nullptr;
    bool cost = false, held = false;
};
inline bool joins(const Subject& a, const Subject& b) {
    if (a.kind != kInfo || b.kind != kInfo || a.cost || b.cost || a.held || b.held) return false;
    if (!a.from || !b.from || !a.title || !b.title || a.title->empty()) return false;
    return *a.from == *b.from && *a.title == *b.title;
}

// Who stands on the screen in the next moment. ALL: every note, the oldest first. MAY: the moment allows it at all (no scene of the game,
// and with the menu open only an answer). QUESTION: a talk, a call or a decision is open. QUIET: a fight, a chase, a mission, a talk of
// the game, the photo mode. In both no message comes up anew; one that stands stays for its time.
struct Seat {
    int rank = NEWS;
    bool on = false, may = true;
};
inline void seat(std::vector<Seat>& all, int amount, bool question, bool quiet) {
    int on[4] = {0, 0, 0, 0}, total = 0;
    for (Seat& s : all) {
        s.rank = std::clamp(s.rank, static_cast<int>(DANGER), static_cast<int>(BACKGROUND));
        if (s.on && !s.may) s.on = false;
        if (s.on) ++on[s.rank], ++total;
    }
    const int room = most(amount);
    for (int rank = DANGER; rank <= BACKGROUND; ++rank)
        for (Seat& s : all) {
            if (s.on || !s.may || s.rank != rank) continue;
            if (rank >= NEWS && (question || quiet)) break;
            if (on[rank] >= mostOf(rank, amount)) break;
            if (total >= room) {  // a danger or an answer does not wait for a message to end: the newest of the lowest rank steps back
                Seat* least = nullptr;
                if (rank <= ANSWER)
                    for (Seat& o : all)
                        if (o.on && o.rank > rank && (!least || o.rank >= least->rank)) least = &o;
                if (least) least->on = false, --on[least->rank], --total;
                else if (rank != ANSWER) break;  // two dangers stand: the answer to a key still comes, it is one short line
            }
            s.on = true, ++on[rank], ++total;
        }
}

// No time for news: while it is so, and a few seconds after it, so that a message does not come up between two bursts of shots.
struct Calm {
    float since = 99.f;  // seconds since the last busy moment
    bool quiet(bool busy, float dt) {
        since = busy ? 0.f : std::min(since + std::max(dt, 0.f), 99.f);
        return since < kAfterQuiet;
    }
};

// A question that comes up by itself must not be answered by the key you were just pressing for the game: so long nothing counts.
// ASKED: it follows something you did less than a second ago (a hint you used, an answer you gave).
constexpr float kGuardAsked = 0.25f, kGuardUnasked = 0.6f;
inline float guard(bool asked) { return asked ? kGuardAsked : kGuardUnasked; }

}  // namespace vhnote::rules
