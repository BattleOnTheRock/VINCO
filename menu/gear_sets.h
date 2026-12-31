// One line of VINCO_Sets.ini, a saved set of clothes and weapons:
//   number | character model | item:pack:category ... | weapon keys ... | item:model ... | item:pack:category ...      all but the first number in hex digits
// The last part says on whose look a piece was seen: the game knows a uniform's piece only while such a look is loaded. It may be missing
// (sets up to 0.10.0 have none), and an entry in it that cannot be read is no reason to lose the set.
// Behind it, only when it was saved with them: hair, make-up and tattoos. Versions without those pages read such a line as before.
// No Windows, no game. Tested by tests/keywordstest.cpp.
#pragma once
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "text_core.h"

namespace vhgear {
struct Piece {
    uint32_t item = 0, pack = 0, category = 0;
    uint64_t from = 0;  // the model whose look has it, 0: not known
};
struct Set {
    int number = 0;  // from 1
    uint64_t model = 0;
    std::vector<Piece> clothes;
    std::vector<uint32_t> weapons;
    std::vector<Piece> looks;  // hair, make-up and tattoos (features/salon.h)
};
// The whole text is one number of this base, nothing before or behind it.
template <class Number> bool numberIn(std::string_view text, Number& out, int base) {
    const auto end = text.data() + text.size();
    const auto r = std::from_chars(text.data(), end, out, base);
    return !text.empty() && r.ec == std::errc() && r.ptr == end;
}
// False: a note, an empty line, or one that is incomplete or has a number out of range. MOST: the last number of a set there is.
inline bool readSet(std::string_view line, int most, Set& out) {
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (line.empty() || line.front() == '#') return false;
    const auto field = textcore::cells(line, '|');
    Set set;
    if (field.size() < 4 || !numberIn(field[0], set.number, 10) || set.number < 1 || set.number > most) return false;
    if (!numberIn(field[1], set.model, 16) || !set.model) return false;
    for (const std::string_view one : textcore::cells(field[2], ' ')) {
        if (one.empty()) continue;
        const auto id = textcore::cells(one, ':');
        Piece p;
        if (id.size() != 3 || !numberIn(id[0], p.item, 16) || !numberIn(id[1], p.pack, 16) || !numberIn(id[2], p.category, 16)) return false;
        set.clothes.push_back(p);
    }
    for (const std::string_view one : textcore::cells(field[3], ' ')) {
        uint32_t weapon = 0;
        if (one.empty()) continue;
        if (!numberIn(one, weapon, 16)) return false;
        set.weapons.push_back(weapon);
    }
    if (field.size() > 4)
        for (const std::string_view one : textcore::cells(field[4], ' ')) {
            const auto id = textcore::cells(one, ':');
            uint32_t item = 0;
            uint64_t from = 0;
            if (id.size() != 2 || !numberIn(id[0], item, 16) || !numberIn(id[1], from, 16)) continue;
            for (Piece& p : set.clothes)
                if (p.item == item) p.from = from;
        }
    if (field.size() > 5)
        for (const std::string_view one : textcore::cells(field[5], ' ')) {
            const auto id = textcore::cells(one, ':');
            Piece p;
            if (id.size() == 3 && numberIn(id[0], p.item, 16) && numberIn(id[1], p.pack, 16) && numberIn(id[2], p.category, 16)) set.looks.push_back(p);
        }
    out = std::move(set);
    return true;
}
inline std::string writeSet(const Set& s) {  // the line, without its end
    char b[64];
    std::string text;
    const auto add = [&](const char* format, auto... numbers) { std::snprintf(b, sizeof b, format, numbers...), text += b; };
    add("%d|%016llX|", s.number, static_cast<unsigned long long>(s.model));
    for (const Piece& p : s.clothes) add("%08X:%08X:%08X ", p.item, p.pack, p.category);
    text += "|";
    for (const uint32_t weapon : s.weapons) add("%08X ", weapon);
    text += "|";
    for (const Piece& p : s.clothes)
        if (p.from) add("%08X:%016llX ", p.item, static_cast<unsigned long long>(p.from));
    if (!s.looks.empty()) text += "|";
    for (const Piece& p : s.looks) add("%08X:%08X:%08X ", p.item, p.pack, p.category);
    return text;
}
}  // namespace vhgear
