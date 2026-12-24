// Release test: what the menu has read from the game for its studios, as game-lists.tsv beside the pictures (game_lists.h): the clothes,
// the uniforms, the weapon in your hands with its parts, the vehicle you sit in with its parts. The page renderer shows its pages with them
// (tools/make_gallery.py --game-lists). Hashes, names of the game and values of the lists only: nothing about you, your save or your PC.
// Pulled in by release_test.inc, in its namespace. Each part is read where the run has it anyway; the file is written whole each time.
vinco::lists::Lists g_gameLists;

// The words of the game come a few hundred in a tick: who asks for more gets the rest a moment later. So everything here is asked twice.
void writeGameLists(const char* what) {
    const bool ok = writeFileAtomic(g_folder / vinco::lists::kFileName, vinco::lists::write(g_gameLists));
    line(fmt("game lists: %s; %zu clothes, %zu uniforms with %zu pieces, %zu parts of the weapon, %zu parts of the vehicle%s", what, g_gameLists.clothes.size(), g_gameLists.uniforms.size(),
             g_gameLists.uniformPieces.size(), g_gameLists.gunParts.size(), g_gameLists.carParts.size(), ok ? "" : ": the file could not be written"));
}
bool listClothes() {
    namespace goods = vinco::goods;
    namespace dresser = vinco::dresser;
    if (vhclothes::state() == goods::State::ready) {
        g_gameLists.clothes.clear();
        for (const vhclothes::Piece& p : vhclothes::pieces())
            if (const goods::Good* const g = goods::find(p.hash)) g_gameLists.clothes.push_back({p.hash, g->type, p.who, p.base, p.variant});
    }
    if (dresser::uniforms().empty()) return !g_gameLists.clothes.empty();
    g_gameLists.uniforms.clear(), g_gameLists.uniformPieces.clear();
    for (const dresser::Uniform& u : dresser::uniforms()) {
        const int looks = std::clamp(dresser::looks(u.key), 0, 32);
        g_gameLists.uniforms.push_back({u.key, u.name, u.woman, looks});
        for (int look = 0; look < looks; ++look)
            if (const std::vector<dresser::Piece>* const pieces = dresser::piecesOf(u.key, look))  // only of the looks somebody asked for
                for (std::size_t i = 0; i < pieces->size(); ++i)
                    if (const dresser::Piece& p = (*pieces)[i]; p.goods && p.category) g_gameLists.uniformPieces.push_back({u.key, look, p.goods, p.variant, p.category, dresser::nameOf(*pieces, i)});
    }
    return true;
}
bool listWeapon() {
    namespace goods = vinco::goods;
    namespace label = vinco::goods::label;
    using vinco::lists::Lies;
    const uint32_t weapon = vinco::gunsmith::inHand();
    if (!weapon || weapon == vinco::gunsmith::kUnarmed || goods::state() != goods::State::ready) return false;
    const std::optional<vinco::gunsmith::Gun> gun = vinco::gunsmith::read(weapon, nullptr);
    const std::vector<goods::WeaponPlace> places = gun ? vinco::gunsmith::placesOn(*gun) : goods::placesOf(weapon);
    if (places.empty()) return false;
    g_gameLists.guns = {{weapon, goods::name(weapon), goods::said(weapon, label::cls), goods::said(weapon, label::calibre), goods::said(weapon, label::fireMode)}};
    g_gameLists.gunPlaces.clear(), g_gameLists.gunParts.clear();
    for (const goods::WeaponPlace& p : places) {
        g_gameLists.gunPlaces.push_back({weapon, p.slot, goods::placeName(p.slot), p.ownSlot, p.standard});
        for (const uint32_t part : p.parts) {
            const goods::Good* const g = goods::find(part);
            const goods::Change by = goods::changes(part);
            Lies lies = Lies::no;
            if (gun)
                for (const auto& has : gun->parts)
                    if (has.goods == part && has.slot == p.slot) lies = has.worn ? Lies::on : std::max(lies, Lies::with);
            g_gameLists.gunParts.push_back({weapon, p.slot, part, g ? g->type : 0, goods::textOf(goods::kindOf(part)).tag, goods::keptWords(part), by.handling, by.accuracy, by.range, by.damage, lies});
        }
    }
    return true;
}
bool listVehicle() {
    using vinco::lists::Goes;
    const Vehicle v = myVehicle();
    if (!v.valid() || g_wsVehicleParts.empty()) return false;  // the studio had them read for this one
    std::vector<uint32_t> on, own = vinco::carparts::fitting(wsKitOf(v));
    wsPartsOf(v, &on);
    std::sort(own.begin(), own.end());
    const uint64_t model = ENTITY::GET_ENTITY_MODEL(v);
    if (!model) return false;
    g_gameLists.cars = {{model, vstudio::carName(vehicleModelName(model))}};
    g_gameLists.carParts.clear();
    for (std::size_t list = 0; list < g_wsCategories.size(); ++list) {
        const WsCategory& c = g_wsCategories[list];
        for (std::size_t i = c.first; i < c.first + c.count && i < g_wsVehicleParts.size(); ++i) {
            const WsVehiclePart& p = g_wsVehicleParts[i];
            const bool isOn = std::find(on.begin(), on.end(), p.item) != on.end(), refused = vstudio::g_refused.count(std::to_string(list) + "/" + p.name) != 0;
            uint64_t colour = 0;
            const bool painted = p.swatch.size() == 7 && textcore::hexNumber(std::string_view(p.swatch).substr(1), colour);
            g_gameLists.carParts.push_back({p.item, c.place, c.label, p.name, painted ? static_cast<int32_t>(colour) : -1,
                                            isOn ? Goes::on : refused ? Goes::refused : std::binary_search(own.begin(), own.end(), p.item) ? Goes::own : Goes::any});
        }
    }
    return true;
}
void addList(const char* say, bool (*read)(), const char* what) {
    add(say, 4000, [read, what](ULONGLONG t) {
        if (!g_phase) return g_phase = 1, !read();  // there is none: nothing to wait for
        if (t < 1500) return false;
        if (read()) writeGameLists(what);
        return true;
    });
}
void addGameLists() {  // near the start; addWeapon() and addVehicle() add what they have
    once("game lists: asked for", [] { g_gameLists = {}, vhclothes::want(); });
    add("game lists: clothes and uniforms", 30000, [](ULONGLONG t) {
        const auto clothes = vhclothes::state();
        const bool over = clothes == vinco::goods::State::ready || clothes == vinco::goods::State::off;
        if (t < 1500 || (!over && t < 25000)) return false;
        if (!g_phase) return g_phase = 1, listClothes(), false;  // and again in the next moment
        listClothes();
        writeGameLists(clothes == vinco::goods::State::ready ? "read" : over ? "the clothes cannot be read here" : "the clothes were not there in time");
        return true;
    });
}
