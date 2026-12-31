// The game's names for weather, sorted into the kinds of sky that the menu's symbols and words know. Pure: no call into the game.
#pragma once
#include <cstdint>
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

constexpr bool sunny(Sky s) { return s == CLEAR || s == PARTLY || s == SUNSHOWER; }
constexpr bool wet(Sky s) { return s == DRIZZLE || s == RAIN || s == SUNSHOWER || s == HEAVY || s == STORM || s == HURRICANE || s == HAIL; }

// The game always holds two kinds of weather and how far it is from the first to the second. It can sit at the end of that way for long before
// it swaps the pair, so the first alone is not what one sees: from half way on it is the second.
struct Change {
    uint32_t first = 0, second = 0;  // second 0: no change
    float part = 0.f;                // 0..1
    constexpr bool on() const { return second != 0 && second != first; }
    constexpr bool done() const { return on() && part >= 0.97f; }
    constexpr uint32_t seen() const { return on() && part >= 0.5f ? second : first; }
    constexpr uint32_t coming() const { return on() && part < 0.5f ? second : 0; }
};

// What falls, by the game's own rain level (0..1), decides between the kinds of rain: a shower is not wet all the time, and a change brings rain
// before its name.
inline constexpr float kDry = 0.02f, kFalls = 0.05f, kHeavy = 0.5f;
enum class Falls { AsNamed, Unnamed, DrySpell };
struct Fall {
    Sky sky;
    Falls how = Falls::AsNamed;
};
constexpr Fall withRain(Sky named, float rain, bool night) {
    if (rain >= kFalls && !wet(named)) return {rain >= kHeavy ? HEAVY : sunny(named) && !night ? SUNSHOWER : RAIN, Falls::Unnamed};
    if (rain < kDry && (named == RAIN || named == DRIZZLE || named == SUNSHOWER || named == HEAVY)) return {named == SUNSHOWER ? PARTLY : CLOUDY, Falls::DrySpell};
    if (rain >= kHeavy && (named == RAIN || named == DRIZZLE)) return {HEAVY, Falls::AsNamed};
    if (rain >= kDry && rain < kHeavy && named == HEAVY) return {RAIN, Falls::AsNamed};
    return {named, Falls::AsNamed};
}
}  // namespace skies

}  // namespace vinco
