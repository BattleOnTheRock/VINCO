// The row "No key needed": the locks of every vehicle the menu makes.
bool g_noKeySpawned = true;
void noKeyWatch(const Vehicle& v) { if (g_noKeySpawned) vinco::fleet::keepOpen(v, GetTickCount64()); }
void noKeyTick() { vinco::fleet::tickOpen(GetTickCount64()); }
