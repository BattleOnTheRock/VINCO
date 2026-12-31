// SETTINGS > Designs (2026-12-31): one place for everything that has a look. On top every design the displays can have, each drawn with a real
// display in it, and a click gives everything that design; below it the rows about looks. They are the rows of the other pages, with their names
// and their settings: this page owns none of them. The row with the focus shows its thing at the right as it looks now, and "Back to the designs I
// had" takes back what was changed since the page was opened. Included by menu.cpp behind interface.inc. Script thread only.
namespace vhgs {
struct {
    ULONGLONG drawnAt = 0;  // the page is open as long as it is drawn
    bool held = false;      // ... or left for the arrange screen only
    std::vector<int> rows;  // the values of designRows(), in their order
    std::array<int, kWidgets> looks{};
    int all = 0;
} g_had;

std::vector<const MenuRow*> designRows() {
    std::vector<const MenuRow*> out;
    for (const MenuRow& it : g_book.sheets[SET_DESIGNS_P].rows) {
        const MenuRow* const leaf = it.read.heading || rdMissing(it) ? nullptr : rdLeaf(it);
        if (leaf && leaf->oneOf.at != &g_skinAll && (leaf->onOff.at || leaf->oneOf.at)) out.push_back(leaf);
    }
    return out;
}
int valueOfRow(const MenuRow& r) { return r.onOff.at ? *r.onOff.at : *r.oneOf.at; }
void rememberDesigns() {  // each time the page is drawn: what there was when it was opened
    const ULONGLONG now = GetTickCount64();
    const bool open = std::exchange(g_had.held, false) || (g_had.drawnAt && now - g_had.drawnAt < 1000);
    g_had.drawnAt = now;
    if (open) return;
    g_had.rows.clear();
    for (const MenuRow* r : designRows()) g_had.rows.push_back(valueOfRow(*r));
    for (int i = 0; i < kWidgets; ++i) g_had.looks[static_cast<size_t>(i)] = designOf(i);
    g_had.all = g_skinAll;
}
void designsHeld() { g_had.held = g_had.drawnAt && GetTickCount64() - g_had.drawnAt < 1000; }  // arranging the widgets is no way out of the page
void designsBack() {
    int changed = 0;
    const std::vector<const MenuRow*> rows = designRows();
    for (size_t i = 0; i < rows.size() && rows.size() == g_had.rows.size(); ++i) {
        const MenuRow& row = *rows[i];
        const int was = g_had.rows[i];
        if (valueOfRow(row) == was) continue;
        ++changed;
        if (row.onOff.at) *row.onOff.at = was != 0, callRow(row.onOff.then, was != 0);
        else *row.oneOf.at = was, callRow(row.oneOf.then, was);
    }
    bool looks = false;
    if (!g_had.drawnAt) return notify("Nothing has been changed on this page");  // run by a key of its own, the page was not open yet
    for (int i = 0; i < kWidgets; ++i) looks = looks || designOf(i) != g_had.looks[static_cast<size_t>(i)];
    if (looks) {
        for (int i = 0; i < kWidgets; ++i) setDesign(i, g_had.looks[static_cast<size_t>(i)]);
        g_skinAll = g_had.all, savePlaces();
    }
    notify(changed || looks ? "Everything looks as it did when you opened this page" : "Nothing has been changed on this page");
}

// A display as it is drawn in the game, in LOOK (-1: in its own), in the middle of a box of the menu.
void displayInto(int widget, int look, const vhhub::Rect& box) {
    float x, y, w, h;
    widgetBox(widget, x, y, w, h);
    if (w <= 0.f || h <= 0.f) return;
    const float bx = vhhub::fx(box.x), by = vhhub::fy(box.y), bw = vhhub::fx(box.w), bh = vhhub::fy(box.h), k = std::min({bw / w, bh / h, 1.15f});
    const int own = designOf(widget);
    const bool still = g_still;
    if (look >= 0) setDesign(widget, look);
    g_still = true, g_elsewhere = {true, x, y, bx + (bw - w * k) / 2, by + (bh - h * k) / 2, k};
    if (widget == 1) drawSpeedo(true, true);
    else if (widget == 2) drawNav(true, true);
    else if (widget == W_MONEY) drawMoney(true);
    g_elsewhere = {}, g_still = still;
    designOf(widget) = own;
}
void designGround(const vhhub::Rect& r) {  // light and dark behind it, as in a street
    vhhub::softR(r, 0x5E6F84FF, 6);
    vhhub::softR({r.x, r.y + r.h * 0.55f, r.w, r.h * 0.45f}, 0x94826FFF, 6);
}
}  // namespace vhgs

void rdDrawDesignBand() {
    vhgs::rememberDesigns();
    const vhhub::Rect band{rdv::kViewX, rdv::kTop, rdv::kViewR - rdv::kViewX, kDesignBand - 14.f};
    vhui::panelBox(band);
    vhui::kicker("One design for everything", band.x + 16, band.y + 14);
    const int all = vhwlook::lookOfAll(vhgs::kWidgets, [](int i) { return vhgs::designOf(i); });
    const float gap = 10.f, cw = (band.w - 32.f - (vhwlook::kLooks - 1) * gap) / vhwlook::kLooks;
    for (int i = 0; i < vhwlook::kLooks; ++i) {
        const vhhub::Rect r{band.x + 16 + i * (cw + gap), band.y + 42, cw, 126};
        const bool on = i == all;
        vhhub::softR(r, on ? vhui::kSelected : vhui::kCardAlt, vhui::kRadCard);
        if (on) vhhub::softFrame(r, vhui::kMint, vhui::kRadCard);
        const vhhub::Rect picture{r.x + 6, r.y + 6, r.w - 12, 84};
        vhgs::designGround(picture);
        vhgs::displayInto(vhgs::W_MONEY, i, {picture.x + 5, picture.y + 5, picture.w - 10, picture.h - 10});
        vhhub::TCin(vhwlook::kAll[i].name, r.x + 8, r.y + 92, 30, 13.f, r.w - 16, on ? vhui::kMint : vhui::kSoft, 0);
        hitRect(r, HIT_DESIGN, i);
    }
}
void rdDesignClick(int arg) {
    if (arg == vhwlook::kLooks) return notify("Messages look like this");
    if (arg < 0 || arg > vhwlook::kLooks) return;
    vhgs::designAll(arg), g_skinAll = arg;
    if (const int menu = vhwlook::kAll[arg].menu; menu >= 0 && vhtheme::skin() != menu) vhtheme::skin() = menu, saveTheme();
    notify(vhwlook::kAll[arg].text);
}
// Under the words about the row with the focus: the thing itself, as it looks now.
void rdDrawDesignSample(const MenuRow& leaf, float x, float y, float w, float h) {
    if (h < 70.f) return;
    const int* const at = leaf.oneOf.at;
    const int widget = at == &g_skinAll ? vhgs::W_MONEY : at == &vhgs::g_speedoLook ? 1 : at == &vhgs::g_navLook ? 2 : -1;
    const vhhub::Rect r{x, y, w, std::min(h, widget == 1 ? 210.f : 120.f)};
    if (widget >= 0) {
        vhgs::designGround(r), vhgs::displayInto(widget, -1, {r.x + 8, r.y + 8, r.w - 16, r.h - 16});
    } else if (at == &vhgs::g_crosshairLook) {
        vhgs::designGround(r), vhgs::crosshairAt(vhhub::fx(r.x + r.w / 2), vhhub::fy(r.y + r.h / 2), 0xF5F7FAFF, 1.f);
    } else if (at == &vhpanels::g_cards || at == &vhpanels::g_look) {
        const vhhub::Rect show{x, y, w, 34};
        vhui::button(show, "SHOW A MESSAGE", vhui::kOutline, 11.5f);
        hitRect(show, HIT_DESIGN, vhwlook::kLooks);
    }
}
