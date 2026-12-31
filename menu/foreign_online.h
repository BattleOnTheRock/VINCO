// VINCO is for the story mode. Scripts and plugins made for other loaders get no function of the game that does something in the online world:
// of the group NETWORK only what asks, and the one that sets the player on his feet again, which the story needs as well.
#pragma once
#include <string_view>

namespace vhforeign {

inline bool keptFromOnline(std::string_view name) {  // "NETWORK::NETWORK_REQUEST_CONTROL_OF_NETWORK_ID": true, it is not called
    constexpr std::string_view group = "NETWORK::";
    if (name.substr(0, group.size()) != group) return false;
    std::string_view word = name.substr(group.size());
    while (!word.empty() && word.front() == '_') word.remove_prefix(1);
    if (word.substr(0, 8) == "NETWORK_") word.remove_prefix(8);
    for (const std::string_view asks : {"GET_", "IS_", "HAS_", "ARE_", "CAN_"})
        if (word.substr(0, asks.size()) == asks) return false;
    return word != "RESURRECT_LOCAL_PLAYER";
}

}  // namespace vhforeign
