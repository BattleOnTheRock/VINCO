// The menu's names for giving people a gun. The work is in menu/features/people.cpp.
using vinco::people::ArmJob;
std::vector<ArmJob>& g_armJobs = vinco::people::waiting();
void queueArm(const Ped& p, int set, bool quiet = false) { vinco::people::arm(p, set, quiet); }
void tickArm(ULONGLONG now) { vinco::people::tickArming(now); }
void peopleGiveWeapons(const Ped& p) { queueArm(p, g_loadout); }
