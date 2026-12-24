// Names for the game's kinds of weather. The game knows them by hash alone (textcore::nameHash of the name). Pure, any thread.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace vinco::weather {

struct Name {
    uint32_t hash;
    const char* code;  // "am_scattered_clouds_su"
};
extern const Name kNames[];
extern const std::size_t kNameCount;

const char* codeOf(uint32_t hash);              // null: a kind this list does not have
std::string words(const std::string& code);     // "am_scattered_clouds_su": "Scattered clouds"; "" stays ""
std::string wordsOf(uint32_t hash);             // for the player; "" when the kind is not known

}  // namespace vinco::weather
