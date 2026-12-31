// The game's own full screens, and full screens of the mods over them or by themselves (docs/lua-api.md, "Screens"). What may open when, the
// keys and the six looks are in menu/screens_core.h and screens_look.h; here a table of a mod becomes a page, and a press finds its function.
//
// As with the apps on the phone the menu keeps functions of ours that hold the host and the key, never the mod: it is looked up again
// at each call, and once more after each call, because the mod may end or take the screen away while it runs.
#include "inside.h"

#include "../game_parts.h"

#include <climits>
#include <cmath>

namespace lh {
namespace {
constexpr size_t kScreenId = 40, kScreenItems = 200, kGroups = 24, kBars = 7, kBasketLines = 60;

std::string screenKey(lua_State* L) {  // of argument 1: what vh.screen gave
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    return modIn(L).folder + ":" + cutText(std::string(text, length), kScreenId);
}
ScreenOfMod* screenOf(ModState& m, const std::string& key) {
    const auto it = std::find_if(m.screens.begin(), m.screens.end(), [&key](const ScreenOfMod& s) { return s.key == key; });
    return it == m.screens.end() ? nullptr : &*it;
}
ModState* ownerOf(Host::Inside& in, const std::string& key) {
    for (auto& mod : in.mods)
        if (runs(*mod) && screenOf(*mod->state, key)) return mod->state.get();
    return nullptr;
}

// ---- a page -------------------------------------------------------------------------------------------------------------------
std::string moneyField(lua_State* L, int t, const char* key) {  // 1234 is "$1,234", 2.5 is "$2.50"; a text stays as it is
    lua_getfield(L, t, key);
    std::string out;
    if (lua_type(L, -1) == LUA_TNUMBER) {
        const double n = lua_tonumber(L, -1), cents = std::round(std::fabs(n) * 100.0);
        if (cents < 1e14) {
            char b[40];
            std::snprintf(b, sizeof b, "%.0f", std::floor(cents / 100.0));
            out = b;
            for (int at = static_cast<int>(out.size()) - 3; at > 0; at -= 3) out.insert(static_cast<size_t>(at), ",");
            if (const int rest = static_cast<int>(std::fmod(cents, 100.0))) std::snprintf(b, sizeof b, ".%02d", rest), out += b;
            out = (n < 0 && cents > 0 ? "-$" : "$") + out;
        }
    }
    lua_pop(L, 1);
    return out.empty() ? textField(L, t, key, 24) : out;
}
bool rawFunction(lua_State* L, int t, const char* key) {  // raw, as a press reads it: else a button could be chosen that does nothing
    lua_pushstring(L, key);
    lua_rawget(L, t);
    const bool there = lua_isfunction(L, -1);
    lua_pop(L, 1);
    return there;
}
int wholeField(lua_State* L, int t, const char* key, int otherwise) {
    const float n = numberField(L, t, key, static_cast<float>(otherwise));
    return static_cast<int>(std::clamp(n, -1.f, 9999.f));
}
std::string textAt(lua_State* L, int i, size_t most) {
    size_t length = 0;
    const char* text = lua_isstring(L, i) ? lua_tolstring(L, i, &length) : nullptr;
    return text ? cutText(std::string(text, length), most) : std::string();
}
float placeField(lua_State* L, int t, const char* key, float otherwise) {  // a place on the stage: never far outside of it, never no number
    const float n = numberField(L, t, key, otherwise);
    return std::isfinite(n) ? std::clamp(n, -4000.f, 4000.f) : otherwise;
}
uint32_t inkField(lua_State* L, int t, const char* key, uint32_t otherwise) {  // 0xRRGGBB
    lua_getfield(L, t, key);
    const uint32_t out = lua_isinteger(L, -1) ? static_cast<uint32_t>((static_cast<uint64_t>(lua_tointeger(L, -1)) & 0xFFFFFFull) << 8 | 0xFFull) : otherwise;
    lua_pop(L, 1);
    return out;
}
// One thing of the stage (menu/screens_scene.h).
bool sceneThing(lua_State* L, int t, vhhall::Thing* out) {
    vhhall::Thing& o = *out;
    lua_geti(L, t, 1);
    o.kind = vhhall::kindOf(textAt(L, -1, 12));
    lua_pop(L, 1);
    if (o.kind < 0) return false;
    const auto n = [&](const char* key, float otherwise) { return placeField(L, t, key, otherwise); };
    const auto whole = [&](const char* key, int otherwise) { return static_cast<int>(std::clamp(numberField(L, t, key, static_cast<float>(otherwise)), -1e7f, 1e7f)); };
    const auto time = [&](const char* key, float otherwise) { return std::clamp(numberField(L, t, key, otherwise), -1.f, 60000.f); };
    o.x = n("x", 0), o.y = n("y", 0), o.w = n("w", 0), o.h = n("h", 0), o.r = n("r", 0), o.x2 = n("x2", 0), o.y2 = n("y2", 0);
    o.thick = n("thick", 2), o.size = std::clamp(n("size", 24), 4.f, 200.f), o.a0 = n("a0", 0), o.a1 = n("a1", 360), o.inner = n("inner", 0);
    o.turn = std::clamp(numberField(L, t, "turn", 0), -36000.f, 36000.f);
    o.colour = inkField(L, t, "colour", 0xFFFFFFFFu), o.to = inkField(L, t, "to", 0), o.alpha = std::clamp(n("alpha", 1), 0.f, 1.f);
    const std::string align = textField(L, t, "align", 8);
    o.align = align == "centre" ? 1 : align == "right" ? 2 : 0;
    o.rank = whole("rank", 0), o.suit = whole("suit", 0), o.count = whole("count", 1), o.value = whole("value", 0), o.seed = whole("seed", 1);
    o.down = truthField(L, t, "down"), o.raw = truthField(L, t, "raw"), o.early = truthField(L, t, "early");
    o.text = textField(L, t, "text", 160), o.name = textField(L, t, "name", o.kind == vhhall::IMAGE ? 64 : 16);
    o.at = std::max(0.f, time("at", 0)), o.ms = std::max(0.f, time("ms", 0)), o.until = time("until", -1), o.flip = time("flip", -1), o.pulse = std::max(0.f, time("pulse", 0));
    o.ease = vhhall::easeOf(textField(L, t, "ease", 8));
    if (o.kind == vhhall::REEL) o.fvalue = o.value;
    lua_getfield(L, t, "from");
    if (lua_istable(L, -1)) {
        const int f = lua_gettop(L);
        static const char* const kKeys[] = {"x", "y", "turn", "scale", "alpha"};
        float* const into[] = {&o.fx, &o.fy, &o.fturn, &o.fscale, &o.falpha};
        for (int i = 0; i < 5; ++i) {
            lua_getfield(L, f, kKeys[i]);
            if (lua_isnumber(L, -1)) o.has[i] = true, *into[i] = i == 2 ? std::clamp(static_cast<float>(lua_tonumber(L, -1)), -36000.f, 36000.f) : placeField(L, f, kKeys[i], 0);
            lua_pop(L, 1);
        }
        lua_getfield(L, f, "value");
        if (lua_isnumber(L, -1)) o.rolls = o.kind == vhhall::TEXT, o.fvalue = static_cast<int>(std::clamp(numberField(L, f, "value", 0), -1e7f, 1e7f));
        lua_pop(L, 1);
        if (o.kind == vhhall::REEL) o.fvalue = static_cast<int>(std::clamp(numberField(L, f, "reel", static_cast<float>(o.value)), -1e6f, 1e6f));
        o.fball = std::clamp(numberField(L, f, "ball", 0), -36000.f, 36000.f);
    }
    lua_pop(L, 1);
    o.ball = numberField(L, t, "ball", -1);
    o.ball = std::isfinite(o.ball) ? std::clamp(o.ball, -1.f, 36000.f) : -1.f;
    listField(L, t, "parts", vhhall::kParts, [&](int at) {
        vhhall::Part part;
        if (lua_istable(L, at)) part.text = textField(L, at, "text", 24), part.colour = inkField(L, at, "colour", 0x24303AFFu);
        else part.text = textAt(L, at, 24);
        o.parts.push_back(std::move(part));
    });
    if (o.kind == vhhall::SHAPE) listField(L, t, "points", vhhall::kPoints, [&](int at) {
        const float v = lua_isnumber(L, at) ? static_cast<float>(lua_tonumber(L, at)) : 0.f;
        o.points.push_back(std::isfinite(v) ? std::clamp(v, -4000.f, 4000.f) : 0.f);
    });
    return true;
}
vhscreen::Item screenItem(lua_State* L, int t, int number) {
    vhscreen::Item it;
    static_cast<vhphone::Item&>(it) = phoneItem(L, t, number, "a screen");
    if (it.kind == vhphone::Item::INPUT) refuse(L, "a screen: item %d has the kind \"input\", which only the phone has", number);
    it.sub = textField(L, t, "sub", 200);
    if (it.kind == vhphone::Item::PHOTO) it.kind = vhphone::Item::ROW;  // a screen shows every picture at the size of its own look
    it.price = moneyField(L, t, "price"), it.oldPrice = moneyField(L, t, "old_price");
    it.tag = textField(L, t, "tag", 20), it.group = textField(L, t, "group", 40), it.lock = textField(L, t, "lock", 90);
    it.rail = truthField(L, t, "rail"), it.main = truthField(L, t, "main"), it.bare = truthField(L, t, "bare");
    lua_getfield(L, t, "spot");
    if (lua_istable(L, -1)) {
        const int at = lua_gettop(L);
        it.spot = {placeField(L, at, "x", 0.f), placeField(L, at, "y", 0.f), std::max(0.f, placeField(L, at, "w", 0.f)), std::max(0.f, placeField(L, at, "h", 0.f))};
    }
    lua_pop(L, 1);
    it.count = wholeField(L, t, "count", -1), it.most = std::max(0, wholeField(L, t, "most", 99));
    it.counts = rawFunction(L, t, "on_count");
    it.moves = rawFunction(L, t, "on_move"), it.slides = rawFunction(L, t, "on_slide");
    if (it.counts) it.count = std::max(0, it.count);
    listField(L, t, "bars", kBars, [&](int at) {
        if (!lua_istable(L, at)) return;
        vhscreen::Bar bar;
        float n[2] = {0.f, -1.f};
        lua_geti(L, at, 1);
        bar.name = textAt(L, -1, 30);
        lua_pop(L, 1);
        for (int i = 0; i < 2; ++i) {
            lua_geti(L, at, i + 2);
            const float v = lua_isnumber(L, -1) ? static_cast<float>(lua_tonumber(L, -1)) : n[i];
            n[i] = std::isfinite(v) ? v : n[i];
            lua_pop(L, 1);
        }
        bar.value = std::clamp(n[0], 0.f, 1.f), bar.was = n[1] < 0.f ? -1.f : std::min(n[1], 1.f);
        it.bars.push_back(std::move(bar));
    });
    return it;
}
void linesField(lua_State* L, int t, std::vector<vhscreen::Line>* out) {
    listField(L, t, "lines", kBasketLines, [&](int at) {
        vhscreen::Line line;
        if (lua_istable(L, at)) {
            line.text = textField(L, at, "text", 60), line.right = moneyField(L, at, "right"), line.sub = textField(L, at, "sub", 40);
            line.count = std::max(0, wholeField(L, at, "count", 0));
        } else {
            line.text = textAt(L, at, 60);
        }
        if (!line.text.empty()) out->push_back(std::move(line));
    });
}
template <typename Read> void tableField(lua_State* L, const char* key, Read&& read) {  // of the page at 1
    lua_getfield(L, 1, key);
    if (lua_istable(L, -1)) read(lua_gettop(L));
    lua_settop(L, 1);
}
int deckToneOf(const std::string& word) { return word == "good" ? vhnote::T_GOOD : word == "warn" ? vhnote::T_WARN : word == "bad" ? vhnote::T_BAD : vhnote::T_PLAIN; }
// The table a view gave stands at 1. It may be anything, also one with code of the mod in it: this runs under the gate.
void screenParse(lua_State* L, vhscreen::Page* out) {
    out->title = textField(L, 1, "title", 40), out->sub = textField(L, 1, "sub", 60), out->right = textField(L, 1, "right", 40);
    const int count = static_cast<int>(std::clamp<lua_Integer>(luaL_len(L, 1), 0, static_cast<lua_Integer>(kScreenItems)));  // a __len may say anything
    for (int i = 1; i <= count; ++i) {  // one item for each number, so that a press finds it again
        lua_geti(L, 1, i);
        const int at = lua_gettop(L);
        if (lua_istable(L, at)) {
            out->items.push_back(screenItem(L, at, i));
        } else {
            if (!lua_isstring(L, at)) refuse(L, "a screen: item %d is a text or a table, not a %s", i, luaL_typename(L, at));
            vhscreen::Item it;
            it.kind = vhphone::Item::TEXT, it.text = textAt(L, at, 600);
            out->items.push_back(std::move(it));
        }
        lua_settop(L, 1);
    }
    out->paper = truthField(L, 1, "paper");
    tableField(L, "time", [&](int at) {  // {left, all}, seconds
        float n[2] = {0.f, 0.f};
        for (int i = 0; i < 2; ++i) {
            lua_geti(L, at, i + 1);
            if (lua_isnumber(L, -1)) n[i] = static_cast<float>(lua_tonumber(L, -1));
            lua_pop(L, 1);
        }
        if (std::isfinite(n[0]) && std::isfinite(n[1]) && n[1] > 0.f) out->left = std::clamp(n[0], 0.f, n[1]), out->all = n[1];
    });
    int number = 0;
    listField(L, 1, "groups", kGroups, [&](int at) {
        vhscreen::Group g;
        ++number;
        if (lua_istable(L, at)) {
            g.text = textField(L, at, "text", 40), g.right = textField(L, at, "right", 12), g.open = textField(L, at, "open", 60);
            if (g.text.empty()) g.text = textField(L, at, "name", 40);
            g.id = textField(L, at, "id", 40, g.text);
            lua_getfield(L, at, "on");  // a function, or true: this is the one that is open
            g.chosen = lua_isboolean(L, -1) && lua_toboolean(L, -1);
            lua_pop(L, 1);
            g.chosen = g.chosen || truthField(L, at, "chosen");
            if (rawFunction(L, at, "on")) g.act = number;
        } else {
            g.id = g.text = textAt(L, at, 40);
        }
        out->groups.push_back(std::move(g));
    });
    tableField(L, "basket", [&](int at) {
        vhscreen::Basket& b = out->basket;
        b.there = true, b.pays = rawFunction(L, at, "pay");
        linesField(L, at, &b.lines);
        b.total = moneyField(L, at, "total"), b.why = textField(L, at, "why", 90), b.confirm = textField(L, at, "confirm", 200), b.button = textField(L, at, "button", 24);
    });
    tableField(L, "scene", [&](int at) {
        vhhall::Scene& s = out->scene;
        s.there = true, s.clock = static_cast<int>(std::clamp(numberField(L, at, "clock", 0), 0.f, 1e6f));
        lua_getfield(L, at, "deck");
        if (lua_istable(L, -1)) {
            const int d = lua_gettop(L);
            s.deckW = std::max(1.f, placeField(L, d, "w", 1180.f)), s.deckH = placeField(L, d, "h", 480.f), s.deckTone = deckToneOf(textField(L, d, "tone", 8));
        }
        lua_settop(L, at);
        const int things = static_cast<int>(std::clamp<lua_Integer>(luaL_len(L, at), 0, static_cast<lua_Integer>(vhhall::kThings)));
        s.things.reserve(static_cast<size_t>(things));
        for (int i = 1; i <= things; ++i) {
            lua_geti(L, at, i);
            const int one = lua_gettop(L);
            vhhall::Thing thing;
            if (!lua_istable(L, one) || !sceneThing(L, one, &thing)) refuse(L, "a screen: thing %d of the scene has no kind that is known", i);
            s.things.push_back(std::move(thing));
            lua_settop(L, at);
        }
    });
    tableField(L, "rail", [&](int at) {
        out->rail.there = true, out->rail.title = textField(L, at, "title", 40), out->rail.sub = textField(L, at, "sub", 60), out->rail.sign = textField(L, at, "sign", 16);
        linesField(L, at, &out->rail.lines);
    });
    tableField(L, "person", [&](int at) { out->person = {textField(L, at, "name", 40), textField(L, at, "says", 300)}; });
    tableField(L, "receipt", [&](int at) {
        vhscreen::Receipt& r = out->receipt;
        r.there = true, r.title = textField(L, at, "title", 40), r.total = moneyField(L, at, "total"), r.text = textField(L, at, "text", 160);
        linesField(L, at, &r.lines);
    });
    // The inventory: its places say that it is one.
    tableField(L, "places", [&](int) { out->bag = std::make_shared<vhbag::Page>(), bagPage(L, 1, out->bag.get()); });
    // In place of the items: they stay in the table for a menu that does not know this field.
    tableField(L, "empty", [&](int at) {
        vhscreen::Item it;
        static_cast<vhphone::Item&>(it) = phoneItem(L, at, vhscreen::kEmptyAct, "a screen, \"empty\"");
        it.kind = vhscreen::kEmpty, it.text = textField(L, at, "text", 200), it.sub = textField(L, at, "sub", 200), it.word = textField(L, at, "button", 30);
        if (const std::string icon = textField(L, at, "icon", 16); !icon.empty()) it.sign = vhphone::iconOf(icon);
        out->items.clear(), out->basket = {}, out->items.push_back(std::move(it));
    });
}
struct View {
    const std::string& path;
    vhscreen::Page page;
    Kept table;
};
void pushPath(lua_State* L, void* with) { giveValue(L, static_cast<const View*>(with)->path); }
void takePage(lua_State* L, void* with) {  // what is no table is an empty page, and no error
    View& view = *static_cast<View*>(with);
    if (!lua_istable(L, 1)) return;
    screenParse(L, &view.page);
    view.table = Kept::take(L);
}

// ---- a press -------------------------------------------------------------------------------------------------------------------
struct Press {
    Kept page, fn;
    int did, index, value;
    std::string words;
};
void findPress(lua_State* L, void* with) {  // the function in the table the page was made of, raw
    Press& p = *static_cast<Press*>(with);
    p.page.push(L);
    const auto into = [L](const char* key) {
        lua_pushstring(L, key);
        lua_rawget(L, -2);
        return lua_istable(L, -1);
    };
    const char* name = "on";
    bool there = true;
    if (p.did == vhscreen::D_PAY) there = into("basket"), name = "pay";
    else if (p.did == vhscreen::D_RECEIPT) there = into("receipt");
    else if (p.did == vhscreen::D_ITEM && p.index == vhscreen::kEmptyAct) there = into("empty");
    else {
        there = p.did != vhscreen::D_GROUP || into("groups");
        if (there) lua_rawgeti(L, -1, p.index), there = lua_istable(L, -1);
        if (p.did == vhscreen::D_COUNT) name = "on_count";
        if (p.did == vhscreen::D_MOVE) name = "on_move";
        if (p.did == vhscreen::D_SLIDE) name = "on_slide";
    }
    if (!there) return;
    lua_pushstring(L, name);
    lua_rawget(L, -2);
    if (lua_isfunction(L, -1)) p.fn = Kept::take(L);
}
void pushValue(lua_State* L, void* with) {
    const Press& p = *static_cast<const Press*>(with);
    if (p.did == vhscreen::D_SLIDE) giveValue(L, static_cast<double>(p.value) / 1000.0);  // a share of its length
    else giveValue(L, p.value);
}
void takeWords(lua_State* L, void* with) {  // false, "why": the player is told
    if (lua_isboolean(L, 1) && !lua_toboolean(L, 1)) static_cast<Press*>(with)->words = textAt(L, 2, 160);
}
void pushWhy(lua_State* L, void* with) { giveValue(L, vhscreen::whyWord(*static_cast<const int*>(with))); }

// ---- the functions ----------------------------------------------------------------------------------------------------------------
int vhGameScreens(lua_State* L) {
    std::vector<std::string> names;
    if (!gameFor(L).gameScreens(&names)) return giveNil(L);
    return giveTexts(L, names);
}
int vhScreen(lua_State* L) {
    tableArg(L, 1);
    ModState& m = stateOf(L);
    const std::string id = textField(L, 1, "id", kScreenId);
    if (id.empty()) return refuse(L, "it needs an id");
    vhscreen::Def d;
    d.key = m.mod.folder + ":" + id, d.name = textField(L, 1, "name", 40, id), d.place = textField(L, 1, "place", 40), d.over = textField(L, 1, "over", 20);
    const std::string look = textField(L, 1, "look", 20, "shelf");
    d.look = vhscreen::lookOf(look);
    if (d.look < 0) return refuse(L, "look is \"shelf\", \"case\", \"mirror\", \"machine\", \"counter\", \"hall\" or \"bag\", not \"%s\"", look.c_str());
    const std::string window = textField(L, 1, "window", 20);
    d.question = truthField(L, 1, "question"), d.anytime = truthField(L, 1, "anytime");
    d.window = vhscreen::windowOf(window);
    if (d.window < 0) return refuse(L, "window is \"card\", \"strip\" or \"full\", not \"%s\"", window.c_str());
    if (!d.over.empty() && !vhstate::mayLieOver(d.over)) return refuse(L, "over is \"shop_menu\", \"atm\" or one of the game's screens without a name (\"0x04802F75\"), not \"%s\"", d.over.c_str());
    d.icon = vhphone::iconOf(textField(L, 1, "icon", 16, "bag"));
    d.colour = static_cast<uint32_t>(std::clamp(numberField(L, 1, "colour", static_cast<float>(d.colour)), 0.f, 16777215.f));
    Kept view = functionField(L, 1, "view"), onClose = functionField(L, 1, "on_close");
    if (!view) return refuse(L, "view has to be a function");
    Kept act = d.look == vhscreen::BAG ? functionField(L, 1, "act") : Kept{};
    if (d.look == vhscreen::BAG && !act) return refuse(L, "the look \"bag\" needs act, a function");
    d.hidden = d.look == vhscreen::BAG && truthField(L, 1, "hidden");
    Game& game = gameFor(L);
    if (!screenOf(m, d.key) && m.screens.size() >= kScreensMost) return refuse(L, "at most %d for one mod", static_cast<int>(kScreensMost));
    Host* const host = &m.host;
    const std::string key = d.key;
    d.fill = [host, key](const std::string& path, vhscreen::Page& out) { return host->screenFill(key, path, out); };
    d.press = [host, key](int did, int index, int value) { return host->screenPress(key, did, index, value); };
    if (act) d.act = [host, key](const vhbag::Did& did) { return host->screenAct(key, did); };
    d.closed = [host, key](int why) { host->screenClosed(key, why); };
    if (!game.screenAdd(std::move(d)) && !purse(L)) return giveNil(L);
    if (ScreenOfMod* const old = screenOf(m, key)) old->view = std::move(view), old->onClose = std::move(onClose), old->act = std::move(act), old->page = {};
    else m.screens.push_back({key, std::move(view), std::move(onClose), {}, std::move(act)});
    return giveValue(L, id), 1;
}
int vhScreenOpen(lua_State* L) {
    const std::string key = screenKey(L), path = cutText(textOr(L, 2, ""), 60);
    Game& game = gameFor(L);
    std::string why = "there is no such screen";
    bool good = screenOf(stateOf(L), key) != nullptr;
    if (Tap* const tap = good ? purse(L) : nullptr) {  // under test it always opens. The menu shows it for the pictures, when it can
        auto& now = tap->screen;
        auto& ends = stateOf(L).host.inside().screenEnds;
        ends.erase(std::remove_if(ends.begin(), ends.end(), [&key](const auto& end) { return end.first == key && end.second == vhscreen::CLOSED; }), ends.end());  // as in the menu
        if (!now.key.empty() && now.key != key && !now.real) ends.emplace_back(now.key, vhscreen::CLOSED);
        const bool real = game.screenOpen(key, path, true, &why);
        now.key = key, now.path = now.looked = path, now.real = real, now.fresh = !real;
        tap->line("screen", key.substr(key.find(':') + 1) + " /" + path + (real ? "" : ", not shown: " + why));
    } else if (good) {
        good = game.screenOpen(key, path, false, &why);
    }
    lua_pushboolean(L, good);
    return good ? 1 : (giveValue(L, why), 2);
}
int vhScreenClose(lua_State* L) {
    const std::string key = screenKey(L);
    Game& game = gameFor(L);
    Tap* const tap = purse(L);
    if (tap && tap->screen.key == key && !tap->screen.real) stateOf(L).host.inside().screenEnds.emplace_back(key, vhscreen::CLOSED), tap->screen.key.clear();
    else if (screenOf(stateOf(L), key)) game.screenClose(key);
    return 0;
}
int vhScreenRefresh(lua_State* L) {
    const std::string key = screenKey(L);
    Game& game = gameFor(L);
    if (screenOf(stateOf(L), key)) game.screenRefresh(key);
    return 0;
}

const ApiEntry entries[] = {
    {"game_screens", vhGameScreens, nullptr, "", "list of texts or nil"},
    {"screen", vhScreen, nullptr, "{id, name, look, window, question, place, over, icon, colour, view, on_close, act, hidden}", "text or nil"},
    {"screen_open", vhScreenOpen, nullptr, "key, [path]", "bool, why"},
    {"screen_close", vhScreenClose, nullptr, "key", "nothing"},
    {"screen_refresh", vhScreenRefresh, nullptr, "key", "nothing"},
};
}  // namespace

ApiChapter screensApi() { return {"Screens", entries, std::size(entries)}; }

// ---- T.screen, T.screen_close: only for the mod under test ----------------------------------------------------------------------------
int testScreen(lua_State* L) {
    Tap& t = stateOf(L).host.tap;
    if (lua_isnoneornil(L, 1)) {
        if (t.screen.key.empty()) return giveNil(L);
        return giveValue(L, t.screen.key.substr(t.screen.key.find(':') + 1)), giveValue(L, t.screen.path), 2;
    }
    const std::string want = textArg(L, 1), path = textOr(L, 2, "");
    const ModState& m = stateOf(L);
    for (const ScreenOfMod& s : m.screens) {
        const std::string id = s.key.substr(s.key.find(':') + 1);  // a part of Better Life has its own name in front
        if (id != want && !(id.size() > want.size() + 1 && id.compare(id.size() - want.size() - 1, std::string::npos, "." + want) == 0)) continue;
        const Kept view = s.view;
        if (t.screen.key == s.key) stateOf(L).host.tap.screen.looked = path;
        lua_settop(L, 0);
        view.push(L), giveValue(L, path);
        lua_call(L, 1, 1);
        if (!lua_istable(L, 1)) return 1;
        vhscreen::Page page;
        screenParse(L, &page);  // what the menu would refuse is an error here, too
        return lua_settop(L, 1), 1;
    }
    return refuse(L, "no screen \"%s\"", want.c_str());
}
// A test turns the pages of a screen without the menu. Before a picture the menu follows it: on 2026-12-25 blackjack and roulette of the
// casino were both the first page.
int testScreenTurn(lua_State* L) {
    auto& now = stateOf(L).host.tap.screen;
    std::string why;
    const bool turns = !now.key.empty() && now.real && now.looked != now.path && gameFor(L).screenOpen(std::string(now.key), now.looked, true, &why);
    if (turns) now.path = now.looked;
    return lua_pushboolean(L, turns), 1;
}
int testScreenClose(lua_State* L) {
    Host& host = stateOf(L).host;
    const std::string word = textArg(L, 1), key = host.tap.screen.key;
    int why = vhscreen::CLOSED;
    while (why < vhscreen::OFF && word != vhscreen::whyWord(why)) ++why;
    if (word != vhscreen::whyWord(why)) return refuse(L, "\"%s\" is no reason", word.c_str());
    if (key.empty()) return refuse(L, "no screen is open");
    if (host.tap.screen.real && why == vhscreen::CLOSED) return gameFor(L).screenClose(key), 0;
    if (host.tap.screen.real) gameFor(L).screenEnd(key);  // the mod hears the other reason from here
    return host.inside().screenEnds.emplace_back(key, why), 0;
}

// ---- called by the menu -----------------------------------------------------------------------------------------------------------
// The key is copied first: the function of the menu that called us may be gone when the mod gives the screen again.
bool Host::screenFill(const std::string& ofScreen, const std::string& path, vhscreen::Page& out) {
    const std::string key = ofScreen;
    bool good = false;
    hosted(*this, [&] {
        ModState* const m = ownerOf(*in_, key);
        if (!m) return;
        View view{path, {}, {}};
        const Kept fn = screenOf(*m, key)->view;
        if (!enter(*m, fn, 1, pushPath, takePage, &view) || !runs(m->mod)) return;
        ScreenOfMod* const screen = screenOf(*m, key);
        if (!screen) return;
        screen->page = view.table;
        if (!view.table) return;
        out = std::move(view.page), good = true;
    });
    return good;
}
std::string Host::screenPress(const std::string& ofScreen, int did, int index, int value) {
    const std::string key = ofScreen;
    std::string words;
    hosted(*this, [&] {
        ModState* const m = ownerOf(*in_, key);
        if (!m) return;
        Press press{screenOf(*m, key)->page, {}, did, index, value, {}};
        if (!press.page) return;
        std::string why;
        if (!guarded(*m, findPress, &press, &why)) return turnOff(*m, why);
        if (!press.fn) return;
        const PlayerActs acts(in_->game);
        if (enter(*m, press.fn, 2, pushValue, takeWords, &press)) words = press.words;
    });
    return words;
}
vhbag::Answer Host::screenAct(const std::string& ofScreen, const vhbag::Did& did) {
    const std::string key = ofScreen;
    vhbag::Answer answer;
    hosted(*this, [&] {
        ModState* const m = ownerOf(*in_, key);
        if (!m) return;
        const Kept fn = screenOf(*m, key)->act;
        const PlayerActs acts(in_->game);
        if (fn) bagAsks(*m, fn, did, &answer);
    });
    return answer;
}
void Host::screenClosed(const std::string& ofScreen, int why) {
    const std::string key = ofScreen;
    if (tap.screen.key == key) tap.screen.key.clear(), tap.screen.real = false;
    hosted(*this, [&] {
        ModState* const m = ownerOf(*in_, key);
        if (!m) return;
        ScreenOfMod* const screen = screenOf(*m, key);
        screen->page = {};
        const Kept fn = screen->onClose;
        if (fn) enter(*m, fn, 0, pushWhy, nullptr, &why);
    });
}

}  // namespace lh
