// The menu's names for Fast run and Run indoors. The work is in menu/features/moving.
void runIndoorsRelease() { vinco::moving::leaveIndoors(); }
void tickRun(const Ped& p) {
    const float rate = kRates[std::clamp(g_wish.you.swiftness, 0, static_cast<int>(std::size(kRates)) - 1)];
    vinco::moving::tickOnFoot(p, {g_wish.you.swift, rate, g_runIndoors}, GetTickCount64());
}
