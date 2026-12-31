// Release test, part "streetclothes" (2026-12-27): do clothes of passers-by go on you, piece by piece? The page "Street clothes" of the wardrobe
// (wardrobe_street.inc) is open while this runs. First people are read, one after the other, until each kind that matters was found or
// 120 s are over; then up to two pieces of each kind go on, one at a time, with a picture through the wardrobe. The log says of each piece
// whether it is on, what it pushed out and whether the game gives armour with it: the menu gives none. At the end
// your own clothes go on again and are compared. It also looks whether the look from before lies in its file meanwhile (look_before.h).
// 280 s at most: 120 to read, no new piece after 235, at most 13 for the last one and 25 for the way back. Never with "all", by its name
// alone. Included by release_test.inc after release_hair.inc.
namespace vhrt {
struct StreetTest {
    bool on = false, live = false, file = false, saved = false, armoured = false;
    ULONGLONG from = 0;
    std::vector<vinco::dresser::Piece> own;
    int went = 0, didNot = 0, pushed = 0;
    uint32_t last = 0;
    std::string kinds;  // that went on
} g_streetTest;
constexpr const char* kStreetWanted[] = {"Gloves", "Rings", "Belts", "Holsters", "Body armor", "Vests", "Bags", "Necklaces", "Watches"};
ULONGLONG streetFor() { return clockNow() - g_streetTest.from; }
const vinco::street::Item* streetPiece(const char* kind, int number) {
    for (const auto& item : vinco::street::found().items())
        if (item.number == number && std::string_view(item.kind) == kind) return &item;
    return nullptr;
}
void streetEnd() {  // however the run ends: closed, so what is on from the page goes off by itself
    if (!g_streetTest.on) return;
    g_streetTest.on = false;
    cstudio::g_live = g_streetTest.live;
    vinco::street::allow(false);
    line("streetclothes: the page is closed again, what is on from it goes back");
}
void addStreetOne(const char* kind, int number) {
    const std::string word = std::string(kind) + fmt(" %d", number);
    add("streetclothes: " + word, 13000, [=](ULONGLONG t) {
        static ULONGLONG ended = 0;
        static std::vector<vinco::dresser::Piece> before;
        static vinco::armour::Reading armour;
        StreetTest& h = g_streetTest;
        if (t == 0) {
            ended = 0, h.last = 0;
            const auto* const item = streetPiece(kind, number);
            if (!h.on || !item || streetFor() > 235000) return true;
            const auto now = vinco::dresser::worn(me());
            if (!now) return line("streetclothes: what is on could not be read"), true;
            before = vinco::dresser::clothesOf(*now), armour = vinco::armour::reading();
            wstudio::streetOpen(kind);
            const auto a = vinco::street::wear(*item);
            if (a.outcome != vinco::Outcome::waiting) return ++h.didNot, line("streetclothes: " + word + " did not begin: " + a.text), true;
            h.last = item->piece.goods;
            line("streetclothes: " + word + " of: " + item->origin + fmt(", goods %08X:%08X, model 0x%016llX", item->piece.goods, item->piece.variant, static_cast<unsigned long long>(item->model)));
            return false;
        }
        if (!h.last) return true;
        h.saved = h.saved || host::gameIsSaving();
        if (vinco::dresser::busy()) return false;
        if (!ended) ended = t;
        h.file = h.file || std::filesystem::exists(vhlook::file());
        if (t - ended < (h.file ? 1200u : 4000u)) return false;  // the file is looked after once a second and written beside the game
        const auto now = vinco::dresser::worn(me());
        if (!now) return ++h.didNot, h.last = 0, line("streetclothes: " + word + ": could not be read back"), true;
        const bool on = vinco::dresser::isIn(*now, h.last);
        ++(on ? h.went : h.didNot);
        line("streetclothes: " + word + (on ? fmt(": ON after %.1f s", ended / 1000.0) : std::string(": NOT ON")));
        if (!on) return h.last = 0, true;
        if (h.kinds.find(kind) == std::string::npos) h.kinds += (h.kinds.empty() ? "" : ", ") + std::string(kind);
        for (const auto& p : before)
            if (!vinco::dresser::isIn(*now, p.goods)) ++h.pushed, line(fmt("streetclothes: it took the place of %08X (%s)", p.goods, vinco::dresser::title(p.category)));
        const auto is = vinco::armour::reading();
        if (std::abs(is.value - armour.value) > 0.5f || std::abs(is.most - armour.most) > 0.5f)
            h.armoured = true, line(fmt("streetclothes: the game changed your armour with it: %.0f of %.0f, before %.0f of %.0f", is.value, is.most, armour.value, armour.most));
        return true;
    });
    std::string picture = "street-" + textcore::lower(kind) + fmt("-%d", number);
    std::replace(picture.begin(), picture.end(), ' ', '-');
    shot(picture, [] { return g_streetTest.on && g_streetTest.last && streetFor() < 250000; });
}
void addStreet() {
    quietPlace();
    once("streetclothes: begin", [] {
        namespace street = vinco::street;
        StreetTest& h = g_streetTest = {};
        if (rehearsal()) return result(SKIP, "Street clothes", "changes your look: only in the game");
        const auto now = vinco::dresser::worn(me());
        if (transformed() || vinco::dresser::busy() || !now) return result(SKIP, "Street clothes", "you are somebody else, or what you wear cannot be read");
        if (wstudio::changed()) return result(SKIP, "Street clothes", "something of the menu is on already: take it off first");
        h.own = vinco::dresser::clothesOf(*now), h.from = clockNow(), h.on = true, h.live = cstudio::g_live;
        street::allow(true);
        setMenuOpen(true), cstudio::open(cstudio::T_BODY);
        cstudio::g_live = true, cstudio::setTab(cstudio::T_WARDROBE);
        wstudio::g_turn = 0.f, wstudio::setPlace(wstudio::pages() - 1), wstudio::setView(wstudio::V_FOLLOW);
        wstudio::streetKnow();
        line(fmt("streetclothes: %d people to read for your body", street::people()));
    });
    add("streetclothes: people are read", 122000, [](ULONGLONG t) {
        namespace street = vinco::street;
        if (!g_streetTest.on) return true;
        const bool all = std::all_of(std::begin(kStreetWanted), std::end(kStreetWanted), [](const char* kind) { return streetPiece(kind, 1) != nullptr; });
        const bool over = street::people() && street::readSoFar() >= street::people();
        if (!all && !over && t < 115000) return street::more(1), false;
        street::stop();
        if (street::reading() && t < 121000) return false;
        std::string text = fmt("streetclothes: %d people in %.0f s, %d pieces:", street::readSoFar(), t / 1000.0, static_cast<int>(street::found().items().size()));
        for (const auto& k : street::found().kinds()) text += fmt(" %s %d,", k.title, k.count);
        line(text);
        return true;
    });
    shot("street-page", [] { return g_streetTest.on; });
    for (const char* const kind : kStreetWanted) addStreetOne(kind, 1);
    for (const char* const kind : kStreetWanted) addStreetOne(kind, 2);
    add("streetclothes: your own clothes again", 25000, [](ULONGLONG t) {
        static bool asked = false;
        if (!g_streetTest.on) return true;
        if (t == 0) asked = false;
        if (vinco::dresser::busy()) return false;
        if (!asked) return asked = true, !vinco::dresser::ownLook().ok();
        return t > 3000;
    });
    shot("street-own-after", [] { return g_streetTest.on; });
    once("streetclothes: end", [] {
        const StreetTest h = g_streetTest;
        if (!h.on) return void(g_menuHow = "skipped");
        const auto now = vinco::dresser::worn(me());
        const auto clothes = now ? vinco::dresser::clothesOf(*now) : std::vector<vinco::dresser::Piece>();
        const int differ = now ? static_cast<int>(vinco::salon::without(clothes, h.own).size() + vinco::salon::without(h.own, clothes).size()) : -1;
        const std::string text = fmt("%d pieces went on (%s), %d did not, %d pushed out, armour %s, the look from before %s, your own clothes: %s", h.went, h.kinds.c_str(), h.didNot, h.pushed,
                                     h.armoured ? "changed by the game itself, see the log" : "as before", h.file ? "lay in its file" : "was in no file", differ < 0 ? "not readable" : differ ? fmt("%d pieces differ", differ).c_str() : "as before");
        result(differ > 0 || (h.went && !h.file) ? FAIL : h.went ? LOOK : SKIP, "Street clothes", text + (h.saved ? ". The game saved meanwhile: look at your clothes after the next load" : ""));
        line((g_round.now ? fmt("measure: M%d ", g_round.now) : std::string("measure: streetclothes ")) + (h.went ? "yes " : "no ") + text);
        g_menuHow = h.went && !differ ? "answered" : h.went + h.didNot ? "unclear" : "skipped";
        streetEnd(), closeStudios(), setMenuOpen(false);
    });
}
}  // namespace vhrt
