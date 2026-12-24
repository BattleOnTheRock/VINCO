// Fitting a part, and what the page "Customize Weapon" remembers. The job itself: menu/features/gunsmith.h.
int g_wmSlot = 0, g_wmClick = 0;     // the choices of the page
bool g_wmDirty = false;              // build it anew
uint32_t g_wmWeapon = 0;             // the weapon it shows
ULONGLONG g_wmNextRead = 0;
Gun g_wmGun;
bool g_wmGunOk = false;
std::string g_wmGunWhy;
struct {
    struct {
        operator int() const { return static_cast<int>(vinco::gunsmith::state()); }  // 0: no part is under way
    } stage;
} g_fit;
void startFit(uint32_t part, uint32_t slot, const std::string& name, bool takeOff) { tellAnswer(vinco::gunsmith::fit(part, slot, name, takeOff)); }
void tickPages(ULONGLONG now);  // K4.pages.inc
void tickFit() {
    const ULONGLONG now = GetTickCount64();
    const bool was = vinco::gunsmith::busy();
    vinco::gunsmith::tick(now);
    if (was) g_wmNextRead = now + 500;  // the gun is out of your hand for a moment at the end: the page does not look then
    if (was && !vinco::gunsmith::busy()) g_wmDirty = true;
    tickPages(now);
}
