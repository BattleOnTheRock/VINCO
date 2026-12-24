// The menu's names for the free camera, the ghost and the wide view with a script camera. The work is in menu/features/viewing.
enum { CAM_OFF, CAM_SCRIPT, CAM_YOURSELF };  // the last one: no script camera, you fly yourself
int g_camMode = CAM_OFF;
float degToRot(float d) { return d * vinco::kDegree; }
float wrap180(float a) { return vinco::shortTurn(a); }
void releaseCam(int& cam) { vinco::viewing::endCamera(cam); }
void cameraNames() {  // the rows and the names above say what is on
    namespace view = vinco::viewing;
    g_freecam = view::freeCameraRuns(), g_ghost = view::ghostRuns();
    g_camMode = !g_freecam ? CAM_OFF : view::freeCameraByYou() ? CAM_YOURSELF : CAM_SCRIPT;
}
void fovRelease() { vinco::viewing::wideViewOff(); }
void freecamStart() {
    tellAnswer(vinco::viewing::freeCameraOn(GetTickCount64()));
    cameraNames();
}
void freecamStop(const char* why) {
    vinco::viewing::freeCameraOff(why);
    cameraNames();
}
void ghostSet(bool on) {
    const bool cameraWanted = g_freecam;
    if (on) tellAnswer(vinco::viewing::ghostOn(GetTickCount64()));
    else vinco::viewing::ghostOff();
    if (!on && !cameraWanted) vinco::viewing::freeCameraOff("off");  // the row Freecam went off, and the ghost with it
    cameraNames();
}
void tickCamera() {
    static LARGE_INTEGER last{}, rate{};
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!rate.QuadPart) QueryPerformanceFrequency(&rate), last = now;
    const float seconds = static_cast<float>(static_cast<double>(now.QuadPart - last.QuadPart) / static_cast<double>(rate.QuadPart));  // real time: slow motion does not slow the camera
    last = now;
    if (g_wideFov && vhgs::g_fovPick) vhgs::g_fovPick = 0;  // one wider view at a time, the later choice counts (vhgs::fovPicked does the other way)
    g_wideFov = vinco::viewing::tickCameras({g_freecam, g_ghost, g_wideFov}, GetTickCount64(), seconds).wide;
    cameraNames();
}
