// Notes, jobs, questions, the phone, hints, guides, meters, the dark layer (SPEC 1.3, 1.8, 1.9).
//
// What the menu keeps of a mod here are its functions std::function: they hold the host and a token or the key of an app, never the
// mod itself, and ask the host again when they are called (SPEC 5.2).
#include "inside.h"

#include "../mod_meters.h"

#include <climits>
#include <cmath>

namespace lh {

// ---- the fields of a table ----------------------------------------------------------------------------------------------------
// A text, cut to its length and never inside a character. A number counts as its text; what is something else, missing or empty
// gives `otherwise`.
std::string textField(lua_State* L, int t, const char* key, size_t most, const std::string& otherwise) {
    lua_getfield(L, t, key);
    size_t length = 0;
    const char* text = lua_isstring(L, -1) ? lua_tolstring(L, -1, &length) : nullptr;
    std::string out = cutText(length ? std::string(text, length) : otherwise, most);
    lua_pop(L, 1);
    return out;
}
// The field `kind`: `usual` only when it is left out. An empty text is a kind that nobody knows, and the caller refuses it (SPEC 1.3, 1.8).
std::string kindField(lua_State* L, int t, const char* usual) {
    lua_getfield(L, t, "kind");
    size_t length = 0;
    const char* text = lua_isstring(L, -1) ? lua_tolstring(L, -1, &length) : nullptr;
    const std::string kind = text ? cutText(std::string(text, length), 20) : usual;
    lua_pop(L, 1);
    return kind;
}
float numberField(lua_State* L, int t, const char* key, float otherwise) {  // what is not finite counts as missing
    lua_getfield(L, t, key);
    const float number = lua_isnumber(L, -1) ? static_cast<float>(lua_tonumber(L, -1)) : otherwise;
    lua_pop(L, 1);
    return std::isfinite(number) ? number : otherwise;
}
bool truthField(lua_State* L, int t, const char* key) {
    lua_getfield(L, t, key);
    const bool truth = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return truth;
}
Kept functionField(lua_State* L, int t, const char* key) {  // empty when there is none
    lua_getfield(L, t, key);
    if (lua_isfunction(L, -1)) return gameFor(L), Kept::take(L);  // of a mod that is off, and may be closing its Lua, nothing is kept
    lua_pop(L, 1);
    return {};
}
void tableArg(lua_State* L, int i) {
    if (!lua_istable(L, i)) badArg(L, i, "a table");
}

namespace {

Entity entityField(lua_State* L, int t, const char* key) {
    lua_getfield(L, t, key);
    if (!lua_isnil(L, -1) && !lua_isuserdata(L, -1)) refuse(L, "%s is an entity or nil, not a %s", key, luaL_typename(L, -1));
    const Entity e = entityArg(L, -1);
    lua_pop(L, 1);
    return e;
}
bool vectorField(lua_State* L, int t, const char* key, Vector3* out) {  // false: there is no table
    lua_getfield(L, t, key);
    const bool there = lua_istable(L, -1);
    if (there) *out = vectorArg(L, -1);
    lua_pop(L, 1);
    return there;
}

// ---- notes and jobs -----------------------------------------------------------------------------------------------------------
int vhNote(lua_State* L) {
    vhnote::Note n;
    if (lua_istable(L, 1)) {
        struct Kind { const char* name; vhnote::Kind kind; bool error; };
        static const Kind kinds[] = {{"info", vhnote::INFO, false}, {"alarm", vhnote::ALARM, false}, {"error", vhnote::ALARM, true}, {"receipt", vhnote::RECEIPT, false}};
        const std::string wanted = kindField(L, 1, "info");
        const Kind* const kind = std::find_if(std::begin(kinds), std::end(kinds), [&wanted](const Kind& k) { return wanted == k.name; });
        if (kind == std::end(kinds)) return refuse(L, "kind is \"info\", \"alarm\", \"error\" or \"receipt\", not \"%s\"", wanted.c_str());
        n.kind = kind->kind, n.error = kind->error;
        n.title = textField(L, 1, "title", 60), n.text = textField(L, 1, "text", 300), n.amount = textField(L, 1, "amount", 16);
        n.seconds = std::clamp(numberField(L, 1, "seconds", 0.f), 0.f, 30.f);
        n.background = truthField(L, 1, "background");  // nothing the player has to see now: at "Normal" it is only read in the list of past notes
    } else {
        size_t length = 0;
        const char* text = lua_tolstring(L, 1, &length);
        if (!text) return badArg(L, 1, "a text or a table");
        n.text = cutText(std::string(text, length), 300);
    }
    if (n.text.empty()) return refuse(L, "it needs a text");
    n.from = modIn(L).folder;
    Game& game = gameFor(L);
    if (Tap* tap = purse(L)) {  // a test reads every note, whether the screen shows it or the list keeps it
        const std::string all = (n.title.empty() ? "" : n.title + ": ") + n.text + (n.amount.empty() ? "" : " " + n.amount);
        tap->told.push_back(all), tap->line("note", all);
    }
    return lua_pushboolean(L, game.phoneTold(n.from, n) || game.note(n)), 1;
}

// vh.task_line(id, {left, mid, right, progress, warn}): the job at the top of the screen. It is told again every frame or at least
// twice a second: a second after the last time it goes by itself. vh.task_line(id): at once.
constexpr uint64_t kLineStands = 1000;
int vhTaskLine(lua_State* L) {
    ModState& m = stateOf(L);
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    const std::string id(text, length);
    const bool away = lua_isnoneornil(L, 2);
    if (!away && !lua_istable(L, 2)) return badArg(L, 2, "a table or nil");
    vhnote::TaskLine line;
    line.key = m.mod.folder + ":" + id;
    if (!away) {
        line.left = textField(L, 2, "left", 90), line.mid = textField(L, 2, "mid", 60), line.right = textField(L, 2, "right", 40);
        const float progress = numberField(L, 2, "progress", -1.f);
        line.progress = progress < 0.f ? -1.f : std::min(1.f, progress);
        line.warn = truthField(L, 2, "warn");
    }
    Game& game = gameFor(L);
    Tap* const tap = purse(L);
    const auto mine = [&] { return std::find_if(m.tasks.begin(), m.tasks.end(), [&line](const TaskOfMod& t) { return t.key == line.key; }); };
    auto it = mine();
    if (away) {
        if (tap) tap->tasks.erase(id);
        if (it != m.tasks.end()) m.tasks.erase(it), game.taskEnd(line.key);
        return 0;
    }
    const uint64_t now = game.ticks();
    if (it == m.tasks.end()) {
        if (m.tasks.size() >= kTasksMost) {  // names whose line went by itself are free again (10-14)
            const auto old = std::stable_partition(m.tasks.begin(), m.tasks.end(), [now](const TaskOfMod& t) { return now < t.told + kLineStands; });
            for (auto gone = old; gone != m.tasks.end(); ++gone) game.taskEnd(gone->key);
            m.tasks.erase(old, m.tasks.end());
        }
        if (m.tasks.size() >= kTasksMost) return refuse(L, "at most %d names at a time for one mod", static_cast<int>(kTasksMost));
        m.tasks.push_back({line.key, now});
        it = m.tasks.end() - 1;
    }
    it->told = now;
    if (tap) tap->tasks[id] = {line.left, line.mid, line.right, line.progress, line.warn, tap->now};
    game.taskLine(line);
    return 0;
}

// ---- prompts and questions ----------------------------------------------------------------------------------------------------
int tapPanel(Tap& t, Tap::Panel p) {  // a panel of the mod under test: written down, not shown
    p.id = 900000 + static_cast<int>(p.token % 90000);
    std::string all = (p.name.empty() ? "" : p.name + ": ") + p.text;
    for (const auto& f : p.ask.facts) all += "; " + f.name + ": " + f.value;
    t.told.push_back(all);
    for (const auto& o : p.options) all += " [" + o.id + ": " + o.text + (o.right.empty() ? "" : " " + o.right) + (o.why.empty() ? "" : ", not now: " + o.why) + "]";
    t.line(p.kind, all);
    return t.panels.push_back(std::move(p)), t.panels.back().id;
}
int keepPanel(lua_State* L, uint32_t token, int id, Kept fn, bool prompt) {  // id 0: the menu does not take it now
    if (!id) return giveNil(L);
    stateOf(L).panels.push_back({token, id, std::move(fn), prompt});
    return lua_pushinteger(L, id), 1;
}
int vhPrompt(lua_State* L) {
    tableArg(L, 1);
    ModState& m = stateOf(L);
    vhnote::Prompt p;
    p.text = textField(L, 1, "text", 60), p.right = textField(L, 1, "price", 24);
    if (p.text.empty()) return refuse(L, "it needs a text");
    Vector3 at{};
    const bool fixed = vectorField(L, 1, "at", &at);
    const Entity on = entityField(L, 1, "entity");
    const float radius = numberField(L, 1, "radius", 2.5f);
    Kept use = functionField(L, 1, "on_use");
    if (!use) return refuse(L, "on_use has to be a function");
    Game& game = gameFor(L);
    const auto open = std::count_if(m.panels.begin(), m.panels.end(), [](const OpenPanel& one) { return one.prompt; });
    if (static_cast<size_t>(open) >= kPromptsMost) return refuse(L, "at most %d at a time for one mod", static_cast<int>(kPromptsMost));
    Host* const host = &m.host;
    const uint32_t token = host->panelToken();
    if (Tap* tap = purse(L)) return keepPanel(L, token, tapPanel(*tap, {"prompt", "", p.text, {{"use", p.text, p.right, "", false}}, token, 0, {}, p, {at, fixed, on, radius}}), std::move(use), true);
    p.use = [host, token] { host->panelDone(token, "use", ""); };
    return keepPanel(L, token, game.prompt(std::move(p), fixed ? &at : nullptr, on, radius), std::move(use), true);
}

// The answers of a question: texts, or tables {id, text, right, why, danger}. Without an id it is the number as a text.
void optionsField(lua_State* L, std::vector<vhnote::Option>* out, int most) {
    lua_getfield(L, 1, "options");
    if (lua_istable(L, -1)) {
        const int list = lua_gettop(L);
        const lua_Integer count = luaL_len(L, list);
        if (count > most) refuse(L, "at most %d options", most);
        for (lua_Integer i = 1; i <= count; ++i) {
            vhnote::Option o;
            o.id = std::to_string(i);
            lua_geti(L, list, i);
            const int one = lua_gettop(L);
            if (lua_istable(L, one)) {
                o.id = textField(L, one, "id", 40, o.id), o.text = textField(L, one, "text", 70), o.right = textField(L, one, "right", 24);
                o.why = textField(L, one, "why", 80), o.danger = truthField(L, one, "danger");
            } else {
                size_t length = 0;
                if (const char* text = lua_tolstring(L, one, &length)) o.text = cutText(std::string(text, length), 70);
            }
            lua_pop(L, 1);
            if (o.text.empty()) refuse(L, "option %d has no text", static_cast<int>(i));
            out->push_back(std::move(o));
        }
    }
    lua_pop(L, 1);
}
// What a decision is about: {{"Price", "$420"}, ...}, a name and a value in each line.
void factsField(lua_State* L, std::vector<vhnote::Fact>* out) {
    lua_getfield(L, 1, "facts");
    if (lua_istable(L, -1)) {
        const int list = lua_gettop(L);
        const lua_Integer count = luaL_len(L, list);
        if (count > static_cast<lua_Integer>(kFactsMost)) refuse(L, "at most %d facts", static_cast<int>(kFactsMost));
        for (lua_Integer i = 1; i <= count; ++i) {
            lua_geti(L, list, i);
            const int one = lua_gettop(L);
            if (!lua_istable(L, one)) refuse(L, "fact %d has to be a table {name, value}", static_cast<int>(i));
            std::string part[2];
            for (int side = 0; side < 2; ++side) {
                size_t length = 0;
                lua_geti(L, one, side + 1);
                if (const char* text = lua_tolstring(L, -1, &length)) part[side] = cutText(std::string(text, length), 48);
                lua_pop(L, 1);
            }
            if (part[0].empty()) refuse(L, "fact %d has no name", static_cast<int>(i));
            out->push_back({std::move(part[0]), std::move(part[1])});
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
}
int askPanel(lua_State* L, vhnote::AskKind kind) {
    tableArg(L, 1);
    ModState& m = stateOf(L);
    const bool decide = kind == vhnote::DECIDE, call = kind == vhnote::CALL;
    vhnote::Ask a;
    a.kind = kind;
    a.name = textField(L, 1, decide ? "title" : "name", 40), a.text = textField(L, 1, "text", 260);
    if (a.name.empty() && a.text.empty()) return refuse(L, "a question needs a text");
    a.side = textField(L, 1, "side", 24), a.note = textField(L, 1, "note", 160);
    a.seconds = std::clamp(numberField(L, 1, "seconds", 0.f), 0.f, 120.f);
    a.yes = textField(L, 1, decide ? "confirm" : "yes", 30, decide ? "Confirm" : "Yes");
    a.no = textField(L, 1, decide ? "cancel" : "no", 30, decide ? "Leave" : "Not now");
    const float level = numberField(L, 1, "level", 0.f);  // 1 to 5: how somebody feels about you
    if (level >= 1.f) a.level = static_cast<int>(std::min(level, 5.f)) - 1;
    if (!call) optionsField(L, &a.options, decide ? 6 : 9);
    if (!call && !decide) a.game = truthField(L, 1, "game");  // the game's own two answers below
    if (decide) factsField(L, &a.facts);
    const Entity ped = entityField(L, 1, "ped");
    const bool urgent = truthField(L, 1, "urgent");
    Kept fn = functionField(L, 1, "on_answer");
    Game& game = gameFor(L);
    Host* const host = &m.host;
    const uint32_t token = host->panelToken();
    if (Tap* tap = purse(L)) {
        const vhnote::Ask own = a;
        if (call) a.options = {{"yes", a.yes, "", "", false}, {"no", a.no, "", "", false}};
        else if (decide && a.options.empty()) a.options = {{"yes", a.yes, "", "", false}};
        return keepPanel(L, token, tapPanel(*tap, {decide ? "decide" : call ? "call" : "talk", a.name, a.text, a.options, token, 0, own, {}, {{}, false, ped, 0.f}}), std::move(fn), false);
    }
    a.answer = [host, token](const std::string& id, const std::string& why) { host->panelDone(token, id, why); };
    return keepPanel(L, token, urgent ? game.askNow(std::move(a), ped) : game.ask(std::move(a), ped), std::move(fn), false);
}
// vh.phone_call{name, icon, text, options, seconds, on_answer}: somebody on the line, on the glass of the phone. Only while the apps are
// open; else nil, and the mod asks as it did before there was this (2026-12-26).
int vhPhoneCall(lua_State* L) {
    tableArg(L, 1);
    ModState& m = stateOf(L);
    vhnote::Ask a;
    a.kind = vhnote::CALL;
    a.name = textField(L, 1, "name", 40), a.text = textField(L, 1, "text", 260);
    if (a.name.empty()) return refuse(L, "it needs a name");
    a.seconds = std::clamp(numberField(L, 1, "seconds", 0.f), 0.f, 120.f);
    const int icon = vhphone::iconOf(textField(L, 1, "icon", 16, "call"));
    optionsField(L, &a.options, 4);
    if (a.options.empty()) return refuse(L, "it needs options");
    Kept fn = functionField(L, 1, "on_answer");
    Game& game = gameFor(L);
    Host* const host = &m.host;
    const uint32_t token = host->panelToken();
    if (Tap* tap = purse(L)) {
        if (!tap->inPhone) return giveNil(L);
        return keepPanel(L, token, tapPanel(*tap, {"phone_call", a.name, a.text, a.options, token, 0, a, {}, {{}, false, {}, 0.f}}), std::move(fn), false);
    }
    a.answer = [host, token](const std::string& id, const std::string& why) { host->panelDone(token, id, why); };
    return keepPanel(L, token, game.phoneCall(std::move(a), icon), std::move(fn), false);
}
int vhTalk(lua_State* L) { return askPanel(L, vhnote::TALK); }      // beside the person
int vhCall(lua_State* L) { return askPanel(L, vhnote::CALL); }      // a yes or no while the game goes on
int vhDecide(lua_State* L) { return askPanel(L, vhnote::DECIDE); }  // choose, then confirm
int vhNoteClose(lua_State* L) {  // its function is not called
    gameFor(L);
    if (lua_isnoneornil(L, 1)) return 0;
    const lua_Integer id = intArg(L, 1);
    if (id > 0 && id <= INT_MAX) closePanel(stateOf(L), static_cast<int>(id));
    return 0;
}
int vhNoteKeys(lua_State* L) {  // the names of the keys for yes, no and use
    Game& game = gameFor(L);
    for (int i = 0; i < 3; ++i) giveValue(L, game.panelKey(i));
    return 3;
}

// ---- hints, guides, meters, the dark layer ------------------------------------------------------------------------------------
std::string hintText(lua_State* L, int i) {  // the game's box refuses what is too long: it is not cut in silence
    size_t length = 0;
    const char* text = textArg(L, i, &length);
    if (!length || length > 255) badArg(L, i, "a text of 1 to 255 bytes");
    return std::string(text, length);
}
float hintSeconds(lua_State* L, int i, double otherwise) {
    const double seconds = numOr(L, i, otherwise);
    if (!(seconds > 0.0 && seconds <= 60.0)) badArg(L, i, "seconds above 0, up to 60");
    return static_cast<float>(seconds);
}
int giveHint(lua_State* L, int id, const std::string& text) {  // 0: the text came as a message, there is nothing to take away
    if (Tap* tap = purse(L)) tap->told.push_back(text), tap->line("hint", text);
    return id ? (lua_pushinteger(L, id), 1) : giveNil(L);
}
int vhHudHint(lua_State* L) {
    const std::string body = hintText(L, 1), title = lua_isnoneornil(L, 2) ? std::string() : hintText(L, 2);
    const float seconds = hintSeconds(L, 3, 8.0);
    return giveHint(L, gameFor(L).hudHint(title, body, seconds), title.empty() ? body : title + ": " + body);
}
int hudNotice(lua_State* L, int kind, double seconds) {
    const std::string text = hintText(L, 1);
    const float time = hintSeconds(L, 2, seconds);
    return giveHint(L, gameFor(L).hudNotice(kind, text, time), text);
}
int vhHudTip(lua_State* L) { return hudNotice(L, 4, 7.5); }
int vhHudToast(lua_State* L) { return hudNotice(L, 11, 5.0); }
int vhHudClear(lua_State* L) {
    const lua_Integer id = intArg(L, 1);
    Game& game = gameFor(L);
    if (id > 0 && id <= INT_MAX) game.hudClear(static_cast<int>(id));
    return 0;
}

// vh.guide([steps [, title]]): the steps of the table, or the mod's guide.txt. A title that is given counts, then the one of the file,
// then the mod's name.
int vhGuide(lua_State* L) {
    Mod& m = modIn(L);
    const bool titled = !lua_isnoneornil(L, 2);
    std::string title = textOr(L, 2, m.name.c_str());
    std::vector<std::string> steps;
    if (lua_istable(L, 1)) {
        const lua_Integer count = std::min<lua_Integer>(luaL_len(L, 1), static_cast<lua_Integer>(vhmods::kGuideStepsMost));
        for (lua_Integer i = 1; i <= count; ++i) {
            size_t length = 0;
            lua_geti(L, 1, i);
            if (const char* text = lua_tolstring(L, -1, &length)) steps.emplace_back(text, length);
            lua_pop(L, 1);
        }
    } else {
        std::string text;
        if (readWhole(m.dir + L"\\guide.txt", &text) == Reading::done) vhmods::guideSteps(text, titled ? nullptr : &title, &steps);
    }
    Game& game = gameFor(L);
    return lua_pushboolean(L, !steps.empty() && game.guide(m.folder, title, steps)), 1;
}

int vhMeter(lua_State* L) {  // vh.meter(id, label, value [, icon]); vh.meter(id) takes it away
    gameFor(L);  // a bar of a mod that is off would stay for ever
    const std::string& folder = modIn(L).folder;
    const std::string id = textArg(L, 1);
    if (id.empty() || id.size() > 23) return badArg(L, 1, "an id of 1 to 23 bytes");
    if (lua_isnoneornil(L, 2)) return vhmeter::remove(folder, id), lua_pushboolean(L, 1), 1;
    const std::string label = textArg(L, 2);
    if (label.empty() || label.size() > 23) return badArg(L, 2, "a label of 1 to 23 bytes");
    const double value = numArg(L, 3);
    if (!(value >= 0.0 && value <= 1.0)) return badArg(L, 3, "a value from 0 to 1");
    static const char* const icons[] = {"none", "food", "drink", "sleep"};  // in the order of vhmeter::Icon
    const std::string wanted = textOr(L, 4, "none");
    const auto icon = std::find(std::begin(icons), std::end(icons), wanted);
    if (icon == std::end(icons)) return badArg(L, 4, "\"none\", \"food\", \"drink\" or \"sleep\"");
    return lua_pushboolean(L, vhmeter::set(folder, id, label, static_cast<float>(value), static_cast<int>(icon - icons))), 1;
}

int vhDim(lua_State* L) {  // vh.dim(alpha [, ms [, caption]])
    const double wanted = numArg(L, 1);
    const float alpha = wanted > 0.0 ? static_cast<float>(std::min(wanted, 1.0)) : 0.f;  // what is no number counts as 0 (10-15)
    const uint32_t ms = static_cast<uint32_t>(std::clamp<lua_Integer>(intOr(L, 2, 500), 0, 10000));
    const std::string caption = cutText(textOr(L, 3, ""), 120);
    Game& game = gameFor(L);
    stateOf(L).dimmed = alpha > 0.f;
    return game.dim(alpha, ms, caption), 0;
}

// ---- apps on the phone --------------------------------------------------------------------------------------------------------
constexpr size_t kAppId = 40, kPageItems = 80, kChartPoints = 60, kCardFields = 8;
std::string appKey(lua_State* L) {  // of argument 1; cut as vh.phone_app does it, so that a long id is the same one everywhere
    size_t length = 0;
    const char* text = textArg(L, 1, &length);
    return modIn(L).folder + ":" + cutText(std::string(text, length), kAppId);
}
PhoneAppOfMod* appOf(ModState& m, const std::string& key) {
    const auto it = std::find_if(m.phone.begin(), m.phone.end(), [&key](const PhoneAppOfMod& p) { return p.key == key; });
    return it == m.phone.end() ? nullptr : &*it;
}
int vhPhoneApp(lua_State* L) {
    tableArg(L, 1);
    ModState& m = stateOf(L);
    const std::string id = textField(L, 1, "id", kAppId);
    if (id.empty()) return refuse(L, "it needs an id");
    vhphone::App a;
    a.key = m.mod.folder + ":" + id, a.name = textField(L, 1, "name", 24, id);
    a.icon = vhphone::iconOf(textField(L, 1, "icon", 16));
    a.colour = static_cast<uint32_t>(std::clamp(numberField(L, 1, "colour", static_cast<float>(vhslate::kMintDim)), 0.f, 16777215.f));
    Kept view = functionField(L, 1, "view");
    if (!view) return refuse(L, "view has to be a function");
    Game& game = gameFor(L);
    PhoneAppOfMod* const old = appOf(m, a.key);
    if (!old && m.phone.size() >= kPhoneAppsMost) return refuse(L, "at most %d for one mod", static_cast<int>(kPhoneAppsMost));
    Host* const host = &m.host;
    const std::string key = a.key;
    a.fill = [host, key](const std::string& path, vhphone::Page& out) { return host->phoneFill(key, path, out); };
    a.press = [host, key](int act, int dir) { host->phonePress(key, act, dir); };
    a.type = [host, key](int act, const std::string& text) { host->phoneType(key, act, text); };
    if (!game.phoneApp(std::move(a))) return lua_pushboolean(L, 0), 1;  // the phone has no room; an old one of this id stays
    if (old) old->view = std::move(view), old->page = {};               // the page that shows belongs to the old one
    else m.phone.push_back({key, std::move(view), {}});
    return lua_pushboolean(L, 1), 1;
}
int vhPhoneRemove(lua_State* L) {
    const std::string key = appKey(L);
    Game& game = gameFor(L);
    ModState& m = stateOf(L);
    if (const PhoneAppOfMod* app = appOf(m, key)) m.phone.erase(m.phone.begin() + (app - m.phone.data())), game.phoneRemove(key);
    return 0;
}
int vhPhoneBadge(lua_State* L) {
    const std::string key = appKey(L);
    const int number = static_cast<int>(std::clamp<lua_Integer>(intArg(L, 2), 0, 99));
    return gameFor(L).phoneBadge(key, number), 0;
}
int vhPhoneOpen(lua_State* L) {
    const std::string key = appKey(L), path = textOr(L, 2, "");
    Game& game = gameFor(L);
    return lua_pushboolean(L, appOf(stateOf(L), key) && game.phoneOpen(key, path)), 1;
}

}  // namespace
std::string pictureField(lua_State* L, int t) {  // the key of a model or the hash of a thing as a number, or a name
    lua_getfield(L, t, "picture");
    std::string out;
    if (lua_type(L, -1) == LUA_TNUMBER) {
        int whole = 0;
        const auto key = static_cast<unsigned long long>(lua_tointegerx(L, -1, &whole));
        char b[24];
        std::snprintf(b, sizeof b, key >> 32 ? "0x%016llX" : "0x%08llX", key);
        if (whole && key) out = b;
        lua_pop(L, 1);
        return out;
    }
    lua_pop(L, 1);
    return textField(L, t, "picture", 60);
}
vhphone::Item phoneItem(lua_State* L, int t, int number, const char* where) {
    static const char* const kinds[] = {"row", "head", "section", "text", "button", "step", "bar", "chart", "card", "photo", "input", "switch", "choice", "notice"};  // as vhphone::Item::Kind
    static const std::pair<const char*, vhnote::Tone> tones[] = {{"good", vhnote::T_GOOD}, {"warn", vhnote::T_WARN}, {"bad", vhnote::T_BAD}, {"quiet", vhnote::T_QUIET}};
    vhphone::Item it;
    const std::string wanted = kindField(L, t, "row");
    const auto kind = std::find(std::begin(kinds), std::end(kinds), wanted);
    if (kind == std::end(kinds)) refuse(L, "%s: item %d has the kind \"%s\", which there is not", where, number, wanted.c_str());
    it.kind = static_cast<int>(kind - kinds);
    const std::string tone = textField(L, t, "tone", 8);
    for (const auto& one : tones)
        if (tone == one.first) it.tone = one.second;
    it.text = textField(L, t, "text", it.kind == vhphone::Item::TEXT ? 600 : it.kind == vhphone::Item::NOTICE ? 200 : 70);
    it.sub = textField(L, t, "sub", 90), it.right = textField(L, t, "right", 40), it.why = textField(L, t, "why", 80);
    it.open = textField(L, t, "open", 60), it.confirm = textField(L, t, "confirm", 200);
    it.danger = truthField(L, t, "danger");
    it.half = truthField(L, t, "half"), it.top = truthField(L, t, "top"), it.paper = truthField(L, t, "paper"), it.search = truthField(L, t, "search");
    if (it.kind == vhphone::Item::CHOICE) it.chosen = static_cast<int>(std::clamp(numberField(L, t, "chosen", 0.f), 0.f, static_cast<float>(kCardFields)));
    if (it.kind == vhphone::Item::SWITCH) it.value = truthField(L, t, "is") ? 1.f : 0.f;
    it.picture = pictureField(L, t), it.face = truthField(L, t, "face");
    if (it.face) {  // true: a sign; "lucia" or "jason": their picture when there is one (vh.face_picture)
        lua_getfield(L, t, "face");
        if (lua_type(L, -1) == LUA_TSTRING) it.whose = lua_tostring(L, -1);
        lua_pop(L, 1);
        if (it.whose != "lucia" && it.whose != "jason") it.whose.clear();
    }
    if (it.kind == vhphone::Item::INPUT) {
        it.typed = textField(L, t, "value", 240), it.number = truthField(L, t, "number");
        it.letters = static_cast<int>(std::clamp(numberField(L, t, "max", 40.f), 1.f, 60.f));
    }
    if (it.kind != vhphone::Item::SWITCH) it.value = std::clamp(numberField(L, t, "value", 0.f), 0.f, 1.f);
    lua_pushliteral(L, "on");
    lua_rawget(L, t);  // raw, as a press reads it: else a button could be chosen that does nothing
    if (lua_isfunction(L, -1)) it.act = number;
    lua_pop(L, 1);
    listField(L, t, "points", kChartPoints, [&](int at) {
        const float point = lua_isnumber(L, at) ? static_cast<float>(lua_tonumber(L, at)) : NAN;
        if (std::isfinite(point)) it.points.push_back(point);
    });
    listField(L, t, "fields", kCardFields, [&](int at) {
        if (!lua_istable(L, at)) return;
        std::string words[2];
        for (int i = 0; i < 2; ++i) {
            size_t length = 0;
            lua_geti(L, at, i + 1);
            if (const char* text = lua_tolstring(L, -1, &length)) words[i] = cutText(std::string(text, length), 40);
        }
        it.fields.emplace_back(std::move(words[0]), std::move(words[1]));
    });
    return it;
}
namespace {

// The table an app's view gave stands at 1. It may be anything, also one with code of the mod in it: this runs under the gate.
void phoneParse(lua_State* L, vhphone::Page* out) {
    out->title = textField(L, 1, "title", 40);
    const int count = static_cast<int>(std::clamp<lua_Integer>(luaL_len(L, 1), 0, static_cast<lua_Integer>(kPageItems)));  // a __len may say anything
    for (int i = 1; i <= count; ++i) {
        lua_geti(L, 1, i);
        const int at = lua_gettop(L);
        if (lua_istable(L, at)) {
            out->items.push_back(phoneItem(L, at, i, "a page of the phone"));
        } else {
            size_t length = 0;
            const char* text = lua_tolstring(L, at, &length);
            if (!text) refuse(L, "a page of the phone: item %d is a text or a table, not a %s", i, luaL_typename(L, at));
            vhphone::Item it;
            it.kind = vhphone::Item::TEXT, it.text = cutText(std::string(text, length), 600);
            out->items.push_back(std::move(it));
        }
        lua_settop(L, 1);
    }
}

ModState* ownerOf(Host::Inside& in, const std::string& key) {  // the running mod whose phone app this is
    for (auto& mod : in.mods)
        if (runs(*mod) && appOf(*mod->state, key)) return mod->state.get();
    return nullptr;
}
struct View {
    const std::string& path;
    vhphone::Page page;
    Kept table;
};
void pushPath(lua_State* L, void* with) { giveValue(L, static_cast<const View*>(with)->path); }
void takePage(lua_State* L, void* with) {  // what is no table is an empty page, and no error
    View& view = *static_cast<View*>(with);
    if (!lua_istable(L, 1)) return;
    phoneParse(L, &view.page);
    view.table = Kept::take(L);
}
struct Press {
    Kept page, on;
    int act, dir;
    const std::string* typed;  // what was written, else null
};
void findPress(lua_State* L, void* with) {  // the field "on" of the item, raw
    Press& press = *static_cast<Press*>(with);
    press.page.push(L);
    lua_rawgeti(L, -1, press.act);
    if (!lua_istable(L, -1)) return;
    lua_pushliteral(L, "on");
    lua_rawget(L, -2);
    if (lua_isfunction(L, -1)) press.on = Kept::take(L);
}
void pushDir(lua_State* L, void* with) { giveValue(L, static_cast<const Press*>(with)->dir); }
void pushTyped(lua_State* L, void* with) { giveValue(L, *static_cast<const Press*>(with)->typed); }

const ApiEntry entries[] = {
    {"note", vhNote, nullptr, "text or {kind, title, text, amount, seconds}", "bool"},
    {"task_line", vhTaskLine, nullptr, "id, [{left, mid, right, progress, warn}]", "nothing"},
    {"prompt", vhPrompt, nullptr, "{text, price, at or entity, radius, on_use}", "id or nil"},
    {"talk", vhTalk, nullptr, "{text, name, side, level, options, ped, seconds, game, on_answer}", "id or nil"},
    {"call", vhCall, nullptr, "{text, name, yes, no, ped, seconds, on_answer}", "id or nil"},
    {"decide", vhDecide, nullptr, "{title, text, note, options, confirm, cancel, seconds, on_answer}", "id or nil"},
    {"note_close", vhNoteClose, nullptr, "id or nil", "nothing"},
    {"note_keys", vhNoteKeys, nullptr, "", "three texts"},
    {"guide", vhGuide, nullptr, "[steps], [title]", "bool"},
    {"hud.hint", vhHudHint, nullptr, "body, [title], [seconds = 8]", "id or nil"},
    {"hud.tip", vhHudTip, nullptr, "text, [seconds = 7.5]", "id or nil"},
    {"hud.toast", vhHudToast, nullptr, "text, [seconds = 5]", "id or nil"},
    {"hud.clear", vhHudClear, nullptr, "id", "nothing"},
    {"meter", vhMeter, nullptr, "id, [label, value, [icon = \"none\"]]", "bool"},
    {"dim", vhDim, nullptr, "alpha, [ms = 500], [caption]", "nothing"},
    {"phone_app", vhPhoneApp, nullptr, "{id, name, icon, colour, view}", "bool"},
    {"phone_remove", vhPhoneRemove, nullptr, "id", "nothing"},
    {"phone_badge", vhPhoneBadge, nullptr, "id, n", "nothing"},
    {"phone_open", vhPhoneOpen, nullptr, "id, [path]", "bool"},
    {"phone_call", vhPhoneCall, nullptr, "{name, icon, text, options, seconds, on_answer}", "id or nil"},
};

}  // namespace

ApiChapter panelsApi() { return {"Notes, questions, the phone", entries, std::size(entries)}; }

// The page of an app. The table the mod gave is kept, because a press on the page runs against it.
// In both: the mod may take the app away or give it again while it is asked. Then the function of the menu that called us is gone, and
// the key it holds with it; so the key is copied first.
bool Host::phoneFill(const std::string& ofApp, const std::string& path, vhphone::Page& out) {
    const std::string key = ofApp;
    bool good = false;
    hosted(*this, [&] {
        ModState* const m = ownerOf(*in_, key);
        if (!m) return;
        View view{path, {}, {}};
        const Kept fn = appOf(*m, key)->view;
        if (!enter(*m, fn, 1, pushPath, takePage, &view) || !runs(m->mod)) return;
        PhoneAppOfMod* const app = appOf(*m, key);  // looked up again: the mod may have taken it away meanwhile
        if (!app) return;
        app->page = view.table;
        if (!view.table) return;
        out = std::move(view.page);
        good = true;
    });
    return good;
}

static void pressed(Host& host, Host::Inside& in, const std::string& ofApp, int act, int dir, const std::string* typed) {
    const std::string key = ofApp;
    hosted(host, [&] {
        ModState* const m = ownerOf(in, key);
        if (!m) return;
        Press press{appOf(*m, key)->page, {}, act, dir, typed};
        if (!press.page) return;
        std::string why;
        if (!guarded(*m, findPress, &press, &why)) return turnOff(*m, why);
        if (!press.on) return;
        const PlayerActs acts(in.game);
        enter(*m, press.on, 0, typed ? pushTyped : pushDir, nullptr, &press);
    });
}
void Host::phonePress(const std::string& ofApp, int act, int dir) { pressed(*this, *in_, ofApp, act, dir, nullptr); }
void Host::phoneType(const std::string& ofApp, int act, const std::string& text) { pressed(*this, *in_, ofApp, act, 0, &text); }

}  // namespace lh
