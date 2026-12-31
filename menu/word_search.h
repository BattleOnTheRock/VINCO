// The one rule of the search fields: every word that was typed stands somewhere in what is searched, in any order. "red truck" finds
// "Truck, red", and a word may be a part of one ("tru"). No Windows, no game. Tested by tests/keywordstest.cpp.
#pragma once
#include <algorithm>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "text_core.h"

namespace wordsearch {
// What was typed, as its words in small letters. Blanks only: no word.
inline std::vector<std::string> wordsOf(std::string_view typed) {
    std::vector<std::string> out;
    const std::string small = textcore::lowerLetters(typed);
    for (std::size_t at = 0; at < small.size();) {
        const std::size_t end = (std::min)(small.find(' ', at), small.size());
        if (end > at) out.push_back(small.substr(at, end - at));
        at = end + 1;
    }
    return out;
}
// HAY: the texts of one thing, as textcore::searchable gives them (several of them joined by a blank or a line end). No word: everything is found.
inline bool allIn(const std::vector<std::string>& words, std::string_view hay) {
    for (const std::string& word : words)
        if (hay.find(word) == std::string_view::npos) return false;
    return true;
}
// The same for texts as they are written: NAME, CLASS, FACTS ... of one thing.
inline bool finds(const std::vector<std::string>& words, std::initializer_list<std::string_view> texts) {
    if (words.empty()) return true;
    std::string all;
    for (const std::string_view text : texts) all.append(text).push_back('\n');
    return allIn(words, textcore::searchable(all));
}
}  // namespace wordsearch
