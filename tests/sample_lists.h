// Lists for the studios without the game (menu/game_lists.h): made up here, or out of a file the release test wrote. Either way they become
// goods, parts and texts of the made-up game (sample_goods.h), and the menu reads them out of its memory like the real ones:
//     vinco::sample::Game game;
//     vinco::lists::Lists lists = vinco::sample::madeUpLists();   // or vinco::lists::read(text)
//     vinco::sample::put(game, lists);                            // before game.use() or Image::put()
// All names are ours. Some are long on purpose: tests/page_fit_test.py looks for texts that are cut or lie on each other.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../menu/clothes_words.h"
#include "../menu/features/dresser.rules.h"
#include "../menu/game_lists.h"
#include "sample_goods.h"

namespace vinco::sample {

inline constexpr uint32_t kRifleInHand = 0x298D4E30, kPistolInHand = 0x5875B5DC;  // the menu has pictures of these two weapons
inline constexpr uint32_t kFace = joaat("sample face"), kHair = joaat("sample hair");
inline constexpr uint64_t kYourModel = 0x1234567890ABCDEFull;

// The game's word for the place of a kind of clothing. The menu knows both by the same title.
inline uint32_t categoryOfType(uint32_t type) {
    for (const auto& kind : vhclothes::kKinds) {
        if (kind.type != type) continue;
        for (const auto& c : dresser::kCategories)
            if (std::strcmp(c.title, kind.title) == 0) return joaat(c.word);
        return joaat("costume");  // bikinis: the dresser has them under other titles
    }
    return joaat("costume");
}

inline void addClothes(lists::Lists& all) {
    struct Row {
        const char *kind, *who, *name;
        std::initializer_list<const char*> colours;
    };
    static const Row rows[] = {
        {"Hats & caps", "Jason", "Bay Pilot Cap", {"Navy", "Sand", "Faded Red"}},
        {"Hats & caps", "Both", "Wide Straw Sun Hat with a Long Ribbon", {"Straw and White", "Straw and Black"}},
        {"Helmets", "Both", "Harbour Half Helmet", {"Matt Black", "Cream"}},
        {"Masks & bandanas", "Both", "Dust Bandana", {"Red Paisley", "Dark Green"}},
        {"Headphones", "Both", "Studio Cans Two", {"Silver"}},
        {"Glasses", "Jason", "Round Wire Frames", {"Gold", "Black"}},
        {"Glasses", "Lucia", "Cat Eye Shades for a Day at the Beach", {"Pink", "Tortoise Brown"}},
        {"T-shirts & tops", "Jason", "Marlin Club Tee", {"White", "Black", "Mint", "Navy", "Orange"}},
        {"T-shirts & tops", "Jason", "Night Fishing Championship 1987 Oversized T-Shirt", {"Washed Black", "Off White"}},
        {"T-shirts & tops", "Lucia", "Ribbed Everyday Top", {"Lilac", "White", "Black"}},
        {"Shirts", "Jason", "Palm Row Camp Shirt", {"Teal", "Coral", "Black and White Stripes"}},
        {"Shirts", "Lucia", "Linen Shirt, Rolled Sleeves", {"White", "Light Blue"}},
        {"Hoodies", "Both", "Airboat Crew Hoodie", {"Charcoal", "Burgundy"}},
        {"Sweaters", "Both", "Cable Knit Sweater", {"Ivory"}},
        {"Dresses", "Lucia", "Sunset Wrap Dress", {"Coral", "Navy", "Yellow"}},
        {"Swimsuits & bodysuits", "Lucia", "Lap Swimsuit", {"Black"}},
        {"Outfits", "Jason", "Mechanic's Overalls, Complete Set", {"Denim"}},
        {"Jackets", "Jason", "Leather Rider Jacket", {"Black", "Dark Brown"}},
        {"Jackets", "Lucia", "Cropped Denim Jacket", {"Blue", "White"}},
        {"Vests", "Both", "Fishing Vest with Eleven Pockets", {"Khaki", "Olive"}},
        {"Body armor", "Both", "Light Plate Carrier", {"Black"}},
        {"Pants", "Jason", "Straight Leg Jeans", {"Indigo", "Black", "Grey"}},
        {"Pants", "Lucia", "High Waist Trousers", {"Beige", "Black"}},
        {"Shorts", "Both", "Board Shorts", {"Aqua", "Black"}},
        {"Skirts", "Lucia", "Pleated Skirt", {"White", "Plum"}},
        {"Shoes", "Jason", "Court Low Trainers", {"White", "Black"}},
        {"Shoes", "Lucia", "Cork Sandals", {"Tan"}},
        {"Socks", "Both", "Crew Socks, Three Pairs", {"White"}},
        {"Watches", "Both", "Dive Watch 200", {"Silver", "Gold"}},
        {"Bracelets", "Lucia", "Woven Bracelet", {"Turquoise"}},
        {"Necklaces", "Both", "Flat Chain", {"Gold"}},
        {"Earrings", "Lucia", "Small Hoops", {"Silver"}},
        {"Rings", "Both", "Signet Ring", {"Gold"}},
        {"Gloves", "Both", "Half Finger Gloves", {"Black"}},
        {"Bags", "Both", "Canvas Shoulder Bag", {"Olive"}},
    };
    for (const Row& r : rows)
        for (const char* const colour : r.colours) {
            lists::Cloth c;
            for (const auto& kind : vhclothes::kKinds)
                if (std::strcmp(kind.title, r.kind) == 0 && !c.type) c.type = kind.type;
            c.goods = joaat(std::string("sample cloth ") + r.name + colour);
            c.who = r.who, c.name = r.name, c.variant = colour;
            all.clothes.push_back(std::move(c));
        }
}

inline void addUniforms(lists::Lists& all) {
    struct Row {
        const char *model, *title;
        bool woman;
        int looks;
        std::initializer_list<std::pair<const char*, const char*>> pieces;  // the game's word for the place, our name
    };
    static const Row rows[] = {
        {"s_m_x_ca_policeambient_00", "Police officer (man)", false, 3,
         {{"shirts", "Short Sleeve Duty Shirt"}, {"pants", "Duty Trousers"}, {"boots", "Laced Boots"}, {"beltbuckles", "Duty Belt with Radio and Two Pouches"}, {"badges", "Silver Badge"}, {"hats", "Peaked Cap"}}},
        {"s_f_x_ca_policeambient_00", "Police officer (woman)", true, 2, {{"shirts", "Long Sleeve Duty Shirt"}, {"pants", "Duty Trousers, Narrow"}, {"boots", "Laced Boots, Low"}, {"badges", "Silver Badge"}}},
        {"s_m_x_aa_armoredswat_00", "SWAT, armoured (man)", false, 1,
         {{"shirts", "Combat Shirt"}, {"pants", "Combat Trousers"}, {"boots", "Combat Boots"}, {"armortorso", "Heavy Plate Vest"}, {"helmets", "Helmet with Visor"}, {"gloves", "Padded Gloves"}}},
        {"s_m_x_aa_navycombat_00", "Navy, combat (man)", false, 2, {{"jackets", "Deck Jacket"}, {"pants", "Field Trousers"}, {"boots", "Field Boots"}, {"helmets", "Deck Helmet"}}},
        {"s_m_x_aa_firefighterstation_00", "Firefighter, station wear (man)", false, 2, {{"tshirts", "Station T-Shirt"}, {"pants", "Station Trousers"}, {"suspenders", "Red Suspenders"}, {"shoes", "Safety Shoes"}}},
        {"s_f_x_aa_emt_00", "Paramedic (woman)", true, 1, {{"shirts", "White Medical Shirt"}, {"pants", "Medical Trousers"}, {"shoes", "White Shoes"}, {"handbags", "First Aid Bag"}}},
        {"s_m_x_aa_airplanepilot_00", "Airline pilot (man)", false, 1, {{"shirts", "Pilot Shirt"}, {"neckwear", "Black Tie"}, {"pants", "Pressed Trousers"}, {"shoes", "Polished Shoes"}, {"wings", "Golden Wings"}}},
    };
    for (const Row& r : rows) {
        const uint64_t model = dresser::modelKey(r.model);
        all.uniforms.push_back({model, r.title, r.woman, r.looks});
        for (int look = 0; look < r.looks; ++look)
            for (const auto& [category, name] : r.pieces)
                all.uniformPieces.push_back({model, look, joaat(std::string("sample uniform ") + r.model + name), static_cast<uint32_t>(look), joaat(category), name});
    }
}

inline void addGun(lists::Lists& all) {  // a rifle with a full set of places. What does not depend on it stays as in Game::fill()
    const uint32_t gun = kRifleInHand;
    all.guns.push_back({gun, "Sample rifle", "Assault rifle", "7.62 mm", "Automatic"});
    const auto place = [&](uint32_t at, const char* name, bool own) { all.gunPlaces.push_back({gun, at, name, own, 0}); };
    const auto part = [&](uint32_t at, const char* word, uint32_t mark, const char* name, lists::Lies lies, int handling = 0, int accuracy = 0, int range = 0, int damage = 0, uint32_t type = 0) {
        const uint32_t hash = joaat(word);
        if (lies == lists::Lies::on && !type && !(handling || accuracy || range || damage)) all.gunPlaces.back().standard = hash;  // sold with it. A finish is not
        all.gunParts.push_back({gun, at, hash, type ? type : 100 + mark % 97, mark, name, handling, accuracy, range, damage, lies});
    };
    using lists::Lies;
    const auto slot = [](const char* what) { return joaat(std::string("slotid_weaponmod_autorifle_assault_") + what); };
    const auto tagOf = [](goods::Kind k) { return goods::textOf(k).tag; };
    using goods::Kind;
    place(kRifleSlot, "", true);
    part(kRifleSlot, "weaponkit_autorifle_assault_001", 0, "", Lies::on);
    part(kRifleSlot, "weaponkit_autorifle_assault_shop_sample", 0, "Harbour rifle", Lies::no);
    place(slot("sight"), "Sight", false);
    part(slot("sight"), "weaponmod_autorifle_assault_sight_regular_01", tagOf(Kind::sights), "Standard", Lies::on);
    part(slot("sight"), "weaponmod_autorifle_assault_sight_dot_01", tagOf(Kind::optic), "Red dot", Lies::with, 0, 2);
    part(slot("sight"), "weaponmod_autorifle_assault_sight_dot_02", tagOf(Kind::optic), "Bright dot", Lies::with, 0, 1, 0, 4);
    part(slot("sight"), "weaponmod_autorifle_assault_sight_far_01", tagOf(Kind::optic), "Four Times Magnifying Scope with a Folding Backup Sight", Lies::with, -3, 6, 4);
    place(slot("mag"), "Magazine", false);
    part(slot("mag"), "weaponmod_autorifle_assault_mag_regular_01", tagOf(Kind::magazine), "Standard", Lies::on);
    part(slot("mag"), "weaponmod_autorifle_assault_mag_long_01", tagOf(Kind::magazine), "Extended", Lies::with, -2);
    part(slot("mag"), "weaponmod_autorifle_assault_mag_short_01", tagOf(Kind::magazine), "Short", Lies::with, 1);
    part(slot("mag"), "weaponmod_autorifle_assault_mag_drum_01", tagOf(Kind::magazine), "Drum, 75 rounds", Lies::with, -6);
    place(slot("muzzle"), "Muzzle", false);
    part(slot("muzzle"), "weaponmod_autorifle_assault_muzzle_suppressor_01", tagOf(Kind::muzzle), "Suppressor", Lies::on, 0, 3, -1);
    part(slot("muzzle"), "weaponmod_autorifle_assault_muzzle_brake_01", tagOf(Kind::muzzle), "Muzzle brake", Lies::with, 2, 1);
    place(slot("barrel"), "Barrel", false);
    part(slot("barrel"), "weaponmod_autorifle_assault_barrel_regular_01", tagOf(Kind::barrel), "Standard", Lies::on);
    part(slot("barrel"), "weaponmod_autorifle_assault_barrel_long_01", tagOf(Kind::barrel), "Long barrel", Lies::with, -2, 2, 6);
    place(slot("light"), "Light", false);
    part(slot("light"), "weaponmod_autorifle_assault_light_white_01", tagOf(Kind::light), "White light", Lies::with);
    part(slot("light"), "weaponmod_autorifle_assault_light_green_01", tagOf(Kind::light), "Green laser", Lies::with, 0, 2);
    place(slot("under"), "Foregrip", false);
    part(slot("under"), "weaponmod_autorifle_assault_under_angled_01", tagOf(Kind::foregrip), "Angled grip", Lies::with, 3);
    part(slot("under"), "weaponmod_autorifle_assault_under_upright_01", tagOf(Kind::foregrip), "Upright grip", Lies::with, 2, 1);
    place(slot("stock"), "Stock", false);
    part(slot("stock"), "weaponmod_autorifle_assault_stock_regular_01", tagOf(Kind::stock), "Standard", Lies::on);
    part(slot("stock"), "weaponmod_autorifle_assault_stock_folding_01", tagOf(Kind::stock), "Folding stock", Lies::with, 3, -2);
    place(slot("pgrip"), "Pistol grip", false);
    part(slot("pgrip"), "weaponmod_autorifle_assault_pgrip_regular_01", tagOf(Kind::grip), "Standard", Lies::on);
    part(slot("pgrip"), "weaponmod_autorifle_assault_pgrip_rubber_01", tagOf(Kind::grip), "Rubber grip", Lies::with, 2);
    place(slot("trigger"), "Trigger", false);
    part(slot("trigger"), "weaponmod_autorifle_assault_trigger_regular_01", tagOf(Kind::trigger), "Standard", Lies::on);
    part(slot("trigger"), "weaponmod_autorifle_assault_trigger_light_01", tagOf(Kind::trigger), "Light trigger", Lies::with, 1, 1);
    place(slot("frame"), "", false);
    part(slot("frame"), "weaponmod_autorifle_assault_frame_regular_01", 0, "", Lies::on);
    const struct { uint32_t place; const char* title; uint32_t type; std::initializer_list<const char*> names; } finishes[] = {
        {kFrameColour, "Frame colour", 0x9C86F6B6, {"Teal", "Cobalt", "Plum", "Raspberry", "Coyote", "Titanium", "Signal Orange", "Forest Green", "Night Black", "White"}},
        {goods::textOf(Kind::metalCoating).place, "Metal coating", 0x2F5E5DB8, {"Brass", "Chrome", "Copper", "Worn by Salt Water and Sun"}},
        {goods::textOf(Kind::pattern).place, "Pattern", 0xF0EEF9A1, {"Waves", "Tiger Stripes", "Leaves"}},
    };
    for (const auto& f : finishes) {
        place(f.place, f.title, false);
        bool first = true;
        for (const char* const name : f.names) part(f.place, (std::string("sample finish ") + f.title + name).c_str(), 0, name, first ? Lies::on : Lies::with, 0, 0, 0, 0, f.type), first = false;
    }
}

inline void addCar(lists::Lists& all) {
    constexpr uint32_t kBuilds = 0x46E7A30F, kAirFilter = 0x235E97C9, kRimFinish = 0x69916BD7, kPlateStyle = 0x5F2AC772;
    all.cars.push_back({kCarModel, "Sample car"});
    const auto add = [&](uint32_t place, std::initializer_list<const char*> names) {  // "+": on the car, "-": the car does not take it
        for (const char* said : names) {
            lists::CarPart p;
            p.goes = *said == '+' ? lists::Goes::on : *said == '-' ? lists::Goes::refused : lists::Goes::own;
            p.id = joaat("showroom " + std::to_string(all.carParts.size())), p.place = place;
            p.name = said + (p.goes != lists::Goes::own);
            all.carParts.push_back(std::move(p));
        }
    };
    // The walk through the workshop (pagerender_hook.cpp) counts on the order of the first ones in each list; more go behind them.
    add(joaat("paint1_colour"), {"+Harbour blue", "Signal red", "Sand", "Night black", "Mint", "Pearl White with a Hint of Pink", "Lime", "Copper", "Plum", "Sunset orange", "Silver", "Forest green"});
    const int32_t colours[] = {0x1F55C0, 0xC8202B, 0xC9B68F, 0x16171A, 0x7FE3C0, 0xF4ECEE, 0xA6CF3A, 0xB26A3F, 0x5F2E50, 0xF0785F, 0xB9BCC0, 0x24472F};
    for (std::size_t n = 0; n < all.carParts.size(); ++n) all.carParts[n].colour = colours[n];
    add(joaat("livery"), {"Racing stripes", "Two colours", "Flames", "Surf Club Anniversary Livery", "Number 27", "Palm leaves", "Old delivery van", "Checkers"});
    add(joaat("wheels"), {"+Five spokes", "Dish", "-Mesh", "Mesh", "Six spokes", "Deep dish", "Twin spokes", "Turbine", "Steel wheels", "Twenty Inch Forged Monoblock", "Star", "Classic wire"});
    add(kRimFinish, {"Polished", "Matt black", "Gold", "Body colour", "Bronze", "White", "Gunmetal"});
    add(joaat("bumper_f"), {"+Standard bumper", "Sport bumper", "Race bumper", "Wide Bumper with Four Fog Lights", "Smooth bumper", "Rally bumper", "Street bumper"});
    add(joaat("bonnet"), {"+Standard hood", "Vented hood", "Carbon hood", "Hood with scoop", "Drag hood", "Double vent hood", "Power bulge hood"});
    add(joaat("skirts"), {"Low skirts", "Race skirts", "Carbon skirts", "Side pipes", "Flared skirts", "Smooth skirts", "Short skirts"});
    add(joaat("spoiler"), {"Small spoiler", "Tall spoiler", "-Race wing", "Lip spoiler", "Ducktail", "Carbon Fibre Wing on Tall Aluminium Stands", "Roof spoiler"});
    add(joaat("lights_front"), {"Clear headlights", "Yellow headlights", "Smoked headlights", "Round headlights", "Blue headlights", "Rally headlights", "LED headlights"});
    add(joaat("window_tint_f_windscreen"), {"Light tint", "Dark tint", "Mirror tint", "Green tint", "Limousine tint", "Stock tint", "Sun strip"});
    add(joaat("seats"), {"+Standard seats", "-Bucket seats", "-Bucket seats", "Bucket seats", "Leather seats", "Sport Seats with Embroidered Headrests", "Race seats", "Bench seat"});
    add(joaat("steering"), {"Race steering wheel", "Wooden steering wheel", "Small steering wheel", "Leather steering wheel", "Flat steering wheel", "Chrome steering wheel", "Drift steering wheel"});
    add(joaat("induction"), {"+Small turbo", "Large turbo", "Twin turbo", "Supercharger", "Race turbo", "Anti lag turbo", "Street turbo"});
    add(kAirFilter, {"+Paper filter", "Open filter", "Sport filter", "Cone filter", "Race filter", "Cotton filter", "Cold air box"});
    add(kBuilds, {"Street build", "Track build", "Drag build", "Drift build", "Rally build", "Coast to Coast Endurance Build", "Show build"});
    add(kPlateStyle, {"+Black plate", "White plate", "Yellow plate", "Sunset plate", "Historic plate", "Manatee plate", "Plain plate"});
}

inline lists::Lists madeUpLists() {
    lists::Lists all;
    addClothes(all), addUniforms(all), addGun(all), addCar(all);
    return all;
}

// ---- The uniforms as the menu shows them ------------------------------------------------------------------------------
// The row "Uniform look" in its order, under the titles the menu gives them, and the look whose pieces are worth a walk: the one with the
// most names. A file of the release test has the pieces of a look or two, not of all.
struct UniformRow {
    std::vector<dresser::Uniform> uniforms;
    std::size_t at = 0;                // the place of the uniform with that look
    int look = 0;
    std::vector<std::string> pieces;  // the names in it, each once; none: no look of the row has any
};
inline UniformRow uniformRow(const lists::Lists& all) {
    std::vector<dresser::Found> found;
    for (std::size_t n = 0; n < dresser::kCandidates && found.size() < all.uniforms.size(); ++n) {
        const dresser::Candidate who = dresser::candidate(n);
        const uint64_t key = dresser::modelKey(dresser::modelName(who));
        if (std::any_of(all.uniforms.begin(), all.uniforms.end(), [key](const lists::Uniform& u) { return u.model == key; })) found.push_back({who, key});
    }
    UniformRow row;
    row.uniforms = dresser::uniformsOf(std::move(found));
    for (std::size_t i = 0; i < row.uniforms.size(); ++i) {
        std::map<int, std::vector<std::string>> looks;
        for (const lists::UniformPiece& p : all.uniformPieces)
            if (std::vector<std::string>* const names = p.model == row.uniforms[i].key && !p.name.empty() ? &looks[p.look] : nullptr; names && std::find(names->begin(), names->end(), p.name) == names->end())
                names->push_back(p.name);
        for (auto& [look, names] : looks)
            if (names.size() > row.pieces.size()) row.at = i, row.look = look, row.pieces = std::move(names);
    }
    return row;
}

// ---- Into the made-up game --------------------------------------------------------------------------------------------
inline void putClothes(Game& game, const lists::Lists& all) {
    // The many plain shirts of Game::fill() only make its list as long as the game's has to be: they are no clothes any more.
    for (Item& i : game.items)
        if (i.cls == goods::cls::clothing) i.cls = joaat("sample filler");
    for (const lists::Cloth& c : all.clothes) {
        Item i;
        i.hash = c.goods, i.cls = goods::cls::clothing, i.type = c.type;
        if (c.who == "Jason" || c.who == "Both") i.tags.push_back(goods::tag::jason);
        if (c.who == "Lucia" || c.who == "Both") i.tags.push_back(goods::tag::lucia);
        const std::pair<uint32_t, const std::string*> words[] = {{goods::label::name, &c.name}, {goods::label::variant, &c.variant}};
        for (const auto& [kind, text] : words)
            if (!text->empty()) i.labels.push_back({kind, *text});
        game.items.push_back(std::move(i));
    }
    for (const lists::UniformPiece& p : all.uniformPieces) {
        if (p.name.empty() || std::any_of(game.items.begin(), game.items.end(), [&p](const Item& i) { return i.hash == p.goods; })) continue;
        Item i;  // in no shop: a name and nothing else
        i.hash = p.goods, i.cls = joaat("sample uniform"), i.labels.push_back({goods::label::name, p.name});
        game.items.push_back(std::move(i));
    }
}
inline void putGuns(Game& game, const lists::Lists& all) {
    const auto drop = [&game](uint32_t hash) {
        game.items.erase(std::remove_if(game.items.begin(), game.items.end(), [hash](const Item& i) { return i.hash == hash; }), game.items.end());
    };
    for (Item& i : game.items)  // the two of Game::fill() under numbers the menu has pictures of
        if (i.hash == kRifle || i.hash == kPistol) i.hash = i.hash == kRifle ? kRifleInHand : kPistolInHand;
    for (const lists::Gun& g : all.guns) {
        std::vector<uint32_t> own, others;
        for (const lists::GunPlace& p : all.gunPlaces)
            if (p.gun == g.goods) {
                (p.own ? own : others).push_back(p.place);
                if (!p.name.empty()) game.words[p.place] = p.name;  // as in the game: the number of a place is the number of its text, too
                for (Item& i : game.items) i.fits.erase(std::remove(i.fits.begin(), i.fits.end(), p.place), i.fits.end());
            }
        drop(g.goods);
        Item gun;
        gun.hash = g.goods, gun.cls = goods::cls::weapon, gun.type = 9, gun.offers = own.empty() ? others : own;
        gun.offers.insert(gun.offers.begin(), joaat("sample ammunition"));
        const std::pair<uint32_t, const std::string*> words[] = {{goods::label::name, &g.name}, {goods::label::cls, &g.sort}, {goods::label::calibre, &g.calibre}, {goods::label::fireMode, &g.mode}};
        for (const auto& [kind, text] : words)
            if (!text->empty()) gun.labels.push_back({kind, *text});
        game.items.push_back(std::move(gun));
        std::vector<uint32_t> put;
        for (const lists::GunPart& p : all.gunParts) {
            if (p.gun != g.goods) continue;
            if (std::find(put.begin(), put.end(), p.goods) != put.end()) {  // it fits into another place as well
                for (Item& i : game.items)
                    if (i.hash == p.goods) i.fits.push_back(p.place);
                continue;
            }
            put.push_back(p.goods), drop(p.goods);
            Item i;
            i.hash = p.goods, i.type = p.type, i.fits = {p.place};
            i.cls = goods::familyOf(p.type) == goods::Family::none ? goods::cls::weaponPart : goods::cls::weaponDecoration;
            if (p.mark) i.tags = {p.mark};
            if (!p.name.empty()) i.labels.push_back({goods::label::name, p.name});
            if (std::find(own.begin(), own.end(), p.place) != own.end()) i.offers = others;
            const std::pair<uint32_t, int> changes[] = {{goods::effect::handling, p.handling}, {goods::effect::accuracy, p.accuracy}, {goods::effect::range, p.range}, {goods::effect::damage, p.damage}};
            for (const auto& [kind, value] : changes) {
                if (!value) continue;
                const uint32_t id = joaat("sample effect " + std::to_string(kind) + " " + std::to_string(value));
                game.effects[id] = {kind, value}, i.effects.push_back(id);
            }
            game.items.push_back(std::move(i));
        }
    }
}
inline void putCar(Game& game, const lists::Lists& all) {
    if (all.cars.empty()) return;
    CarKit& kit = game.kits.front();
    kit.groups.clear(), kit.collections.clear(), kit.own.clear(), game.parts.clear();
    game.presets = {{joaat("sample_version"), all.cars.front().model, {}}};
    for (const lists::CarPart& p : all.carParts) {
        game.parts.push_back({p.id, p.place});
        if (p.goes != lists::Goes::any) {  // as in the game: a few of its own, the many in groups
            if (kit.own.size() >= 200 && (kit.groups.empty() || kit.groups.back().size() >= 2000)) kit.groups.emplace_back();
            (kit.own.size() < 200 ? kit.own : kit.groups.back()).push_back(p.id);
        }
        if (!p.name.empty()) game.words[p.id] = p.name;  // the number of a part is the number of its text, too
        if (!p.placeName.empty()) game.words[p.place] = p.placeName;
        if (p.goes == lists::Goes::own && game.presets.front().parts.size() < 2) game.presets.front().parts.push_back(p.id);
    }
}
inline void put(Game& game, const lists::Lists& all) { putClothes(game, all), putGuns(game, all), putCar(game, all); }

}  // namespace vinco::sample
