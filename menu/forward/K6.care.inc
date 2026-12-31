// The rows of "Fix game weather" and the names others ask by. The work is in menu/features/weather_care.
bool g_on = false, g_letGo = true, g_timedFix = true;
int g_seasonPick = 0;  // 0 follow the story, 1..8 early winter to late autumn
vinco::weather::Rows weatherRows() { return {g_on, g_letGo, g_timedFix, g_seasonPick}; }
int g_missionTest = -2;  // the release test says "a mission" (1) for a moment, to see what the menu makes of it; -2: the game answers
int missionNow() { return g_missionTest != -2 ? g_missionTest : vinco::weather::missionNow(); }  // a mission or an activity: 1 yes, 0 no, -1 not known
void changed() { g_on = vinco::weather::changed(weatherRows(), GetTickCount64()).on; }
std::string statusText() { return vinco::weather::status(weatherRows(), GetTickCount64()); }
std::string seasonText() { return vinco::weather::seasonText(GetTickCount64()); }  // the first part of statusText() alone
void tick() { g_on = vinco::weather::tick(weatherRows(), GetTickCount64()).on; }
