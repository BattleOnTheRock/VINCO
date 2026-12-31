// MODS > Library > Order of loading (2026-12-25): the mods that are switched on, numbered as they are loaded. The rules and the words are
// in menu/mod_order.h, the file in mod_order_file.inc. Pulled in by mod_library.inc where the lists are drawn. In testing.
struct OrderView {
    ULONGLONG at = 0;
    vhmods::Order of;
    std::vector<vhmods::Orderable> mods;
    vhmods::Arranged now;
    bool loaded = true, othersLoaded = true;
} g_order;
std::string g_orderKey;                    // the chosen row
int g_orderFirst = 0;                      // the first row on screen
std::string g_orderTyped;                  // under g_searchLock, as the search
std::atomic<bool> g_orderDone{false};      // Enter was pressed
struct { std::string key; float from = 0; bool moves = false; int to = 0; ULONGLONG scrolled = 0; } g_orderDrag;  // a row held with the mouse
#define kOrderTop (kY + kStripH + 8)      // the page has two looks: its places change with them
#define kOrderW (kMidW - 12)
constexpr int kOrderRows = 9;              // rows of kRowPitch that fit in
const OrderView& orderView() {
    const vhmods::Order& order = orderNow();
    const ULONGLONG now = GetTickCount64();
    if (g_order.at && now - g_order.at < 300 && g_order.of == order) return g_order;
    g_order.at = now, g_order.of = order;
    g_order.mods = orderables();
    g_order.now = vhmods::arrange(g_order.mods, order);
    g_order.loaded = loadedInOrder(g_order.mods, g_order.now, &g_order.othersLoaded);
    return g_order;
}
size_t orderRowOf(const OrderView& v, const std::string& key) {  // its place on the page, from 0
    for (size_t i = 0; i < v.now.shown.size(); ++i)
        if (v.mods[v.now.shown[i]].key == key) return i;
    return 0;
}
void selectOrderRow(int row) {
    const OrderView& v = orderView();
    const int n = static_cast<int>(v.now.shown.size());
    if (n == 0) return;
    row = std::clamp(row, 0, n - 1);
    g_orderKey = v.mods[v.now.shown[static_cast<size_t>(row)]].key;
    if (row < g_orderFirst) g_orderFirst = row;
    if (row >= g_orderFirst + kOrderRows) g_orderFirst = row - kOrderRows + 1;
}
// The chosen mod gets the number the player wants; when it cannot stand there, it is said why.
void orderMoveTo(const std::string& key, size_t number) {
    const OrderView v = orderView();
    if (v.now.shown.empty()) return;
    const size_t me = v.now.shown[orderRowOf(v, key)];
    const size_t was = v.now.places[me].number;
    number = std::clamp<size_t>(number, 1, v.now.shown.size());
    if (v.mods[me].key != key || number == was) return;
    if (!setPlayerOrder(vhmods::putAt(v.mods, v.of, me, number))) return;
    g_order.at = 0;
    const OrderView& after = orderView();
    const vhmods::Place& p = after.now.places[me];
    selectOrderRow(static_cast<int>(p.number) - 1);
    if (p.number == number) return;
    const auto words = vhmods::placeInWords(after.mods, after.now, me);
    const auto lua = std::count_if(v.now.shown.begin(), v.now.shown.end(), [&v](size_t i) { return !v.mods[i].last; });
    if (v.mods[me].last) notify(after.mods[me].name + ": number " + std::to_string(p.number) + ". Mods of this kind start after every Lua mod.");
    else if (p.moved && !words.empty()) notify(after.mods[me].name + ": number " + std::to_string(p.number) + ". " + words[0]);
    else if (number > static_cast<size_t>(lua)) notify(after.mods[me].name + ": number " + std::to_string(p.number) + ". The mods below it are no Lua mods and start after them.");
    else notify(after.mods[me].name + ": number " + std::to_string(p.number) + ". The mods that need it come after it.");
}
void startOrderTyping() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    g_orderTyped.clear();
    g_orderDone = false, g_orderTyping = true;
}
void takeOrderTyped() {  // Enter was pressed in the number field
    if (!g_orderDone.exchange(false)) return;
    std::string typed;
    { std::lock_guard<std::mutex> lock(g_searchLock); typed.swap(g_orderTyped); }
    if (!typed.empty()) orderMoveTo(g_orderKey, static_cast<size_t>(std::atoi(typed.c_str())));
}
void loadInOrder() {
    readOrder();
    g_luaReload = true;
    notify("The mods are loaded again in your order");
}
void normalOrder() {
    if (orderNow().empty()) return notify("Your mods are in the normal order already");
    if (setPlayerOrder({})) g_order.at = 0, notify("The normal order is back. It counts from the next loading");
}
// For the report: every mod that is on with its number, and why it stands there.
std::string orderReport() {
    g_order.at = 0;
    const OrderView& v = orderView();
    std::string text = std::string("\nOrder of loading: ") + (g_orderFile.unread ? "VINCO_ModOrder.txt cannot be read now" : v.of.empty() ? "the normal one, by the names of the folders" : "set by the player") +
                       (v.loaded ? "" : "; changed since the mods were loaded") + "\n";
    for (const size_t i : v.now.shown) {
        text += "  " + std::to_string(v.now.places[i].number) + "  " + v.mods[i].name + "  " + v.mods[i].key + (v.mods[i].last ? "  (started once, after the Lua mods)" : "") + "\n";
        for (const std::string& line : vhmods::placeInWords(v.mods, v.now, i)) text += "      " + line + "\n";
    }
    return text;
}

struct OrderWords { std::string text; uint32_t colour = 0; };
OrderWords orderWords(const OrderView& v, size_t i) {  // the second line of a row
    const vhmods::Orderable& m = v.mods[i];
    if (m.last) return {"Loaded when the game starts, right after the Lua mods.", vhui::kBlue};
    const int e = entryOfFolder(m.key);
    if (e >= 0 && (g_ix.entries[static_cast<size_t>(e)].failed || g_ix.entries[static_cast<size_t>(e)].waits)) {
        const vhmods::Entry& entry = g_ix.entries[static_cast<size_t>(e)];
        return {(entry.failed ? "Off: " : "") + (entry.failed ? vhmods::scrubPaths(entry.error) : whyInWords(entry)), entry.failed ? vhui::kRed : vhui::kAmber};
    }
    const auto words = vhmods::placeInWords(v.mods, v.now, i);
    if (!words.empty()) return {words[0], v.now.places[i].moved ? vhui::kAmber : v.now.places[i].late ? vhui::kBlue : vhui::kSoft};
    return {e >= 0 ? g_ix.entries[static_cast<size_t>(e)].summary : std::string(), vhui::kMuted};
}
void drawOrderRow(const OrderView& v, size_t place, size_t shownAs, float y, bool held) {  // SHOWN_AS: the number it shows
    const size_t i = v.now.shown[place];
    const vhmods::Orderable& m = v.mods[i];
    const Rect r{kMidX, y, kOrderW, kRowH};
    const bool chosen = m.key == g_orderKey;
    softR(r, chosen || held ? vhui::kSelected : mouseIn(r) && g_orderDrag.key.empty() ? vhui::kCardAlt : vhui::kCard, vhui::kRadCard);
    if (chosen || held) softFrame(r, vhhub::alpha(vhui::kMint, 0xB0), vhui::kRadCard);
    for (int line = 0; line < 3; ++line) vhhub::R(r.x + 10, r.y + 28 + static_cast<float>(line) * 6, 12, 2, vhui::kDimText);  // the grip
    const Rect number{r.x + 32, r.y + 12, 54, 46};
    const bool typing = chosen && g_orderTyping.load();
    softR(number, typing ? vhui::kSelected : vhui::kTrack, vhui::kRadControl);
    if (typing || mouseIn(number)) softFrame(number, typing ? vhui::kMint : vhui::kLine, vhui::kRadControl);
    if (typing) {
        std::string typed;
        { std::lock_guard<std::mutex> lock(g_searchLock); typed = g_orderTyped; }
        TC(vhui::typedText(typed, 18, number.w - 8, caretOn()), number.x + number.w / 2, number.y, number.h, 18, vhui::kMint, 1);
    } else TC(std::to_string(shownAs), number.x + number.w / 2, number.y, number.h, 18, m.last ? vhui::kBlue : vhui::kText, 1);
    if (!held) hit(r, C_ORDER_ROW, static_cast<int>(place)), hit(number, C_ORDER_NUMBER, static_cast<int>(place));
    float right = r.x + r.w - 14;
    for (const int down : {1, 0}) {
        const Rect b{right - 34, r.y + 18, 34, 34};
        const bool can = down ? place + 1 < v.now.shown.size() : place > 0;
        softR(b, mouseIn(b) && can ? vhui::kSelected : vhui::kCardAlt, vhui::kRadControl);
        for (int line = 0; line < 6; ++line) {  // an arrow head
            const float w = static_cast<float>(down ? 6 - line : line + 1) * 2;
            vhhub::R(b.x + 17 - w / 2, b.y + 14 + static_cast<float>(line), w, 1, can ? vhui::kSoft : vhui::kLine);
        }
        if (!held && can) hit(b, down ? C_ORDER_DOWN : C_ORDER_UP, static_cast<int>(place));
        right -= 40;
    }
    right -= 4;
    if (m.last) right = chipLeft(right, r.y + 23, 24, vhui::kBlue, "Game start") - 8;
    else if (v.now.places[i].moved) right = chipLeft(right, r.y + 23, 24, vhui::kAmber, "Held back") - 8;
    else if (v.now.places[i].late) right = chipLeft(right, r.y + 23, 24, vhui::kBlue, "New") - 8;
    const float x = r.x + 100, w = right - x - 8;
    const OrderWords words = orderWords(v, i);
    T(fit(m.name, w, 15.5f), x, r.y + 13, 15.5f, vhui::kText);
    T(fit(words.text, w, 12.5f), x, r.y + 40, 12.5f, words.colour);
}
void drawOrder() {
    const OrderView& v = orderView();
    const int n = static_cast<int>(v.now.shown.size());
    const size_t sel = orderRowOf(v, g_orderKey);
    if (n > 0) g_orderKey = v.mods[v.now.shown[sel]].key;
    T("Order of loading", kMidX + 4, kY + 4, 20, vhui::kText);
    T(fit("Number 1 is loaded first. Drag a row, use the arrows, or click its number and type another one.", kMidW - 20, 12.5f), kMidX + 4, kY + 32, 12.5f, vhui::kMuted);
    g_orderFirst = std::clamp(g_orderFirst, 0, std::max(0, n - kOrderRows));
    float mx = 0, my = 0;
    const bool drags = g_orderDrag.moves && mouseRef(mx, my);
    size_t held = SIZE_MAX;
    if (drags) held = orderRowOf(v, g_orderDrag.key);
    for (int k = g_orderFirst; k < n - (drags ? 1 : 0); ++k) {  // the others, with a gap where the held one would fall
        const int at = drags && static_cast<size_t>(k) >= held ? k + 1 : k;
        const int slot = (drags && k >= g_orderDrag.to ? k + 1 : k) - g_orderFirst;
        if (slot >= kOrderRows) break;
        drawOrderRow(v, static_cast<size_t>(at), static_cast<size_t>(slot + g_orderFirst) + 1, kOrderTop + static_cast<float>(slot) * kRowPitch, false);
    }
    if (drags) {
        softFrame({kMidX, kOrderTop + static_cast<float>(g_orderDrag.to - g_orderFirst) * kRowPitch, kOrderW, kRowH}, vhui::kMint, vhui::kRadCard);
        drawOrderRow(v, held, static_cast<size_t>(g_orderDrag.to) + 1, std::clamp(my - kRowH / 2, kOrderTop - 10, kY + kH - kRowH), true);
    }
    scrollBar({kMidX, kOrderTop, kMidW, kOrderRows * kRowPitch - (kRowPitch - kRowH)}, static_cast<float>(g_orderFirst) * kRowPitch, static_cast<float>(n) * kRowPitch);
    if (n == 0) T("No mod is switched on.", kMidX + 20, kOrderTop + 24, 14, vhui::kMuted);

    const Rect c{kRightX, kY, kRightW, kH};
    column(c);
    const float x = c.x + 22, cw = c.w - 44;
    float y = c.y + 24;
    const auto words = [&](const std::string& text, float px, uint32_t colour, size_t most) {
        for (const auto& line : wrap(text, cw, px, most)) T(line, x, y, px, colour), y += px * 1.55f;
    };
    if (n > 0) {
        const size_t i = v.now.shown[sel];
        T(fit(v.mods[i].name, cw, 20), x, y, 20, vhui::kText);
        y += 32;
        T("Number " + std::to_string(sel + 1) + " of " + std::to_string(n), x, y, 13, vhui::kMint);
        y += 26;
        auto why = vhmods::placeInWords(v.mods, v.now, i);
        const OrderWords first = orderWords(v, i);
        if (v.mods[i].last) {
            why = {"It is no Lua mod: it is loaded when the game starts, right after the Lua mods. Its number counts among the mods of its kind only, from the next start of the game."};
            if (!v.mods[i].note.empty()) why.push_back(vhmods::scrubPaths(v.mods[i].note));
        }
        else if (first.colour == vhui::kRed || (first.colour == vhui::kAmber && !v.now.places[i].moved)) why.insert(why.begin(), first.text);
        if (g_ix.bundles.count(v.mods[i].key)) why.push_back("It is a bundle: its parts keep their own order inside it.");
        if (why.empty()) why.push_back("Nothing holds it: it stands where you put it.");
        for (const std::string& line : why) words(line, 13, v.now.places[i].moved && &line == &why[0] ? vhui::kAmber : vhui::kSoft, 4), y += 4;
    }
    const float by = c.y + c.h - 148;
    y = std::max(y + 12, c.y + 236);
    vhui::kicker("What the order decides", x, y), y += 22;
    words("Who is loaded first, who comes first in every tick, who hears an event first, who is asked first when you talk to somebody, and which of two mods that exclude each other runs. "
          "What a later one draws lies on top, and when two set the same thing, the later one wins.", 12.5f, vhui::kMuted, 8);
    y += 10;
    vhui::kicker("What it does not decide", x, y), y += 22;
    words("What a mod needs is always loaded before it, whatever its number. The list of the library and what your mods saved stay as they are.", 12.5f, vhui::kMuted, 5);
    const bool all = v.loaded && v.othersLoaded;
    const std::string state = g_orderFile.unread ? "VINCO_ModOrder.txt cannot be read just now: the order known so far stays."
                              : !v.loaded ? "Changed: it counts from the next loading, or now with the button below."
                              : !v.othersLoaded ? "Changed: mods that are loaded when the game starts follow at the next start."
                              : v.of.empty() ? "Your mods run in the normal order, by the names of their folders." : "Your mods run in this order.";
    y = by - 40;
    words(state, 12.5f, all && !g_orderFile.unread ? vhui::kGreen : vhui::kAmber, 2);
    const Rect load{x, by, cw, 42}, normal{x, by + 50, cw, 36};
    vhui::button(load, "LOAD AGAIN IN THIS ORDER", v.loaded ? vhui::kOutline : vhui::kPrimary, 12.5f);
    hit(load, C_ORDER_LOAD);
    vhui::button(normal, "BACK TO THE NORMAL ORDER", vhui::kQuiet, 11.5f);
    if (!v.of.empty()) hit(normal, C_ORDER_NORMAL);
    T(fit("Kept in VINCO_ModOrder.txt beside the menu. In testing.", cw, 12), x, by + 98, 12, vhui::kDimText);
}
void orderInput(int dy, int dx, bool run, bool load, bool normal, int wheel) {
    const OrderView& v = orderView();
    const int n = static_cast<int>(v.now.shown.size());
    takeOrderTyped();
    if (n == 0) return;
    const int sel = static_cast<int>(orderRowOf(v, g_orderKey));
    if (!g_orderDrag.key.empty()) {
        float x = 0, y = 0;
        if (keyDownRaw(VK_LBUTTON) && mouseRef(x, y)) {
            if (std::abs(y - g_orderDrag.from) > 8) g_orderDrag.moves = true;
            const ULONGLONG now = GetTickCount64();
            if (g_orderDrag.moves && now - g_orderDrag.scrolled > 140) {  // at the edge the list goes on
                const int by = y < kOrderTop + 14 ? -1 : y > kOrderTop + kOrderRows * kRowPitch - 14 ? 1 : 0;
                if (by) g_orderDrag.scrolled = now, g_orderFirst = std::clamp(g_orderFirst + by, 0, std::max(0, n - kOrderRows));
            }
            g_orderDrag.to = std::clamp(g_orderFirst + static_cast<int>(std::floor((y - kOrderTop) / kRowPitch)), g_orderFirst, std::min(n, g_orderFirst + kOrderRows) - 1);
        } else {
            const auto drag = std::exchange(g_orderDrag, {});
            if (drag.moves) orderMoveTo(drag.key, static_cast<size_t>(drag.to) + 1);
        }
        return;
    }
    if (dy || dx || run || load || normal || wheel) g_orderTyping = false;
    if (wheel) {
        g_orderFirst = std::clamp(g_orderFirst - wheel, 0, std::max(0, n - kOrderRows));
        selectOrderRow(std::clamp(sel, g_orderFirst, std::min(n, g_orderFirst + kOrderRows) - 1));
    }
    if (dy) selectOrderRow(sel + dy);
    if (dx) orderMoveTo(g_orderKey, static_cast<size_t>(std::clamp(sel + dx, 0, n - 1)) + 1);
    if (run) startOrderTyping();
    if (load) activateOption(MODS_LIBRARY_P, ROW_ORDER_LOAD);
    else if (normal) activateOption(MODS_LIBRARY_P, ROW_ORDER_NORMAL);
}
void orderClick(int code, int index, float y) {
    if (code == C_ORDER_LOAD) return activateOption(MODS_LIBRARY_P, ROW_ORDER_LOAD);
    if (code == C_ORDER_NORMAL) return activateOption(MODS_LIBRARY_P, ROW_ORDER_NORMAL);
    selectOrderRow(index);
    if (code == C_ORDER_NUMBER) startOrderTyping();
    else if (code == C_ORDER_UP) orderMoveTo(g_orderKey, static_cast<size_t>(std::max(1, index)));
    else if (code == C_ORDER_DOWN) orderMoveTo(g_orderKey, static_cast<size_t>(index) + 2);
    else g_orderDrag = {g_orderKey, y, false, index, 0};
}
