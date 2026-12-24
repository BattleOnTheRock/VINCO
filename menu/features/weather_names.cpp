#include "weather_names.h"
#include <cstring>

namespace vinco::weather {

constexpr Name kNames[] = {
#define VH_WEATHER(hash, name) {hash, name},
#include "weather_names.inc"
#undef VH_WEATHER
};
constexpr std::size_t kNameCount = sizeof(kNames) / sizeof(kNames[0]);

const char* codeOf(uint32_t hash) {
    for (const Name& n : kNames)
        if (n.hash == hash) return n.code;
    return nullptr;
}

std::string words(const std::string& code) {
    std::string n = code;
    if (n.empty()) return n;
    if (n.rfind("am_mission", 0) == 0) return "Mission weather";
    if (n.rfind("am_", 0) == 0) n.erase(0, 3);
    for (const char* const season : {"_su", "_au", "_sp", "_w"}) {
        const std::size_t tail = std::strlen(season);
        if (n.size() <= tail || n.compare(n.size() - tail, tail, season) != 0) continue;
        n.resize(n.size() - tail);
        break;
    }
    // What the game writes as one word, or short. The longer ones stand before those they contain.
    static constexpr const char* const kSaid[][2] = {
        {"highpressure", "high pressure"}, {"heavyrain", "heavy rain"}, {"heavyshowera", "heavy showers"}, {"heavyshowerb", "heavy showers"},
        {"veryfoggy", "very foggy"}, {"veryhaze", "very hazy"}, {"seafog", "sea fog"}, {"patchymist", "patchy mist"},
        {"thunder_lightning", "thunder and lightning"}, {"thunder_storm", "thunderstorm"}, {"shower_clear", "sun shower"},
        {"shower_thin", "light sun shower"}, {"shower_mixedh", "sun and heavy showers"}, {"shower_mixed", "sun and showers"},
        {"shower_thick", "heavy showers"}, {"cooln", "cool"}, {"overcastdark", "dark overcast"}};
    for (const auto& said : kSaid)
        if (const std::size_t at = n.find(said[0]); at != std::string::npos) n.replace(at, std::strlen(said[0]), said[1]);
    for (char& c : n)
        if (c == '_') c = ' ';
    if (n[0] >= 'a' && n[0] <= 'z') n[0] = static_cast<char>(n[0] - 32);
    return n;
}
std::string wordsOf(uint32_t hash) {
    const char* const code = codeOf(hash);
    return code ? words(code) : std::string();
}

}  // namespace vinco::weather
