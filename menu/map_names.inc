// Names on the world map (2026-12-22, in testing): the names of towns, districts, waters and streets on the map of the pause
// menu, which has none. The map is no picture that could be exchanged: the game builds it from drawings while it is open. So
// the names are drawn on top with the map's own matrix (map_camera.h) and lie on it while it is moved, zoomed and turned.
// What is written comes from the names packs in the data folder, mapnames\*.tsv (docs/map-names.md); a changed, new or removed
// file is read again by itself within two seconds.
//
// A thread of its own reads the map and draws: whether the game's scripts, and with them the menu, run on while the map is
// open is not known, and a name that comes a script tick late would swim. It only reads the game, calls no native, and
// exists only while the row (or the release test) wants it. It draws frames of its own, like the launch screen.
// The places of the mods lie on it as well: map_places.inc.
// Included by menu.cpp after game_state.inc.
namespace vhmap {
namespace ml = vhmaplabels;

int g_on = 1, g_what = 0, g_pack = 0;  // the rows: on; everything, places, streets; which pack, 0 all of them
// What the fiber tells the thread, and what the thread tells of itself.
std::atomic<bool> g_want{false}, g_covered{false}, g_running{false}, g_shown{false}, g_broken{false}, g_blank{false};  // blank: the release test measures, nothing of ours on the map
std::atomic<bool> g_named{false};  // the names; without them the thread may still run for the places
std::atomic<int> g_kinds{-1}, g_language{0};
// The names are drawn as the map lay so many ms ago. 40 until 2026-12-29: a film of that day showed them 40 ms behind the map while it was
// moved, so what is read is what stands on the screen.
constexpr int kDelayMs = 0;
std::atomic<int> g_delayMs{kDelayMs};
std::atomic<int> g_frames{0}, g_names{0}, g_layoutUs{0};  // frames handed in, names in the last one, the slowest layout
struct Cross { float x = 0, y = 0; std::string name; };
std::mutex g_lock;  // for the four below
std::string g_only;                    // file name of the one pack to use, empty: all
std::vector<Cross> g_crosses;          // the release test's marks at places it knows
std::vector<std::string> g_files;      // the packs that are there
struct Load { int number = 0, names = 0, bad = 0, files = 0; } g_load;
bool g_probe = false;  // the release test wants the names, whatever the row says

enum Reason { OK, BUILD, HOOK };
std::optional<Reason> g_usable;  // found out once
Reason usable() {  // script thread only
    if (!g_usable) {
        ml::MapCamera cam;
        cam.start(reinterpret_cast<uintptr_t>(getGameBase()));
        if (!vhgs::ready() || !cam.ready()) g_usable = BUILD;
        else g_usable = vinco::has(&VincoHook::directBegin) && vinco::has(&VincoHook::directEnd) && vinco::has(&VincoHook::text) ? OK : HOOK;
    }
    return *g_usable;
}
bool drawable() { return usable() == OK && !g_broken; }  // script thread only
const char* reasonText(Reason r) {
    return r == BUILD  ? "Not available for this version of the game: where the map keeps its view is known for one version only, and this one is different. Nothing is read and nothing is drawn."
           : r == HOOK ? "Not in this version: the names need text that is drawn at an angle."
                       : "";
}

// ---- the packs ------------------------------------------------------------------------------------------------------
// The folder as it is now. SIGN changes with every file that is added, removed or saved.
std::vector<std::filesystem::path> packFiles(std::string& sign) {
    std::vector<std::filesystem::path> found;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dataFolder() / L"mapnames", ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code one;
        if (_wcsicmp(it->path().extension().c_str(), L".tsv") == 0 && it->is_regular_file(one) && it->file_size(one) <= 4000000 && !one) found.push_back(it->path());
    }
    std::sort(found.begin(), found.end());
    if (found.size() > 64) found.resize(64);
    sign.clear();
    for (const auto& f : found) {
        std::error_code one;
        sign += f.filename().u8string() + "|" + std::to_string(std::filesystem::file_size(f, one)) + "|" + std::to_string(std::filesystem::last_write_time(f, one).time_since_epoch().count()) + "\n";
    }
    return found;
}
// Reads the packs if something changed. True: ROWS are new.
bool loadPacks(std::string& have, std::vector<ml::Row>& rows) {
    std::string sign, only;
    const auto files = packFiles(sign);
    {
        std::lock_guard<std::mutex> lock(g_lock);
        only = g_only;
    }
    sign += only;
    if (sign == have) return false;
    std::vector<std::vector<ml::Row>> packs;
    std::vector<std::string> names;
    int bad = 0;
    for (const auto& f : files) {
        const std::string name = f.filename().u8string();
        names.push_back(name);
        if (!only.empty() && only != name) continue;
        std::ifstream in(f, std::ios::binary);
        packs.push_back(ml::readPack(std::string(std::istreambuf_iterator<char>(in), {}), &bad));
    }
    rows = ml::mergePacks(packs);
    have = sign;
    Load load;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        g_files = names;
        g_load = load = {g_load.number + 1, static_cast<int>(rows.size()), bad, static_cast<int>(packs.size())};
    }
    char b[200];
    snprintf(b, sizeof(b), "map: %d names from %d of %zu packs in mapnames, %d lines left out", load.names, load.files, files.size(), load.bad);
    logLine(b);
    return true;
}

// Metres to a pixel of a picture 1080 high at one spot of the ground: how far the map is zoomed out. 0: not to be told.
float metresPerPixel(const ml::View& v, float x, float y) {
    float ax, ay, bx, by, cx, cy;
    const float w = 1080.f * v.w / std::max(1.f, v.h);
    if (!v.project(x, y, w, 1080.f, ax, ay) || !v.project(x + 20.f, y, w, 1080.f, bx, by) || !v.project(x, y + 20.f, w, 1080.f, cx, cy)) return 0;
    const float area = std::fabs((bx - ax) * (cy - ay) - (by - ay) * (cx - ax));
    return area > 0 ? 20.f / std::sqrt(area) : 0;
}

// ---- the thread -----------------------------------------------------------------------------------------------------
double seconds() {  // only differences count; setting the PC's clock does not touch it
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// A few ms and no more: Sleep takes 16 at least, unless the whole computer is told to count faster.
class ShortWait {
public:
    ShortWait() : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS)) {}
    ~ShortWait() { if (timer_) CloseHandle(timer_); }
    ShortWait(const ShortWait&) = delete;
    ShortWait& operator=(const ShortWait&) = delete;
    void ms(int n) const {
        LARGE_INTEGER t;
        t.QuadPart = -10'000LL * n;
        if (!timer_ || !SetWaitableTimer(timer_, &t, 0, nullptr, nullptr, FALSE) || WaitForSingleObject(timer_, 200) != WAIT_OBJECT_0) Sleep(static_cast<DWORD>(n));
    }

private:
    HANDLE timer_;
};
// The size of the game's window; false while another program is in front.
bool windowSize(float& w, float& h) {
    const HWND front = GetForegroundWindow();
    RECT r{};
    if (!front || !gameInFront() || !GetClientRect(front, &r) || r.right < 320 || r.bottom < 200) return false;
    w = static_cast<float>(r.right), h = static_cast<float>(r.bottom);
    return true;
}
float letterWidth(uint32_t c) { return vhlaunchui::advance(c); }
void drawNames(const std::vector<ml::Placed>& names, float w, float h) {
    for (const ml::Placed& p : names) {
        const ml::Look look = ml::lookOf(p.row->kind);
        const auto alpha = static_cast<uint32_t>(std::clamp(p.opacity, 0.f, 1.f) * 255.f + 0.5f);
        vinco::draw::Look letters(p.height / h, look.ink << 8 | alpha);
        letters.around(p.degrees).bold(look.weight);
        if (look.plate) letters.plate(ml::kPlate);
        else letters.rim(ml::kEdge);
        if (look.italic) letters.italic();
        vinco::draw::text(ml::drawnAs(p.text, p.row->kind).c_str(), p.x / w, p.y / h, letters);
    }
}
void drawCrosses(const std::vector<Cross>& crosses, const ml::View& view, float w, float h) {
    for (const Cross& c : crosses) {
        float x, y;
        if (!view.project(c.x, c.y, 1.f, 1.f, x, y) || x < 0 || y < 0 || x > 1 || y > 1) continue;
        const float px = 1.f / w, py = 1.f / h, arm = h / 60.f;
        vinco::draw::fill({x - arm * px, y - py, 2 * arm * px, 2 * py}, 0xFF2D6FFF);
        vinco::draw::fill({x - px, y - arm * py, 2 * px, 2 * arm * py}, 0xFF2D6FFF);
        vinco::draw::text(c.name.c_str(), x, y + arm * 1.5f * py, vinco::draw::Look(0.014f, 0xFF2D6FFF).around().rim(0x000000C0).bold(700));
    }
}
void layer() {
    ml::MapCamera cam;
    cam.start(reinterpret_cast<uintptr_t>(getGameBase()));
    ml::ViewDelay delay;
    std::vector<ml::Row> rows;
    std::vector<Cross> crosses;
    std::vector<ml::Placed> names;
    PlacesLayer places;
    std::string have;
    ml::View drawn;
    float w = 0, h = 0;  // of the window
    double looked = -10, handed = -10;
    int kinds = -1, language = -1;
    bool named = false;
    const ShortWait wait;
    int moves = 0;  // for the log: how often the map was another one while it was moved, and in how much time
    double moving = 0, movedAt = 0;
    const ml::Measure measure = [](const std::string& text, const ml::Row& r) { return ml::widthOf(ml::drawnAs(text, r.kind), r.kind, letterWidth); };
    while (g_want) {
        const double now = seconds();
        bool fresh = false;
        if (now - looked > 2 && g_named) looked = now, fresh = loadPacks(have, rows);
        float nw = w, nh = h;
        const bool front = windowSize(nw, nh);
        fresh = fresh || nw != w || nh != h;
        w = nw, h = nh;
        const ml::Seen seen = front ? cam.now(w, h) : ml::Seen{};
        // Not in a building's plan (another scale), not while the map slides in, not over the menu.
        const bool can = seen.usable && !seen.inside && !seen.opening && !g_covered && !g_blank;
        delay.add(now, can ? seen : ml::Seen{});
        ml::Seen at;
        if (can && delay.at(now - g_delayMs / 1000.0, at)) {
            // Handed in again five times a second also when nothing moves: VINCOHook drops a direct frame nobody renews.
            const bool other = places.changed(), lay = fresh || other || named != g_named || kinds != g_kinds || language != g_language || std::memcmp(&drawn, &at.view, sizeof(drawn)) != 0;
            if (std::memcmp(&drawn, &at.view, sizeof(drawn)) != 0) {
                if (now - movedAt < 0.2) ++moves, moving += now - movedAt;
                movedAt = now;
            }
            if (lay) {
                named = g_named, kinds = g_kinds, language = g_language, drawn = at.view;
                ml::Options opt;
                opt.kinds = static_cast<uint32_t>(kinds);
                opt.language = vhlang::codeOf(language);
                opt.taken = ml::mapPage(w, h), opt.gameWrites = true;
                names = named ? ml::layout(rows, at.view, w, h, opt, measure) : std::vector<ml::Placed>{};
                places.look(at.view, names, w, h);
                g_layoutUs = std::max(g_layoutUs.load(), static_cast<int>((seconds() - now) * 1e6));
            }
            if (places.point(seen, w, h, now) || lay || now - handed > 0.2) {
                handed = now;
                {
                    std::lock_guard<std::mutex> lock(g_lock);
                    crosses = g_crosses;
                }
                overlayDirectBegin();
                drawNames(names, w, h);
                places.draw(w, h);
                drawCrosses(crosses, at.view, w, h);
                overlayDirectEnd();
                g_names = static_cast<int>(names.size()), ++g_frames, g_shown = true;
            }
        } else if (places.away(); g_shown) {
            overlayDirectBegin(), overlayDirectEnd();  // an empty frame takes the names away at once
            g_shown = false, g_names = 0, drawn = {};
            if (moves > 20) {
                char b[160];
                snprintf(b, sizeof(b), "map: while it was moved a new view every %.1f ms, laying out took %.1f ms at most", moving * 1000 / moves, g_layoutUs / 1000.0);
                logLine(b);
            }
            moves = 0, moving = 0;
        }
        wait.ms(seen.open ? 4 : 50);
    }
    places.away();
    if (g_shown) overlayDirectBegin(), overlayDirectEnd(), g_shown = false;
}
DWORD WINAPI layerThread(LPVOID) {
    HMODULE self = nullptr;  // the menu stays loaded until this thread is out of it
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&layerThread), &self);
    try {
        layer();
    } catch (const std::exception& e) {
        logLine((std::string("map: the names stopped: ") + e.what()).c_str());
        g_broken = true, ::vhfault::guard(::vhfault::Guard::mapNames);  // not started again before the next start of the menu
    }
    g_running = false;
    if (self) FreeLibraryAndExitThread(self, 0);
    return 0;
}
void shutdown() {
    g_want = false;
    for (int i = 0; i < 40 && g_running; ++i) Sleep(10);
}

// ---- the rows ---------------------------------------------------------------------------------------------------------
constexpr int kStreets = 1 << ml::STREET | 1 << ml::ROUTE;
std::vector<std::string> packOptions() {
    std::lock_guard<std::mutex> lock(g_lock);
    std::vector<std::string> o{"All of them"};
    o.insert(o.end(), g_files.begin(), g_files.end());
    return o;
}
void choosePack(int i) {
    std::lock_guard<std::mutex> lock(g_lock);
    g_only = i > 0 && i <= static_cast<int>(g_files.size()) ? g_files[static_cast<size_t>(i) - 1] : std::string();
}
void rows() {
    auto& all = g_book.sheets[MISC_P].rows;
    size_t at = all.size();
    for (size_t i = 0; i < all.size(); ++i) {
        if (all[i].oneOf.at == &g_on) return;  // already there
        if (all[i].caption == "Street names") at = i + 1;
    }
    const Reason why = usable();
    const auto row = [why](MenuRow i, const char* text) {
        if (why == OK) return std::move(i).explain(text);
        i.held.locked = true;
        return std::move(i).explain(reasonText(why));
    };
    std::vector<MenuRow> add;
    add.push_back(row(oneOf("Names on the world map", &g_on, {"Off", "On (in testing)"}),
                      "The names of towns, districts, waters, motorways and streets on the map of the pause menu, turned with their streets; the "
                      "closer you zoom, the more. In the language of the menu where a name has one. The map is only read. Not on the plan of a building."));
    add.push_back(row(oneOf("World map: what is named", &g_what, {"Everything", "Places and waters", "Streets and motorways"}), "Which names the world map shows."));
    add.push_back(row(oneOf("World map: names pack", &g_pack, packOptions(), choosePack),
                      "The names come from the files in the folder mapnames beside the menu. All of them: together, a later one over an earlier one. Or one by itself. "
                      "A file you change, add or take away is read again at once. How to make one: docs/map-names.md."));
    MenuRow places = oneOf("Places on the world map", &g_places, {"Off", "Symbols and names", "With our own list", "Symbols with legend"});
    places.held.locked = why != OK;
    add.push_back(std::move(places).explain(why != OK ? reasonText(why) :
        "The shops, services and sights your mods know, each with a symbol on the map of the pause menu. Point at one: a card says its name, what it is and "
        "whether you can walk in. The closer you zoom, the more. The legend at the lower left says what the symbols mean. With our own list, a list of the kinds lies at the left in place of the game's: click a kind to show or hide it, or see one alone. Better Life > Map markers gives them."));
    if (kPlacesGo) {
        std::vector<std::string> kinds{"As the game has it"};
        for (int i = 1; i <= 64; ++i) kinds.push_back(std::to_string(i));
        add.push_back(row(oneOf("Game's map symbols: try a kind", &g_blipKind, std::move(kinds)),
                          "For testers. Switches one kind of the game's own symbols over, and the one before back. Open the map after each and note what is gone or new. The log says how many kinds there are."));
    }
    all.insert(all.begin() + static_cast<std::ptrdiff_t>(std::min(at, all.size())), add.begin(), add.end());
}
void tick() {
    static uint32_t n = 0;
    static int load = 0;
    if (++n % 120 == 1) rows();  // again now and then: the pages may have been built anew
    const bool can = usable() == OK && !g_broken, named = can && (g_on == 1 || g_probe);
    placesTick(can), blipKindsTick();
    const bool on = named || (g_placesForce >= 0 ? g_placesForce : g_placesShow) != 0;
    g_named = named;
    g_covered = static_cast<bool>(::g_open);  // a direct frame lies over the menu: the names make room for it
    g_language = vhlang::current().load();
    g_kinds = g_what == 1 ? ~kStreets : g_what == 2 ? kStreets : -1;
    g_want = on;
    if (on && !g_running.exchange(true)) {
        if (const HANDLE t = CreateThread(nullptr, 0, layerThread, nullptr, 0, nullptr)) CloseHandle(t);
        else g_running = false, g_on = 0;
    }
    Load now;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        now = g_load;
    }
    if (now.number == load) return;
    const bool again = load != 0;
    load = now.number;
    const auto options = packOptions();
    std::string only;
    {
        std::lock_guard<std::mutex> lock(g_lock);
        only = g_only;
    }
    // the chosen pack keeps its place when files come and go; a pack that is gone: all of them again
    const auto it = std::find(options.begin() + 1, options.end(), only);
    g_pack = only.empty() || it == options.end() ? 0 : static_cast<int>(it - options.begin());
    if (!g_pack) choosePack(0);
    for (MenuRow& i : g_book.sheets[MISC_P].rows)
        if (i.oneOf.at == &g_pack) i.oneOf.texts = options;
    char b[160];
    snprintf(b, sizeof(b), "World map: %d names from %d packs, %d lines left out", now.names, now.files, now.bad);
    if (again || now.bad || !now.names) notify(b);
}
}  // namespace vhmap
