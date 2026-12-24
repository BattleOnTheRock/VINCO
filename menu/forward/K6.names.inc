// The names of the game's kinds of weather, as nameForHash wants them. The list is menu/features/weather_names.inc.
const char* const kWeatherNameGuesses[] = {
#define VH_WEATHER(hash, name) name,
#include "../features/weather_names.inc"
#undef VH_WEATHER
};
