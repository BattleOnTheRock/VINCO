// The menu's names for the bodyguards. The work is in menu/features/people.guards.cpp, the switches of the page stay here.
constexpr std::size_t kMaxGuards = vinco::people::guards::kMost;
bool g_guardsStand = true;
int g_guardHealth = 1;
const char* kGuardHealthNames[] = {"Ordinary", "Sturdy", "Hard to kill", "Invincible"};  // the points: features/people.rules.h, kHealth
static_assert(std::size(kGuardHealthNames) == std::size(vinco::people::guards::kHealth));
int g_guardsToHire = 0;  // "Hire security guards" writes how many; the next tick takes them over
bool policePed(const Ped& p) { return vinco::people::isPolice(p); }
void calmFighters(bool policeOnly) { vinco::people::calm(policeOnly); }
void guardHoldGround(const Ped& p) { vinco::people::guards::steady(p); }
void guardApplyHealth(const Ped& p) { vinco::people::guards::applyHealth(p, g_guardHealth); }
vinco::people::guards::Rows guardRows() { return {g_guardsFollow, g_guardsRide, g_guardsDefend, g_guardsStand, g_guardHealth, g_loadout}; }
void guardsChanged() {  // the list the pages, the marks and isGuard look at
    std::vector<Ped> now = vinco::people::guards::all();
    if (now == g_guards) return;
    g_guards = std::move(now);
    g_peopleDirty = true;
}
bool recruitGuard(const Ped& p, bool quiet = false) {
    const vinco::Answer a = vinco::people::guards::hire(p, guardRows());
    if (!quiet) host::tell(a);
    guardsChanged();
    return a.ok();
}
void dismissGuards() {
    g_guardsToHire = 0;
    host::tell(vinco::people::guards::dismissAll());
    guardsChanged();
}
void guardsAttack(const Ped& target) { host::tell(vinco::people::guards::attack(target)); }  // whom, or why not
void tickGuards(const Ped& self, ULONGLONG now) {
    if (g_guardsToHire > 0) vinco::people::guards::orderNew(g_guardsToHire), g_guardsToHire = 0;
    vinco::people::guards::tick(self, guardRows(), now);
    guardsChanged();
}
int guardCountChoice() {
    constexpr int counts[] = {1, 2, 3, 5, 7, 10, 15, 20};
    return counts[std::clamp(g_guardCount, 0, 7)];
}
void recruitNearest() {
    host::tell(vinco::people::guards::hireNearest(guardCountChoice(), kPeopleRadii[std::clamp(g_peopleRadius, 0, 3)], guardRows()));
    guardsChanged();
}
