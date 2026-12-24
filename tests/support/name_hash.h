// The game's number of a name, for tests: Bob Jenkins' one-at-a-time hash as its author describes it, over the name in small letters.
// Written a second time on purpose, one step a line: a test that asked menu/text_core.h would only compare that function with itself.
#pragma once
#include <cstdint>
#include <string_view>

namespace vtest {

inline uint32_t nameHash(std::string_view name) {
    uint32_t hash = 0;
    for (char sign : name) {
        if (sign >= 'A' && sign <= 'Z') sign = static_cast<char>(sign - 'A' + 'a');
        const uint32_t byte = static_cast<unsigned char>(sign);
        hash = hash + byte;
        hash = hash + hash * 1024;   // shifted by 10 bits
        hash = hash ^ (hash / 64);   // back by 6
    }
    hash = hash + hash * 8;          // 3
    hash = hash ^ (hash / 2048);     // 11
    hash = hash + hash * 32768;      // 15
    return hash;
}

}  // namespace vtest
