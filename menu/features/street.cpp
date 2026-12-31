#include "street.h"
#include <windows.h>
#include <algorithm>
#include <array>
#include <utility>
#include "../host.h"

namespace vinco::street {
namespace {

enum class Wait { no, loads, scene, look, dresser, going };  // what the reading waits for
struct Body {  // what is known for one kind of body: 0 a man's, 1 a woman's
    std::vector<Source> people;
    std::size_t next = 0;
    int read = 0;
    unsigned uniforms = ~0u;  // the dresser's version PEOPLE were made from
    Found found;
};
struct State {
    Clock clock = nullptr;
    bool allowed = false, known = false;
    std::vector<Known> library;
    bool (*skip)(uint32_t) = nullptr;
    std::string (*words)(uint32_t) = nullptr;
    std::array<Body, 2> bodies;
    int wanted = 0;
    std::optional<Source> now;  // is being read
    uint32_t nowKind = 0;
    std::vector<uint32_t> worn;  // goods that were put on from here
    uint64_t next = 0;
    Wait waits = Wait::no;  // why the reading stands still, and since when
    uint64_t waitsSince = 0;
    bool waitsTold = false;
    unsigned version = 1;
} g;

uint64_t clockNow() { return g.clock ? g.clock() : GetTickCount64(); }
void log(const std::string& text) { host::logLine("VINCO: street clothes: " + text); }
uint32_t kindOfYou() {
    const std::optional<dresser::game::Body> body = dresser::game::bodyOf(host::me());
    return body && body->kind == 1 ? 1u : 0u;
}
// The uniforms are found in the first seconds of a session, so the list of people is made when it is needed, and only before the first
// one was read: afterwards its order has to stay.
Body& bodyNow() {
    const uint32_t kind = kindOfYou();
    Body& body = g.bodies[kind];
    if (g.known && !body.next && !g.now && body.uniforms != dresser::version()) body.uniforms = dresser::version(), body.people = sourcesOf(g.library, dresser::uniforms(), kind == 1);
    return body;
}
void readEnded() {
    const Source who = *std::exchange(g.now, std::nullopt);
    Body& body = g.bodies[g.nowKind];
    ++g.version;
    const std::vector<dresser::Piece>* const pieces = kindOfYou() == g.nowKind ? dresser::piecesOf(who.model, 0) : nullptr;
    if (!pieces) return log(who.origin + ": not read, the next one follows");
    ++body.read;
    const int fresh = body.found.add(who, *pieces, [](uint32_t goods) { return g.skip && g.skip(goods); }, [](uint32_t goods) { return g.words ? g.words(goods) : std::string(); });
    log(who.origin + ": " + std::to_string(pieces->size()) + " pieces for your body, " + std::to_string(fresh) + " of them new");
}
void readNext(uint64_t t) {
    Body& body = bodyNow();
    if (body.next >= body.people.size()) return void(g.wanted = 0);
    const Source& who = body.people[body.next];
    const Answer a = dresser::readPieces(who.model, 0, who.origin, true);
    if (a.outcome == Outcome::busy) return void(g.next = t + kPauseMs);
    ++body.next, --g.wanted;
    if (a.outcome == Outcome::waiting) return g.nowKind = kindOfYou(), void(g.now = who);
    log(who.origin + ": " + a.text);
    ++g.version;
    if (a.outcome != Outcome::refused) g.wanted = 0;  // not this model: you, or the build of the game
}
// The page is open in a studio, whose camera films you: host::playing() says no there, for the widgets. On 2026-12-27 that let one person of
// 146 be read, the one before the camera went on. host::away() is the question that counts here.
Wait whyNotNow() {
    switch (host::away()) {
    case host::Away::loading: return Wait::loads;
    case host::Away::scene: return Wait::scene;
    case host::Away::no: break;
    }
    if (dresser::busy()) return g.now ? Wait::look : Wait::dresser;
    if (!g.now && !dresser::helpers().empty()) return Wait::going;  // never two at a time
    return Wait::no;
}
void tellWaiting(Wait why, uint64_t t) {  // in the log once the same thing has been in the way for some seconds, and once it is over
    if (why == g.waits) {
        if (why == Wait::no || g.waitsTold || t - g.waitsSince < kTellMs) return;
        g.waitsTold = true;
        return log(std::string("waits, ") + (why == Wait::loads ? "the game loads" : why == Wait::scene ? "a scene of the game has the picture" : why == Wait::look ? "the look of this person takes its time" :
                                             why == Wait::dresser ? "the dresser has something else to do" : "the person before is not deleted yet") + (g.now ? ": " + g.now->origin : std::string()));
    }
    if (g.waitsTold && why == Wait::no) log("goes on after " + std::to_string((t - g.waitsSince) / 1000) + " s");
    g.waits = why, g.waitsSince = t, g.waitsTold = false;
}
void close(uint64_t t) {  // what is on from here goes off
    if (g.worn.empty() || t < g.next || dresser::busy()) return;
    g.next = t + kCloseMs;
    if (host::away() != host::Away::no) return;
    std::vector<uint32_t> on;
    for (const dresser::Ours& o : dresser::ours())
        if (std::find(g.worn.begin(), g.worn.end(), o.goods) != g.worn.end()) on.push_back(o.goods);
    if (on.empty()) return g.worn.clear();
    if (on.size() == dresser::ours().size() && !dresser::uniformOn()) dresser::ownLook();  // nothing else is on: what came off for it returns too
    else for (const uint32_t goods : on) dresser::takeOff(goods);
}

}  // namespace

void allow(bool on) {
    g.allowed = on;
    if (!on) stop();
}
bool allowed() { return g.allowed; }
void know(std::vector<Known> library, bool (*skip)(uint32_t), std::string (*words)(uint32_t)) {
    g.library = std::move(library), g.skip = skip, g.words = words, g.known = true;
    for (Body& body : g.bodies) body.uniforms = ~0u;
}
bool knows() { return g.known; }
void more(int people) {
    if (g.allowed) g.wanted = std::max(g.wanted, people);
}
void stop() { g.wanted = 0; }
bool reading() { return g.now || g.wanted > 0; }
std::string readingWho() { return g.now ? g.now->origin : std::string(); }
int readSoFar() { return bodyNow().read; }
int people() { return static_cast<int>(bodyNow().people.size()); }
const Found& found() { return bodyNow().found; }
unsigned version() { return g.version; }

Answer wear(const Item& item, bool quiet) {
    if (!g.allowed) return {Outcome::refused, 0, "Street clothes: not open"};
    stop();
    const Answer a = dresser::wearPiece({item.piece.goods, item.piece.variant, {item.model, 0}, nameOf(item)}, quiet);
    if (a.outcome == Outcome::waiting && std::find(g.worn.begin(), g.worn.end(), item.piece.goods) == g.worn.end()) g.worn.push_back(item.piece.goods);
    return a;
}
bool isOurs(uint32_t goods) {
    if (std::find(g.worn.begin(), g.worn.end(), goods) == g.worn.end()) return false;
    const auto& ours = dresser::ours();
    return std::any_of(ours.begin(), ours.end(), [goods](const dresser::Ours& o) { return o.goods == goods; });
}

void tick() {
    if (!g.allowed && !g.now && g.worn.empty()) return;  // never used: not one question to the game
    const uint64_t t = clockNow();
    if (g.now) {
        if (dresser::busy()) return tellWaiting(whyNotNow(), t);
        tellWaiting(Wait::no, t);
        readEnded();
        g.next = t + kPauseMs;
        return;
    }
    if (!g.allowed) return close(t);
    if (g.wanted <= 0) return tellWaiting(Wait::no, t);
    if (t < g.next) return;
    const Wait why = whyNotNow();
    tellWaiting(why, t);
    if (why != Wait::no) return void(g.next = t + kPauseMs);
    readNext(t);
}
void startAnew(Clock clock) { g = State{}, g.clock = clock; }

}  // namespace vinco::street
