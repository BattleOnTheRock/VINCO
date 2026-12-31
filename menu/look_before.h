// VINCO_LookBefore.ini: the look you had before the menu changed it, kept beside the menu for as long as something of the menu is on you.
// It goes away when your own look is back. Is it still there at the next start, and the game shows you in something of the menu (it saved
// meanwhile, or the menu alone was started anew), the wardrobe offers that look (look_before.inc).
// Two lines as in VINCO_Sets.ini (gear_sets.h): 1 is your own look, 2 is what the menu had put on. No game: tests/dressertest.cpp.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "features/dresser.rules.h"
#include "gear_sets.h"
#include "text_core.h"

namespace lookbefore {
using Pieces = std::vector<vinco::dresser::Piece>;
struct Kept {
    uint64_t model = 0;       // of your body, 0: nothing kept
    vhgear::Set own, ours;    // clothes, and in looks hair and tattoos: only when those were changed
};

inline std::string textOf(const Kept& kept) {
    vhgear::Set own = kept.own, ours = kept.ours;
    own.number = 1, ours.number = 2, own.model = ours.model = kept.model;
    return "# VINCO: the look you had before the menu changed it (1), and what the menu put on (2). It goes away by itself\n" + vhgear::writeSet(own) + "\n" + vhgear::writeSet(ours) + "\n";
}
inline bool read(std::string_view text, Kept& out) {  // false: not both lines, or of two bodies. Nothing is offered from half a file
    Kept kept;
    bool own = false, ours = false;
    for (const std::string_view line : textcore::cells(text, '\n')) {
        vhgear::Set set;
        if (!vhgear::readSet(line, 2, set)) continue;
        (set.number == 1 ? own : ours) = true;
        (set.number == 1 ? kept.own : kept.ours) = set;
    }
    if (!own || !ours || kept.own.model != kept.ours.model) return false;
    kept.model = kept.own.model;
    return out = kept, true;
}
// What you wear now against the file: is something of the menu still on, or is a part of your own hair or skin gone?
inline bool worthOffering(const Kept& kept, const Pieces& all) {
    const auto on = [&](const vhgear::Piece& p) { return vinco::dresser::isIn(all, p.item); };
    const auto yours = [&](const vhgear::Piece& p) {
        const auto same = [&](const vhgear::Piece& o) { return o.item == p.item; };
        return std::any_of(kept.own.clothes.begin(), kept.own.clothes.end(), same) || std::any_of(kept.own.looks.begin(), kept.own.looks.end(), same);
    };
    for (const auto* const list : {&kept.ours.clothes, &kept.ours.looks})
        if (std::any_of(list->begin(), list->end(), [&](const vhgear::Piece& p) { return on(p) && !yours(p); })) return true;
    return !std::all_of(kept.own.looks.begin(), kept.own.looks.end(), on);
}
// What there is to do in this second. FILMED: only a studio of the menu has the picture (there you try things on, so the look from before has
// to be kept there too: until 2026-12-27 it waited for the studio to close, and a game that ended before that had no file).
enum class Do { wait, keep, compare, tidy };
struct Now { bool away = false, filmed = false, busy = false, on = false, before = false, onDisk = false; };  // on: something of the menu is on you; before: a file of the last session
constexpr Do todo(const Now& n) {
    if (n.away || n.busy) return Do::wait;
    if (n.on) return Do::keep;
    if (n.filmed) return Do::wait;  // the offer and the end of the file have time until you play
    return n.before ? Do::compare : n.onDisk ? Do::tidy : Do::wait;
}
inline std::vector<vhgear::Piece> toKeep(const Pieces& pieces) {
    std::vector<vhgear::Piece> out;
    for (const auto& p : pieces) out.push_back({p.goods, p.variant, p.category, 0});
    return out;
}
inline Pieces fromKept(const std::vector<vhgear::Piece>& pieces) {
    Pieces out;
    for (const auto& p : pieces) out.push_back(vinco::dresser::pieceOf(p.item, p.pack, p.category));
    return out;
}
}  // namespace lookbefore
