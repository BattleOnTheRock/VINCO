// Moving through a list of rows, as pure logic: up, down and the wheel, headings that are never chosen, the options of a row, and
// results of a search that point at rows which may be gone. tests/listtest.cpp tries it.
#pragma once
#include <cstddef>
#include <utility>

#include "vinco_ui.h"  // vhui::wheelCursor

namespace vhlist {

// `at` moved by `step`, round at the ends; any `at` is allowed. An empty list: 0.
constexpr int around(int at, int step, int count) {
    if (count <= 0) return 0;
    const int moved = (at % count + step % count) % count;
    return moved < 0 ? moved + count : moved;
}

// The nearest row from `at` on that is no heading, `at` itself when it is none; round at the ends. Only headings, or no rows: `at`.
template <class IsHeading>
int pastHeadings(int at, int direction, int count, IsHeading&& heading) {
    const int step = direction < 0 ? -1 : 1;
    int row = around(at, 0, count);
    for (int looked = 0; looked < count; ++looked, row = around(row, step, count))
        if (!heading(row)) return row;
    return at;
}

struct Moves {  // what was asked for since the last tick
    bool up = false, down = false;
    int wheel = 0;  // rows, + is down
};
struct Cursor {
    int row = 0;
    int direction = 1;  // of the last move; 1 without one
};
// The keys go round at the ends, the wheel stops there. A row behind the end of the list (it became shorter) counts as the last one.
inline Cursor moved(int row, int count, int shown, const Moves& m) {
    Cursor c;
    if (count <= 0) return c;
    c.row = row < 0 ? 0 : row >= count ? count - 1 : row;
    if (m.up) c = {around(c.row, -1, count), -1};
    if (m.down) c = {around(c.row, 1, count), 1};
    if (m.wheel) c = {vhui::wheelCursor(c.row, m.wheel, count < shown ? count : shown, count), m.wheel < 0 ? -1 : 1};
    return c;
}

// A result of the search is a page and a row on it. The page can have become shorter since: null then.
template <class Pages>
auto resultRow(Pages& pages, const std::pair<int, int>& result) -> decltype(&pages[0].rows[0]) {
    if (result.first < 0 || static_cast<std::size_t>(result.first) >= pages.size()) return nullptr;
    auto& rows = pages[static_cast<std::size_t>(result.first)].rows;
    if (result.second < 0 || static_cast<std::size_t>(result.second) >= rows.size()) return nullptr;
    return &rows[static_cast<std::size_t>(result.second)];
}

}  // namespace vhlist
