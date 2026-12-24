// Names and numbers as people read them. No Windows, no game. Tested by tests/textfittest.cpp.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "text_core.h"

namespace vhshown {
// A whole number with its digits in groups of three: 27,114 in English, 27.114 in German and Spanish.
inline std::string grouped(uint64_t number, char separator) {
    char text[26];  // 20 digits and 6 separators at most, filled from the end
    char* const end = text + sizeof text;
    char* at = end;
    while (number >= 1000) {
        auto three = static_cast<unsigned>(number % 1000);
        number /= 1000;
        for (int i = 0; i < 3; ++i, three /= 10) *--at = static_cast<char>('0' + three % 10);
        *--at = separator;
    }
    do *--at = static_cast<char>('0' + number % 10);
    while (number /= 10);
    return std::string(at, end);
}

// The game writes the three sizes in two ways each; every other word is as it is.
inline std::string_view sizeInWords(std::string_view part) {
    if (part == "sml" || part == "sm") return "small";
    if (part == "med" || part == "md") return "medium";
    if (part == "lrg" || part == "lg") return "large";
    return part;
}
// The game's name of a thing in words: "prop_am_barrier_hut_02a" is "Barrier hut 02a". The kind of file in front (prop, mint, veg) and
// one or two letters behind it, the group it was made for, say nothing to a player. A name without a word in it stays as it is.
inline std::string propTitle(std::string_view name) {
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    std::vector<std::string_view> words = textcore::cells(name, '_');
    if (words[0] == "prop" || words[0] == "mint" || words[0] == "veg") {
        words[0] = {};
        const bool group = words.size() > 1 && words[1].size() <= 2 && std::all_of(words[1].begin(), words[1].end(), letter);
        if (group) words[1] = {};
    }
    words.erase(std::remove(words.begin(), words.end(), std::string_view()), words.end());
    const auto twoLetters = [&](std::string_view word) {
        return std::adjacent_find(word.begin(), word.end(), [&](char a, char b) { return letter(a) && letter(b); }) != word.end();
    };
    if (std::none_of(words.begin(), words.end(), twoLetters)) return std::string(name);

    std::string title = textcore::largeStart(sizeInWords(words[0]));
    for (std::size_t i = 1; i < words.size(); ++i) (title += ' ') += sizeInWords(words[i]);
    return title;
}
}  // namespace vhshown
