// Places of the mods on the world map (2026-12-25, in testing): vh.map_places gives them, here they are kept, translated and handed to the
// thread of the map (map_names.inc), which draws them between the names and the menu. Which are shown and what the pointer finds:
// map_places.h; how it looks: map_places_draw.h; for authors: docs/map-places.md.
// The game's own markers cannot do it: it shows few of them, and none says a name of ours. Included by menu.cpp before map_names.inc.
#include "blip_kinds.h"
namespace vhmap {
namespace ml = vhmaplabels;
namespace mp = vhmapplaces;

int g_places = 2;                 // the row: off, symbols, our list in place of the game's, symbols and the legend
std::atomic<int> g_placesShow{0}; // for the thread: 0 nothing, 1 to 3 as the row
std::atomic<int> g_placesForce{-1};  // the release test: the same, whatever the row says; -1 the row counts
struct PlacesSeen { int places = 0, symbols = 0, dots = 0, names = 0, rows = 0, more = 0; float legend[4] = {}, card[4] = {}, aim[2] = {}; std::string pointed, aimed; float open[2] = {}, kind[2] = {}, place[2] = {}, up[2] = {}, game[2] = {}, to[2] = {}; int hidden = 0, listed = -1; bool over = false, theirs = false; };  // what the last picture had, for the release test; aim: the symbol nearest to the middle
struct PlacesGiven {              // whole and unchanging, so that the thread can take it with one lock
    std::vector<mp::Place> list;
    mp::Words words;
    mp::Colours colours;
};
std::atomic<bool> g_placesOver{false};  // the map's pointer is on our list: the click is ours, not the game's
// The map going to a place by a function of the game nobody has seen at work yet: in the version for testers only, until it was.
#if defined(VINCO_RELEASE_TEST) && VINCO_RELEASE_TEST
inline constexpr bool kPlacesGo = true;
#else
inline constexpr bool kPlacesGo = false;
#endif
struct { std::atomic<float> x{0}, y{0}; } g_placesMe;             // where the player is
struct { std::atomic<float> x{0}, y{0}; std::atomic<bool> wanted{false}; } g_placesGo;  // the map is to show this place
std::mutex g_placesLock;          // for the four below
mp::Choice g_placesChoice;        // the kinds the player hid
bool g_placesChose = false;       // to be written
std::shared_ptr<const PlacesGiven> g_placesGiven;
PlacesSeen g_placesSeen;
std::map<std::string, std::vector<mp::Place>> g_placesOf;  // script thread: by the folder of the mod and its key
bool g_placesNew = false;

// Script thread. An empty list takes them away. False: more than there is room for, and what stood there stays.
bool placesSet(const std::string& key, std::vector<mp::Place> list) {
    size_t others = 0;
    for (const auto& [name, places] : g_placesOf) others += name == key ? 0 : places.size();
    if (others + list.size() > mp::kMost) return false;
    if (list.empty()) g_placesNew |= g_placesOf.erase(key) != 0;
    else g_placesOf[key] = std::move(list), g_placesNew = true;
    return true;
}
mp::Colours placesColours() {  // the panel is solid: the map is far too colourful to read anything through it
    const auto of = [](uint32_t c) { return vhtheme::colour(c) | 0xFF; };
    mp::Colours k;
    k.panel = of(0x121B27FF), k.text = of(0xF2F6FAFF), k.dim = of(0x8795A7FF), k.accent = of(0x4FF0C0FF);
    k.soft = 0, k.line = 0xFF;  // buttons and the row under the pointer: a little lighter than the panel in every colour set, so that the words on them can be read
    for (int shift = 8; shift < 32; shift += 8) k.soft |= ((k.text >> shift & 0xFF) * 3 + (k.dim >> shift & 0xFF) * 2) / 5 << shift, k.line |= ((k.panel >> shift & 0xFF) * 5 + (k.text >> shift & 0xFF)) / 6 << shift;
    k.soft |= 0xFF;
    return k;
}
// The kinds that are hidden, one to a line in English, and "*" for the places you can walk into alone.
KeptFile g_placesFile;
void placesKeep() {  // script thread
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 500;
    if (!g_placesFile.known()) {
        mp::Choice c;
        if (!g_placesFile.read(menuFile(L"VINCO_MapKinds.txt"), [&](std::string_view line) {
                if (line == "*") c.insideOnly = true;
                else if (c.hidden.size() < 500) c.hidden.emplace_back(line);
            })) return;
        std::sort(c.hidden.begin(), c.hidden.end());
        std::lock_guard<std::mutex> lock(g_placesLock);
        if (!g_placesChose) g_placesChoice = std::move(c);
        return;
    }
    mp::Choice c;
    {
        std::lock_guard<std::mutex> lock(g_placesLock);
        if (!std::exchange(g_placesChose, false)) return;
        c = g_placesChoice;
    }
    std::string text;
    if (c.insideOnly) text = "*\n";
    for (const std::string& kind : c.hidden) text += kind + "\n";
    g_placesFile.write(menuFile(L"VINCO_MapKinds.txt"), text);
}
// The kinds of the game's own symbols, one after the other switched over (the version for testers): which is which shows only a look at the map.
// Later the kinds we have places for go by themselves, all but the missions.
int g_blipKind = 0;  // the row: 0 as the game has it, else the kind of that number
void blipKindsTick() {  // script thread
    static int done = 0;
    static vhblipkinds::Kind was{};
    if (!kPlacesGo || g_blipKind == done) return;
    const auto all = vhblipkinds::kinds(reinterpret_cast<uint64_t>(getGameBase()), [](uint64_t at, auto& v) { return at >= 0x10000 && readGame(at, v); });
    char b[160];
    if (done == 0) {
        snprintf(b, sizeof(b), "VINCO: map symbols: %zu kinds", all.size()), logLine(b);
        for (const auto& k : all) snprintf(b, sizeof(b), "VINCO: map symbols: kind %d is 0x%08X, %s", k.bit + 1, k.name, k.set ? "set" : "not set"), logLine(b);
    }
    if (was.name) _UNNAMED::_SET_BLIP_CATEGORY_FLAG_BY_KEY(was.name, was.set);
    was = {}, done = g_blipKind;
    if (!done) return;
    for (const auto& k : all) if (k.bit + 1 == done) was = k;
    if (was.name) _UNNAMED::_SET_BLIP_CATEGORY_FLAG_BY_KEY(was.name, !was.set);
    snprintf(b, sizeof(b), "VINCO: map symbols: kind %d %s", done, was.name ? "switched over" : "is not there"), logLine(b);
}
void placesTick(bool can) {  // script thread: the language and the colours of the menu belong to it
    if (g_placesOver) blockGameKey(VK_LBUTTON);  // asked for before the button goes down
    if (kPlacesGo && g_placesGo.wanted.exchange(false)) {
        Vector3 to{};
        to.x = g_placesGo.x, to.y = g_placesGo.y;
        MAP::_SET_PAUSEMAP_COORDS_WITH_RADIUS(to, 150.f, TRUE);
        logLine("map: our list asks the map to show a place");
    }
    static int language = -1;
    static mp::Colours colours;
    const bool any = can && !g_placesOf.empty(), show = any && g_places > 0;
    if (show || (any && g_placesForce >= 0)) {
        const Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE);
        g_placesMe.x = me.x, g_placesMe.y = me.y;
        placesKeep();
        const mp::Colours now = placesColours();
        const int speaks = vhlang::current().load();
        if (std::exchange(g_placesNew, false) || speaks != language || std::memcmp(&now, &colours, sizeof now) != 0) {
            language = speaks, colours = now;
            auto all = std::make_shared<PlacesGiven>();
            std::unordered_map<std::string, std::string> said;  // few different ones, thousands of places
            const auto tr = [&](const std::string& s) -> const std::string& {
                const auto it = said.find(s);
                return it != said.end() ? it->second : said.emplace(s, s.empty() ? s : vhlang::tr(s)).first->second;
            };
            const mp::Words plain;
            all->words = {tr(plain.title), tr(plain.inside), tr(plain.dots), tr(plain.kinds), tr(plain.here), tr(plain.other), tr(plain.list), tr(plain.hint), tr(plain.all), tr(plain.none), tr(plain.walkIn), tr(plain.only), tr(plain.up), tr(kPlacesGo ? plain.go : plain.nearest), tr(plain.game), tr(plain.ours)};
            for (const auto& [name, places] : g_placesOf)
                for (mp::Place p : places) p.kind = p.group.empty() ? plain.other : p.group, p.group = p.group.empty() ? all->words.other : tr(p.group), p.note = tr(p.note), all->list.push_back(std::move(p));
            all->colours = now;
            std::lock_guard<std::mutex> lock(g_placesLock);
            g_placesGiven = std::move(all);
        }
    }
    g_placesShow = show ? g_places : 0;
}

// ---- on the thread of the map
class PlacesLayer {
public:
    bool changed() {  // other places, or the row
        std::shared_ptr<const PlacesGiven> now;
        const int force = g_placesForce, show = force >= 0 ? force : g_placesShow.load();
        {
            std::lock_guard<std::mutex> lock(g_placesLock);
            now = g_placesGiven;
            if (!(choice_ == g_placesChoice)) choice_ = g_placesChoice, chose_ = true;
        }
        const bool fresh = now && now != given_, other = fresh || std::exchange(chose_, false) || (show == 2) != (show_ == 2);
        if (fresh) given_ = std::move(now), groups_ = mp::townOf(given_->list).groups;
        if (other && given_) town_ = mp::townOf(show == 2 ? mp::chosen(given_->list, choice_) : given_->list), spot_ = under_ = -1;
        return std::exchange(show_, show) != show || (other && show);
    }
    void look(const ml::View& view, const std::vector<ml::Placed>& names, float w, float h) {  // the map or the window is another
        scene_ = {}, legend_ = {}, box_ = {}, list_ = {}, counts_.clear();
        if (!show_ || !given_) return;
        mp::Asked asked;
        asked.w = w, asked.h = h, asked.taken = ml::mapPage(w, h), asked.names = &names;
        scene_ = mp::sceneOf(town_, view, asked, [](const std::string& s) { return vhfont::width(s, 1.f); });
        if (show_ == 3) legend_ = mp::legendOf(scene_), box_ = mp::drawLegend(town_, scene_, legend_, given_->words, given_->colours, w, h, false);
        if (show_ == 2) {
            lay(h), box_ = list_.clear;
            for (const mp::LegendRow& r : scene_.legend) counts_[town_.groups[static_cast<size_t>(r.group)].word] = r.count;
        }
        mp::keepClear(scene_, box_, h);
    }
    // Where the map's pointer is. True: another place has its card now. A place has to be under it for a moment: on the way over the map nothing flashes up.
    bool point(const ml::Seen& seen, float w, float h, double now) {
        int spot = -1;
        bool moved = false;
        if (show_ == 2 && seen.view.w > 0 && seen.view.h > 0) {
            const float x = seen.cursor[0] * w / seen.view.w, y = seen.cursor[1] * h / seen.view.h;
            const bool over = mp::within(list_.box, x, y), down = keyDownRaw(VK_LBUTTON);
            moved = (over || over_) && (x != x_ || y != y_);
            x_ = x, y_ = y, over_ = over, g_placesOver = over;
            item_ = over ? mp::itemAt(list_, x, y) : -1;
            if (down && !down_ && item_ >= 0) {
                std::lock_guard<std::mutex> lock(g_placesLock);
                const mp::ListItem item = list_.items[static_cast<size_t>(item_)];
                if (mp::clicked(item, groups_, g_placesChoice, state_)) g_placesChose = true;
                if (kPlacesGo && item.what == mp::ListItem::PLACE) g_placesGo.x = near_[static_cast<size_t>(item.group)].x, g_placesGo.y = near_[static_cast<size_t>(item.group)].y, g_placesGo.wanted = true;
                if (item.what == mp::ListItem::GAME || item.what == mp::ListItem::INSIDE) chose_ = true;  // the symbols make room
                lay(h), moved = true;
            }
            down_ = down;
            if (over) return under_ = spot_ = -1, moved;
        } else g_placesOver = false;
        if (show_ && seen.view.w > 0 && seen.view.h > 0) {
            const int at = mp::pointedAt(scene_, seen.cursor[0] * w / seen.view.w, seen.cursor[1] * h / seen.view.h, h);
            if (at >= 0) spot = scene_.shown[static_cast<size_t>(at)].spot;
        }
        if (spot != under_) under_ = spot, since_ = now;
        return (under_ != spot_ && (now - since_ >= 0.05 || under_ < 0) && (spot_ = under_, true)) || moved;
    }
    void away() { g_placesOver = false, over_ = false, down_ = keyDownRaw(VK_LBUTTON); }  // the map is not up
    void draw(float w, float h) const {
        PlacesSeen s;
        if (show_ && given_) {
            int at = -1;
            float middle = 1e9f;
            for (size_t i = 0; i < scene_.shown.size(); ++i) {
                const mp::Shown& one = scene_.shown[i];
                if (one.spot == spot_) at = static_cast<int>(i);
                ++(one.dot ? s.dots : s.symbols), s.names += one.nameOpacity > 0;
                const float off = std::hypot(one.x - w / 2, one.y - h / 2);
                if (!one.dot && one.opacity > 0.9f && off < middle) middle = off, s.aim[0] = one.x / w, s.aim[1] = one.y / h, s.aimed = town_.spots[static_cast<size_t>(one.spot)].is.name;
            }
            mp::drawSymbols(town_, scene_, at, w, h);
            mp::drawLegend(town_, scene_, legend_, given_->words, given_->colours, w, h);
            if (show_ == 2) mp::drawList(list_, state_, near_, groups_, counts_, choice_, item_, x_, y_, given_->words, given_->colours, w, h);
            if (at >= 0) {
                std::vector<ml::Taken> taken = ml::mapPage(w, h);
                taken.push_back(box_);
                const ml::Taken card = mp::drawCard(town_, scene_, at, taken, given_->words, given_->colours, w, h);
                s.pointed = town_.spots[static_cast<size_t>(spot_)].is.name;
                s.card[0] = card.left, s.card[1] = card.top, s.card[2] = card.right, s.card[3] = card.bottom;
            }
            if (show_ == 2) {  // where its items are, parts of the window
                using I = mp::ListItem;
                for (auto it = list_.items.rbegin(); it != list_.items.rend(); ++it)  // backwards: the first of each stays
                    if (float* const p = it->what == I::OPEN ? s.open : it->what == I::KIND ? s.kind : it->what == I::PLACE ? s.place : it->what == I::UP ? s.up : it->what == I::GAME ? s.game : nullptr)
                        p[0] = (it->box.left + it->box.right) / 2 / w, p[1] = (it->box.top + it->box.bottom) / 2 / h;
                s.hidden = static_cast<int>(choice_.hidden.size()), s.listed = state_.kind, s.over = over_, s.theirs = state_.game;
                if (!near_.empty()) s.to[0] = near_[0].x, s.to[1] = near_[0].y;
            }
            s.places = scene_.total, s.rows = static_cast<int>(legend_.rows.size()), s.more = legend_.more;
            s.legend[0] = box_.left, s.legend[1] = box_.top, s.legend[2] = box_.right, s.legend[3] = box_.bottom;
        }
        std::lock_guard<std::mutex> lock(g_placesLock);
        g_placesSeen = std::move(s);
    }

private:
    void lay(float h) {
        if (state_.kind >= static_cast<int>(groups_.size())) state_ = {};
        near_.clear();
        if (state_.kind >= 0) near_ = mp::placesOf(given_->list, groups_[static_cast<size_t>(state_.kind)].kind, choice_.insideOnly, g_placesMe.x, g_placesMe.y);
        list_ = mp::listOf(groups_, state_, h, static_cast<int>(near_.size())), state_.page = list_.page;
        item_ = mp::itemAt(list_, x_, y_);
    }
    std::shared_ptr<const PlacesGiven> given_;
    mp::Town town_;
    mp::Scene scene_;
    mp::Legend legend_;
    ml::Taken box_{};
    std::vector<mp::Group> groups_;  // all of them, also those that are hidden
    mp::KindList list_;
    mp::Choice choice_;
    std::map<std::string, int> counts_;
    float x_ = -1, y_ = -1;  // the pointer
    mp::ListState state_;
    std::vector<mp::Near> near_;  // of the kind that is open
    int item_ = -1;
    bool chose_ = false, over_ = false, down_ = false;
    int show_ = 0, spot_ = -1, under_ = -1;  // spots: the one with the card, the one under the pointer
    double since_ = 0;
};
}  // namespace vhmap
