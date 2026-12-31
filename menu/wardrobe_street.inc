// The page "Street clothes" of the wardrobe studio (2026-12-27): gloves, rings, belts, holsters, body armour and whatever else passers-by and
// people at work wear and no shop has. The last place, on the same screen, with the same camera, sets and way back as the clothes. Included
// by vehicle_studio.inc behind wardrobe_salon.inc.
//
// It is CLOSED (vinco::street::allowed()) until the word "streetclothes" of the release test has been answered. Nothing is read when the page
// opens: READ MORE PEOPLE does, five of them, one after the other (features/street.h). The game has no words for most of these pieces, so
// their names are made from the kind, a number, the colour when it is known, and who wears it. There are no pictures of them.
namespace wstudio {
namespace street = vinco::street;
constexpr int kReadAtOnce = 5;
struct Street {
    std::vector<int> items;       // places in street::found().items(): the open list, what the search finds
    std::vector<uint32_t> drawn;  // the goods of ITEMS as drawn last
    std::string kind;             // the open list, by its title
    unsigned version = ~0u, rev = ~0u;
    int sel = 0, first = 0;
    bool woman = false;
} g_street;

View streetView() { return kWhole; }
bool streetInShop(uint32_t goods) { return g_byHash.count(goods) != 0; }
std::string streetWords(uint32_t goods) { return vinco::goods::wordsFor(goods); }
void streetKnow() {  // the people of the library that ships with the menu and what was found since: seen in the game, all of them
    if (street::knows() || !g_catalogLogger) return;
    if (g_byHash.empty()) build();
    std::vector<street::Known> library;
    for (const auto& [key, name] : g_catalogLogger->DictionaryEntries("ped", "spawn_key64"))
        if (street::crowdOf(street::modelNameIn(name)) >= 0 && g_catalogLogger->Contains("ped", "spawn_key64", key)) library.push_back({key, name});
    logLine(("VINCO: street clothes: " + std::to_string(library.size()) + " passers-by of the library can be read").c_str());
    street::know(std::move(library), streetInShop, streetWords);
}
void streetBuild() {
    Street& s = g_street;
    const unsigned rev = g_searchRev.load();
    const auto& found = street::found();
    const auto& kinds = found.kinds();
    if (std::none_of(kinds.begin(), kinds.end(), [&](const street::Kind& k) { return s.kind == k.title; })) s.kind = kinds.empty() ? "" : kinds.front().title, s.version = ~0u;
    if (s.version == street::version() && s.rev == rev && s.woman == !male()) return;
    const uint32_t was = s.sel >= 0 && static_cast<size_t>(s.sel) < s.drawn.size() ? s.drawn[static_cast<size_t>(s.sel)] : 0;
    s.version = street::version(), s.rev = rev, s.woman = !male();
    std::vector<std::string> words;
    std::istringstream in(searchText());
    for (std::string w; in >> w;) words.push_back(w);
    s.items.clear(), s.drawn.clear();
    for (size_t i = 0; i < found.items().size(); ++i) {
        const street::Item& item = found.items()[i];
        if (s.kind != item.kind) continue;
        const std::string hay = textcore::searchable(street::nameOf(item) + " " + item.origin);
        if (std::all_of(words.begin(), words.end(), [&](const std::string& w) { return hay.find(w) != std::string::npos; })) s.items.push_back(static_cast<int>(i)), s.drawn.push_back(item.piece.goods);
    }
    const auto same = std::find(s.drawn.begin(), s.drawn.end(), was);
    s.sel = was && same != s.drawn.end() ? static_cast<int>(same - s.drawn.begin()) : 0;
    s.first = std::max(0, s.sel / kLookCols - kLookRows + 1);
}
const street::Item* streetChosen() {
    const Street& s = g_street;
    const auto& all = street::found().items();
    if (s.sel < 0 || static_cast<size_t>(s.sel) >= s.items.size()) return nullptr;
    const size_t at = static_cast<size_t>(s.items[static_cast<size_t>(s.sel)]);
    return at < all.size() ? &all[at] : nullptr;
}
std::string streetName(const street::Item& item) {  // in the language of the menu
    return vhlang::tr(std::string(item.kind)) + " " + std::to_string(item.number) + (*item.colour ? ", " + vhlang::tr(std::string(item.colour)) : std::string());
}
void streetOpen(const std::string& kind) { g_street.kind = kind, g_street.sel = g_street.first = 0, g_street.version = ~0u; }
void streetMore() {
    if (street::reading()) return street::stop(), say("The reading stops after this one.");
    streetKnow();
    if (!dresser::ready()) return say("Street clothes need game build 1.0.2.1.");
    if (street::people() && street::readSoFar() >= street::people()) return say("Everybody has been read.");
    street::more(kReadAtOnce);
    say("Reading what people wear. It takes some seconds for each of them ...", true);
}
void streetTry() {
    const street::Item* const item = streetChosen();
    if (!item) return;
    const std::string name = street::nameOf(*item);
    if (isOn(item->piece.goods)) return takeOffItem(item->piece.goods, name);
    if (dresser::busy()) return street::stop(), say("Still busy with the last piece: a moment.", true);
    const auto a = street::wear(*item);
    if (a.outcome != vinco::Outcome::waiting) return say(a.text);
    g_pending = {1, item->piece.goods, name, 0}, g_dirty = true;
    say(name + ": loading ...", true);
    g_nextRead = GetTickCount64() + 900;
}
void streetTick() {  // from tick(), also when another page is open
    static bool was = false;
    if (street::reading() && !streetPage()) street::stop();
    if (const bool is = street::reading(); is != std::exchange(was, is) && !is && streetPage()) say(num(static_cast<int>(street::found().items().size())) + " pieces found so far.");
}

void streetRow(const Rect& row) {  // the left column, below all others
    using namespace vhhub;
    const bool on = streetPage();
    softR(row, on ? vhui::kSelected : vhui::kCardAlt, 8);
    if (on) softFrame(row, vhui::kMint, 8);
    numberDot(row.x + 8, row.y + std::floor((row.h - 24) / 2), 24, pages(), on);
    int count = 0;
    std::string first;
    for (const auto& o : dresser::ours())
        if (street::isOurs(o.goods) && !count++) first = o.name;
    const float tx = row.x + 40, w = row.x + row.w - 8 - tx;
    TC("Street clothes", tx, row.y + row.h / 2 - 19, 18, 12, vhui::kMuted);
    TC(fit(count ? first + (count > 1 ? "  +" + std::to_string(count - 1) : std::string()) : std::string("nothing on"), w, 13.f), tx, row.y + row.h / 2 - 1, 18, 13, count ? vhui::kText : vhui::kDimText);
    hitW(row, H_PLACE + pages() - 1);
}
void streetRight(const Rect& r) {
    using namespace vhhub;
    Street& s = g_street;
    panel(r);
    const float x = r.x + 16, w = r.w - 32;
    float y = r.y + 16;
    numberDot(x, y, 26, g_place + 1, true);
    TC("Street clothes", x + 36, y, 26, 19, vhui::kText);
    const std::string testing = "IN TESTING";
    tag(x + w - tagW(testing), y + 3, testing, vhui::kAmber);
    y += 40;
    // Who was read, and the button for more.
    const int read = street::readSoFar(), all = street::people();
    const bool reading = street::reading();
    const Rect more{x + w - 190, y, 190, 34};
    softR(more, vhui::kTrack, 8);
    softFrame(more, reading ? vhui::kAmber : vhui::kLine, 8);
    TC(reading ? "STOP" : "READ MORE PEOPLE", more.x + more.w / 2, more.y, more.h, 12.5f, reading ? vhui::kAmber : vhui::kText, 1);
    hitW(more, H_MORE);
    const std::string who = street::readingWho();
    TC(fit(who.empty() ? all ? num(read) + " of " + num(all) + " people" : std::string("Nobody read yet") : who + " ...", w - 206, 13.f), x, more.y, more.h, 13, who.empty() ? vhui::kMuted : vhui::kAmber);
    y += 46;
    const auto& kinds = street::found().kinds();
    float cx = x;
    for (size_t i = 0; i < kinds.size(); ++i) {
        const std::string label = std::string(vhlang::tr(std::string(kinds[i].title))) + "  " + num(kinds[i].count);
        const float cw = std::min(w, std::ceil(letters(label, 12.5f) + 28));
        if (cx > x && cx + cw > x + w) cx = x, y += 34;
        const Rect b{cx, y, cw, 28};
        const bool on = s.kind == kinds[i].title;
        softR(b, on ? alpha(vhui::kMint, 0x38) : vhui::kTrack, 14);
        TC(vhlang::Shown{label}, b.x + cw / 2, b.y, 28, 12.5f, on ? vhui::kMint : vhui::kSoft, 1);
        hitW(b, H_CAT + static_cast<int>(i));
        cx += cw + 6;
    }
    if (!kinds.empty()) y += 38;
    const bool typing = g_searchOn.load();
    const std::string text = searchText();
    const Rect f{x, y, w, 36};
    softR(f, 0x0E1723FF, 8);
    softFrame(f, typing ? vhui::kMint : vhui::kLine, 8);
    if (text.empty() && !typing) TC("Find a piece  (NUM /)", f.x + 14, f.y, f.h, 13, vhui::kDimText);
    else TC(vhui::typedText(text, 14, f.w - 52, typing && (GetTickCount64() / 500) % 2 == 0), f.x + 14, f.y, f.h, 14, vhui::kText);
    hitW(f, H_SEARCH);
    y += 46;
    // The chips above take what they need, so the cards share the rest and the wheel does what does not fit.
    const float footY = r.y + r.h - 32, gap = 6.f, ch = 46.f, cw = std::floor((w - gap) / kLookCols);
    const int n = static_cast<int>(s.items.size()), rows = (n + kLookCols - 1) / kLookCols, fits = std::clamp(static_cast<int>((footY - 10 - y + gap) / (ch + gap)), 1, kLookRows);
    s.first = std::clamp(s.first, 0, std::max(0, rows - fits));
    const auto& items = street::found().items();
    for (int i = s.first * kLookCols; i < std::min(n, (s.first + fits) * kLookCols); ++i) {
        const street::Item& item = items[static_cast<size_t>(s.items[static_cast<size_t>(i)])];
        const Rect card{x + static_cast<float>(i % kLookCols) * (cw + gap), y + static_cast<float>(i / kLookCols - s.first) * (ch + gap), cw, ch};
        const bool on = i == s.sel, worn = isOn(item.piece.goods);
        softR(card, on ? vhui::kSelected : vhui::kCardAlt, 8);
        if (on) softFrame(card, vhui::kMint, 8);
        T(vhui::cutTo(vhlang::Shown{streetName(item)}, 13.f, cw - (worn ? 60.f : 20.f)), card.x + 10, card.y + 6, 13, on ? vhui::kText : vhui::kSoft);
        T(fit(item.origin, cw - 20, 12.f), card.x + 10, card.y + 25, 12, vhui::kMuted);
        if (worn) TC("ON", card.x + cw - 10, card.y + 6, 18, 12, vhui::kMint, 2);
        hitW(card, H_CARD + i);
    }
    if (!n) TC(reading ? "The first pieces follow in a moment ..." : kinds.empty() ? "READ MORE PEOPLE fills this list." : "Nothing in this list.", x + w / 2, y + 60, 22, 14, vhui::kMuted, 1);
    if (n) T(num(s.sel + 1) + " of " + num(n), x, footY, 12, vhui::kMuted);
}
void streetMiddle(const Lay& l, const Embed& e) {
    using namespace vhhub;
    const street::Item* const c = streetChosen();
    if (!e.live) {
        panel({l.mid.x, l.mid.y, l.mid.w, l.bar.y - 12 - l.mid.y});
        TC("There are no pictures of these pieces. LIVE shows them on your character.", l.mid.x + l.mid.w / 2, l.mid.y + l.mid.h / 2 - 60, 24, 15, vhui::kMuted, 1);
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
    const Rect act{b.x + b.w - 178, b.y + (b.h - 44) / 2, 160, 44};
    if (dresser::busy()) softR(act, vhui::kTrack, 8), TC("LOADING ...", act.x + act.w / 2, act.y, act.h, 14, vhui::kAmber, 1);
    else vhui::button(act, isOn(c->piece.goods) ? "TAKE OFF" : "TRY ON", vhui::kPrimary, 14.5f);
    hitW(act, H_TRY);
    const float room = act.x - 16 - (b.x + 24);
    T(vhui::cutTo(vhlang::Shown{streetName(*c)}, 19.f, room), b.x + 24, b.y + 22, 19, vhui::kText);
    const bool armour = std::string_view(c->kind) == "Body armor";
    T(fit(armour ? "Only a look: it does not protect you" : c->origin, room, 13.f), b.x + 24, b.y + 54, 13, vhui::kMuted);
}
void streetDraw(const Lay& l, const Embed& e) {
    streetKnow(), streetBuild();
    streetMiddle(l, e);
    drawLeft(l.left, e);
    streetRight(l.right);
}
bool streetClick(int arg) {  // true: it was for this page
    if (!streetPage()) return false;
    Street& s = g_street;
    if (arg == H_MORE) return streetMore(), true;
    if (arg == H_TRY) return streetTry(), true;
    if (arg >= H_CARD) {
        const int i = arg - H_CARD;
        if (i >= static_cast<int>(s.items.size())) return true;
        if (i == s.sel) streetTry();
        else s.sel = i;
        return true;
    }
    if (arg >= H_DOT) return true;
    if (arg >= H_CAT) {
        const auto& kinds = street::found().kinds();
        if (const size_t i = static_cast<size_t>(arg - H_CAT); i < kinds.size()) streetOpen(kinds[i].title);
        return true;
    }
    return false;
}
bool streetInput(int wheel) {  // the keys and the wheel of the list; true: they are taken
    if (!streetPage()) return false;
    Street& s = g_street;
    if (take(actNextPart)) {
        const auto& kinds = street::found().kinds();
        const auto at = std::find_if(kinds.begin(), kinds.end(), [&](const street::Kind& k) { return s.kind == k.title; });
        if (!kinds.empty()) streetOpen(at == kinds.end() || at + 1 == kinds.end() ? kinds.front().title : (at + 1)->title);
    }
    const int n = static_cast<int>(s.items.size());
    const int move = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0) + ((take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0)) * kLookCols;
    if (move && n) {
        s.sel = std::clamp(s.sel + move, 0, n - 1);
        const int row = s.sel / kLookCols;
        s.first = std::clamp(s.first, row - 5, row);
    }
    if (take(actRowKey)) streetMore();  // NUM -
    if (take(actChoose)) streetTry();
    if (wheel) s.first = std::max(0, s.first + (wheel > 0 ? -1 : 1));  // the end of the list is looked at while it is drawn
    return true;
}
}  // namespace wstudio
