#include "salon.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <map>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../host.h"

namespace vinco::salon {
namespace game = vinco::dresser::game;
namespace {

bool dead(Entity e) { return vh::invoke<BOOL>(0x18AFB44582A4E077ull, e) != FALSE; }     // IS_ENTITY_DEAD
uint64_t modelOf(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }   // GET_ENTITY_MODEL
bool loadingScreen() { return vh::invoke<BOOL>(0x6F9A64F38E2B40A7ull) != FALSE; }       // GET_IS_LOADING_SCREEN_ACTIVE

struct Person {  // one of the two, by model
    bool changed = false;              // something from here is on
    bool owed = false;                 // giveBack(): OWN goes on by itself
    std::vector<Piece> own, last;      // before the first change; after the last one
    std::vector<std::vector<Piece>> steps;  // before each change, the newest last
};
enum class Phase { off, on, build, look };
struct Job {
    bool one = false, begun = false;  // one: a single good, whose place is known only when it is on. Else: reach `want`
    bool quiet = false, again = false;  // again: the second round
    bool step = false;                  // undo() can come back to `before`
    std::string name;
    std::string trouble;  // it goes back because of this
    Ped you{};
    uint64_t model = 0;
    Phase phase = Phase::off;
    uint32_t fresh = 0;
    std::vector<Piece> before, want, on;
    std::vector<uint32_t> off;
    std::size_t at = 0;
    int unread = 0;
    game::Load load;
    uint64_t since = 0, next = 0;
};
struct State {
    Clock clock = nullptr;
    bool allowed = false, loaded = false;
    std::map<uint64_t, Person> people;
    std::vector<uint32_t> goods;  // that went on from here: their place may have no word of ours
    std::optional<Job> job;
    std::string last;
    std::vector<Piece> keep;  // to put on again after a load
    uint64_t keepModel = 0, due = 0, backNext = 0;
} g;

uint64_t clockNow() { return g.clock ? g.clock() : GetTickCount64(); }
void log(const std::string& text) { host::logLine("VINCO: salon: " + text); }
std::string listed(const std::vector<Piece>& all) {
    std::string text;
    char b[64];
    for (const Piece& p : all) {
        const Place* const place = placeOf(p.category);
        snprintf(b, sizeof b, " %08X:%08X:%08X", p.goods, p.variant, p.category);
        text += b;
        if (place) text += std::string(" (") + place->word + ")";
    }
    return text.empty() ? " nothing" : text;
}
void say(bool quiet, const std::string& text) {
    g.last = text;
    log(text);
    if (!quiet) host::notify(text);
}
Person* you(uint64_t* model = nullptr) {
    const Ped p = host::me();
    const uint64_t key = p.valid() ? modelOf(p) : 0;
    if (model) *model = key;
    const auto at = g.people.find(key);
    return key && at != g.people.end() ? &at->second : nullptr;
}

// May something begin? WANTED: the answer when it may not.
bool mayBegin(Answer& no, std::vector<Piece>& have, uint64_t& model) {
    if (!g.allowed) return no = {Outcome::refused, 0, "Salon: not open"}, false;
    if (g.job || dresser::busy()) return no = {Outcome::busy, 0, "Salon: still busy - a moment"}, false;
    if (!game::ready()) return no = {Outcome::notHere, 0, "Salon: needs game build 1.0.2.1"}, false;
    const Ped p = host::me();
    if (!p.valid() || dead(p)) return no = {Outcome::refused, 0, "Salon: no player character right now"}, false;
    model = modelOf(p);
    const std::optional<std::vector<Piece>> all = now();
    if (!model || !all) return no = {Outcome::unreadable, 0, "Salon: what you have now cannot be read, so nothing is changed"}, false;
    have = *all;
    return true;
}
Job begin(const std::vector<Piece>& have, uint64_t model, const std::string& name, bool quiet) {
    Person& person = g.people[model];
    if (!person.changed) person.own = person.last = have, person.steps.clear();
    Job job;
    job.you = host::me(), job.model = model, job.name = name, job.quiet = quiet, job.before = have;
    job.since = job.next = clockNow();
    g.due = 0;  // what waits after a load would come over it
    return job;
}
void beginLoad(Job& job, uint64_t t) {
    const Piece& p = job.on[job.at];
    // The parts of your own person are in no shop: the game knows them with your own look in memory.
    const uint64_t models[2] = {job.one ? 0 : job.model, 0};
    job.load.begin(p.goods, p.variant, models, t);
}
void reach(Job& job, const std::vector<Piece>& have, const std::vector<Piece>& want) {
    job.one = false, job.want = want, job.phase = Phase::off, job.at = 0, job.unread = 0;
    job.on = without(want, have), job.off.clear();
    for (const Piece& p : without(have, want))
        if (!isIn(want, p.goods)) job.off.push_back(p.goods);  // the same part in another colour is put on over it
}
Answer waiting(const std::string& name) { return {Outcome::waiting, 0, "Salon: " + name + " - loading..."}; }

void end(const Job& job, const std::vector<Piece>* have, const std::string& text) {
    Person& person = g.people[job.model];
    if (have) {
        person.last = *have;
        person.changed = !without(*have, person.own).empty() || !without(person.own, *have).empty();
        log("on you now:" + listed(*have));
    }
    if (job.step && job.trouble.empty()) {
        person.steps.push_back(job.before);
        if (person.steps.size() > kMostSteps) person.steps.erase(person.steps.begin());
    }
    if (!person.changed) person.steps.clear();
    const bool quiet = job.quiet;
    g.job.reset();  // JOB is this one: not used below
    say(quiet, text);
}
void look(Job& job, uint64_t t) {
    const std::optional<std::vector<Piece>> have = now();
    if (!have) {
        if (++job.unread < kReadTimes && !game::resting()) return void(job.next = t + kReadAgainMs);
        g.people[job.model].changed = true;  // nobody knows, so BACK stays there
        const Job was = job;
        return end(was, nullptr, "Salon: " + was.name + ": sent to the game, but it could not be read back");
    }
    const Job was = job;
    if (job.one) {
        if (!isIn(*have, job.fresh)) {  // whatever went for it comes back
            job.trouble = "did not go on";
            if (without(job.before, *have).empty()) return end(Job(job), &*have, "Salon: " + was.name + ": did not go on");
            return reach(job, *have, job.before);
        }
        const std::vector<uint32_t> old = leftOver(*have, job.fresh);
        if (!old.empty() && !job.again) {
            for (const uint32_t goods : old) game::takeOff(job.you, goods);
            job.again = true, job.phase = Phase::build;
            return log("the old one in the same place was still on and is taken off");
        }
        return end(was, &*have, "Salon: " + was.name + ": on");
    }
    const std::size_t wrong = without(*have, job.want).size() + without(job.want, *have).size();
    if (wrong && !job.again) return job.again = true, reach(job, *have, job.want);
    if (!was.trouble.empty()) return end(was, &*have, "Salon: " + was.name + ": " + was.trouble + (wrong ? ", and not everything is as it was" : ""));
    if (wrong) return end(was, &*have, "Salon: " + was.name + ": " + std::to_string(wrong) + " part(s) are not as they should be. Loading a save gives you the game's own look");
    end(was, &*have, "Salon: " + was.name + ": done");
}
void step(uint64_t t) {
    Job& job = *g.job;
    const Ped p = host::me();
    if (!(p == job.you) || dead(p)) {
        if (!g.people[job.model].changed && job.begun) g.people[job.model].changed = true;
        return log(job.name + ": stopped, you are somebody else or dead"), g.job.reset();
    }
    if (dresser::busy()) {
        if (t - job.since > kWaitMs) return end(Job(job), nullptr, "Salon: " + job.name + ": given up, your clothes took too long");
        return;
    }
    if (t < job.next) return;
    switch (job.phase) {
    case Phase::off:
        job.begun = true;
        for (const uint32_t goods : job.off) game::takeOff(p, goods);
        job.phase = job.on.empty() ? Phase::build : Phase::on, job.at = 0;
        if (!job.on.empty()) beginLoad(job, t);
        return;
    case Phase::on: {
        const game::Load::Step how = job.load.step(p, t);
        if (how == game::Load::Step::waiting) return;
        if (how != game::Load::Step::on) {
            static const char* const kWhy[] = {"", "", "the game has no such part for this body", "the game does not know it right now", "the game did not take it", "its files did not come"};
            const std::string why = kWhy[static_cast<int>(how)];
            log(job.name + ":" + listed({job.on[job.at]}) + ": " + why);
            if (job.one) {  // nothing was changed yet
                const Job was = job;
                return end(was, &was.before, "Salon: " + was.name + ": " + why);
            }
        }
        if (++job.at < job.on.size()) beginLoad(job, t);
        else job.phase = Phase::build;
        return;
    }
    case Phase::build:
        game::build(p);  // without it the part may be there and not be seen; the log says why it did not begin
        job.phase = Phase::look, job.next = t + kSettleMs;
        return;
    case Phase::look: return look(job, t);
    }
}

void loadEnded(bool keep, uint64_t t) {  // the game has dressed everybody itself
    uint64_t model = 0;
    const Person* const person = you(&model);
    if (keep && g.allowed && person && person->changed) g.keep = person->last, g.keepModel = model, g.due = t + kAgainMs;
    g.people.clear();
}

}  // namespace

void allow(bool on) { g.allowed = on; }
bool allowed() { return g.allowed; }
bool busy() { return g.job.has_value(); }
bool changed() {
    const Person* const person = you();
    return person && person->changed;
}
std::optional<std::vector<Piece>> now() {
    const Ped p = host::me();
    const std::optional<std::vector<Piece>> all = p.valid() && game::ready() ? game::worn(p) : std::nullopt;
    if (!all || all->empty()) return {};  // empty: not even a head, so this body is not dressed yet
    return partsOf(*all, g.goods);
}
bool ownKnown() {
    const std::optional<game::Body> body = game::bodyOf(host::me());
    const std::optional<std::vector<Piece>> have = now();
    if (!body || !have) return false;
    return std::all_of(have->begin(), have->end(), [&](const Piece& p) { return game::keyOf(*body, p.goods, p.variant).has_value(); });
}

Answer wear(uint32_t goods, const std::string& name, bool quiet) {
    Answer no;
    std::vector<Piece> have;
    uint64_t model = 0;
    if (!goods) return {Outcome::refused, 0, "Salon: nothing chosen"};
    if (!mayBegin(no, have, model)) return no;
    Job job = begin(have, model, name, quiet);
    job.one = job.step = true, job.fresh = goods, job.on.push_back({goods, 0, 0, 0});
    if (std::find(g.goods.begin(), g.goods.end(), goods) == g.goods.end()) g.goods.push_back(goods);
    g.job = std::move(job);
    log("on: " + name + listed(g.job->on) + ", you have" + listed(have));
    return waiting(name);
}
Answer takeOff(uint32_t goods, const std::string& name, bool quiet) {
    Answer no;
    std::vector<Piece> have;
    uint64_t model = 0;
    if (!mayBegin(no, have, model)) return no;
    if (!isIn(have, goods)) return {Outcome::nothing, 0, "Salon: " + name + ": is not on"};
    std::vector<Piece> want;
    for (const Piece& p : have)
        if (p.goods != goods) want.push_back(p);
    // In the place of a hairstyle your own one comes back, else you would stand there without any.
    const auto off = std::find_if(have.begin(), have.end(), [goods](const Piece& p) { return p.goods == goods; });
    Job job = begin(have, model, name, quiet);
    for (const Piece& p : g.people[model].own)
        if (p.goods != goods && p.category == off->category && !isIn(want, p.goods)) want.push_back(p);
    job.step = true;
    reach(job, have, want);
    g.job = std::move(job);
    return waiting(name);
}
Answer wearAll(const std::vector<Piece>& parts, const std::string& name, bool quiet) {
    Answer no;
    std::vector<Piece> have;
    uint64_t model = 0;
    if (parts.empty()) return {Outcome::nothing, 0, "Salon: this set has no hair or tattoos"};
    if (!mayBegin(no, have, model)) return no;
    Job job = begin(have, model, name, quiet);
    for (const Piece& p : parts)
        if (!placeOf(p.category) && std::find(g.goods.begin(), g.goods.end(), p.goods) == g.goods.end()) g.goods.push_back(p.goods);
    job.step = true;
    reach(job, have, parts);
    g.job = std::move(job);
    return waiting(name);
}
Answer undo(bool quiet) {
    Answer no;
    std::vector<Piece> have;
    uint64_t model = 0;
    if (!steps()) return {Outcome::nothing, 0, "Salon: nothing to undo"};
    if (!mayBegin(no, have, model)) return no;
    Person& person = g.people[model];
    const std::vector<Piece> want = person.steps.back();
    person.steps.pop_back();
    Job job = begin(have, model, "one step back", quiet);
    reach(job, have, want);
    g.job = std::move(job);
    return waiting("one step back");
}
Answer ownAgain(bool quiet) {
    uint64_t model = 0;
    const Person* const person = you(&model);
    if (!person || !person->changed) return {Outcome::nothing, 0, "Salon: nothing from here is on"};
    Answer no;
    std::vector<Piece> have;
    const bool open = std::exchange(g.allowed, true);  // the way back is always open
    const bool may = mayBegin(no, have, model);
    g.allowed = open;
    if (!may) return no;
    const std::vector<Piece> want = person->own;
    g.people[model].owed = false;  // tried once; when it did not work, BACK is still there
    Job job = begin(have, model, "your own hair and skin", quiet);
    reach(job, have, want);
    g.job = std::move(job);
    return waiting("your own hair and skin");
}
const std::vector<Piece>& own() {
    static const std::vector<Piece> none;
    const Person* const person = you();
    return person && person->changed ? person->own : none;
}
void giveBack(uint64_t model, const std::vector<Piece>& parts) {
    if (!model || parts.empty()) return;
    Person& person = g.people[model];
    person.own = parts, person.changed = person.owed = true, person.steps.clear();
}
int steps() {
    const Person* const person = you();
    return person ? static_cast<int>(person->steps.size()) : 0;
}
const std::string& last() { return g.last; }

void tick(bool keepAfterLoads) {
    if (!g.allowed && !g.job && g.people.empty()) return;  // never used: not one question to the game
    const uint64_t t = clockNow();
    if (loadingScreen()) {
        g.loaded = true;
        if (g.job) log(g.job->name + ": stopped by a load"), g.job.reset();
        return;
    }
    if (!host::me().valid()) return;
    if (std::exchange(g.loaded, false)) loadEnded(keepAfterLoads, t);
    if (g.job) {
        if (!game::ready()) return g.job.reset();  // a fault: the dresser has said so
        return step(t);
    }
    if (const Person* const person = you(); !g.allowed || (person && person->owed)) {  // closed with something on, or a look that is owed: back to what you had
        if (t < g.backNext || !changed()) return;
        g.backNext = t + kAgainMs;
        const Answer a = ownAgain(true);
        if (a.outcome != Outcome::waiting) log("closed, but not put back yet: " + a.text);
        return;
    }
    if (g.due && t >= g.due && host::playing() && !dresser::busy()) {
        g.due = 0;
        if (const Ped p = host::me(); modelOf(p) == g.keepModel) wearAll(std::exchange(g.keep, {}), "after the load", true);
    }
}
void startAnew(Clock clock) { g = State{}, g.clock = clock; }

}  // namespace vinco::salon
