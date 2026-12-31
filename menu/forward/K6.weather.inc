// The menu's names for setting a weather and for the rain. The work is in menu/features/weather_care.
}  // namespace
#include "../features/weather_care.h"
namespace {
struct { operator bool() const { return vinco::weather::owned(); } } g_weatherOwned;       // set here and not given back
struct { operator uint32_t() const { return vinco::weather::held(); } } g_weatherForced;   // what the game made of it
uint32_t weatherOfRow(int i) { return joaat(kWeathers[std::clamp(i, 0, static_cast<int>(std::size(kWeathers)) - 1)]); }
void setWeather(int i) { ::vhfault::step("weather-set"), vinco::weather::set(weatherOfRow(i), GetTickCount64()); }
// The button: for good only while the row that keeps it is on.
void weatherByButton(int i) { g_wish.nature.skyStays ? setWeather(i) : (::vhfault::step("weather-set"), void(vinco::weather::once(weatherOfRow(i), GetTickCount64()))); }
void weatherGoesOn() { vinco::weather::letGoOn(); }
void holdWeatherTick(int i) { vinco::weather::keep(weatherOfRow(i), GetTickCount64()); }
using vinco::weather::kRainNames;
extern int g_nightVisionLook;
void setRainLook(int i) { vinco::weather::rain(i, GetTickCount64()); }
void tickRainLook() { vinco::weather::tickRain(g_nightVisionLook, GetTickCount64()); }
void weatherBack() {  // the rows show it, too
    g_wish.nature.skyStays = false, g_rain = g_wind = 0;
    vinco::weather::back(GetTickCount64());
}
