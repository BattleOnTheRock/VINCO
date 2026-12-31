// The pages of the menu (menu/vinco_ui.h) and the mini bar without the game: where everything lies, how the start page moves, how
// labels are written, what can be clicked, and ten pages painted by the hook's own painter and checked point by point.
//   uitest [folder]    the folder gets the pictures as PNG (made-up contents)
#include "paint_harness.h"
#include "support/check.h"
#include "support/hook_table.h"

#include "../hook/drawing.h"
#include "../menu/vinco_ui.h"
#include "../menu/mini_ui.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

// Thousands of checks in loops: only what failed is printed, vtest::finish tells how many there were.
void expect(bool ok, const char* what) {
    if (ok) ++vtest::passed;
    else check(what, false);
}

vtest::Stage* g_stage = nullptr;  // what the menu draws goes into its list
vtest::Image g_seen;              // the page painted last

// The hook's table with drawing that ends in the list. There are no picture files here: the pages draw what stands in for them.
VincoHook drawingHook() {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea* area, uint32_t rgba) { vinco::addFill(g_stage->list, area, rgba); };
    h.text = [](const char* s, float x, float y, const VincoTextLook* look) { vinco::addText(g_stage->list, s, x, y, look, nullptr); };
    h.polygon = [](const float* xy, int corners, uint32_t rgba) { g_stage->list.shape(xy, corners, rgba); };
    h.polygonBlend = [](const float* xy, int corners, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) {
        g_stage->list.blend(xy, corners, from, to, x0, y0, x1, y1);
    };
    h.textureFile = [](const char*) { return -1; };
    return h;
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
    for (const char* label : {"Zero damage  [Lab]", "God mode", "[Lab]", "  [Lab]", "", "Lab  [Lab]  [Lab]", "Speed [Lab]"})
        expect(vhui::stripLabView(label) == vhui::stripLab(label), (std::string("the look into a label gives what the copy gives: ") + label).c_str());
    expect(vhui::upper("Cash & Banking") == "CASH & BANKING", "upper");
}

// Texts in places of a fixed width: one that fits stays whole, however many letters it has, and a longer one ends inside its place.
struct Drawn {
    std::string text;
    float x, end;  // reference px
};
std::vector<Drawn> g_drawn;
void testWidths() {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea*, uint32_t) {};
    h.polygon = [](const float*, int, uint32_t) {};
    h.text = [](const char* s, float x, float, const VincoTextLook* look) {
        const float w = vhfont::width(s, look->height * vhhub::kRefH);
        const float left = x * vhhub::kRefW - w * (look->side == VINCO_TEXT_CENTRED ? 0.5f : look->side == VINCO_TEXT_ENDS ? 1.f : 0.f);
        g_drawn.push_back({s, left, left + w});
    };
    const VincoHook* const before = vinco::hook;
    vinco::hook = &h;
    // Ends every text that begins so before RIGHT, and is the whole one there?
    const auto ends = [](const std::string& start, float right) {
        int n = 0;
        for (const Drawn& d : g_drawn)
            if (d.text.rfind(start, 0) == 0 && ++n && d.end > right + 0.01f) return false;
        return n > 0;
    };
    const auto whole = [](const std::string& text) { return std::any_of(g_drawn.begin(), g_drawn.end(), [&](const Drawn& d) { return d.text == text; }); };
    const std::string wide(200, 'W');
    const Rect box{100, 100, 400, 200};
    // as many as fit: more letters than any guess from their number allows
    const auto thin = [](float px, float most) { return std::string(static_cast<size_t>(most / vhfont::width("i", px)), 'i'); };
    vhui::drawMetric(box, {"L", wide, wide + "s"}, false);
    expect(ends("WWW", 482.f), "a long value stays on its card");
    g_drawn.clear();
    vhui::drawMetric(box, {"L", thin(22, 364), thin(12, 364)}, false);
    expect(whole(thin(22, 364)) && whole(thin(12, 364)), "a value that fits is not cut");
    g_drawn.clear();
    vhui::CardView card;
    card.title = wide, card.sub = wide;
    vhui::drawCard(box, card);
    expect(ends("WWW", 486.f), "a long title stays on its card");
    g_drawn.clear();
    card.title = thin(15, 372), card.sub = thin(11.5f, 372);
    vhui::drawCard(box, card);
    expect(whole(card.title) && whole(card.sub), "a title that fits is not cut");
    g_drawn.clear();
    vhui::drawActivity(box, {{"12:00", wide}, {"12:01", thin(13, 282)}});
    expect(ends("WWW", 482.f) && whole(thin(13, 282)), "a line of the activity list");
    g_drawn.clear();
    vhui::RowView row;
    row.label = wide, row.sub = wide, row.kind = 1, row.lab = true;
    const Rect line = vhui::rowRect(0);
    vhui::drawRow(line, row);
    expect(ends("WWW", vhui::rowControlRect(line, 1, false).x), "a long row ends before its control");
    g_drawn.clear();
    // the value of a mod's row: a word a little too wide is drawn smaller, a much longer one is cut
    vhui::TCin("Zustimmung", 500, 100, 44, 13, 70, vhui::kText, 2);
    expect(whole("Zustimmung") && g_drawn[0].x >= 429.5f, "a word a little too wide stays whole");
    g_drawn.clear();
    vhui::TCin("Bottom left", 500, 100, 44, 13, 70, vhui::kText, 2);
    vhui::TCin(wide, 500, 100, 44, 13, 70, vhui::kText, 2);
    expect(whole("Bottom left") && ends("WW", 500.1f) && g_drawn.back().x >= 429.4f, "a word that fits, and one that is much too long");
    g_drawn.clear();
    // the mini bar: each kind of row has another thing at its right end
    for (const int kind : {1, 2, 3, 5}) {
        const Rect at = vhmini::rowRect(0);
        const float end = kind == 1 ? at.x + at.w - 44 : kind == 2 ? vhmini::valueRect(at).x + 5 : kind == 3 ? at.x + at.w - 15 : at.x + at.w - 10 - vhui::textW("LOCKED", 10.5f);
        const std::string name = thin(13.5f, end - 8 - at.x - 12), value = "V" + thin(12.5f, 100);
        for (const bool fits : {true, false}) {
            vhmini::View bar;
            bar.rows.push_back({fits ? name : wide, fits ? value : "V" + wide, kind, true});
            vhmini::draw(bar, {}, nullptr);
            if (fits) expect(whole(name) && (kind != 2 || whole(value)), "mini bar: a text that fits is not cut");
            else expect(ends("WWW", end) && (kind != 2 || ends("VWW", at.x + at.w - 13)), "mini bar: a long text ends before what stands behind it");
            g_drawn.clear();
        }
    }
    // the other boxes of the pages
    const Rect value = vhui::rowControlRect(line, 2, false);
    vhui::RowView choice;
    choice.kind = 2, choice.value = thin(13.5f, value.w - 52);
    vhui::drawRow(line, choice);
    expect(whole(choice.value), "the value of a row that fits is not cut");
    choice.value = wide;
    vhui::drawRow(line, choice);
    expect(ends("WWW", value.x + value.w - 20), "a long value ends before the arrow");
    g_drawn.clear();
    vhui::CatalogInspectorView details;
    const Rect side = vhui::catalogInspector();
    details.facts = {{"A", thin(13, side.w - 146)}, {"B", wide}};
    vhui::drawCatalogInspector(details, nullptr);
    expect(whole(details.facts[0].second) && ends("WWW", side.x + side.w - 16), "the facts of a catalogue entry");
    g_drawn.clear();
    vhui::ConfirmView ask;
    ask.title = thin(24, vhui::kConfirmCard.w - 64);
    vhui::drawConfirm(ask, nullptr, 0);
    expect(whole(ask.title), "the title of a question that fits is not cut");
    ask.title = wide;
    vhui::drawConfirm(ask, nullptr, 0);
    expect(ends("WWW", vhui::kConfirmCard.x + vhui::kConfirmCard.w - 32), "a long title stays on the card");
    // the column of a catalogue, with a number at the end of the row and without, and the badge of a card (also in the Studio look, which
    // makes small letters larger). Each is as wide as its text or as its place, whichever is less.
    const Rect column = vhui::categoryColumn(), slot = vhui::cardRect(0);
    const float rowStart = column.x + 28, rowEnd = column.x + column.w - 10;
    const int lookBefore = vhtheme::look();
    for (const int look : {vhtheme::CLASSIC, vhtheme::STUDIO, vhtheme::MODERN}) {
        vhtheme::look() = look;
        g_drawn.clear();
        const std::string fits(static_cast<size_t>((rowEnd - 10 - rowStart) / vhfont::width("I", 12.5f)), 'I');
        vhui::drawCategories({{wide, "", 1, 0, false}, {"V" + wide, "1,234", 1, 1, true}, {fits, "", 1, 2, false}}, nullptr);
        expect(ends("WWW", rowEnd) && ends("VWW", rowEnd - 14 - vhui::textW("1,234", 12)) && whole("1,234"), "a long heading ends inside its row and before its number");
        expect(whole(fits), "a heading that fits is not cut");
        g_drawn.clear();
        vhui::CardView marked;
        marked.badge = wide;
        vhui::drawCardBadge(slot, marked);
        expect(ends("WWW", slot.x + slot.w - 8) && g_drawn[0].x >= vhui::cardImageRect(slot).x + 6, "a long badge stays on its card");
        g_drawn.clear();
        marked.badge = "PLAYER MODEL";
        vhui::drawCardBadge(slot, marked);
        expect(whole("PLAYER MODEL") && std::fabs(g_drawn[0].x - vhui::cardImageRect(slot).x - 14) < 0.1f, "a badge that fits is whole, with room on both sides");
    }
    vhtheme::look() = lookBefore;
    g_drawn.clear();
    // typed text: the caret has its room, also while it does not show
    const vhlang::Shown typed = vhui::typedText(wide, 14, 200, true);
    expect(typed.text.back() == '|' && vhui::textW(typed, 14) <= 200.f && vhui::typedText(wide, 14, 200, false).text + "|" == typed.text, "typed text and its caret stay in the field");
    // a chip is measured in capitals: as many letters stay as fit in capitals, written as they were
    const vhlang::Shown mixed = vhui::cutTo("Stra\xC3\x9F""en und Pl\xC3\xA4tze der Stadt", 11, 120, true);
    expect(mixed.text.rfind("Stra", 0) == 0 && vhui::textW(mixed, 11, true) <= 120.f && vhui::cutTo("Pl\xC3\xA4tze", 11, 120, true).text == "Pl\xC3\xA4tze", "cut for capitals");
    g_drawn.clear();
    vinco::hook = before;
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

// The look Modern: the places of its frame, which look a saved file means, and that the frame says everything in every language.
void testModern() {
    namespace deck = vhui::deck;
    expect(inside(deck::kColumn, {0, 0, vhui::kContentX, vhui::kFooterY}), "Modern: the column stands left of the pages and above the foot");
    expect(deck::kTabsX + deck::kTabsRoom + vhdeck::kTabLean < vhdeck::kCloseButton.x, "Modern: the tabs end before the cross");
    expect(deck::search().y > vhdeck::kTabBottom && deck::search().y + deck::search().h < vhui::kPanelY, "Modern: the search between the tabs and the pages");
    for (int count = 1; count <= 8; ++count)
        for (int i = 0; i < count; ++i) {
            const Rect r = deck::page(i, count);
            expect(inside(r, deck::kColumn) && r.h >= 24 && r.y > deck::number(0).y + deck::number(0).h, "Modern: a page's row in the column");
            expect(r.y + r.h < deck::tool(0).y - 30, "Modern: the pages end above the tools");
            if (i) expect(!r.overlaps(deck::page(i - 1, count)), "Modern: the pages apart");
        }
    for (int i = 0; i < deck::kTools; ++i) {
        expect(inside(deck::tool(i), deck::kColumn) && !deck::tool(i).overlaps(deck::labs()), "Modern: the tools above Labs");
        if (i) expect(!deck::tool(i).overlaps(deck::tool(i - 1)), "Modern: the tools apart");
    }
    expect(inside(deck::labs(), deck::kColumn), "Modern: Labs in the column");
    // a file from before Modern names a look whether one was chosen or not
    using vhtheme::lookFromFile;
    expect(lookFromFile(-1, false, -1) == vhtheme::MODERN && lookFromFile(7, true, 1) == vhtheme::MODERN, "no file, or a look that is unknown: Modern");
    expect(lookFromFile(0, false, -1) == vhtheme::MODERN, "Classic that nobody chose: Modern");
    expect(lookFromFile(1, false, 1) == vhtheme::MODERN, "Studio from the assistant: Modern");
    expect(lookFromFile(1, false, -1) == vhtheme::STUDIO && lookFromFile(1, false, 0) == vhtheme::STUDIO, "Studio chosen in the settings stays");
    expect(lookFromFile(0, false, 1) == vhtheme::CLASSIC && lookFromFile(0, false, 0) == vhtheme::CLASSIC, "Classic that was chosen stays");
    for (int look = 0; look < vhtheme::kLookCount; ++look)
        for (int setup = -1; setup < vhtheme::kLookCount; ++setup) expect(lookFromFile(look, true, setup) == look, "a file that knows all looks is taken at its word");
    // every click of the frame has its place in the window, and nothing lies over something else
    static std::vector<std::pair<int, Rect>> hits;
    hits.clear();
    VincoHook h = vtest::makeHook();
    const VincoHook* const before = vinco::hook;
    vinco::hook = &h;
    const int lookBefore = vhtheme::look();
    vhtheme::look() = vhtheme::MODERN;
    const std::vector<std::string> groups{"HOME", "ME", "INVENTORY", "VEHICLE", "TRAVEL", "PEOPLE", "WORLD", "MODS", "RESEARCH", "SETTINGS"};
    vhui::FrameView v;
    v.groups = &groups, v.signs.assign(groups.size(), vhdeck::S_HOME), v.build = "build";
    vhui::HitKinds kinds;
    kinds.group = 1, kinds.pageTab = 2, kinds.logger = 3, kinds.launcher = 4, kinds.search = 5, kinds.labs = 6, kinds.mini = 7, kinds.studio = 8, kinds.close = 9;
    const vhhub::HitFn note = [](float x, float y, float w, float hh, int kind, int) { hits.push_back({kind, {x * vhhub::kRefW, y * vhhub::kRefH, w * vhhub::kRefW, hh * vhhub::kRefH}}); };
    vhui::drawFrame(v, kinds, note);
    vhui::PageHeader head;
    head.tabs = {"One", "Two", "Three"}, head.tabArgs = {1, 2, 3};
    vhui::drawPageHeader(head, note, kinds.pageTab);
    for (int kind = 1; kind <= 9; ++kind) expect(std::any_of(hits.begin(), hits.end(), [&](const auto& a) { return a.first == kind; }), "Modern: every button of the other looks is there");
    for (size_t i = 0; i < hits.size(); ++i) {
        expect(inside(hits[i].second, {0, 0, vhhub::kRefW, vhhub::kRefH}), "Modern: a button in the window");
        for (size_t k = 0; k < i; ++k) {
            const Rect a = hits[i].second, b = hits[k].second;
            expect(a.x + 1 > b.x + b.w || b.x + 1 > a.x + a.w || a.y + 1 > b.y + b.h || b.y + 1 > a.y + a.h, "Modern: two buttons apart");
        }
    }
    vhtheme::look() = lookBefore;
    vinco::hook = before;
}

void testGeometry() {
    // Header: logo, launcher, search, logger chip and build label do not overlap.
    const Rect launcher = vhui::launcherButton(), search = vhui::searchField(), logger = vhui::loggerChip();
    expect(launcher.x > vhui::kSidebarW && !launcher.overlaps(search) && !search.overlaps(logger), "header items apart");
    const Rect mini = vhui::miniBarButton();
    expect(search.x + search.w < mini.x && !mini.overlaps(logger) && inside(mini, {0, 0, vhhub::kRefW, vhui::kHeaderH}),
           "header: MINI BAR button between search and logger");
    const Rect studio = vhui::studioButton();
    expect(search.x + search.w < studio.x && !studio.overlaps(mini), "header: STUDIO button between search and MINI BAR");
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
    // Widths follow the language that is shown, in characters, so a translated button gets a box that fits (2026-12-22).
    const int english = vhlang::current();
    const float plain = vhui::textW("REPAIR", 12.f, true);
    vhlang::current() = vhlang::DE;
    expect(vhui::textW("\xC3\x96L", 12.f) == vhui::textW("OL", 12.f) && vhui::textW("OL", 12.f) > 0.f, "an umlaut is one letter, as wide as in the font");
    vhlang::detail::store().table[vhlang::DE]["REPAIR"] = "REPARIEREN";
    vhlang::detail::store().loaded = true;
    expect(vhui::textW("REPAIR", 12.f, true) > plain, "the translated text is measured");
    vhlang::current() = english;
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
    f.build = "BUILD 1.0.2.1  \xC2\xB7  VINCO 0.3.4";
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
                {"Heal completely", 3, "", false, false, false},
                {"Run speed", 2, "x1.5", false, false, false},
                {"Deposit to bank  [Lab]", 3, "", false, true, true},
                {"Open single Weapon Library", 4, "", false, false, false},
                {"Relationship now: unknown (Refresh)", 0, "", false, false, false},
                {"No ragdoll", 1, "", false, false, false},
                {"Never wanted", 1, "", false, false, false},
                {"Number of stars", 2, "0-5 stars", false, false, false},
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
        {"Heal completely", 3, "", false, false, false}, {"Fill body armour now", 3, "", false, true, false},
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
        {"Game build", "Scarlett 1.0.2.1", "verified build", vhui::kMuted}};
    for (int i = 0; i < vhui::kMetricCount; ++i) {
        vhui::drawMetric(vhui::metricRect(i), metrics[i], i == 0);
        vhhub::hit(record, vhui::metricRect(i), H_HOME, i);
    }
    const char* toggles[][2] = {{"God mode", "Player"}, {"Never wanted", "Player"}, {"Indestructible", "Current vehicle"},
                                {"Auto repair", "Current vehicle"}, {"Stop the clock", "World time"}};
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
        {"21:13:41", "Saved to VINCO_UserNames.tsv"},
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
    iv.note = "GIVE [Lab]: turn on SETTINGS > Labs first";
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
                {"Wanted & Police", "Number of stars", 2, "0-5 stars", false},
                {"Wanted & Police", "Get that many stars", 3, "", false},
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

// The pixel at a place of the page (which is painted at 1920 x 1080), BGRA. Off the page: nothing.
uint32_t pixel(float x, float y) {
    const int px = static_cast<int>(x), py = static_cast<int>(y);
    return x >= 0 && y >= 0 && px < g_seen.w && py < g_seen.h ? g_seen.at(px, py) : 0;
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
    v.tabs = {"Player", "Guns", "Car", "Travel", "World", "Guards", "HUD"};
    v.total = 15;  // a list longer than the rows on screen: the scroll bar is drawn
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

int wmain(int argc, wchar_t** argv) {
    vtest::Stage stage;
    g_stage = &stage;
    const VincoHook table = drawingHook();
    vinco::hook = &table;
    testLabels();
    testWidths();
    testMiniBar();
    testHomeMove();
    testGeometry();
    testModern();

    if (!stage.open()) {
        printf("no Direct2D here: the pages were not painted\n");
        return vtest::finish("uitest");
    }
    expect(stage.size(1920, 1080), "a target of 1920 x 1080");
    const std::filesystem::path folder = argc > 1 ? argv[1] : L"";
    if (argc > 1) {
        std::error_code error;
        if (std::filesystem::exists(folder / L"CMakeLists.txt", error)) return printf("%s is a source folder, the pictures do not belong there: name another one\n", folder.u8string().c_str()), 2;
        std::filesystem::create_directories(folder, error);
        if (error) return printf("no such folder: %s\n", folder.u8string().c_str()), 2;
    }
    const auto paint = [&](const char* what) { expect(stage.paint(g_seen), what); };
    const auto save = [&](const wchar_t* file) {
        if (argc > 1) expect(vtest::savePng(folder / file, g_seen), "save png");
    };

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
        stage.list.clear();
        s.fn();
        // Everything drawn stays on screen (rect edges, text anchors).
        int off = 0;
        for (const vinco::Item& it : stage.list.items()) {
            const float* n = it.n;
            if (it.kind == vinco::Kind::rect)
                off += n[0] < -0.0005f || n[1] < -0.0005f || n[0] + n[2] > 1.0005f || n[1] + n[3] > 1.0005f || n[2] < 0 || n[3] < 0;
            else if (it.kind == vinco::Kind::text)
                off += n[0] < 0 || n[1] < 0 || n[0] > 1 || n[1] > 1;
        }
        expect(!stage.list.empty() && stage.list.dropped() == 0, "the page draws, and all of it has room in the list");
        if (off) printf("  %s: %d items off screen\n", s.name, off);
        expect(off == 0, "drawn items on screen");
        for (const Hit& hit : g_hits)
            expect(hit.x >= 0 && hit.y >= 0 && hit.x + hit.w <= 1.0001f && hit.y + hit.h <= 1.0001f, "hit on screen");
        expect(hitsOf(H_GROUP) == 6 && hitsOf(H_LOGGER) == 1 && hitsOf(H_LAUNCHER) >= 1 && hitsOf(H_SEARCH) >= 1 &&
                   hitsOf(H_LABS) == 1 && hitsOf(H_MINI) == 1,
               "chrome hit regions");
        paint("render");
        if (s.fn == controlCenterScreen || s.fn == dashboardScreen)
            expect(sameColour(pixel(1300, 8), vhui::kTop), "opaque header");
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
            expect(sameColour(pixel(g.x + 4, g.y + 4), vhui::kMint), "active group filled mint");
            expect(!sameColour(pixel(vhui::groupRect(2).x + 4, vhui::groupRect(2).y + 4), vhui::kMint), "other group not filled");
            const Rect tab = vhui::tabRect(kTabs[1], 0);
            expect(sameColour(pixel(tab.x + 3, tab.y + 3), vhui::kMint), "active tab filled mint");
            const Rect run = vhui::rowControlRect(vhui::rowRect(2), 3);
            expect(sameColour(pixel(run.x + 3, run.y + 3), vhui::kMint), "RUN button mint");
            // Round 21 soft corners: the corner pixel is cut, the top edge after the corner step is filled.
            expect(!sameColour(pixel(run.x, run.y), vhui::kMint), "RUN button corner is cut (soft corner)");
            expect(sameColour(pixel(run.x + 4, run.y), vhui::kMint), "RUN button top edge filled after the step");
            const Rect danger = vhui::rowControlRect(vhui::rowRect(4), 3);
            expect(sameColour(pixel(danger.x + 3, danger.y + 3), vhui::kRed), "destructive RUN button red");
            expect(sameColour(pixel(vhui::rowRect(1).x + 1, vhui::rowRect(1).y + 20), vhui::kMint), "selected row bar");
            expect(sameColour(pixel(5, 1070), vhui::kSidebar), "opaque sidebar");
        } else if (s.fn == dashboardScreen) {
            expect(hitsOf(H_TAB) == 0 && hitsOf(H_HOME) == vhui::kHomeCount, "dashboard: no tabs, every tile clickable");
            const Rect f = vhui::metricRect(0), u = vhui::metricRect(1);
            expect(sameColour(pixel(f.x - 2, f.y + f.h / 2), vhui::kMint), "focus ring on the focused card");
            expect(!sameColour(pixel(u.x - 2, u.y + u.h / 2), vhui::kMint), "no ring on other cards");
        } else if (s.fn == hubScreen) {
            expect(hitsOf(H_TILE) == 6 && hitsOf(H_CLOSE) == 1 && hitsOf(H_BACKDROP) == 1, "launcher hit regions");
            const Rect t = vhui::hubTileRect(4);
            expect(sameColour(pixel(t.x - 2, t.y + t.h / 2), vhui::kMint), "launcher focus ring");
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
            expect(sameColour(pixel(sel.x + 1, sel.y + sel.h / 2), vhui::kMint), "selected card framed");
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
            expect(sameColour(pixel(cancel.x - 2, cancel.y + cancel.h / 2), vhui::kMint), "CANCEL focused");
            expect(sameColour(pixel(ok.x + 6, ok.y + 6), vhui::kRed), "destructive CONFIRM red");
            g_hits.clear();  // the same with the save protection: three buttons beside each other, all on the card
            vhui::ConfirmView v;
            v.title = "Deposit to bank", v.stays = "The money in your account.", v.question = "Deposit?", v.focus = 2;
            vhui::drawConfirm(v, record, H_CONFIRM);
            args.clear();
            for (const Hit& hit : g_hits)
                if (hit.kind == H_CONFIRM) args.push_back(hit.arg);
            expect((args == std::vector<int>{-1, 0, 1, 2}), "save protection: CANCEL, YES, YES for this session");
            for (int i = 0; i < 3; ++i)
                expect(inside(vhui::confirmButton(i, 3), vhui::kConfirmCard) && (!i || !vhui::confirmButton(i - 1, 3).overlaps(vhui::confirmButton(i, 3))), "save protection: buttons");
        }
        save(s.file);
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
        stage.list.clear();
        controlCenterScreen();
        paint("render (colour mode)");
        const float header = luma(pixel(1300, 8));
        expect(m.mode == vhtheme::LIGHT ? header > 200.f : header < 20.f, "header follows the colour mode");
        expect(sameColour(pixel(1300, 8), vhtheme::colour(vhui::kTop)), "header colour is the mapped palette colour");
        expect(sameColour(pixel(vhui::rowRect(1).x + 1, vhui::rowRect(1).y + 20), vhtheme::colour(vhui::kMint)),
               "selected row bar in the mode's accent");
        const uint32_t text = vhtheme::colour(vhui::kText), card = vhtheme::colour(vhui::kCard);
        const float tl = 0.2126f * (text >> 24) + 0.7152f * ((text >> 16) & 255) + 0.0722f * ((text >> 8) & 255);
        const float cl = 0.2126f * (card >> 24) + 0.7152f * ((card >> 16) & 255) + 0.0722f * ((card >> 8) & 255);
        expect(std::fabs(tl - cl) > 150.f, "row text stands out from its card");
        save(m.file);
    }
    vhtheme::mode() = vhtheme::DARK;
    {  // section headings
        g_hits.clear();
        stage.list.clear();
        sectionScreen();
        expect(hitsOf(H_ROW) == 9 && hitsOf(H_CONTROL) == 9, "section headings register no hit region");
        paint("render (sections)");
        const Rect head = vhui::rowRect(0), row = vhui::rowRect(1);
        expect(sameColour(pixel(head.x + head.w / 2, head.y + 6), vhui::kCard), "a heading has no row card");
        expect(!sameColour(pixel(row.x + row.w / 2, row.y + 6), vhui::kCard), "a normal row keeps its card");
        save(L"10-control-center-sections.png");
    }
    vinco::hook = nullptr;
    return vtest::finish("uitest");
}
