// A grid of pieces with one chosen: which one is chosen, and which rows are shown, after the pieces were put together anew. The chosen piece is
// known by its number, never by its place: names that come later, another language or a search change the order, and the next press has to
// meet the same piece. No game: tests/gridpicktest.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gridpick {
struct Pick {
    int at = 0, first = 0;  // place of the chosen piece; the first row on screen
    bool kept = false;      // false: that piece is not among them any more, the grid begins at its start
};

// The number at a place; 0: there is none.
inline uint32_t pieceAt(const std::vector<uint32_t>& pieces, int at) { return at >= 0 && static_cast<std::size_t>(at) < pieces.size() ? pieces[static_cast<std::size_t>(at)] : 0; }

// was: what was chosen in the grid before. piece: the number chosen there, 0 for none. The rows stay where the player scrolled to, unless the
// chosen piece was on screen: then it is afterwards as well.
inline Pick again(const Pick& was, uint32_t piece, const std::vector<uint32_t>& pieces, int columns, int rows) {
    const auto found = piece ? std::find(pieces.begin(), pieces.end(), piece) : pieces.end();
    if (found == pieces.end()) return {};
    Pick now{static_cast<int>(found - pieces.begin()), was.first, true};
    const int before = was.at / columns, row = now.at / columns, all = (static_cast<int>(pieces.size()) + columns - 1) / columns;
    if (before >= was.first && before < was.first + rows) now.first = std::clamp(now.first, row - rows + 1, row);
    now.first = std::clamp(now.first, 0, std::max(0, all - rows));
    return now;
}

// Where a thing stands now in a list of COUNT that may have been put together anew since its place was NOTED: the noted place while the
// thing is still there, else the first place IS says yes to, else -1. For whoever kept a place and is about to act on it (spawn, name): a
// newer list of the same length has another thing there.
template <class Is> int placeNow(std::size_t count, int noted, Is&& is) {
    if (noted >= 0 && static_cast<std::size_t>(noted) < count && is(static_cast<std::size_t>(noted))) return noted;
    for (std::size_t at = 0; at < count; ++at)
        if (is(at)) return static_cast<int>(at);
    return -1;
}
}  // namespace gridpick
