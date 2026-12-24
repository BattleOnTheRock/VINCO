// What is left of the old port file's tick: it calls the parts that packages K2, K4, K6 and K9 write anew, by the names they have today,
// keeps the map's fog away, looks up names in the background and watches a game that closes. Each of the packages may take its line out
// when it has a tick of its own.
void buildPortPages() {
    buildItemsPage();
    buildWeaponCustomPage();
}
void tickPorts(int activePage) {
    const ULONGLONG now = GetTickCount64();
    if (host::away() == host::Away::no) vinco::texts::tick(now);  // the game's words first: the lists wait for them. In a studio as well
    vinco::goods::tick(now);
    vinco::carparts::tick(now);
    static unsigned shown = 0;  // the list comes a second after you do, names a little later, all of them anew in another language: the pages follow
    if (const unsigned is = vinco::goods::version(); is != shown) shown = is, vhports::g_itemsDirty = vhports::g_wmDirty = true;
    vhports::wfix::tick();
    vhports::tickFit();
    vinco::ledger::tick();  // books what waits and reads back what was booked
    if (g_fastRegen) regen::tick();
    vinco::tickMapFog(g_hideFog, now);
    vinco::tickQuit();
    if (vhports::g_itemsDirty) {
        vhports::g_itemsDirty = false;
        buildItemsPage();
    }
    // The page of the gun in your hand: looked at every half second while it is open, built anew for another gun or after a job.
    if (activePage != WEAPON_CUSTOM_P || now < vhports::g_wmNextRead) return;
    vhports::g_wmNextRead = now + 500;
    const uint32_t weapon = wsReadWeaponInHand();
    if (weapon == vhports::g_wmWeapon && !vhports::g_wmDirty) return;
    if (weapon != vhports::g_wmWeapon) vhports::g_wmSlot = 0;
    vhports::g_wmWeapon = weapon, vhports::g_wmDirty = false;
    vhports::g_wmGunWhy.clear();
    vhports::g_wmGunOk = weapon && vhports::readGun(weapon, &vhports::g_wmGun, &vhports::g_wmGunWhy);
    buildWeaponCustomPage();
}
