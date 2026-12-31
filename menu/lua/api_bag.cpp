// The look "bag" of vh.screen (docs/lua-api.md, "Screens"): a table of a mod becomes the page of the inventory (menu/bag_core.h), and what the
// player did there becomes a call of its "act". And vh.carried: what the player has on them, by the game's own count.
#include "inside.h"

#include <climits>
#include <cmath>

namespace lh {
namespace {
constexpr size_t kThings = 400, kBagRows = 400, kTabs = 12, kPlaces = 8, kSlots = 60, kFacts = 6, kStats = 3, kActs = 8;

int whole(lua_State* L, int t, const char* key, int otherwise, int least, int most) {
    const float n = numberField(L, t, key, static_cast<float>(otherwise));
    return std::isfinite(n) ? static_cast<int>(std::clamp(n, static_cast<float>(least), static_cast<float>(most))) : otherwise;
}
int toneOf(lua_State* L, int t, const char* key) {
    static const std::pair<const char*, vhnote::Tone> tones[] = {{"good", vhnote::T_GOOD}, {"warn", vhnote::T_WARN}, {"bad", vhnote::T_BAD}, {"quiet", vhnote::T_QUIET}};
    const std::string word = textField(L, t, key, 8);
    for (const auto& one : tones) if (word == one.first) return one.second;
    return vhnote::T_PLAIN;
}
int sizeOf(lua_State* L, int t, const char* key, int otherwise) {
    const std::string word = textField(L, t, key, 8);
    return word == "small" ? vhbag::SMALL : word == "medium" ? vhbag::MEDIUM : word == "long" ? vhbag::LONG : otherwise;
}
std::string wordAt(lua_State* L, int i, size_t most) {
    size_t length = 0;
    const char* const text = lua_isstring(L, i) ? lua_tolstring(L, i, &length) : nullptr;
    return text ? cutText(std::string(text, length), most) : std::string();
}
void factsAndActs(lua_State* L, int t, std::vector<vhbag::Fact>* facts, std::vector<vhbag::Act>* acts) {
    listField(L, t, "facts", kFacts, [&](int at) {
        if (lua_istable(L, at)) facts->push_back({textField(L, at, "name", 40), textField(L, at, "value", 60), toneOf(L, at, "tone")});
    });
    listField(L, t, "acts", kActs, [&](int at) {
        if (!lua_istable(L, at)) return;
        vhbag::Act a{textField(L, at, "id", 24), textField(L, at, "text", 60), textField(L, at, "why", 120), truthField(L, at, "danger")};
        if (!a.id.empty() && !a.text.empty()) acts->push_back(std::move(a));
    });
}
vhbag::Slot slotIn(const vhbag::Page& p, const std::string& name) {  // "pockets:3"
    const size_t at = name.rfind(':');
    if (at == std::string::npos) return {};
    const int n = std::atoi(name.c_str() + at + 1);
    for (size_t i = 0; i < p.places.size(); ++i) if (p.places[i].id == name.substr(0, at) && n >= 1 && n <= 240) return {static_cast<int>(i), n - 1};
    return {};
}
vhbag::Thing thingAt(lua_State* L, int t, int number, const vhbag::Page& page) {
    vhbag::Thing o;
    o.id = textField(L, t, "id", 40), o.name = textField(L, t, "name", 60);
    if (o.id.empty() || o.name.empty()) refuse(L, "a bag: thing %d needs an id and a name", number);
    const std::string place = textField(L, t, "place", 40);
    const vhbag::Slot at = slotIn(page, place);
    if (!at.there()) refuse(L, "a bag: thing %d lies at \"%s\", and there is no such place", number, place.c_str());
    o.place = at.place, o.index = at.index;
    o.join = textField(L, t, "join", 80), o.type = textField(L, t, "type", 60), o.about = textField(L, t, "about", 400), o.note = textField(L, t, "note", 160), o.noteTone = toneOf(L, t, "note_tone");
    o.group = textField(L, t, "group", 40), o.rank = whole(L, t, "rank", 0, 0, 99);
    o.tab = textField(L, t, "tab", 24), o.icon = textField(L, t, "icon", 16), o.picture = textField(L, t, "picture", 80), o.fits = textField(L, t, "fits", 12), o.amount = textField(L, t, "amount", 10);
    o.main = textField(L, t, "main", 40), o.mainWhy = textField(L, t, "main_why", 160);
    o.keep = textField(L, t, "keep", 160);
    o.n = whole(L, t, "n", 1, 1, 999999), o.stack = whole(L, t, "stack", 1, 1, 999999), o.size = sizeOf(L, t, "size", vhbag::SMALL), o.room = whole(L, t, "room", 1, 1, 4);
    o.cond = whole(L, t, "cond", -1, -1, 100);
    o.hot = truthField(L, t, "hot"), o.story = truthField(L, t, "story"), o.hand = truthField(L, t, "hand"), o.busy = truthField(L, t, "busy");
    factsAndActs(L, t, &o.facts, &o.acts);
    listField(L, t, "stats", kStats, [&](int one) {
        if (!lua_istable(L, one)) return;
        vhbag::Stat s{textField(L, one, "name", 30), textField(L, one, "unit", 6), numberField(L, one, "value", 0.f), numberField(L, one, "most", 100.f)};
        if (std::isfinite(s.value) && std::isfinite(s.most) && !s.name.empty()) s.value = std::clamp(s.value, 0.f, 1e6f), s.most = std::clamp(s.most, 1.f, 1e6f), o.stats.push_back(std::move(s));
    });
    return o;
}
struct Asked { const vhbag::Did& did; vhbag::Answer answer; };
void askAct(lua_State* L, void* with) {
    const vhbag::Did& d = static_cast<Asked*>(with)->did;
    giveValue(L, d.verb);
    lua_createtable(L, 0, 4);
    if (!d.id.empty()) giveField(L, "id", d.id);
    if (!d.act.empty()) giveField(L, "act", d.act);
    if (!d.to.empty()) giveField(L, d.verb == "row" ? "tab" : "to", d.to);
    if (d.n) giveField(L, "n", d.n);
}
void takeAnswer(lua_State* L, void* with) {  // false, "why"; or a text; or nothing
    vhbag::Answer& a = static_cast<Asked*>(with)->answer;
    if (lua_isboolean(L, 1) && !lua_toboolean(L, 1)) a = {wordAt(L, 2, 160), false};
    else if (lua_type(L, 1) == LUA_TSTRING) a = {wordAt(L, 1, 160), true};
}

int vhCarried(lua_State* L) {
    std::vector<Game::Carried> list;
    std::string why;
    if (!gameFor(L).carried(&list, &why)) return lua_pushnil(L), giveValue(L, why), 2;
    return giveList(L, list, [](lua_State* on, const Game::Carried& c) {
        lua_createtable(on, 0, 7);
        giveField(on, "hash", c.hash), giveField(on, "name", c.name), giveField(on, "n", c.n);
        if (!c.group.empty()) giveField(on, "group", c.group);
        if (!c.kind.empty()) giveField(on, "kind", c.kind);
        if (!c.about.empty()) giveField(on, "about", c.about);
        if (!c.weapon) return;
        lua_createtable(on, 0, 8);
        if (!c.cls.empty()) giveField(on, "class", c.cls);
        if (!c.calibre.empty()) giveField(on, "calibre", c.calibre);
        if (!c.mode.empty()) giveField(on, "mode", c.mode);
        if (!c.word.empty()) giveField(on, "word", c.word);
        if (c.size > 0) giveField(on, "size", c.size);
        if (c.rounds >= 0) giveField(on, "rounds", c.rounds);
        if (c.clip >= 0) giveField(on, "magazine", c.clip);
        lua_pushboolean(on, c.hand), lua_setfield(on, -2, "hand");
        lua_setfield(on, -2, "weapon");
    });
}
const ApiEntry entries[] = {
    {"carried", vhCarried, nullptr, "", "list of {hash, name, n, group, kind, about, weapon}; or nil, why"},
};
}  // namespace

ApiChapter carriedApi() { return {"What you carry", entries, std::size(entries)}; }

// The table a view gave stands at T. Its places come first: a thing names one of them.
void bagPage(lua_State* L, int t, vhbag::Page* out) {
    out->title = textField(L, t, "title", 40), out->sub = textField(L, t, "sub", 60), out->note = textField(L, t, "note", 200), out->locked = textField(L, t, "locked", 160);
    out->drop = textField(L, t, "drop", 80), out->dropSub = textField(L, t, "drop_sub", 200), out->sort = textField(L, t, "sort", 120), out->cash = textField(L, t, "cash", 24);
    listField(L, t, "places", kPlaces, [&](int at) {
        if (!lua_istable(L, at)) return;
        vhbag::Place p;
        p.id = textField(L, at, "id", 24), p.name = textField(L, at, "name", 40), p.slots = whole(L, at, "slots", 12, 1, static_cast<int>(kSlots)), p.largest = sizeOf(L, at, "largest", vhbag::LONG);
        p.quick = truthField(L, at, "quick"), p.other = !p.quick && truthField(L, at, "other");
        if (p.quick) p.slots = std::min(p.slots, 6);
        listField(L, at, "wants", 6, [&](int one) { p.wants.push_back(wordAt(L, one, 12)); });
        listField(L, at, "names", 6, [&](int one) { p.names.push_back(wordAt(L, one, 24)); });
        if (p.id.empty() || p.id.find(':') != std::string::npos) refuse(L, "a bag: a place needs an id without a colon");
        out->places.push_back(std::move(p));
    });
    listField(L, t, "tabs", kTabs, [&](int at) {
        if (!lua_istable(L, at)) return;
        vhbag::Tab one{textField(L, at, "id", 24), textField(L, at, "text", 24), textField(L, at, "icon", 16), textField(L, at, "empty", 80), textField(L, at, "empty_sub", 200), truthField(L, at, "rows"), truthField(L, at, "wide")};
        if (!one.id.empty()) out->tabs.push_back(std::move(one));
    });
    int number = 0;
    listField(L, t, "things", kThings, [&](int at) {
        ++number;
        if (!lua_istable(L, at)) refuse(L, "a bag: thing %d is no table", number);
        out->things.push_back(thingAt(L, at, number, *out));
    });
    listField(L, t, "rows", kBagRows, [&](int at) {
        if (!lua_istable(L, at)) return;
        vhbag::Row r;
        r.id = textField(L, at, "id", 60), r.tab = textField(L, at, "tab", 24), r.name = textField(L, at, "name", 80), r.sub = textField(L, at, "sub", 120), r.right = textField(L, at, "right", 24);
        r.about = textField(L, at, "about", 400), r.icon = textField(L, at, "icon", 16), r.picture = textField(L, at, "picture", 80), r.tone = toneOf(L, at, "tone");
        factsAndActs(L, at, &r.facts, &r.acts);
        if (!r.id.empty() && !r.name.empty()) out->rows.push_back(std::move(r));
    });
}
bool bagAsks(ModState& m, const Kept& fn, const vhbag::Did& did, vhbag::Answer* out) {
    Asked asked{did, {}};
    if (!enter(m, fn, 2, askAct, takeAnswer, &asked)) return false;
    return *out = std::move(asked.answer), true;
}

}  // namespace lh
