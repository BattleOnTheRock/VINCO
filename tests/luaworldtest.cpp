// The functions of vh for panels, the phone, the world, drawing and the map (SPEC lua-host 1.3, 1.8, 1.9), against a game that writes
// down what it is asked: what reaches it, in which units and how long, what comes back, and what a mod that is wrong or off hears.
// The same functions seen from Lua alone are tested by the contract mods in modtest.
#include <windows.h>

#include <cmath>
#include <functional>
#include <limits>
#include <set>

#include "../menu/hud_scene.h"
#include "../menu/lua/inside.h"
#include "../menu/marker_colours.h"
#include "../menu/mod_meters.h"
#include "../menu/speech.h"
#include "../menu/street_names.h"
#include "support/check.h"
#include "support/temp_folder.h"

namespace fs = std::filesystem;
using lh::Host;
const vhmarker::Colour* coloursSeenElsewhere();  // luaworldtest_other.cpp
namespace {

struct Shape { std::string what, text; std::vector<float> numbers; uint32_t rgba = 0, plate = 0; int align = 0; };
struct Native { uint64_t id; std::vector<uint64_t> cells; };

struct Stage : lh::Game {
    uint64_t now = 1000;
    std::vector<std::string> lines, notices, asked;  // asked: one line for each call that a test looks at
    // panels
    bool open = true;  // the menu takes panels
    int nextId = 10, acts = 0, actsMost = 0;
    std::vector<vhnote::Note> notes;
    std::vector<vhnote::TaskLine> tasks;
    std::set<std::string> standing;  // job lines
    std::vector<vhnote::Ask> asks;
    std::vector<vhnote::Prompt> prompts;
    std::vector<Entity> about;
    std::vector<int> closed;
    bool promptFixed = false;
    Vector3 promptAt{};
    float promptRadius = 0.f;
    // the phone
    size_t room = 100;
    std::map<std::string, vhphone::App> apps;
    std::string openedKey, openedPath;
    // the rest
    std::vector<Shape> shapes;
    std::vector<lh::Arrow3d> arrows;
    std::map<int, std::pair<Entity, Vector3>> markers;
    std::vector<uint32_t> styles;
    std::map<uint64_t, std::function<lh::NativeAnswer(const uint64_t*, int)>> natives;
    std::vector<Native> called;
    std::vector<Entity> around;
    std::vector<lh::RoutePoint> route;
    std::vector<vhdoors::Door> doors;
    bool answers = true, dressed = true;
    Outfit worn;
    int box = 0;  // the game's hint box: its number, 0 when it cannot be used
    void say(const char* format, ...) {
        char text[512];
        va_list with;
        va_start(with, format);
        vsnprintf(text, sizeof text, format, with);
        va_end(with);
        asked.push_back(text);
    }

    uint64_t ticks() override { return now; }
    uint64_t runNumber() override { return 77; }
    uint32_t apiLevel() override { return 0x000C00; }
    uint32_t vincoVersion() override { return 0x010000; }
    void log(const std::string& t) override { lines.push_back(t); }
    void notify(const std::string& t) override { notices.push_back(t); }
    lh::NativeAnswer callNative(uint64_t id, const uint64_t* cells, int count) override {
        called.push_back({id, {cells, cells + count}});
        const auto it = natives.find(id);
        if (it != natives.end()) return it->second(cells, count);
        lh::NativeAnswer none;
        none.end = lh::NativeEnd::missing;
        return none;
    }
    Entity create(uint64_t, lh::ModelKind, Vector3, float) override { return {}; }
    lh::Model modelOf(uint64_t) override { return {}; }
    lh::Model modelNamed(const std::string&) override { return {}; }
    lh::FittedParts partsOn(Entity) override { return {}; }
    bool setPart(Entity, uint32_t, bool) override { return false; }
    bool release(Entity e) override { return say("release %llu", e.a), answers; }
    bool throwEntity(Entity e, Vector3 v) override { return say("throw %llu %g %g %g", e.a, v.x, v.y, v.z), answers; }
    bool storyPerson(Entity e) override { return e.a == 7; }
    int missionNow = -1;
    int mission() override { return missionNow; }
    bool outfit(Entity e, Outfit* o) override { return e.valid() && dressed ? (*o = worn, true) : false; }
    bool wears(Entity e, std::vector<uint32_t>* o) override { return e.valid() && dressed ? (*o = {0x11, 0xFFFFFFF0u}, true) : false; }
    bool aimTarget(uint32_t within, Entity* e) override { return say("aimed %u", within), *e = Entity{5, 6}, answers; }
    bool nearbyPeople(float radius, int most, std::vector<Entity>* o) override { return say("people %g %d", radius, most), *o = around, answers; }
    bool nearbyVehicles(float radius, int most, std::vector<Entity>* o) override { return say("vehicles %g %d", radius, most), *o = around, answers; }
    bool gpsRoute(float ahead, float step, std::vector<lh::RoutePoint>* o) override { return say("route %g %g", ahead, step), *o = route, answers; }
    bool doorsNear(Vector3 at, float radius, std::vector<vhdoors::Door>* o) override { return say("doors %g %g %g %g", at.x, at.y, at.z, radius), *o = doors, answers; }
    bool doorLock(uint64_t id, bool on, std::string* why) override { return say("lock %llu %d", id, on), *why = "ordered", answers; }
    int64_t wallet = -1, account = -1;
    int64_t cash() override { return wallet; }
    int64_t bank() override { return account; }
    bool cashAdd(int64_t n, std::string* why) override { return say("cash +%lld", n), *why = "booked", answers; }
    bool cashTake(int64_t n, std::string* why) override { return say("cash -%lld", n), *why = "booked", answers; }
    bool bankMove(int64_t n, std::string* why) override { return say("bank %lld", n), *why = "later", answers; }
    bool itemMove(uint32_t item, int n, std::string* why) override { return say("item %u %d", item, n), *why = "bag", answers; }
    int markerMake(Vector3 at, uint32_t style, Entity who) override {
        styles.push_back(style);
        if (!answers) return 0;
        return markers[++nextId] = {who, at}, nextId;
    }
    bool markerTo(int id, Vector3 at) override { return say("marker to %d %g", id, at.x), answers; }
    bool markerGone(int id) override { return markers.erase(id) != 0; }
    bool markerLook(int id, Look what, uint32_t hash) override { return say("look %d %d %08X", id, static_cast<int>(what), hash), answers; }
    bool markerSize(int id, float size) override { return say("size %d %g", id, size), answers; }
    bool worldToScreen(Vector3 p, float* x, float* y) override { return *x = p.x / 10, *y = p.y / 10, p.z > 0; }
    std::vector<std::string> drawers;  // who draws, and as what
    std::string sceneWord;
    int sceneAsked = 0;
    bool drawer(const char* part, const char* as) override { return drawers.push_back(std::string(part) + (as ? std::string(" as ") + as : "")), !as || vhscene::kindSaid(as) >= 0; }
    std::string scene(std::string* way) override { ++sceneAsked; if (way) *way = "driving"; return sceneWord; }
    void drawArrow(float x, float y, float size, float angle, float opacity) override { shapes.push_back({"arrow", "", {x, y, size, angle, opacity}}); }
    void drawMark(float x, float y, float size, float angle, uint32_t rgba) override { shapes.push_back({"mark", "", {x, y, size, angle}, rgba}); }
    void drawArrow3d(const lh::Arrow3d& a) override { arrows.push_back(a); }
    bool drawIcon(const std::string& name, float x, float y, float size, uint32_t rgba, uint32_t plate) override { return shapes.push_back({"icon", name, {x, y, size}, rgba, plate}), name == "bank"; }
    void drawRect(float x, float y, float w, float h, uint32_t rgba) override { shapes.push_back({"rect", "", {x, y, w, h}, rgba}); }
    void drawText(const std::string& t, float x, float y, float size, uint32_t rgba, int align) override { shapes.push_back({"text", t, {x, y, size}, rgba, 0, align}); }
    void dim(float alpha, uint32_t ms, const std::string& caption) override { say("dim %g %u %s", alpha, ms, caption.c_str()); }
    int hudHint(const std::string& title, const std::string& body, float seconds) override { return say("hint [%s] [%s] %g", title.c_str(), body.c_str(), seconds), box; }
    int hudNotice(int kind, const std::string& text, float seconds) override { return say("notice %d [%s] %g", kind, text.c_str(), seconds), box; }
    void hudClear(int id) override { say("clear %d", id); }
    bool guide(const std::string& folder, const std::string& title, const std::vector<std::string>& steps) override {
        std::string all = title + ":";
        for (const std::string& s : steps) all += " " + s;
        return say("guide of %s: %zu %s", folder.c_str(), steps.size(), all.c_str()), true;
    }
    bool note(const vhnote::Note& n) override { return notes.push_back(n), open; }
    void taskLine(const vhnote::TaskLine& t) override { tasks.push_back(t), standing.insert(t.key); }
    void taskEnd(const std::string& key) override { standing.erase(key); }
    int ask(vhnote::Ask a, Entity who) override { return asks.push_back(std::move(a)), about.push_back(who), open ? ++nextId : 0; }
    int prompt(vhnote::Prompt p, const Vector3* at, Entity on, float radius) override {
        promptFixed = at != nullptr, promptAt = at ? *at : Vector3{}, promptRadius = radius;
        return prompts.push_back(std::move(p)), about.push_back(on), open ? ++nextId : 0;
    }
    void panelClose(int id) override { closed.push_back(id); }
    std::string panelKey(int i) override { return i == 0 ? "Num *" : i == 1 ? "Num /" : "E"; }
    void playerActs(bool begin) override { acts += begin ? 1 : -1, actsMost = std::max(actsMost, acts); }
    bool phoneApp(vhphone::App a) override {
        if (!apps.count(a.key) && apps.size() >= room) return false;
        const std::string key = a.key;
        return apps[key] = std::move(a), true;
    }
    void phoneRemove(const std::string& key) override { apps.erase(key); }
    void phoneBadge(const std::string& key, int n) override { say("badge %s %d", key.c_str(), n); }
    bool phoneOpen(const std::string& key, const std::string& path) override { return openedKey = key, openedPath = path, answers; }
};

// One folder of mods over the stand-in game. run() starts a mod with this code and gives what it wrote with vh.log.
struct Rig {
    vtest::TempFolder folder{"vinco-luaworld"};
    Stage game;
    std::unique_ptr<Host> host = std::make_unique<Host>(game);
    void mod(const std::string& name, const std::string& code) {
        folder.put(fs::u8path(name) / "main.lua", kHelp + code);
        folder.put(fs::u8path(name) / "manifest.ini", "permissions = natives, spawn, cash, files, menu\n");
    }
    void load() { host->loadAll(folder.path().wstring()); }
    void tick(uint64_t ms = 10) { game.now += ms, host->frame(); }
    lh::Mod* find(const std::string& name) {
        for (auto& m : host->mods()) if (m->folder == name) return m.get();
        return nullptr;
    }
    std::string error(const std::string& name) { return find(name) ? find(name)->error : "no such mod"; }
    std::string said(const std::string& name) const {
        const std::string head = "Lua " + name + ": ";
        std::string all;
        for (const std::string& l : game.lines) if (l.compare(0, head.size(), head) == 0) all += (all.empty() ? "" : " ") + l.substr(head.size());
        return all;
    }
    std::string run(const std::string& code) {
        mod("m", code);
        load();
        if (!error("m").empty()) return "OFF: " + error("m");
        return said("m");
    }
    static const std::string kHelp;
};
// err(f, ...) -> the text of the error, or "none". Entities come from vh.aimed_entity: (5, 6).
const std::string Rig::kHelp = "local function err(f, ...) local ok, e = pcall(f, ...) return ok and 'none' or tostring(e) end local log = vh.log local nan, inf = 0/0, 1/0 ";
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
bool is(const char* what, const std::string& got, const std::string& wanted) { return check(what, got == wanted, "\"" + got + "\", not \"" + wanted + "\""); }
std::string last(const std::vector<std::string>& list) { return list.empty() ? "" : list.back(); }
bool whole(const std::string& text) {  // no character is cut in the middle
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        const size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        if (!n || i + n > text.size()) return false;
        for (size_t k = 1; k < n; ++k) if ((static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) return false;
        i += n;
    }
    return true;
}
bool cut(const std::string& text, size_t most) { return text.size() <= most && text.size() + 3 >= most && whole(text); }
const char* const kLong = "local long = 'x' .. ('\\u{e4}\\u{20ac}'):rep(400) ";  // two and three bytes, never at an even place

// ---- notes --------------------------------------------------------------------------------------------------------------------
void notes() {
    Rig r;
    std::string out = r.run(std::string(kLong) + R"(
        log(vh.note('plain')) vh.note{kind = 'receipt', title = 'Shop', text = 5, amount = '$3', seconds = 99} vh.note{kind = 'alarm', text = 'a', seconds = -1}
        vh.note{kind = 'error', text = 'e', seconds = nan, title = {}} vh.note(long) vh.note{title = long, text = long, amount = long}
        log(err(vh.note, {kind = 'loud', text = 'x'})) log(err(vh.note, {title = 'x'})) log(err(vh.note)) log(err(vh.note, ''))
        log(err(vh.note, {kind = '', text = 'x'})) log(pcall(vh.note, {kind = {}, text = 'x'})))");
    const auto& n = r.game.notes;
    if (!check("notes arrive", n.size() == 7 && has(out, "true"), out)) return;
    check("a plain one is news", n[0].kind == vhnote::INFO && !n[0].error && n[0].text == "plain" && n[0].seconds == 0.f);
    check("a receipt with all fields; a number is a text; 30 s at most", n[1].kind == vhnote::RECEIPT && n[1].title == "Shop" && n[1].text == "5" && n[1].amount == "$3" && n[1].seconds == 30.f);
    check("an alarm; no time below 0", n[2].kind == vhnote::ALARM && !n[2].error && n[2].seconds == 0.f);
    check("an error; no number and a table count as left out", n[3].kind == vhnote::ALARM && n[3].error && n[3].seconds == 0.f && n[3].title.empty());
    check("a long plain text is cut at 300", cut(n[4].text, 300), std::to_string(n[4].text.size()));
    check("title 60, text 300, amount 16", cut(n[5].title, 60) && cut(n[5].text, 300) && cut(n[5].amount, 16));
    check("an unknown kind is named", has(out, "vh.note: kind is \"info\", \"alarm\", \"error\" or \"receipt\", not \"loud\""), out);
    check("an empty kind is an unknown one; a table counts as left out", has(out, "or \"receipt\", not \"\"") && has(out, "true\ttrue") && n.back().kind == vhnote::INFO, out);
    check("no text", has(out, "vh.note: it needs a text"), out);
    check("nothing at all", has(out, "vh.note, argument 1: a text or a table, not nothing"), out);
    r.game.open = false;
    is("the menu does not take it", r.run("log(vh.note('x'))").substr(out.size() + 1), "false");
}

// ---- the line of a job --------------------------------------------------------------------------------------------------------
void jobs() {
    Rig r;
    const std::string out = r.run(std::string(kLong) + R"(
        vh.task_line('a', {left = long, mid = long, right = long, progress = 7, warn = 1})
        vh.task_line('b', {progress = -3}) vh.task_line('c', {progress = nan}) vh.task_line('d', {progress = 0.25})
        for i = 1, 20 do vh.task_line('n' .. i, {left = 'x'}) end
        log(err(vh.task_line, 'n21', {left = 'x'})) log(err(vh.task_line, 'a', 5)) log(err(vh.task_line)) vh.task_line('a', {left = 'again'})
        function late() log(err(vh.task_line, 'late', {left = 'x'})) end
        vh.after(950, function() vh.task_line('kept', nil) for _, n in ipairs{'a', 'b'} do vh.task_line(n, {left = 'x'}) end log(err(vh.task_line, 'late', {left = 'x'})) end)
        vh.after(1500, function() log(err(vh.task_line, 'late', {left = 'x'})) end))");
    const auto& t = r.game.tasks;
    if (!check("lines arrive", t.size() == 25, out)) return;
    check("left 90, mid 60, right 40", cut(t[0].left, 90) && cut(t[0].mid, 60) && cut(t[0].right, 40) && t[0].warn);
    is("the name holds the mod", t[0].key, "m:a");
    check("progress up to 1", t[0].progress == 1.f && t[3].progress == 0.25f);
    check("below 0 or no number: no bar", t[1].progress == -1.f && t[2].progress == -1.f && !t[1].warn);
    check("24 names, and an old one again", has(out, "vh.task_line: at most 24 names at a time for one mod") && t[24].left == "again" && r.game.standing.size() == 24);
    check("what is no table", has(out, "vh.task_line, argument 2: a table or nil, not 5") && has(out, "argument 1: a text"), out);
    r.tick(960);
    check("before a second is over they all count", has(r.said("m").substr(out.size()), "at most 24"));
    r.tick(600);
    check("lines that went by themselves free their names, those told again stay", has(r.said("m"), " none") && r.game.standing == std::set<std::string>{"m:a", "m:b", "m:late"}, std::to_string(r.game.standing.size()));
    r.host->setOn(0, false);
    check("they go with the mod", r.game.standing.empty());
}

// ---- prompts and questions ----------------------------------------------------------------------------------------------------
void prompts() {
    Rig r;
    const std::string out = r.run(std::string(kLong) + R"(
        local e = vh.aimed_entity()
        id = vh.prompt{text = long, price = long, at = {x = 1, y = 2, z = 3}, entity = e, on_use = function(...) log('use' .. select('#', ...)) end}
        log(math.type(id)) vh.prompt{text = 'on', entity = e, radius = 7, on_use = print} vh.prompt{text = 'always', radius = inf, on_use = print}
        log(err(vh.prompt, {on_use = print})) log(err(vh.prompt, {text = 'x'})) log(err(vh.prompt, 5)) log(err(vh.prompt, {text = 'x', at = {x = 1}, on_use = print}))
        log(err(vh.prompt, {text = 'x', entity = 5, on_use = print}))
        for i = 4, 16 do vh.prompt{text = 'x', on_use = print} end log(err(vh.prompt, {text = 'x', on_use = print}))
        vh.after(500, function() vh.note_close(id + 2 ^ 32 | 0) vh.note_close(4711) vh.note_close(nil) log(#{vh.note_keys()}, (vh.note_keys())) end) vh.after(900, function() vh.note_close(id) end))");
    const auto& p = r.game.prompts;
    if (!check("prompts arrive", p.size() == 16 && has(out, "integer"), out)) return;
    check("text 60, price 24", cut(p[0].text, 60) && cut(p[0].right, 24));
    check("a place wins", r.game.about[0].a == 5);
    check("on somebody", r.game.about[1].a == 5 && r.game.about[1].b == 6);
    check("no text, no function, no table", has(out, "vh.prompt: it needs a text") && has(out, "vh.prompt: on_use has to be a function") && has(out, "vh.prompt, argument 1: a table, not 5"), out);
    check("half a place, no entity", has(out, "a number is missing in .y") && has(out, "vh.prompt: entity is an entity or nil, not a number"), out);
    check("16 at a time", has(out, "vh.prompt: at most 16 at a time"), out);
    p[0].use(), p[0].use();
    check("heard in the next round", !has(r.said("m"), "use0"));
    r.tick();
    check("each time, without a value, and it stays", has(r.said("m"), "use0 use0") && r.game.closed.empty() && r.game.actsMost == 1 && r.game.acts == 0, r.said("m"));
    r.tick(500);
    check("numbers of nobody close nothing; the names of the keys", r.game.closed.empty() && has(r.said("m"), "3\tNum *"), r.said("m"));
    r.tick(500);
    check("closed", r.game.closed == std::vector<int>{11});
    p[0].use(), r.tick();
    check("a press that comes too late is not told", r.said("m").rfind("use0") == r.said("m").find("use0 use0") + 5);
    r.run("vh.prompt{text = 'x', at = {x = 1, y = 2, z = 3}, on_use = print}");
    check("the place, 2.5 m", r.game.promptFixed && r.game.promptAt.z == 3.f && r.game.promptRadius == 2.5f);
    r.run("vh.prompt{text = 'x', at = false, radius = nan, on_use = print}");
    check("no place", !r.game.promptFixed && r.game.promptRadius == 2.5f);
    r.game.open = false;
    is("not now: nil, and nothing is kept", r.run("log(vh.prompt{text = 'x', on_use = print}, 'end')").substr(r.said("m").size() - 7), "nil\tend");
    check("no panel is kept", r.find("m")->state->panels.empty());
}
void questions() {
    Rig r;
    const std::string out = r.run(std::string(kLong) + R"(
        local function heard(what) return function(id, why) log(what .. '=' .. tostring(id) .. '/' .. tostring(why)) if what == 'talk' then vh.call{text = 'next', on_answer = function(id) log('next=' .. id) end} end end end
        vh.talk{name = long, text = long, side = long, note = long, seconds = 500, level = 1e30, ped = vh.aimed_entity(), on_answer = heard('talk'),
                options = {long, {id = long, text = long, right = long, why = long, danger = true}, {id = '', text = 7}, 8}}
        vh.call{text = 'c', level = 0.5, on_answer = heard('call'), options = {'not for a call'}} vh.call{text = 'c', yes = long, no = '', level = 5}
        vh.decide{title = 't', confirm = 'Pay', level = 1, seconds = -4, on_answer = heard('decide')}
        log(err(vh.talk, {options = {'a'}})) log(err(vh.talk, {text = 'x', options = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10}})) log(err(vh.decide, {text = 'x', options = {1, 2, 3, 4, 5, 6, 7}}))
        log(err(vh.talk, {text = 'x', options = {'a', {id = 'b'}}})) log(err(vh.talk, {text = 'x', options = {'a', print}})) log(err(vh.talk, 'x')))");
    const auto& a = r.game.asks;
    if (!check("questions arrive", a.size() == 4, out)) return;
    check("name 40, text 260, side 24, note 160", cut(a[0].name, 40) && cut(a[0].text, 260) && cut(a[0].side, 24) && cut(a[0].note, 160));
    check("120 s at most, none below 0", a[0].seconds == 120.f && a[3].seconds == 0.f && a[1].seconds == 0.f);
    check("levels 1 to 5, above 5 is 5, below 1 none", a[0].level == 4 && a[1].level == -1 && a[2].level == 4 && a[3].level == 0);
    check("whom it is about", r.game.about[0].a == 5 && !r.game.about[1].valid());
    const auto& o = a[0].options;
    check("options: a text, a table, numbers as texts", o.size() == 4 && o[0].id == "1" && cut(o[0].text, 70) && cut(o[1].id, 40) && cut(o[1].text, 70) && cut(o[1].right, 24) && cut(o[1].why, 80) && o[1].danger && !o[0].danger);
    check("without an id it is the number", o[2].id == "3" && o[2].text == "7" && o[3].id == "4" && o[3].text == "8");
    check("the usual words", a[1].yes == "Yes" && a[1].no == "Not now" && a[1].options.empty() && a[3].yes == "Pay" && a[3].no == "Leave" && a[3].name == "t");
    check("words 30, an empty one is the usual one", cut(a[2].yes, 30) && a[2].no == "Not now");
    check("which kind", a[0].kind == vhnote::TALK && a[1].kind == vhnote::CALL && a[3].kind == vhnote::DECIDE);
    check("nothing to say", has(out, "vh.talk: a question needs a text"), out);
    check("nine and six options", has(out, "vh.talk: at most 9 options") && has(out, "vh.decide: at most 6 options"), out);
    check("an option without a text is named", has(out, "vh.talk: option 2 has no text"), out);
    a[0].answer("2", "");
    r.tick();
    check("the answer; its function may ask the next", has(r.said("m"), "talk=2/nil") && r.game.asks.size() == 5 && r.game.actsMost == 1 && r.game.acts == 0, r.said("m"));
    r.game.asks[0].answer("2", ""), r.game.asks[1].answer("", "timeout"), r.game.asks[2].answer("yes", ""), r.game.asks[4].answer("yes", "");
    r.tick();
    check("once only; without a choice nil and why", r.said("m").find("talk=") == r.said("m").rfind("talk=") && has(r.said("m"), "call=nil/timeout") && has(r.said("m"), "next=yes"), r.said("m"));
    const auto late = r.game.asks[3].answer;
    r.host->setOn(0, false);
    check("a question goes with its mod", r.game.closed.size() == 1);
    late("yes", "");
    r.tick();
    check("an answer for a mod that is off is dropped", !has(r.said("m"), "decide="));
}

// ---- hints, guides, meters, the dark layer ------------------------------------------------------------------------------------
void hints() {
    Rig r;
    std::string out = r.run(R"(
        log(vh.hud.hint('Body'), vh.hud.tip('T'), 'end') log(err(vh.hud.hint, '')) log(err(vh.hud.hint, ('x'):rep(256))) log(err(vh.hud.hint, 'x', '')) log(err(vh.hud.tip, 'x', 0))
        log(err(vh.hud.tip, 'x', 60.5)) log(err(vh.hud.toast, 'x', nan)) log(err(vh.hud.hint, ('x'):rep(255), nil, 60)) vh.hud.clear(9) vh.hud.clear(-1) vh.hud.clear(2 ^ 40 | 0))");
    check("not possible now: nil", has(out, "nil\tnil\tend"), out);
    check("the usual times", r.game.asked[0] == "hint [] [Body] 8" && r.game.asked[1] == "notice 4 [T] 7.5", r.game.asked[0]);
    check("texts of 1 to 255 bytes", has(out, "vh.hud.hint, argument 1: a text of 1 to 255 bytes, not \"\"") && has(out, "vh.hud.hint, argument 2: a text of 1 to 255") && has(out, " none"), out);
    check("above 0, up to 60 s", has(out, "vh.hud.tip, argument 2: seconds above 0, up to 60, not 0") && has(out, "not 60.5") && has(out, "vh.hud.toast, argument 2"), out);
    check("only a number that can be one is cleared", last(r.game.asked) == "clear 9", last(r.game.asked));
    r.game.box = 31;
    is("a number to take it away with", r.run("log(vh.hud.hint('B', 'Title', 5), vh.hud.toast('T'))").substr(out.size() + 1), "31\t31");
    check("title, and a toast", r.game.asked[r.game.asked.size() - 2] == "hint [Title] [B] 5" && last(r.game.asked) == "notice 11 [T] 5");
}
void guides() {
    Rig r;
    std::string out = r.run("log(vh.guide(), vh.guide({}), vh.guide({'One', 2, print, 'Three'}, 'Title')) local t = {} for i = 1, 41 do t[i] = 'x' end vh.guide(t)");
    check("no file, no step: false", has(out, "false\tfalse\ttrue"), out);
    check("the steps of a table, and whose keys stand in them", r.game.asked[0] == "guide of m: 3 Title: One 2 Three", r.game.asked[0]);
    check("40 at most, the mod's name as the title", has(last(r.game.asked), "guide of m: 40 m: x x"), last(r.game.asked));
    r.folder.put("m/guide.txt", "\xEF\xBB\xBF# a note\r\ntitle: From the file\r\n\r\n  First  \r\n\xEF\xBC\x81 second\n");
    r.run("log(vh.guide())");
    is("guide.txt: only the mark at the start goes", last(r.game.asked), "guide of m: 2 From the file: First \xEF\xBC\x81 second");
    r.run("log(vh.guide(nil, 'Mine'))");
    is("guide.txt: a title that is given counts more than the one of the file", last(r.game.asked), "guide of m: 2 Mine: First \xEF\xBC\x81 second");
}
void meters() {
    Rig r;
    std::string out = r.run(R"(log(vh.meter('a', 'Food', 0.5, 'food'), vh.meter('b', 'B', 1)) log(err(vh.meter, '', 'x', 1)) log(err(vh.meter, ('x'):rep(24))) log(err(vh.meter, 'a', ('x'):rep(24), 1))
        log(err(vh.meter, 'a', 'x', 1.01)) log(err(vh.meter, 'a', 'x', nan)) log(err(vh.meter, 'a', 'x', 1, 'gold')) for i = 1, 5 do log(vh.meter('m' .. i, 'x', 0)) end log(vh.meter('b'), vh.meter('never')))");
    const auto& all = vhmeter::all();
    check("six bars for all", has(out, "true true true true false true\ttrue") && all.size() == 5, out);
    check("a bar", all[0].icon == vhmeter::Food && all[0].value == 0.5f && std::string(all[0].label) == "Food" && std::string(all[0].mod) == "m");
    check("refusals name the argument", has(out, "vh.meter, argument 1: an id of 1 to 23 bytes") && has(out, "argument 2: a label of 1 to 23") && has(out, "argument 3: a value from 0 to 1, not 1.01") && has(out, "or \"sleep\", not \"gold\""), out);
    r.host->setOn(0, false);
    check("they go with the mod", all.empty());

    // The folder's name may be as long as Windows allows; two that differ only at the end are two mods.
    const std::string one(45, 'n'), two = one + "2";
    const std::string code = "for i = 1, 8 do log(vh.meter('hunger', 'Food', i / 10)) end vh.meter('rest', 'Rest', 1) vh.on('away', function() log(vh.meter('hunger')) end)";
    Rig s;
    s.mod(one, code), s.mod(two, code);
    s.load();
    check("a long folder: one bar for one id, for each mod its own", all.size() == 4 && s.said(one) == "true true true true true true true true" && s.said(two) == s.said(one),
          std::to_string(all.size()) + " bars; " + s.said(two));
    check("a long folder: set anew", !all.empty() && all[0].mod == one && all[0].value == 0.8f);
    s.host->event("away", "null");
    s.tick();
    check("a long folder: taken away by both", all.size() == 2 && std::all_of(all.begin(), all.end(), [](const vhmeter::ModMeter& m) { return std::string(m.id) == "rest"; }), std::to_string(all.size()));
    s.host->setOn(0, false);
    check("a long folder: only its own go with it", all.size() == 1 && all[0].mod == two, std::to_string(all.size()));
    s.host->setOn(1, false);
    check("a long folder: nothing stays", all.empty(), std::to_string(all.size()));
}
void darkness() {
    Rig r;
    r.run(std::string(kLong) + "vh.dim(0.5) vh.dim(7, 99999, long) vh.dim(-1, -5) vh.dim(nan) vh.dim(inf)");
    const auto& a = r.game.asked;
    if (!check("dark layers arrive", a.size() == 5)) return;
    check("half a second, no words", a[0] == "dim 0.5 500 ", a[0]);
    check("up to 1 and 10 s, 120 bytes", a[1].compare(0, 12, "dim 1 10000 ") == 0 && cut(a[1].substr(12), 120), a[1]);
    check("not below 0", a[2] == "dim 0 0 ", a[2]);
    check("what is no number is light", a[3] == "dim 0 500 ", a[3]);
    r.host->setOn(0, false);
    check("light again when the mod goes", has(last(a), "dim 0 300"), last(a));
}

// ---- the phone ----------------------------------------------------------------------------------------------------------------
void phoneApps() {
    Rig r;
    const std::string out = r.run(std::string(kLong) + R"(
        log(vh.phone_app{id = 'one', name = long, icon = 'bank', colour = 0x112233, view = function(p) return {title = 'v1' .. p} end})
        log(vh.phone_app{id = long, icon = 'nonsense', view = print}) vh.phone_badge(long, 500) vh.phone_badge('one', -3) log(vh.phone_open(long, 'x'), vh.phone_open('one'), vh.phone_open('other'))
        log(err(vh.phone_app, {view = print})) log(err(vh.phone_app, {id = 'x'})) log(err(vh.phone_app, 'x')) log(err(vh.phone_app, {id = 'x', view = 5})) log(err(vh.phone_badge, 'one')))");
    auto& apps = r.game.apps;
    if (!check("apps arrive", apps.size() == 2 && apps.count("m:one"), out)) return;
    const vhphone::App one = apps["m:one"];
    check("name 24, icon, colour", cut(one.name, 24) && one.icon == vhphone::I_BANK && one.colour == 0x112233);
    const vhphone::App& two = apps.begin()->first == "m:one" ? apps.rbegin()->second : apps.begin()->second;
    check("a long id is cut, and is the same one everywhere", cut(two.key.substr(2), 40) && has(r.game.asked[0], two.key + " 99") && has(out, "true\ttrue\tfalse"), out + r.game.asked[0]);
    check("without a name its id; a dot; our mint", cut(two.name, 24) && two.icon == vhphone::I_DOT && two.colour == vhslate::kMintDim);
    check("a number from 0 on", r.game.asked[1] == "badge m:one 0", r.game.asked[1]);
    check("refusals", has(out, "vh.phone_app: it needs an id") && has(out, "vh.phone_app: view has to be a function") && has(out, "vh.phone_app, argument 1: a table") && has(out, "vh.phone_badge, argument 2"), out);
    vhphone::Page page;
    check("its page", one.fill("/x", page) && page.title == "v1/x");
    r.game.room = 3;
    r.mod("b", R"(log(vh.phone_open('one'), vh.phone_app{id = 'one', view = function() return {title = 'b1'} end}, vh.phone_app{id = 'two', view = print}) vh.phone_remove('two') vh.phone_remove('never')
        log(vh.phone_app{id = 'one', view = function() return {title = 'b2'} end}))");
    r.game.apps.clear(), r.game.apps["x"], r.game.apps["y"];
    r.host->loadAll((r.folder.path()).wstring());
    is("no room: false; the same id again finds its place; not the app of another mod", r.said("b"), "false\ttrue\tfalse true");
    r.game.apps["b:one"].fill("", page);
    is("the new view counts", page.title, "b2");
}
void phonePages() {
    Rig r;
    r.run(std::string(kLong) + R"(
        item = 0 opened = {}
        vh.phone_app{id = 'app', view = function(path)
            opened[#opened + 1] = path
            if path == 'nothing' then return end
            if path == 'gone' then vh.phone_remove('app') return {title = 'x', {kind = 'button', text = 'b', on = function() log('never') end}} end
            if path == 'other' then vh.phone_app{id = 'app', view = print} return {title = 'x'} end
            if path == 'many' then local t = {} for i = 1, 100 do t[i] = 'i' .. i end return t end
            if path == 'magic' then return setmetatable({}, {__len = function() return 2 end, __index = function(_, k) return k == 'title' and 'M' or type(k) == 'number' and 'line ' .. k or nil end}) end
            return {title = long, long, 5,
                {text = long, sub = long, right = long, why = long, open = long, confirm = long, tone = 'warn', danger = true, value = 9},
                {kind = 'text', text = long}, {kind = 'step', text = 's', tone = 'loud', on = function(d) log('step ' .. d) vh.note('said') end},
                {kind = 'chart', points = (function() local t = {1, 'x', nan, '2.5', inf, {}} for i = 7, 70 do t[i] = i end return t end)()},
                {kind = 'card', fields = {{'Number', 'L3F2'}, {long, 5}, 'none', {'only'}, {}, {}, {}, {}, {'ninth'}}},
                {kind = 'bar', value = 0.5, on = 5}, setmetatable({kind = 'button', text = 'm'}, {__index = {on = function() log('meta') end}}),
                {kind = 'button', text = 'swap', on = function() vh.phone_app{id = 'app', view = print} log('swapped') end}}
        end})");
    const auto app = r.game.apps["m:app"];
    vhphone::Page p;
    if (!check("a page", app.fill("", p) && p.items.size() == 10, r.error("m"))) return;
    using I = vhphone::Item;
    check("title 40", cut(p.title, 40));
    check("a text of its own, 600; a number as well", p.items[0].kind == I::TEXT && cut(p.items[0].text, 600) && p.items[1].kind == I::TEXT && p.items[1].text == "5");
    const I& row = p.items[2];
    check("a row: 70, 90, 40, 80, 60, 200", row.kind == I::ROW && cut(row.text, 70) && cut(row.sub, 90) && cut(row.right, 40) && cut(row.why, 80) && cut(row.open, 60) && cut(row.confirm, 200));
    check("tone, danger, value up to 1, no function", row.tone == vhnote::T_WARN && row.danger && row.value == 1.f && row.act == -1);
    check("a text 600; an unknown tone is plain; a step with its function", cut(p.items[3].text, 600) && p.items[4].kind == I::STEP && p.items[4].tone == vhnote::T_PLAIN && p.items[4].act == 5);
    const auto& points = p.items[5].points;
    check("60 points looked at, what is no number is left out", points.size() == 56 && points[0] == 1.f && points[1] == 2.5f && points[2] == 7.f && points.back() == 60.f, std::to_string(points.size()));
    const auto& fields = p.items[6].fields;
    check("8 pairs looked at, 40 bytes each", fields.size() == 7 && fields[0].second == "L3F2" && cut(fields[1].first, 40) && fields[1].second == "5" && fields[2].first == "only" && fields[2].second.empty(), std::to_string(fields.size()));
    check("a function is one, and stands in the item itself", p.items[7].act == -1 && p.items[8].act == -1 && p.items[9].act == 10);
    app.press(5, -1), app.press(1, 0), app.press(3, 0), app.press(99, 0), app.press(9, 0);
    is("a press calls the function of the item, others nothing", r.said("m"), "step -1");
    check("what it says answers the player", r.game.actsMost == 1 && r.game.acts == 0 && r.game.notes.size() == 1);
    app.press(10, 0);
    is("an app that is given again while it is pressed", r.said("m"), "step -1 swapped");
    check("the page of the old one is no more", (app.press(5, 1), r.said("m") == "step -1 swapped"));
    vhphone::Page q;
    q.title = "as it was";
    check("a view that gives nothing: no page, no error", !app.fill("", q) && q.title == "as it was" && r.find("m")->on, r.error("m"));

    r.load();
    r.game.apps["m:app"].fill("many", p = {});
    check("80 items", p.items.size() == 80 && p.title.empty() && p.items[79].text == "i80");
    r.game.apps["m:app"].fill("magic", p = {});
    check("a table with code of the mod in it", p.items.size() == 2 && p.title == "M" && p.items[1].text == "line 2", r.error("m"));
    check("nothing: false, and nothing can be pressed", !r.game.apps["m:app"].fill("nothing", p) && !r.find("m")->state->phone[0].page);
    r.game.apps["m:app"].fill("other", p = {});
    check("given again while it is asked", r.find("m")->on && r.find("m")->state->phone.size() == 1);
    r.load();
    const auto gone = r.game.apps["m:app"];
    check("taken away while it is asked: false", !gone.fill("gone", p) && r.find("m")->on && r.find("m")->state->phone.empty() && r.game.apps.empty());
    gone.press(1, 0);
    check("and nothing is called any more", !has(r.said("m"), "never") && !gone.fill("", p));

    struct Bad { const char *view, *says; };
    const Bad bad[] = {
        {"error('on purpose')", "on purpose"},
        {"error({})", "an error without a text"},
        {"error()", "an error without a text"},
        {"return {{kind = 'nonsense'}}", "a page of the phone: item 1 has the kind \"nonsense\", which there is not"},
        {"return {'a', {kind = '', text = 'x'}}", "a page of the phone: item 2 has the kind \"\", which there is not"},
        {"return {'a', true}", "a page of the phone: item 2 is a text or a table, not a boolean"},
        {"return setmetatable({}, {__len = function() error('its length') end})", "its length"},
        {"return setmetatable({}, {__index = function() while true do end end})", "too much work in one go"},
        {"while true do end", "too much work in one go"},
    };
    for (const Bad& b : bad) {
        Rig s;
        s.run(std::string("vh.on_stop(function() log('stop') end) vh.phone_app{id = 'app', view = function() ") + b.view + " end}");
        const auto it = s.game.apps["m:app"];
        const std::string what = std::string("a view that fails: ") + b.view;
        check(what, !it.fill("", p) && !s.find("m")->on && has(s.error("m"), b.says) && s.said("m") == "stop" && s.game.apps.empty(), s.error("m"));
        check(what + ", later", !it.fill("", p) && s.find("m")->state && lua_gettop(s.find("m")->state->lua.get()) == 0);
    }
    Rig s;
    s.run("vh.phone_app{id = 'app', view = function() return {{kind = 'button', text = 'x', on = function() error('pressed') end}} end}");
    const auto it = s.game.apps["m:app"];
    it.fill("", p), it.press(1, 0);
    check("a press that fails ends the mod; the bracket is closed", !s.find("m")->on && has(s.error("m"), "pressed") && s.game.acts == 0 && s.game.actsMost == 1, s.error("m"));
}

// ---- the world ----------------------------------------------------------------------------------------------------------------
void around() {
    Rig r;
    r.game.around = {{1, 2}, {3, 4}, {}, {5, 6}};
    std::string out = r.run(R"(local p = vh.nearby_people() log(#p, tostring(p[2]), p[4] == vh.aimed_entity()) vh.nearby_people(120, 48) vh.nearby_vehicles() vh.nearby_vehicles(0.5, 32)
        for _, a in ipairs{{0}, {121}, {nan}, {-1}, {60, 0}, {60, 49}, {60, 1.5}} do log(err(vh.nearby_people, table.unpack(a))) end log(err(vh.nearby_vehicles, 60, 33))
        log(err(vh.aimed_entity, -1)) log(err(vh.aimed_entity, 60001)) vh.aimed_entity(60000))");
    check("a list of entities", has(out, "entity 0000000000000003:0000000000000004\ttrue"), out);
    check("the usual numbers, and the largest", r.game.asked[0] == "people 60 24" && r.game.asked[2] == "people 120 48" && r.game.asked[3] == "vehicles 60 16" && r.game.asked[4] == "vehicles 0.5 32", r.game.asked[0]);
    check("the limits are named", has(out, "vh.nearby_people, argument 1: a radius above 0, up to 120 m, not 0") && has(out, "argument 2: 1 to 48, not 49") && has(out, "vh.nearby_vehicles, argument 2: 1 to 32, not 33"), out);
    check("aimed at: 0 to 60000 ms", has(out, "vh.aimed_entity, argument 1: 0 to 60000, not -1") && last(r.game.asked) == "aimed 60000", out);
    r.game.answers = false;
    is("nobody: an empty list; nothing aimed at: nil", r.run("log(#vh.nearby_people(), #vh.nearby_vehicles(), vh.aimed_entity(), 1)").substr(out.size() + 1), "0\t0\tnil\t1");
}
void route() {
    Rig r;
    r.game.route = {{1, 2, 3, 90, 10, 4}, {5, 6, 7, -45, 18, -1}, {8, 9, 10, 0, 26, 0}};
    std::string out = r.run(R"(local w = vh.gps_route() local p = w[1] log(#w, p.x, p.y, p.z, p.h, p.d, p.turn, w[2].turn, w[3].turn)
        vh.gps_route(900, 1) vh.gps_route(20, 1e9) log(vh.gps_route(0), vh.gps_route(-1), vh.gps_route(nan), vh.gps_route(100, 0.5), vh.gps_route(100, nan), 'end') log(err(vh.gps_route, 'far')))");
    check("points with their fields; a turn only where there is one", has(out, "3\t1.0\t2.0\t3.0\t90.0\t10.0\t4\tnil\t0"), out);
    check("120 and 8, 500 at most, whatever the step", r.game.asked == std::vector<std::string>{"route 120 8", "route 500 1", "route 20 500"}, last(r.game.asked));
    check("outside of what makes sense: nil", has(out, "nil\tnil\tnil\tnil\tnil\tend"), out);
    check("no number", has(out, "vh.gps_route, argument 1: a number, not \"far\""), out);
    r.game.answers = false;
    is("no route", r.run("log(vh.gps_route())").substr(out.size() + 1), "nil");
}
void doors() {
    Rig r;
    vhdoors::Door d;
    d.id = 0xFEDCBA9876543210ull, d.x = 1, d.y = 2, d.z = 3, d.away = 4.5f, d.open = 0.25f, d.flags = vhdoors::kHasLock;
    r.game.doors = {d};
    std::string out = r.run(R"(local l = vh.doors_near(1, 2, 3) local d = l[1] log(#l, ('%X'):format(d.id), d.x, d.z, d.far, d.open, d.locked, d.lockable) log(vh.door_lock(d.id, true))
        for _, r in ipairs{0, 101, nan} do log(err(vh.doors_near, 1, 2, 3, r)) end log(err(vh.doors_near)) vh.doors_near(1, 2, 3, 100))");
    check("a door with all its fields", has(out, "1\tFEDCBA9876543210\t1.0\t3.0\t4.5\t0.25\tfalse\ttrue"), out);
    check("the order to lock it, and the answer", r.game.asked[1] == "lock 18364758544493064720 1" && has(out, "true\tordered"), out);
    check("45 m, up to 100", r.game.asked[0] == "doors 1 2 3 45" && last(r.game.asked) == "doors 1 2 3 100" && has(out, "vh.doors_near, argument 4: a radius above 0, up to 100 m, not 101"), out);
    check("refusals", has(out, "vh.doors_near, argument 1"), out);
    r.game.asked.clear();
    out = r.run("for _, on in ipairs{true, 1, 0, 'x', {}} do vh.door_lock(7, on) end vh.door_lock(7, false) vh.door_lock(7, nil) vh.door_lock(7) log('end', err(vh.door_lock))");
    check("in place of a bool only nil and false mean no", r.game.asked == std::vector<std::string>{"lock 7 1", "lock 7 1", "lock 7 1", "lock 7 1", "lock 7 1", "lock 7 0", "lock 7 0", "lock 7 0"} && has(out, "end\tvh.door_lock, argument 1"), out);
    r.game.answers = false;
    is("not on this build: nil", r.run("log(vh.doors_near(1, 2, 3))").substr(out.size() + 1), "nil");
}
void clothes() {
    Rig r;
    r.game.worn.pieces = 3, r.game.worn.known = 2, r.game.worn.warm = 0.5f, r.game.worn.mask = true;
    const char* const show = "local e = vh.aimed_entity() local o = vh.outfit(e) local n = 0 for _ in pairs(o) do n = n + 1 end log(n, o.pieces, o.known, o.warm, o.jacket, o.mask, o.uniform) local w = vh.wears(e) log(#w, w[1], w[2]) log(vh.outfit(nil), vh.wears(nil))";
    std::string out = r.run(show);
    is("what somebody wears", out, "5\t3\t2\t0.5\tfalse\ttrue\tnil 2\t17\t4294967280 nil\tnil");
    r.game.worn.uniform = "police";
    is("a uniform only when there is one", r.run(show).substr(out.size() + 1, 35), "6\t3\t2\t0.5\tfalse\ttrue\tpolice 2\t17\t42");
}
void money() {
    Rig r;
    std::string out = r.run(R"(log(vh.cash(), vh.bank(), vh.mission()) log(vh.cash_add(5000)) log(vh.cash_take(20000)) log(vh.bank_add(2000000)) log(vh.bank_take(1)) log(vh.give_item(0xFFFFFFFF)) log(vh.take_item(1, 10))
        log(err(vh.cash_add, 5001)) log(err(vh.cash_take, 0)) log(err(vh.bank_take, 2000001)) log(err(vh.give_item, 0)) log(err(vh.give_item, 1 << 32)) log(err(vh.give_item, 1, 11)) log(err(vh.cash_add, 1.5)))");
    check("not known: nil", has(out, "nil\tnil\tnil true\tbooked"), out);
    check("the sums, with their signs", r.game.asked == std::vector<std::string>{"cash +5000", "cash -20000", "bank 2000000", "bank -1", "item 4294967295 1", "item 1 -10"}, last(r.game.asked));
    check("the limits are named", has(out, "vh.cash_add, argument 1: 1 to 5000, not 5001") && has(out, "vh.cash_take, argument 1: 1 to 20000, not 0") && has(out, "vh.bank_take, argument 1: 1 to 2000000") && has(out, "vh.give_item, argument 1: the hash of an item, not 4294967296") && has(out, "vh.give_item, argument 2: 1 to 10, not 11") && has(out, "not 1.5"), out);
    r.game.answers = false, r.game.wallet = 0, r.game.account = 7000000000, r.game.missionNow = 0;
    is("refused with a reason; an empty wallet is a number", r.run("log(vh.cash_add(1)) log(vh.cash(), vh.bank(), vh.mission(), vh.units(), vh.speedometer_cruise())").substr(out.size() + 1), "false\tbooked 0\t7000000000\tfalse\tmetric\tfalse");
}
lh::NativeAnswer yes(uint64_t cell = 1) {
    lh::NativeAnswer a;
    a.cell[0] = cell;
    return a;
}
template <typename T> void write(uint64_t address, const T& value) { memcpy(reinterpret_cast<void*>(address), &value, sizeof value); }
void roads() {
    Rig r;
    float heading = -1.08f, x = 10.f;
    bool aligned = true, clean = true;
    r.game.natives[0x34DBCCABDC3002B3ull] = [&](const uint64_t* c, int count) {
        float place[4], radius = 0.f;
        memcpy(place, c, 16), memcpy(&radius, &c[5], 4);
        aligned = aligned && c[2] % 16 == 0 && c[3] % 16 == 0;
        clean = clean && count == 7 && place[0] == 1.f && place[1] == 2.f && c[4] == 1 && radius == 3.f && c[6] == 0 && *reinterpret_cast<float*>(c[3]) == 0.f;
        write(c[2], Vector3{x, 20.f, 30.f}), write(c[3], heading);
        return yes(0xFFFFFF01);
    };
    const char* const ask = "vh.on_frame(function() local p, h = vh.road_near({x = 1, y = 2, z = 3}) log(p and ('%g %g %g %.1f'):format(p.x, p.y, p.z, h) or 'nil') end)";
    r.run(ask);
    std::string want;
    for (const auto& one : std::vector<std::pair<float, const char*>>{{-1.08f, "298.1"}, {7.f, "41.1"}, {0.48f, "27.5"}, {-1.82f, "255.7"}, {0.f, "0.0"}, {NAN, "0.0"}}) {
        heading = one.first;
        r.tick();
        want += (want.empty() ? "" : " ") + std::string("10 20 30 ") + one.second;
    }
    is("the heading in degrees, every time", r.said("m"), want);
    check("the cells: the place, two clean addresses on a border of 16, 1, 3.0, 0", aligned && clean && r.game.called.size() == 6);
    x = NAN, r.tick();
    check("a road at no place is none", has(r.said("m"), " nil"));
    r.game.natives[0x34DBCCABDC3002B3ull] = [](const uint64_t* c, int) { return write(c[2], Vector3{1, 2, 3}), yes(0xFF00); };
    r.tick();
    check("only the lowest byte says yes", r.said("m").rfind(" nil nil") != std::string::npos);
    r.game.called.clear();
    std::string out = r.run("log(vh.road_near({x = 0, y = 0, z = 5}), vh.road_near({x = nan, y = 1, z = 5}), vh.road_near({x = 1, y = inf, z = 5}), 'end') log(err(vh.road_near, {x = 1, y = 2}))");
    check("no place: nil without a call", has(out, "nil\tnil\tnil\tend") && r.game.called.empty(), out);
    check("half a place", has(out, "vh.road_near, argument 1: a number is missing in .z"), out);

    r.game.natives[vhstreet::kNative] = [&](const uint64_t* c, int count) {
        aligned = aligned && c[2] % 16 == 0 && c[3] % 16 == 0 && count == 4;
        return write(c[2], vhstreet::kRoads[0].code), write(c[3], vhstreet::kRoads[1].code), yes();
    };
    Rig s;
    s.game.natives = r.game.natives;
    const vhstreet::Answer a = vhstreet::answer(vhstreet::kRoads[0].code, vhstreet::kRoads[1].code);
    out = s.run("local n = table.pack(vh.street({x = 1e7, y = 0, z = 0})) log(n.n, n[1], n[2], n[3], n[4]) n = table.pack(vh.street({x = nan, y = 0, z = 0})) log(n.n, n[1], n[3])");
    is("the names of a road and its crossing; far out no area; nowhere nothing", out, std::string("4\t") + a.street + "\t" + (a.crossing ? a.crossing : "nil") + "\tnil\tnil 4\tnil\tnil");
    check("aligned", aligned && s.game.called.size() == 1);
}
void people() {
    Rig r;
    uint64_t weaponSays = 1;
    r.game.natives[0x465FE2ABC5781BB4ull] = [&](const uint64_t* c, int count) { return write(c[2], 0xAABBCCDDu), yes(count == 5 && c[0] == 5 && c[1] == 6 && c[3] == 0 && c[4] == 1 ? weaponSays : 0); };
    r.game.natives[0x42615B6328A69F09ull] = [&](const uint64_t* c, int) { return write(c[2], c[0] ? 77u : 0u), yes(0); };
    r.game.natives[0x897996699400483Dull] = [](const uint64_t* c, int) { return yes(c[0] == 5 ? vhspeech::half("generic_greet") : 0); };
    r.game.natives[0x56C92433B5671DD7ull] = [](const uint64_t*, int) { return yes(0x12345678); };
    r.game.natives[0x90F124F047413F35ull] = [](const uint64_t* c, int count) { return yes(count == 3 && c[2] == 0 ? 0x100 : 1); };
    std::string out = r.run(R"(local e = vh.aimed_entity() log(vh.weapon(e), vh.weapon(nil), vh.hit_bone(e), vh.hit_bone(nil)) log(vh.last_line(e)) log(vh.speaking(e)) log(vh.hush(e), vh.hush(nil), vh.speaking(nil), vh.last_line(nil), 1)
        log(vh.story_person(e), vh.story_person(nil)) log(err(vh.weapon, 5)) log(vh.throw(e, 1, 2, 3), vh.throw(e, 80, 0, 0)) log(err(vh.throw, e, 80, 1, 0)) log(err(vh.throw, e, nan, 0, 0)) log(err(vh.throw, e))
        local l = vh.lines() log(#l, l[1].say, l[1].name, l[1].number, l[1].heard))");
    check("weapon and bone as numbers, nil for nobody", has(out, "2864434397\tnil\t77\tnil"), out);
    check("the last line with its name", has(out, std::to_string(vhspeech::half("generic_greet")) + "\tgeneric_greet"), out);
    check("a line nobody has a name for", has(out, "true\t305419896\tnil"), out);
    check("only the lowest byte says that a line was ended", has(out, "false\tfalse\tfalse\tnil\t1"), out);
    check("80 m/s", has(out, "true\ttrue") && has(out, "vh.throw: at most 80 m/s") && has(out, "vh.throw, argument 2"), out);
    check("somebody that is no entity", has(out, "vh.weapon, argument 1: an entity or nil, not 5"), out);
    check("the lines there are", has(out, std::to_string(std::size(vhspeech::kLines)) + "\tgreet\tgeneric_greet\t"), out);
    weaponSays = 0x100;
    r.game.natives.erase(0x56C92433B5671DD7ull);
    r.game.natives[0xA05C61368D6F8DCAull] = [](const uint64_t*, int) { return yes(1); };
    is("the game says no weapon; the other way to hear somebody", r.run("local e = vh.aimed_entity() log(vh.weapon(e), vh.speaking(e))").substr(out.size() + 1), "nil\ttrue");
}
void voices() {
    Rig r;
    std::vector<uint64_t> block;
    r.game.natives[0xD72BDB9D71FB0122ull] = [&](const uint64_t* c, int count) {
        const uint64_t* b = reinterpret_cast<const uint64_t*>(c[2]);
        block.assign(b, b + 4);
        return yes(count == 3 && c[0] == 5 && c[1] == 6);
    };
    std::string out = r.run(R"(local e = vh.aimed_entity() log(vh.say(e, 'greet', 3)) log(vh.say(nil, 'greet')) log(vh.say(e, 0)) log(err(vh.say, e, 'no line')) log(err(vh.say, e, 'greet', 0)) log(err(vh.say, e, 'greet', 100)) log(err(vh.say, e))
        for i = 2, 8 do assert(vh.say(e, 5) == true) end log(vh.say(e, 5)))");
    check("a line is said", out.compare(0, 4, "true") == 0 && !block.empty() && block[2] == 5, out);
    check("nobody, and no line", has(out, "false\tnobody, or no line false\tnobody, or no line"), out);
    check("a line and a take there are not", has(out, "vh.say: \"no line\" is not a line") && has(out, "vh.say, argument 3: a take from 1 to 99, or -1 for any, not 0") && has(out, "vh.say, argument 2: a text"), out);
    check("eight a second over all mods", has(out, "false\ttoo many lines at once"), out);
}
void things() {
    Rig r;
    r.game.natives[0x42E65B68B32C7387ull] = [](const uint64_t* c, int count) {
        const Entity e = *reinterpret_cast<const Entity*>(c[0]);
        return yes(count == 1 && c[0] % 16 == 0 && e.a == 5 && e.b == 6);
    };
    r.run("local e = vh.aimed_entity() log(vh.delete(e), vh.release(e), vh.delete(nil)) vh.after(5, function() log(vh.delete(e), vh.delete(e)) end) vh.after(50, function() log(vh.release(e), vh.release(e)) end)");
    is("not made by this mod", r.said("m"), "false\tfalse\tfalse");
    r.find("m")->spawned = {{1, 1}, {5, 6}};
    r.tick();
    is("deleted once", r.said("m"), "false\tfalse\tfalse true\tfalse");
    r.find("m")->spawned.push_back({5, 6});
    r.tick(60);
    check("given back once", has(r.said("m"), "true\tfalse true\tfalse") && last(r.game.asked) == "release 5" && r.find("m")->spawned.size() == 1, r.said("m"));
}

// ---- the map ------------------------------------------------------------------------------------------------------------------
std::string colourCall(int id, uint32_t number) {
    char b[40];
    snprintf(b, sizeof b, "look %d 2 %08X", id, number);
    return b;
}
// Each word gives the game the number of the table. A word whose number is not known yet does not reach the game, and the answer is false:
// the colour is not on the marker. The log tells it once.
void colours() {
    std::set<std::string> words;
    std::set<uint32_t> numbers;
    size_t known = 0;
    for (const auto& c : vhmarker::kColours) {
        words.insert(c.word);
        if (c.modifier) numbers.insert(c.modifier), ++known;
    }
    check("the ten words", words == std::set<std::string>{"red", "green", "light_blue", "yellow", "gold", "orange", "purple", "pink", "white", "grey"} && std::size(vhmarker::kColours) == 10);
    check("no number twice", numbers.size() == known);
    // The inline functions of the header may come from any .cpp, and vh.marker_colour counts from the start of the table to what they give back.
    check("one table for the whole program", vhmarker::kColours == coloursSeenElsewhere());
    const std::string open = vhmarker::withoutNumber();
    check("the words without a number are named", open.empty() == (known == 10) && (known || open == "red, green, light_blue, yellow, gold, orange, purple, pink, white, grey"), open);
    check("no such word: no number", !vhmarker::colourNamed("beige") && !vhmarker::colourNumber(""));
    if (!open.empty()) printf("OPEN: no number in menu/marker_colours.h for %s\n", open.c_str());
    Rig r;
    std::string code = "local id = vh.marker_add({x = 1, y = 2, z = 3}) ";
    code += "vh.marker_colour(id, 0x4A03AC42) ";
    std::vector<std::string> wanted = {colourCall(11, 0x4A03AC42)};
    for (int round = 0; round < 2; ++round)
        for (const auto& c : vhmarker::kColours) {
            code += std::string("log('") + c.word + "', vh.marker_colour(id, '" + c.word + "')) ";
            if (c.modifier) wanted.push_back(colourCall(11, c.modifier));
        }
    const std::string out = r.run(code + "log('no marker', vh.marker_colour(id + 1, 'red')) log(err(vh.marker_colour, 'a', 'red'))");
    check("each word gives the number of the table; without one the game is not asked, and the marker keeps what it has", r.game.asked == wanted, last(r.game.asked));
    for (const auto& c : vhmarker::kColours) check("true only for a colour that is on the marker", has(out, std::string(c.word) + (c.modifier ? "\ttrue" : "\tfalse")), c.word + (": " + out));
    check("a marker that is not there; no number of one", has(out, "no marker\tfalse") && has(out, "vh.marker_colour, argument 1"), out);
    for (const auto& c : vhmarker::kColours) {
        const std::string line = std::string("the colour ") + c.word + " is not known";
        const auto told = std::count_if(r.game.lines.begin(), r.game.lines.end(), [&line](const std::string& l) { return has(l, line); });
        check("a number that is missing is told once", told == (c.modifier ? 0 : 1), c.word);
    }
}
void map() {
    Rig r;
    std::string out = r.run(R"(
        local at = {x = 1, y = 2, z = 3} a = vh.marker_add(at) b = vh.marker_add(at, 'objective') vh.marker_add(at, 'friendly') vh.marker_add(at, 'safehouse') vh.marker_add(at, 0x1234) vh.marker_add(at, 0) vh.marker_add(at, -1)
        c = vh.marker_add_for(vh.aimed_entity()) log(math.type(a), vh.marker_add_for(nil), vh.marker_add_for(nil, 'friendly'))
        log(err(vh.marker_add, at, 'nonsense')) log(err(vh.marker_add, at, true)) log(err(vh.marker_add, nil)) log(err(vh.marker_add, {x = 1, z = 2})) log(err(vh.marker_add_for, 5))
        log(vh.marker_move(a, {x = 9, y = 9, z = 9}), vh.marker_name(a, 'Place'), vh.marker_name(a, 0xFFFFFFFF), vh.marker_sprite(a, 'x'), vh.marker_colour(a, 0x4A03AC42), vh.marker_colour(a), vh.marker_colour(a, 0), vh.marker_scale(a, 10))
        log(vh.marker_scale(a, 0), vh.marker_scale(a, 10.1), vh.marker_scale(a, nan), vh.marker_scale(a, -1))
        log(err(vh.marker_colour, a, 'beige')) log(err(vh.marker_colour, a, true)) log(err(vh.marker_name, a)) log(err(vh.marker_scale, a)) vh.emit('mine', a)
        vh.after(50, function() log(vh.marker_remove(a), vh.marker_remove(a), vh.marker_move(a, at), vh.marker_name(a, 'x'), vh.marker_colour(a, 'red'), vh.marker_sprite(a, 'x'), vh.marker_scale(a, 1)) end))");
    const uint32_t way = 0x85C4987B;
    check("the styles by their names, as a number, and the usual one", r.game.styles == std::vector<uint32_t>{way, 0x1857A152, lh::joaat("blip_style_friendly"), lh::joaat("blip_style_safehouse"), 0x1234, way, 0xFFFFFFFF, way});
    check("for somebody; nobody: none", r.game.markers.size() == 8 && r.game.markers.rbegin()->second.first.a == 5 && has(out, "integer\tnil\tnil"), out);
    check("a style, a place and somebody there are not", has(out, "vh.marker_add, argument 2: \"waypoint\", \"friendly\"") && has(out, "not \"nonsense\"") && has(out, "not true") && has(out, "vh.marker_add, argument 1: a table with x, y and z, not nil") && has(out, "a number is missing in .y") && has(out, "vh.marker_add_for, argument 1: an entity or nil"), out);
    check("changed", has(out, "true\ttrue\ttrue\ttrue\ttrue\ttrue\ttrue\ttrue"), out);
    const auto& q = r.game.asked;
    check("a text by its hash, a number as it is", q[1] == "marker to 11 9" && q[2].substr(10) == [] { char b[16]; snprintf(b, sizeof b, "%08X", lh::joaat("Place")); return std::string(b); }() && q[3] == "look 11 0 FFFFFFFF", q[2]);
    check("a colour, and the style's own", q[5] == "look 11 2 4A03AC42" && q[6] == "look 11 2 00000000" && q[7] == q[6] && q[8] == "size 11 10", q[7]);
    check("above 0, up to 10", has(out, "false\tfalse\tfalse\tfalse") && last(q) == "size 11 10", last(q));
    check("a colour there is not; no name, no size", has(out, "vh.marker_colour, argument 2: red, green, light_blue") && has(out, "not \"beige\"") && has(out, "vh.marker_name, argument 2: a text or the hash of one, not nothing") && has(out, "vh.marker_scale, argument 2"), out);
    r.tick(60);
    check("removed once; after that it is nobody's", has(r.said("m"), "true\tfalse\tfalse\tfalse\tfalse\tfalse\tfalse"), r.said("m"));
    check("the others stand", r.game.markers.size() == 7);
    r.mod("thief", "vh.on('mine', function(_, id) id = id + 1 log(vh.marker_move(id, {x = 0, y = 0, z = 0}), vh.marker_remove(id), vh.marker_name(id, 'x'), vh.marker_sprite(id, 'x'), vh.marker_colour(id, 'red'), vh.marker_scale(id, 1), vh.marker_remove(id + (1 << 32))) end)");
    r.game.asked.clear();
    r.load();
    r.tick();
    is("the markers of another mod", r.said("thief"), "false\tfalse\tfalse\tfalse\tfalse\tfalse\tfalse");
    r.host->loadAll((r.folder.path() / "nothing").wstring());
    check("they go with their mod", r.game.markers.empty(), std::to_string(r.game.markers.size()));
    r.game.answers = false;
    check("the game made none", has(r.run("log(vh.marker_add({x = 1, y = 2, z = 3}), vh.marker_add_for(nil), 'none')"), "nil\tnil\tnone") && r.find("m")->state->markers.empty(), r.said("m"));
}

// ---- drawing ------------------------------------------------------------------------------------------------------------------
void drawing() {
    Rig r;
    std::string out = r.run(std::string(kLong) + R"(
        vh.draw_rect(0.1, 0.2, 0.3, 0.4, 0xFF00FF80) vh.draw_text(long, 0.5, 0.6, 0.02, 0xFFFFFFFF) vh.draw_text(12, 0, 0, 0.1, -1, 9) vh.draw_mark(0.1, 0.1, 0.05, 90, 0x01020304) vh.draw_arrow(0.1, 0.2, 0.3, 45) vh.draw_arrow(0.1, 0.2, 0.3, 45, 7)
        log(vh.draw_icon('bank', 0.1, 0.2, 0.5, 1, 2), vh.draw_icon('nonsense', 0.1, 0.2, 0.5, 1)) log(vh.world_to_screen(1, 2, 3)) log(vh.world_to_screen(1, 2, -3))
        log(vh.draw_icon('bank', nan, 0, 0.1, 1), vh.draw_icon('bank', 0, 0, 0, 1), vh.draw_icon('bank', 0, 0, 0.51, 1))
        for _, bad in ipairs{nan, inf} do vh.draw_rect(bad, 0, 1, 1, 1) vh.draw_text('x', bad, 0, 0.1, 1) vh.draw_mark(bad, 0, 0.1, 0, 1) vh.draw_arrow(0, bad, 0.1, 0) vh.draw_arrow(0, 0, 0.1, bad) vh.draw_arrow3d(1, bad, 3, 4) vh.draw_arrow3d(1, 2, 3, bad) end
        vh.draw_rect(0, 0, 0, 1, 1) vh.draw_rect(0, 0, 1, -1, 1) vh.draw_text('x', 0, 0, 0.2, 1) vh.draw_text('', 0, 0, 0.1, 1) vh.draw_mark(0, 0, 0.5, 0, 1) vh.draw_arrow(0, 0, 0, 0) vh.draw_arrow(0, 0, 0.5, 0)
        vh.draw_arrow3d(1, 2, 3, 4) vh.draw_arrow3d(1, 2, 3, 4, {size = 2, opacity = 0.5, pitch = 5, height = 1.5, lead = 9, color = 'pink', turn = true, hover = 1, light = false, style = 'arrow'}) vh.draw_arrow3d(1, 2, 3, 4, {size = nan, lead = nan, color = 'beige', style = 'line'})
        log(err(vh.draw_text, 'x', 0, 0, 0.02, 'red')) log(err(vh.draw_rect, 'x', 0, 0, 0, 0)) log(err(vh.draw_arrow3d)) log(err(vh.draw_icon, nil, 0, 0, 0, 0)))");
    const auto& s = r.game.shapes;
    if (!check("only what has a place and a size", s.size() == 8, std::to_string(s.size()) + " " + out)) return;
    check("a box", s[0].what == "rect" && s[0].rgba == 0xFF00FF80 && s[0].numbers == std::vector<float>{0.1f, 0.2f, 0.3f, 0.4f});
    check("a text: 120 bytes, at the left", s[1].what == "text" && cut(s[1].text, 120) && s[1].align == 0 && s[1].rgba == 0xFFFFFFFF && s[1].numbers[2] == 0.02f);
    check("a number as a text; only the low half of a colour; three ways to stand", s[2].text == "12" && s[2].rgba == 0xFFFFFFFF && s[2].align == 2);
    check("a mark and arrows", s[3].what == "mark" && s[3].rgba == 0x01020304 && s[3].numbers[3] == 90.f && s[4].what == "arrow" && s[4].numbers[4] == 1.f && s[5].numbers[4] == 1.f);
    check("symbols", s[6].text == "bank" && s[6].rgba == 1 && s[6].plate == 2 && s[7].plate == 0 && has(out, "true\tfalse") && has(out, "false\tfalse\tfalse"), out);
    check("a place on the screen, and none", has(out, " 0.1") && has(out, " nil "), out);
    const auto& a = r.game.arrows;
    check("solid arrows: 3 of 7", a.size() == 3, std::to_string(a.size()));
    if (a.size() != 3) return;
    check("as they come", a[0].size == 1.f && a[0].opacity == 1.f && a[0].height == 1.f && a[0].pitch == 0.f && a[0].style == 0 && a[0].color == 0 && a[0].lead == 0 && !a[0].turn && a[0].heading == 4.f);
    check("with everything", a[1].size == 2.f && a[1].opacity == 0.5f && a[1].pitch == 5.f && a[1].height == 1.5f && a[1].lead == 2 && a[1].color == 3 && a[1].turn && a[1].hover && !a[1].light && a[1].style == 1);
    check("what is no number or no name counts as left out", a[2].size == 1.f && a[2].lead == 0 && a[2].color == 0 && a[2].style == 0);
    check("refusals name the argument", has(out, "vh.draw_text, argument 5: a whole number, not \"red\"") && has(out, "vh.draw_rect, argument 1") && has(out, "vh.draw_arrow3d, argument 1") && has(out, "vh.draw_icon, argument 1: a text"), out);
}

// ---- what is shown when (hud_scene.h) -------------------------------------------------------------------------------------------
void scenes() {
    Rig r;
    is("not known yet: nil", r.run("log(vh.scene(), 'none')"), "nil\tnone");
    r.game.sceneWord = "wanted";
    const std::string out = r.run("local word, way = vh.scene() log(word, way) vh.on('scene', function(_, v) log(v.now, v.was, v.way) end)");
    check("the situation, and how you move", has(out, "wanted\tdriving"), out);
    check("who listens for changes has asked, too", r.game.sceneAsked == 3, std::to_string(r.game.sceneAsked));
    r.game.drawers.clear();
    const std::string drawn = r.run(R"lua(
        vh.draw_rect(0, 0, 0.1, 0.1, 1) load("vh.draw_mark(0.5, 0.5, 0.1, 0, 1) vh.draw_as('warning') pcall(vh.draw_text, 'x', 0, 0, 0.1, 1)", "=threat-arrows")()
        load("vh.draw_arrow3d(1, 2, 3, 4)", "@other/file.lua")() log(err(vh.draw_as, 'loud')) log(err(vh.draw_as)))lua");
    const std::string who = r.find("m")->folder;
    check("a drawing knows its mod, or the part of a bundle", r.game.drawers == std::vector<std::string>{who, "threat-arrows", "threat-arrows as warning", "threat-arrows", who, who + " as loud"}, last(r.game.drawers));
    check("an unknown kind is refused", has(drawn, "not \"loud\"") && has(drawn, "vh.draw_as, argument 1"), drawn);
}

// ---- for all of them ----------------------------------------------------------------------------------------------------------
void offAndMissing() {
    int open = 0, count = 0;
    for (const lh::ApiChapter& chapter : {lh::panelsApi(), lh::worldApi(), lh::mapApi(), lh::drawApi()})
        for (size_t i = 0; i < chapter.count; ++i) ++count, open += chapter.first[i].run == lh::laterOn;
    check("68 functions, all written", !open && count == 68, std::to_string(open) + " open of " + std::to_string(count));

    // A mod that fails calls everything once more in its clean-up of a table (__gc runs when it is off already).
    Rig r;
    r.game.around = {{5, 6}};
    r.mod("m", R"(
        local e, at, tab = vh.aimed_entity(), {x = 1, y = 2, z = 3}, {left = 'x', text = 'x', id = 'x', options = {'a'}, on_use = print, view = print}
        local calls = {
            {'note', 'x'}, {'task_line', 'x', tab}, {'prompt', tab}, {'talk', tab}, {'call', tab}, {'decide', tab}, {'note_close', 1}, {'note_keys'}, {'guide', {'x'}}, {'meter', 'x', 'x', 1}, {'dim', 1},
            {'phone_app', tab}, {'phone_remove', 'x'}, {'phone_badge', 'x', 1}, {'phone_open', 'x'}, {'delete', e}, {'release', e}, {'throw', e, 0, 0, 0}, {'aimed_entity'}, {'nearby_people'}, {'nearby_vehicles'}, {'road_near', at},
            {'street', at}, {'gps_route'}, {'doors_near', 1, 2, 3}, {'door_lock', 1, true}, {'weapon', e}, {'hit_bone', e}, {'wears', e}, {'outfit', e}, {'story_person', e}, {'say', e, 5}, {'speaking', e}, {'last_line', e}, {'hush', e},
            {'cash'}, {'bank'}, {'cash_add', 1}, {'cash_take', 1}, {'bank_add', 1}, {'bank_take', 1}, {'give_item', 1}, {'take_item', 1}, {'mission'}, {'units'}, {'scene'}, {'speedometer_cruise'}, {'marker_add', at}, {'marker_add_for', e},
            {'marker_move', 1, at}, {'marker_remove', 1}, {'marker_name', 1, 'x'}, {'marker_sprite', 1, 'x'}, {'marker_colour', 1}, {'marker_scale', 1, 1}, {'world_to_screen', 1, 2, 3}, {'draw_as', 'warning'}, {'draw_rect', 0, 0, 1, 1, 1}, {'draw_text', 'x', 0, 0, 0.1, 1},
            {'draw_icon', 'bank', 0, 0, 0.1, 1}, {'draw_mark', 0, 0, 0.1, 0, 1}, {'draw_arrow', 0, 0, 0.1, 0}, {'draw_arrow3d', 1, 2, 3, 4}}
        local function all(wanted)
            local n = 0
            for _, c in ipairs(calls) do local said = err(vh[c[1]], table.unpack(c, 2)) if said:find('this mod is off', 1, true) then n = n + 1 elseif wanted then log('NOT REFUSED ' .. c[1] .. ': ' .. said) end end
            for _, c in ipairs{{'hint', 'x'}, {'tip', 'x'}, {'toast', 'x'}, {'clear', 1}} do if err(vh.hud[c[1]], c[2]):find('this mod is off', 1, true) then n = n + 1 elseif wanted then log('NOT REFUSED hud.' .. c[1]) end end
            log(#calls + 4, n)
        end
        all(false) keep = setmetatable({}, {__gc = function() all(true) end}) error('ends here'))");
    r.load();
    r.game.lines.clear();
    r.host->loadAll((r.folder.path() / "nothing").wstring());
    is("a mod that is off is refused everywhere", r.said("m"), "67\t67");
    check("and leaves nothing behind", vhmeter::all().empty() && r.game.standing.empty() && r.game.apps.empty() && r.game.markers.empty());
}
void underTest() {  // money, panels and job lines of the mod under test
    Rig r;
    r.run("id = 0 vh.phone_app{id = 'a', view = function() end}");
    std::string why;
    const std::string test = R"(
        T.case("panels", function()
            vh.note{title = "Shop", text = "Bread", amount = "$3"} T.ok("a note", T.told("Shop: Bread $3"))
            vh.task_line("j", {left = "L", mid = "M", right = "R", progress = 0.5}) T.ok("a job", T.task("j") == "L | M | R") vh.task_line("j") T.ok("over", T.task("j") == nil)
            local got local id = vh.prompt{text = "Open", price = "$5", on_use = function() got = "used" end} T.answer("use") T.ok("a prompt", got == "used") vh.note_close(id)
            vh.decide{title = "Sure", on_answer = function(id) got = id end} T.answer("yes") T.ok("decide has a yes", got == "yes")
            vh.call{text = "Come", yes = "Ja", on_answer = function(id, w) got = tostring(id) .. w end} T.ok("a call", T.panel().options[1].text == "Ja") T.answer(nil, "timeout") T.ok("no answer", got == "niltimeout")
            id = vh.talk{text = "x", options = {"a"}} vh.note_close(id) T.ok("closed", T.panel() == nil)
        end)
        T.case("purse", function()
            T.purse(100, 200) T.ok("its own", vh.cash() == 100 and vh.bank() == 200) T.ok("moves", vh.cash_add(5) and vh.cash_take(50) and vh.bank_take(200) and not vh.bank_take(1) and vh.cash() == 55 and vh.bank() == 0)
            T.ok("bag", vh.give_item(9, 3) and vh.take_item(9) and T.bag(9) == 2)
        end))";
    if (!check("the test starts", r.host->testStart(0, "@m/main.lua", "m", test, "", &why), why)) return;
    for (int i = 0; i < 400 && r.host->tap.busy; ++i) r.tick(50);
    int bad = 0;
    std::string failed;
    for (const auto& s : r.host->tap.said) if (s.verdict == 1) ++bad, failed += s.name + " (" + s.detail + ") ";
    check("panels, purse and bag of a test", !r.host->tap.busy && !bad && r.host->tap.said.size() == 11, std::to_string(r.host->tap.said.size()) + " " + failed + r.host->tap.error);
    check("nothing of it reached the game but the job line", r.game.asks.empty() && r.game.prompts.empty() && r.game.tasks.size() == 1 && r.game.asked.empty() && r.game.notes.size() == 1);
}

}  // namespace

int main() {
    SetConsoleOutputCP(CP_UTF8);
    notes(), jobs(), prompts(), questions();
    hints(), guides(), meters(), darkness();
    phoneApps(), phonePages();
    around(), route(), doors(), clothes(), money(), roads(), people(), voices(), things();
    colours(), map(), drawing(), scenes();
    offAndMissing(), underTest();
    return vtest::finish("luaworldtest");
}
