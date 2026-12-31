// What mods hang over places of the world with vh.draw_over: drawn on a thread of its own, sixty times a second (world_signs.h says why).
// The scripts' tick hands over what is to be seen and the camera; the thread only draws, calls no native and reads nothing of the game.
// Included by platform_pages.inc after the maths of the route arrows, whose scale of the screen it shares.
namespace vhhung {
using namespace ::vhsigns;
struct Hung { Vector3 at{}; float x = 0, y = 0; std::string part; };  // the place, and where it was on the screen in this tick
struct Picture { std::vector<Hung> places; std::vector<LuaShape> shapes; Lens lens; };
std::vector<Hung> g_hung;  // script thread: of this tick
std::mutex g_lock;         // for the three below
std::shared_ptr<const Picture> g_picture;
EyeTrack g_track;
double g_given = -1;       // when the last picture came
std::atomic<bool> g_run{false}, g_alive{false};

void drawAll(const Picture& p, const Eye& eye) {
    const auto canvas = vhpanels::canvas();
    for (LuaShape s : p.shapes) {
        const Hung& from = p.places[static_cast<size_t>(s.over)];
        float x, y;
        if (!project(eye, p.lens, from.at.x, from.at.y, from.at.z, x, y)) continue;
        s.x += x - from.x, s.y += y - from.y;
        if (s.x < -0.2f || s.x > 1.2f || s.y < -0.2f || s.y > 1.2f) continue;
        if (s.kind == 4) vhplace::draw(canvas, s.text, s.x, s.y, s.w, s.rgba, static_cast<uint32_t>(s.align));
        else if (s.kind == 3) luaMark(s);
        else if (s.kind == 1) vinco::draw::fill({s.x, s.y, s.w, s.h}, s.rgba);
        else if (s.kind == 2) vinco::draw::text(s.text.c_str(), s.x, s.y, s.h, s.rgba, s.align);
    }
}
void layer() {
    const vhmap::ShortWait wait;
    bool shown = false;
    double last = vhmap::seconds();
    while (g_run) {
        const double now = vhmap::seconds();
        std::shared_ptr<const Picture> picture;
        Eye eye;
        {
            std::lock_guard<std::mutex> lock(g_lock);
            if (now - g_given < 0.35 && g_track.at(now - g_track.behind(), eye)) picture = g_picture;
        }
        if (picture && !picture->shapes.empty()) {
            overlayDirectBegin();
            drawAll(*picture, eye);
            overlayDirectEnd();
            shown = true, last = now;
        } else if (shown) {
            overlayDirectBegin(), overlayDirectEnd();  // an empty one takes them away at once
            shown = false;
        }
        if (now - last > 5) break;  // nobody needs it
        wait.ms(8);
    }
    if (shown) overlayDirectBegin(), overlayDirectEnd();
}
DWORD WINAPI layerThread(LPVOID) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&layerThread), &self);
    try {
        layer();
    } catch (const std::exception& e) {
        logLine((std::string("signs over places: stopped: ") + e.what()).c_str());
    }
    g_alive = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
bool usable() { return vinco::has(&VincoHook::directBegin) && vinco::has(&VincoHook::directEnd); }
void shutdown() {
    g_run = false;
    for (int i = 0; i < 40 && g_alive; ++i) Sleep(10);
}
// Script thread, once a tick: SHOW as every drawing of a mod. True: the thread has them, nobody else draws them.
bool hand(bool show) {
    if (!usable() || vharrow3d::g_useGame) return false;
    auto picture = std::make_shared<Picture>();
    if (show)
        for (const LuaShape& s : g_luaShapes)
            if (s.over >= 0) {
                LuaShape t = s;  // the colours and the words of the menu belong to this thread
                t.rgba = s.kind == 1 || s.kind == 2 ? vhtheme::colour(s.rgba) : s.rgba;
                if (s.kind == 2) t.text = vhlang::tr(s.text);
                picture->shapes.push_back(std::move(t));
            }
    static bool before = false;
    const bool any = !picture->shapes.empty();
    if (!any && !std::exchange(before, false)) return true;  // the camera is only asked for when there is something to see
    vharrow3d::Cam cam;
    Eye eye;
    if (any) {
        before = true;
        const Vector3 at = CAM::GET_FINAL_RENDERED_CAM_COORD(), rot = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
        const float k = g_rotUnits == 1 ? 0.0174533f : 1.f;
        eye = {at.x, at.y, at.z, rot.x * k, rot.z * k, CAM::GET_FINAL_RENDERED_CAM_FOV()};
        if (!std::isfinite(eye.x + eye.y + eye.z + eye.pitch + eye.yaw) || !(eye.fov > 5.f && eye.fov < 140.f)) return false;
        const float sp = std::sin(eye.pitch), cp = std::cos(eye.pitch), sy = std::sin(eye.yaw), cy = std::cos(eye.yaw);
        cam.pos = at, cam.f = Vector3{-sy * cp, cy * cp, sp}, cam.r = Vector3{cy, sy, 0.f}, cam.u = Vector3{sy * sp, -cy * sp, cp};
        cam.t = std::tan(eye.fov * 0.5f * 0.0174533f), cam.ok = true;
        if (g_luaArrows.empty()) vharrow3d::calibrate(cam, g_hung[static_cast<size_t>(picture->shapes.front().over)].at);  // else the arrows do it
        picture->places = g_hung;
    }
    picture->lens = {vharrow3d::g_rx, vharrow3d::g_ry};
    {
        std::lock_guard<std::mutex> lock(g_lock);
        const double now = vhmap::seconds();
        if (any) g_track.add(now, eye);
        g_picture = std::move(picture), g_given = now;
    }
    if (any && !g_alive.exchange(true)) {
        g_run = true;
        if (const HANDLE t = CreateThread(nullptr, 0, layerThread, nullptr, 0, nullptr)) CloseHandle(t);
        else return g_alive = false;
    }
    return true;
}
}  // namespace vhhung
