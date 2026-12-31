// The grid of the wardrobe studio when its pieces are put together anew (menu/grid_pick.h): the chosen piece stays the chosen one.
#include "../menu/grid_pick.h"

#include <numeric>
#include <string>

#include "support/check.h"

namespace {
using gridpick::Pick;
constexpr int kColumns = 3, kRows = 4;

bool shown(const Pick& p) { return p.at / kColumns >= p.first && p.at / kColumns < p.first + kRows; }
std::string words(const Pick& p) { return "place " + std::to_string(p.at) + ", first row " + std::to_string(p.first) + (p.kept ? "" : ", not kept"); }
Pick again(const Pick& was, uint32_t piece, const std::vector<uint32_t>& pieces) { return gridpick::again(was, piece, pieces, kColumns, kRows); }
}  // namespace

int main() {
    std::vector<uint32_t> pieces(60);
    std::iota(pieces.begin(), pieces.end(), 100u);

    // The name of 107 came later: "0x..." stood at the start of the list, "White shirt" stands at its end.
    std::vector<uint32_t> later = pieces;
    later.erase(later.begin() + 7), later.push_back(107);
    Pick p = again({7, 0, true}, 107, later);
    check("the piece is chosen, not its old place", p.kept && gridpick::pieceAt(later, p.at) == 107, words(p));
    check("it is on screen as before", shown(p), words(p));
    p = again({8, 0, true}, 108, later);
    check("one before it left: one place less", p.kept && p.at == 7 && p.first == 0, words(p));

    p = again({7, 10, true}, 107, later);  // scrolled down, away from the chosen piece
    check("the rows stay where the player looks", p.kept && p.at == 59 && p.first == 10, words(p));
    const std::vector<uint32_t> few(pieces.begin(), pieces.begin() + 10);
    p = again({7, 10, true}, 107, few);
    check("... as far as there are any", p.kept && p.at == 7 && p.first == 0, words(p));

    for (int at = 0; at < 60; ++at)
        for (int first = 0; first <= 16; ++first) {
            p = again({at, first, true}, pieces[static_cast<std::size_t>(at)], pieces);
            if (p.at != at || p.first != first || !p.kept) check("nothing changed: nothing moves", false, words(p));
        }
    p = again({7, 0, true}, 107, {105, 106});
    check("a piece that is gone: the start of the grid", !p.kept && !p.at && !p.first, words(p));
    p = again({7, 3, true}, 0, pieces);
    check("nothing was chosen: the start of the grid", !p.kept && !p.at && !p.first, words(p));
    check("no pieces", !again({7, 3, true}, 107, {}).kept);
    check("no place, no number", !gridpick::pieceAt(pieces, -1) && !gridpick::pieceAt(pieces, 60) && gridpick::pieceAt(pieces, 59) == 159);

    // A place that was kept, and a list that was put together anew since (the inspector's wall and the library's records).
    const auto where = [](const std::vector<uint32_t>& list, int noted, uint32_t piece) {
        return gridpick::placeNow(list.size(), noted, [&](std::size_t at) { return list[at] == piece; });
    };
    check("the kept place still holds the thing", where(pieces, 7, 107) == 7);
    check("a newer list of the same length: where the thing is now", later.size() == pieces.size() && later[7] == 108 && where(later, 7, 107) == 59);
    check("the thing is gone: no place, not the one of another thing", where({105, 106}, 1, 107) == -1 && where({}, 0, 107) == -1);
    check("a kept place that is no place", where(pieces, -1, 100) == 0 && where(pieces, 600, 159) == 59);
    return vtest::finish("gridpicktest");
}
