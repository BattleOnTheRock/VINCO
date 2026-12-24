// "Field of view (game camera)": the row's names and what vhFovFilter reads on the camera's thread. The work is in menu/features/viewing.
int g_fovPick = 0;
std::atomic<float> g_fovScale{1.f};
uintptr_t g_fovFinal = 0;
uint32_t g_fovRecent[64] = {};
unsigned g_fovRecentAt = 0;
void fovPicked(int i) {
    if (i <= 0) return;  // tickFov eases back to the game's own
    if (g_wideFov) g_wideFov = 0, fovRelease();  // one wider view at a time
    const vinco::Answer a = vinco::viewing::lensChoose(i, {&vhFovStub, &vhFovReturn, nearPage(), &g_fovScale, &g_fovFinal});
    if (a.ok()) return;
    g_fovPick = 0;
    notify(a.text);
}
void tickFov() { vinco::viewing::lensTick(g_fovPick, {nullptr, nullptr, nullptr, &g_fovScale, nullptr}); }
