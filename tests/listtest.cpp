// Moving through a list (menu/list_core.h): headings, ends, wheel, pages that became shorter, results of the search.
#include <string>
#include <utility>
#include <vector>

#include "../menu/list_core.h"
#include "support/check.h"

namespace {

int past(const std::string& rows, int at, int direction) {  // # is a heading
    return vhlist::pastHeadings(at, direction, static_cast<int>(rows.size()), [&](int row) { return rows[static_cast<size_t>(row)] == '#'; });
}

struct Row { std::string label; };
struct Page { std::vector<Row> rows; };

}  // namespace

int main() {
    using vhlist::around;
    using vhlist::moved;
    check("round at both ends", around(4, 1, 5) == 0 && around(0, -1, 5) == 4 && around(2, 1, 5) == 3 && around(2, 0, 5) == 2);
    check("from any row", around(9, 0, 5) == 4 && around(-1, 0, 5) == 4 && around(-7, 1, 5) == 4 && around(3, -11, 5) == 2);
    check("an empty list has row 0", around(3, 1, 0) == 0 && around(3, -1, 0) == 0);

    check("a row that is no heading stays", past("#..", 1, 1) == 1 && past("#..", 2, -1) == 2);
    check("one heading", past("#..", 0, 1) == 1 && past("..#.", 2, 1) == 3 && past("..#.", 2, -1) == 1);
    check("headings in a row", past(".###.", 1, 1) == 4 && past(".###.", 3, -1) == 0);
    check("round at the ends", past("#..#", 3, 1) == 1 && past("#..#", 0, -1) == 2 && past("..##", 2, 1) == 0);
    check("only headings", past("###", 1, 1) == 1 && past("###", 2, -1) == 2 && past("#", 0, 1) == 0);
    check("an empty page", past("", 0, 1) == 0 && past("", 3, -1) == 3);
    check("a page that became shorter", past("..#", 7, 1) == 1 && past("#.", 6, 1) == 1 && past("#.", -1, 1) == 1);

    const vhlist::Moves none{}, up{true, false, 0}, down{false, true, 0};
    check("nothing pressed", moved(3, 5, 11, none).row == 3 && moved(3, 5, 11, none).direction == 1);
    check("up and down", moved(3, 5, 11, up).row == 2 && moved(3, 5, 11, up).direction == -1 && moved(3, 5, 11, down).row == 4);
    check("the keys go round", moved(0, 5, 11, up).row == 4 && moved(4, 5, 11, down).row == 0);
    check("up and down in one tick", moved(3, 5, 11, {true, true, 0}).row == 3);
    check("a row behind the end", moved(9, 5, 11, none).row == 4 && moved(9, 5, 11, down).row == 0 && moved(-2, 5, 11, none).row == 0);
    check("no rows", moved(9, 0, 11, down).row == 0 && moved(0, 0, 11, {false, false, 3}).row == 0);
    check("the wheel stops at the end", moved(3, 5, 11, {false, false, 9}).row == 4 && moved(1, 5, 11, {false, false, -9}).row == 0);
    check("the wheel gives its direction", moved(3, 5, 11, {false, false, -1}).direction == -1 && moved(3, 5, 11, {false, false, 2}).direction == 1);
    {
        int row = 0, turns = 0;
        while (row < 39 && turns < 200) row = moved(row, 40, 11, {false, false, 1}).row, ++turns;
        const int there = turns;
        bool never = true;
        for (; row > 0 && turns < 400; ++turns) {
            const int before = row;
            row = moved(row, 40, 11, {false, false, -1}).row;
            never = never && row < before;
        }
        check("the wheel reaches both ends of a long list", there < 200 && row == 0 && never);
        check("and stays there", moved(39, 40, 11, {false, false, 1}).row == 39 && moved(0, 40, 11, {false, false, -1}).row == 0);
    }

    std::vector<Page> pages(3);
    pages[1].rows = {{"Save this place"}, {"Go there"}, {"Forget it"}};
    const std::pair<int, int> forget{1, 2};
    check("a result finds its row", vhlist::resultRow(pages, forget) && vhlist::resultRow(pages, forget)->label == "Forget it");
    pages[1].rows.pop_back();  // "Forget it" was run: the page is made anew and has one row less
    check("a row that is gone", vhlist::resultRow(pages, forget) == nullptr);
    check("numbers that are none", !vhlist::resultRow(pages, {3, 0}) && !vhlist::resultRow(pages, {-1, 0}) && !vhlist::resultRow(pages, {1, -1}) &&
                                       !vhlist::resultRow(pages, {0, 0}));
    const std::vector<Page>& same = pages;
    check("also for reading only", vhlist::resultRow(same, {1, 1}) == &same[1].rows[1]);
    return vtest::finish("listtest");
}
