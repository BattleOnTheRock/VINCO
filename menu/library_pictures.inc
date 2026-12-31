// The pictures of the menu's libraries for what a mod names, on its screens (screens.inc) and in its apps on the phone (phone.inc).
// Included by menu.cpp before screens.inc. The pages with the pictures are decoded on the hook's own thread, so a page that is not there
// yet costs no frame; at most vhthumbs::kDefaultResidentPages of them are kept, and all go when nothing shows a preview any more.
namespace vhpictures {
// WHAT: the 64-bit key or the name of a model, the name of a weapon, the 32-bit number of a weapon, of a piece of clothing
// or of any other good, or "good_..." for a thing our own mods sell (tools/goods_pictures.tsv).
struct Tile { std::string type, kind, hash; };
Tile tileOf(const std::string& what) {
    static std::map<std::string, Tile> known;
    static size_t pictures = 0;
    if (pictures != g_thumbIndex.Size()) known.clear(), pictures = g_thumbIndex.Size();  // the libraries were read anew
    if (const auto it = known.find(what); it != known.end()) return it->second;
    if (known.size() > 2000) known.clear();
    vhthumbs::TileRef ref;
    const auto first = [&](std::initializer_list<const char*> types, const char* kind, const std::string& hash) {
        for (const char* type : types) if (g_thumbIndex.Find(type, kind, hash, ref)) return Tile{type, kind, hash};
        return Tile{};
    };
    const auto model = [&](const std::string& hash) { return first({"vehicle", "ped", "animal", "object"}, "spawn_key64", hash); };
    const auto thing = [&](const std::string& hash) { return first({"weapon", "clothing", "goods"}, "native_hash32", hash); };
    char b[24];
    Tile t;
    if (what.compare(0, 2, "0x") == 0) {
        t = what.size() > 10 ? model(what) : thing(what);
        // The pictures of the weapons lie under the number of the kind of weapon; a shop sells one by the number of the item.
        if (t.type.empty() && what.size() <= 10)
            if (const uint32_t type = vhweapons::typeOf(static_cast<uint32_t>(strtoul(what.c_str(), nullptr, 16))))
                snprintf(b, sizeof(b), "0x%08X", type), t = thing(b);
    } else {
        luaReadModels();
        if (const auto it = g_luaModelByName.find(what); it != g_luaModelByName.end())
            snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(it->second.first)), t = model(b);
        else snprintf(b, sizeof(b), "0x%08X", joaat(what.c_str())), t = thing(b);
    }
    return known[what] = t;
}
// Places are parts of the window. FROM and TO: the part of its height that is to be seen; y and h are the place of that part.
// False: the libraries have no picture of it, and nothing was drawn.
bool draw(const std::string& what, float x, float y, float w, float h, float from, float to) {
    if (const auto owner = vinco::carpics::ownerIn(what)) return vhcarpics::draw(owner, 0, x, y, w, h, from, to);  // a car of the player's own (vh.car_picture)
    if (what.rfind(vinco::idpic::kWord, 0) == 0) return vhface::draw(what, x, y, w, h, from, to);  // the picture on the identity card
    if (what[0] == '@') return vhcarpics::drawOf(what, x, y, w, h, from, to);  // from the folder of a mod
    const Tile t = tileOf(what);
    vhthumbs::TileRef ref;
    if (t.type.empty() || !g_thumbIndex.Find(t.type, t.kind, t.hash, ref)) return false;
    const int texture = g_thumbPages.Acquire(thumbPageFile(t.type, ref.page));
    if (texture < 0) return false;
    const vhthumbs::SourceRect src = vhthumbs::tileRect(ref.tile), part = vhthumbs::partOf(src, from, to);
    vinco::draw::image(texture, {x, y, w, h}, {part.x, part.y, part.w, part.h});
    return true;
}
}  // namespace vhpictures
