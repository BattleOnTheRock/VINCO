// Wardrobe studio (2026-12-21; three columns 2026-12-22): dress the character on one screen. Included by
// vehicle_studio.inc (the studios share the menu's studio hooks); it needs uniforms.inc and the clothing catalogue of
// menu.cpp before it.
//
//   left    "Wearing now": the seven places (head, glasses, top, jacket, legs, feet, accessories), each with the picture
//           of the piece that is on. Where the game's code is the one of build 1.0.2.1 that is read once a second
//           (vinco::dresser); when it cannot be read the screen says so and lists what was tried on through the menu
//           instead, marked as such. x takes a piece off. BACK TO OWN LOOK takes everything tried on off and calls the Look
//           page's "Back to your own look" (vhuni::ownLook). The five sets are those of ME > Look (extra_rows.inc:
//           VINCO_Sets.ini, nothing new is stored).
//   middle  the character. PICTURES (default): the chosen piece's catalogue picture. LIVE [Lab]: the middle of the menu
//           stays open and a script camera stands in front of the character: whole body, following the place you pick,
//           or turned freely (mouse drag, wheel, Q / E). The views per place (distance, height, look-at height, lens)
//           stand in a table and are fitted into the part of the screen the columns leave
//           free; the camera calls are those of Freecam. Below it the bar of the chosen piece: picture, name, its
//           colour variants as dots (the catalogue's own swatch values) and the one main action.
//   right   the lists of the place with their counts, a search (name, colour or list), and the catalogue pieces for the
//           character you play (the game's own list) as a grid of 3 x 4 pictures. TRY ON puts the piece on with the
//           dresser's single-piece way (nothing is added to the save, the game puts the saved outfit back after a load).
//
// At a place of the game (vstudio::atPlace(), 2026-12-27): the same screen beside the wardrobe of a clothes shop. In the place of the chips to
// the other studios stand MY CLOTHES and ALL CLOTHES: what the game counts as yours, or the whole catalogue. Nothing is added to what you
// own. BACK TO WHAT I WORE puts on what you came in with, and what you wear when you leave stays on.
//
// Embedding (the character editor's first tab): drawEmbedded / inputEmbedded draw and drive the same three columns
// inside a rectangle of the host, without a top bar or footer and without a camera of their own; see "embedding" below.
// Untested in game on the day it was written (dressing itself works the Uniforms page's way). No row, page or saved setting is replaced.
}  // namespace
#include "grid_pick.h"
#include "studio_view.h"
#include "worn_place.h"
namespace {
namespace vhx { void setsRead(); std::string setText(int i); }  // extra_rows.inc (included later): the sets of ME > Look
namespace wstudio {
namespace dresser = vinco::dresser;
using vhhub::Rect;
constexpr int kPlaces = 7;
const char* const kPlaceName[kPlaces] = {"Head", "Glasses", "Top", "Jacket", "Legs", "Feet", "Accessories"};
// The view of each place, made from the body (studio_view.h): the middle of what is shown, above the character's own middle, and how many
// metres of it fit into the picture.
using studioview::View;
const View kView[kPlaces] = {studioview::viewOf(0.62f, 0.80f), studioview::viewOf(0.68f, 0.60f), studioview::viewOf(0.28f, 1.00f), studioview::viewOf(0.22f, 1.20f),
                             studioview::viewOf(-0.48f, 1.20f), studioview::viewOf(-0.85f, 0.70f, studioview::kLens, studioview::kRiseFeet), studioview::viewOf(0.10f, 1.10f)};
const View kWhole = studioview::viewOf(-0.05f, 2.20f);
// The pages "Hair" and "Tattoos" behind the seven places: wardrobe_salon.inc. Closed until they were seen in the game.
// Behind them "Street clothes": wardrobe_street.inc, closed for the same reason.
int salonPages() { return vinco::salon::allowed() ? 2 : 0; }
int pages() { return kPlaces + salonPages() + (vinco::street::allowed() ? 1 : 0); }
bool streetPage();
bool streetClick(int arg), streetInput(int wheel);
bool salonBack(), salonClick(int arg), salonInput(int wheel);
void salonTick(), streetTick();
View salonView(), streetView();
// Which catalogue categories belong to a place (clothes_words.h).
int placeOfCategory(const std::string& c) {
    static const std::pair<const char*, int> map[] = {
        {"Hats & caps", 0}, {"Helmets", 0}, {"Masks & bandanas", 0}, {"Headphones", 0}, {"Glasses", 1},
        {"T-shirts & tops", 2}, {"Tank tops", 2}, {"Shirts", 2}, {"Crop tops", 2}, {"Sweaters", 2}, {"Hoodies", 2},
        {"Bikini tops & bras", 2}, {"Corsets", 2}, {"Dresses", 2}, {"Swimsuits & bodysuits", 2}, {"Unitards & suits", 2}, {"Outfits", 2},
        {"Jackets", 3}, {"Vests", 3}, {"Body armor", 3},
        {"Pants", 4}, {"Shorts", 4}, {"Skirts", 4}, {"Bikini bottoms & leggings", 4}, {"Shoes", 5}, {"Socks", 5},
        {"Watches", 6}, {"Bracelets", 6}, {"Necklaces", 6}, {"Earrings", 6}, {"Rings", 6}, {"Gloves", 6}, {"Bags", 6}};
    for (const auto& m : map) if (c == m.first) return m.second;
    return -1;
}
// ---------------------------------------------------------------------------------------------------- state
bool g_open = false, g_live = false, g_camOn = false;
enum { V_WHOLE, V_FOLLOW, V_FREE };
int g_view = V_WHOLE;               // LIVE: whole body, follow the place, free turn
int g_place = 2, g_catSel = 0, g_sel = 0, g_first = 0, g_cam = -1;
bool streetPage() { return vinco::street::allowed() && g_place == pages() - 1; }
float g_turn = 0.f;                 // degrees around the character, 0 = in front
View g_is = kWhole;                 // the view the camera has now (it glides to the wanted one)
View g_free = kWhole;               // free turn: the view you made
struct Cat { std::string name; int total = 0, match = 0; };
std::vector<Cat> g_cats;            // the place's lists that have pieces for this character, largest first
std::vector<int> g_items;           // g_clothes indices of the open list (that match the search)
std::vector<uint32_t> g_itemHash;   // their numbers: still true when g_clothes was made anew and g_items is not yet
int g_placeTotal = 0, g_placeMatch = 0;
bool g_male = false;
int g_builtPlace = -1, g_builtCat = -1, g_builtMale = -1;
unsigned g_builtRev = ~0u;
unsigned g_builtMade = ~0u;         // the clothes list the lists here were made from (g_clothesMade)
unsigned g_drawnMade = ~0u;         // ... and the one the cards and dots on screen were drawn from
constexpr int kCols = 3, kRowsShown = 4;
std::unordered_map<uint32_t, int> g_byHash;  // item -> g_clothes index
std::vector<int> g_variants;        // g_clothes indices: the chosen piece in its other colours (itself included)
int g_variantsFor = -1;

// The search field: typed in onKey (searchKey), read on the script fiber.
std::mutex g_searchLock;
std::string g_searchText;
std::atomic<bool> g_searchOn{false};
std::atomic<unsigned> g_searchRev{0};
std::string searchText() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    return g_searchText;
}

// What is on, per place.
struct Slot { uint32_t item = 0; int index = -1; std::string name; bool here = false; int count = 0; };
Slot g_slot[kPlaces];
std::vector<dresser::Piece> g_parts;   // the clothes read from the game last (never the person's own parts)
std::unordered_set<uint32_t> g_on;  // every piece that is on: read from the game, else tried on through the menu
bool g_canRead = false;             // this game build lets the menu read what is worn
bool g_readable = false;            // ... and the last read worked
bool g_dirty = false;               // something was changed here since the own look was last noted
int g_onCount = 0;
Ped g_lastPed{};
ULONGLONG g_nextRead = 0, g_drawnAt = 0;
float g_dt = 0.016f;                // seconds since the last tick: turning is the same speed at every frame rate
struct Pending { int kind = 0; uint32_t item = 0; std::string name; ULONGLONG due = 0; } g_pending;  // 1 a piece, 2 the own look, 3 a set
constexpr int kSetRows = 5;         // vhx::kSets (extra_rows.inc)
std::string g_setLine[kSetRows];
bool g_setFull[kSetRows] = {};
ULONGLONG g_replaceUntil = 0;       // "replace a set": the rows offer REPLACE until then
ULONGLONG g_ownAgainUntil = 0;      // back to own look with nothing changed: only a second press within this time acts
int g_demo = 0;                     // page renderer only, see testSeed()
ULONGLONG g_holdSince = 0;          // NUM 0 held: back to the own look after kHoldMs
bool g_holdDone = false;
constexpr ULONGLONG kHoldMs = 700;
const char* const kHowTo = "Pick a place, then a piece. NUM 5 or a second click tries it on.";
// At a place.
bool g_mine = false;                          // only what is yours
std::unordered_map<uint32_t, bool> g_owned;   // what the game was asked about, piece by piece
std::vector<uint32_t> g_ownAsk;               // still to be asked, the open place's pieces last: they are taken from the end
unsigned g_ownRev = 0, g_builtOwn = 0;
std::vector<dresser::Piece> g_entry;          // what you wore when you came
bool g_entryKnown = false;
bool mineOnly() { return g_mine && vstudio::atPlace(); }
std::string g_status = kHowTo;
int g_statusFor = -1;  // the catalogue index a message without a name speaks of: gone when another piece is chosen
bool g_statusBusy = false;

bool male() { return PED::IS_PED_MALE(me()) != FALSE; }
std::string num(int n) { return vhui::grouped(static_cast<uint64_t>(std::max(0, n))); }  // 1495 -> "1,495"
void say(const std::string& text, bool busy = false) { g_status = text, g_statusBusy = busy, g_statusFor = -1; }

// ---------------------------------------------------------------------------------------------------- the lists
void build() {
    if (!g_clothesLoaded) loadClothing();
    g_male = male();
    const char* who = g_male ? "Jason" : "Lucia";
    const bool newList = g_builtMade != g_clothesMade;  // the places in g_clothes are others then
    if (newList || g_builtMale != (g_male ? 1 : 0)) {  // the catalogue by item, this character's entry first
        g_byHash.clear();
        for (size_t i = 0; i < g_clothes.size(); ++i) {
            const auto it = g_byHash.find(g_clothes[i].hash);
            if (it == g_byHash.end() || g_clothes[i].who == who) g_byHash[g_clothes[i].hash] = static_cast<int>(i);
        }
    }
    const unsigned rev = g_searchRev.load();
    std::vector<std::string> words;
    {
        std::istringstream in(searchText());
        for (std::string w; in >> w;) words.push_back(w);
    }
    auto matches = [&](const ClothingItem& c) {
        if (words.empty()) return true;
        const std::string hay = textcore::searchable(c.base + " " + c.variant + " " + c.category);
        for (const std::string& w : words) if (hay.find(w) == std::string::npos) return false;
        return true;
    };
    const std::string wasCat = g_catSel >= 0 && static_cast<size_t>(g_catSel) < g_cats.size() && g_builtPlace == g_place ? g_cats[static_cast<size_t>(g_catSel)].name : std::string();
    const uint32_t wasPiece = g_builtPlace == g_place ? gridpick::pieceAt(g_itemHash, g_sel) : 0;
    const bool saidOfIt = g_statusFor >= 0 && wasPiece && g_items[static_cast<size_t>(g_sel)] == g_statusFor;
    const bool newSearch = rev != g_builtRev;
    g_cats.clear();
    g_placeTotal = g_placeMatch = 0;
    std::unordered_map<std::string, int> placeOf;  // 33 names: looked up once each
    for (const auto& x : g_clothes) {
        if (!vhclothes::isFor(x.who, who)) continue;
        auto p = placeOf.find(x.category);
        if (p == placeOf.end()) p = placeOf.emplace(x.category, placeOfCategory(x.category)).first;
        if (p->second != g_place || (mineOnly() && !g_owned[x.hash])) continue;
        auto c = std::find_if(g_cats.begin(), g_cats.end(), [&](const Cat& k) { return k.name == x.category; });
        if (c == g_cats.end()) c = g_cats.insert(g_cats.end(), Cat{x.category, 0, 0});
        const bool m = matches(x);
        ++c->total, ++g_placeTotal;
        if (m) ++c->match, ++g_placeMatch;
    }
    std::stable_sort(g_cats.begin(), g_cats.end(), [](const Cat& a, const Cat& b) { return a.total != b.total ? a.total > b.total : a.name < b.name; });
    const int n = static_cast<int>(g_cats.size());
    if (!wasCat.empty())  // the lists keep their order, the open one stays open
        for (int i = 0; i < n; ++i) if (g_cats[static_cast<size_t>(i)].name == wasCat) g_catSel = i;
    g_catSel = std::clamp(g_catSel, 0, std::max(0, n - 1));
    if (newSearch && n && !g_cats[static_cast<size_t>(g_catSel)].match)  // nothing found in the open list: the first list that has something
        for (int i = 0; i < n; ++i) if (g_cats[static_cast<size_t>(i)].match) { g_catSel = i; break; }
    g_items.clear(), g_itemHash.clear();
    if (n)
        for (size_t i = 0; i < g_clothes.size(); ++i) {
            const auto& x = g_clothes[i];
            if (x.category == g_cats[static_cast<size_t>(g_catSel)].name && vhclothes::isFor(x.who, who) && matches(x) && (!mineOnly() || g_owned[x.hash])) g_items.push_back(static_cast<int>(i)), g_itemHash.push_back(x.hash);
        }
    const gridpick::Pick pick = gridpick::again({g_sel, g_first, true}, wasPiece, g_itemHash, kCols, kRowsShown);  // the same piece, wherever it stands now
    g_sel = pick.at, g_first = pick.first;
    if (g_statusFor >= 0) {
        if (saidOfIt && pick.kept) g_statusFor = g_items[static_cast<size_t>(g_sel)];
        else say(kHowTo);
    }
    g_builtPlace = g_place, g_builtCat = g_catSel, g_builtMale = g_male ? 1 : 0, g_builtRev = rev, g_builtMade = g_clothesMade, g_builtOwn = g_ownRev;
    g_variantsFor = -1;
}
void ensureBuilt() {
    if (g_builtPlace != g_place || g_builtCat != g_catSel || g_builtRev != g_searchRev.load() || g_builtMade != g_clothesMade || g_builtOwn != g_ownRev ||
        g_builtMale != (g_male ? 1 : 0))
        build();
}
int gridRows() { return (static_cast<int>(g_items.size()) + kCols - 1) / kCols; }
void showSelection() {  // the grid follows the chosen piece
    const int row = g_sel / kCols;
    if (row < g_first) g_first = row;
    if (row >= g_first + kRowsShown) g_first = row - kRowsShown + 1;
    g_first = std::clamp(g_first, 0, std::max(0, gridRows() - kRowsShown));
}
void setPlace(int p) {
    g_place = (p + pages()) % pages();
    g_catSel = g_sel = g_first = 0;
    g_builtPlace = -1;
}
void setCat(int c) {
    g_catSel = std::clamp(c, 0, std::max(0, static_cast<int>(g_cats.size()) - 1));
    g_sel = g_first = 0;
    g_builtCat = -1;
}
int chosen() { return g_sel >= 0 && static_cast<size_t>(g_sel) < g_items.size() ? g_items[static_cast<size_t>(g_sel)] : -1; }
// The chosen piece in its other colours: the catalogue's entries with the same list, name and character.
const std::vector<int>& variants() {
    const int sel = chosen();
    if (sel == g_variantsFor) return g_variants;
    g_variantsFor = sel;
    g_variants.clear();
    if (sel < 0) return g_variants;
    const ClothingItem& c = g_clothes[static_cast<size_t>(sel)];
    for (size_t i = 0; i < g_clothes.size(); ++i) {
        const ClothingItem& x = g_clothes[i];
        if (x.base == c.base && x.category == c.category && x.who == c.who && (!mineOnly() || g_owned[x.hash])) g_variants.push_back(static_cast<int>(i));
    }
    return g_variants;
}

// ---------------------------------------------------------------------------------------------------- what is on
bool triedHere(uint32_t item) {
    const auto& ours = dresser::ours();  // after a load without "Keep after loads" it is empty
    return std::any_of(ours.begin(), ours.end(), [item](const dresser::Ours& o) { return o.goods == item; });
}
bool isOn(uint32_t item) { return g_on.count(item) != 0; }
wornplace::Seen g_seen;  // the kinds of the pieces that were read from the game
// The catalogue knows the place of its pieces. For one of a uniform it is the kind that the game or the list of the Look page gives.
int placeOfItem(uint32_t item, int* index = nullptr, std::string* name = nullptr) {
    const auto it = g_byHash.find(item);
    if (it != g_byHash.end()) {
        const ClothingItem& c = g_clothes[static_cast<size_t>(it->second)];
        if (index) *index = it->second;
        if (name) *name = c.base;
        if (const int p = placeOfCategory(c.category); p >= 0) return p;
    }
    const std::string kind = g_seen.title(item);
    if (it == g_byHash.end() && name && name->empty()) {  // a piece no shop has, from a uniform
        *name = vinco::goods::wordsFor(item);
        if (name->empty()) *name = kind;
    }
    return wornplace::placeOfPieceCat(kind);
}
void readSets() {  // the five rows, as the Look page words them: "Set 2: 6 clothes, 2 weapons" or "Set 2: empty"
    vhx::setsRead();
    for (int i = 0; i < kSetRows; ++i) {
        const std::string t = vhx::setText(i);
        const size_t at = t.find(": ");
        g_setLine[i] = at == std::string::npos ? t : t.substr(at + 2);
        g_setFull[i] = g_setLine[i] != "empty";
    }
}
// Once a second while the screen shows: what the game says is on, else what was tried on through the menu, newest first.
void refreshWorn() {
    const Ped p = me();
    if (p != g_lastPed) {  // a load or another character: the game's own outfit is on again
        g_lastPed = p;
        g_dirty = false;
    }
    g_male = male();
    if (g_builtMade != g_clothesMade) build();
    g_parts.clear();
    g_canRead = dresser::readable();
    bool read = false;
    if (g_canRead && p.valid())
        if (const auto all = dresser::worn(p)) read = true, g_parts = dresser::clothesOf(*all);  // not the person: head, skin, hair, body layers
    if (g_demo == 2) {  // page renderer: the look of a game build that can be read
        read = g_canRead = true;
        for (const dresser::Ours& o : dresser::ours()) g_parts.push_back(dresser::pieceOf(o.goods, 0, joaat("tshirts")));
    }
    g_readable = read;
    if (read && vstudio::atPlace() && !g_entryKnown) {
        g_entry = g_parts, g_entryKnown = true;
        for (const dresser::Piece& x : g_entry) g_owned[x.goods] = true;  // you came in with it: yours, whatever its count says
        ++g_ownRev;
    }
    for (Slot& s : g_slot) s = Slot{};
    g_on.clear();
    auto put = [&](uint32_t item, const std::string& known) {
        int index = -1;
        std::string name = known;
        const int place = placeOfItem(item, &index, &name);
        if (name.empty()) name = wsHex(item);
        g_on.insert(item);
        Slot& s = g_slot[place];
        const bool here = triedHere(item);
        if (!s.count++ || (here && !s.here)) s.item = item, s.index = index, s.name = name, s.here = here;  // a piece of yours from here first
    };
    if (read) {
        for (const dresser::Piece& x : g_parts) g_seen.note(x.goods, x.category), put(x.goods, {});
    } else {
        const auto& ours = dresser::ours();
        for (auto o = ours.rbegin(); o != ours.rend(); ++o)
            if (!g_on.count(o->goods)) put(o->goods, o->name);
    }
    g_onCount = static_cast<int>(g_on.size());
    readSets();
}
// Something of the menu's is on: a piece or a set from here, a piece or a uniform of the Look page.
bool changed() { return g_dirty || dresser::uniformOn() || !dresser::ours().empty(); }
void takeOffItem(uint32_t item, const std::string& name) {
    const Ped p = me();
    if (!p.valid() || !item) return say("No player character right now.");
    if (dresser::busy()) return say("Still busy with the last piece: a moment.", true);
    if (!dresser::takeOff(item).ok()) return say(name + ": could not be taken off right now.");  // notes your own clothes before the first change
    g_dirty = true;
    say(name + ": taken off.");
    logLine(("VINCO: wardrobe studio: take off " + name + " (" + wsHex(item) + ")").c_str());
    g_nextRead = GetTickCount64() + 300;
}
void tryOn(int index) {
    if (index < 0 || static_cast<size_t>(index) >= g_items.size()) return;
    const ClothingItem& c = g_clothes[static_cast<size_t>(g_items[static_cast<size_t>(index)])];
    const Ped p = me();
    if (!p.valid()) return say("No player character right now.");
    if (isOn(c.hash)) return takeOffItem(c.hash, c.base);  // on already: off
    if (dresser::busy()) return say("Still busy with the last piece: a moment.", true);
    if (dresser::wearPiece({c.hash, 0, {}, c.base}, true).outcome == vinco::Outcome::waiting) {
        g_pending = {1, c.hash, c.base, 0};
        g_dirty = true;
        say(c.base + ": loading ...", true);
        logLine(("VINCO: wardrobe studio: try on " + c.base + " (" + wsHex(c.hash) + ")").c_str());
    } else {
        say(dresser::ready() ? "Your character cannot be read right now. Try again in a moment."
                           : "Trying on needs game build 1.0.2.1: the clothes routines are not where the menu expects them.");
    }
    g_nextRead = GetTickCount64() + 900;
}
void takeOffPlace(int place) {
    if (place < 0 || place >= kPlaces || !g_slot[place].item) return;
    const Slot s = g_slot[place];
    takeOffItem(s.item, s.name);
}
// Everything tried on through the menu comes off, then the Look page's "Back to your own look": the clothes from before
// when they could be read, else your character's standard look (the game's own; saved outfits are at any wardrobe). With
// nothing changed it would only cost you the outfit you chose in the game, so that takes a second press.
void backToOwn() {
    const Ped p = me();
    if (!p.valid()) return say("No player character right now.");
    if (dresser::busy()) return say("Still busy with the last piece: a moment.", true);
    if (salonBack() && !changed()) return;  // hair and tattoos go back by themselves, before the clothes
    if (!dresser::ready()) return say("Back to own look needs game build 1.0.2.1. Your saved outfits are at any wardrobe.");  // trying on too: nothing is on
    const ULONGLONG now = GetTickCount64();
    if (!changed() && !vhlook::offered() && now >= g_ownAgainUntil) {
        g_ownAgainUntil = now + 6000;
        return say(dresser::ownClothes(static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(p)))
                       ? "Nothing of the menu is on. Once more: the clothes from before your last change."
                       : "Nothing of the menu is on. Once more: your character's standard look.");
    }
    g_ownAgainUntil = 0;
    const size_t tried = dresser::ours().size();
    vhuni::ownLook();
    const bool started = dresser::busy();
    const bool off = !started && tried && dresser::takeOffOurs().ok();  // at least these
    logLine(("VINCO: wardrobe studio: back to own look, " + std::to_string(tried) + " tried-on piece(s), " + (started ? "started" : off ? "only they are off" : "not started")).c_str());
    if (started) {
        g_pending = {2, 0, {}, 0};
        say("Back to your own look: loading ...", true);
    } else {
        ::vhfault::guard(::vhfault::Guard::ownLook);
        say(off ? "The pieces tried on are off. Your own look could not be put back right now."
                : "Your own look could not be put back right now. Try again in a moment.");
    }
    g_nextRead = now + 400;
}
// At a place: what you came in with goes on again, whatever was tried on since. Without a reading of it the usual way back.
void forgetTried() {  // what you came in with goes on again: the pieces tried on since are no longer kept on you
    const auto came = [](uint32_t item) { return std::any_of(g_entry.begin(), g_entry.end(), [item](const dresser::Piece& x) { return x.goods == item; }); };
    const std::vector<dresser::Ours> tried = dresser::ours();
    for (const dresser::Ours& o : tried) if (!came(o.goods)) dresser::forget(o.goods);
    g_dirty = false;
}
void backToEntry() {
    const Ped p = me();
    if (!p.valid()) return say("No player character right now.");
    if (dresser::busy()) return say("Still busy with the last piece: a moment.", true);
    if (!g_entryKnown || g_entry.empty()) return backToOwn();
    refreshWorn();
    if (g_readable && g_parts.size() == g_entry.size() &&
        std::all_of(g_entry.begin(), g_entry.end(), [](const dresser::Piece& x) { return isOn(x.goods); }))
        return say("You wear what you came in with.");
    const vinco::Answer a = dresser::wearSet(g_entry, vhlang::tr("what you came in with"));
    if (a.outcome != vinco::Outcome::waiting) return say("What you came in with could not be put back right now. Try again in a moment.");
    g_pending = {4, 0, {}, 0};
    say("Back to what you came in with: loading ...", true);
    logLine(("VINCO: wardrobe studio: back to what was worn on the way in, " + std::to_string(g_entry.size()) + " pieces").c_str());
    g_nextRead = GetTickCount64() + 900;
}
void goBack() { vstudio::atPlace() ? backToEntry() : backToOwn(); }
void setMine(bool on) {
    if (!vstudio::atPlace() || on == g_mine) return;
    g_mine = on, g_catSel = g_sel = g_first = 0, g_builtPlace = -1;
    say(on ? "Your own clothes." : "All clothes of the catalogue. What is not yours is only tried on: the game takes it off after a load.");
}
int g_askMade = -1;  // the catalogue the questions were made for
void askOwned() {  // a few pieces a tick: what the game counts as yours
    if (!vstudio::atPlace()) return;
    if (g_askMade != static_cast<int>(g_clothesMade)) {  // a new visit, or the catalogue was made anew
        g_askMade = static_cast<int>(g_clothesMade);
        g_ownAsk.clear();
        const char* who = male() ? "Jason" : "Lucia";
        std::vector<uint32_t> first;
        for (const auto& x : g_clothes)
            if (const int p = vhclothes::isFor(x.who, who) ? placeOfCategory(x.category) : -1; p >= 0 && !g_owned.count(x.hash)) (p == g_place ? first : g_ownAsk).push_back(x.hash);
        g_ownAsk.insert(g_ownAsk.end(), first.begin(), first.end());
    }
    if (g_ownAsk.empty()) return;
    for (int i = 0; i < 40 && !g_ownAsk.empty(); ++i) {
        const uint32_t item = g_ownAsk.back();
        const int n = wardrobeCount(item);
        if (n < 0) {
            g_ownAsk.clear();
            logLine("VINCO: wardrobe studio: what you own cannot be read: all clothes are shown");
            if (g_mine) setMine(false), say("What you own cannot be read right now: all clothes are shown.");
            return;
        }
        g_owned[item] = n > 0 || g_owned[item], g_ownAsk.pop_back();
    }
    static ULONGLONG next = 0;
    if (const ULONGLONG now = GetTickCount64(); g_ownAsk.empty() || now >= next) next = now + 400, ++g_ownRev;
}
void setWear(int i) {
    if (i < 0 || i >= kSetRows || !g_setFull[i]) return;
    if (dresser::busy()) return say("Still busy with the last piece: a moment.", true);
    vhx::g_setPick = i;
    vhx::setWear();  // its own messages say what goes on (clothes of this character, weapons you do not own)
    if (dresser::busy()) {
        g_pending = {3, static_cast<uint32_t>(i + 1), {}, 0};
        g_dirty = true;
        say("Set " + std::to_string(i + 1) + ": going on, up to 10 seconds.", true);
    } else say("Set " + std::to_string(i + 1) + ": its clothes did not start. The message says why.");
    g_nextRead = GetTickCount64() + 900;
}
void setSave(int i) {
    if (i < 0 || i >= kSetRows) return;
    if (!g_readable) return say("A set needs what you wear, and that cannot be read right now.");
    const std::string before = g_setLine[i];
    vhx::g_setPick = i;
    vhx::setSave();  // says itself what it saved, or why not
    g_replaceUntil = 0;
    readSets();
    say(g_setFull[i] ? "Set " + std::to_string(i + 1) + ": " + g_setLine[i] : "Set " + std::to_string(i + 1) + ": not saved. The message says why.");
}
// The piece, look or set that was loading has ended (the dresser is idle again) and the game had half a second to
// show it: what came of it, from a fresh reading where the game can be read.
void resolvePending() {
    const Pending was = g_pending;
    g_pending = {};
    refreshWorn();
    g_nextRead = GetTickCount64() + 1000;
    if (was.kind == 1) {
        if (!triedHere(was.item)) return say(was.name + ": did not go on. The log says why.");
        if (g_readable && !isOn(was.item)) return say(was.name + ": taken by the game, but not on you.");
        // What it took the place of is no longer worn, so it is not kept as tried on either. Accessories have several
        // slots: without a reading they all stay in the list.
        struct Tried { uint32_t item; };
        std::vector<Tried> tried;
        for (const dresser::Ours& o : dresser::ours()) tried.push_back({o.goods});
        const std::vector<Tried> before = tried;
        const size_t gone = wornplace::dropReplaced(tried, was.item, g_readable, [](uint32_t item) { return placeOfItem(item); }, [](uint32_t) { return true; }, isOn);
        for (const Tried& t : before)
            if (std::none_of(tried.begin(), tried.end(), [&](const Tried& left) { return left.item == t.item; })) dresser::forget(t.item);
        if (gone && !g_readable) refreshWorn();
        return say(was.name + ": on.");
    }
    if (was.kind == 2) {
        const auto* const own = dresser::ownClothes(static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(me())));
        g_dirty = false;
        if (!g_readable || !own)
            return say("Your character's standard look: sent to the game. Saved outfits are at any wardrobe.");
        int on = 0;
        for (const dresser::Piece& x : *own) on += isOn(x.goods);
        const int all = static_cast<int>(own->size());
        return say(on == all ? std::string("Your own clothes are back on.")
                             : "Your own clothes: " + std::to_string(on) + " of " + std::to_string(all) + " pieces are back on.");
    }
    if (was.kind == 4) {
        forgetTried();
        const auto on = std::count_if(g_entry.begin(), g_entry.end(), [](const dresser::Piece& x) { return isOn(x.goods); });
        return say(!g_readable || on == static_cast<std::ptrdiff_t>(g_entry.size()) ? std::string("You wear what you came in with.")
                                                                                    : "What you came in with: " + std::to_string(on) + " of " + std::to_string(g_entry.size()) + " pieces are back on.");
    }
    if (was.kind == 3) say("Set " + std::to_string(was.item) + ": done. The log lists the pieces.");
}

// ---------------------------------------------------------------------------------------------------- live camera
struct Lay { Rect left, right, mid, bar; };  // the three columns and the bar of the chosen piece
extern Lay g_lay;                            // as drawn last
View wantedView() { return g_view == V_FREE ? g_free : g_view == V_FOLLOW ? (g_place < kPlaces ? kView[g_place] : streetPage() ? streetView() : salonView()) : kWhole; }
// Puts a script camera in front of the character as the view chips say. The camera is the caller's: the studio's own
// (camStart) or the host's when the wardrobe is embedded. The views were made for a whole screen; here they are fitted
// into the free part between the columns and above the bar: a wider lens instead of more distance (walls), and the
// picture shifted so that the character stands in the middle of that part.
void aimCamera(int cam) {
    const Ped p = me();
    if (cam < 0 || !p.valid()) return;
    const View to = wantedView();
    studioview::glide(g_is, to, g_dt);
    const float top = g_lay.mid.y + 52.f, bottom = g_lay.bar.y - 48.f, room = std::clamp(bottom - top, 300.f, vhui::kRefH);
    const float half = std::tan(g_is.fov * 0.5f * 0.0174533f) * vhui::kRefH / room;  // the lens is given as its vertical angle
    const float nx = (g_lay.mid.x + g_lay.mid.w / 2) / (vhui::kRefW / 2) - 1.f, ny = 1.f - (top + bottom) / 2 / (vhui::kRefH / 2);
    const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, FALSE);
    const float yaw = (headingDeg(p) + g_turn) * 0.0174533f, sn = std::sin(yaw), cs = std::cos(yaw);
    // In front of the character: the heading's forward direction is (-sin, cos). The camera looks back at it, so its own
    // right is (-cos, -sin).
    const float side = -nx * half * g_is.dist * vhui::kRefW / vhui::kRefH, lift = -ny * half * g_is.dist;
    const float tx = c.x - cs * side, ty = c.y - sn * side, tz = c.z + lift;
    CAM::SET_CAM_COORD(cam, vec(tx - sn * g_is.dist, ty + cs * g_is.dist, tz + g_is.up), FALSE);
    CAM::POINT_CAM_AT_COORD(cam, vec(tx, ty, tz + g_is.look));
    CAM::SET_CAM_FOV(cam, std::clamp(std::atan(half) * 2.f / 0.0174533f, 15.f, 80.f));
}
void setView(int v) {
    v = std::clamp(v, 0, 2);
    if (v == g_view && v != V_FREE) g_turn = 0.f;  // the chosen chip once more: from the front again
    if (v == V_FREE && g_view != V_FREE) g_free = g_is;
    g_view = v;
}
void freeFromNow() {  // a drag or the wheel: the view is yours from here on
    if (g_view != V_FREE) g_free = g_is, g_view = V_FREE;
}
void camStop() {
    if (!g_camOn) return;
    releaseCam(g_cam);
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    g_camOn = false;
    logLine("VINCO: wardrobe studio: live camera off");
}
bool camStart() {
    if (g_camOn) return true;
    const Ped p = me();
    if (g_camMode != CAM_OFF) { say("Live view: switch Freecam off first."); return false; }
    if (!p.valid() || myVehicle().valid()) { say("Live view: get out of the vehicle first."); return false; }
    fovRelease();
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) { say("Live view: the game gave no camera. Pictures stay."); return false; }
    g_is = kWhole;
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camOn = true;
    logLine("VINCO: wardrobe studio: live camera on");
    return true;
}
void camAim() {
    const Ped p = me();
    if (!p.valid() || myVehicle().valid()) { g_live = false; return camStop(); }
    aimCamera(g_cam);
}
bool shown() { return ::g_open && GetTickCount64() - g_drawnAt < 400; }  // the columns are on screen, standalone or embedded
void tick() {
    static studioview::Steps steps;
    g_dt = steps.next();
    const bool want = g_open && g_live && vstudio::liveMay() && ::g_open;  // the studio's own camera: never while the wardrobe is embedded
    if (!want) {
        if (g_camOn) camStop();
        if (!vstudio::liveMay()) g_live = false;  // Labs switched off: pictures
        if (!::g_open) g_open = false;
    } else if (camStart()) camAim();
    else g_live = false;
    if (!shown()) {  // not on screen: no key is kept for the search field
        g_searchOn = false;
        g_holdSince = 0;
        return;
    }
    salonTick(), streetTick();
    askOwned();
    const ULONGLONG now = GetTickCount64();
    if (g_pending.kind && !dresser::busy()) {
        if (!g_pending.due) g_pending.due = now + 500;
        else if (now >= g_pending.due) resolvePending();
    }
    if (now >= g_nextRead) {
        g_nextRead = now + 1000;
        refreshWorn();
    }
}

// ---------------------------------------------------------------------------------------------------- drawing
// H_CLOSE and H_VEHICLE are read by the shell (vehicle_studio.inc click).
enum { H_CLOSE = 1, H_LIVE, H_PICTURES, H_WHOLE, H_VEHICLE, H_OWN, H_SEARCH, H_SEARCH_CLEAR, H_TRY, H_REPLACE, H_UNDO, H_MORE, H_MINE, H_ALL, H_VIEW = 20, H_PLACE = 100,
       H_OFF = 120, H_SET_WEAR = 140, H_SET_SAVE = 150, H_CAT = 200, H_DOT = 400, H_CARD = 1000 };
constexpr int kBase = 100000;  // this screen's share of HIT_STUDIO (vehicle_studio.inc passes them on)
constexpr float kBar = 64.f, kFootY = 1024.f, kPieceBarH = 106.f;
constexpr uint32_t kTileBack = 0x172231FF;  // the catalogue pictures' own background, baked into the atlas: never themed
constexpr uint32_t kPinkBack = 0x3D1F31FF, kPinkLine = 0x7A3459FF, kPink = 0xFF8FC2FF, kOverGame = 0x0B1016F2;

// The three columns inside a rectangle: wearing now, the character (kept free in LIVE), the pieces.
Lay layOf(float x, float y, float w, float h) {
    const float lw = std::floor(std::clamp(w * 0.1886f, 320.f, 356.f)), rw = std::floor(std::clamp(w * 0.2648f, 440.f, 500.f)), gap = 20.f;
    Lay l;
    l.left = {x, y, lw, h};
    l.right = {x + w - rw, y, rw, h};
    l.mid = {x + lw + gap, y, w - lw - rw - 2 * gap, h};
    l.bar = {l.mid.x, y + h - kPieceBarH, l.mid.w, kPieceBarH};
    return l;
}
// How the columns behave: the standalone screen uses all four, a host sets g_embed (see "embedding" below).
struct Embed {
    bool live = false;       // the middle shows the game (the host's camera): nothing is painted over it but the bar
    bool viewChips = false;  // draw Whole body / Follow the place / Free turn and take the mouse and Q / E for them
    bool placeKeys = false;  // NUM 7 / 9 switch the place (else they stay the host's; Page Up / Down always do)
    bool holdBack = false;   // NUM 0 held for 0.7 s: back to the own look (else NUM 0 stays the host's)
};
Embed g_embed;
Lay g_lay = layOf(16, 80, 1888, 928);  // as drawn last: the mouse needs it

void hitW(const Rect& r, int arg) { hitRect(r, HIT_STUDIO, kBase + arg); }
// Text widths come from the font's own numbers (font_widths.h): chips, cut names and key hints fit without guessing.
float letters(const std::string& shown, float px) { return vhfont::width(shown, px); }
float wide(const std::string& english, float px) { return letters(vhlang::tr(english), px); }
float wide(const vhlang::Shown& shown, float px) { return letters(shown.text, px); }
vhlang::Shown fit(const std::string& english, float w, float px) { return vhui::cutTo(english, px, w); }
// The translated text in lines of at most W pixels; more than MOST lines: the last one ends with " ...".
std::vector<vhlang::Shown> wrapped(const std::string& english, float w, float px, size_t most) { return vhhub::wrapTo(english, px, w, most); }
void panel(const Rect& r) {
    vhhub::softR(r, (vhui::kCard & 0xFFFFFF00u) | 0xFF, 12);
    vhhub::softFrame(r, vhui::kLine, 12);
}
float tagW(const std::string& s) { return wide(s, 12.f) + 16.f; }
void tag(float x, float y, const std::string& s, uint32_t c) {
    const float w = tagW(s);
    vhhub::softR({x, y, w, 20}, vhhub::alpha(c, 0x30), 5);
    vhhub::TC(s, x + w / 2, y, 20, 12.f, c, 1);
}
void chip(const Rect& r, const std::string& s, bool on, uint32_t tone, int arg, bool ghost = false) {
    const float rad = r.h / 2;
    if (on) {
        vhhub::softR(r, ghost ? 0x0F2B27F0 : vhhub::alpha(tone, 0x38), rad);
        vhhub::softFrame(r, vhhub::alpha(tone, 0x90), rad);
    } else if (ghost) {  // over the game's picture
        vhhub::softR(r, kOverGame, rad);
        vhhub::softFrame(r, vhui::kLine, rad);
    } else vhhub::softR(r, vhui::kTrack, rad);
    vhhub::TC(s, r.x + r.w / 2, r.y, r.h, 12.5f, on ? tone : ghost ? vhui::kMuted : vhui::kSoft, 1);
    hitW(r, arg);
}
void numberDot(float x, float y, float d, int n, bool on) {
    vhhub::softR({x, y, d, d}, on ? vhui::kMint : vhui::kTrack, d / 2);
    vhhub::TC(std::to_string(n), x + d / 2, y, d, 12.5f, on ? vhui::kInk : vhui::kSoft, 1);
}
// softR in the pictures' own colour, past the theme: the atlas tiles carry that colour in every look and skin.
void tileBox(const Rect& r, float radius) {
    int in[16];
    const int k = vhhub::cornerInsets(r, radius, in);
    for (int i = 0; i < k; ++i) {
        const float x = static_cast<float>(in[i]);
        vinco::draw::fill({vhhub::fx(r.x + x), vhhub::fy(r.y + i), vhhub::fx(r.w - 2 * x), vhhub::fy(1)}, kTileBack);
        vinco::draw::fill({vhhub::fx(r.x + x), vhhub::fy(r.y + r.h - 1 - i), vhhub::fx(r.w - 2 * x), vhhub::fy(1)}, kTileBack);
    }
    vinco::draw::fill({vhhub::fx(r.x), vhhub::fy(r.y + k), vhhub::fx(r.w), vhhub::fy(r.h - 2.f * k)}, kTileBack);
}
// How much of a 240 px wide tile the pieces of a list need (measured over the atlas 2026-12-22): garments hang in the
// middle of their tile with empty sides, shoes, glasses and jewellery fill it. The empty sides are cut in a tall box.
float tileNeeds(const std::string& category) {
    static const std::pair<const char*, float> map[] = {
        {"Dresses", 150.f}, {"Pants", 150.f}, {"Swimsuits & bodysuits", 150.f}, {"Unitards & suits", 150.f}, {"Vests", 150.f}, {"Body armor", 150.f},
        {"Masks & bandanas", 150.f}, {"Corsets", 150.f}, {"Socks", 150.f}, {"Helmets", 150.f}, {"Tank tops", 150.f},
        {"T-shirts & tops", 180.f}, {"Shirts", 180.f}, {"Shorts", 176.f}, {"Skirts", 168.f}};
    for (const auto& m : map) if (category == m.first) return m.second;
    return static_cast<float>(vhthumbs::kTileW);
}
// A piece's catalogue picture in the middle of a box, as large as it fits. False: the atlas has none.
bool tile(uint32_t item, const Rect& box, float radius = 6.f) {
    tileBox(box, radius);
    if (!item) return false;
    vhthumbs::TileRef ref;
    if (!g_thumbIndex.Find("clothing", "native_hash32", clothHash(item), ref)) return false;
    const int texture = g_thumbPages.Acquire(thumbPageFile("clothing", ref.page));
    if (texture < 0) return false;
    const vhthumbs::SourceRect src = vhthumbs::tileRect(ref.tile);
    const auto known = g_byHash.find(item);
    const float full = static_cast<float>(src.w), tall = static_cast<float>(src.h);
    const float needs = known == g_byHash.end() ? full : tileNeeds(g_clothes[static_cast<size_t>(known->second)].category);
    const int cut = static_cast<int>(std::clamp(tall * box.w / box.h, needs, full));  // source pixels across
    const float scale = std::min(box.w / static_cast<float>(cut), box.h / tall), w = static_cast<float>(cut) * scale, h = tall * scale;
    vinco::draw::image(texture, {vhhub::fx(box.x + (box.w - w) / 2), vhhub::fy(box.y + (box.h - h) / 2), vhhub::fx(w), vhhub::fy(h)},
                       {src.x + (src.w - cut) / 2, src.y, cut, src.h});
    return true;
}
float keycap(float x, float cy, const std::string& key, const std::string& label) {
    const float w = std::max(26.f, 18.f + letters(key, 12.5f));
    vhhub::softR({x, cy - 13, w, 26}, 0x222B38FF, 5);
    vhhub::TC(key, x + w / 2, cy - 13, 26, 12.5f, vhui::kSoft, 1);
    vhhub::T(label, x + w + 8, cy - 9, 13, vhui::kMuted);
    return x + w + 8 + wide(label, 13.f) + 22.f;
}
float holdShare() {  // NUM 0 held: how far towards "back to own look"
    if (!g_holdSince || g_holdDone) return 0.f;
    return std::clamp(static_cast<float>(GetTickCount64() - g_holdSince) / static_cast<float>(kHoldMs), 0.f, 1.f);
}

void salonRow(const Rect& row, int page);
void salonDraw(const Lay& l, const Embed& e);
void streetRow(const Rect& row), streetDraw(const Lay& l, const Embed& e);
// ---- left: wearing now, back to own look, sets
void drawLeft(const Rect& r, const Embed& e) {
    using namespace vhhub;
    panel(r);
    const float x = r.x + 16, w = r.w - 32;
    float y = r.y + 16;
    vhui::kicker("Wearing now", x, y);
    if (g_readable) tag(r.x + r.w - 16 - tagW("FROM THE GAME"), y - 4, "FROM THE GAME", vhui::kMint);
    y += 24;
    if (!g_readable) {  // said plainly: this is not what the game reports
        const auto lines = wrapped(g_canRead ? "What you wear could not be read just now. Shown is what you tried on here."
                                             : "What you wear cannot be read on this game build. Shown is what you tried on here.",
                                   w - 24, 12.5f, 4);
        const Rect note{x, y, w, 14.f + static_cast<float>(lines.size()) * 17.f};
        softR(note, alpha(vhui::kAmber, 0x22), 8);
        softFrame(note, alpha(vhui::kAmber, 0x66), 8);
        for (size_t i = 0; i < lines.size(); ++i) T(lines[i], note.x + 12, note.y + 6 + static_cast<float>(i) * 17.f, 12.5f, vhui::kAmber);
        y += note.h + 14;
    }
    vhui::kicker(e.placeKeys ? "Places  (NUM 7/9)" : "Places  (PAGE UP / DOWN)", x, y);
    y += 22;
    // What lies under the rows is fixed; the rows share the rest.
    const bool place = vstudio::atPlace();
    const auto hint = wrapped(place && g_entryKnown ? "Puts back what you came in with. What you wear when you leave stays on."
                              : g_canRead ? "Takes off what you tried on here and puts back the clothes you wore before."
                                        : "Takes off what you tried on here. The game then gives your character's standard look.",
                              w, 12.f, 3);
    const float below = 12 + 44 + 6 + static_cast<float>(hint.size()) * 16.f + 14 + 14 + 10 + kSetRows * 38.f - 4 + 16;
    const float pitch = std::floor(std::clamp((r.y + r.h - below - y) / pages(), 46.f, 76.f)), rowH = pitch - 6;
    const float th = std::floor(std::min(44.f, rowH - 12)), tw = std::floor(th * 16.f / 9.f);
    for (int p = kPlaces; p < kPlaces + salonPages(); ++p) salonRow({x, y + p * pitch, w, rowH}, p - kPlaces);
    if (vinco::street::allowed()) streetRow({x, y + (pages() - 1) * pitch, w, rowH});
    for (int p = 0; p < kPlaces; ++p) {
        const Rect row{x, y + p * pitch, w, rowH};
        const Slot& s = g_slot[p];
        const bool on = p == g_place;
        softR(row, on ? vhui::kSelected : vhui::kCardAlt, 8);
        if (on) softFrame(row, vhui::kMint, 8);
        numberDot(row.x + 8, row.y + std::floor((rowH - 24) / 2), 24, p + 1, on);
        const Rect pic{row.x + 40, row.y + std::floor((rowH - th) / 2), tw, th};
        if (s.item) {
            if (!tile(s.item, pic, 6)) TC("?", pic.x + pic.w / 2, pic.y, pic.h, 14, vhui::kMuted, 1);
        } else {
            softR(pic, 0x0E1723FF, 6);
            TC("\xE2\x80\x93", pic.x + pic.w / 2, pic.y, pic.h, 14, vhui::kDimText, 1);
        }
        const float tx = pic.x + pic.w + 10, textW = row.x + row.w - tx - (s.item ? 42.f : 8.f);
        std::string label = kPlaceName[p];
        std::string more;  // behind it: more than one piece here, or one of yours from this menu
        if (s.item && s.count > 1) more = "\xC2\xB7  " + std::to_string(s.count) + " pieces";
        else if (s.item && g_readable && s.here) more = "\xC2\xB7  tried on here";
        const float lx = tx + wide(label, 12.f) + 7;
        const bool room = more.empty() || lx + wide(more, 12.f) <= tx + textW;  // else the word for the place says it with its colour
        TC(label, tx, row.y + rowH / 2 - 19, 18, 12, !room && s.count <= 1 ? vhui::kMint : vhui::kMuted);
        if (room && !more.empty()) TC(more, lx, row.y + rowH / 2 - 19, 18, 12, s.count > 1 ? vhui::kMuted : vhui::kMint);
        if (s.item) TC(fit(s.name, textW, 13.f), tx, row.y + rowH / 2 - 1, 18, 13, vhui::kText);
        else TC(g_readable ? "nothing on" : "nothing tried on", tx, row.y + rowH / 2 - 1, 18, 13, vhui::kDimText);
        hitW(row, H_PLACE + p);
        if (s.item) {
            const Rect off{row.x + row.w - 36, row.y + std::floor((rowH - 28) / 2), 28, 28};
            softR(off, on ? 0x0E1723FF : vhui::kTrack, 6);
            softFrame(off, vhui::kLine, 6);
            TC("\xC3\x97", off.x + 14, off.y, 28, 15, vhui::kSoft, 1);
            hitW(off, H_OFF + p);
        }
    }
    y += pages() * pitch - 6 + 12;
    // Back to own look: the one loud button.
    const Rect own{x, y, w, 44};
    softR(own, kPinkBack, 8);
    if (const float share = holdShare(); share > 0.f) softR({own.x, own.y, std::max(16.f, own.w * share), own.h}, 0x7A3459FF, 8);
    softFrame(own, kPinkLine, 8);
    TC(vhlang::Shown{"\xE2\x86\xB6   " + vhlang::tr(std::string(place ? "BACK TO WHAT I WORE" : "BACK TO OWN LOOK"))}, own.x + own.w / 2, own.y, own.h, 13.5f, kPink, 1);
    hitW(own, H_OWN);
    y += 44 + 6;
    for (size_t i = 0; i < hint.size(); ++i) T(hint[i], x, y + static_cast<float>(i) * 16.f, 12, vhui::kMuted);
    y += static_cast<float>(hint.size()) * 16.f + 14;
    // Sets: the five of ME > Look.
    vhui::kicker("Sets", x, y);
    const bool replacing = GetTickCount64() < g_replaceUntil;
    bool anyFull = false, anyEmpty = false;
    for (int i = 0; i < kSetRows; ++i) (g_setFull[i] ? anyFull : anyEmpty) = true;
    if (g_readable && anyFull) {
        const std::string label = replacing ? "CANCEL" : "REPLACE ONE";
        const float bw = wide(label, 12.f) + 18;
        const Rect b{x + w - bw, y - 6, bw, 22};
        softFrame(b, replacing ? vhui::kAmber : vhui::kLine, 6);
        TC(label, b.x + bw / 2, b.y, 22, 12, replacing ? vhui::kAmber : vhui::kMuted, 1);
        hitW(b, H_REPLACE);
    } else if (!g_readable) {  // a set is what you wear, read from the game
        const std::string why = g_canRead ? "NOT RIGHT NOW" : "NOT ON THIS GAME BUILD";
        tag(x + w - tagW(why), y - 4, why, vhui::kAmber);
    }
    y += 24;
    bool offered = false;  // SAVE THIS OUTFIT: on the first empty place only
    for (int i = 0; i < kSetRows; ++i) {
        const Rect row{x, y + i * 38.f, w, 34};
        if (i % 2 == 0) softR(row, alpha(vhui::kCardAlt, 0x90), 6);
        numberDot(row.x + 8, row.y + 6, 22, i + 1, false);
        const float tx = row.x + 40;
        float right = row.x + row.w - 6;
        auto btn = [&](const std::string& label, int style, int arg) {
            const float bw = wide(label, 12.f) + 22;
            const Rect b{right - bw, row.y + 4, bw, 26};
            if (style == 2) {  // replace: amber outline
                softR(b, alpha(vhui::kAmber, 0x22), 6);
                softFrame(b, vhui::kAmber, 6);
                TC(label, b.x + bw / 2, b.y, 26, 12, vhui::kAmber, 1);
            } else if (style == 1) {
                softFrame(b, vhui::kLine, 6);
                TC(label, b.x + bw / 2, b.y, 26, 12, vhui::kSoft, 1);
            } else {
                softR(b, vhui::kTrack, 6);
                TC(label, b.x + bw / 2, b.y, 26, 12, vhui::kText, 1);
            }
            hitW(b, arg);
            right = b.x - 6;
        };
        if (g_readable && g_setFull[i]) btn(replacing ? "REPLACE" : "PUT ON", replacing ? 2 : 0, replacing ? H_SET_SAVE + i : H_SET_WEAR + i);
        else if (g_readable && !offered) btn("SAVE THIS OUTFIT", 1, H_SET_SAVE + i), offered = true;
        TC(fit(g_setFull[i] ? g_setLine[i] : std::string("empty"), right - tx, 13.f), tx, row.y, row.h, 13, g_setFull[i] ? vhui::kSoft : vhui::kDimText);
    }
}

// ---- right: the lists of the place, the search, the grid
void drawRight(const Rect& r) {
    using namespace vhhub;
    panel(r);
    const float x = r.x + 16, w = r.w - 32;
    float y = r.y + 16;
    numberDot(x, y, 26, g_place + 1, true);
    TC(kPlaceName[g_place], x + 36, y, 26, 19, vhui::kText);
    const bool searching = g_placeMatch != g_placeTotal || !searchText().empty();
    TC(searching ? num(g_placeMatch) + " of " + num(g_placeTotal) + " pieces"
                 : std::to_string(g_cats.size()) + (g_cats.size() == 1 ? " list" : " lists") + "  \xC2\xB7  " + num(g_placeTotal) + (g_placeTotal == 1 ? " piece" : " pieces"),
       x + w, y, 26, 12, vhui::kMuted, 2);
    y += 40;
    // Lists as chips with their counts, two lines; more lists than fit turn the pages of the chips.
    {
        const int n = static_cast<int>(g_cats.size());
        auto chipW = [&](int i) {
            const Cat& c = g_cats[static_cast<size_t>(i)];
            return std::ceil(14.f + wide(c.name, 12.5f) + 8.f + wide(num(c.match), 12.5f) + 14.f);
        };
        const float moreW = 48.f, backW = 36.f;
        int start = 0, end = 0;
        for (;;) {  // the page of chips that holds the open list
            float cx = start > 0 ? backW + 8 : 0.f;
            int line = 0;
            end = start;
            while (end < n) {
                const float cw = chipW(end);
                const bool last = end == n - 1;
                if (cx > 0.f && cx + cw > w) { ++line, cx = 0.f; if (line > 1) break; }
                if (line == 1 && !last && cx + cw + 8 + moreW > w) break;  // keep room for "+N"
                cx += cw + 8;
                ++end;
            }
            if (end <= start) end = std::min(start + 1, n);  // a name wider than the column: it is cut, the pages still turn; no list at all: no chip
            if (g_catSel < end || end >= n) break;
            start = end;
        }
        float cx = x, cy = y;
        if (start > 0) {
            chip({cx, cy, backW, 30}, "\xE2\x80\xB9", false, vhui::kMint, H_CAT + start - 1);
            cx += backW + 8;
        }
        for (int i = start; i < end; ++i) {
            const Cat& c = g_cats[static_cast<size_t>(i)];
            const float cw = std::min(chipW(i), w);
            if (cx > x && cx + cw > x + w) cx = x, cy += 38;
            const Rect b{cx, cy, cw, 30};
            const bool on = i == g_catSel;
            softR(b, on ? alpha(vhui::kMint, 0x38) : vhui::kTrack, 15);
            if (on) softFrame(b, alpha(vhui::kMint, 0x90), 15);
            TC(fit(c.name, cw - 35 - wide(num(c.match), 12.5f), 12.5f), b.x + 14, b.y, 30, 12.5f, on ? vhui::kMint : c.match ? vhui::kSoft : vhui::kDimText);
            TC(num(c.match), b.x + cw - 14, b.y, 30, 12.5f, on ? alpha(vhui::kMint, 0xB0) : vhui::kMuted, 2);
            hitW(b, H_CAT + i);
            cx += cw + 8;
        }
        if (end < n) chip({cx, cy, moreW, 30}, "+" + std::to_string(n - end), false, vhui::kMint, H_CAT + end);
        y += 30 + 8 + 30 + 12;
    }
    // Search.
    {
        const bool typing = g_searchOn.load();
        const std::string text = searchText();
        const Rect f{x, y, w, 36};
        softR(f, 0x0E1723FF, 8);
        softFrame(f, typing ? vhui::kMint : vhui::kLine, 8);
        const bool caret = typing && (GetTickCount64() / 500) % 2 == 0;
        if (text.empty() && !typing) TC("Find a piece or a colour  (NUM /)", f.x + 14, f.y, f.h, 13, vhui::kDimText);
        else TC(vhui::typedText(text, 14, f.w - 14 - 38, caret), f.x + 14, f.y, f.h, 14, vhui::kText);
        hitW(f, H_SEARCH);
        if (!text.empty()) {
            const Rect c{f.x + f.w - 32, f.y + 5, 26, 26};
            softR(c, vhui::kTrack, 6);
            TC("\xC3\x97", c.x + 13, c.y, 26, 14, vhui::kSoft, 1);
            hitW(c, H_SEARCH_CLEAR);
        } else if (typing) TC("Enter keeps  \xC2\xB7  Esc clears", f.x + f.w - 12, f.y, f.h, 12, vhui::kMuted, 2);
        y += 36 + 12;
    }
    // Grid.
    const float footY = r.y + r.h - 16 - 16, gridH = footY - 10 - y, gap = 8.f;
    const float cw = std::floor((w - (kCols - 1) * gap) / kCols), ch = std::floor((gridH - (kRowsShown - 1) * gap) / kRowsShown);
    const int n = static_cast<int>(g_items.size()), rows = gridRows();
    g_first = std::clamp(g_first, 0, std::max(0, rows - kRowsShown));
    for (int row = 0; row < kRowsShown; ++row)
        for (int col = 0; col < kCols; ++col) {
            const int i = (g_first + row) * kCols + col;
            if (i >= n) break;
            const ClothingItem& c = g_clothes[static_cast<size_t>(g_items[static_cast<size_t>(i)])];
            const Rect card{x + col * (cw + gap), y + row * (ch + gap), cw, ch};
            const bool on = i == g_sel, worn = isOn(c.hash);
            softR(card, on ? vhui::kSelected : vhui::kCardAlt, 10);
            if (on) softFrame(card, vhui::kMint, 10);
            const Rect img{card.x + 8, card.y + 8, cw - 16, ch - 16 - 42};
            if (!tile(c.hash, img, 8)) TC("No picture", img.x + img.w / 2, img.y, img.h, 12, vhui::kMuted, 1);
            T(fit(c.base, cw - 16, 13.f), card.x + 8, img.y + img.h + 6, 13, on ? vhui::kText : vhui::kSoft);
            T(fit(c.variant.empty() ? c.category : c.variant, cw - 16, 12.f), card.x + 8, img.y + img.h + 24, 12, vhui::kMuted);
            if (worn) {
                softR({card.x + cw - 44, card.y + 12, 34, 20}, 0x0F3A33FF, 5);
                TC("ON", card.x + cw - 27, card.y + 12, 20, 12, vhui::kMint, 1);
            }
            hitW(card, H_CARD + i);
        }
    if (!n) {
        const auto lines = wrapped(mineOnly() && !g_placeTotal ? (g_ownAsk.empty() ? "Nothing of yours for this place. ALL CLOTHES shows the whole catalogue." : "Looking through your clothes ...")
                                   : g_placeTotal ? (g_placeMatch ? "Nothing in this list for the search. The other lists have pieces."
                                                                 : "No piece of this place matches the search.")
                                                 : g_clothes.empty() ? clothesWhy()
                                                                     : "No catalogue piece of this place for this character.",
                                   w, 14.f, 3);
        for (size_t i = 0; i < lines.size(); ++i) TC(lines[i], x + w / 2, y + 60 + static_cast<float>(i) * 22.f, 22, 14, vhui::kMuted, 1);
    }
    if (rows > kRowsShown) {  // where the grid stands in the list
        const float trackH = gridH, thumbH = std::max(30.f, trackH * kRowsShown / rows);
        softR({r.x + r.w - 10, y, 4, trackH}, vhui::kTrack, 2);
        softR({r.x + r.w - 10, y + (trackH - thumbH) * g_first / std::max(1, rows - kRowsShown), 4, thumbH}, vhui::kMint, 2);
    }
    const int pages = std::max(1, (rows + kRowsShown - 1) / kRowsShown), page = std::min(pages, g_first / kRowsShown + 1 + (g_first % kRowsShown ? 1 : 0));
    if (n) T("piece " + num(g_sel + 1) + " of " + num(n) + "  \xC2\xB7  page " + std::to_string(page) + " of " + std::to_string(pages), x, footY, 12, vhui::kMuted);
    const std::string keys = "NUM 4/6/8/2 moves  \xC2\xB7  NUM 5 tries on";
    if (r.w >= 480 && wide(keys, 12.f) < w * 0.55f) T(keys, x + w, footY, 12, vhui::kMuted, 2);
}

// ---- middle: the picture or the game, the view chips, the bar of the chosen piece
void drawMiddle(const Lay& l, const Embed& e) {
    using namespace vhhub;
    const Rect& m = l.mid;
    const int sel = chosen();
    const ClothingItem* c = sel < 0 ? nullptr : &g_clothes[static_cast<size_t>(sel)];
    if (!e.live) {  // pictures: the chosen piece, large
        const Rect stage{m.x, m.y, m.w, l.bar.y - 12 - m.y};
        panel(stage);
        const float room = l.bar.y - 60 - (m.y + 56);
        const float tw = std::floor(std::min({m.w - 40, room * 16.f / 9.f, 800.f})), th = std::floor(tw * 9.f / 16.f);  // the pictures are 240 px wide
        const Rect pic{std::floor(m.x + (m.w - tw) / 2), std::floor(m.y + 56 + (room - th) / 2), tw, th};
        if (!c || !tile(c->hash, pic, 10)) TC(c ? "No picture of this piece" : "No piece in this place", pic.x + tw / 2, pic.y, th, 16, vhui::kMuted, 1);
        vhui::kicker("Picture of the chosen piece", m.x + 16, m.y + 18);
        const float left = m.x + 16 + wide(vhui::upper("Picture of the chosen piece"), 12.f) + 30;
        const std::string how = !g_open ? "TRY ON changes your character in the game at once."  // embedded: the host's view
                                : vstudio::liveMay() ? "TRY ON changes your character in the game at once. LIVE shows it here."
                                                : "TRY ON changes your character in the game at once. With Labs on, LIVE shows it here.";
        TC(fit(how, m.x + m.w - 16 - left, 12.5f), m.x + m.w - 16, m.y + 11, 26, 12.5f, vhui::kMuted, 2);
    } else {
        const std::string live = "LIVE  \xC2\xB7  YOUR CHARACTER";
        const float lw = wide(live, 12.f) + 42;
        const Rect pill{m.x, m.y + 12, lw, 26};
        softR(pill, kOverGame, 13);
        softFrame(pill, 0x3A2A3AFF, 13);
        softR({pill.x + 12, pill.y + 9, 8, 8}, 0xFF4FA3FF, 4);
        TC(live, pill.x + 28, pill.y, 26, 12, vhui::kText);
        if (e.viewChips) {
            static const char* const kViewName[3] = {"Whole body", "Follow the place", "Free turn"};
            float right = m.x + m.w;
            for (int v = 2; v >= 0; --v) {
                const float cw = wide(kViewName[v], 12.5f) + 30;
                chip({right - cw, m.y + 10, cw, 30}, kViewName[v], v == g_view, vhui::kMint, H_VIEW + v, true);
                right -= cw + 8;
            }
        }
    }
    // What happened last, right above the bar.
    {
        if (g_statusFor >= 0 && g_statusFor != chosen()) say(kHowTo);
        const vhlang::Shown text = fit(g_status, l.bar.w - 60, 13.f);
        const float sw = std::min(l.bar.w, wide(text, 13.f) + 36);
        const Rect s{std::floor(l.bar.x + (l.bar.w - sw) / 2), l.bar.y - (e.live ? 40.f : 52.f), std::floor(sw), 28};
        softR(s, e.live ? kOverGame : vhui::kCardAlt, 14);
        if (g_statusBusy) softFrame(s, alpha(vhui::kAmber, 0x90), 14);
        TC(text, s.x + s.w / 2, s.y, 28, 13, g_statusBusy ? vhui::kAmber : vhui::kSoft, 1);
    }
    // The bar: picture, name, colours, the one action.
    const Rect& b = l.bar;
    softR(b, e.live ? kOverGame : vhui::kCardAlt, 12);
    softFrame(b, vhui::kLine, 12);
    if (!c) {
        TC(g_clothes.empty() ? "No clothes to show yet." : "Pick a list with pieces.", b.x + 24, b.y, b.h, 15, vhui::kMuted);
        return;
    }
    if (!tile(c->hash, {b.x + 18, b.y + 17, 128, 72}, 8)) TC("No picture", b.x + 82, b.y + 17, 72, 12, vhui::kDimText, 1);
    const bool worn = isOn(c->hash), busy = dresser::busy();
    const float actW = std::floor(std::clamp(std::max(wide("TRY ON", 14.5f), wide("TAKE OFF", 14.5f)) + 40, 150.f, 220.f));
    const Rect act{b.x + b.w - 18 - actW, b.y + (b.h - 44) / 2, actW, 44};
    if (busy) {
        softR(act, vhui::kTrack, 8);
        TC("LOADING ...", act.x + act.w / 2, act.y, act.h, 14, vhui::kAmber, 1);
    } else if (worn) {
        softR(act, vhui::kTrack, 8);
        softFrame(act, vhui::kMint, 8);
        TC("TAKE OFF", act.x + act.w / 2, act.y, act.h, 14.5f, vhui::kMint, 1);
    } else vhui::button(act, "TRY ON", vhui::kPrimary, 14.5f);
    hitW(act, H_TRY);
    const float tx = b.x + 162;
    float textRight = act.x - 16;
    const Slot& here = g_slot[g_place];
    if (b.w >= 720) {  // what the place holds now
        const std::string now = here.item ? "On now: " + here.name : std::string(g_readable ? "Nothing on in this place" : "Nothing tried on here");
        const vhlang::Shown cut = fit(now, std::min(260.f, (act.x - tx) * 0.42f), 13.f);
        TC(cut, act.x - 16, b.y, b.h, 13, vhui::kMuted, 2);
        textRight = act.x - 16 - wide(cut, 13.f) - 18;
    }
    T(fit(c->base, textRight - tx, 19.f), tx, b.y + 13, 19, vhui::kText);
    T(fit((c->variant.empty() ? std::string() : c->variant + "  \xC2\xB7  ") + c->category, textRight - tx, 13.f), tx, b.y + 42, 13, vhui::kMuted);
    // Colours: the piece's other entries of the catalogue, each with the catalogue's own swatch value.
    const std::vector<int>& vars = variants();
    if (vars.size() > 1) {
        const std::string cap = "Colours";
        T(cap, tx, b.y + 72, 12, vhui::kMuted);
        float dx = tx + wide(cap, 12.f) + 12;
        const int room = std::max(1, static_cast<int>((textRight - dx - 40) / 24.f));
        const int count = static_cast<int>(vars.size());
        int own = 0;
        for (int k = 0; k < count; ++k) if (vars[static_cast<size_t>(k)] == sel) own = k;
        const int first = count <= room ? 0 : std::clamp(own - room / 2, 0, count - room), shownDots = std::min(count, room);
        for (int k = first; k < first + shownDots; ++k) {
            const ClothingItem& v = g_clothes[static_cast<size_t>(vars[static_cast<size_t>(k)])];
            const Rect d{dx, b.y + 71, 18, 18};
            if (k == own) softR({d.x - 3, d.y - 3, 24, 24}, vhui::kMint, 12);
            else softR({d.x - 1, d.y - 1, 20, 20}, 0x5A6577FF, 10);
            if (v.swatch.size() == 7 && v.swatch[0] == '#') {  // the data's own value, drawn as it is
                const uint32_t rgb = static_cast<uint32_t>(std::strtoul(v.swatch.c_str() + 1, nullptr, 16));
                int in[16];
                const int rows = cornerInsets(d, 9, in);
                for (int i = 0; i < rows; ++i) {
                    const float ix = static_cast<float>(in[i]);
                    vinco::draw::fill({fx(d.x + ix), fy(d.y + i), fx(d.w - 2 * ix), fy(1)}, (rgb << 8) | 0xFF);
                    vinco::draw::fill({fx(d.x + ix), fy(d.y + d.h - 1 - i), fx(d.w - 2 * ix), fy(1)}, (rgb << 8) | 0xFF);
                }
                vinco::draw::fill({fx(d.x), fy(d.y + rows), fx(d.w), fy(d.h - 2.f * rows)}, (rgb << 8) | 0xFF);
            } else {
                softR(d, 0x0E1723FF, 9);
                TC("?", d.x + 9, d.y, 18, 12, vhui::kMuted, 1);
            }
            hitW({d.x - 3, d.y - 3, 24, 24}, H_DOT + k);
            dx += 24;
        }
        if (count > shownDots) T(std::to_string(own + 1) + " / " + std::to_string(count), dx + 4, b.y + 72, 12, vhui::kMuted);
    }
}

// The columns: shared by the standalone screen and the embedded tab.
void drawColumns(float x, float y, float w, float h, const Embed& e) {
    g_drawnAt = GetTickCount64();
    g_lay = layOf(x, y, w, h);
    if (g_place >= pages()) setPlace(2);  // the pages behind the seven places were closed
    ensureBuilt();
    g_drawnMade = g_builtMade;
    g_thumbPages.BeginFrame();
    if (streetPage()) return streetDraw(g_lay, e);
    if (g_place >= kPlaces) return salonDraw(g_lay, e);
    drawMiddle(g_lay, e);
    drawLeft(g_lay.left, e);
    drawRight(g_lay.right);
}
// The key hints of the columns, for a footer (the host's when embedded).
std::vector<std::pair<std::string, std::string>> footerHints(const Embed& e) {
    std::vector<std::pair<std::string, std::string>> k;
    k.push_back({e.placeKeys ? "NUM 7/9" : "PGUP/PGDN", "Place"});
    k.push_back({"NUM .", "List"});
    k.push_back({"NUM 4/6/8/2", "Piece"});
    k.push_back({"NUM 5", "Try on / off"});
    k.push_back({"NUM -", "Colour"});
    k.push_back({"NUM /", "Find"});
    if (e.live && e.viewChips) k.push_back({"Q / E", "Turn"});
    if (e.holdBack) k.push_back({"NUM 0", vstudio::atPlace() ? "Hold: what I wore" : "Hold: own look"});
    if (vstudio::atPlace()) k.push_back({"M", "My / all clothes"});
    return k;
}

// ---- the standalone screen: backdrop, top bar, the columns, the key footer
Embed standalone() { return {g_live && g_camOn, true, true, true}; }
void draw() {
    using namespace vhhub;
    const Embed e = standalone();
    const Lay l = layOf(16, 80, 1888, 928);
    if (e.live) {  // the middle stays open: four opaque bands that overlap by a pixel, and a trace of alpha for the mouse
        const float hx = l.left.x + l.left.w + 10, hr = l.right.x - 10;
        R(0, 0, vhui::kRefW, kBar + 1, vhui::kBack);
        R(0, kFootY - 1, vhui::kRefW, vhui::kRefH - kFootY + 1, vhui::kBack);
        R(0, kBar, hx + 1, kFootY - kBar, vhui::kBack);
        R(hr - 1, kBar, vhui::kRefW - hr + 1, kFootY - kBar, vhui::kBack);
        vinco::draw::fill({fx(hx), fy(kBar), fx(hr - hx), fy(kFootY - kBar)}, 0x00000006);
    } else vhui::ground();
    hitRect({0, 0, vhui::kRefW, vhui::kRefH}, HIT_STUDIO, kBase);
    // Top bar.
    R(0, 0, vhui::kRefW, kBar, vhui::kTop);
    R(0, kBar - 1, vhui::kRefW, 1, vhui::kLine);
    softR({20, 14, 36, 36}, vhui::kTrack, 6);
    TC("\xE2\x80\xB9", 38, 14, 36, 20, vhui::kText, 1);
    hitW({20, 14, 36, 36}, H_CLOSE);
    TC("Wardrobe", 72, 0, kBar, 22, vhui::kText);
    TC(std::string(g_male ? "Jason" : "Lucia") + "  \xC2\xB7  " + std::to_string(g_onCount) +
           (g_readable ? (g_onCount == 1 ? " piece on" : " pieces on") : (g_onCount == 1 ? " piece tried on" : " pieces tried on")),
       72 + wide("Wardrobe", 22.f) + 26, 0, kBar, 14, vhui::kMuted);
    const bool place = vstudio::atPlace(), labs = vstudio::liveMay();
    if (place) {  // whose clothes, where the menu has the chips to the other studios
        const float wm = std::round(vhui::textW("MY CLOTHES", 12.5f, true) + 26.f), wa = std::round(vhui::textW("ALL CLOTHES", 12.5f, true) + 26.f);
        const float left = std::round(vhui::kRefW / 2 - (wm + wa + 8.f) / 2);
        vstudio::chipButton({left, 16, wm, 32}, "MY CLOTHES", g_mine, vhui::kMint, kBase + H_MINE);
        vstudio::chipButton({left + wm + 8.f, 16, wa, 32}, "ALL CLOTHES", !g_mine, vhui::kMint, kBase + H_ALL);
    } else vstudio::studioTabs(1);
    {  // from the right: ESC closes, own look, PICTURES | LIVE, IN TESTING
        float right = vhui::kRefW - 24;
        TC("closes", right, 0, kBar, 13, vhui::kMuted, 2);
        right -= wide("closes", 13.f) + 10;
        softR({right - 44, 19, 44, 26}, 0x222B38FF, 5);
        TC("ESC", right - 22, 19, 26, 12.5f, vhui::kSoft, 1);
        right -= 44 + 18;
        const std::string back = place ? "WHAT I WORE" : "OWN LOOK";
        const vhlang::Shown own{"\xE2\x86\xB6  " + vhlang::tr(back)};
        const float ow = wide(back, 12.5f) + 52;
        softR({right - ow, 15, ow, 34}, vhui::kTrack, 8);
        TC(own, right - ow / 2, 15, 34, 12.5f, vhui::kText, 1);
        hitW({right - ow, 15, ow, 34}, H_OWN);
        right -= ow + 14;
        const float liveW = wide("LIVE", 12.5f) + 26 + (place ? 0.f : tagW("LAB") + 6), picW = wide("PICTURES", 12.5f) + 26;
        const Rect seg{right - liveW - picW - 6, 15, liveW + picW + 6, 34};
        softR(seg, 0x0E1723FF, 8);
        softFrame(seg, vhui::kLine, 8);
        const Rect pic{seg.x + 3, seg.y + 3, picW, 28}, liv{seg.x + 3 + picW, seg.y + 3, liveW, 28};
        if (!g_live) softR(pic, alpha(vhui::kMint, 0x48), 6);
        TC("PICTURES", pic.x + picW / 2, pic.y, 28, 12.5f, !g_live ? vhui::kMint : vhui::kMuted, 1);
        hitW(pic, H_PICTURES);
        if (g_live) softR(liv, alpha(vhui::kMint, 0x48), 6);
        // A Lab function: always marked; with Labs off a click says what it needs.
        TC("LIVE", liv.x + 13, liv.y, 28, 12.5f, !labs ? vhui::kDimText : g_live ? vhui::kMint : vhui::kMuted);
        if (!place) tag(liv.x + liveW - tagW("LAB") - 6, liv.y + 4, "LAB", vhui::kAmber);
        hitW(liv, H_LIVE);
        right = seg.x - 14;
        if (!place) tag(right - tagW("IN TESTING"), 22, "IN TESTING", vhui::kBlue);
    }
    drawColumns(16, 80, 1888, 928, e);
    // Bottom bar: the keys.
    R(0, kFootY, vhui::kRefW, vhui::kRefH - kFootY, vhui::kTop);
    R(0, kFootY, vhui::kRefW, 1, vhui::kLine);
    const float cy = kFootY + (vhui::kRefH - kFootY) / 2;
    float x = 24;
    for (const auto& k : footerHints(e)) x = keycap(x, cy, k.first, k.second);
    if (labs) x = keycap(x, cy, "NUM *", g_live ? "Pictures" : "Live");
    if (e.live) x = keycap(x, cy, "NUM +", "View");
    x = keycap(x, cy, "ESC", place ? "Leave" : "Back");
    const float mw = wide("Menu", 13.f);
    if (!place && x < vhui::kRefW - 24 - mw - 8 - 32 - 10) {
        T("Menu", vhui::kRefW - 24, cy - 9, 13, vhui::kMuted, 2);
        softR({vhui::kRefW - 24 - mw - 8 - 32, cy - 13, 32, 26}, 0x222B38FF, 5);
        TC("F4", vhui::kRefW - 24 - mw - 8 - 16, cy - 13, 26, 12.5f, vhui::kSoft, 1);
    }
}

// ---------------------------------------------------------------------------------------------------- input
// In onKey (menu.cpp): typing into the search field. True: the key was the field's.
bool searchKey(DWORD vk, BYTE scanCode) {
    if (!g_searchOn.load() || vk == VK_F4) return false;
    std::lock_guard<std::mutex> lock(g_searchLock);
    std::string& text = g_searchText;
    if (vk == VK_BACK) { if (!text.empty()) popUtf8(text), ++g_searchRev; return true; }
    if (vk == VK_RETURN) { g_searchOn = false; return true; }
    if (vk == VK_ESCAPE) { if (!text.empty()) text.clear(), ++g_searchRev; g_searchOn = false; return true; }
    if (const std::string marked = vhmenukeys::typedLetter(typedUtf8(vk, scanCode)); !marked.empty()) {  // the names are in the player's language
        if (text.size() + marked.size() <= 40) text += marked, ++g_searchRev;
        return true;
    }
    const bool letter = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9');
    if (text.size() >= 40) return letter || vk == VK_SPACE;
    if (letter) { text.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(vk)))); ++g_searchRev; return true; }
    if (vk == VK_SPACE) { text.push_back(' '); ++g_searchRev; return true; }
    if (vk == VK_OEM_MINUS) { text.push_back('-'); ++g_searchRev; return true; }
    return false;
}
void clearSearch() {
    std::lock_guard<std::mutex> lock(g_searchLock);
    if (!g_searchText.empty()) g_searchText.clear(), ++g_searchRev;
}
// For the page renderer's pictures only (never with the game: it has a base address). VINCO_WARDROBE_DEMO=1: three pieces
// as if tried on; 2: the same on a build that can be read; a second character L: Labs on and the LIVE view.
void testSeed() {
    wchar_t v[8] = {};
    if (getGameBase()) return;
    if (!GetEnvironmentVariableW(L"VINCO_WARDROBE_DEMO", v, 8)) return;
    g_demo = v[0] == L'2' ? 2 : 1;
    if (v[1] == L'L') g_labsEnabled = g_live = true;
    if (!dresser::ours().empty()) return;
    if (!g_clothesLoaded) loadClothing();
    for (const char* name : {"Akedo Bucket Hat", "Aged Eris Rook 1 High", "247 Big Chug T-Shirt"})
        for (const auto& c : g_clothes)
            if (c.base == name && c.who != "Jason") { dresser::remember({c.hash, 0, {}, c.base}); break; }
}
void open() {
    g_open = true;
    g_hubOpen = false;
    g_searchActive = false;
    g_searchOn = false;
    g_builtPlace = -1;
    g_nextRead = 0;
    g_view = V_WHOLE;
    g_turn = 0.f;
    g_holdSince = 0;
    g_replaceUntil = g_ownAgainUntil = 0;
    sig(vhsignals::kMenu, "wardrobe studio");
    testSeed();
}
// Called by the shell, which has set the place already (vstudio::siteBegin, siteEnd).
void openAtPlace() {
    g_mine = true, g_live = true;
    g_entryKnown = false, g_entry.clear();
    g_owned.clear(), g_ownAsk.clear();
    open();
    if (!g_clothesLoaded) loadClothing();
    g_askMade = -1;
    say(kHowTo);
}
void leavePlace() {
    if (g_pending.kind == 4) forgetTried();
    g_mine = false, g_builtPlace = -1;
    g_owned.clear(), g_ownAsk.clear(), g_entry.clear(), g_entryKnown = false;
    if (g_pending.kind == 4) g_pending = {};  // it goes on without the screen
    say(kHowTo);
}
void close() {  // tick() gives the camera back
    g_open = false;
    g_searchOn = false;
}
// Another colour of the chosen piece: the K-th of variants().
void pickColour(int k) {
    const std::vector<int>& vars = variants();
    if (k < 0 || static_cast<size_t>(k) >= vars.size()) return;
    const int want = vars[static_cast<size_t>(k)];
    auto find = [&] {
        for (size_t i = 0; i < g_items.size(); ++i) if (g_items[i] == want) { g_sel = static_cast<int>(i); showSelection(); return true; }
        return false;
    };
    if (find()) return;
    clearSearch();  // the search hides that colour: the search goes
    build();
    find();
}
void nextColour() {
    const std::vector<int>& vars = variants();
    const auto at = std::find(vars.begin(), vars.end(), chosen());
    if (vars.size() < 2 || at == vars.end()) {
        say("This piece has one colour in the catalogue.");
        g_statusFor = chosen();
        return;
    }
    pickColour(static_cast<int>((at - vars.begin() + 1) % static_cast<std::ptrdiff_t>(vars.size())));
}
void click(int arg) {
    if (arg != H_SEARCH) g_searchOn = false;  // a click elsewhere ends the typing
    if (arg <= 0) return;
    ensureBuilt();
    if (arg >= H_CAT && g_drawnMade != g_builtMade) return;  // a new list came since the last picture: that place is another piece now
    if (arg == H_MINE || arg == H_ALL) return setMine(arg == H_MINE);
    if (arg == H_LIVE) {
        if (!vstudio::liveMay()) return say("LIVE is a Lab function: SETTINGS > Labs > Experimental features first.");
        g_live = !g_live;
        return;
    }
    if (arg == H_PICTURES) { g_live = false; return; }
    if (arg == H_OWN) return goBack();
    if (arg == H_SEARCH) { g_searchOn = true; return; }
    if (arg == H_SEARCH_CLEAR) return clearSearch();
    if (streetClick(arg) || salonClick(arg)) return;
    if (arg == H_TRY) return tryOn(g_sel);
    if (arg == H_REPLACE) {
        g_replaceUntil = GetTickCount64() < g_replaceUntil ? 0 : GetTickCount64() + 8000;
        if (g_replaceUntil) say("Click the set that this outfit replaces.");
        return;
    }
    if (arg >= H_CARD) {
        const int i = arg - H_CARD;
        if (i == g_sel) tryOn(i);  // first click selects, the second (or the big button) tries on
        else g_sel = std::clamp(i, 0, std::max(0, static_cast<int>(g_items.size()) - 1));
        return;
    }
    if (arg >= H_DOT) return pickColour(arg - H_DOT);
    if (arg >= H_CAT) return setCat(arg - H_CAT);
    if (arg >= H_SET_SAVE) return setSave(arg - H_SET_SAVE);
    if (arg >= H_SET_WEAR) return setWear(arg - H_SET_WEAR);
    if (arg >= H_OFF) return takeOffPlace(arg - H_OFF);
    if (arg >= H_PLACE) return setPlace(arg - H_PLACE);
    if (arg >= H_VIEW && arg < H_VIEW + 3) return setView(arg - H_VIEW);
}
// NUM 0 held: back to the own look; let go earlier: the usual "back". Esc is never held back.
void holdBackKey() {
    const bool down = keyDownRaw(VK_NUMPAD0) || keyDownRaw(VK_INSERT);
    const ULONGLONG now = GetTickCount64();
    if (!g_holdSince) {
        if (g_pressed[actBack] && down) { take(actBack); g_holdSince = now, g_holdDone = false; }
        return;
    }
    if (!down) {
        if (!g_holdDone) InterlockedIncrement(&g_pressed[actBack]);  // a short press: back, as everywhere
        g_holdSince = 0;
        return;
    }
    if (!g_holdDone && now - g_holdSince >= kHoldMs) { g_holdDone = true; goBack(); }
    take(actBack);  // the key's repeat while it is held
}
// The keys and the mouse of the columns. The host's keys (tabs, back) are left alone unless the options say otherwise.
void inputColumns(const Embed& e) {
    const int wheel = overlayTakeMouseWheel();
    if (take(actSearch)) g_searchOn = !g_searchOn.load();
    if (g_searchOn.load() && g_pressed[actBack]) { take(actBack); g_searchOn = false; }  // NUM 0 while typing: the typing ends
    if (e.holdBack) holdBackKey();
    if (e.placeKeys) {
        if (take(actPageAfter)) setPlace(g_place + 1);
        if (take(actPageBefore)) setPlace(g_place - 1);
    }
    if (take(actGroupAfter)) setPlace(g_place + 1);
    if (take(actGroupBefore)) setPlace(g_place - 1);
    if (streetInput(wheel) || salonInput(wheel)) return;
    if (take(actNextPart) && g_cats.size() > 1) setCat((g_catSel + 1) % static_cast<int>(g_cats.size()));
    ensureBuilt();
    const int n = static_cast<int>(g_items.size());
    const int move = (take(actRight) ? 1 : 0) - (take(actLeft) ? 1 : 0) + ((take(actDown) ? 1 : 0) - (take(actUp) ? 1 : 0)) * kCols;
    if (move && n) {
        g_sel = std::clamp(g_sel + move, 0, n - 1);
        showSelection();
    }
    if (take(actRowKey)) nextColour();  // NUM -
    if (take(actChoose)) tryOn(g_sel);
    // The mouse on the character (LIVE with the view chips): drag turns and lifts, the wheel zooms; else the wheel moves the grid.
    bool zoomed = false;
    if (e.live && e.viewChips) {
        static bool wasDown = false, held = false;
        static float lastX = 0.f, lastY = 0.f;
        float mx = 0.f, my = 0.f;
        const bool down = keyDownRaw(VK_LBUTTON), have = overlayMousePosition(&mx, &my);
        mx *= vhui::kRefW, my *= vhui::kRefH;
        const Rect& m = g_lay.mid;
        const bool inside = have && mx >= m.x && mx <= m.x + m.w && my >= m.y + 52 && my <= g_lay.bar.y - 48;
        if (down && !wasDown && inside) held = true, lastX = mx, lastY = my;
        if (!down || !have) held = false;
        wasDown = down;
        if (held && (mx != lastX || my != lastY)) {
            freeFromNow();
            g_turn = std::fmod(g_turn + (mx - lastX) * 0.45f + 720.f, 360.f);
            g_free.look = std::clamp(g_free.look + (my - lastY) * 0.004f, -0.95f, 0.80f);
            g_free.up = g_free.look + 0.06f;
            lastX = mx, lastY = my;
        }
        if (wheel && inside) {
            freeFromNow();
            g_free.dist = std::clamp(g_free.dist * (wheel > 0 ? 0.9f : 1.f / 0.9f), 1.0f, 5.0f);
            zoomed = true;
        }
        if (!g_searchOn.load()) {  // Q / E turn in every view (read raw: they are not menu keys, and not while they are typed)
            const float step = 130.f * g_dt;  // degrees
            if (keyDownRaw('Q')) g_turn = std::fmod(g_turn - step + 360.f, 360.f);
            if (keyDownRaw('E')) g_turn = std::fmod(g_turn + step, 360.f);
        }
    }
    if (wheel && !zoomed) g_first = std::clamp(g_first + (wheel > 0 ? -1 : 1), 0, std::max(0, gridRows() - kRowsShown));
    if (!g_searchOn.load() && !searchText().empty() && g_pressed[actBack] && !g_holdSince) {  // back with a search: the search goes first
        take(actBack);
        clearSearch();
    }
}
void input() {
    if (take(actLauncher)) {  // NUM *: pictures or live
        if (vstudio::liveMay()) g_live = !g_live;
        else say("LIVE is a Lab function: SETTINGS > Labs > Experimental features first.");
    }
    if (take(actPin) && g_live) setView((g_view + 1) % 3);  // NUM +: the next view
    if (vstudio::atPlace()) {
        static bool was = false;
        const bool m = !g_searchOn.load() && keyDownRaw('M');
        if (m && !was) setMine(!g_mine);
        was = m;
    }
    inputColumns(standalone());
}

// ---------------------------------------------------------------------------------------------------- embedding
// For the character editor (cstudio), whose first tab the wardrobe is. The host keeps its own top bar, tabs, footer,
// backdrop and camera; the wardrobe draws its three columns into the rectangle it is given. The two main calls fit plain
// function pointers: void (*)(float, float, float, float) and void (*)().
//
//   g_embed                    how the host wants it (struct Embed), set before drawing and input; all off by default.
//   drawEmbedded(x, y, w, h)   every frame the tab shows, in reference pixels (1920 x 1080). Made for w from 1400 and h
//                              from 860 (1572 x 928 beside a 300 px tab column). With g_embed.live the middle column is
//                              left unpainted (the game shows there): the host paints its opaque backdrop around
//                              embeddedHole() and keeps the camera. It calls g_thumbPages.BeginFrame() itself.
//   inputEmbedded()            once per input tick, before the host's own keys and before the menu's own "back". Takes
//                              NUM 4/6/8/2, NUM 5, NUM -, NUM ., NUM /, Page Up / Down and the mouse wheel; NUM 7/9 only
//                              with placeKeys, NUM 0 held only with holdBack.
//   Back (Esc, NUM 0)          the host's, with two steps before it: while the search field is typed in, Esc clears and
//                              leaves the field (in onKey, the host never sees it) and NUM 0 leaves it; with a
//                              search still set, back clears it. inputEmbedded() has taken the key then.
//   click(arg)                 the columns' hit regions are HIT_STUDIO with kBase + code: the shell passes them on while
//                              shown() is true (today it asks for g_open).
//   tick()                     as before, from the shell: it reads what is worn while shown() and never touches a camera
//                              while the standalone screen is closed.
//   aimCamera(cam)             optional: puts the host's script camera where the views say and the character into the
//                              middle of the free part. setView(V_WHOLE / V_FOLLOW / V_FREE), viewMode(), place().
//   changed(), backToOwn()     is anything of the menu on; what BACK TO OWN LOOK does (the host's "everything back").
//   footerHints(g_embed)       the key hints of the columns for the host's footer; status() the last message.
void drawEmbedded(float x, float y, float w, float h) {
    if (g_embed.live) {
        const Rect hole = layOf(x, y, w, h).mid;
        vinco::draw::fill({vhhub::fx(hole.x), vhhub::fy(hole.y), vhhub::fx(hole.w), vhhub::fy(hole.h)}, 0x00000006);  // keeps the mouse on the menu
    }
    drawColumns(x, y, w, h, g_embed);
}
void inputEmbedded() { inputColumns(g_embed); }
Rect embeddedHole(float x, float y, float w, float h) {  // the part of the rectangle that stays open with g_embed.live
    const Lay l = layOf(x, y, w, h);
    return {l.mid.x - 10, y, l.mid.w + 20, h};
}
int place() { return g_place; }
int viewMode() { return g_view; }
const std::string& status() { return g_status; }
}  // namespace wstudio
