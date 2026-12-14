// Hub menu chrome (menu/hub_ui.h): navigation invariants, layout geometry, text
// wrapping, hit regions, and an offline render through the overlay's own paint
// code with pixel checks. Optional argument: a directory to save preview PNGs.
//   hubtest.exe [output directory]
#include "../src/overlay.cpp"

#include "../menu/hub_ui.h"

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

// Same grouping as menu.cpp (page ids are arbitrary here; 20 pages, 6 groups).
vhhub::Groups sampleGroups() {
    return {{"HOME", "PLAYER", "GARAGE", "DISCOVERY", "WORLD", "SYSTEM"},
            {{0}, {1, 2, 14}, {3, 9}, {10, 16, 11, 17, 12}, {4, 5, 6, 7, 8}, {13, 15, 18, 19}},
            {0, 0, 0, 0, 0, 0}};
}
std::vector<std::string> sampleLabels(int group) {
    const std::vector<std::vector<std::string>> labels{{"Home"},
                                                       {"Player", "Loadouts", "Weapon Library"},
                                                       {"Controls", "Hangar"},
                                                       {"NPCs", "Animals", "Props", "Candidates", "Logger"},
                                                       {"Teleport", "Time", "Weather", "World", "Misc"},
                                                       {"Cash", "Settings", "Labs", "Signals"}};
    return labels[static_cast<size_t>(group)];
}

void testNavigation() {
    using vhhub::gridMove;
    // 5 x 3 grid: horizontal wraps inside the row, vertical stops at the edges.
    expect(gridMove(0, 15, 5, 1, 0) == 1, "grid right");
    expect(gridMove(4, 15, 5, 1, 0) == 0, "grid right wraps inside row");
    expect(gridMove(5, 15, 5, -1, 0) == 9, "grid left wraps inside row");
    expect(gridMove(2, 15, 5, 0, 1) == 7, "grid down");
    expect(gridMove(12, 15, 5, 0, 1) == 12, "grid down stops at last row");
    expect(gridMove(2, 15, 5, 0, -1) == 2, "grid up stops at first row");
    expect(gridMove(99, 15, 5, 0, 0) == 14, "grid clamps out-of-range cursor");
    expect(gridMove(3, 0, 5, 1, 0) == 0, "empty grid");
    // Short last row (7 cells, 5 columns): down from col 3 lands on the last cell.
    expect(gridMove(3, 7, 5, 0, 1) == 6, "short last row");
    expect(gridMove(6, 7, 5, 1, 0) == 5, "short row wraps by its own length");
    // Every reachable cursor stays in range.
    for (int c = 0; c < 15; ++c)
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy) {
                const int n = gridMove(c, 15, 5, dx, dy);
                expect(n >= 0 && n < 15, "grid result in range");
            }

    vhhub::Groups g = sampleGroups();
    std::vector<int> seen(20, 0);
    for (const auto& list : g.pages)
        for (int p : list) seen[static_cast<size_t>(p)]++;
    for (int count : seen) expect(count == 1, "each page in exactly one group");
    expect(g.groupOf(17) == 3 && g.indexInGroup(3, 17) == 3, "groupOf / indexInGroup");
    expect(g.stepGroup(0, 1) == 1, "PgDn from Home opens the first PLAYER page");
    expect(g.stepGroup(0, -1) == 13, "PgUp from Home wraps to SYSTEM");
    expect(g.stepPage(12, 1) == 10, "RT on the last page wraps to the first");
    expect(g.stepPage(10, -1) == 12, "NUM 7 on the first page wraps to the last");
    expect(g.stepPage(0, 1) == 0, "single-page group stays");
    g.remember(17);  // Candidates
    expect(g.stepGroup(3, 1) == 17, "group reopens on its last used page");
    expect(g.pageOfGroup(3) == 17 && g.pageOfGroup(-3) == 17, "pageOfGroup wraps the index");
    expect(g.stepGroup(9, 1) == 17, "PgUp/PgDn keeps the remembered page");
    expect(g.stepPage(15, 1) == 18 && g.stepPage(18, 1) == 19 && g.stepPage(19, 1) == 13,
           "Labs and Signals close the SYSTEM group");
}

void testWrap() {
    const std::string text =
        "Toggle this option on or off. Its value is applied by the plugin while the feature is active, "
        "key 0x3D45E1E69EC09232ABCDEF0123456789 is split.";
    const auto lines = vhhub::wrapText(text, 24, 9);
    expect(!lines.empty() && lines.size() <= 9, "wrap line count");
    for (const auto& line : lines) expect(line.size() <= 24, "wrapped line fits");
    std::string joined;
    for (const auto& line : lines) joined += line;
    expect(joined.find("Toggle") == 0 && joined.find("split.") != std::string::npos, "wrap keeps all text");
    const auto clipped = vhhub::wrapText(text, 24, 2);
    expect(clipped.size() == 2 && clipped.back().size() >= 3 &&
               clipped.back().compare(clipped.back().size() - 3, 3, "...") == 0,
           "clipped wrap ends with ellipsis");
    expect(vhhub::wrapText("", 10, 3).empty(), "empty wrap");
}

void testGeometry() {
    using vhhub::Rect;
    const Rect content = vhhub::contentFull(), body = vhhub::contentWithRail(), rail = vhhub::rail();
    expect(!body.overlaps(rail), "rail does not overlap the page body");
    expect(body.x >= vhhub::kMargin && rail.x + rail.w <= vhhub::kRefW - vhhub::kMargin + 0.5f, "body and rail in margins");
    expect(content.y > vhhub::kPageTabY + vhhub::kPageTabH && content.y + content.h < vhhub::kFooterY - 4,
           "content between tabs and footer");
    // Group tabs: inside the screen, clear of the logo and the logger chip, PgUp/PgDn caps included.
    const Rect first = vhhub::groupTabRect(0, 6), last = vhhub::groupTabRect(5, 6);
    const Rect logo{vhhub::kMargin, 20, 200, 60}, logger{vhhub::kRefW - vhhub::kMargin - 150, 36, 150, 30};
    const Rect lb{first.x - 56, 36, 44, 30}, rb{last.x + last.w + 12, 36, 44, 30};
    for (const Rect& r : {first, last, lb, rb}) {
        expect(!r.overlaps(logo), "group tabs clear of logo");
        expect(!r.overlaps(logger), "group tabs clear of logger chip");
    }
    // Page tabs of every group fit left of the page hint (estimated 300 px).
    for (int g = 0; g < 6; ++g) {
        const auto labels = sampleLabels(g);
        const Rect lastTab = vhhub::pageTabRect(labels, static_cast<int>(labels.size()) - 1);
        expect(lastTab.x + lastTab.w < vhhub::kRefW - vhhub::kMargin - 300, "page tabs fit");
    }
    // Home: strip and 15 tiles inside the content area, no two overlapping.
    const Rect strip = vhhub::homeStripRect();
    for (int i = 0; i < 15; ++i) {
        const Rect t = vhhub::homeTileRect(i);
        expect(t.x >= content.x && t.y >= content.y && t.x + t.w <= content.x + content.w + 0.5f &&
                   t.y + t.h <= content.y + content.h + 0.5f,
               "tile inside content");
        expect(!t.overlaps(strip), "tile clear of strip");
        expect(t.w > 300 && t.h > 200, "tile large enough to click");
        for (int j = i + 1; j < 15; ++j) expect(!t.overlaps(vhhub::homeTileRect(j)), "tiles do not overlap");
    }
}

struct Hit {
    float x, y, w, h;
    int kind, arg;
};
std::vector<Hit> g_hits;
void record(float x, float y, float w, float h, int kind, int arg) { g_hits.push_back({x, y, w, h, kind, arg}); }

vhhub::ChromeState chromeFor(const vhhub::Groups& groups, int page) {
    vhhub::ChromeState s;
    s.groups = &groups;
    s.activePage = page;
    s.pageLabels = sampleLabels(groups.groupOf(page));
    s.loggerState = 2;
    s.version = "VICEHOOK 0.3.4 / DISCOVERY 0.3.5 / HUB";
    return s;
}
const vhhub::HitKinds kKinds{1, 2, 3};

// Sample screens (SAMPLE DATA) composed only from hub_ui.h, as menu.cpp does.
void backdrop() {
    for (int y = 0; y < 1080; y += 8) {
        const uint32_t v = static_cast<uint32_t>(40 + y * 60 / 1080);
        vhhub::R(0, static_cast<float>(y), 1920, 8, (v << 24) | (static_cast<uint32_t>(30) << 16) | (90u << 8) | 0xFF);
    }
}
constexpr int kFocus = 7;
void homeScreen(const vhhub::Groups& groups) {
    backdrop();
    vhhub::drawChrome(chromeFor(groups, 0), kKinds, record);
    vhhub::drawStatStrip(vhhub::homeStripRect(), "DISCOVERY PIPELINE",
                         {{"pending candidates", "12", vhhub::kText}, {"validated, ready", "4", vhhub::kAmber},
                          {"in libraries", "214", vhhub::kText}, {"with a name", "37", vhhub::kGreen}},
                         "Logger ON  \xC2\xB7  scan #418  \xC2\xB7  0.41 ms  \xC2\xB7  every 5 sec", vhhub::kGreen);
    const char* lib[] = {"VEHICLES", "NPCS", "ANIMALS", "PROPS", "CANDIDATES"};
    const char* libValue[] = {"58", "131", "9", "16", "4"};
    const uint32_t accent[] = {0x48D6F0FF, 0xF07AB8FF, 0xB6E05AFF, vhhub::kAmber, vhhub::kAmber};
    const char* open[] = {"Player", "Weapons", "Teleport", "World"};
    const char* tog[] = {"God mode", "Never wanted", "Indestructible", "Auto repair", "Freeze clock"};
    const char* area[] = {"Player", "Player", "Current vehicle", "Current vehicle", "World time"};
    for (int i = 0; i < 15; ++i) {
        vhhub::HomeTile t;
        const int row = i / 5, col = i % 5;
        if (row == 0) {
            t.title = lib[col];
            t.value = libValue[col];
            t.sub = col == 4 ? "validated, ready to import" : "discovered models";
            t.accent = accent[col];
            if (col == 4) t.subColour = vhhub::kAmber;
        } else if (row == 1 && col == 0) {
            t.kind = vhhub::TileKind::Logger;
            t.title = "Discovery Logger";
            t.sub = "Scanning nearby entities";
            t.on = true;
        } else if (row == 1) {
            t.title = "OPEN";
            t.value = open[col - 1];
            t.sub = "14 options";
        } else {
            t.kind = vhhub::TileKind::Toggle;
            t.title = tog[col];
            t.sub = area[col];
            t.on = col == 0 || col == 3;
        }
        vhhub::drawHomeTile(vhhub::homeTileRect(i), t, i == kFocus);
        vhhub::hit(record, vhhub::homeTileRect(i), 4, i);
    }
}
void playerScreen(const vhhub::Groups& groups) {
    backdrop();
    vhhub::drawChrome(chromeFor(groups, 1), kKinds, record);
    const vhhub::Rect body = vhhub::contentWithRail(), rail = vhhub::rail();
    vhhub::R(body, vhhub::kCard);
    vhhub::T("Player", body.x + 23, body.y + 13, 22.7f, vhhub::kText);
    const float listW = std::floor((body.w - 38) * 0.56f), x = body.x + 19, y = body.y + 56;
    struct Row {
        const char* label;
        int kind;
        const char* value;
        bool on, disabled;
    } rows[] = {{"God mode", 1, "", true, false},
                {"Heal and restore vitals", 3, "", false, false},
                {"Never wanted", 1, "", false, false},
                {"Set wanted level", 2, "0 stars", false, false},
                {"Super jump", 1, "", true, false},
                {"Run speed", 2, "x1.5", false, false},
                {"No ragdoll", 1, "", false, false},
                {"Armour", 5, "", false, true},
                {"Loadouts", 4, "", false, false}};
    for (int i = 0; i < 9; ++i)
        vhhub::drawListRow({x, y + i * 54.f, listW, 48}, rows[i].label, rows[i].kind, rows[i].value, rows[i].on, i == 3,
                           rows[i].disabled);
    vhhub::drawDetailsCard({x + listW + 16, y, body.w - 38 - listW - 16, body.h - 64}, "DETAILS  \xC2\xB7  Player",
                           "Set wanted level", "0 stars", vhhub::kText,
                           "Use left/right to change the value. The selected value is shown on the right of this row. "
                           "Never wanted keeps the level at zero while it is on.",
                           {"Click left/right half / NUM 4 6   change value", "Click / NUM 5   select", "4 / 9"});
    vhhub::R(rail, 0x18202DF2);
    vhhub::T("LIVE STATUS", rail.x + 30, rail.y + 19, 17, vhhub::kMint);
}

// Labs (SAMPLE STATE: master ON, calm bystanders ON); the three roadmap rows stay locked.
void labsScreen(const vhhub::Groups& groups) {
    backdrop();
    vhhub::drawChrome(chromeFor(groups, 18), kKinds, record);
    const vhhub::Rect body = vhhub::contentWithRail(), rail = vhhub::rail();
    vhhub::R(body, vhhub::kCard);
    vhhub::T("Labs", body.x + 23, body.y + 13, 22.7f, vhhub::kText);
    const float listW = std::floor((body.w - 38) * 0.56f), x = body.x + 19, y = body.y + 56;
    struct Row {
        const char* label;
        int kind;
        const char* value;
        bool on, disabled;
    } rows[] = {{"Experimental features", 1, "", true, false},
                {"Revive player (only when dead)", 3, "", false, false},
                {"Clean player (blood, dirt, wet, sweat)", 3, "", false, false},
                {"Calm bystanders (no shocking events)", 1, "", true, false},
                {"Reinforced vehicle", 1, "", false, false},
                {"Vehicle survives heavy explosions", 1, "", false, false},
                {"No homing-missile lock-on", 1, "", false, false},
                {"Lightning flash", 3, "", false, false},
                {"Teleport distance", 2, "25 m", false, false},
                {"Teleport forward onto the ground", 3, "", false, false},
                {"Research: friendly factions, reveal map, damage proofs", 5, "", false, true},
                {"Research: unlimited focus, freecam, bodyguards, tuning", 5, "", false, true},
                {"Blocked: armour, cutscene skip, clothing, bank balance", 5, "", false, true}};
    constexpr int kRows = static_cast<int>(sizeof(rows) / sizeof(rows[0]));
    expect(y + kRows * 54.f <= body.y + body.h, "all Labs rows fit the card");
    for (int i = 0; i < kRows; ++i)
        vhhub::drawListRow({x, y + i * 54.f, listW, 48}, rows[i].label, rows[i].kind, rows[i].value, rows[i].on, i == 0,
                           rows[i].disabled);
    vhhub::drawDetailsCard({x + listW + 16, y, body.w - 38 - listW - 16, body.h - 64}, "DETAILS  \xC2\xB7  Labs",
                           "Experimental features", "ON", vhhub::kGreen,
                           "Master switch, OFF at every start. While OFF no Labs native is called. Turning it OFF also "
                           "puts back the vehicle settings Labs changed. All Labs natives are only corroborated (the "
                           "name matches the code in build 1794606036), none is verified in game yet.",
                           {"Click / NUM 5   toggle", "1 / 13"});
    vhhub::R(rail, 0x18202DF2);
    vhhub::T("LIVE STATUS", rail.x + 30, rail.y + 19, 17, vhhub::kMint);
}

// Signals (SAMPLE DATA: recording ON, a SET_PED_* trace and a few events).
void signalsScreen(const vhhub::Groups& groups) {
    backdrop();
    vhhub::drawChrome(chromeFor(groups, 19), kKinds, record);
    const vhhub::Rect body = vhhub::contentWithRail(), rail = vhhub::rail();
    vhhub::R(body, vhhub::kCard);
    vhhub::T("Signal Recorder", body.x + 23, body.y + 13, 22.7f, vhhub::kText);
    const float x = body.x + 19, y = body.y + 56, w = body.w - 38;
    struct Row {
        const char* label;
        int kind;
        const char* value;
        bool on;
    } rows[] = {{"Recording", 1, "", true},
                {"Source: native tracer", 1, "", true},
                {"Source: discovery scans", 1, "", true},
                {"Source: entity events", 1, "", true},
                {"Source: menu actions", 1, "", true},
                {"Source: faults and rejects", 1, "", true},
                {"Trace target", 2, "SET_PED_*", false}};
    for (int i = 0; i < 7; ++i)
        vhhub::drawListRow({x, y + i * 40.f, w, 36}, rows[i].label, rows[i].kind, rows[i].value, rows[i].on, i == 0, false);
    const vhhub::Rect live{x + 10, y + 7 * 40.f + 10, w - 20, body.y + body.h - (y + 7 * 40.f + 10) - 10};
    expect(live.h > 300, "room for the live view");
    vhhub::R(live, 0x18202DF2);
    vhhub::T("LIVE  |  RECORDING  |  recorded 214  written 210  dropped 0  |  log 31.4 KB  rotations 0", live.x + 16, live.y + 10, 13,
             vhhub::kGreen);
    vhhub::T("Tracer: tracing 41 natives into ViceTrace.log  |  target: SET_PED_*  |  sources: NATIVE, SCAN, ENTITY, MENU, FAULT",
             live.x + 16, live.y + 34, 12, vhhub::kMuted);
    struct Line {
        const char* stamp;
        const char* tag;
        uint32_t colour;
        const char* text;
    } lines[] = {
        {"21:14:02.118", "REC", vhhub::kAmber, "recording ON (sources: NATIVE, SCAN, ENTITY, MENU, FAULT)"},
        {"21:14:03.501", "MENU", vhhub::kMuted, "Signal Recorder > Start native trace"},
        {"21:14:03.502", "NATIVE", 0x48D6F0FF, "trace SET_PED_*: tracing 41 natives (+41) into ViceTrace.log"},
        {"21:14:03.890", "NATIVE", 0x48D6F0FF, "thread 12  SET_PED_MOVE_RATE_OVERRIDE(e:0x1A2B..., 1.000000)"},
        {"21:14:05.004", "SCAN", vhhub::kMint, "scan #418 0.41 ms | peds decoded 9 npc 7 animal 1 -> OK | vehicles decoded 6 -> OK"},
        {"21:14:05.004", "ENTITY", 0xB6E05AFF, "scan #418: 16 references in range (+3 entered, -1 left)"},
        {"21:14:05.004", "ENTITY", 0xB6E05AFF, "new vehicle model 0x3D45E1E69EC09232 via nearby-vehicles"},
        {"21:14:06.220", "FAULT", 0xFF6B6BFF, "rejected aimed reference 0000000000000000:0000000000000001 (reason 2)"},
    };
    float ly = live.y + 64;
    for (const Line& l : lines) {
        vhhub::T(l.stamp, live.x + 16, ly, 11.5f, vhhub::kDimText);
        vhhub::T(l.tag, live.x + 130, ly, 11.5f, l.colour);
        vhhub::T(l.text, live.x + 200, ly, 11.5f, vhhub::kText);
        ly += 19;
    }
    expect(ly < live.y + live.h, "sample lines fit the live view");
    vhhub::R(rail, 0x18202DF2);
    vhhub::T("LIVE STATUS", rail.x + 30, rail.y + 19, 17, vhhub::kMint);
}

void dialogScreen(const vhhub::Groups& groups) {
    backdrop();
    vhhub::drawChrome(chromeFor(groups, 9), kKinds, record);
    const vhhub::Rect body = vhhub::contentWithRail();
    vhhub::R(body, vhhub::kCard);
    vhhub::T("Vehicle Hangar", body.x + 23, body.y + 13, 22.7f, vhhub::kText);
    vhhub::NameDialogView v;
    v.entityType = "vehicle";
    v.keyText = "0x3D45E1E69EC09232";
    v.idKind = "spawn_key64";
    v.traits = "Vehicle \xC2\xB7 2 seats";
    v.text = "Coup\xC3\xA9 wei\xC3\x9F, Heckspoiler";
    v.modelClass = "sports";
    v.field = 0;
    vhhub::drawNameDialog(v, record, 5);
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
uint32_t pixel(IWICBitmap* bmp, int x, int y) {
    WICRect r{x, y, 1, 1};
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
    return abs(r - R) < 12 && abs(g - G) < 12 && abs(b - B) < 12;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    testNavigation();
    testWrap();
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
    const vhhub::Groups groups = sampleGroups();
    struct Screen {
        const wchar_t* file;
        void (*fn)(const vhhub::Groups&);
    } screens[] = {{L"hub-home.png", homeScreen}, {L"hub-player.png", playerScreen},
                   {L"hub-identify-model.png", dialogScreen}, {L"hub-labs.png", labsScreen},
                   {L"hub-signals.png", signalsScreen}};
    for (const Screen& s : screens) {
        g_hits.clear();
        overlayBeginFrame();
        s.fn(groups);
        rt->BeginDraw();
        paint(rt, dw, wic, g_building, w, h);
        expect(SUCCEEDED(rt->EndDraw()), "render");
        // Hit regions: 6 group tabs, one per page tab, the logger chip; all on screen.
        int groupHits = 0, pageHits = 0, loggerHits = 0;
        for (const Hit& hit : g_hits) {
            expect(hit.x >= 0 && hit.y >= 0 && hit.x + hit.w <= 1.0001f && hit.y + hit.h <= 1.0001f, "hit on screen");
            groupHits += hit.kind == 1;
            pageHits += hit.kind == 2;
            loggerHits += hit.kind == 3;
        }
        expect(groupHits == 6 && loggerHits == 1, "chrome hit regions");
        if (s.fn == homeScreen) {
            expect(pageHits == 1, "home has one page tab");
            // Focus frame (mint, 3 px) around the focused tile; an unfocused tile has none.
            const vhhub::Rect f = vhhub::homeTileRect(kFocus), u = vhhub::homeTileRect(kFocus + 1);
            expect(sameColour(pixel(target, static_cast<int>(f.x - 2), static_cast<int>(f.y + f.h / 2)), vhhub::kMint),
                   "focus frame drawn");
            expect(!sameColour(pixel(target, static_cast<int>(u.x - 2), static_cast<int>(u.y + u.h / 2)), vhhub::kMint),
                   "no frame on unfocused tile");
            // Active group tab (HOME) is a light pill; top bar is opaque base colour.
            const vhhub::Rect home = vhhub::groupTabRect(0, 6);
            expect(sameColour(pixel(target, static_cast<int>(home.x + 12), static_cast<int>(home.y + 3)), vhhub::kText),
                   "active group pill");
            expect(sameColour(pixel(target, 1000, 86), vhhub::kTopBar), "opaque top bar");
        } else if (s.fn == dialogScreen) {
            // Backdrop first (swallows clicks), then name field, class halves and the three buttons.
            std::vector<int> args;
            for (const Hit& hit : g_hits)
                if (hit.kind == 5) args.push_back(hit.arg);
            expect((args == std::vector<int>{-1, 0, 10, 11, 2, 3, 4}), "name dialog hit regions in order");
            const vhhub::Rect card = vhhub::kNameDialogCard;
            expect(card.x > 0 && card.y > vhhub::kPageTabY && card.x + card.w < vhhub::kRefW &&
                       card.y + card.h < vhhub::kFooterY,
                   "dialog card on screen");
            for (int i = 0; i < 3; ++i)
                expect(vhhub::nameDialogButton(i).x + vhhub::nameDialogButton(i).w <= card.x + card.w, "button in card");
            const vhhub::Rect box = vhhub::nameDialogNameBox(), cls = vhhub::nameDialogClassBox();
            expect(sameColour(pixel(target, static_cast<int>(box.x - 2), static_cast<int>(box.y + box.h / 2)), vhhub::kMint),
                   "focused name field framed");
            expect(!sameColour(pixel(target, static_cast<int>(cls.x - 2), static_cast<int>(cls.y + cls.h / 2)), vhhub::kMint),
                   "class field not framed");
        } else if (s.fn == labsScreen || s.fn == signalsScreen) {
            expect(pageHits == 4, "SYSTEM group has four page tabs (Cash, Settings, Labs, Signals)");
            const vhhub::Rect tab = vhhub::pageTabRect(sampleLabels(5), s.fn == labsScreen ? 2 : 3);
            expect(sameColour(pixel(target, static_cast<int>(tab.x + tab.w / 2), static_cast<int>(tab.y + tab.h + 1)), vhhub::kMint),
                   "Labs tab underlined");
        } else {
            expect(pageHits == 3, "PLAYER group has three page tabs");
            // Mint underline below the active page tab.
            const vhhub::Rect tab = vhhub::pageTabRect(sampleLabels(1), 0);
            expect(sameColour(pixel(target, static_cast<int>(tab.x + tab.w / 2), static_cast<int>(tab.y + tab.h + 1)), vhhub::kMint),
                   "active page underline");
        }
        if (argc > 1) expect(savePng(wic, target, std::wstring(argv[1]) + L"\\" + s.file), "save png");
    }
    if (g_failures) {
        printf("hubtest FAIL (%d)\n", g_failures);
        return 1;
    }
    printf("hubtest PASS: grid/group navigation, wrap, layout geometry, chrome hit regions, rendered focus/tabs, identify-model dialog\n");
    return 0;
}
