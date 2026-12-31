#include "training.h"
#include <windows.h>
#include <malloc.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include "../../sdk/vinco/invoke.h"
#include "../compat.h"
#include "../fault_guard.h"
#include "../file_core.h"
#include "../game/image.h"
#include "../game/ledger.h"
#include "../game/story_memory.h"
#include "../host.h"
#include "../text_core.h"

namespace vinco::training {
namespace {

constexpr const char* const kNames[kPersons] = {"Jason", "Lucia"};
constexpr const char* const kSkillNames[kSkills] = {"strength", "cardio", "focus"};
constexpr const char* const kPersonKeys[kPersons] = {"jason", "lucia"};
constexpr std::size_t kPlaceOf[kSkills] = {offsetof(Record, strength), offsetof(Record, cardio), offsetof(Record, focusLevel)};
constexpr std::size_t kBytesOf[kSkills] = {12, 12, 8};
constexpr int kMostPoints = 1000000;
constexpr const char* kFile = "VINCO_Training.ini";

template <class... A>
std::string put(const char* format, A... args) {
    char text[320];
    snprintf(text, sizeof text, format, args...);
    return text;
}

}  // namespace

// ---- Rules without the game -------------------------------------------------------------------------------------------
bool within(int person, int skill, const Value& v) {
    if (person < 0 || person >= kPersons || skill < 0 || skill >= kSkills) return false;
    return v.level >= 0 && v.level <= highest(person, skill) && v.points >= -kMostPoints && v.points <= kMostPoints && v.workouts >= 0 && v.workouts <= (skill == kFocus ? 0 : 3);
}
bool within(int person, const Record& r) {
    for (int s = 0; s < kSkills; ++s)
        if (!within(person, s, valueOf(r, s))) return false;
    return r.weight >= 0 && r.weight <= 3 && r.build >= 0 && r.build <= 4 * highest(person, kStrength) + 3 && std::isfinite(r.weightChange);
}
Value valueOf(const Record& r, int skill) { return skill == kStrength ? r.strength : skill == kCardio ? r.cardio : Value{r.focusLevel, r.focusPoints, 0}; }

bool Frozen::any(int person) const {
    return std::any_of(of[person].begin(), of[person].end(), [](const One& o) { return o.on; });
}
Frozen readFrozen(std::string_view text) {
    Frozen f;
    textcore::Lines lines = textcore::Lines::of(std::string(text));
    for (std::string_view line; lines.next(line);) {
        const std::size_t is = line.find('=');
        if (is == std::string_view::npos) continue;
        const std::string name = textcore::lower(textcore::trimView(line.substr(0, is)));
        const std::vector<std::string_view> numbers = textcore::cells(line.substr(is + 1), ',');
        Value v;
        if (numbers.size() != 3 || !textcore::wholeNumber(textcore::trimView(numbers[0]), v.level) || !textcore::wholeNumber(textcore::trimView(numbers[1]), v.points) ||
            !textcore::wholeNumber(textcore::trimView(numbers[2]), v.workouts))
            continue;
        for (int p = 0; p < kPersons; ++p)
            for (int s = 0; s < kSkills; ++s)
                if (name == std::string(kPersonKeys[p]) + "." + kSkillNames[s] && within(p, s, v)) f.of[p][s] = {true, v};
    }
    return f;
}
std::string writeFrozen(const Frozen& f) {
    std::string text = "# VINCO training freezes: who.skill=level,points,workouts (level counts from 0)\n";
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills; ++s)
            if (const auto& one = f.of[p][s]; one.on)
                text += std::string(kPersonKeys[p]) + "." + kSkillNames[s] + put("=%d,%d,%d\n", one.value.level, one.value.points, one.value.workouts);
    return text;
}

constexpr uint64_t kPatienceSpan = 60000;
Told words(const Gained& gained) {
    constexpr const char* kTitles[kSkills] = {"Strength", "Cardio", "Focus"};
    const int is = gained.is.level, was = gained.was.level;
    Told t;
    t.title = kTitles[gained.skill];
    t.progress = static_cast<float>(is + 1) / static_cast<float>(kTopLevel + 1);
    const std::string level = is > kTopLevel ? put("Level %d", is + 1) : put("Level %d of %d", is + 1, kTopLevel + 1);
    if (is == was) {
        t.text = put("Workout counted: %d. ", gained.is.workouts) + level + ".";
        return t;
    }
    t.before = static_cast<float>(was + 1) / static_cast<float>(kTopLevel + 1);
    t.text = level + put(is > was ? ", up from %d." : ", down from %d.", was + 1);
    if (is < was) t.text += " It drops when you do not train.";
    else if (gained.skill == kStrength) t.text += " More health, more muscle.";
    else if (gained.skill == kCardio) t.text += " More stamina.";
    return t;
}
void Watch::look(int person, const Record* now, std::vector<Gained>& out) {
    if (person < 0 || person >= kPersons) return;
    Known& known = known_[person];
    if (!now) return void(known.there = false);
    if (known.there)
        for (int s = 0; s < kSkills; ++s) {
            const Value was = valueOf(known.last, s), is = valueOf(*now, s);
            if (is.level != was.level || is.workouts > was.workouts) out.push_back({person, s, was, is});
        }
    known.there = true, known.last = *now;
}
void Watch::forget() {
    for (Known& known : known_) known.there = false;
}
void Watch::ours(int person, int skill, const Value& now) {
    Record& r = known_[person].last;
    if (skill == kFocus) r.focusLevel = now.level, r.focusPoints = now.points;
    else (skill == kStrength ? r.strength : r.cardio) = now;
}
bool Patience::enough(uint64_t now) {
    constexpr uint64_t kRest = 60000;
    constexpr int kMost = 3;
    if (tries_ < kMost || now - first_ >= kPatienceSpan) return false;
    tries_ = 0, restUntil_ = now + kRest;
    return true;
}
void Patience::putBack(uint64_t now) {
    if (!tries_ || now - first_ >= kPatienceSpan) first_ = now, tries_ = 0;
    ++tries_;
}

namespace {

// ---- The game's functions used here, each once ------------------------------------------------------------------------
bool yes(bool answer) { return vinco::lastCall != VINCO_CALL_DONE || answer; }  // no answer is no quiet moment
bool loadingScreen() { return yes(vh::invoke<bool>(0x6F9A64F38E2B40A7ull)); }          // GET_IS_LOADING_SCREEN_ACTIVE
bool switching() { return yes(vh::invoke<bool>(0xAD6886E212DF34E0ull)); }              // IS_PLAYER_SWITCH_IN_PROGRESS
bool screenDark() { return yes(vh::invoke<bool>(0x20D007B80AB8D37Full)); }             // IS_SCREEN_FADED_OUT

struct Stat {  // the name of a value of the game's own statistics; its natives take the address of it
    uint32_t group, value, scope;
    int32_t last;
};
static_assert(sizeof(Stat) == 16, "one block of 16 bytes");
constexpr uint32_t kStatGroup = 0x29BF0DEE, kStatOf[kSkills] = {0xBA36579A, 0x151FA137, 0xE391E9E5};
bool statThere(Any id) { return vh::invoke<bool>(0xE368BC003B701E68ull, id); }                       // STAT_ID_IS_VALID
bool statNow(Any id, Any out) { return vh::invoke<bool>(0x37FD10C1898043D5ull, id, out); }           // STAT_ID_GET_INT
bool setStat(Any id, int value) { return vh::invoke<bool>(0x6A19A1115B220A20ull, id, value); }       // STAT_ID_SET_INT

// The values of a body are reached through a number the game gives each character, so also those of the person you do not play.
constexpr int kMuscles = 29, kHealth = 30, kStamina = 31, kNobody = -1;
int idOf(uint32_t character) { return vh::invoke<int>(0x0CDE8ACB5D22736Dull, character); }
int bodyValueOf(int id, int which) { return vh::invoke<int>(0x5BEA2E0B99571F5Aull, id, which); }
void setBodyValue(int id, int which, int value) { vh::invoke<void>(0xC9441974E6FA0BD7ull, id, which, value); }
void setRank(Ped ped, int which, int value) { vh::invoke<void>(0xA2B82B1AA25ED1FDull, ped, which, value); }  // SET_ATTRIBUTE_BASE_RANK
bool haveBodyValues() { return host::nativeExists(0x0CDE8ACB5D22736Dull) && host::nativeExists(0x5BEA2E0B99571F5Aull) && host::nativeExists(0xC9441974E6FA0BD7ull); }
bool haveStats() { return host::nativeExists(0xE368BC003B701E68ull) && host::nativeExists(0x37FD10C1898043D5ull) && host::nativeExists(0x6A19A1115B220A20ull); }

// ---- State ------------------------------------------------------------------------------------------------------------
struct Job {
    int person;
    bool certain;  // the whole block has to be searched before; a save under way is waited for
    uint64_t until;
    unsigned freezes;  // it freezes these skills; what is switched off meanwhile goes out of it
    std::function<Answer()> run;  // everything else; empty when it freezes
};
struct Trouble {  // a frozen value that could not be written
    int times = 0;
    uint64_t again = 0;
};
struct Return {  // what a test changed and what has to go back
    bool on = false;
    bool asked = false;      // it is to go back now; before that the test still works with it
    Value was;
    int changed = 0;
    Ped you;                 // your body then: another one means another save, unless the characters were being switched
    bool switching = false;  // so it was in the last tick
    bool freezes = false;    // the test freezes the value as well: a load ends that, too
    Value last;              // as it was seen last, or written by us
    bool doubt = false;      // the ticks stood still since then: another value now is that of another save
    Trouble trouble;
};
struct State {
    story::Finder finder{{0x50, 8, sizeof(Record), [](int person, const void* bytes) {
                              Record r;
                              std::memcpy(&r, bytes, sizeof r);
                              return r.character == story::kPerson[person].character && within(person, r);
                          }}};
    Rows rows;
    bool started = false;        // "Training of" stands on somebody: on whom you played first, or on whom you chose
    int shownWho = 0;            // on whom it stood when that was last looked at
    Frozen frozen;
    bool fileRead = false;
    uint64_t fileAgain = 0;
    std::vector<Job> jobs;
    bool off = false;            // a fault in the game's code: over for this session
    bool specialSeen = false;    // Lucia had the fifth level of strength since the last load
    bool saidSpecial = false;
    uint64_t lastTick = 0, nextCheck = 0;
    Patience patience[kPersons][kSkills];
    Trouble trouble[kPersons][kSkills];
    bool told[kPersons][kSkills] = {};  // progress put back: said once
    Return back[kPersons][kSkills];
    bool watching = false;       // watch()
    uint64_t nextLook = 0;
    Watch watch;
    std::vector<Gained> gained;
    uint64_t askedUntil[kPersons] = {};  // read() or setOne() did not find that person: looked for although no row waits
};
State g;

void log(const std::string& text) { host::logLine("VINCO: training: " + text); }

bool faulted(const char* where) {  // asked right after each call of the game that is ours
    if (vinco::lastCall != VINCO_CALL_FAULT) return false;
    if (!g.off) {
        g.off = true, ::vhfault::guard(::vhfault::Guard::training);
        log(put("fault 0x%08X in %s - switched off for this session", vinco::lastFault, where));
        host::notify("Training: switched off for this session, the game did not take it (see the log)");
    }
    return true;
}
Answer offAnswer() { return {Outcome::fault, 0, "Training: switched off for this session, the game did not take it (see the log)"}; }

// You are there and the game neither loads nor changes the character; a dark screen counts as well.
bool quiet() {
    if (!host::me().valid() || loadingScreen()) return g.specialSeen = false;
    return !switching() && !screenDark();
}

// ---- The file of what is frozen ---------------------------------------------------------------------------------------
bool haveFile(uint64_t now) {
    if (g.fileRead) return true;
    if (now < g.fileAgain) return false;
    g.fileAgain = now + 1000;
    const std::filesystem::path path = host::menuFile(L"VINCO_Training.ini");
    if (path.empty()) return false;
    std::string text;
    const filecore::Read how = filecore::readWhole(path, text, 1 << 20);
    if (how == filecore::Read::held) return false;  // it is there: never written over before it was read
    g.fileRead = true;
    g.frozen = readFrozen(text);
    int frozen = 0;
    for (const auto& person : g.frozen.of) frozen += static_cast<int>(std::count_if(person.begin(), person.end(), [](const Frozen::One& o) { return o.on; }));
    if (how == filecore::Read::done) log(put("%s read: %d value(s) frozen", kFile, frozen));
    return true;
}
bool saveFile() {
    const std::filesystem::path path = host::menuFile(L"VINCO_Training.ini");
    return !path.empty() && host::writeFileAtomic(path, writeFrozen(g.frozen));
}

// ---- Words ------------------------------------------------------------------------------------------------------------
unsigned chosenSkills() { return g.rows.skill < 1 || g.rows.skill > kSkills ? 7u : 1u << (g.rows.skill - 1); }
std::string wordsOf(unsigned skills) {
    std::string words;
    for (int s = 0; s < kSkills; ++s)
        if (skills >> s & 1) words += (words.empty() ? "" : skills >> (s + 1) ? ", " : " and ") + std::string(kSkillNames[s]);
    return words;
}
constexpr const char* kBetween = "  \xC2\xB7  ";
void showFrozen() {  // a freeze that still waits for the values counts: the switch stays as the player left it
    const int p = who();
    unsigned frozen = 0;
    for (int s = 0; s < kSkills; ++s) frozen |= g.frozen.of[p][s].on ? 1u << s : 0u;
    for (const Job& job : g.jobs)
        if (job.person == p) frozen |= job.freezes;
    g.rows.frozen = (chosenSkills() & ~frozen) == 0;
}

// ---- Reading and writing one value ------------------------------------------------------------------------------------
// Only when the old bytes are still there; true when the new ones are read back. No C++ object in this function.
bool exchange(uint64_t at, const void* was, const void* next, std::size_t bytes) {
    void* const place = reinterpret_cast<void*>(at);
    DWORD code = 0;
    __try {
        if (std::memcmp(place, was, bytes) != 0) return false;
        std::memcpy(place, next, bytes);
        return std::memcmp(place, next, bytes) == 0;
    } __except (code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        if (code == EXCEPTION_STACK_OVERFLOW) _resetstkoflw();  // or the next one would end the game without a word
        return false;
    }
}
uint64_t find(int person, Record& out) {
    const uint64_t at = g.finder.record(person);
    if (!at || !image::read(at, out) || !within(person, out)) return 0;
    if (person == 1 && out.strength.level == kSpecialLevel) g.specialSeen = true;
    return at;
}

struct Written {
    Outcome outcome = Outcome::nothing;
    int gained = 0;    // health or stamina
    std::string why;   // refused or failed: the reason, without a head
};
std::string shown(const Value& v) { return put("level %d, points %d, workouts %d", v.level, v.points, v.workouts); }  // for the log
// What the game's own workouts change with a level: its statistic, the muscles, the most health or stamina.
void follow(int person, int skill, int from, int to, Written& w, std::string& line) {
    const story::Person& p = story::kPerson[person];
    if (haveStats()) {
        Out<Stat> id(Stat{kStatGroup, kStatOf[skill], p.scope, -1});
        const bool there = statThere(id.cell());
        if (faulted("the statistics")) return;
        if (there) {
            Out<int> now;
            const bool got = statNow(id.cell(), now.cell());
            if (faulted("the statistics")) return;
            if (!got || now.value() != to) setStat(id.cell(), to);
            if (faulted("the statistics")) return;
            Out<int> after;
            const bool read = statNow(id.cell(), after.cell());
            if (faulted("the statistics")) return;
            line += ", statistic " + (got ? std::to_string(now.value()) : "?") + " -> " + (read ? std::to_string(after.value()) : "?");
        } else {
            line += ", no statistic";
        }
    }
    const bool yours = host::bodyWho() == person;
    int id = kNobody;
    if (haveBodyValues()) {
        id = idOf(p.character);
        if (faulted("the body's values")) return;
    }
    const auto change = [&](int which, int value) {
        if (id != kNobody) {
            setBodyValue(id, which, value);
            if (faulted("the body's values")) return false;
        }
        if (yours && host::nativeExists(0xA2B82B1AA25ED1FDull)) {
            setRank(host::me(), which, value);
            if (faulted("the body's values")) return false;
        }
        return true;
    };
    if (skill == kStrength) {
        if (!change(kMuscles, musclesFor(person, to))) return;
        if (yours || id != kNobody) line += put(", muscles %d", musclesFor(person, to));
    }
    if (skill == kFocus || id == kNobody) return;
    const int which = skill == kStrength ? kHealth : kStamina, now = bodyValueOf(id, which);
    if (faulted("the body's values")) return;
    if (now < 1 || now > 1000) {
        line += put(", %s left alone: %d is no value", skill == kStrength ? "max health" : "max stamina", now);
        return;
    }
    if (!change(which, rewarded(now, to - from))) return;
    const int after = bodyValueOf(id, which);
    if (faulted("the body's values")) return;
    w.gained = after - now;
    line += put(", %s %d -> %d", skill == kStrength ? "max health" : "max stamina", now, after);
}

// One value, exactly as given. `quietly`: only the progress goes back, for the hundredth time.
Written write(int person, int skill, const Value& want, const char* cause, bool quietly = false) {
    if (g.off) return {Outcome::fault, 0, {}};
    if (!within(person, skill, want)) return {Outcome::refused, 0, "outside of the limits"};
    Record r;
    if (!g.finder.sure() || !find(person, r)) return {Outcome::unreadable, 0, {}};
    if (valueOf(r, skill) == want) return {};
    if (want.level == kSpecialLevel && valueOf(r, skill).level != kSpecialLevel && !g.specialSeen) return {Outcome::refused, 0, "the game has not given this level"};
    if (host::gameIsSaving()) return {Outcome::busy, 0, {}};
    if (const std::string why = ledger::copySaves(nullptr, L"training"); !why.empty()) return {Outcome::refused, 0, why};
    const uint64_t at = find(person, r);  // the way once more: copying the saves took a moment
    if (!at) return {Outcome::unreadable, 0, {}};
    const Value was = valueOf(r, skill);

    int32_t old[3] = {was.level, was.points, was.workouts}, next[3] = {want.level, want.points, want.workouts};
    if (!exchange(at + kPlaceOf[skill], old, next, kBytesOf[skill])) {
        const std::string is = image::read(at, r) ? shown(valueOf(r, skill)) : std::string("cannot be read");
        log(put("%s %s (%s): NOT written: asked for %s, was %s, is %s", kNames[person], kSkillNames[skill], cause, shown(want).c_str(), shown(was).c_str(), is.c_str()));
        return {Outcome::failed, 0, "the value could not be written"};
    }
    std::string line = put("%s %s (%s): level %d -> %d, points %d -> %d, workouts %d -> %d", kNames[person], kSkillNames[skill], cause, was.level, want.level, was.points,
                           want.points, was.workouts, want.workouts);
    if (skill == kStrength) {
        const int32_t build = buildFor(want.level, r.weight);
        if (build != r.build) {
            if (!exchange(at + offsetof(Record, build), &r.build, &build, sizeof build)) {
                const bool back = exchange(at + kPlaceOf[skill], next, old, kBytesOf[skill]);
                log(line + (back ? ": the build could not be written, level put back" : ": the build could not be written, and the level not put back"));
                return {Outcome::failed, 0, "the value could not be written"};
            }
            line += put(", build %d -> %d", r.build, build);
        }
        if (person == 1 && want.level < kSpecialLevel) g.specialSeen = false;  // given away by a row: nothing brings it back
    }
    if (Return& back = g.back[person][skill]; back.on) back.last = want;
    g.watch.ours(person, skill, want);
    Written w{Outcome::done, 0, {}};
    if (was.level != want.level) follow(person, skill, was.level, want.level, w, line);
    if (!quietly) log(line);
    if (g.off) w.outcome = Outcome::fault;
    return w;
}

// ---- The rows ---------------------------------------------------------------------------------------------------------
// Switched off after a fault: nothing carries out what still waits. The note about the fault was the answer to it; the switch follows.
void dropJobs() {
    if (g.jobs.empty()) return;
    log(put("%d click(s) still waited for the values: not carried out", static_cast<int>(g.jobs.size())));
    g.jobs.clear();
    showFrozen();
}
Answer changeLevels(int person, unsigned skills, int level, bool special) {
    int done = 0, failed = 0, health = 0, stamina = 0;
    bool kept = false, moved = false;
    std::string why;
    for (int s = 0; s < kSkills; ++s) {
        if (!(skills >> s & 1)) continue;
        Record r;
        if (!find(person, r)) { ++failed; continue; }
        if (valueOf(r, s).level == kSpecialLevel && !special) { kept = true; continue; }  // nothing of ours could bring it back
        const Value want{level, 0, 0};
        const Written w = write(person, s, want, "row");
        if (w.outcome == Outcome::fault) break;
        if (w.outcome == Outcome::refused) { why = w.why; break; }  // the copy of the saves: no other skill gets further
        if (w.outcome != Outcome::done && w.outcome != Outcome::nothing) { ++failed; continue; }
        done += w.outcome == Outcome::done;
        (s == kStrength ? health : stamina) += w.gained;
        if (g.back[person][s].asked) g.back[person][s] = {};  // chosen anew: what a test had to give back is over. Not asked for yet: this is the test itself
        if (auto& one = g.frozen.of[person][s]; one.on && one.value != want) one.value = want, moved = true;
    }
    if (moved && !saveFile()) log(std::string(kFile) + " could not be written: after a restart the old values are frozen");
    if (g.off) return {Outcome::fault, 0, {}};
    if (!why.empty()) return {Outcome::refused, 0, "Training: " + why};
    if (failed) return {Outcome::failed, done, put("Training: %d value(s) could not be written - try again outside menus and cutscenes", failed)};
    if (!done && kept && level < kTopLevel)
        return {Outcome::nothing, 0, std::string(kNames[person]) + put(": strength stays at level %d - only 'Set low' takes it away, for good", kSpecialLevel + 1)};
    if (!done) return {Outcome::nothing, 0, std::string(kNames[person]) + ": already there"};
    std::string text = std::string(kNames[person]) + ": " + (kept ? std::string("cardio and focus") : wordsOf(skills)) + put(" at level %d", level + 1);
    if (kept) text += kBetween + put("strength stays at level %d", kSpecialLevel + 1);
    if (health) text += kBetween + put("max health %+d", health);
    if (stamina) text += kBetween + put("max stamina %+d", stamina);
    return {Outcome::done, done, text};
}
Answer freezeNow(int person, unsigned skills) {
    Record r;
    if (!find(person, r)) return {Outcome::unreadable, 0, std::string(kNames[person]) + ": the values could not be read"};
    for (int s = 0; s < kSkills; ++s) {
        if (!(skills >> s & 1)) continue;
        g.frozen.of[person][s] = {true, valueOf(r, s)}, g.patience[person][s] = {}, g.trouble[person][s] = {}, g.told[person][s] = false;
        if (g.back[person][s].asked) g.back[person][s] = {};
    }
    const bool kept = saveFile();
    log(put("%s %s frozen: strength %d, %d, %d; cardio %d, %d, %d; focus %d, %d", kNames[person], wordsOf(skills).c_str(), r.strength.level, r.strength.points, r.strength.workouts,
            r.cardio.level, r.cardio.points, r.cardio.workouts, r.focusLevel, r.focusPoints));
    if (!kept) return {Outcome::done, 0, "Training: VINCO_Training.ini could not be written - it stays frozen until you leave the game"};
    return {Outcome::done, 0, std::string(kNames[person]) + ": " + wordsOf(skills) + " frozen at what it is now (kept after loads)"};
}

bool canRun(int person, bool certain) {
    Record r;
    return find(person, r) && (!certain || (g.finder.sure() && !host::gameIsSaving()));
}
Answer runJob(const Job& job) { return job.freezes ? freezeNow(job.person, job.freezes) : job.run(); }
Answer runWhenFound(int person, bool certain, unsigned freezes, std::function<Answer()> run, uint64_t now) {
    constexpr uint64_t kPatience = 15000;
    constexpr std::size_t kMostJobs = 8;
    if (g.off) return offAnswer();
    if (!image::known()) return {Outcome::notHere, 0, vhcompat::needs("Training")};
    Job job{person, certain, now + kPatience, freezes, std::move(run)};
    if (g.jobs.empty() && quiet() && canRun(person, certain)) return runJob(job);
    if (g.jobs.size() >= kMostJobs) return {Outcome::busy, 0, put("Training: %d clicks are waiting for the values already - try again in a few seconds", static_cast<int>(kMostJobs))};
    g.jobs.push_back(std::move(job));
    g.finder.hurry(now);
    return {Outcome::waiting, 0, std::string("Training: looking for ") + kNames[person] + "'s values (a second or two)"};
}
void runJobs(uint64_t now, bool mayRun) {
    if (g.jobs.empty()) return;
    std::vector<Job> jobs;
    jobs.swap(g.jobs);  // what runs may ask for something new
    std::vector<Job> left;
    bool lost = false, ran = false;
    for (Job& job : jobs) {
        if (g.off) break;
        if (mayRun && left.empty() && canRun(job.person, job.certain)) host::tell(runJob(job)), ran = true;  // in the order they were asked for
        else if (now >= job.until) lost = true;
        else left.push_back(std::move(job));
    }
    if (!g.off) g.jobs.insert(g.jobs.begin(), std::make_move_iterator(left.begin()), std::make_move_iterator(left.end()));
    if (lost) host::notify("Training: the values were not found - play as that character, then try again");
    if (ran || lost || g.off) showFrozen();
}

uint64_t later(Trouble& t, uint64_t now) {  // the next try later and later: how long
    constexpr uint64_t kWaits[] = {5000, 10000, 20000, 40000, 60000};
    const uint64_t wait = kWaits[std::min<std::size_t>(static_cast<std::size_t>(t.times), std::size(kWaits) - 1)];
    ++t.times, t.again = now + wait;
    return wait;
}
// A frozen value that could not be written: why, in the log each time and to the player once.
void notPutBack(int person, int skill, const Value& is, const std::string& why, uint64_t now) {
    bool said = false;  // until all is well again
    for (const auto& of : g.trouble)
        for (const Trouble& t : of) said = said || t.times;
    Trouble& t = g.trouble[person][skill];
    const uint64_t wait = later(t, now);
    log(put("%s %s: frozen at %s, is %s: not put back, try %d: ", kNames[person], kSkillNames[skill], shown(g.frozen.of[person][skill].value).c_str(), shown(is).c_str(), t.times) + why +
        put("; again in %d s", static_cast<int>(wait / 1000)));
    if (!said) host::notify(std::string("Training: ") + kNames[person] + "'s " + kSkillNames[skill] + " is frozen, but could not be put back: " + why);
}

void keepFrozen(uint64_t now) {
    if (now < g.nextCheck || !g.finder.sure()) return;
    g.nextCheck = now + 1000;
    if (host::gameIsSaving()) return;
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills && !g.off; ++s) {
            Frozen::One& one = g.frozen.of[p][s];
            Record r;
            if (!one.on || !find(p, r)) continue;
            if (valueOf(r, s) == one.value) { g.trouble[p][s] = {}; continue; }
            if (valueOf(r, s).level == kSpecialLevel && one.value.level < kSpecialLevel) {  // the game's gift, given once: it is frozen now, not taken back
                one.value = valueOf(r, s);
                log(std::string("Lucia's strength has reached the fifth level: frozen there from now on") + (saveFile() ? "" : "; the file could not be written"));
                continue;
            }
            const bool level = valueOf(r, s).level != one.value.level;
            if (level && one.value.level == kSpecialLevel && !g.specialSeen) {
                if (!g.saidSpecial) log("Lucia's strength is frozen at the fifth level, which this save does not have yet: left as it is");
                g.saidSpecial = true;
                continue;
            }
            Patience& patience = g.patience[p][s];
            if (!patience.may(now) || now < g.trouble[p][s].again) continue;
            if (level && patience.enough(now)) {
                log(put("%s %s: put back to level %d three times in a minute, and it changes again - left alone for a minute", kNames[p], kSkillNames[s], one.value.level));
                continue;
            }
            const Written w = write(p, s, one.value, "frozen", !level && g.told[p][s]);
            if (w.outcome == Outcome::done) {
                g.told[p][s] = true, g.trouble[p][s] = {};
                if (level) patience.putBack(now);
            } else if (w.outcome == Outcome::refused || w.outcome == Outcome::failed) {
                notPutBack(p, s, valueOf(r, s), w.why, now);
            }
        }
}

// ---- What a test gives back --------------------------------------------------------------------------------------------
void lookFor(int person) {
    constexpr uint64_t kStaysAsked = 3000;
    if (g.off || person < 0 || person >= kPersons) return;
    if (g.lastTick >= g.askedUntil[person]) g.finder.hurry(g.lastTick);  // only when the asking begins: not a search every two seconds
    g.askedUntil[person] = g.lastTick + kStaysAsked;
}
void endReturn(int person, int skill, const char* why) {
    Return& back = g.back[person][skill];
    if (!back.on) return;
    log(put("%s %s: not given back, it was %s: ", kNames[person], kSkillNames[skill], shown(back.was).c_str()) + why);
    back = {};
}
void endReturns(const char* why) {
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills; ++s) endReturn(p, s, why);
}
void dropTestClicks(int person) {  // carried out later, one would change the value once more
    const auto theirs = std::remove_if(g.jobs.begin(), g.jobs.end(), [&](const Job& job) { return job.person == person; });
    const auto n = g.jobs.end() - theirs;
    if (!n) return;
    g.jobs.erase(theirs, g.jobs.end());
    log(put("%s: %d click(s) of the test still waited: not carried out", kNames[person], static_cast<int>(n)));
    showFrozen();
}
void endByLoad(int person, int skill, const char* why) {
    const bool asked = g.back[person][skill].asked, froze = g.back[person][skill].freezes && g.frozen.of[person][skill].on;
    if (!asked) dropTestClicks(person);
    endReturn(person, skill, why);
    if (!froze) return;
    g.frozen.of[person][skill] = {}, g.trouble[person][skill] = {};  // else the old value would be put into the loaded save
    log(put("%s %s: the test's freeze is off", kNames[person], kSkillNames[skill]) + (saveFile() ? "" : ", but VINCO_Training.ini could not be written"));
    showFrozen();
}
// A load ends what was lent: the values there now are those of another save. `stoodStill`: whatever happened since the last tick was not seen.
void endAfterLoad(bool stoodStill) {
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills; ++s) {
            Return& back = g.back[p][s];
            if (!back.on) continue;
            const char* why = nullptr;
            if (loadingScreen() && vinco::lastCall == VINCO_CALL_DONE) why = "the game loads, and what it loads has values of its own";
            const Ped you = host::me();
            if (!why && you.valid() && back.you.valid() && you != back.you && (stoodStill || !back.switching)) why = "you have another body, so the game has loaded";
            if (why) {
                endByLoad(p, s, why);
                continue;
            }
            back.doubt = back.doubt || stoodStill;
            if (you.valid()) back.you = you;
            back.switching = switching() && vinco::lastCall == VINCO_CALL_DONE;
        }
}
// A load that nobody saw, and with the same body: another value after the ticks stood still is that of another save. Asked twice: `atOnce`, in
// the first tick again, where nobody can have trained for longer than that one tick, and when the place has been found anew, so for certain: what
// was known before may be left over from the old story. Until then you have moved on, and a few points more are your own.
bool trainedOn(const Value& from, const Value& to, int most) { return to.level == from.level && to.workouts == from.workouts && to.points >= from.points && to.points - from.points <= most; }
void endIfOthers(bool atOnce) {
    constexpr int kInOneTick = 1, kInTheSearch = 10;
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills; ++s) {
            Return& back = g.back[p][s];
            Record r;
            if (!back.on || !g.finder.sure() || !find(p, r)) continue;
            if (back.doubt && !trainedOn(back.last, valueOf(r, s), atOnce ? kInOneTick : kInTheSearch)) endByLoad(p, s, ("the game stood still, and now it is " + shown(valueOf(r, s)) + ", so another save is there: left as it is").c_str());
            else back.doubt = back.doubt && atOnce, back.last = valueOf(r, s);
        }
}
void giveBackNow(uint64_t now) {  // only in a quiet moment
    for (int p = 0; p < kPersons; ++p)
        for (int s = 0; s < kSkills && !g.off; ++s) {
            Return& back = g.back[p][s];
            Record r;
            if (!back.asked || now < back.trouble.again || !g.finder.sure() || !find(p, r)) continue;
            const Value is = valueOf(r, s);
            if (is != back.was && is.level != back.changed) {
                log(put("%s %s: was %s, a test made level %d of it, now it is %s: left as it is", kNames[p], kSkillNames[s], shown(back.was).c_str(), back.changed, shown(is).c_str()));
                back = {};
                continue;
            }
            const Written w = write(p, s, back.was, "given back");
            if (w.outcome == Outcome::done || w.outcome == Outcome::nothing) {
                back = {};
            } else if (w.outcome == Outcome::refused || w.outcome == Outcome::failed) {
                const uint64_t wait = later(back.trouble, now);
                log(put("%s %s: not given back, try %d: ", kNames[p], kSkillNames[s], back.trouble.times) + w.why + put("; again in %d s", static_cast<int>(wait / 1000)));
            } else if (w.outcome == Outcome::fault && find(p, r) && valueOf(r, s) == back.was) {
                log(put("%s %s: given back, but perhaps not all that goes with the level", kNames[p], kSkillNames[s]));
                back = {};
            }
        }
}

// How the one you play has trained, once a second. Only a place found for certain counts, and a frozen value never does.
void lookAtTraining(uint64_t now, int played) {
    if (now < g.nextLook) return;
    g.nextLook = now + 1000;
    Record r;
    std::vector<Gained> news;
    g.watch.look(1 - played, nullptr, news);  // nobody asks for the other one: what was known of them grows old
    g.watch.look(played, g.finder.sure() && find(played, r) ? &r : nullptr, news);
    for (const Gained& one : news)
        if (!g.frozen.of[one.person][one.skill].on && !g.back[one.person][one.skill].on && g.gained.size() < 8) {
            g.gained.push_back(one);
            log(std::string(kNames[one.person]) + "'s " + kSkillNames[one.skill] + " by itself: " + shown(one.was) + " -> " + shown(one.is));
        }
}

}  // namespace

// ---- For the menu -----------------------------------------------------------------------------------------------------
Rows& rows() { return g.rows; }
int who() { return g.rows.who == 1 ? 1 : 0; }
std::vector<std::string> names() { return {kNames[0], kNames[1]}; }
void refresh(uint64_t now) {
    if (g.rows.who != g.shownWho) g.started = true, g.shownWho = g.rows.who;  // a skill alone, put back at the start, chooses nobody
    haveFile(now);
    showFrozen();
}
void followYou() { g.started = false; }
std::string lowQuestion() {
    const unsigned skills = chosenSkills();
    const bool health = skills >> kStrength & 1, stamina = skills >> kCardio & 1;
    std::string text = std::string("Set ") + kNames[who()] + "'s " + wordsOf(skills) + " back to level 1?";
    if (health || stamina) text += std::string(" Max ") + (health && stamina ? "health and stamina drop" : health ? "health drops" : "stamina drops") + " with it.";
    if (health && who() == 1) text += put(" If her strength is at level %d: nothing brings that level back.", kSpecialLevel + 1);
    return text;
}

Answer setLevel(int level, uint64_t now, bool special) {
    const int person = who(), to = std::clamp(level, 0, kTopLevel);
    const unsigned skills = chosenSkills();
    if (!haveFile(now)) return {Outcome::busy, 0, "Training: VINCO_Training.ini cannot be read right now - try again"};
    return runWhenFound(person, true, 0, [=] { return changeLevels(person, skills, to, special); }, now);
}
Answer freeze(bool on, uint64_t now) {
    const int person = who();
    const unsigned skills = chosenSkills();
    Answer a;
    if (!haveFile(now)) {
        a = {Outcome::busy, 0, "Training: VINCO_Training.ini cannot be read right now - try again"};
    } else if (on) {
        a = runWhenFound(person, true, skills, {}, now);
    } else {
        for (Job& job : g.jobs)  // one that is still waiting would switch it on again
            if (job.person == person) job.freezes &= ~skills;
        g.jobs.erase(std::remove_if(g.jobs.begin(), g.jobs.end(), [](const Job& job) { return !job.freezes && !job.run; }), g.jobs.end());
        for (int s = 0; s < kSkills; ++s)
            if (skills >> s & 1) g.frozen.of[person][s] = {}, g.trouble[person][s] = {};
        a = {Outcome::done, 0, saveFile() ? std::string(kNames[person]) + ": " + wordsOf(skills) + " no longer frozen"
                                         : std::string("Training: VINCO_Training.ini could not be written - after a restart it is frozen again")};
        log(put("%s %s no longer frozen", kNames[person], wordsOf(skills).c_str()));
    }
    showFrozen();
    return a;
}
Answer whenFound(int person, std::function<void()> then, uint64_t now) {
    if (person < 0 || person >= kPersons) return {Outcome::refused, 0, {}};
    haveFile(now);
    return runWhenFound(person, false, 0, [then = std::move(then)] { return then(), Answer{Outcome::done, 0, {}}; }, now);
}
void watch(bool on) {
    if (on != g.watching) g.watching = on, g.watch.forget(), g.gained.clear();
}
std::vector<Gained> gained() { return std::exchange(g.gained, {}); }
std::string text(int person) {
    Record r;
    if (person < 0 || person >= kPersons) return {};
    if (!find(person, r)) return std::string(kNames[person]) + ": the values could not be read";
    std::string out = std::string(kNames[person]) + ": ";
    for (int s = 0; s < kSkills; ++s)
        out += (s ? kBetween : "") + put("%s %d", kSkillNames[s], valueOf(r, s).level + 1) + (g.frozen.of[person][s].on ? " (frozen)" : "");
    if (!g.fileRead) out += std::string(kBetween) + "what is frozen cannot be read right now";
    return out;
}

bool read(int person, Record& out) {
    if (person < 0 || person >= kPersons) return false;
    if (find(person, out)) return true;
    lookFor(person);
    return false;
}
int bodyValue(int person, int attribute) {
    if (g.off || person < 0 || person >= kPersons || !image::known() || !haveBodyValues()) return -1;
    const int id = idOf(story::kPerson[person].character);
    if (faulted("the body's values") || id == kNobody) return -1;
    const int value = bodyValueOf(id, attribute);
    return faulted("the body's values") ? -1 : value;
}
Answer setOne(int person, int skill, const Value& value) {
    if (!quiet()) return {Outcome::busy, 0, {}};
    const Written w = write(person, skill, value, "test");
    if (w.outcome == Outcome::unreadable) lookFor(person);
    return {w.outcome, w.gained, w.why};
}
void lend(int person, int skill, const Value& was, int changed, bool freezes) {
    if (!within(person, skill, was) || g.back[person][skill].on) return;
    Return& back = g.back[person][skill];
    back.on = true, back.was = was, back.changed = changed, back.freezes = freezes, back.you = host::me();
    Record r;
    back.last = find(person, r) ? valueOf(r, skill) : was;  // the change may be made already, or still wait
}
bool lent(int person, int skill) { return person >= 0 && person < kPersons && skill >= 0 && skill < kSkills && g.back[person][skill].on; }
void giveBack(int person, int skill) {
    endAfterLoad(false);  // the test may be asked before our tick
    if (!lent(person, skill) || g.back[person][skill].asked) return;
    dropTestClicks(person);
    g.back[person][skill].asked = true;
    if (g.off) return endReturns("switched off for this session");
    g.finder.hurry(g.lastTick);
    if (quiet()) giveBackNow(g.lastTick);
}
bool off() { return g.off; }
int statistic(int person, int skill) {
    if (person < 0 || person >= kPersons || skill < 0 || skill >= kSkills || g.off || !haveStats()) return -1;
    Out<Stat> id(Stat{kStatGroup, kStatOf[skill], story::kPerson[person].scope, -1});
    const bool there = statThere(id.cell());
    if (faulted("the statistics") || !there) return -1;
    Out<int> now;
    const bool got = statNow(id.cell(), now.cell());
    return faulted("the statistics") || !got ? -1 : now.value();
}
bool givingBack() {
    for (const auto& of : g.back)
        for (const Return& back : of)
            if (back.asked) return true;
    return false;
}
Frozen frozenNow() { return g.frozen; }

void tick(uint64_t now) {
    constexpr uint64_t kGap = 1000;  // the tick stood still: a load may have been in between
    const uint64_t since = g.lastTick ? now - g.lastTick : 0;
    g.lastTick = now;
    const auto over = [] { dropJobs(), endReturns("switched off for this session"); };
    if (g.off) return over();  // the fault may have come from outside of the tick
    if (!image::known()) return;
    endAfterLoad(since > kGap);
    const bool had = g.fileRead;
    bool show = haveFile(now) && !had;  // held by another program: nothing is frozen yet, but looking at the values goes on
    if (!g.started) {
        if (const int played = host::bodyWho(); played >= 0) g.rows.who = g.shownWho = played, g.started = show = true;
    }
    if (show) showFrozen();
    unsigned people = 0;
    for (int p = 0; p < kPersons; ++p)
        if (g.frozen.any(p) || now < g.askedUntil[p] || std::any_of(std::begin(g.back[p]), std::end(g.back[p]), [](const Return& back) { return back.asked || back.doubt; })) people |= 1u << p;
    for (const Job& job : g.jobs) people |= 1u << job.person;
    const int played = g.watching ? host::bodyWho() : -1;
    if (played >= 0) people |= 1u << played;
    if (!people && !g.finder.passing() && !g.finder.knows()) return;

    if (since > kGap) endIfOthers(true), g.finder.forget(), g.watch.forget(), g.specialSeen = false;
    const bool here = quiet();
    if (!here) g.finder.forget(), g.watch.forget();
    else if (people || g.finder.passing()) g.finder.tick(now, people);
    if (const std::string news = g.finder.news(); !news.empty()) log(news);
    if (here) endIfOthers(false), giveBackNow(now);  // before the clicks: what is chosen now counts more
    runJobs(now, here);
    if (here) keepFrozen(now);
    if (here && played >= 0 && !g.off) lookAtTraining(now, played);
    if (g.off) over();
}
void startAnew() { g = State{}; }

}  // namespace vinco::training
