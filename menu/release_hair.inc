// Release test, part "hair" (2026-12-27): do hairstyles, colours, beards, make-up and tattoos of the game's goods go on the way clothes do? That
// is read in the program and has not been seen. The two pages of the wardrobe (wardrobe_salon.inc) are open while this runs, and the
// pictures are taken through them. Tattoos come first: they take nothing away. Hair is tried only when the game knows your own hair as a
// part it can put on again. After each one the log has the place it took, whether it is on, and what it pushed out.
// 220 s at most, then your own look comes back; a run that is stopped puts it back as well (hairEnd). If your hair should be missing all the
// same: load the save. Never with "all", by its name alone. Included by release_test.inc after release_head.inc.
namespace vhrt {
struct HairTest {
    bool on = false, hair = false, live = false;
    ULONGLONG from = 0;
    std::vector<vinco::salon::Piece> own;
    std::vector<uint32_t> goods[vinco::salon::kListCount];
    std::string name;
    uint32_t last = 0;
    int went = 0, didNot = 0, pushed = 0, beside = 0;
    bool saved = false;  // the game saved while something was on
} g_hairTest;
bool hairLate() { return clockNow() - g_hairTest.from > 220000; }
std::string hairPart(const vinco::dresser::Piece& p) {
    const auto* const place = vinco::salon::placeOf(p.category);
    return fmt("%08X (%s) goods %08X pack %08X", p.category, place ? place->word : p.cover ? "clothes" : "no word", p.goods, p.variant);
}
void hairAll(const char* when) {  // everything of the person, with a word or without
    const auto all = vinco::dresser::worn(me());
    if (!all) return line(std::string("hair: ") + when + ": what is on could not be read");
    for (const auto& p : *all) if (!p.cover) line(std::string("hair: ") + when + ": " + hairPart(p));
}
void hairEnd() {  // however the run ends: closed, so the menu puts everything back by itself
    if (!g_hairTest.on) return;
    g_hairTest.on = false;
    cstudio::g_live = g_hairTest.live;
    vinco::salon::allow(false);
    line("hair: the pages are closed again, what is on from them goes back");
}
// One good of a list goes on. WHICH: a share of the list, so that several tries are not neighbours.
void addHairOne(int list, float which, const char* picture) {
    add(fmt("hair: %s", vinco::salon::kLists[list].title), 25000, [=](ULONGLONG t) {
        static ULONGLONG ended = 0;
        static std::vector<vinco::salon::Piece> before;
        HairTest& h = g_hairTest;
        const bool tattoo = vinco::salon::kLists[list].page == vinco::salon::Page::tattoos;
        if (t == 0) ended = 0, h.last = 0;
        if (!h.on || hairLate() || (!tattoo && !h.hair) || h.goods[list].empty()) return true;
        if (t == 0) {
            const auto now = vinco::salon::now();
            if (!now) return line("hair: what is on could not be read"), true;
            before = *now;
            wstudio::setPlace(wstudio::kPlaces + (tattoo ? 1 : 0));
            const uint32_t goods = h.goods[list][static_cast<size_t>(which * static_cast<float>(h.goods[list].size() - 1))];
            const auto a = vinco::salon::wear(goods, vinco::goods::name(goods), true);
            if (a.outcome != vinco::Outcome::waiting) return ++h.didNot, line("hair: did not begin: " + a.text), true;
            h.last = goods;
            return false;
        }
        h.saved = h.saved || host::gameIsSaving();
        if (vinco::salon::busy()) return false;
        if (!ended) ended = t;
        if (t - ended < 1500) return false;
        const auto now = vinco::salon::now();
        const std::string what = std::string(vinco::salon::kLists[list].title) + " " + vinco::goods::name(h.last) + fmt(" (%08X)", h.last);
        if (!now) return ++h.didNot, line("hair: " + what + ": could not be read back"), true;
        const auto on = std::find_if(now->begin(), now->end(), [&](const auto& p) { return p.goods == h.last; });
        ++(on == now->end() ? h.didNot : h.went);
        line("hair: " + what + (on == now->end() ? ": NOT ON. " + vinco::salon::last() : ": ON, " + hairPart(*on)));
        if (on == now->end()) return h.last = 0, true;
        for (const auto& p : before) {
            if (p.goods == h.last) continue;
            const bool stays = vinco::salon::isIn(*now, p.goods);
            ++(stays ? h.beside : h.pushed);
            if (!stays) line("hair: it took the place of " + hairPart(p));
        }
        return true;
    });
    shot(picture, [] { return g_hairTest.on && g_hairTest.last && !hairLate(); });
}
void addHairBack(const char* say, bool all) {
    add(std::string("hair: ") + say, 40000, [=](ULONGLONG t) {
        HairTest& h = g_hairTest;
        if (!h.on) return true;
        if (t == 0) {
            const auto a = all ? vinco::salon::ownAgain(true) : vinco::salon::undo(true);
            line(std::string("hair: ") + say + ": " + (a.text.empty() ? "asked for" : a.text));
            return a.outcome != vinco::Outcome::waiting;
        }
        if (vinco::salon::busy()) return false;
        line(std::string("hair: ") + say + ": " + vinco::salon::last());
        return true;
    });
}
void addHair() {
    quietPlace();
    add("hair: the game's list", 30000, [](ULONGLONG t) { return rehearsal() || !vinco::goods::cosmetics().empty() || t > 28000; });
    once("hair: begin", [] {
        namespace salon = vinco::salon;
        HairTest& h = g_hairTest = {};
        if (rehearsal()) return result(SKIP, "Hair and tattoos", "changes your look: only in the game");
        if (transformed() || vinco::dresser::busy() || !vinco::dresser::worn(me())) return result(SKIP, "Hair and tattoos", "you are somebody else, or what you wear cannot be read");
        const bool woman = !PED::IS_PED_MALE(me());
        std::map<uint32_t, int> types;
        for (const uint32_t goods : vinco::goods::cosmetics()) {
            const auto* const good = vinco::goods::find(goods);
            if (!good) continue;
            ++types[good->type];
            const int list = salon::listOf(good->type);
            if (list >= 0 && salon::isFor(vinco::goods::hasTag(goods, vinco::goods::tag::jason), vinco::goods::hasTag(goods, vinco::goods::tag::lucia), woman)) h.goods[list].push_back(goods);
        }
        for (const auto& [type, n] : types) {
            const int list = salon::listOf(type);
            line(fmt("hair: goods of type %08X: %d", type, n) + (list < 0 ? ", not offered" : fmt(" (%s), %d for you", salon::kLists[list].title, static_cast<int>(h.goods[list].size()))));
        }
        hairAll("before");
        salon::allow(true);
        const auto now = salon::now();
        if (!now) return salon::allow(false), result(SKIP, "Hair and tattoos", "your hair cannot be read");
        h.own = *now, h.on = true, h.from = clockNow();
        h.hair = salon::ownKnown() && std::any_of(now->begin(), now->end(), [](const auto& p) { return p.category == vinco::goods::joaat("hair"); });
        line(h.hair ? "hair: the game knows your own hair as a part it can put on" : "hair: your own hair is not known as a part, so only tattoos are tried");
        h.live = cstudio::g_live;
        setMenuOpen(true), cstudio::open(cstudio::T_BODY);
        cstudio::g_live = true, cstudio::setTab(cstudio::T_WARDROBE);
        wstudio::g_turn = 0.f, wstudio::setPlace(wstudio::kPlaces), wstudio::setView(wstudio::V_FOLLOW);
    });
    wait(4000, "the camera glides");
    shot("hair-own-before", [] { return g_hairTest.on; });
    using vinco::salon::listOf;
    const int tattoos = listOf(0x81DA4472), styles = listOf(0xA8D87F11), colours = listOf(0xA666BB3D), beards = listOf(0x7C51462A), more = listOf(0x46495AE7), brows = listOf(0x33F2E126),
              paint = listOf(0x4BDD4939), nails = listOf(0x2610E645);
    addHairOne(tattoos, 0.1f, "hair-tattoo-1"), addHairOne(tattoos, 0.4f, "hair-tattoo-2"), addHairOne(tattoos, 0.8f, "hair-tattoo-3");
    addHairBack("one step back", false);
    addHairOne(styles, 0.2f, "hair-style-1"), addHairOne(styles, 0.7f, "hair-style-2");
    addHairOne(colours, 0.5f, "hair-colour"), addHairOne(more, 0.5f, "hair-more-colours"), addHairOne(beards, 0.5f, "hair-beard");
    addHairOne(brows, 0.5f, "hair-brows"), addHairOne(paint, 0.5f, "hair-make-up"), addHairOne(nails, 0.5f, "hair-nails");
    add("hair: does it stay", 6000, [](ULONGLONG t) {
        if (!g_hairTest.on) return true;
        if (t < 4000) return false;
        hairAll("four seconds later");
        return true;
    });
    addHairBack("your own look again", true);
    shot("hair-own-after", [] { return g_hairTest.on; });
    once("hair: end", [] {
        const HairTest h = g_hairTest;
        if (!h.on) return void(g_menuHow = "skipped");
        hairAll("after");
        const auto now = vinco::salon::now();
        const int differ = now ? static_cast<int>(vinco::salon::without(*now, h.own).size() + vinco::salon::without(h.own, *now).size()) : -1;
        const std::string text = fmt("%d went on, %d did not, %d parts were pushed out, your own look: %s", h.went, h.didNot, h.pushed, differ < 0 ? "not readable" : differ ? fmt("%d parts differ", differ).c_str() : "as before");
        result(differ > 0 ? FAIL : h.went ? LOOK : SKIP, "Hair and tattoos", text + (h.saved ? ". The game saved meanwhile: look at your hair after the next load" : ""));
        line((g_round.now ? fmt("measure: M%d ", g_round.now) : std::string("measure: hair ")) + (h.went ? "yes " : "no ") + text);
        g_menuHow = h.went && !differ ? "answered" : h.went + h.didNot ? "unclear" : "skipped";
        hairEnd(), closeStudios(), setMenuOpen(false);
    });
    add("hair: closing", 40000, [](ULONGLONG t) { return t > 1500 && !vinco::salon::busy() && !vinco::salon::changed(); });
}
}  // namespace vhrt
