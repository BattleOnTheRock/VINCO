// Control Center UI (menu/vice_ui.h): layout geometry, dashboard focus movement, label handling, hit
// regions and an offline render through the overlay's own paint code with pixel checks. Writes no images.
//   viceuitest.exe
#include "../src/overlay.cpp"

#include "../menu/vice_ui.h"
#include "../menu/mini_ui.h"

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

bool cursorPositionRaw(POINT* point) { return point && GetCursorPos(point) != FALSE; }
BOOL clipCursorRaw(const RECT* rect) { return ClipCursor(rect); }
BOOL setCursorPosRaw(int x, int y) { return SetCursorPos(x, y); }
int gameCursorWish() { return -1; }
int showCursorRaw(BOOL show) { return ShowCursor(show); }
void vhLog(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}
const std::wstring& vhDir() {
    static std::wstring d = L".";
    return d;
}

namespace {

int g_failures = 0;
void expect(bool ok, const char* what) {
    if (!ok) {
        ++g_failures;
        printf("FAIL: %s\n", what);
    }
}

using vhhub::Rect;
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.x + in.w <= out.x + out.w + 0.5f &&
           in.y + in.h <= out.y + out.h + 0.5f;
}
const Rect kScreen{0, 0, vhhub::kRefW, vhhub::kRefH};

struct Hit {
    float x, y, w, h;
    int kind, arg;
};
std::vector<Hit> g_hits;
void record(float x, float y, float w, float h, int kind, int arg) { g_hits.push_back({x, y, w, h, kind, arg}); }
int hitsOf(int kind) {
    int n = 0;
    for (const Hit& h : g_hits) n += h.kind == kind;
    return n;
}

// Hit kinds used by the sample screens.
enum { H_GROUP = 1, H_TAB, H_LOGGER, H_LAUNCHER, H_SEARCH, H_LABS, H_MINI, H_ROW, H_CONTROL, H_OPEN, H_TILE, H_CLOSE, H_BACKDROP,
       H_CATEGORY, H_CARD, H_BUTTON, H_CONFIRM, H_HOME, H_SCROLL };

const std::vector<std::string> kGroups{"HOME", "PLAYER", "GARAGE", "WORLD", "DISCOVERY", "SYSTEM"};
const std::vector<std::vector<std::string>> kTabs{
    {},
    {"Player & Vitals", "Wanted & Police", "Cash & Banking", "Weapons & Loadouts", "Weapon Library"},
    {"Vehicle Condition", "Driving", "Vehicle Hangar"},
    {"Teleport & Places", "Time", "Weather", "World & Traffic", "Story"},
    {"NPCs", "Animals", "Props", "Candidates", "Logger"},
    {"Display", "Settings", "Labs", "Explorer", "Signal Recorder"}};
const std::vector<std::pair<std::string, std::string>> kLongestHints{
    {"CLICK", "Select"}, {"WHEEL", "Scroll"},    {"NUM 8/2", "Move"},    {"NUM 4/6", "Value"},     {"NUM 5", "Apply"},
    {"ESC", "Back"},     {"PGUP/PGDN", "Group"}, {"NUM 7/9", "Page"},   {"NUM *", "Workspaces"}, {"NUM /", "Search"}};

void testLabels() {
    expect(vhui::stripLab("Zero damage  [Lab]") == "Zero damage", "lab suffix stripped for display");
    expect(vhui::stripLab("God mode") == "God mode", "plain label unchanged");
    {  // scroll bar: pointer y -> first visible row -> cursor (lists keep the cursor in the middle)
        const Rect t = vhui::scrollTrack(11);
        expect(vhui::scrollFirstAt(t.y - 50, 11, 23) == 0, "scroll: above the track = top");
        expect(vhui::scrollFirstAt(t.y + t.h + 50, 11, 23) == 12, "scroll: below the track = bottom");
        expect(vhui::scrollFirstAt(t.y + t.h / 2, 11, 23) == 6, "scroll: middle of the track = middle");
        expect(vhui::scrollFirstAt(t.y + t.h, 11, 5) == 0, "scroll: short list does not scroll");
        expect(vhui::cursorForFirst(0, 11, 23) == 5 && vhui::cursorForFirst(12, 11, 23) == 17, "scroll: cursor in the middle");
        expect(vhui::cursorForFirst(30, 11, 23) == 22, "scroll: cursor clamped");
        for (int first = 0; first <= 12; ++first) {
            const int cur = vhui::cursorForFirst(first, 11, 23);
            expect(std::max(0, std::min(cur - 11 / 2, 23 - 11)) == first, "scroll: the list shows the dragged position");
        }
        // Wheel: every notch moves the view one row; at the ends the highlight moves instead.
        expect(vhui::wheelCursor(0, 1, 11, 23) == 6, "wheel: first notch at the top scrolls the view");
        expect(vhui::wheelCursor(10, -2, 11, 23) == 8, "wheel: two notches up scroll two rows");
        expect(vhui::wheelCursor(17, 1, 11, 23) == 18 && vhui::wheelCursor(22, 3, 11, 23) == 22, "wheel: bottom end");
        expect(vhui::wheelCursor(5, -1, 11, 23) == 4 && vhui::wheelCursor(0, -4, 11, 23) == 0, "wheel: top end");
        expect(vhui::wheelCursor(2, 1, 5, 5) == 3 && vhui::wheelCursor(0, 1, 11, 0) == 0, "wheel: short and empty lists");
        int cur = 0, lastFirst = 0, notches = 0;
        while (cur < 22 && notches < 100) {
            cur = vhui::wheelCursor(cur, 1, 11, 23);
            const int first = std::max(0, std::min(cur - 11 / 2, 23 - 11));
            expect(first == lastFirst + 1 || (first == 12 && lastFirst == 12), "wheel: the view moves one row per notch");
            lastFirst = first;
            ++notches;
        }
        expect(cur == 22 && notches == 12 + 5, "wheel: the last row is reached (12 scroll notches + 5 at the end)");
    }
    expect(vhui::stripLab("[Lab]") == "[Lab]", "short label unchanged");
    expect(vhui::upper("Cash & Banking") == "CASH & BANKING", "upper");
    expect(vhui::clip("abcdefghij", 6) == "abc...", "clip adds an ellipsis");
    expect(vhui::clip("abc", 6) == "abc", "short text not clipped");
}

void testHomeMove() {
    using vhui::homeMove;
    const int toggles = vhui::kMetricCount, quick = vhui::kMetricCount + vhui::kToggleCount;
    expect(homeMove(0, 1, 0) == 1 && homeMove(5, 1, 0) == 0, "metric row wraps right");
    expect(homeMove(0, -1, 0) == 5, "metric row wraps left");
    expect(homeMove(0, 0, 1) == toggles, "down from the first card: first toggle");
    expect(homeMove(5, 0, 1) == toggles + 4, "down from the last card: last toggle");
    expect(homeMove(toggles + 4, 0, 1) == quick + 3, "down from the last toggle: last shortcut");
    expect(homeMove(quick, 0, 1) == quick + 4 && homeMove(quick + 4, 0, 1) == quick + 8, "shortcut rows");
    expect(homeMove(quick + 8, 0, 1) == quick + 8, "down stops at the last row");
    expect(homeMove(2, 0, -1) == 2, "up stops at the first row");
    expect(homeMove(99, 0, 0) == vhui::kHomeCount - 1, "out-of-range focus clamps");
    for (int f = 0; f < vhui::kHomeCount; ++f)
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy) {
                const int n = homeMove(f, dx, dy);
                expect(n >= 0 && n < vhui::kHomeCount, "home focus in range");
            }
}

void testGeometry() {
    // Header: logo, launcher, search, logger chip and build label do not overlap.
    const Rect launcher = vhui::launcherButton(), search = vhui::searchField(), logger = vhui::loggerChip();
    expect(launcher.x > vhui::kSidebarW && !launcher.overlaps(search) && !search.overlaps(logger), "header items apart");
    const Rect mini = vhui::miniBarButton();
    expect(search.x + search.w < mini.x && !mini.overlaps(logger) && inside(mini, {0, 0, vhhub::kRefW, vhui::kHeaderH}),
           "header: MINI BAR button between search and logger");
    expect(logger.x + logger.w < 1652 && inside(search, {0, 0, vhhub::kRefW, vhui::kHeaderH}), "header items fit");
    // Sidebar: six groups above the Labs block; Labs block above the footer.
    const Rect labs = vhui::labsBlock();
    for (int i = 0; i < 6; ++i) {
        const Rect g = vhui::groupRect(i);
        expect(g.x + g.w <= vhui::kSidebarW && g.y > vhui::kHeaderH && g.y + g.h < labs.y, "group inside sidebar");
    }
    expect(labs.y + labs.h <= vhui::kFooterY, "labs block above footer");
    // Content: list and inspector side by side, inside the content column, above the footer.
    const Rect list = vhui::listPanel(), insp = vhui::inspectorPanel(), content = vhui::contentPanel();
    expect(!list.overlaps(insp) && inside(list, content) && inside(insp, content), "list and inspector");
    expect(content.y + content.h <= vhui::kFooterY && content.y > vhui::kTabsY + vhui::kTabsH, "panels between tabs and footer");
    for (int i = 0; i < vhui::kRowsVisible; ++i) {
        const Rect r = vhui::rowRect(i);
        expect(inside(r, list) && r.y + r.h <= list.y + list.h - 40, "row inside list, above its footer line");
        for (int kind = 0; kind <= 5; ++kind) expect(inside(vhui::rowControlRect(r, kind, true), r), "control inside row");
        if (i) expect(!r.overlaps(vhui::rowRect(i - 1)), "rows apart");
    }
    // Compact rows of the Logger / Signal Recorder workspaces (~30 px): the control stays inside.
    const Rect compact{300, 300, 900, 30};
    for (int kind = 0; kind <= 5; ++kind) expect(inside(vhui::rowControlRect(compact, kind, true), compact), "compact control");
    // Sub-page tabs of every group fit the content width.
    for (const auto& tabs : kTabs)
        if (!tabs.empty()) {
            const Rect last = vhui::tabRect(tabs, static_cast<int>(tabs.size()) - 1);
            expect(last.x + last.w < vhui::kContentR, "tabs fit");
        }
    // Footer: the longest hint line ends before F4 CLOSE MENU.
    float x = vhui::kContentX;
    for (const auto& h : kLongestHints)
        x += 16.f + static_cast<float>(h.first.size()) * 8.f + 8 + static_cast<float>(h.second.size()) * 7.2f + 24;
    expect(x < vhhub::kRefW - 24 - vhui::textW("CLOSE MENU", 12.5f, true) - 60, "footer hints fit");
    // Dashboard: every card, toggle and shortcut inside the content column, none overlapping.
    for (int i = 0; i < vhui::kHomeCount; ++i) {
        const Rect a = vhui::homeRect(i);
        expect(inside(a, {vhui::kContentX, vhui::kTitleY, vhui::kContentW, vhui::kPanelBottom - vhui::kTitleY}),
               "dashboard tile inside content");
        expect(a.y > vhui::kSubtitleY + 20, "dashboard below the subtitle");
        for (int j = 0; j < i; ++j) expect(!a.overlaps(vhui::homeRect(j)), "dashboard tiles apart");
        expect(!a.overlaps(vhui::activityRect()), "activity panel below the tiles");
    }
    // Quick switch (NUM *): eight tiles inside the window, apart, clear of the close button and the hint line.
    for (int i = 0; i < 8; ++i) {
        const Rect t = vhui::hubTileRect(i);
        expect(inside(t, vhui::kHubWindow) && t.y + t.h < vhui::kHubWindow.y + vhui::kHubWindow.h - 56, "hub tile inside");
        expect(!t.overlaps(vhui::hubCloseButton()), "hub tile clear of close");
        for (int j = 0; j < i; ++j) expect(!t.overlaps(vhui::hubTileRect(j)), "hub tiles apart");
    }
    // Catalog workspace: categories | grid | inspector fill the body; cards and buttons inside.
    const Rect body = vhui::workspaceBody(), cats = vhui::categoryColumn(), grid = vhui::cardGrid(), ci = vhui::catalogInspector();
    expect(inside(body, vhui::kWorkspace) && inside(vhui::kWorkspace, kScreen), "workspace on screen");
    expect(!cats.overlaps(grid) && !grid.overlaps(ci) && !cats.overlaps(ci), "workspace columns apart");
    expect(cats.w + grid.w + ci.w > body.w - 1 && cats.w + grid.w + ci.w < body.w + 1, "workspace columns fill the body");
    for (int i = 0; i < vhui::kCardSlots; ++i) {
        const Rect c = vhui::cardRect(i);
        expect(inside(c, grid) && inside(vhui::cardImageRect(c), c), "card and image inside");
        expect(vhui::cardImageRect(c).y + vhui::cardImageRect(c).h + 54 <= c.y + c.h, "room for title and key");
        for (int j = 0; j < i; ++j) expect(!c.overlaps(vhui::cardRect(j)), "cards apart");
    }
    expect(inside(vhui::catalogImageRect(), ci), "inspector image inside");
    for (int i = 0; i < 3; ++i) {
        expect(inside(vhui::catalogButtonRect(i), ci), "inspector button inside");
        if (i) expect(!vhui::catalogButtonRect(i).overlaps(vhui::catalogButtonRect(i - 1)), "inspector buttons apart");
    }
    const Rect search2 = vhui::workspaceSearch();
    expect(!search2.overlaps(vhui::workspaceClose()) && search2.x > vhui::workspaceBack().x + 400, "workspace title bar");
    // Confirm dialog: buttons inside the card, apart.
    expect(inside(vhui::confirmButton(0), vhui::kConfirmCard) && inside(vhui::confirmButton(1), vhui::kConfirmCard) &&
               !vhui::confirmButton(0).overlaps(vhui::confirmButton(1)),
           "confirm buttons");
    expect(inside(vhui::kConfirmCard, kScreen) && inside(vhui::kHubWindow, kScreen), "modal windows on screen");
}

// ---------------------------------------------------------------- sample screens (SAMPLE DATA)
vhui::FrameView sampleFrame(int group) {
    vhui::FrameView f;
    f.groups = &kGroups;
    f.activeGroup = group;
    f.loggerState = 1;
    f.build = "BUILD 1.0.2.1  \xC2\xB7  VICEHOOK 0.3.4";
    f.labRows = 52;
    f.hints = kLongestHints;
    return f;
}
vhui::HitKinds sampleKinds() {
    vhui::HitKinds k;
    k.group = H_GROUP;
    k.pageTab = H_TAB;
    k.logger = H_LOGGER;
    k.launcher = H_LAUNCHER;
    k.search = H_SEARCH;
    k.labs = H_LABS;
    k.mini = H_MINI;
    return k;
}

void controlCenterScreen() {
    vhui::drawFrame(sampleFrame(1), sampleKinds(), record);
    vhui::PageHeader h;
    h.title = "Player & Vitals";
    h.subtitle = "Health, movement, player state and defensive options.";
    h.tabs = kTabs[1];
    h.tabArgs = {1, 2, 3, 4, 5};
    h.activeTab = 0;
    vhui::drawPageHeader(h, record, H_TAB);
    vhui::drawListPanel("Functions", "SCROLL TO VIEW MORE  \xC2\xB7  SHOWING 1-11 OF 23");
    struct Row {
        const char* label;
        int kind;
        const char* value;
        bool on, lab, confirm;
    } rows[] = {{"Zero damage (all 19 damage types)  [Lab]", 5, "", false, true, false},
                {"God mode", 1, "", true, false, false},
                {"Heal and restore vitals", 3, "", false, false, false},
                {"Run speed", 2, "x1.5", false, false, false},
                {"Deposit to bank  [Lab]", 3, "", false, true, true},
                {"Open single Weapon Library", 4, "", false, false, false},
                {"Relationship now: unknown (Refresh)", 0, "", false, false, false},
                {"No ragdoll", 1, "", false, false, false},
                {"Never wanted", 1, "", false, false, false},
                {"Wanted level to set", 2, "0-5 stars", false, false, false},
                {"Clean player (blood, dirt, wet, sweat)  [Lab]", 5, "", false, true, false}};
    for (int i = 0; i < vhui::kRowsVisible; ++i) {
        vhui::RowView v;
        v.label = vhui::stripLab(rows[i].label);
        v.kind = rows[i].kind;
        v.value = rows[i].value;
        v.on = rows[i].on;
        v.lab = rows[i].lab;
        v.disabled = rows[i].kind == 5;
        v.confirm = v.destructive = rows[i].confirm;
        v.info = i == 6;
        v.selected = i == 1;
        if (v.lab) v.sub = "Experimental feature  \xC2\xB7  locked until Labs is ON";
        const Rect r = vhui::rowRect(i);
        vhui::drawRow(r, v);
        vhhub::hit(record, r, H_ROW, i);
        if (vhui::listRowControlWidth(v.kind) > 0) vhhub::hit(record, vhui::rowControlRect(r, v.kind), H_CONTROL, i);
    }
    vhui::drawScrollBar(0, 11, 23, record, H_SCROLL, 0);
    vhui::InspectorView iv;
    iv.title = "God mode";
    iv.state = "STATUS ON";
    iv.stateColour = vhui::kMint;
    iv.description = "Toggle this option on or off. Its value is applied by the plugin while the feature is active. "
                     "A longer description wraps over several lines inside the inspector card without leaving it.";
    iv.interaction = {"Click the control on the right to apply; click the row to inspect.", "NUM 8/2 move  \xC2\xB7  NUM 5 apply"};
    iv.footer = "PLAYER & VITALS  \xC2\xB7  ROW 2 OF 23";
    iv.lab = true;
    vhui::drawInspector(vhui::inspectorPanel(), iv);
}

// Round 20: a list with section headings (caption + rule, no card, no hit region) between the rows.
void sectionScreen() {
    vhui::drawFrame(sampleFrame(1), sampleKinds(), record);
    vhui::PageHeader h;
    h.title = "Player & Vitals";
    h.subtitle = "Health, movement, player state and defensive options.";
    h.tabs = kTabs[1];
    h.tabArgs = {1, 2, 3, 4, 5};
    vhui::drawPageHeader(h, record, H_TAB);
    vhui::drawListPanel("Functions", "SCROLL TO VIEW MORE  \xC2\xB7  SHOWING 1-11 OF 46");
    struct Row { const char* label; int kind; const char* value; bool on, lab, header; } rows[] = {
        {"Health and protection", 0, "", false, false, true}, {"God mode", 1, "", true, false, false},
        {"Heal and restore vitals", 3, "", false, false, false}, {"Fill body armour now", 3, "", false, true, false},
        {"Infinite body armour", 1, "", false, true, false}, {"No ragdoll", 1, "", false, false, false},
        {"Movement and powers", 0, "", false, false, true}, {"Fast run", 1, "", true, false, false},
        {"Run speed", 2, "x1.50", false, false, false}, {"Super jump", 1, "", false, false, false},
        {"Shockwave now", 3, "", false, true, false}};
    for (int i = 0; i < vhui::kRowsVisible; ++i) {
        vhui::RowView v;
        v.label = rows[i].label;
        v.kind = rows[i].kind;
        v.value = rows[i].value;
        v.on = rows[i].on;
        v.lab = rows[i].lab;
        v.header = rows[i].header;
        v.selected = i == 1;
        const Rect r = vhui::rowRect(i);
        vhui::drawRow(r, v);
        if (v.header) continue;  // as drawItemRow: a heading registers nothing
        vhhub::hit(record, r, H_ROW, i);
        if (vhui::listRowControlWidth(v.kind) > 0) vhhub::hit(record, vhui::rowControlRect(r, v.kind), H_CONTROL, i);
    }
    vhui::drawScrollBar(0, 11, 46, record, H_SCROLL, 0);
    vhui::InspectorView iv;
    iv.title = "God mode";
    iv.state = "STATUS ON";
    iv.stateColour = vhui::kMint;
    iv.description = "Health and protection: the player cannot be hurt while it is ON.";
    vhui::drawInspector(vhui::inspectorPanel(), iv);
}

void dashboardScreen() {
    vhui::FrameView f = sampleFrame(0);
    f.labsOn = true;
    f.labsActive = 3;
    vhui::drawFrame(f, sampleKinds(), record);
    vhui::PageHeader h;
    h.title = "Control Center";
    h.subtitle = "Quick access to live features, tools and recent activity.";
    vhui::drawPageHeader(h, record, H_TAB);
    const vhui::Metric metrics[vhui::kMetricCount] = {
        {"Discovery logger", "ON", "scan #418  \xC2\xB7  0.41 ms", vhui::kGreen},
        {"Labs", "EXPERIMENTAL", "3 active  \xC2\xB7  52 lab rows", vhui::kAmber},
        {"Vehicle", "Unresolved model 0x3D45...", "0x3D45E1E69EC09232", vhui::kBlue},
        {"Libraries", "412 models", "veh 327  npc 61  ani 9  prop 15", vhui::kMint},
        {"Candidates", "4 ready", "17 pending", vhui::kAmber},
        {"Game build", "Scarlett 1.0.2.1", "verified build  \xC2\xB7  ViceHook 0.3.4", vhui::kMuted}};
    for (int i = 0; i < vhui::kMetricCount; ++i) {
        vhui::drawMetric(vhui::metricRect(i), metrics[i], i == 0);
        vhhub::hit(record, vhui::metricRect(i), H_HOME, i);
    }
    const char* toggles[][2] = {{"God mode", "Player"}, {"Never wanted", "Player"}, {"Indestructible", "Current vehicle"},
                                {"Auto repair", "Current vehicle"}, {"Freeze clock", "World time"}};
    vhui::kicker("Quick toggles", vhui::kContentX, 294);
    for (int i = 0; i < vhui::kToggleCount; ++i) {
        vhui::drawToggleTile(vhui::toggleTileRect(i), toggles[i][0], toggles[i][1], i == 0 || i == 2, false);
        vhhub::hit(record, vhui::toggleTileRect(i), H_HOME, vhui::kMetricCount + i);
    }
    const char* quick[][4] = {{"P", "Player & Vitals", "Player", "23"},     {"W", "Wanted & Police", "Player", "10"},
                              {"$", "Cash & Banking", "Player", "7"},       {"A", "Weapons & Loadouts", "Player", "9"},
                              {"V", "Vehicle Condition", "Garage", "12"},   {"D", "Driving", "Garage", "23"},
                              {"T", "Teleport & Places", "World", "31"},    {"TW", "Time & Weather", "World", "6"},
                              {"WT", "World & Traffic", "World", "14"},     {"PN", "People Nearby", "People", "30"},
                              {"DB", "Workspaces", "Discovery", ""},       {"SYS", "Display & System", "System", "8"}};
    vhui::kicker("Quick access", vhui::kContentX, 398);
    for (int i = 0; i < vhui::kQuickCount; ++i) {
        const std::string sub = quick[i][3][0] ? std::string(quick[i][2]) + "  \xC2\xB7  " + quick[i][3] + " functions"
                                               : std::string("6 workspaces");
        vhui::drawQuickTile(vhui::quickTileRect(i), quick[i][0], quick[i][1], sub, false);
        vhhub::hit(record, vhui::quickTileRect(i), H_HOME, vhui::kMetricCount + vhui::kToggleCount + i);
    }
    const std::vector<vhui::ActivityLine> lines{
        {"21:14:09", "Labs: experimental features ON - 52 [Lab] rows unlocked (not verified in game)"},
        {"21:13:58", "Bank: $1,200 -> $2,200 (as expected). Check the phone's bank app, then save."},
        {"21:13:41", "Saved to ViceHook_UserNames.tsv"},
        {"21:13:20", "Library snapshot refreshed"},
        {"21:12:57", "Cash $4,310  \xC2\xB7  Bank $1,200  \xC2\xB7  Stash $0  \xC2\xB7  Total $5,510"},
        {"21:12:30", "Discovery Logger ON"},
        {"21:12:02", "Equipped weapon_pistol_service"}};
    vhui::drawActivity(vhui::activityRect(), lines);
}

void hubScreen() {
    controlCenterScreen();
    const std::vector<vhui::HubTile> tiles{
        {"VH", "Vehicle Hangar",
         "Discovered vehicle models with previews, search and filters. Spawning is experimental and locked by default.",
         "327 vehicle models", 0x48D6F0FF},
        {"DB", "Model Database", "NPC, animal and prop models in one database with categories. The player is never an NPC.",
         "61 NPC  \xC2\xB7  9 animals  \xC2\xB7  15 props", 0xF07AB8FF},
        {"DC", "Discovery Center", "Candidates found by the logger: review them, accept them into a library or reject them.",
         "4 validated  \xC2\xB7  17 pending", vhui::kAmber},
        {"WL", "Weapon Library", "Weapon entries by category. Equip what you own; a single grant is a [Lab] feature.",
         "81 weapons", 0xB6E05AFF},
        {"LG", "Discovery Logger", "Scanner switches, interval, thresholds and the diagnostics of the last scan.", "logger ON",
         vhui::kMint},
        {"SR", "Signal Recorder", "Record native calls, scans, entity and menu events into a rotating log.", "recording OFF",
         vhui::kBlue}};
    vhui::drawWorkspaceHub(tiles, 4, record, H_TILE, H_CLOSE, H_BACKDROP);
}

// Empty preview slot exactly as menu.cpp drawThumbnail draws it without an atlas entry.
void noPreview(const Rect& r) {
    vhhub::R(r, 0x0C121BFF);
    vhhub::R(r.x, r.y, r.w, 1, 0x232C3AFF);
    vhhub::R(r.x, r.y + r.h - 1, r.w, 1, 0x232C3AFF);
    vhhub::TC("NO PREVIEW", r.x + r.w / 2, r.y, r.h, 10.5f, 0x5A6577FF, 1);
}

vhui::WorkspaceKinds sampleWorkspaceKinds() {
    vhui::WorkspaceKinds k;
    k.close = H_CLOSE;
    k.search = H_SEARCH;
    k.launcher = H_LAUNCHER;
    k.backdrop = H_BACKDROP;
    return k;
}

void catalogScreen() {
    controlCenterScreen();
    vhui::WorkspaceView v;
    v.title = "Weapon Library";
    v.subtitle = "Weapon catalogue with categories, inspection and equip.";
    v.search = true;
    v.searchHint = "Search weapons: name or category";
    v.hints = {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"},
               {"NUM 5", "Equip"}};
    vhui::WorkspaceKinds k;
    k.close = H_CLOSE;
    k.search = H_SEARCH;
    k.launcher = H_LAUNCHER;
    k.backdrop = H_BACKDROP;
    vhui::drawWorkspaceFrame(v, k, record);
    // Longest category column: the weapon library (header + All + 14 categories).
    const char* categories[] = {"Assault rifle", "Launcher", "Machine gun", "Melee", "Pistol", "Revolver", "Rifle",
                                "SMG", "Shotgun", "Sniper", "Special", "Sports", "Throwable", "Tool"};
    std::vector<vhui::Category> cats{{"Category", "", 0, 0, false}, {"All weapons", "81", H_CATEGORY, 0, false}};
    for (int i = 0; i < 14; ++i) cats.push_back({categories[i], "", H_CATEGORY, i + 1, i == 4});
    vhui::drawCategories(cats, record);
    const char* weapons[][2] = {{"weapon_pistol_service", "0x1B06D571"}, {"weapon_pistol_compact", "0x5EF9FEC4"},
                                {"weapon_pistol_heavy", "0xD205520E"},   {"weapon_pistol_marksman", "0x83839C4"},
                                {"weapon_pistol_machine", "0xDB1AA450"}, {"weapon_pistol_flare", "0x47757124"}};
    for (int i = 0; i < vhui::kCardSlots; ++i) {
        const Rect r = vhui::cardRect(i);
        if (i >= 6) {
            vhui::drawEmptyCard(r);
            continue;
        }
        vhui::CardView c;
        c.title = weapons[i][0];
        c.sub = std::string(weapons[i][1]) + "  \xC2\xB7  joaat32";
        c.badge = "PISTOL";
        c.selected = i == 0;
        vhui::drawCard(r, c);
        vhui::drawImageStub(vhui::cardImageRect(r), "PIS", vhui::kMint);
        vhui::drawCardBadge(r, c);
        vhhub::hit(record, r, H_CARD, i);
    }
    vhui::CatalogInspectorView iv;
    iv.title = "weapon_pistol_service";
    iv.sub = "Pistol";
    iv.facts = {{"Hash", "0x1B06D571"}, {"Kind", "joaat32 weapon hash"}, {"Entry", "53 of 81"}};
    iv.description = "Equip selects the weapon when you already own it (read with HAS_PED_GOT_WEAPON first).";
    iv.note = "Single-item grant: [Lab] - turn on System > Labs first";
    iv.buttons = {{"EQUIP IF OWNED", vhui::kPrimary, H_BUTTON, 0, true},
                  {"GIVE: LABS OFF", vhui::kLocked, H_BUTTON, 1, false},
                  {"SHOW KEY", vhui::kQuiet, H_BUTTON, 2, true}};
    vhui::drawCatalogInspector(iv, record);
    vhui::drawImageStub(vhui::catalogImageRect(), "PISTOL", vhui::kMint);
}

void modelDbScreen() {
    controlCenterScreen();
    vhui::WorkspaceView v;
    v.title = "Model Database";
    v.subtitle = "Model Database: NPC, animal and prop models found by the logger.";
    v.search = true;
    v.searchHint = "Search models: name, class, traits or key";
    v.hints = {{"CLICK", "Select"}, {"WHEEL", "Scroll"}, {"NUM 4/6/8/2", "Move"}, {"PGUP/PGDN", "Category"},
               {"NUM 5", "Spawn (if enabled)"}, {"NUM 7/9", "Filter"}};
    vhui::drawWorkspaceFrame(v, sampleWorkspaceKinds(), record);
    const std::vector<vhui::Category> cats{{"Model type", "", 0, 0, false},       {"NPCs", "61", H_CATEGORY, 1010, true},
                                           {"Animals", "9", H_CATEGORY, 1016, false}, {"Props", "15", H_CATEGORY, 1011, false},
                                           {"Name filter", "", 0, 0, false},      {"All", "61", H_CATEGORY, 0, true},
                                           {"Named", "", H_CATEGORY, 1, false},   {"Unresolved", "", H_CATEGORY, 2, false}};
    vhui::drawCategories(cats, record);
    const Rect column = vhui::categoryColumn();
    const Rect refresh{column.x + 10, column.y + column.h - 56, column.w - 20, 42};
    vhui::button(refresh, "REFRESH SNAPSHOT", vhui::kOutline, 12);
    const char* names[] = {"Beach vendor, straw hat", "Unresolved model 0x9A2C71E04B5D3F18", "Cop, Vice City PD",
                           "Jogger, red top",        "Unresolved model 0x3D45E1E69EC09232", "Tourist with camera",
                           "Unresolved model 0x11F0CC2A8E6B4D07", "Dock worker",            "Street musician"};
    const char* badges[] = {"USER", "AUTO", "DICT", "USER", "AUTO", "DICT", "PLAYER MODEL", "DICT", "USER"};
    for (int i = 0; i < vhui::kCardSlots; ++i) {
        const Rect r = vhui::cardRect(i);
        vhui::CardView c;
        const int k = i % 9;  // 16 cards (menu redesign), 9 sample models
        c.title = names[k];
        c.sub = "0x3D45E1E69EC09232  \xC2\xB7  pedestrian";
        c.badge = badges[k];
        c.badgeColour = badges[k][0] == 'U' ? vhui::kMint : badges[k][0] == 'D' ? vhui::kBlue : vhui::kAmber;
        c.selected = i == 4;
        vhui::drawCard(r, c);
        noPreview(vhui::cardImageRect(r));
        vhui::drawCardBadge(r, c);
        vhhub::hit(record, r, H_CARD, i);
    }
    vhui::CatalogInspectorView iv;
    iv.title = "Unresolved model 0x3D45E1E69EC09232";
    iv.sub = "NPC / PED  \xC2\xB7  AUTO";
    iv.facts = {{"Model key", "0x3D45E1E69EC09232"}, {"Seen", "14 times"}, {"Class", "-"}, {"Name from", "fallback-hash"}};
    iv.description = "Traits (auto): male, adult, 2 props, walking style 3";
    iv.note = "EXPERIMENTAL \xC2\xB7 LOCKED - turn on Settings > Enable experimental library spawning.";
    iv.buttons = {{"SPAWN LOCKED", vhui::kLocked, H_BUTTON, 0, true},
                  {"NAME / CLASS   (NUM .)", vhui::kOutline, H_BUTTON, 2, true},
                  {"SHOW MODEL KEY", vhui::kQuiet, H_BUTTON, 1, true}};
    vhui::drawCatalogInspector(iv, record);
    noPreview(vhui::catalogImageRect());
}

// Control center card for a page that opens as a workspace (here: Weapon Library in PLAYER).
void previewScreen() {
    vhui::drawFrame(sampleFrame(1), sampleKinds(), record);
    vhui::PageHeader h;
    h.title = "Weapon Library";
    h.subtitle = "Weapon catalogue with categories, inspection and equip.";
    h.tabs = kTabs[1];
    h.tabArgs = {1, 2, 3, 4, 5};
    h.activeTab = 4;
    vhui::drawPageHeader(h, record, H_TAB);
    vhui::drawWorkspacePreview("Weapon Library",
                               "All weapon entries by category, with search and an inspector. Equip works for weapons you "
                               "own; a single grant is a [Lab] feature.",
                               {"81 weapon entries", "14 categories", "EQUIP IF OWNED", "GIVE [LAB] locked (Labs OFF)"},
                               record, H_OPEN, 14);
}

// Global search results for "wanted".
void searchScreen() {
    vhui::FrameView f = sampleFrame(1);
    f.searchText = "wanted";
    f.searchActive = true;
    f.caret = true;
    vhui::drawFrame(f, sampleKinds(), record);
    vhui::PageHeader h;
    h.title = "Search";
    h.subtitle = "6 functions match \"wanted\"";
    vhui::drawPageHeader(h, record, H_TAB);
    vhui::drawListPanel("Results", "SHOWING 1-6 OF 6");
    struct Row {
        const char* path;
        const char* label;
        int kind;
        const char* value;
        bool on;
    } rows[] = {{"Wanted & Police", "Never wanted", 1, "", true},
                {"Wanted & Police", "Clear wanted level", 3, "", false},
                {"Wanted & Police", "Wanted level to set", 2, "0-5 stars", false},
                {"Wanted & Police", "Set wanted level", 3, "", false},
                {"Wanted & Police", "Police dispatch off", 5, "", false},
                {"Player & Vitals", "Open Wanted & Police", 4, "", false}};
    for (int i = 0; i < 6; ++i) {
        vhui::RowView v;
        v.path = rows[i].path;
        v.label = rows[i].label;
        v.kind = rows[i].kind;
        v.value = rows[i].value;
        v.on = rows[i].on;
        v.disabled = v.kind == 5;
        v.lab = v.kind == 5;
        v.selected = i == 0;
        const Rect r = vhui::rowRect(i);
        vhui::drawRow(r, v);
        vhhub::hit(record, r, H_ROW, i);
    }
    vhui::InspectorView iv;
    iv.title = "Never wanted";
    iv.state = "STATUS ON";
    iv.stateColour = vhui::kMint;
    iv.description = "Keeps the wanted level at zero (SET_MAX_WANTED_LEVEL 0) while it is on.";
    iv.interaction = {"Click the control on the right to apply; click the row to inspect.",
                      "NUM 8/2 move  \xC2\xB7  NUM 5 apply  \xC2\xB7  wheel scroll"};
    iv.footer = "WANTED & POLICE  \xC2\xB7  ROW 3 OF 10";
    const Rect panel = vhui::inspectorPanel();
    vhui::drawInspector(panel, iv);
    const Rect go{panel.x + panel.w - 24 - 180, panel.y + panel.h - 64, 180, 40};
    vhui::button(go, "GO TO PAGE  \xE2\x80\xBA", vhui::kOutline, 12.5f);
}

void confirmScreen() {
    controlCenterScreen();
    vhui::ConfirmView v;
    v.title = "Deposit to bank";
    v.question = "Deposit $10,000 into the bank account? This changes the save and cannot be undone from the menu.";
    v.detail = "[Lab] feature: experimental, not verified in game. Details in the inspector.";
    v.destructive = true;
    v.risk = "Bank money stays in the save for good; later story payouts and limits may be off.";
    v.focus = 0;
    vhui::drawConfirm(v, record, H_CONFIRM);
}

bool savePng(IWICImagingFactory* wic, IWICBitmap* target, const std::wstring& path) {
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frm = nullptr;
    const bool ok = SUCCEEDED(wic->CreateStream(&stream)) &&
                    SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
                    SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
                    SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
                    SUCCEEDED(enc->CreateNewFrame(&frm, nullptr)) && SUCCEEDED(frm->Initialize(nullptr)) &&
                    SUCCEEDED(frm->WriteSource(target, nullptr)) && SUCCEEDED(frm->Commit()) && SUCCEEDED(enc->Commit());
    if (frm) frm->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    return ok;
}

// BGRA pixel at reference coordinates (the render target is 1920x1080).
uint32_t pixel(IWICBitmap* bmp, float fx, float fy) {
    WICRect r{static_cast<int>(fx), static_cast<int>(fy), 1, 1};
    IWICBitmapLock* lock = nullptr;
    uint32_t value = 0;
    if (SUCCEEDED(bmp->Lock(&r, WICBitmapLockRead, &lock))) {
        UINT size = 0;
        BYTE* data = nullptr;
        if (SUCCEEDED(lock->GetDataPointer(&size, &data)) && size >= 4) memcpy(&value, data, 4);
        lock->Release();
    }
    return value;
}
bool sameColour(uint32_t bgra, uint32_t rgba) {
    const int b = bgra & 255, g = (bgra >> 8) & 255, r = (bgra >> 16) & 255;
    const int R = rgba >> 24, G = (rgba >> 16) & 255, B = (rgba >> 8) & 255;
    return abs(r - R) < 14 && abs(g - G) < 14 && abs(b - B) < 14;
}

// Mini bar (Settings > Panel style): small, at the left edge, every row and tab clickable, nothing overlaps.
void testMiniBar() {
    const Rect p = vhmini::panel();
    expect(inside(p, kScreen), "mini bar on screen");
    expect(p.x + p.w < vhhub::kRefW * 0.2f && p.w * p.h < vhhub::kRefW * vhhub::kRefH * 0.09f, "mini bar leaves the screen free");
    expect(!vhmini::closeButton().overlaps(vhmini::fullButton()), "mini bar: buttons apart");
    for (int i = 0; i < vhmini::kRows; ++i) {
        expect(inside(vhmini::rowRect(i), p), "mini bar: row inside the panel");
        if (i) expect(!vhmini::rowRect(i).overlaps(vhmini::rowRect(i - 1)), "mini bar: rows apart");
    }
    expect(vhmini::rowRect(vhmini::kRows - 1).y + vhmini::kRowH < p.y + p.h - vhmini::kFootH + 4, "mini bar: hint below the rows");
    for (int i = 0; i < vhmini::kTabs; ++i) expect(inside(vhmini::tabRect(i), p), "mini bar: tab inside the panel");
    vhmini::View v;
    v.tabs = {"Player", "Guns", "Car", "Travel", "World", "Guards"};
    v.rows.resize(vhmini::kRows, {"Teleport to waypoint", "Heavy weapons", 2, false});
    v.hint = "A long description that does not fit on one line of the small panel and is cut after the second line, always.";
    vhmini::Kinds k;
    k.tab = 1, k.row = 2, k.full = 3, k.close = 4, k.backdrop = 5;
    g_hits.clear();
    vhmini::draw(v, k, record);
    expect(hitsOf(1) == vhmini::kTabs && hitsOf(2) == vhmini::kRows && hitsOf(3) == 1 && hitsOf(4) == 1, "mini bar: hit regions");
    expect(!g_hits.empty() && g_hits.front().kind == 5, "mini bar: the panel itself is the lowest hit region");
}

}  // namespace

// Optional argument: a directory to save the rendered screens as PNG (sample data).
int wmain(int argc, wchar_t** argv) {
    testLabels();
    testMiniBar();
    testHomeMove();
    testGeometry();

    const int w = 1920, h = 1080;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dw = nullptr;
    IWICImagingFactory* wic = nullptr;
    IWICBitmap* target = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d)) ||
        FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&dw))) ||
        FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) ||
        FAILED(wic->CreateBitmap(w, h, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &target)) ||
        FAILED(d2d->CreateWicBitmapRenderTarget(
            target, D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                 D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &rt))) {
        printf("FAIL: no Direct2D/WIC\n");
        return 1;
    }
    struct Screen {
        const char* name;
        void (*fn)();
        const wchar_t* file;
    } screens[] = {{"control center", controlCenterScreen, L"01-control-center.png"},
                   {"dashboard", dashboardScreen, L"00-dashboard.png"},
                   {"launcher", hubScreen, L"03-workspace-launcher.png"},
                   {"catalog workspace", catalogScreen, L"05-weapon-library.png"},
                   {"confirm", confirmScreen, L"07-confirm-dialog.png"},
                   {"model database", modelDbScreen, L"04-model-database.png"},
                   {"workspace preview", previewScreen, L"02-workspace-preview.png"},
                   {"search", searchScreen, L"06-global-search.png"}};
    for (const Screen& s : screens) {
        g_hits.clear();
        overlayBeginFrame();
        s.fn();
        // Everything drawn stays on screen (rect edges, text anchors).
        int off = 0;
        for (const Item& it : g_building) {
            if (it.kind == RECT_)
                off += it.x < -0.0005f || it.y < -0.0005f || it.x + it.w > 1.0005f || it.y + it.h > 1.0005f || it.w < 0 || it.h < 0;
            else if (it.kind == TEXT_)
                off += it.x < 0 || it.y < 0 || it.x > 1 || it.y > 1;
        }
        if (off) printf("  %s: %d items off screen\n", s.name, off);
        expect(off == 0, "drawn items on screen");
        for (const Hit& hit : g_hits)
            expect(hit.x >= 0 && hit.y >= 0 && hit.x + hit.w <= 1.0001f && hit.y + hit.h <= 1.0001f, "hit on screen");
        expect(hitsOf(H_GROUP) == 6 && hitsOf(H_LOGGER) == 1 && hitsOf(H_LAUNCHER) >= 1 && hitsOf(H_SEARCH) >= 1 &&
                   hitsOf(H_LABS) == 1 && hitsOf(H_MINI) == 1,
               "chrome hit regions");
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        expect(SUCCEEDED(rt->EndDraw()), "render");
        if (s.fn == controlCenterScreen || s.fn == dashboardScreen)
            expect(sameColour(pixel(target, 1300, 8), vhui::kTop), "opaque header");
        if (s.fn == controlCenterScreen) {
            expect(hitsOf(H_TAB) == 5, "PLAYER group: five sub-page tabs");
            expect(hitsOf(H_ROW) == 11 && hitsOf(H_CONTROL) == 7, "rows and their controls (toggle, choice, action)");
            expect(hitsOf(H_SCROLL) == 1, "scroll bar is clickable");
            for (const Hit& hit : g_hits)
                if (hit.kind == H_SCROLL) {
                    const Rect row = vhui::rowRect(0);
                    expect(hit.x * vhhub::kRefW >= row.x + row.w - 0.01f, "scroll bar hit area right of the rows");
                    expect(hit.x + hit.w <= vhhub::fx(vhui::kContentX + vhui::kListW) + 0.0001f, "scroll bar hit inside panel");
                }
            const Rect g = vhui::groupRect(1);
            expect(sameColour(pixel(target, g.x + 4, g.y + 4), vhui::kMint), "active group filled mint");
            expect(!sameColour(pixel(target, vhui::groupRect(2).x + 4, vhui::groupRect(2).y + 4), vhui::kMint), "other group not filled");
            const Rect tab = vhui::tabRect(kTabs[1], 0);
            expect(sameColour(pixel(target, tab.x + 3, tab.y + 3), vhui::kMint), "active tab filled mint");
            const Rect run = vhui::rowControlRect(vhui::rowRect(2), 3);
            expect(sameColour(pixel(target, run.x + 3, run.y + 3), vhui::kMint), "RUN button mint");
            // Round 21 soft corners: the corner pixel is cut, the top edge after the corner step is filled.
            expect(!sameColour(pixel(target, run.x, run.y), vhui::kMint), "RUN button corner is cut (soft corner)");
            expect(sameColour(pixel(target, run.x + 4, run.y), vhui::kMint), "RUN button top edge filled after the step");
            const Rect danger = vhui::rowControlRect(vhui::rowRect(4), 3);
            expect(sameColour(pixel(target, danger.x + 3, danger.y + 3), vhui::kRed), "destructive RUN button red");
            expect(sameColour(pixel(target, vhui::rowRect(1).x + 1, vhui::rowRect(1).y + 20), vhui::kMint), "selected row bar");
            expect(sameColour(pixel(target, 5, 1070), vhui::kSidebar), "opaque sidebar");
        } else if (s.fn == dashboardScreen) {
            expect(hitsOf(H_TAB) == 0 && hitsOf(H_HOME) == vhui::kHomeCount, "dashboard: no tabs, every tile clickable");
            const Rect f = vhui::metricRect(0), u = vhui::metricRect(1);
            expect(sameColour(pixel(target, f.x - 2, f.y + f.h / 2), vhui::kMint), "focus ring on the focused card");
            expect(!sameColour(pixel(target, u.x - 2, u.y + u.h / 2), vhui::kMint), "no ring on other cards");
        } else if (s.fn == hubScreen) {
            expect(hitsOf(H_TILE) == 6 && hitsOf(H_CLOSE) == 1 && hitsOf(H_BACKDROP) == 1, "launcher hit regions");
            const Rect t = vhui::hubTileRect(4);
            expect(sameColour(pixel(target, t.x - 2, t.y + t.h / 2), vhui::kMint), "launcher focus ring");
        } else if (s.fn == catalogScreen) {
            expect(hitsOf(H_CATEGORY) == 15 && hitsOf(H_CARD) == 6, "categories and filled cards clickable");
            expect(hitsOf(H_BUTTON) == 2, "a non-clickable button registers no hit region");
            int lastCategory = -1;
            for (const Hit& hit : g_hits)
                if (hit.kind == H_CATEGORY) lastCategory = static_cast<int>(&hit - g_hits.data());
            const Hit& lc = g_hits[static_cast<size_t>(lastCategory)];
            const Rect cats = vhui::categoryColumn();
            expect((lc.y + lc.h) * vhhub::kRefH <= cats.y + cats.h - 60, "all 15 categories fit above the refresh button");
            const Rect sel = vhui::cardRect(0);
            expect(sameColour(pixel(target, sel.x + 1, sel.y + sel.h / 2), vhui::kMint), "selected card framed");
        } else if (s.fn == modelDbScreen) {
            expect(hitsOf(H_CATEGORY) == 6 && hitsOf(H_CARD) == vhui::kCardSlots, "model database categories and cards");
        } else if (s.fn == previewScreen) {
            expect(hitsOf(H_OPEN) == 1 && hitsOf(H_TAB) == 5, "preview: OPEN WORKSPACE and the group tabs");
        } else if (s.fn == searchScreen) {
            expect(hitsOf(H_ROW) == 6 && hitsOf(H_TAB) == 0, "search results, no tabs");
        } else {
            std::vector<int> args;
            for (const Hit& hit : g_hits)
                if (hit.kind == H_CONFIRM) args.push_back(hit.arg);
            expect((args == std::vector<int>{-1, 0, 1}), "confirm: backdrop first, then CANCEL and CONFIRM");
            const Rect cancel = vhui::confirmButton(0), ok = vhui::confirmButton(1);
            expect(sameColour(pixel(target, cancel.x - 2, cancel.y + cancel.h / 2), vhui::kMint), "CANCEL focused");
            expect(sameColour(pixel(target, ok.x + 6, ok.y + 6), vhui::kRed), "destructive CONFIRM red");
        }
        if (argc > 1) expect(savePng(wic, target, std::wstring(argv[1]) + L"\\" + s.file), "save png");
    }
    // Panel colour modes: the control center rendered in Light and High contrast. The header must be light (Light) or
    // black (High contrast), the selected-row bar keeps an accent colour, and the row text must stand out from its
    // card (luminance difference), so every page stays readable in each mode.
    auto luma = [](uint32_t bgra) {
        return 0.2126f * ((bgra >> 16) & 255) + 0.7152f * ((bgra >> 8) & 255) + 0.0722f * (bgra & 255);
    };
    const struct { int mode; const wchar_t* file; } modes[] = {{vhtheme::LIGHT, L"08-control-center-light.png"},
                                                               {vhtheme::HIGH_CONTRAST, L"09-control-center-contrast.png"}};
    for (const auto& m : modes) {
        vhtheme::mode() = m.mode;
        g_hits.clear();
        overlayBeginFrame();
        controlCenterScreen();
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        expect(SUCCEEDED(rt->EndDraw()), "render (colour mode)");
        const float header = luma(pixel(target, 1300, 8));
        expect(m.mode == vhtheme::LIGHT ? header > 200.f : header < 20.f, "header follows the colour mode");
        expect(sameColour(pixel(target, 1300, 8), vhtheme::colour(vhui::kTop)), "header colour is the mapped palette colour");
        expect(sameColour(pixel(target, vhui::rowRect(1).x + 1, vhui::rowRect(1).y + 20), vhtheme::colour(vhui::kMint)),
               "selected row bar in the mode's accent");
        const uint32_t text = vhtheme::colour(vhui::kText), card = vhtheme::colour(vhui::kCard);
        const float tl = 0.2126f * (text >> 24) + 0.7152f * ((text >> 16) & 255) + 0.0722f * ((text >> 8) & 255);
        const float cl = 0.2126f * (card >> 24) + 0.7152f * ((card >> 16) & 255) + 0.0722f * ((card >> 8) & 255);
        expect(std::fabs(tl - cl) > 150.f, "row text stands out from its card");
        if (argc > 1) expect(savePng(wic, target, std::wstring(argv[1]) + L"\\" + m.file), "save png (colour mode)");
    }
    vhtheme::mode() = vhtheme::DARK;
    {  // section headings
        g_hits.clear();
        overlayBeginFrame();
        sectionScreen();
        expect(hitsOf(H_ROW) == 9 && hitsOf(H_CONTROL) == 9, "section headings register no hit region");
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        expect(SUCCEEDED(rt->EndDraw()), "render (sections)");
        const Rect head = vhui::rowRect(0), row = vhui::rowRect(1);
        expect(sameColour(pixel(target, head.x + head.w / 2, head.y + 6), vhui::kCard), "a heading has no row card");
        expect(!sameColour(pixel(target, row.x + row.w / 2, row.y + 6), vhui::kCard), "a normal row keeps its card");
        if (argc > 1) expect(savePng(wic, target, std::wstring(argv[1]) + L"\\10-control-center-sections.png"), "save png (sections)");
    }
    if (g_failures) {
        printf("viceuitest FAIL (%d)\n", g_failures);
        return 1;
    }
    printf("viceuitest PASS: labels, dashboard focus, layout geometry, hit regions, rendered control center, dashboard, "
           "launcher, catalog workspace, confirm dialog, light and high-contrast colour modes, section headings, soft corners\n");
    return 0;
}
