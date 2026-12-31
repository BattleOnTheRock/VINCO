// What the player has on them (vh.carried), by the game's own count: one look at the inventory as the widget "Finds" does it, and what is known
// about each gun. It only reads. Included by forward/L-F.inc.
namespace vhlua {
bool carried(std::vector<lh::Game::Carried>* out, std::string* why) {
    namespace goods = vinco::goods;
    using Good = goods::Good;
    // Several parts may ask in one tick, and a look costs a few tenths of a millisecond: within a quarter of a second it is the same answer.
    static std::vector<lh::Game::Carried> kept;
    static ULONGLONG at = 0;
    static uint64_t of = 0;
    static unsigned told = 0;
    out->clear();
    if (goods::state() != goods::State::ready || !goods::wordsAreThere()) return *why = "reading", false;
    const Ped p = me();
    if (!p.valid()) return *why = "there is no player", false;
    const vinco::ledger::Access access = vinco::ledger::open("Items");
    if (!access.ok) return *why = "the bag cannot be read now", false;
    const ULONGLONG now = GetTickCount64();
    if (at && now - at < 250 && of == access.id && told == goods::version()) return *out = kept, true;
    const vinco::Bag bag = vinco::Bag::read(access.inv);
    if (!bag.ok()) return *why = "the bag cannot be read now", false;
    std::map<uint32_t, int64_t> counts;
    for (const vinco::Bag::Thing& t : bag.all()) if (t.goods && t.count > 0) counts[t.goods] += t.count;
    vhgs::weaponRead();
    const uint32_t inHand = vhgs::g_wp.key;
    for (const auto& [hash, n] : counts) {
        const Good* const g = goods::find(hash);
        if (!g || (g->cls != goods::cls::weapon && (!g->named || g->group == goods::Group::none))) continue;
        lh::Game::Carried c;
        c.hash = hash, c.n = static_cast<int>(std::min<int64_t>(n, 999999)), c.weapon = g->cls == goods::cls::weapon;
        c.name = c.weapon ? vhgs::weaponTitle(hash) : goods::wordsFor(hash);
        if (c.weapon && c.name == "Weapon") c.name = goods::wordsFor(hash);
        if (c.name.empty()) continue;  // the game has no words for it: nobody could tell what it is
        c.about = goods::about(hash);
        if (!c.weapon) {
            for (int i = 0; i < goods::kGroupCount; ++i) if (static_cast<int>(g->group) == i) c.group = goods::kGroups[i].key;
            c.kind = goods::said(hash, goods::label::group);
        } else {
            c.word = goods::gunWords(hash), c.hand = hash == inHand, c.n = 1;
            c.cls = goods::said(hash, goods::label::cls), c.calibre = goods::said(hash, goods::label::calibre), c.mode = goods::said(hash, goods::label::fireMode);
            if (!c.calibre.empty()) {  // it has rounds
                c.size = vhgs::magazineSize(p, hash);
                c.rounds = c.hand && vhgs::g_wp.all >= 0 ? vhgs::g_wp.all : std::clamp(static_cast<int>(WEAPON::GET_PED_AMMO_BY_TYPE(p, WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, hash))), 0, 99999);
                if (c.hand) c.clip = vhgs::g_wp.clip;
            }
        }
        out->push_back(std::move(c));
    }
    kept = *out, at = now, of = access.id, told = goods::version();
    return true;
}
}  // namespace vhlua
