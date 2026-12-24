// INVENTORY: the pages "Give Items" and "Customize Weapon". What they show comes out of the running game's list (menu/game/goods.h); the
// texts about single goods are put together here in the player's language, because they mix our words with the game's.
namespace goodsrows {
// The rows of a page, each with its key: a rebuilt page keeps the row you are on (goodspage::Stays).
struct Rows {
    std::vector<MenuRow> items;
    std::vector<uint32_t> keys;
    void push_back(MenuRow i, uint32_t goods = 0) {
        keys.push_back(goods ? goods : vinco::goods::joaat(i.caption.c_str()));
        items.push_back(std::move(i));
    }
};
// "Give Items" is made beside the page you see, over several ticks where the category is long, and takes its place when it is complete.
struct {
    bool on = false;       // one is being made
    bool passing = false;  // it says only why there is no list
    Rows rows;
    vinco::goodspage::List list;
    vinco::goodspage::Late late;
} g_next;
int g_language = -1;           // the menu's language the rows were made in
vinco::goodspage::Late g_late; // rows of the page you see that were made before all their words were there
vinco::goodspage::Stays g_itemsStay, g_gunStays;
std::vector<uint32_t> g_wmLate; // the same for the page of the gun, which is short: it is made anew as a whole
struct { uint32_t weapon = 0, slot = 0; } g_place;  // the chosen place of the last gun: it is away for a moment after a job

// A question is open about a row of this page. It is held by the row's number, so the rows stay as they are until it is answered.
bool asked(int page) { return g_confirm.open && g_confirm.page == page; }
void show(int page, vinco::goodspage::Stays& stays, const char* title, Rows rows, bool passing) {
    const size_t p = static_cast<size_t>(page);
    const bool known = p < g_book.chosen.size();  // not yet while the menu is being made
    const size_t at = stays.follow(std::move(rows.keys), known ? static_cast<size_t>(std::max(0, g_book.chosen[p])) : 0, passing);
    if (known) g_book.chosen[p] = static_cast<int>(at);
    g_book.sheets[p] = {title, std::move(rows.items)};
}

std::string say(const std::string& english) { return vhlang::tr(english); }
std::string gunSay(const std::string& english) {  // "Grip" and "Stock" mean something else in the rest of the menu
    const std::string asked = "gun: " + english, got = say(asked);
    return got == asked ? english : got;
}
MenuRow note(std::string label, std::string text) {
    MenuRow i;
    i.caption = std::move(label);
    i.help = std::move(text);
    return i;
}
// risky(), with a text that is in the player's language already. All of these rows are in testing; the menu reads that from English words.
MenuRow changesSave(MenuRow i, const std::string& risk, const std::string& text, std::string question = "") {
    i = risky(std::move(i), risk, std::move(question));
    i.help = say("WARNING - can change the rest of the game: " + risk) + " " + text;
    i.testing = true;
    return i;
}
MenuRow goodsRow(uint32_t item) {
    const std::string name = vinco::goodspage::nameOf(item), about = vinco::goodspage::aboutOf(item);
    return changesSave(buttonFor(name, [item, name] { vhports::giveItem(item, name); }), "the item goes into your inventory and so into the save; there is no undo.",
                       (about.empty() ? "" : about + " ") + say("Item " + wsHex(item) + ". In testing."), "Give " + name + "? It goes into your inventory and the save.");
}
void addGoods() {
    for (const uint32_t item : g_next.list.next()) {
        g_next.rows.push_back(goodsRow(item), item);
        g_next.late.made(g_next.rows.items.size() - 1, item);
    }
    if (g_next.list.nothing())
        g_next.rows.push_back(note("Nothing to show here", vhports::g_itemShow ? "Every item of this category is in your inventory." : "The game's list has nothing of this category."));
}
void showGoods() {
    if (!g_next.on || !g_next.list.done() || asked(ITEMS_P)) return;
    show(ITEMS_P, g_itemsStay, "Give Items", std::move(g_next.rows), g_next.passing);
    g_late = std::move(g_next.late);
    g_next = {};
}
// The words of these rows that are still being looked up: with them the page is made again.
void lateOnes() {
    for (const vinco::goodspage::Late::Row& row : g_late.come()) {
        std::vector<MenuRow>& rows = g_book.sheets[ITEMS_P].rows;
        if (row.at < rows.size()) rows[row.at] = goodsRow(row.goods), g_late.made(row.at, row.goods);
    }
    if (g_wmLate.empty() || std::any_of(g_wmLate.begin(), g_wmLate.end(), [](uint32_t n) { return vinco::goodspage::wordsWait(n) || vinco::goods::memory().waiting(n); })) return;
    g_wmLate.clear(), vhports::g_wmDirty = true;
}
std::string placeName(const vinco::goods::WeaponPlace& place) {
    const std::string own = place.kind == vinco::goods::Kind::more ? vinco::goods::placeName(place.slot) : std::string();
    if (place.kind == vinco::goods::Kind::more && vinco::goods::memory().waiting(place.slot)) g_wmLate.push_back(place.slot);
    return own.empty() ? gunSay(vinco::goods::textOf(place.kind).title) : own;
}
std::string signedText(int n) { return (n > 0 ? "+" : "") + std::to_string(n); }
MenuRow partRow(uint32_t part, uint32_t slot, const std::string& name, const std::string& risk, const std::string& text) {
    if (vinco::goodspage::wordsWait(part)) g_wmLate.push_back(part);
    const vhports::Part* const on = vhports::g_wmGunOk ? vhports::partIn(vhports::g_wmGun, slot) : nullptr;
    const auto fit = [part, slot, name, weapon = vhports::g_wmWeapon] {
        if (!vinco::gunsmith::busy() && vinco::gunsmith::inHand() != weapon) return tellAnswer({vinco::Outcome::refused, 0, "Customize weapon: take the weapon in your hands first"});
        vhports::startFit(part, slot, name, vhports::g_wmClick == 1);
    };
    return changesSave(buttonFor((on && on->fitted && on->item == part ? "[" + say("ON") + "] " : "") + say(name), fit), risk,
                       (text.empty() ? "" : text + " ") + say("Part " + wsHex(part) + ", place " + wsHex(slot) + ". In testing."));
}
}  // namespace goodsrows

void buildItemsPage() {
    using namespace vhports;
    using namespace goodsrows;
    g_next = {};
    g_next.on = true;
    Rows& rows = g_next.rows;
    const auto anew = [](int) { g_itemsDirty = true; };
    g_language = vhlang::current().load(std::memory_order_relaxed);
    g_itemCat = std::clamp(g_itemCat, 0, static_cast<int>(kItemCats.size()) - 1);
    rows.push_back(oneOf("Category", &g_itemCat, textsOf(kItemCats), anew).explain("Everything a story character can keep, out of the game's own list."));
    rows.push_back(risky(buttonFor("Food and drinks: top up", [] { vhx::topUpFood(); }).explain(
                                   "Sandwich, granola bar, apple, water, coffee and protein shake up to five each. The built-in mod Needs counts them when you eat or drink. In testing."),
                         "the items go into your inventory and so into the save; there is no undo.",
                         "Top up six kinds of food and drink to five each? They go into your inventory and the save."));
    rows.push_back(oneOf("Amount", &g_itemAmount, {"1", "5", "10", "25", "100"}).explain(
                             "How many a click gives. The game decides how many it keeps: for one-of-a-kind items it stays at one."));
    rows.push_back(oneOf("Show", &g_itemShow, {"All", "Only what I don't have"}, anew).explain("Only what I don't have: the items you hold none of."));
    std::string why;
    if (vinco::goods::state(nullptr, &why) != vinco::goods::State::ready) {
        g_next.passing = true;
        rows.push_back(note(why.empty() ? "The game's list is being read" : why, "The menu ships no list: it reads the game's own one, about a second after you are in the game."));
    } else {
        std::optional<vinco::goodspage::Held> held;
        if (g_itemShow == 1 && !(held = vinco::goodspage::held())) rows.push_back(note("Your inventory cannot be read right now", "Every item of the category is shown."));
        g_next.list.start(g_itemCat, held ? std::move(*held) : vinco::goodspage::Held());
        addGoods();
    }
    showGoods();
}

void buildWeaponCustomPage() {
    using namespace vhports;
    using namespace goodsrows;
    namespace goods = vinco::goods;
    if (asked(WEAPON_CUSTOM_P)) return void(g_wmDirty = true);  // later
    Rows rows;
    const uint32_t weapon = g_wmWeapon == vinco::gunsmith::kUnarmed ? 0 : g_wmWeapon;
    const auto finish = [&rows](bool passing = false) { show(WEAPON_CUSTOM_P, g_gunStays, "Customize Weapon", std::move(rows), passing); };
    g_language = vhlang::current().load(std::memory_order_relaxed);
    rows.push_back(note("In hand: " + (weapon ? goods::name(weapon) : std::string("nothing")), "Parts and finishes for the gun in your hand, fitted the game's own way."));
    const char* const which = "Only guns with part or finish slots in the game's item catalogue can be customized.";
    if (!weapon) return rows.push_back(note("Take a weapon in your hands", which)), finish(true);
    if (std::string why; goods::state(nullptr, &why) != goods::State::ready)
        return rows.push_back(note(why.empty() ? "The game's list is being read" : why, "The menu ships no list: it reads the game's own one, about a second after you are in the game.")), finish(true);
    g_wmLate.clear();
    const std::vector<goods::WeaponPlace> all = g_wmGunOk ? vinco::gunsmith::placesOn(g_wmGun.is) : goods::placesOf(weapon);  // a named version may have others
    std::vector<const goods::WeaponPlace*> places;
    for (const goods::WeaponPlace& p : all)
        if (!p.ownSlot && !p.parts.empty()) places.push_back(&p);
    const std::vector<uint32_t> versions = goods::namedVersions(weapon);
    if (places.empty() && versions.empty()) return rows.push_back(note("This weapon has no parts in the catalogue", which)), finish();
    if (!g_wmGunOk) rows.push_back(note("Gun not read: " + g_wmGunWhy, "The gun must be in your own inventory, as Jason or Lucia."));

    std::vector<std::string> options;
    std::unordered_map<std::string, int> same;
    const auto option = [&](const std::string& name, uint32_t slot, uint32_t plain) {  // plain: a part that is nothing special there
        const Part* const on = g_wmGunOk ? partIn(g_wmGun, slot) : nullptr;
        const int n = ++same[name];
        options.push_back(name + (n > 1 ? " " + std::to_string(n) : "") + (on && on->fitted && on->item != plain ? " *" : ""));
    };
    for (const goods::WeaponPlace* p : places) option(placeName(*p), p->slot, 0);
    const uint32_t own = goods::ownSlot(weapon), standard = g_wmGunOk ? vinco::gunsmith::normalPart(g_wmGun.is) : goods::standardPart(weapon);
    if (!versions.empty()) option(say("Unique versions"), own, standard);
    std::vector<uint32_t> slots;  // of the options. The place is remembered by its number: with another version on, others stand before it
    for (const goods::WeaponPlace* p : places) slots.push_back(p->slot);
    if (!versions.empty()) slots.push_back(own);
    if (const auto at = std::find(slots.begin(), slots.end(), g_place.slot); g_place.weapon == weapon && at != slots.end()) g_wmSlot = static_cast<int>(at - slots.begin());
    g_wmSlot = std::clamp(g_wmSlot, 0, static_cast<int>(options.size()) - 1);
    g_place = {weapon, slots[static_cast<size_t>(g_wmSlot)]};
    rows.push_back(oneOf("Slot", &g_wmSlot, options, [weapon, slots](int i) { g_place = {weapon, slots[static_cast<size_t>(i)]}, g_wmDirty = true, g_wmNextRead = 0; }).explain(
                             "The gun's part and finish slots (* = something fitted there)."));
    rows.push_back(oneOf("Click on a part", &g_wmClick, {"Fit it", "Take it off"}).explain("What a click on a part row does. Taking off keeps the part with the gun, unfitted."));

    if (static_cast<size_t>(g_wmSlot) < places.size()) {
        const goods::WeaponPlace& place = *places[static_cast<size_t>(g_wmSlot)];
        for (const uint32_t part : place.parts) {
            const goods::Change c = goods::changes(part);
            std::string text = place.finish ? say("A finish from the game's own palette.") : part == place.standard ? say("The standard part.") : std::string();
            if (c.handling || c.accuracy || c.range)
                text += (text.empty() ? "" : " ") + say("Handling " + signedText(c.handling) + ", accuracy " + signedText(c.accuracy) + ", range " + signedText(c.range) + ".");
            rows.push_back(partRow(part, place.slot, vinco::goodspage::nameOf(part), "changes your gun in the save (parts stay with the gun).", text), part);
        }
    } else {
        const std::string risk = "changes your gun in the save (the normal version stays with the gun).";
        if (standard) rows.push_back(partRow(standard, own, "Normal version", risk, say("Back to the gun as it is sold everywhere.")), standard);
        for (const uint32_t part : versions) rows.push_back(partRow(part, own, vinco::goodspage::nameOf(part), risk, goods::about(part)), part);
    }
    finish();
}

void vhports::tickPages(ULONGLONG now) {
    using namespace goodsrows;
    static bool booking = false;
    static ULONGLONG next = 0;
    const bool books = vinco::ledger::busy();
    if (booking && !books && g_itemShow == 1) g_itemsDirty = true;  // what has come in goes out of the list
    booking = books;
    if (g_language != vhlang::current().load(std::memory_order_relaxed)) g_language = vhlang::current().load(std::memory_order_relaxed), g_itemsDirty = g_wmDirty = true;
    if (now >= next && vinco::goods::state() != vinco::goods::State::ready && !g_book.way.empty() && (g_book.way.back() == ITEMS_P || g_book.way.back() == WEAPON_CUSTOM_P))
        next = now + 500, g_itemsDirty = g_wmDirty = true;  // how far the list is
    if (g_itemsDirty) return;
    lateOnes();
    if (g_next.on && !g_next.list.done()) addGoods();
    showGoods();
}
