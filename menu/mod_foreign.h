// The mods of other kinds than ours (vhforeign::list) for the order of loading.
#pragma once
#include <cstdlib>
#include <string>
#include <vector>

#include "foreign_mods.h"
#include "text_core.h"


namespace vhmods {
// For the tests also those of VINCO_TEST_FOREIGN="id|name|kind|on|why;..." (tests/mod_order_walk_test.py)
inline std::vector<vhforeign::Row> foreignRows() {
    std::vector<vhforeign::Row> out = vhforeign::list();
    char text[2048] = {};
    size_t length = 0;
    if (getenv_s(&length, text, "VINCO_TEST_FOREIGN") != 0 || !length) return out;
    for (const std::string& one : textcore::splitList(text, ';')) {
        const std::vector<std::string> cell = textcore::splitList(one, '|');
        if (cell.size() < 4) continue;
        vhforeign::Row& row = out.emplace_back();
        row.id = cell[0], row.name = cell[1], row.kind = cell[2], row.on = cell[3] == "on", row.can = true;
        if (cell.size() > 4) row.why = cell[4];
    }
    return out;
}
}  // namespace vhmods
