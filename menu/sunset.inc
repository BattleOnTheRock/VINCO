// "Longer sunsets": rules in sunset_core.h. Included by extra_rows.inc, inside vhx. In testing: read in the game's program, not seen yet.
//   CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE    how long a minute of the game takes. A minute that has begun goes on, so the hour never jumps
//   CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE     the same number, read back
//   GRAPHICS::VINCO_GET_SUNSET_HOUR, 0x60C3ABAF41CD75E1   the hours of sunset and sunrise of the game's sky; below 0 while it does not know them
int g_sunsetPick = 0;  // the row: kFactors
bool g_sunriseToo = false;
vinco::sunset::Sunset g_sunset;
void sunsetTick() {
    if (!g_sunsetPick && !g_sunset.before()) return;
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next || host::worldStands()) return;  // in the game's own pause nothing passes
    next = now + 250;
    static const bool can = nativeExists(0xCEA3CA9CBC0E6009ull) && nativeExists(0x60C3ABAF41CD75E1ull) && nativeExists(0x9AFE13AD1B3472EDull) && nativeExists(0xB7253097FB1124C7ull);
    if (!can) return;
    const Ped p = me();
    vinco::sunset::Now n;
    n.may = p.valid() && !ENTITY::IS_ENTITY_DEAD(p) && (host::playing() || host::onlyFilmed()) && !g_wish.clock.stands && !g_wish.clock.likeThePc && vhgs::missionRuns() == 0;
    n.factor = vinco::sunset::kFactors[std::clamp(g_sunsetPick, 0, 3)], n.dawnToo = g_sunriseToo;
    n.minute = CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES();
    n.dusk = GRAPHICS::VINCO_GET_SUNSET_HOUR(), n.dawn = GRAPHICS::_0x60C3ABAF41CD75E1();
    n.pace = CLOCK::GET_MILLISECONDS_PER_GAME_MINUTE();
    const int was = g_sunset.before();
    const bool wasAside = g_sunset.aside();
    const int pace = g_sunset.step(n);
    if (pace) CLOCK::_SET_MILLISECONDS_PER_GAME_MINUTE(pace);
    char b[200];
    if (pace) snprintf(b, sizeof b, "VINCO: longer sunsets: %02d:%02d, a minute takes %d ms now, before %d (sunset %.2f, sunrise %.2f by the game)", n.minute / 60, n.minute % 60, pace, n.pace, n.dusk, n.dawn);
    else if (was && !wasAside && g_sunset.aside()) snprintf(b, sizeof b, "VINCO: longer sunsets: somebody else has set %d ms for a minute, left to him", n.pace);
    else return;
    logLine(b);
}
