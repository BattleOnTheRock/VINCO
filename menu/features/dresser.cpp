#include "dresser.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../game/goods.h"
#include "../host.h"

namespace vinco::dresser {
namespace {

// ---- The game's natives used here -------------------------------------------------------------------------------------
Vector3 coordsOf(Entity e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }         // GET_ENTITY_COORDS
bool exists(Entity e) { return e.valid() && vh::invoke<BOOL>(0xD1F0E9882BD42914ull, e) != FALSE; }  // DOES_ENTITY_EXIST
bool gone(Entity e) { return !exists(e) && vinco::lastCall == VINCO_CALL_DONE; }                    // for certain, not only no answer
bool dead(Entity e) { return vh::invoke<BOOL>(0x18AFB44582A4E077ull, e) != FALSE; }                 // IS_ENTITY_DEAD
uint64_t modelOf(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }               // GET_ENTITY_MODEL
float headingOf(Entity e) { return vh::invoke<float>(0x91D0AAF83DCF226Aull, e); }                   // GET_ENTITY_HEADING, radians
bool loadingScreen() { return vh::invoke<BOOL>(0x6F9A64F38E2B40A7ull) != FALSE; }                   // GET_IS_LOADING_SCREEN_ACTIVE
void outOfSight(Ped p) {  // nobody sees him, nothing touches him, he reacts to nothing
    vh::invoke<void>(0xF7D1A79123E63D77ull, p, TRUE, TRUE);          // SET_ENTITY_AS_MISSION_ENTITY: the game does not take him away
    vh::invoke<void>(0x37B27ED0E86B4B03ull, p, FALSE);               // SET_ENTITY_VISIBLE
    vh::invoke<void>(0xF6BAC47309907DF6ull, p, FALSE, FALSE, FALSE);  // SET_ENTITY_COLLISION
    vh::invoke<void>(0x294E68AB82610485ull, p, TRUE);                // FREEZE_ENTITY_POSITION
    vh::invoke<void>(0x3BD903475A3C78C9ull, p, TRUE);                // SET_ENTITY_INVINCIBLE
    vh::invoke<void>(0x9268240B607556B2ull, p, TRUE);                // SET_BLOCKING_OF_NON_TEMPORARY_EVENTS
}

// ---- What goes on -----------------------------------------------------------------------------------------------------
enum class What { none, piece, look, clothes, own, set, read };
enum class Phase { person, dress, read, look, put, settle, watch };  // person to read: the hidden person; look: a whole look on you; from put on: your clothes change
struct Want {
    std::optional<game::Key> key;  // nothing: the game does not know the piece right now
    uint32_t goods = 0, variant = 0;
    bool on = false;
    bool kit = false, found = false;  // kit: it began without a key, so it is known only while a look that has it is in memory
    uint64_t again = 0;  // the game did not take it: tried once more then
    uint64_t with = 0;   // another look than the noted one that the game may know it by: held as well
};
struct Asked {  // a look that was asked for: in a search, or because it is noted for a piece
    uint64_t model;
    std::optional<game::Key> look;  // nothing: could not be read
    uint64_t in = 0;                // since when its files are there, 0: not yet. They may come long after its turn
};
struct Search {  // for pieces of a set whose origin nobody knows: the uniforms are asked for one after the other, until the game knows the piece
    std::vector<Asked> asked;
    std::vector<Asked> noted;    // looks noted for a piece, asked for from the beginning: they may come long after the search has begun
    std::size_t turn = 0;        // which of them has its turn, once `at` is set
    uint64_t since = 0, at = 0;  // the whole search, this turn
    bool over = false;
};
struct Task {
    What what = What::none;
    Phase phase = Phase::person;
    bool quiet = false, background = false;  // background: for mods. Gives way to the player
    std::string name;
    uint64_t model = 0;
    int look = 0;
    Ped you{};
    uint64_t yourModel = 0, seen = 0;  // the record of your model; when your body could be read last
    uint32_t kind = 0;
    uint64_t since = 0, next = 0, ask = 0;
    uint32_t ticket = 0;  // the hidden person is under way
    Ped person{};
    std::size_t count = 0;
    std::vector<Piece> pieces;  // that shall be on afterwards
    std::vector<Want> want;     // those of them that exist for your body
    uint64_t began = 0;         // when these began to go on
    Search search;
    game::Load load;
    game::Dress dress;
    std::vector<Ours> queue;  // single pieces: the first one is on its way
    bool back = false;        // they were on before the uniform and go on again after it. One that came off for it is not in Mine::ours until then
};
struct Tidy {  // after clothes came off: the look is built anew, and what comes back with it goes again
    std::vector<uint32_t> off;
    uint64_t build = 0, next = 0;
    int times = 0, clean = 0;
    bool on() const { return !off.empty(); }
};
struct Kit {  // a piece on you that came from the look of a model. The game knows a piece of no shop only while such a look is loaded
    uint32_t goods;  // 0: after a whole look, everything that has no entry of its own
    uint64_t model;
};
struct Mine {  // what is on you from here
    Ped on{};  // the body that wears it
    std::vector<Ours> ours;
    std::optional<On> uniform;
    bool face = false;  // a whole look was on, and your own face is not back yet: clothes and sets over it change nothing about that
    bool set = false;   // a saved set, or a job that ended half way: these are not the clothes "back to your own look" means
    std::vector<uint32_t> rest;  // your own clothes are on, and these the game did not let go of: never to be taken for yours
    std::vector<Kit> kits;       // also of uniforms that others went over, and in a saved set: as long as they are on you
    bool empty() const { return ours.empty() && !uniform && !face && !set; }
};
struct Own {  // what you wear without anything from here
    std::vector<Piece> pieces;  // none: you wore no clothes
    // Those of them that are off because of the menu; what else is missing you took off yourself. Nothing: not looked at yet, so all that
    // are missing count as the menu's doing.
    std::optional<std::vector<uint32_t>> owed;
};
struct Read {  // the pieces of a look for one kind of body
    uint64_t model;
    int look;
    uint32_t kind;
    std::vector<Piece> pieces;
};
struct State {
    Clock clock = nullptr;
    Task task;
    Tidy tidy;
    Mine mine;
    std::vector<Mine> others;  // of bodies you had before without a load in between
    std::map<uint64_t, Own> own;  // by model
    bool ownChanged = false;      // the menu has changed something: what is owed has to be looked at when nothing of it is on any more
    uint64_t ownNext = 0;
    std::map<uint32_t, uint64_t> seenOn;  // pieces of all looks met so far, and whose look it was: a set does not know where its pieces came from
    std::map<uint32_t, std::set<uint64_t>> without;  // pieces, and the uniforms that were in memory and do not have them: not asked again before the next load
    std::vector<uint32_t> late;  // tickets nobody waits for any more
    std::vector<Ped> going;      // hidden people to delete
    uint64_t goingNext = 0;
    int goingTries = 0;          // in a row that left somebody there
    // You
    Ped you{};
    bool loaded = false;
    Mine again;  // to be put on once more, from `due` on
    int againTries = 0;
    uint64_t due = 0, hold = 0;
    // Uniforms
    std::size_t scan = 0;
    std::vector<Found> found;
    std::vector<Uniform> uniforms;
    unsigned version = 1;
    std::map<uint64_t, int> looks;
    std::vector<Read> read;
    // For mods
    Learned learned;
    bool asked = false;
    int tries[3] = {};
    uint64_t learnNext = 0;
} g;
constexpr Job kToLearn[] = {Job::police, Job::tactical, Job::military};

uint64_t now() { return g.clock ? g.clock() : GetTickCount64(); }
void log(const std::string& text) { host::logLine("VINCO: clothes: " + text); }
std::string hex(uint64_t v) {
    char b[24];
    snprintf(b, sizeof b, "0x%08llX", static_cast<unsigned long long>(v));
    return b;
}
std::string number(std::size_t n) { return std::to_string(n); }
constexpr char kUnread[] = "Uniforms: what you wear could not be read right now";
constexpr int kAgainTries = 10;  // after a load, while something cannot be read
void say(bool quiet, const std::string& text) {
    if (!game::ready()) return;  // a fault was told already
    if (quiet) host::logForNotify(text);
    else host::notify(text);
}

// ---- The hidden person ------------------------------------------------------------------------------------------------
void sendAway(Task& t) {
    if (t.ticket) g.late.push_back(std::exchange(t.ticket, 0));
    if (t.person.valid()) g.going.push_back(std::exchange(t.person, Ped{})), g.goingNext = 0, g.goingTries = 0;
}
void tickGoing(uint64_t t) {
    for (std::size_t i = 0; i < g.late.size();) {
        Entity made{};
        const int state = host::spawnPersonState(g.late[i], &made);
        if (state == 1) { ++i; continue; }
        if (state == 2 && made.valid() && !gone(made)) outOfSight(made), g.going.push_back(made), g.goingNext = 0, g.goingTries = 0;
        g.late.erase(g.late.begin() + static_cast<std::ptrdiff_t>(i));
    }
    if (g.going.empty() || t < g.goingNext) return;
    // One that is still there is tried again: twice a second for five seconds, then every five seconds. He stays out of sight meanwhile,
    // and a game that never takes him is not asked for the rest of the session at the first pace.
    constexpr int kQuickTries = 10;
    constexpr uint64_t kLateMs = 5000;
    g.goingNext = t + (g.goingTries < kQuickTries ? kWatchMs : kLateMs);
    g.going.erase(std::remove_if(g.going.begin(), g.going.end(), [](const Ped& p) { return gone(p) || (host::deletePerson(p), gone(p)); }), g.going.end());
    if (g.going.empty()) g.goingTries = 0;
    else if (++g.goingTries == kQuickTries) log("a hidden person that was to go is still there after 5 s: asked for every 5 s now");
}

// ---- Beginning and end ------------------------------------------------------------------------------------------------
bool begun() { return g.task.what != What::none && !g.task.background; }
void drop() {
    Task over = std::move(g.task);
    g.task = Task{};
    sendAway(over);
    tickGoing(now());
}
// May something begin now? Else the answer says why not. `who`: whose sentence it is.
Answer mayBegin(const char* who, game::Body* body) {
    const bool sets = who[0] == 'S';
    if (begun()) return {Outcome::busy, 0, sets ? "Sets: still busy with clothes - a moment" : "Uniforms: still busy - a moment"};
    if (!game::ready())
        return {Outcome::notHere, 0, sets ? "Sets: clothes need game build 1.0.2.1 (the log says what differs)" : "Uniforms: needs game build 1.0.2.1 (the look routines did not match - log)"};
    const Ped you = host::me();
    if (!you.valid() || dead(you)) return {Outcome::refused, 0, std::string(who) + ": no player character right now"};
    const std::optional<game::Body> found = game::bodyOf(you);
    if (!found) return {Outcome::unreadable, 0, "Uniforms: your character could not be read right now"};
    *body = *found;
    return {Outcome::done, 0, {}};
}
Task& begin(What what, const std::string& name, bool quiet, const game::Body& body) {
    drop();  // at most something in the background
    Task& t = g.task;
    t.what = what, t.name = name, t.quiet = quiet;
    t.you = host::me(), t.yourModel = body.model, t.kind = body.kind;
    t.since = t.next = t.ask = t.seen = now();
    return t;
}
void beginPiece(std::vector<Ours> queue, bool quiet, const game::Body& body, bool back = false) {
    const std::string name = queue.front().name;
    Task& t = begin(What::piece, name, quiet, body);
    t.queue = std::move(queue), t.back = back;
    t.load.begin(t.queue.front().goods, t.queue.front().variant, t.queue.front().model, t.since);
}
void nextPiece(std::vector<Ours> queue, bool quiet, const game::Body& body, bool back) {  // the end of something, or the next one of a list
    if (queue.empty()) drop();
    else beginPiece(std::move(queue), quiet, body, back);
}
void fail(const std::string& text) {
    say(g.task.quiet || g.task.background, text);
    drop();
}

// ---- What you wear and wore -------------------------------------------------------------------------------------------
bool onYou() { return !g.mine.empty() && g.mine.on == host::me(); }
bool isOneOf(const std::vector<uint32_t>& goods, uint32_t one) { return std::find(goods.begin(), goods.end(), one) != goods.end(); }
template <class T, class F>
void eraseIf(std::vector<T>& all, F&& which) {
    all.erase(std::remove_if(all.begin(), all.end(), which), all.end());
}
void unlist(std::vector<Ours>& all, uint32_t goods) {
    eraseIf(all, [goods](const Ours& o) { return o.goods == goods; });
}
std::vector<Piece> yoursOf(const std::vector<Piece>& all) {  // the clothes without those from here that are on their way off, or that the game keeps
    std::vector<Piece> have = clothesOf(all);
    eraseIf(have, [](const Piece& p) { return isOneOf(g.tidy.off, p.goods) || (g.mine.on == host::me() && isOneOf(g.mine.rest, p.goods)); });
    return have;
}
std::string listed(const std::vector<uint32_t>& goods) {
    std::string text;
    for (const uint32_t one : goods) text += " " + hex(one);
    return text;
}
// `all`: also those the game does not know now. Somebody who wears them stands behind you while a uniform goes on, so what it does not
// know then has no version for your body. Pieces of a set or of your own clothes were on this body, and only have to become known again.
std::vector<Want> wanted(const std::vector<Piece>& pieces, const game::Body& body, bool all) {
    std::vector<Want> want;
    std::optional<std::vector<Piece>> have;
    for (const Piece& p : pieces) {
        Want w{game::keyOf(body, p.goods, p.variant), p.goods, p.variant};
        if (!w.key) {
            if (!all) continue;
            if (!have) have = game::worn(host::me()).value_or(std::vector<Piece>{});
            w.kit = true;
            w.on = std::any_of(have->begin(), have->end(), [&p](const Piece& h) { return h.goods == p.goods && h.variant == p.variant; });
        }
        want.push_back(w);
    }
    return want;
}
uint64_t whoseLook(uint32_t goods) {  // 0: not known
    const auto at = g.seenOn.find(goods);
    return at == g.seenOn.end() ? 0 : at->second;
}
void askLook(uint64_t model) {  // with it in memory the game knows the pieces of the model
    if (const std::optional<game::Key> look = game::keyOfLook(model, 0)) game::fetch(*look);
}
void addOnce(std::vector<uint64_t>& models, uint64_t model) {
    if (model && std::find(models.begin(), models.end(), model) == models.end()) models.push_back(model);
}

// ---- Pieces the game would forget -------------------------------------------------------------------------------------
bool hasKit(uint32_t goods) {
    return std::any_of(g.mine.kits.begin(), g.mine.kits.end(), [goods](const Kit& k) { return k.goods == goods; });
}
void noteKit(uint32_t goods, uint64_t model, uint64_t another = 0) {  // it went on and came from the look of these: 0 and 0 say nothing new
    if (!model && !another) return;
    eraseIf(g.mine.kits, [goods](const Kit& k) { return k.goods == goods; });
    for (const uint64_t one : {model, another})
        if (one) g.mine.kits.push_back({goods, one}), g.seenOn[goods] = one, g.hold = 0;
}
// `have` is what you wear now, `fresh` what of it has just gone on.
void sortKits(const std::vector<Piece>& have, const std::vector<Piece>& fresh) {
    std::vector<Kit>& kits = g.mine.kits;
    const auto whole = std::find_if(kits.begin(), kits.end(), [](const Kit& k) { return !k.goods; });
    if (whole != kits.end()) {  // what is left of the whole look stands by itself from now on
        const uint64_t model = whole->model;
        for (const Piece& p : clothesOf(have))
            if (!hasKit(p.goods)) kits.push_back({p.goods, model}), g.seenOn.emplace(p.goods, model);
    }
    eraseIf(kits, [&](const Kit& k) { return !isIn(have, k.goods) && !isIn(fresh, k.goods); });
}
void wholeLookGoes() {  // for another one or your own: a saved set can bring a piece of it back later, so whose it was has to be known
    if (!hasKit(0)) return;
    if (const std::optional<std::vector<Piece>> have = game::worn(host::me())) sortKits(*have, {});
}
void onAgain(uint32_t goods) {  // it may have come off a moment ago
    eraseIf(g.tidy.off, [goods](uint32_t one) { return one == goods; });
}
void endTidy(const std::vector<uint32_t>& kept) {  // what came off is gone for good, but for these: the game puts them on again and again
    eraseIf(g.mine.kits, [&kept](const Kit& k) { return isOneOf(g.tidy.off, k.goods) && !isOneOf(kept, k.goods); });
    if (!kept.empty()) g.hold = 0;
    g.tidy = Tidy{};
}

// Your own clothes, as long as what you wear can be read: without that the uniform would stay on under them. Null: the look of your
// character is all there is.
const std::vector<Piece>* ownThatCanGoOn(uint64_t model) { return game::resting() ? nullptr : ownClothes(model); }
void put(std::vector<Piece> pieces, const game::Body& body, uint64_t t) {  // the task goes on with these
    Task& task = g.task;
    task.want = wanted(pieces, body, task.what != What::clothes);
    task.pieces = std::move(pieces);
    task.phase = Phase::put, task.since = task.next = task.ask = task.began = t;
    g.hold = 0;
}
void noteUniform(bool whole) {  // the one of the task is on you
    const Task& t = g.task;
    const Uniform* const uniform = uniformOf(t.model);
    g.mine.on = t.you;
    g.mine.uniform = On{t.name, t.model, t.look, whole, uniform ? uniform->job : Job::other};
    g.mine.face = g.mine.face || whole;
}

// ---- The steps --------------------------------------------------------------------------------------------------------
bool beginPerson(Task& t) {  // behind you, out of the picture
    const Vector3 at = coordsOf(t.you);
    const float heading = headingOf(t.you);
    if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(at.z) || !std::isfinite(heading)) return false;
    constexpr float kBehind = 3.f;
    t.ticket = host::spawnPersonSoon(t.model, Vector3{at.x + std::sin(heading) * kBehind, at.y - std::cos(heading) * kBehind, at.z, 0.f}, heading);
    t.phase = Phase::person;
    return t.ticket != 0;
}
std::string noPerson(const std::string& name) { return "Uniforms: the game did not create " + name + " - try again"; }
std::string noLook(const std::string& name) { return "Uniforms: " + name + " has no look the game can read right now (try again near a town)"; }

void stepPerson(uint64_t now) {
    Task& t = g.task;
    if (t.ticket) {
        Entity made{};
        const int state = host::spawnPersonState(t.ticket, &made);
        if (state == 1 && now - t.since < kPersonMs) return;
        if (state != 1) t.ticket = 0;
        if (state != 2 || !made.valid()) return fail(noPerson(t.name));
        t.person = made;
        outOfSight(made);
    }
    const std::optional<game::Key> look = game::keyOfLook(t.model, static_cast<uint32_t>(t.look));
    if (!look) {  // the record of the model may follow the person
        if (now - t.since >= kPersonMs) fail(noLook(t.name));
        return;
    }
    t.dress.begin(*look, now);
    t.phase = Phase::dress;
}
void stepDress(uint64_t now) {
    Task& t = g.task;
    if (!exists(t.person)) return fail("Uniforms: the stand-in is gone - try again");
    const std::optional<game::Body> body = game::bodyOf(t.person);
    if (!body) {  // not finished yet; the hidden person counts for the time as well
        if (now - t.since >= kPersonMs + game::kLookMs) fail("Uniforms: the look could not be read - try again");
        return;
    }
    switch (t.dress.step(*body, now)) {
    case game::Dress::Step::waiting: return;
    case game::Dress::Step::noFiles: return fail("Uniforms: the look's files did not load - try again");
    case game::Dress::Step::refused: return fail("Uniforms: the look could not be read - try again");
    case game::Dress::Step::on: break;
    }
    t.phase = Phase::read, t.since = now, t.next = now + kFirstReadMs, t.count = 0;
}
void keepRead(const Task& t, const std::vector<Piece>& pieces) {
    g.read.erase(std::remove_if(g.read.begin(), g.read.end(), [&](const Read& r) { return r.model == t.model && r.look == t.look && r.kind == t.kind; }), g.read.end());
    if (g.read.size() >= 16) g.read.erase(g.read.begin());
    g.read.push_back({t.model, t.look, t.kind, pieces});
    ++g.version;
}
void stepRead(const game::Body& you, uint64_t now) {
    Task& t = g.task;
    if (now < t.next) return;
    t.next = now + kReadMs;
    if (!exists(t.person)) return fail("Uniforms: the stand-in is gone - try again");
    const std::optional<std::vector<Piece>> all = game::worn(t.person);
    const std::size_t count = all ? all->size() : 0;
    if (!count || count != t.count) {  // still growing
        t.count = count;
        if (now - t.since >= kReadLimitMs) fail("Uniforms: the uniform's pieces could not be read (log)");
        return;
    }
    const std::vector<Piece> clothes = clothesOf(*all);
    const Uniform* const uniform = uniformOf(t.model);
    if (uniform) g.learned.learn(clothes, uniform->job);
    for (const Piece& p : clothes) g.seenOn[p.goods] = t.model;
    std::vector<Piece> fit;
    for (const Piece& p : clothes)
        if (game::keyOf(you, p.goods, p.variant)) fit.push_back(p);
    log(t.name + ", look " + number(static_cast<std::size_t>(t.look) + 1) + ": " + number(count) + " parts, " + number(clothes.size()) + " pieces, of them for your body " + number(fit.size()));
    if (!game::ready()) return;  // a fault: the next tick clears up
    if (!t.background || !fit.empty()) keepRead(t, fit);
    if (t.background) return drop();
    if (clothes.empty()) return fail("Uniforms: " + t.name + " has no separate clothes - use 'Whole look'");
    if (fit.empty()) return fail(std::string("Uniforms: this uniform has no version for your body - try one marked (") + (t.kind ? "woman)" : "man)"));
    if (t.what == What::read) return drop();
    put(clothes, you, now);  // the hidden person stays until all is on: the game knows some pieces only while somebody wears them
}
void lookIsOn(const game::Body& you, uint64_t now) {
    Task& t = g.task;
    g.tidy = Tidy{};  // the look may bring a piece that came off a moment ago
    if (t.what == What::own) {
        const std::vector<Piece>* const own = ownThatCanGoOn(t.model);
        g.mine = Mine{};
        if (own) return g.mine.on = t.you, g.mine.set = true, put(*own, you, now);  // until they are on you wear those of the look, not yours
        log("your character's own look is on");
        return drop();
    }
    noteUniform(true);
    g.mine.kits.clear(), noteKit(0, t.model);
    say(t.quiet, "Uniforms: " + t.name + " on");
    nextPiece(std::exchange(g.mine.ours, {}), true, you, true);  // the look took their place
}
void stepLook(const game::Body& you, uint64_t now) {
    switch (g.task.dress.step(you, now)) {
    case game::Dress::Step::waiting: return;
    case game::Dress::Step::noFiles: return fail("Uniforms: the look did not go on (its files did not load)");
    case game::Dress::Step::refused: return fail("Uniforms: the look did not go on (the game did not take it)");
    case game::Dress::Step::on: return lookIsOn(you, now);
    }
}
void wentOn(uint32_t goods, uint64_t with) {  // the first or the next piece of a uniform, a set or your own clothes
    const Task& t = g.task;
    g.mine.on = t.you, g.mine.set = true;  // from now on you wear a mix, however the job ends
    onAgain(goods);
    if (t.what == What::clothes) return noteKit(goods, t.model);
    if (const uint64_t model = t.what == What::set && !hasKit(goods) ? whoseLook(goods) : 0) noteKit(goods, with, model);
}
void saySearch(std::size_t pieces) {
    const Task& t = g.task;
    if (t.what == What::set) say(t.quiet, "Sets: " + t.name + " - looking for " + number(pieces) + " piece(s) of a uniform, this can take up to a minute");
    else say(t.quiet, "Uniforms: " + t.name + " - looking for " + number(pieces) + " piece(s) of a uniform, this can take up to a minute");
}
bool answered(const Asked& a, uint64_t now) { return a.in && now - a.in >= kKnownMs; }
void lookWhoCame(Search& s, uint64_t now) {
    for (std::vector<Asked>* const list : {&s.noted, &s.asked})
        for (Asked& a : *list)
            if (!a.in && a.look && game::here(*a.look)) a.in = now;
}
void askNoted(Search& s, uint64_t model) {
    auto at = std::find_if(s.noted.begin(), s.noted.end(), [model](const Asked& a) { return a.model == model; });
    if (at == s.noted.end()) {  // one that had its turn already has not come again
        const auto had = std::find_if(s.asked.begin(), s.asked.end(), [model](const Asked& a) { return a.model == model; });
        at = s.noted.insert(at, had == s.asked.end() ? Asked{model, {}} : *had);
    }
    if (!at->look) at->look = game::keyOfLook(model, 0);
    if (at->look) game::fetch(*at->look);
}
bool canHaveIt(uint32_t goods, uint64_t model) {  // that uniform has not been in memory without it
    const auto at = g.without.find(goods);
    return at == g.without.end() || !at->second.count(model);
}
bool worthASearch(uint32_t goods) {
    return g.scan < kCandidates || std::any_of(g.uniforms.begin(), g.uniforms.end(), [goods](const Uniform& u) { return canHaveIt(goods, u.key); });
}
bool searchOn(const game::Body& you, const std::vector<uint32_t>& open, uint64_t now) {  // false: it has ended
    Search& s = g.task.search;
    lookWhoCame(s, now);
    if (s.at) {
        const Asked& last = s.asked[s.turn];
        if (last.in ? !answered(last, now) : now - s.at < kOneLookMs) return true;
    }
    if (now - s.since >= kSearchMs) return false;
    for (const bool woman : {you.kind != 0, you.kind == 0})  // first those with a body like yours
        for (const Uniform& u : g.uniforms) {
            if (u.woman != woman || std::any_of(s.asked.begin(), s.asked.end(), [&u](const Asked& a) { return a.model == u.key; })) continue;
            if (std::none_of(open.begin(), open.end(), [&u](uint32_t goods) { return canHaveIt(goods, u.key); })) continue;
            s.asked.push_back({u.key, game::keyOfLook(u.key, 0)});
            if (!s.asked.back().look) continue;  // not readable now
            game::fetch(*s.asked.back().look);
            s.turn = s.asked.size() - 1, s.at = now;
            return true;
        }
    // In the first seconds of a session the list still grows. And nobody comes after the last one, so it has all of its time: the game may
    // know a piece a moment later than the files are there.
    return g.scan < kCandidates || (s.at && now - s.at < kOneLookMs);
}
// The game knows a piece since this moment: whose look brought it? The one that has its turn, unless one that was asked for before, in the
// search or for another piece of the set, has only just come.
uint64_t whoBrought(Search& s, uint64_t now) {
    if (!s.at) return 0;
    lookWhoCame(s, now);
    const Asked *const last = &s.asked[s.turn], *best = last;
    for (const std::vector<Asked>* const list : {&s.asked, &s.noted})
        for (const Asked& a : *list)
            if (&a != last && a.in && now - a.in <= kKnownMs && a.in >= best->in) best = &a;
    return best->model;
}
// What is noted for a piece may stand in the file of the sets, and a right one must not be lost because its look was slow once. The game
// may also know the piece only because somebody who wears it walks by. So it stays until its look was in memory and the game did not know
// the piece. One whose look cannot be read says nothing for itself: that model may not exist.
bool staysNoted(const Search& s, uint32_t goods, uint64_t now) {
    const uint64_t noted = whoseLook(goods);
    const auto own = std::find_if(s.noted.begin(), s.noted.end(), [noted](const Asked& a) { return a.model == noted; });
    return own != s.noted.end() && (own->in ? now - own->in <= kKnownMs : own->look.has_value());
}
// Pieces the game does not know right now. True: they may still become known. The look a piece was seen on has six seconds for it, as with
// a single piece; stepPut asks for it. After that, or when nobody knows whose it was (a set of an older version), all uniforms are gone through.
bool mayBecomeKnown(const game::Body& you, uint64_t now) {
    Task& t = g.task;
    Search& s = t.search;
    std::vector<uint32_t> open;
    bool waits = false;
    for (const Want& w : t.want) {
        if (w.on || w.key) continue;
        if (whoseLook(w.goods) && (w.found ? now - t.since < kPutLimitMs : now - t.began < game::kPieceMs)) waits = true;
        else if (worthASearch(w.goods)) open.push_back(w.goods);
    }
    if (waits || open.empty() || s.over) return waits;
    const bool first = !s.since;
    if (first) s.since = now;
    const bool goesOn = searchOn(you, open, now);
    if (first && goesOn) {
        saySearch(open.size());
        log(t.name + ": the game does not know these now, looking through " + number(g.uniforms.size()) + " uniforms:" + listed(open));
    }
    if (goesOn) return true;
    s.over = true;
    // Only a look that was in memory says that it does not have a piece. The others are asked again the next time, and only they.
    std::size_t said = 0;
    for (const Asked& a : s.asked) {
        if (!answered(a, now)) continue;
        ++said;
        for (const Want& w : t.want)
            if (!w.on && !w.key && !w.found) g.without[w.goods].insert(a.model);
    }
    const std::size_t silent = s.asked.size() - said;
    log(t.name + ": not found on " + number(said) + " uniforms" + (silent ? ", " + number(silent) + " more did not load" : "") + ":" + listed(open));
    return false;
}
void becameKnown(Want& w, uint64_t now) {
    Task& t = g.task;
    if (w.found) return;
    w.found = true, t.since = now;  // from here on it has the whole time for its files
    const uint64_t model = whoBrought(t.search, now);
    if (!model) return;
    if (model != whoseLook(w.goods) && staysNoted(t.search, w.goods, now)) {
        w.with = model;
        return log(t.name + ": " + hex(w.goods) + " stays noted for the model " + hex(whoseLook(w.goods)) + ", its look is slow. Held too: " + hex(model));
    }
    g.seenOn[w.goods] = model;
    log(t.name + ": " + hex(w.goods) + " belongs to the model " + hex(model) + ", " + number(t.search.asked.size()) + " were asked");
}
void stepPut(const game::Body& you, uint64_t now) {
    Task& t = g.task;
    if (now < t.next) return;
    t.next = now + kStepMs;
    const bool ask = now >= t.ask;
    if (ask) t.ask = now + game::kFetchAgain;
    lookWhoCame(t.search, now);
    std::size_t on = 0;
    std::vector<uint32_t> noFiles, notTaken, notKnown;
    std::vector<uint64_t> looks;
    for (Want& w : t.want) {
        bool fetch = ask;
        if (w.kit && !w.on) {
            const bool knew = w.key.has_value();
            w.key = game::keyOf(you, w.goods, w.variant);
            if (w.key && !knew) becameKnown(w, now), fetch = true;
        }
        if (w.kit && ask && (w.on || w.key || w.found || now - t.began < game::kPieceMs)) addOnce(looks, whoseLook(w.goods)), addOnce(looks, w.with);  // the game has to go on knowing it
        if (!w.on && w.key && game::here(*w.key)) {
            if (now >= w.again) w.on = game::wear(t.you, *w.key), w.again = now + game::kFetchAgain;
            if (w.on) wentOn(w.goods, w.with);
            else notTaken.push_back(w.goods);
        } else if (!w.on && w.key) {
            noFiles.push_back(w.goods);
            if (fetch) game::fetch(*w.key);
        } else if (!w.on) {
            notKnown.push_back(w.goods);
        }
        on += w.on;
    }
    for (const uint64_t model : looks) askNoted(t.search, model);
    if (!notKnown.empty() && mayBecomeKnown(you, now)) return;
    if (on + notKnown.size() < t.want.size() && now - t.since < kPutLimitMs) return;
    if (!notKnown.empty()) log(t.name + ": not known to the game:" + listed(notKnown));
    if (!noFiles.empty()) log(t.name + ": files not in:" + listed(noFiles));
    if (!notTaken.empty()) log(t.name + ": not taken:" + listed(notTaken));
    if (!on && !t.pieces.empty()) return fail("Uniforms: no piece of " + t.name + " went on (log)");
    sendAway(t);
    t.phase = Phase::settle, t.since = now, t.next = now + kSettleMs;
}
void stepSettle(uint64_t now) {
    Task& t = g.task;
    if (now < t.next) return;
    std::vector<Piece> fresh;
    for (const Piece& p : t.pieces)
        if (std::any_of(t.want.begin(), t.want.end(), [&](const Want& w) { return w.on && w.goods == p.goods; })) fresh.push_back(p);
    const std::optional<std::vector<Piece>> have = game::worn(t.you);
    if (!have) {  // one look that fails decides nothing: the old clothes would stay on, and pass for yours later
        t.next = now + kReadMs;
        if (!game::resting() && now - t.since < kReadLimitMs) return;
        log(t.name + ": what you wear could not be read, so nothing comes off");
        if (t.what == What::clothes) noteUniform(false);
        g.tidy = Tidy{};
        return fail(kUnread);
    }
    Leaving old;
    if (t.what == What::clothes) old.off = replacedBy(fresh, *have);
    else old = allOthers(t.pieces, fresh, *have);
    for (const uint32_t goods : old.off) game::takeOff(t.you, goods);
    log(t.name + ": " + number(fresh.size()) + " of " + number(t.pieces.size()) + " pieces on, old ones off " + number(old.off.size()) + listed(old.off) +
        (old.stays.empty() ? "" : ", in the place of missing ones stay" + listed(old.stays)));
    game::build(t.you);
    g.mine.rest = std::move(old.stays);
    sortKits(*have, fresh);
    if (t.what == What::own) eraseIf(g.mine.kits, [&fresh](const Kit& k) { return isIn(fresh, k.goods); });  // the same piece, but yours
    if (t.what == What::clothes) t.queue = g.mine.ours, t.back = true;
    eraseIf(g.mine.ours, [&old](const Ours& o) { return isOneOf(old.off, o.goods); });
    g.tidy = Tidy{};
    g.tidy.off = std::move(old.off), g.tidy.next = now + kWatchMs;
    t.phase = Phase::watch;
}
void sayMissing(std::size_t pieces) {
    const Task& t = g.task;
    if (t.what == What::set) say(t.quiet, "Sets: " + t.name + " on, " + number(pieces) + " piece(s) could not be put on (try near a town)");
    else say(t.quiet, "Uniforms: " + t.name + " on, " + number(pieces) + " piece(s) could not be put on (try near a town)");
}
void stepWatch(const game::Body& you) {  // tickTidy does the work, and goes on with it for a while after the job
    Task& t = g.task;
    if (g.tidy.on() && g.tidy.clean < kCleanLooks) return;
    const std::size_t missing = static_cast<std::size_t>(std::count_if(t.want.begin(), t.want.end(), [](const Want& w) { return !w.on; }));
    if (t.what == What::clothes) {
        const std::size_t without = t.pieces.size() - t.want.size();
        noteUniform(false);
        g.mine.rest.clear();  // what is left under it is yours
        if (missing) sayMissing(missing);
        else say(t.quiet, "Uniforms: " + t.name + (without ? " on, " + number(without) + " piece(s) have no version for you" : std::string(" on")));
        return nextPiece(std::move(t.queue), true, you, true);
    }
    if (missing) sayMissing(missing);
    else if (t.search.since) say(t.quiet, t.what == What::set ? "Sets: " + t.name + " on" : "Uniforms: " + t.name + " on");  // it was told that this takes a while
    Mine now;
    now.on = t.you, now.face = g.mine.face, now.set = t.what == What::set, now.rest = std::move(g.mine.rest), now.kits = std::move(g.mine.kits);
    if (now.set)
        for (const Ours& o : g.mine.ours)
            if (isIn(t.pieces, o.goods)) now.ours.push_back(o);
    g.mine = std::move(now);
    log(t.name + ": on");
    drop();
}
void stepPiece(const game::Body& you, uint64_t now) {
    Task& t = g.task;
    if (now < t.next) return;
    t.next = now + kStepMs;
    const game::Load::Step step = t.load.step(t.you, now);
    if (step == game::Load::Step::waiting) return;
    std::string text = "Uniforms: ";
    switch (step) {
    case game::Load::Step::on: text += t.name + " on"; break;
    case game::Load::Step::noKey: text += t.name + " - the game has no such piece for this body"; break;
    case game::Load::Step::noKit: text += t.name + " - its NPC kit did not load (try near a town)"; break;
    case game::Load::Step::refused: text += "the game refused " + t.name; break;
    case game::Load::Step::late: text += t.name + " did not load within 6 s"; break;
    case game::Load::Step::waiting: break;
    }
    say(t.quiet, text);
    if (!game::ready()) return;
    std::vector<Ours> queue = std::move(t.queue);
    if (step == game::Load::Step::on) {
        remember(queue.front());
        onAgain(queue.front().goods);
    }
    queue.erase(queue.begin());
    nextPiece(std::move(queue), t.quiet, you, t.back);
}
// Something that was asked for and ends before it is on: said, with what to do, or "... on" never comes and nobody knows why.
void stopHalfWay(const char* forLog, const char* why) {
    Task& t = g.task;
    log(t.name + ": stopped, " + forLog);
    say(t.quiet || t.background, (t.what == What::set ? "Sets: " : "Uniforms: ") + t.name + " not finished: " + why + " - choose it again");
    drop();
}
void stepTask(uint64_t now) {
    Task& t = g.task;
    if (host::me() != t.you) return stopHalfWay("you are somebody else now", "you changed character");
    const std::optional<game::Body> you = game::bodyOf(t.you);
    if (!you) {
        if (now - t.seen >= 2000) stopHalfWay("your body cannot be read", "your character could not be read");
        return;
    }
    if (you->model != t.yourModel) return stopHalfWay("your body changed", "your body changed");
    t.seen = now;
    if (t.what == What::piece) return stepPiece(*you, now);
    switch (t.phase) {
    case Phase::person: return stepPerson(now);
    case Phase::dress: return stepDress(now);
    case Phase::read: return stepRead(*you, now);
    case Phase::look: return stepLook(*you, now);
    case Phase::put: return stepPut(*you, now);
    case Phase::settle: return stepSettle(now);
    case Phase::watch: return stepWatch(*you);
    }
}
void tickTidy(uint64_t now) {
    Tidy& tidy = g.tidy;
    const Ped you = host::me();
    if (tidy.build && now >= tidy.build) tidy.build = 0, game::build(you);
    if (!tidy.on() || now < tidy.next) return;
    tidy.next = now + kWatchMs;
    const std::optional<std::vector<Piece>> have = game::worn(you);
    if (!have) {  // no look at all: the next one counts
        if (game::resting()) log("what came back after the build could not be seen"), endTidy(tidy.off);
        return;
    }
    std::vector<uint32_t> back;
    for (const uint32_t goods : tidy.off)
        if (isIn(*have, goods)) back.push_back(goods);
    if (back.empty()) {
        if (++tidy.clean >= kWatchTimes) endTidy({});
        return;
    }
    tidy.clean = 0;
    if (++tidy.times > kWatchTimes) {
        log("the game keeps these pieces on:" + listed(back));
        g.mine.on = you, g.mine.rest.insert(g.mine.rest.end(), back.begin(), back.end());
        return endTidy(back);
    }
    log("still on after the look was built, taken off again:" + listed(back));
    for (const uint32_t goods : back) game::takeOff(you, goods);
}

// ---- You, a load, another body ----------------------------------------------------------------------------------------
void addAgain(const Mine& was, uint64_t now) {  // what was on shall go on once more
    if (was.uniform) g.again.uniform = was.uniform;
    for (const Ours& o : was.ours)
        if (std::none_of(g.again.ours.begin(), g.again.ours.end(), [&](const Ours& have) { return have.goods == o.goods; })) g.again.ours.push_back(o);
    g.due = g.again.empty() ? 0 : now + kAgainMs, g.againTries = 0;
}
// The uniform first; when it has ended, however it did, the pieces. While something cannot be read it is asked again for some seconds.
void putOnAgain(uint64_t now) {
    const bool uniform = g.again.uniform.has_value();
    const std::vector<Ours> pieces = g.again.ours;
    Answer a;
    if (uniform) {
        const On on = *g.again.uniform;
        log("putting " + on.name + " on again");
        a = on.whole ? wearLook(on.key, on.look, on.name, true) : wearClothes(on.key, on.look, on.name, true);
    } else if (!pieces.empty()) {
        log("putting " + number(pieces.size()) + " pieces on again");
        a = wearPieces(pieces, true);
    }
    if (!a.ok() && !a.text.empty()) log(a.text);
    if (a.outcome == Outcome::unreadable && !game::resting() && ++g.againTries < kAgainTries) return void(g.due = now + kWatchMs);
    g.againTries = 0;
    if (uniform) g.again.uniform.reset();
    else g.again = Mine{}, g.due = 0;
}
Mine wished() {  // what you wear from here, with the pieces that are just going on again after a uniform
    Mine all = g.mine;
    if (g.task.back)
        for (const Ours& o : g.task.queue) unlist(all.ours, o.goods), all.ours.push_back(o);
    return all;
}
void loadBegins() {
    if (g.loaded) return;
    g.loaded = true;
    g.mine = wished();
    if (g.task.what != What::none) log(g.task.name + ": stopped by a load"), drop();
}
// The game has dressed everybody itself. Hidden people went with the old world, but not for certain, and one who was still being made
// then comes now: tickGoing goes on until each of them is gone.
void loadEnded(bool keep, uint64_t now) {
    game::wake();
    if (keep) addAgain(g.mine, now);
    g.mine = Mine{}, g.tidy = Tidy{};
    g.others.clear(), g.own.clear(), g.looks.clear(), g.without.clear();
}
void anotherBody(const Ped& you, bool keep, uint64_t now) {  // the one you leave goes on wearing it
    const Mine wish = wished();
    endTidy({});
    const Mine was = std::exchange(g.mine, Mine{});
    g.hold = 0, g.ownChanged = true;  // what is noted for this one may not have been looked at
    if (!was.empty() || !was.rest.empty()) g.others.push_back(was);
    if (g.others.size() > 4) g.others.erase(g.others.begin());
    for (std::size_t i = 0; i < g.others.size(); ++i)
        if (g.others[i].on == you) {
            g.mine = g.others[i];
            g.others.erase(g.others.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    if (keep) addAgain(wish, now);
}
void watchYou(bool keep, uint64_t now) {
    if (loadingScreen()) return loadBegins();
    const Ped you = host::me();
    if (!you.valid()) return;
    if (g.loaded) loadEnded(keep, now);
    else if (you != g.you && g.you.valid()) anotherBody(you, keep, now);
    g.loaded = false, g.you = you;
    if (!keep) g.again = Mine{}, g.due = 0;
    if (g.due && now >= g.due && !begun() && host::playing() && host::bodyWho() >= 0) putOnAgain(now);
}
void holdKits(uint64_t now) {  // the game forgets a piece of no shop when nobody of its model is about. Also while something else goes on
    if (now < g.hold) return;
    std::vector<uint64_t> models;
    if (g.mine.on == host::me())
        for (const Kit& k : g.mine.kits)
            if (!isOneOf(g.tidy.off, k.goods)) addOnce(models, k.model);
    if (models.empty()) return;
    g.hold = now + kHoldMs;
    for (const uint64_t model : models) askLook(model);
}

// ---- Which uniforms the game has --------------------------------------------------------------------------------------
void publish() {
    if (g.uniforms.size() == g.found.size()) return;
    g.uniforms = uniformsOf(g.found);
    ++g.version;
}
void tickScan() {
    if (g.scan >= kCandidates || !host::me().valid()) return;
    const std::size_t end = std::min(g.scan + kLookupsPerTick, kCandidates), before = g.scan;
    for (; g.scan < end; ++g.scan) {
        const Candidate who = candidate(g.scan);
        const uint64_t key = modelKey(modelName(who));
        if (game::knows(key)) g.found.push_back({who, key});
    }
    if (!game::ready()) return;
    if (before < kFirstCandidates && g.scan >= kFirstCandidates) publish();
    if (g.scan < kCandidates) return;
    const std::size_t first = static_cast<std::size_t>(std::count_if(g.found.begin(), g.found.end(), [](const Found& f) { return f.who.area < kFirstAreas; }));
    publish();
    log(number(g.found.size()) + " uniforms in this game, " + number(g.found.size() - first) + " of them in areas we did not know");
}

// ---- For mods ---------------------------------------------------------------------------------------------------------
void tickLearn(uint64_t now) {
    if (!g.asked || g.task.what != What::none || now < g.learnNext || g.scan < kFirstCandidates || !host::playing() || host::gameIsSaving()) return;
    for (std::size_t i = 0; i < std::size(kToLearn); ++i) {
        if (g.tries[i] >= 2) continue;
        const Uniform* pick = nullptr;
        const std::optional<game::Body> you = game::bodyOf(host::me());
        if (!you) return;
        for (const Uniform& u : g.uniforms)
            if (u.job == kToLearn[i] && (!pick || (pick->woman != (you->kind != 0) && u.woman == (you->kind != 0)))) pick = &u;
        g.learnNext = now + 3000;
        const std::size_t before = g.learned.size();
        if (!pick || (before && std::any_of(g.read.begin(), g.read.end(), [&](const Read& r) { const Uniform* const u = uniformOf(r.model); return u && u->job == kToLearn[i]; }))) {
            g.tries[i] = 2;
            continue;
        }
        ++g.tries[i];
        Task& t = begin(What::read, pick->name, true, *you);
        t.background = true, t.model = pick->key;
        if (!beginPerson(t)) drop();
        return;
    }
}

void owesAll(uint64_t model) {  // until lookAtOwn knows better
    if (const auto at = g.own.find(model); at != g.own.end()) at->second.owed.reset();
    g.ownChanged = true;
}
// Before anything changes your clothes: what you wear is remembered as your own, unless something from here is on. As long as you have put
// on nothing new, what the menu took off before stays yours; what you took off yourself does not. False: it cannot be read this time, so
// nothing may change yet, or it would be lost. While reading rests until the next load there is nothing to remember, and what does not
// need it goes on.
bool noted() {
    const Ped you = host::me();
    const uint64_t model = modelOf(you);
    if (!model) return false;
    if (onYou()) return owesAll(model), true;
    const std::optional<std::vector<Piece>> all = game::worn(you);
    if (!all && !game::resting()) return false;
    if (!all || all->empty()) return owesAll(model), true;  // empty: not even a head. This body is not dressed yet, or never is
    const std::vector<Piece> have = yoursOf(*all);
    Own own{have, std::nullopt};
    if (const auto at = g.own.find(model); at != g.own.end()) {
        const Own& last = at->second;
        if (std::all_of(have.begin(), have.end(), [&last](const Piece& p) { return isIn(last.pieces, p.goods); })) {  // nothing new
            own.pieces.clear();
            for (const Piece& p : last.pieces) {
                const auto on = std::find_if(have.begin(), have.end(), [&p](const Piece& h) { return h.goods == p.goods; });
                if (on != have.end()) own.pieces.push_back(*on);
                else if (!last.owed || isOneOf(*last.owed, p.goods)) own.pieces.push_back(p);
            }
        }
    }
    g.own[model] = std::move(own), g.ownChanged = true;
    return true;
}
// The menu has done something, and nothing from here is on any more: what of your own clothes is missing now, it owes you.
void lookAtOwn(uint64_t now) {
    if (!g.ownChanged || now < g.ownNext || begun() || onYou()) return;
    const Ped you = host::me();
    const uint64_t model = you.valid() ? modelOf(you) : 0;
    if (!model) return;
    if (const auto own = g.own.find(model); own != g.own.end() && !own->second.owed) {
        const std::optional<std::vector<Piece>> all = game::worn(you);
        if (!all) return void(g.ownNext = now + kWatchMs);
        const std::vector<Piece> have = yoursOf(*all);
        std::vector<uint32_t> owed;
        for (const Piece& p : own->second.pieces)
            if (!isIn(have, p.goods)) owed.push_back(p.goods);
        own->second.owed = std::move(owed);
    }
    g.ownChanged = false;
}
Answer unread() { return {Outcome::unreadable, 0, kUnread}; }

Answer started(const std::string& name) { return {Outcome::waiting, 0, "Uniforms: " + name + " - loading..."}; }
int lastLook(uint64_t model, int look) {
    const int n = looks(model);
    return std::clamp(look, 0, n > 0 ? n - 1 : 0);
}

}  // namespace

bool ready() { return game::ready(); }
bool readable() { return game::ready() && !game::resting(); }
bool busy() { return begun(); }
std::optional<std::vector<Piece>> worn(const Ped& person) {
    const std::optional<std::vector<Piece>> all = game::worn(person);
    if (all && person == host::me() && onYou())  // who reads it may keep it: pieces of a whole look, which nobody has looked at yet
        for (const Kit& k : g.mine.kits)
            if (!k.goods)
                for (const Piece& p : clothesOf(*all)) g.seenOn.emplace(p.goods, k.model);
    return all;
}

std::optional<On> uniformOn() { return onYou() ? g.mine.uniform : std::nullopt; }
const std::vector<Ours>& ours() { return g.mine.ours; }
void remember(const Ours& piece) {
    unlist(g.mine.ours, piece.goods), unlist(g.again.ours, piece.goods);
    g.mine.on = host::me();
    g.mine.ours.push_back(piece);
    noteKit(piece.goods, piece.model[0], piece.model[1]);
}
void forget(uint32_t goods) {
    unlist(g.mine.ours, goods), unlist(g.again.ours, goods);
    eraseIf(g.mine.kits, [goods](const Kit& k) { return k.goods == goods; });
}
const std::vector<Piece>* ownClothes(uint64_t model) {
    const auto at = g.own.find(model);
    return at == g.own.end() ? nullptr : &at->second.pieces;
}
void rememberOwn(uint64_t model, const std::vector<Piece>& pieces) { g.own[model] = {clothesOf(pieces), std::nullopt}, g.ownChanged = true; }
void noteOwn() { noted(); }
uint64_t modelWith(uint32_t goods) { return whoseLook(goods); }
void noteModelWith(uint32_t goods, uint64_t model) {
    if (goods && model) g.seenOn.emplace(goods, model);
}

Answer wearClothes(uint64_t model, int look, const std::string& name, bool quiet) {
    game::Body body;
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    if (!game::worn(host::me())) return unread();
    if (!game::knows(model)) return {Outcome::refused, 0, noLook(name)};
    if (!noted()) return unread();
    if (!quiet) g.again.uniform.reset();
    Task& t = begin(What::clothes, name, quiet, body);
    t.model = model, t.look = lastLook(model, look);
    if (!beginPerson(t)) return drop(), Answer{Outcome::failed, 0, noPerson(name)};
    log(name + ": look " + std::to_string(t.look + 1) + " of model " + hex(model) + ", only the clothes");
    return started(name);
}
Answer wearLook(uint64_t model, int look, const std::string& name, bool quiet) {
    game::Body body;
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    look = lastLook(model, look);
    const std::optional<game::Key> key = game::keyOfLook(model, static_cast<uint32_t>(look));
    if (!key) return {Outcome::unreadable, 0, noLook(name)};
    const Uniform* const uniform = uniformOf(model);
    const std::optional<uint32_t> kind = uniform ? std::optional<uint32_t>(uniform->woman ? 1u : 0u) : game::kindOfModel(model);
    if (!kind) return {Outcome::unreadable, 0, "Uniforms: the look could not be read - try again"};
    if (*kind != body.kind)  // a look is only put on a body of the kind it was made for
        return {Outcome::refused, 0, std::string("Uniforms: this uniform has no version for your body - try one marked (") + (body.kind ? "woman)" : "man)")};
    if (!noted()) return unread();
    if (!quiet) g.again.uniform.reset();
    wholeLookGoes();
    Task& t = begin(What::look, name, quiet, body);
    t.model = model, t.look = look, t.phase = Phase::look;
    t.dress.begin(*key, t.since);
    log(name + ": look " + std::to_string(look + 1) + " of model " + hex(model) + ", with face and body");
    return started(name);
}
Answer wearSet(const std::vector<Piece>& pieces, const std::string& name) {
    game::Body body;
    if (const Answer no = mayBegin("Sets", &body); no.outcome != Outcome::done) return no;
    std::vector<Piece> set = clothesOf(pieces);
    if (set.empty()) return {};
    if (!noted() || game::resting()) return unread();  // what does not belong to it could not come off
    g.again = Mine{};
    begin(What::set, name, false, body);
    put(std::move(set), body, now());
    return {Outcome::waiting, 0, {}};
}
Answer wearPieces(std::vector<Ours> pieces, bool quiet) {
    if (pieces.empty()) return {};
    game::Body body;
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    if (!noted()) return unread();
    const std::string name = pieces.front().name;
    beginPiece(std::move(pieces), quiet, body);
    return started(name);
}
Answer wearPiece(const Ours& piece, bool quiet) { return wearPieces({piece}, quiet); }
Answer ownLook() {
    game::Body body;
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    const uint64_t model = modelOf(host::me());
    const std::vector<Piece>* const own = ownThatCanGoOn(model);
    const bool face = onYou() && g.mine.face;
    const std::optional<game::Key> key = !own || face ? game::keyOfLook(model, 0) : std::nullopt;
    if (!own && !key) return {Outcome::unreadable, 0, noLook("your character")};
    wholeLookGoes();
    Task& t = begin(What::own, own ? "your own clothes" : "your own look", false, body);
    t.model = model;
    if (key) t.phase = Phase::look, t.dress.begin(*key, t.since);
    else put(std::vector<Piece>(*own), body, t.since);
    g.again = Mine{}, owesAll(model);
    log("back to " + t.name + (key ? own ? ", your character's own look first" : "" : ": " + number(own->size()) + " pieces" + (face ? ", your face cannot be read now" : "")));
    return {Outcome::waiting, 0, "Uniforms: back to your own look - your saved outfits are at any wardrobe"};
}
Answer takeOff(uint32_t goods) {
    game::Body body;
    if (!goods) return {};
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    if (!noted()) return unread();
    game::takeOff(host::me(), goods);
    if (!game::ready()) return {Outcome::fault, 0, {}};
    unlist(g.mine.ours, goods), unlist(g.again.ours, goods);
    if (!isOneOf(g.tidy.off, goods)) g.tidy.off.push_back(goods);
    g.tidy.times = g.tidy.clean = 0;
    g.tidy.build = now() + 300;  // the skin under it was hidden, also under a piece of a whole look. One build for several in a row
    g.tidy.next = now() + 300 + kWatchMs;
    return {Outcome::done, 1, {}};
}
Answer takeOffOurs() {
    game::Body body;
    if (g.mine.ours.empty() || !onYou()) return {Outcome::nothing, 0, "Uniforms: no piece from this page is on"};
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    const std::vector<Ours> all = g.mine.ours;
    for (const Ours& o : all)
        if (const Answer a = takeOff(o.goods); !a.ok()) return a;
    return {Outcome::done, static_cast<int64_t>(all.size()), "Uniforms: " + number(all.size()) + " piece(s) taken off"};
}

const std::vector<Uniform>& uniforms() { return g.uniforms; }
unsigned version() { return g.version; }
const Uniform* uniformOf(uint64_t model) {
    for (const Uniform& u : g.uniforms)
        if (u.key == model) return &u;
    return nullptr;
}
int looks(uint64_t model) {
    const auto at = g.looks.find(model);
    if (at != g.looks.end()) return at->second;
    const int n = game::looksOf(model);
    if (n) g.looks[model] = n;
    return n;
}
Answer readPieces(uint64_t model, int look, const std::string& name, bool quiet) {
    game::Body body;
    if (const Answer no = mayBegin("Uniforms", &body); no.outcome != Outcome::done) return no;
    if (!game::knows(model)) return {Outcome::refused, 0, noLook(name)};
    Task& t = begin(What::read, name, quiet, body);
    t.model = model, t.look = lastLook(model, look);
    if (!beginPerson(t)) return drop(), Answer{Outcome::failed, 0, noPerson(name)};
    return started(name);
}
const std::vector<Piece>* piecesOf(uint64_t model, int look) {
    if (g.read.empty()) return nullptr;
    const std::optional<game::Body> you = game::bodyOf(host::me());
    if (!you) return nullptr;
    look = lastLook(model, look);
    for (const Read& r : g.read)
        if (r.model == model && r.look == look && r.kind == you->kind) return &r.pieces;
    return nullptr;
}
std::string nameOf(const std::vector<Piece>& pieces, std::size_t which) {
    if (which >= pieces.size()) return {};
    if (const std::string words = goods::wordsFor(pieces[which].goods); !words.empty()) return words;
    const std::string kind = title(pieces[which].category);
    std::size_t n = 1;
    for (std::size_t i = 0; i < which; ++i) n += title(pieces[i].category) == kind && goods::wordsFor(pieces[i].goods).empty();
    return kind + " (piece " + number(n) + ")";
}
std::vector<uint32_t> forWardrobe(const std::vector<Piece>& pieces) {
    std::vector<uint32_t> out;
    for (const Piece& p : pieces)
        if (const goods::Good* const good = goods::find(p.goods); good && good->cls == goods::cls::clothing && good->named) out.push_back(p.goods);
    return out;
}
std::string jobOf(const Ped& person, const std::vector<Piece>& worn) {
    g.asked = true;
    std::string job;
    if (person == host::me()) {
        const std::optional<On> on = uniformOn();
        const std::vector<Piece>* const its = on && !on->whole ? piecesOf(on->key, on->look) : nullptr;
        std::size_t still = 0;  // of its pieces: at a wardrobe of the game it may have come off
        if (its)
            for (const Piece& p : *its) still += isIn(worn, p.goods);
        if (on && (!its || worn.empty() || still >= std::min<std::size_t>(2, its->size()))) job = jobForMods(on->job);
    } else if (const Uniform* const uniform = uniformOf(modelOf(person))) {
        job = jobForMods(uniform->job);
    }
    return job.empty() ? g.learned.jobOf(worn) : job;
}

void tick(bool keepAfterLoads) {
    const uint64_t t = now();
    tickGoing(t);
    if (!game::ready()) {
        if (g.task.what != What::none) drop();
        return void(g.tidy = Tidy{});
    }
    watchYou(keepAfterLoads, t);
    tickScan();
    if (g.task.what != What::none) stepTask(t);
    if (!begun() || g.task.phase == Phase::watch) tickTidy(t);
    holdKits(t);
    lookAtOwn(t);
    if (!begun()) tickLearn(t);
}

std::vector<Ped> helpers() {
    std::vector<Ped> all = g.going;
    if (g.task.person.valid()) all.push_back(g.task.person);
    return all;
}

void startAnew(game::Finder finder, Clock clock, bool lookForUniforms) {
    game::startAnew(finder);
    g = State{};
    g.clock = clock;
    if (!lookForUniforms) g.scan = kCandidates;
}

}  // namespace vinco::dresser
