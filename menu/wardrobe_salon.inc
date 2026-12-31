// The pages "Hair" and "Tattoos" of the wardrobe studio (2026-12-27): place 8 and 9 behind the seven places of the clothes, on the same
// screen, with the same camera, search and sets. Included by vehicle_studio.inc right behind wardrobe_studio.inc, whose columns call in here.
//
// They are CLOSED (vinco::salon::allowed()): putting hair or a tattoo on has not been seen in the game. The word "hair" of the release test
// opens them, measures and closes them again (release_hair.inc). Until its answer is known no player finds them, and nothing of the
// wardrobe is other than before. The menu has no pictures of hairstyles and tattoos, so the list shows names; LIVE shows the real thing.
namespace wstudio {
namespace salon = vinco::salon;
struct Look {
    uint32_t goods = 0;
    int list = 0;  // place in salon::kLists
    std::string name, variant;
};
constexpr int kLookCols = 2, kLookRows = 11;
const char* const kPageName[2] = {"Hair", "Tattoos"};
struct Salon {
    std::vector<Look> all, coming;  // for the character you play; coming: still being gathered
    std::vector<int> items;         // places in ALL: the open list, what the search finds
    std::vector<uint32_t> drawn;    // the goods of ITEMS as drawn last: a click on another list's card does nothing
    int count[salon::kListCount] = {}, open[2] = {0, 0};  // open: the list of each page, as a place among its lists
    std::vector<salon::Piece> now;  // hair, make-up and tattoos you have
    bool readable = false, ready = false;
    std::size_t at = 0;             // how far the gathering is
    unsigned version = ~0u, rev = ~0u;
    int woman = -1, page = -1, sel = 0, first = 0;
    ULONGLONG nextRead = 0;
} g_salon;

int salonPage() { return streetPage() ? -1 : g_place - kPlaces; }  // 0 hair, 1 tattoos, less: a place of the clothes
std::vector<int> salonLists() {
    std::vector<int> lists;
    for (int i = 0; i < salon::kListCount; ++i)
        if (static_cast<int>(salon::kLists[i].page) == salonPage()) lists.push_back(i);
    return lists;
}
int salonOpenList() {
    const std::vector<int> lists = salonLists();
    if (lists.empty()) return 0;
    int& open = g_salon.open[std::clamp(salonPage(), 0, 1)];
    open = std::clamp(open, 0, static_cast<int>(lists.size()) - 1);
    return lists[static_cast<size_t>(open)];
}
// The game's goods of this class, 120 in one frame. True: the list is there.
bool salonGather() {
    Salon& s = g_salon;
    const int woman = male() ? 0 : 1;
    if (s.version != vinco::goods::version() || s.woman != woman) s.version = vinco::goods::version(), s.woman = woman, s.at = 0, s.coming.clear(), s.ready = false;
    if (s.ready) return true;
    const auto goods = vinco::goods::cosmetics();
    for (const size_t end = std::min(goods.size(), s.at + 120); s.at < end; ++s.at) {
        const uint32_t hash = goods[s.at];
        const auto* const good = vinco::goods::find(hash);
        const int list = good ? salon::listOf(good->type) : -1;
        if (list < 0 || !salon::isFor(vinco::goods::hasTag(hash, vinco::goods::tag::jason), vinco::goods::hasTag(hash, vinco::goods::tag::lucia), woman != 0)) continue;
        s.coming.push_back({hash, list, vinco::goods::name(hash), vinco::goods::said(hash, vinco::goods::label::variant)});
    }
    if (goods.empty() || s.at < goods.size()) return !s.all.empty();
    std::vector<std::pair<std::string, size_t>> order;
    for (size_t i = 0; i < s.coming.size(); ++i) order.push_back({vinco::goods::sortKey(s.coming[i].name + " " + s.coming[i].variant), i});
    std::sort(order.begin(), order.end());
    s.all.clear();
    std::fill(std::begin(s.count), std::end(s.count), 0);
    for (const auto& o : order) s.all.push_back(s.coming[o.second]), ++s.count[s.all.back().list];
    s.coming.clear(), s.ready = true, s.page = -1;
    return true;
}
void salonBuild() {  // the open list, when something it is made from has changed
    Salon& s = g_salon;
    salonGather();
    const unsigned rev = g_searchRev.load();
    const int list = salonOpenList();
    if (s.page == list && s.rev == rev) return;
    const uint32_t was = s.sel >= 0 && static_cast<size_t>(s.sel) < s.drawn.size() && s.page == list ? s.drawn[static_cast<size_t>(s.sel)] : 0;
    s.page = list, s.rev = rev;
    std::vector<std::string> words;
    std::istringstream in(searchText());
    for (std::string w; in >> w;) words.push_back(w);
    s.items.clear(), s.drawn.clear();
    for (size_t i = 0; i < s.all.size(); ++i) {
        const Look& l = s.all[i];
        const std::string hay = textcore::searchable(l.name + " " + l.variant);
        if (l.list == list && std::all_of(words.begin(), words.end(), [&](const std::string& w) { return hay.find(w) != std::string::npos; })) s.items.push_back(static_cast<int>(i)), s.drawn.push_back(l.goods);
    }
    const auto same = std::find(s.drawn.begin(), s.drawn.end(), was);
    s.sel = was && same != s.drawn.end() ? static_cast<int>(same - s.drawn.begin()) : 0;
    s.first = std::max(0, s.sel / kLookCols - kLookRows + 1);
}
void salonRead() {  // once a second while a page shows
    Salon& s = g_salon;
    const ULONGLONG t = GetTickCount64();
    if (t < s.nextRead) return;
    s.nextRead = t + 1000;
    const auto now = salon::now();
    s.readable = now.has_value();
    s.now = now ? *now : std::vector<salon::Piece>();
}
const Look* salonChosen() {
    const Salon& s = g_salon;
    return s.sel >= 0 && static_cast<size_t>(s.sel) < s.items.size() ? &s.all[static_cast<size_t>(s.items[static_cast<size_t>(s.sel)])] : nullptr;
}
std::string salonName(uint32_t goods) {
    for (const Look& l : g_salon.all) if (l.goods == goods) return l.name;
    const std::string words = vinco::goods::wordsFor(goods);
    return words.empty() ? wsHex(goods) : words;
}
void salonAnswer(const vinco::Answer& a) {
    say(a.text, a.outcome == vinco::Outcome::waiting || a.outcome == vinco::Outcome::busy);
    g_salon.nextRead = 0;
}
void salonTry() {
    const Look* const l = salonChosen();
    if (!l) return;
    salonAnswer(salon::isIn(g_salon.now, l->goods) ? salon::takeOff(l->goods, l->name) : salon::wear(l->goods, l->name));
}
bool salonBack() {  // BACK TO OWN LOOK: false, there was nothing of these pages on
    if (!salon::changed()) return false;
    salonAnswer(salon::ownAgain());
    return true;
}
View salonView() { return salonPage() ? kWhole : studioview::viewOf(0.62f, 0.70f); }
void salonTick() {  // from tick(), also when no page is open
    if (g_place >= pages()) return setPlace(2);
    static bool was = false;
    if (const bool is = salon::busy(); is != std::exchange(was, is) && !is && salonPage() >= 0) say(salon::last()), g_salon.nextRead = 0;
}

void salonRow(const Rect& row, int page) {  // the left column, below the seven places
    using namespace vhhub;
    const bool on = page == salonPage();
    softR(row, on ? vhui::kSelected : vhui::kCardAlt, 8);
    if (on) softFrame(row, vhui::kMint, 8);
    numberDot(row.x + 8, row.y + std::floor((row.h - 24) / 2), 24, kPlaces + page + 1, on);
    int count = 0;
    std::string first;
    for (const salon::Piece& p : g_salon.now) {
        const salon::Place* const place = salon::placeOf(p.category);
        if (!place || static_cast<int>(place->page) != page) continue;
        if (!count++) first = salonName(p.goods);
    }
    const float tx = row.x + 40, w = row.x + row.w - 8 - tx;
    TC(kPageName[page], tx, row.y + row.h / 2 - 19, 18, 12, vhui::kMuted);
    TC(fit(count ? first + (count > 1 ? "  +" + std::to_string(count - 1) : std::string()) : std::string(g_salon.readable ? "nothing on" : "cannot be read"), w, 13.f), tx, row.y + row.h / 2 - 1, 18, 13,
       count ? vhui::kText : vhui::kDimText);
    hitW(row, H_PLACE + kPlaces + page);
}
void salonRight(const Rect& r) {
    using namespace vhhub;
    Salon& s = g_salon;
    panel(r);
    const float x = r.x + 16, w = r.w - 32;
    float y = r.y + 16;
    numberDot(x, y, 26, g_place + 1, true);
    TC(kPageName[std::clamp(salonPage(), 0, 1)], x + 36, y, 26, 19, vhui::kText);
    TC(num(static_cast<int>(s.items.size())) + " looks", x + w, y, 26, 12, vhui::kMuted, 2);
    y += 40;
    const std::vector<int> lists = salonLists();
    float cx = x;
    for (size_t i = 0; i < lists.size(); ++i) {
        const std::string label = std::string(vhlang::tr(std::string(salon::kLists[lists[i]].title))) + "  " + num(s.count[lists[i]]);
        const float cw = std::min(w, std::ceil(letters(label, 12.5f) + 28));
        if (cx > x && cx + cw > x + w) cx = x, y += 38;
        const Rect b{cx, y, cw, 30};
        const bool on = lists[i] == salonOpenList();
        softR(b, on ? alpha(vhui::kMint, 0x38) : vhui::kTrack, 15);
        TC(vhlang::Shown{label}, b.x + cw / 2, b.y, 30, 12.5f, on ? vhui::kMint : vhui::kSoft, 1);
        hitW(b, H_CAT + static_cast<int>(i));
        cx += cw + 8;
    }
    y += 42;
    const bool typing = g_searchOn.load();
    const std::string text = searchText();
    const Rect f{x, y, w, 36};
    softR(f, 0x0E1723FF, 8);
    softFrame(f, typing ? vhui::kMint : vhui::kLine, 8);
    if (text.empty() && !typing) TC("Find a look  (NUM /)", f.x + 14, f.y, f.h, 13, vhui::kDimText);
    else TC(vhui::typedText(text, 14, f.w - 52, typing && (GetTickCount64() / 500) % 2 == 0), f.x + 14, f.y, f.h, 14, vhui::kText);
    hitW(f, H_SEARCH);
    y += 48;
    const float footY = r.y + r.h - 32, gap = 6.f, ch = std::floor((footY - 10 - y - (kLookRows - 1) * gap) / kLookRows), cw = std::floor((w - gap) / kLookCols);
    const int n = static_cast<int>(s.items.size()), rows = (n + kLookCols - 1) / kLookCols;
    s.first = std::clamp(s.first, 0, std::max(0, rows - kLookRows));
    for (int i = s.first * kLookCols; i < std::min(n, (s.first + kLookRows) * kLookCols); ++i) {
        const Look& l = s.all[static_cast<size_t>(s.items[static_cast<size_t>(i)])];
        const Rect card{x + static_cast<float>(i % kLookCols) * (cw + gap), y + static_cast<float>(i / kLookCols - s.first) * (ch + gap), cw, ch};
        const bool on = i == s.sel, worn = salon::isIn(s.now, l.goods);
        softR(card, on ? vhui::kSelected : vhui::kCardAlt, 8);
        if (on) softFrame(card, vhui::kMint, 8);
        T(fit(l.name, cw - (worn ? 60.f : 20.f), 13.f), card.x + 10, card.y + ch / 2 - (l.variant.empty() ? 8 : 17), 13, on ? vhui::kText : vhui::kSoft);
        if (!l.variant.empty()) T(fit(l.variant, cw - 20, 12.f), card.x + 10, card.y + ch / 2 + 2, 12, vhui::kMuted);
        if (worn) TC("ON", card.x + cw - 10, card.y + 6, 18, 12, vhui::kMint, 2);
        hitW(card, H_CARD + i);
    }
    if (!n) TC(s.ready ? "Nothing in this list." : "The game's list is being read ...", x + w / 2, y + 60, 22, 14, vhui::kMuted, 1);
    if (n) T(num(s.sel + 1) + " of " + num(n), x, footY, 12, vhui::kMuted);
}
void salonMiddle(const Lay& l, const Embed& e) {
    using namespace vhhub;
    const Look* const c = salonChosen();
    if (!e.live) {
        panel({l.mid.x, l.mid.y, l.mid.w, l.bar.y - 12 - l.mid.y});
        TC("There are no pictures of hairstyles and tattoos. LIVE shows them on your character.", l.mid.x + l.mid.w / 2, l.mid.y + l.mid.h / 2 - 60, 24, 15, vhui::kMuted, 1);
    }
    const vhlang::Shown text = fit(g_status, l.bar.w - 60, 13.f);
    const float sw = std::min(l.bar.w, wide(text, 13.f) + 36);
    const Rect st{std::floor(l.bar.x + (l.bar.w - sw) / 2), l.bar.y - (e.live ? 40.f : 52.f), std::floor(sw), 28};
    softR(st, e.live ? kOverGame : vhui::kCardAlt, 14);
    TC(text, st.x + st.w / 2, st.y, 28, 13, g_statusBusy ? vhui::kAmber : vhui::kSoft, 1);
    const Rect& b = l.bar;
    softR(b, e.live ? kOverGame : vhui::kCardAlt, 12);
    softFrame(b, vhui::kLine, 12);
    if (!c) return TC("Nothing chosen.", b.x + 24, b.y, b.h, 15, vhui::kMuted);
    const Rect act{b.x + b.w - 178, b.y + (b.h - 44) / 2, 160, 44}, undo{act.x - 122, act.y, 110, 44};
    const bool worn = salon::isIn(g_salon.now, c->goods);
    if (salon::busy() || dresser::busy()) softR(act, vhui::kTrack, 8), TC("LOADING ...", act.x + act.w / 2, act.y, act.h, 14, vhui::kAmber, 1);
    else vhui::button(act, worn ? "TAKE OFF" : "TRY ON", vhui::kPrimary, 14.5f);
    hitW(act, H_TRY);
    softR(undo, vhui::kTrack, 8);
    TC("UNDO", undo.x + undo.w / 2, undo.y, undo.h, 14, salon::steps() ? vhui::kText : vhui::kDimText, 1);
    hitW(undo, H_UNDO);
    const float room = undo.x - 16 - (b.x + 24);
    T(fit(c->name, room, 19.f), b.x + 24, b.y + 22, 19, vhui::kText);
    T(fit((c->variant.empty() ? std::string() : c->variant + "  \xC2\xB7  ") + salon::kLists[c->list].title, room, 13.f), b.x + 24, b.y + 54, 13, vhui::kMuted);
}
void salonDraw(const Lay& l, const Embed& e) {
    salonRead(), salonBuild();
    salonMiddle(l, e);
    drawLeft(l.left, e);
    salonRight(l.right);
}
bool salonClick(int arg) {  // true: it was for one of these pages
    if (salonPage() < 0) return false;
    Salon& s = g_salon;
    if (arg == H_TRY) return salonTry(), true;
    if (arg == H_UNDO) return salonAnswer(salon::undo()), true;
    if (arg >= H_CARD) {
        const int i = arg - H_CARD;
        if (i >= static_cast<int>(s.items.size())) return true;
        if (i == s.sel) salonTry();
        else s.sel = i;
        return true;
    }
    if (arg >= H_DOT) return true;
    if (arg >= H_CAT) return s.open[std::clamp(salonPage(), 0, 1)] = arg - H_CAT, s.sel = s.first = 0, true;
    return false;
}
bool salonInput(int wheel) {  // the keys and the wheel of the list; true: they are taken
    if (salonPage() < 0) return false;
    Salon& s = g_salon;
    if (take(actNextPart)) {
        const int n = static_cast<int>(salonLists().size());
        int& open = s.open[std::clamp(salonPage(), 0, 1)];
        open = n ? (open + 1) % n : 0, s.sel = s.first = 0;
    }
    const int n = static_cast<int>(s.items.size());
    const int move = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0) + ((take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0)) * kLookCols;
    if (move && n) {
        s.sel = std::clamp(s.sel + move, 0, n - 1);
        const int row = s.sel / kLookCols;
        s.first = std::clamp(s.first, row - kLookRows + 1, row);
    }
    if (take(actRowKey)) salonAnswer(salon::undo());  // NUM -: the colours of a piece on the other pages
    if (take(actChoose)) salonTry();
    if (wheel) s.first = std::max(0, s.first + (wheel > 0 ? -1 : 1));  // the end of the list is looked at while it is drawn
    return true;
}
}  // namespace wstudio
