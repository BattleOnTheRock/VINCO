// The picture of Lucia and of Jason for the identity card (vh.face_picture, asked for by the user on 2026-12-30). A placeholder, and the card
// says so on it. In testing: nothing of it has been seen in the game yet. Rules in id_pictures_core.h; included by menu.cpp after car_pictures.inc.
//
//   who sets the scene   the mod: camera, light and the plain wall behind you (better-life/parts/licence/portrait.lua)
//   what happens here    only after a press, never by itself: the menu and the phone go away, and when nothing of ours or of the game lies over
//                        the head, that piece of the screen is copied. What is not plain, too dark or moved is thrown away, the old one stays
//   where it lies        only here, in the folder id-pictures beside the menu. No report, no log and no package has it or names a file of it
//                        (tests/id_pictures_private_test.py). Nothing goes into the save
namespace vhface {
// By name, as car_pictures.inc does it: a word of the menu that is written the same would be meant as well.
using vinco::idpic::Is; using vinco::idpic::Look; using vinco::idpic::Piece; using vinco::idpic::fileOf; using vinco::idpic::kHigh; using vinco::idpic::kOver; using vinco::idpic::kWide;
using vinco::idpic::kWord; using vinco::idpic::lookOf; using vinco::idpic::meets; using vinco::idpic::numberIn; using vinco::idpic::pieceOf; using vinco::idpic::still; using vinco::idpic::whoOf; using vinco::idpic::wordOf;
constexpr ULONGLONG kLongest = 15'000, kClear = 900;    // ms: until it is given up; so long nothing may lie over it, the hand with the phone is down then
struct Shot {
    std::thread& thread = *new std::thread;  // never destroyed: the game may end while a picture is written
    std::atomic<bool> busy{false};
    bool wrote = false;                                 // the thread writes these before BUSY ends
    Look look;
};
struct Job {
    int step = 0, who = 0;                              // 0 nothing, 1 it waits, 2 it is copied
    bool test = false, caught = false, moved = false;
    ULONGLONG since = 0, clear = 0;
    uint32_t number = 0;
    Piece piece;
    const char* last = "";
} g_job;
Shot g_shot;
std::string g_why[2];                                   // why there was none the last time
struct Kept { bool read = false; uint32_t number = 0; } g_kept[2][2];  // [test][who]
vhthumbs::PageCache g_pages{createTexture, unloadTexture, 2};
ULONGLONG g_drawnAt = 0;

bool testing() {
#if VINCO_RELEASE_TEST
    return vhrt::running();
#else
    return false;
#endif
}
std::filesystem::path folder() { return menuFile(L"id-pictures"); }
std::filesystem::path pathOf(int who, uint32_t number, bool test) { return vhfolders::inside(folder(), fileOf(who, number, test)); }
uint32_t kept(int who, bool test) {  // the newest one; what lies there besides is of a run that ended in the middle
    Kept& k = g_kept[test][who];
    if (k.read) return k.number;
    std::error_code ec;
    std::vector<uint32_t> lie;
    for (std::filesystem::directory_iterator it(folder(), ec), end; !ec && it != end; it.increment(ec))
        if (const uint32_t n = numberIn(it->path().filename().u8string(), who, test)) lie.push_back(n);
    k.read = !ec || ec == std::errc::no_such_file_or_directory, k.number = 0;
    for (const uint32_t n : lie) k.number = std::max(k.number, n);
    for (const uint32_t n : lie) if (std::error_code one; n != k.number) std::filesystem::remove(pathOf(who, n, test), one);
    return k.number;
}
void said(const char* what) { logLine((std::string("VINCO: identity picture: ") + what).c_str()); }

// ---- what the mods ask ----------------------------------------------------------------------------------------------------
std::string state(int who, std::string* why) {
    if (g_job.step && g_job.who == who) return "busy";
    *why = g_why[who];
    return kept(who, testing()) ? "there" : "none";
}
void done(const char* why) {
    g_why[g_job.who] = why, said(*why ? why : "taken");
    g_job = {};
}
void take(int who, std::string* why) {
    const char* no = nullptr;
    const Ped p = me();
    if (g_job.step == 2) no = "another picture is being taken";  // one that only waits begins anew
    else if (!host::playing() || !p.valid() || ENTITY::IS_ENTITY_DEAD(p)) no = "you do not play";
    else if (transformed() || bodyWho() != who) no = "you play somebody else";
    else if (myVehicle().valid() || !PED::IS_PED_ON_FOOT(p)) no = "you have to stand on your feet";
    else if (vhgs::missionRuns() != 0) no = "a mission";
    if (no) return g_why[who] = *why = no, void();
    g_why[who].clear();
    g_job = {}, g_job.step = 1, g_job.who = who, g_job.test = testing(), g_job.since = GetTickCount64();
}
void remove(int who) {
    const bool test = testing();
    const uint32_t n = kept(who, test);
    g_pages.ReleaseAll(), g_drawnAt = 0;
    g_why[who].clear();
    std::error_code ec;
    if (n) std::filesystem::remove(pathOf(who, n, test), ec), said(ec ? "it could not be deleted" : "deleted");
    g_kept[test][who] = {};
}
bool draw(const std::string& what, float x, float y, float w, float h, float from, float to) {  // for the phone; false: there is none
    const int who = whoOf(std::string_view(what).substr(std::char_traits<char>::length(kWord)));
    const bool test = testing();
    const uint32_t n = who < 0 ? 0 : kept(who, test);
    if (!n) return false;
    const int texture = g_pages.Acquire(utf8Path(pathOf(who, n, test)));
    if (texture < 0) return false;
    g_drawnAt = GetTickCount64();
    const vhthumbs::SourceRect part = vhthumbs::partOf({0, 0, kWide, kHigh - 2}, from, to);  // a copy may come out a line lower
    vinco::draw::image(texture, {x, y, w, h}, {part.x, part.y, part.w, part.h});
    return true;
}

// ---- the copy ---------------------------------------------------------------------------------------------------------------
Piece pieceNow() {  // where the head is in the picture of this moment
    RECT r{};
    const HWND window = GetForegroundWindow();
    if (!window || !GetClientRect(window, &r) || r.right < 1 || r.bottom < 1) return {};
    const Vector3 head = PED::GET_PED_BONE_COORDS(me(), static_cast<int>(joaat("skel_head")), vec(0.f, 0.f, 0.f));
    if (!vinco::finite(head) || (head.x == 0.f && head.y == 0.f)) return {};
    const auto mid = vhgs::screenPlace(vec(head.x, head.y, head.z + kOver)), up = vhgs::screenPlace(vec(head.x, head.y, head.z + kOver + 0.1f)), down = vhgs::screenPlace(vec(head.x, head.y, head.z + kOver - 0.1f));
    if (!mid.seen || !up.seen || !down.seen) return {};
    const float w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
    return pieceOf(mid.x * w, mid.y * h, std::fabs(down.y - up.y) * h / 0.2f, w, h);
}
const char* inTheWay(const Piece& p) {  // nullptr: the head is whole in the picture and nothing lies over it
    if (!gameInFront() || !CAM::IS_SCREEN_FADED_IN()) return "the game is not in front";
    if (g_open) return "the menu";
    if (vhphoneui::g_phone.isOpen() || vhphoneui::onScreen().w > 0.f) return "the phone";
    if (vhscreens::up() || vhpanels::g_notes.current()) return "a window or a question";
    if (p.w <= 0.f) return "your head is not whole in the picture";
    RECT r{};
    GetClientRect(GetForegroundWindow(), &r);
    const float w = static_cast<float>(r.right) / 1920.f, h = static_cast<float>(r.bottom) / 1080.f;  // the displays are reckoned on 1920 x 1080
    for (const auto& d : vhcarpics::displays()) if (d.box.w > 0.f && meets(p, {d.box.x * w, d.box.y * h, d.box.w * w, d.box.h * h})) return "a display lies over your head";
    return nullptr;
}
bool othersShoot() {
#if VINCO_RELEASE_TEST
    if (vhrt::g_shotBusy) return true;
#endif
    return vhcarpics::g_shot.on || vhcarpics::g_shot.busy;
}
bool shoot() {
    Job& j = g_job;
    const HWND window = GetForegroundWindow();
    POINT corner{};
    if (!ClientToScreen(window, &corner)) return false;
    std::error_code ec;
    std::filesystem::create_directories(folder(), ec);
    if (g_shot.thread.joinable()) g_shot.thread.join();
    RECT seen{};  // the window as this thread sees it
    if (!GetClientRect(window, &seen)) return false;
    j.number = kept(j.who, j.test) + 1, j.caught = j.moved = false;
    g_shot.wrote = false, g_shot.look = {}, g_shot.busy = true, vhshot::taken = false;
    try {
        g_shot.thread = std::thread([window, seen, piece = j.piece, path = pathOf(j.who, j.number, j.test)] {
            SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);  // real pixels
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            POINT at{};
            RECT all{};
            if (ClientToScreen(window, &at) && GetClientRect(window, &all)) {
                const Piece real = vinco::idpic::scaled(piece, static_cast<float>(seen.right), static_cast<float>(seen.bottom), static_cast<float>(all.right), static_cast<float>(all.bottom));
                const auto px = [](float v) { return static_cast<LONG>(std::lround(v)); };
                vhshot::Picture p;
                if (vhshot::grab({at.x + px(real.x), at.y + px(real.y), at.x + px(real.x + real.w), at.y + px(real.y + real.h)}, kWide, p) && !p.px.empty()) {
                    g_shot.look = lookOf(p.px.data(), p.w, p.h, p.stride);
                    vinco::idpic::evened(p.px.data(), p.w, p.h, p.stride, g_shot.look);
                    g_shot.wrote = g_shot.look.is == Is::good && vhshot::writeJpeg(p, path);
                }
            }
            if (SUCCEEDED(co)) CoUninitialize();
            g_shot.busy = false;
        });
    } catch (const std::system_error&) {  // Windows gives no thread
        return g_shot.busy = false, false;
    }
    return true;
}
void copied() {
    Job& j = g_job;
    if (!j.caught && (vhshot::taken || !g_shot.busy)) j.caught = true, j.moved = !still(j.piece, pieceNow()) || inTheWay(j.piece);
    if (g_shot.busy) return;
    if (g_shot.thread.joinable()) g_shot.thread.join();
    const Look& l = g_shot.look;
    char b[160];  // numbers only: how light it was, so a wrong limit can be found without the picture
    snprintf(b, sizeof b, "light of the face %.0f, of the ground %.0f and %.0f, how uneven %.0f, how coloured %.0f, the face %.0f", l.face, l.left, l.right, l.rough, l.colour, l.skin);
    said(b);
    std::error_code ec;
    if (!g_shot.wrote || j.moved) {
        std::filesystem::remove(pathOf(j.who, j.number, j.test), ec);
        return done(j.moved ? "you moved, or something came over it" : l.is != Is::good ? wordOf(l.is) : "the file could not be written");
    }
    g_pages.ReleaseAll(), g_drawnAt = 0;
    g_kept[j.test][j.who] = {};
    kept(j.who, j.test);  // the new one counts, the one before goes
    done("");
}
void tick() {
    const ULONGLONG now = GetTickCount64();
    if (g_drawnAt && now - g_drawnAt > 2000) g_pages.ReleaseAll(), g_drawnAt = 0;
    else if (g_drawnAt) g_pages.BeginFrame();
#if VINCO_RELEASE_TEST
    static bool tested = false;
    if (testing()) tested = true;
    else if (std::exchange(tested, false))  // the pictures of the test go with it
        for (int who = 0; who < 2; ++who)
            if (const uint32_t n = kept(who, true)) { std::error_code ec; std::filesystem::remove(pathOf(who, n, true), ec), g_kept[1][who] = {}; }
#endif
    Job& j = g_job;
    if (!j.step) return;
    if (j.step == 2) return copied();
    if (!host::playing() || ENTITY::IS_ENTITY_DEAD(me()) || transformed() || bodyWho() != j.who) return done("you do not play");
    if (now - j.since > kLongest) return done(j.last);
    if (g_open) setMenuOpen(false);
    if (vhphoneui::g_phone.isOpen()) vhphoneui::shut("a picture for the identity card");
    j.piece = pieceNow();
    if (const char* why = inTheWay(j.piece)) return j.last = why, j.clear = 0, void();
    if (!j.clear) j.clear = now;
    if (now - j.clear < kClear) return;
    if (othersShoot() || !shoot()) return j.last = "another picture is being taken", void();
    j.step = 2;
}
void shutdown() {
    if (g_shot.thread.joinable()) g_shot.thread.join();
    if (std::error_code ec; g_job.step == 2) std::filesystem::remove(pathOf(g_job.who, g_job.number, g_job.test), ec);  // nobody has looked at it
    g_job = {};
}
const bool g_forgets = vinco::forgetAtLoad([] { if (g_job.step == 1) g_job = {}; });
}  // namespace vhface
