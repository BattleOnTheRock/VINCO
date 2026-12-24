// The game's names for weather, sorted into the kinds of sky that the menu's symbols and words know. Pure: no call into the game.
#pragma once
#include <string_view>

namespace vinco {

namespace skies {
enum Sky { CLEAR, PARTLY, CLOUDY, HAZE, FOG, DRIZZLE, RAIN, HEAVY, STORM, HURRICANE, HAIL, SAND, SUNSHOWER, UNKNOWN };

// A part of a name and what it means. The order counts: the first part that a name holds decides.
struct SkyWord {
    std::string_view part;
    Sky sky;
};
inline constexpr SkyWord kSkyWords[] = {
    {"hurricane", HURRICANE},
    {"sandstorm", SAND},
    {"tropical", STORM},      {"thunder", STORM},      {"storm", STORM}, {"lightning", STORM},
    {"hail", HAIL},
    {"heavyrain", HEAVY},     {"heavyshower", HEAVY},
    {"shower_mixedh", RAIN},  {"shower_thick", RAIN},                              // no sun in these two
    {"shower_clear", SUNSHOWER}, {"shower_thin", SUNSHOWER}, {"shower_mixed", SUNSHOWER},  // rain with the sun out
    {"drizzle", DRIZZLE},
    {"rain", RAIN},           {"shower", RAIN},
    {"fog", FOG},             {"mist", FOG},
    {"haze", HAZE},
    {"mixed", PARTLY},        {"scattered", PARTLY},   {"convection", PARTLY},
    {"overcast", CLOUDY},     {"cloud", CLOUDY},
    {"sunny", CLEAR},         {"clear", CLEAR},        {"highpressure", CLEAR},
};
constexpr Sky skyNamed(std::string_view weather) {
    for (const SkyWord& w : kSkyWords)
        if (weather.find(w.part) != std::string_view::npos) return w.sky;
    return UNKNOWN;
}
}  // namespace skies

}  // namespace vinco
