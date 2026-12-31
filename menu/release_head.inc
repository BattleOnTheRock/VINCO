// Release test, part "head" (2026-12-26): can a hat, a mask and glasses be worn together? Nothing is switched for it: the menu takes nothing off for
// a single piece, the game does, while it builds the look. There every part has a place (an attribute of the goods, else its category), and an older
// part in the place of a newer one goes. Which place a piece has stands only in the game's data, so it is tried: two of each kind, in two orders,
// and what is on is read after each. The pictures show whether they go through each other. Your own clothes come back at the end; with a uniform or
// pieces of the menu on it is not run. Included by release_test.inc last.
namespace vhrt {
struct HeadTest {
    bool on = false;
    std::vector<ClothingItem> piece[3];  // hats, masks, glasses: two of each
    std::vector<uint32_t> put;           // what this row has put on so far, in that order
    int together = 0, pushed = 0, open = 0;
    std::string who;                     // which ones pushed which
} g_headTest;
const char* const kHeadKind[3] = {"Hats", "Masks", "Glasses"};  // how the lists of the clothing library begin
std::string headName(uint32_t goods) {
    for (const auto& list : g_headTest.piece)
        for (const ClothingItem& c : list) if (c.hash == goods) return c.base + fmt(" (%08X)", goods);
    return fmt("%08X", goods);
}
void headEnd() {  // however the run ends
    if (!g_headTest.on) return;
    g_headTest.on = false;
    if (!me().valid()) return;
    const vinco::Answer a = vinco::dresser::ownLook();
    line(std::string("head: your own clothes: ") + (a.outcome == vinco::Outcome::waiting ? "asked for" : a.text.empty() ? "not begun" : a.text));
}
// Puts one on over what is worn, and says which of those before it are gone.
void addHeadPiece(int kind, int which, bool first) {
    add(fmt("head: %s %d", kHeadKind[kind], which + 1), 12000, [=](ULONGLONG t) {
        static ULONGLONG ended = 0;
        HeadTest& h = g_headTest;
        if (t == 0) ended = 0;
        if (!h.on) return true;
        const std::vector<ClothingItem>& list = h.piece[kind];
        if (list.empty()) return true;
        const ClothingItem& c = list[std::min(static_cast<size_t>(which), list.size() - 1)];
        if (t == 0) {
            if (first) h.put.clear();
            if (vinco::dresser::wearPiece({c.hash, 0, {}, c.base}, true).outcome != vinco::Outcome::waiting) return ++h.open, line("head: " + c.base + " did not begin"), true;
            return false;
        }
        if (vinco::dresser::busy()) return false;
        if (!ended) ended = t;
        if (t - ended < 1500) return false;  // the look is built a moment later
        const auto worn = vinco::dresser::worn(me());
        if (!worn) return ++h.open, line("head: what is on could not be read"), true;
        if (!vinco::dresser::isIn(*worn, c.hash)) return ++h.open, line("head: " + headName(c.hash) + " did not go on"), true;
        for (const uint32_t was : std::exchange(h.put, {})) {
            if (was == c.hash) continue;
            const bool stays = vinco::dresser::isIn(*worn, was);
            ++(stays ? h.together : h.pushed);
            line("head: " + headName(c.hash) + (stays ? " beside " : " pushed off ") + headName(was));
            if (stays) h.put.push_back(was);
            else h.who += (h.who.empty() ? "" : ", ") + headName(c.hash) + " over " + headName(was);
        }
        h.put.push_back(c.hash);
        return true;
    });
}
void addHead() {
    quietPlace();
    add("head: the list of clothes", 20000, [](ULONGLONG) { return rehearsal() || g_clothesLoaded || (loadClothing(), g_clothesLoaded); });
    once("head: begin", [] {
        HeadTest& h = g_headTest = {};
        if (rehearsal()) return result(SKIP, "Hat, mask and glasses", "changes your clothes: only in the game");
        if (vinco::dresser::busy() || vinco::dresser::uniformOn() || !vinco::dresser::ours().empty() || !vinco::dresser::worn(me())) return result(SKIP, "Hat, mask and glasses", "something of the menu is on, or your clothes cannot be read");
        const char* const you = PED::IS_PED_MALE(me()) ? "Jason" : "Lucia";
        for (int k = 0; k < 3; ++k)
            for (const ClothingItem& c : g_clothes)
                if (h.piece[k].size() < 2 && (c.who == you || c.who == "Both") && c.category.rfind(kHeadKind[k], 0) == 0 && (h.piece[k].empty() || h.piece[k][0].base != c.base)) h.piece[k].push_back(c);
        h.on = true;
        line(fmt("head: %d hats, %d masks, %d glasses to try", static_cast<int>(h.piece[0].size()), static_cast<int>(h.piece[1].size()), static_cast<int>(h.piece[2].size())));
    });
    addHeadPiece(0, 0, true), addHeadPiece(1, 0, false), addHeadPiece(2, 0, false);
    shot("head-hat-mask-glasses", [] { return g_headTest.on; });
    addHeadPiece(2, 1, true), addHeadPiece(1, 1, false), addHeadPiece(0, 1, false);
    shot("head-glasses-mask-hat", [] { return g_headTest.on; });
    once("head: end", [] {
        const HeadTest h = g_headTest;
        if (!h.on) return void(g_menuHow = "skipped");
        const bool all = h.together >= 6 && !h.pushed;
        result(h.together + h.pushed ? LOOK : SKIP, "Hat, mask and glasses", fmt("%d pairs stay together, %d times the game took one off, %d pieces not tried", h.together, h.pushed, h.open) + (h.who.empty() ? "" : ": " + h.who));
        line(fmt("measure: M%d %s %d pairs together, %d pushed off, %d not tried", g_round.now ? g_round.now : 399, h.pushed ? "no" : all ? "yes" : "open", h.together, h.pushed, h.open));
        g_menuHow = h.pushed || all ? "answered" : h.together ? "unclear" : "skipped";
        headEnd();
    });
    add("head: your own clothes", 60000, [](ULONGLONG t) { return t > 800 && !vinco::dresser::busy(); });
}
}  // namespace vhrt
