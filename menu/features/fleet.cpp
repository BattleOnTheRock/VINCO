#include "fleet.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <unordered_set>
#include "../../sdk/vinco/invoke.h"
#include "../host.h"

namespace vinco::fleet {
namespace {

using goods::joaat;

// ---- Parts with a meaning. The words are ours, found by trying --------------------------------------------------------------
constexpr uint32_t kTrackerPlace = joaat("tracker"), kMilitaryTracker = joaat("military_tracker");
constexpr uint32_t kTrackers[] = {joaat("basic_tracker"), joaat("integrated_tracker"), joaat("advanced_tracker"),
                                  joaat("advanced_tracker_alarm"), kMilitaryTracker, joaat("aircraft_tracker")};
constexpr uint32_t kSiren[] = {joaat("siren_sfx_car"), joaat("radio_emergency_services"), 0xECEABCD5, 0x8B99F1D5};  // sound, radio, light, plate
constexpr uint32_t kSirenPlaces[] = {joaat("sirens_roof"), joaat("sirens_ext")};
int sirenParts(const Parts& sorted) {
    return static_cast<int>(std::count_if(std::begin(kSiren), std::end(kSiren), [&](uint32_t part) { return carcare::holds(sorted, part); }));
}
bool isSiren(uint32_t part) { return std::find(std::begin(kSiren), std::end(kSiren), part) != std::end(kSiren); }

// ---- The game's functions used here, each once ------------------------------------------------------------------------
bool exists(const Entity& e) { return e.valid() && vh::invoke<bool>(0xD1F0E9882BD42914ull, e); }      // DOES_ENTITY_EXIST
uint64_t modelOf(const Entity& e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }          // GET_ENTITY_MODEL
Vector3 coordsOf(const Entity& e) { return vh::invoke<Vector3>(0x6C660BB25792A0F9ull, e, FALSE); }    // GET_ENTITY_COORDS
Vector3 besideOf(const Entity& e, Vector3 at) { return vh::invoke<Vector3>(0x4F1ED7B7E7660CD7ull, e, at); }  // GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
float headingOf(const Entity& e) { return vh::invoke<float>(0x91D0AAF83DCF226Aull, e); }              // GET_ENTITY_HEADING, radians
void turn(const Entity& e, float heading) { vh::invoke<void>(0xBA3B9AE430D463F9ull, e, heading); }    // SET_ENTITY_HEADING
float speedOf(const Entity& e) { return vh::invoke<float>(0x5ACC207E04945AEFull, e); }                // GET_ENTITY_SPEED
void freeze(const Entity& e, bool on) { vh::invoke<void>(0x294E68AB82610485ull, e, on ? TRUE : FALSE); }           // FREEZE_ENTITY_POSITION
void solid(const Entity& e, bool on) { vh::invoke<void>(0xF6BAC47309907DF6ull, e, on ? TRUE : FALSE, on ? TRUE : FALSE, FALSE); }  // SET_ENTITY_COLLISION
void show(const Entity& e, bool on) { vh::invoke<void>(0x37B27ED0E86B4B03ull, e, on ? TRUE : FALSE); }             // SET_ENTITY_VISIBLE
void keepForUs(const Entity& e) { vh::invoke<void>(0xF7D1A79123E63D77ull, e, TRUE, TRUE); }           // SET_ENTITY_AS_MISSION_ENTITY
void onGround(const Vehicle& v) { vh::invoke<void>(0xFE1F80AD8D9CCCDAull, v, TRUE, 0, FALSE); }       // SET_VEHICLE_ON_GROUND_PROPERLY
float heightOf(const Entity& e) { return vh::invoke<float>(0x5F709C16F2C4A451ull, e, FALSE); }        // GET_ENTITY_HEIGHT_ABOVE_GROUND, of its middle
// SET_ENTITY_COORDS_NO_OFFSET: the middle of the car comes to this very place. With host::placeAt() it came 0.6 m above it (2026-12-24).
void putAt(const Entity& e, Vector3 at) { vh::invoke<void>(0x53E25C7ADC65CCAEull, e, at, FALSE, FALSE, FALSE, 0.f); }
void wake(const Entity& e) {  // a car that was placed hangs where it is until its physics are awake
    vh::invoke<void>(0x09931CBB0403BB8Cull, e, TRUE);  // SET_ENTITY_DYNAMIC
    vh::invoke<void>(0x0F1DF8CF8EFCEE52ull, e);        // ACTIVATE_PHYSICS
}
Ped driverOf(const Vehicle& v) { return vh::invoke<Entity>(0x8F49AC9944BF22DDull, v, -1); }           // GET_PED_IN_VEHICLE_SEAT
void seat(const Ped& p, const Vehicle& v) { vh::invoke<void>(0x61E3F9C208A4F29Dull, p, v, -1); }      // SET_PED_INTO_VEHICLE
void applyPreset(const Vehicle& v, uint32_t preset) { vh::invoke<void>(0x6641A3E95C5A9BCFull, v, static_cast<int>(preset)); }

void hide(const Vehicle& v) {
    keepForUs(v);
    freeze(v, true), solid(v, false), show(v, false);
}

template <class... A>
std::string text(const char* format, A... args) {
    char out[360];
    snprintf(out, sizeof out, format, args...);
    return out;
}
void say(const std::string& words) { host::notify(words); }

// ---- The lists, a little in each tick ---------------------------------------------------------------------------------
// The names of the police cars and of the other vehicles with a siren. A rule by the class of a model would call a fire engine "police".
constexpr uint64_t kNoPolice[] = {0x3B0670BEA7102573ull, 0x4987C27AFC041E6Dull, 0x9F174535F0776A5Bull};  // ambulance, ambulance2, firetruk2
struct TaxiModel {
    uint64_t model;
    const char* id;
};
constexpr TaxiModel kTaxis[] = {{0xBF0A70C52349C98Full, "stanierg2"}, {0xAFB9906D03F76A66ull, "minivan"}, {0xBCAF15C845737BDDull, "vivanite"}};

struct Named {
    std::string shown, id;  // "'64 Coquette (coquette)": both halves
};
Named split(const std::string& name) {
    const std::size_t open = name.rfind(" ("), close = name.rfind(')');
    if (open == std::string::npos || close != name.size() - 1 || !open || close < open + 3) return {name, {}};
    return {name.substr(0, open), name.substr(open + 2, close - open - 2)};
}
std::vector<uint32_t> signsOf(const std::string& id) {
    std::vector<uint32_t> out;
    for (char n = '1'; n <= '5' && !id.empty(); ++n)
        if (const uint32_t part = joaat((id + "_sign_taxi_cv_0" + n).c_str()); carparts::find(part)) out.push_back(part);
    return out;
}

class Lists {
public:
    std::vector<Version> versions;
    std::vector<Standout> standouts;
    unsigned changes = 0;

    void tick(ModelName modelName) {
        if (carparts::state() != carparts::State::ready || goods::state() == goods::State::reading || !modelName) return;
        if (const unsigned is = carparts::version() * 65536u + goods::version(); is != from_) start(is);
        if (done_) return;
        const auto presets = carparts::presets();
        constexpr std::size_t kATick = 60;  // of about 150 parts each: well below a millisecond
        for (std::size_t n = 0; n < kATick && at_ < presets.size(); ++n, ++at_) sort(presets[at_], modelName);
        if (at_ >= presets.size()) finish(modelName);
    }

private:
    struct Model {
        uint64_t key = 0;
        Named name;
        std::vector<uint32_t> police, military;
    };
    struct Other {
        Standout version;
        std::size_t parts;
    };
    unsigned from_ = 0;
    bool done_ = false;
    std::size_t at_ = 0;
    std::vector<Model> models_;
    std::vector<Other> others_;
    std::unordered_set<uint32_t> named_, sirens_;

    void start(unsigned is) {
        from_ = is, done_ = false, at_ = 0;
        models_.clear(), others_.clear(), named_.clear(), sirens_.clear();
        for (const uint32_t hash : goods::standouts())
            if (const goods::Good* const good = goods::find(hash)) named_.insert(good->linked);
        for (const uint32_t place : kSirenPlaces)
            for (const carparts::Part& part : carparts::inPlace(place)) sirens_.insert(part.id);
    }
    void sort(const carparts::Preset& preset, ModelName modelName) {
        if (!preset.model) return;
        if (models_.empty() || models_.back().key != preset.model) models_.push_back({preset.model, split(modelName(preset.model)), {}, {}});  // they come by model
        Model& m = models_.back();
        int siren = 0;
        bool roof = false, military = false;
        for (const uint32_t part : preset.parts) siren += isSiren(part), roof = roof || sirens_.count(part), military = military || part == kMilitaryTracker;
        if (roof || siren >= 2) m.police.push_back(preset.id);
        else if (military && !siren) m.military.push_back(preset.id);
        else if (!named_.count(preset.id)) others_.push_back({{preset.id, preset.model, m.name.shown}, preset.parts.size()});
    }
    void finish(ModelName modelName) {
        std::vector<Version> all;
        for (const Model& m : models_) {
            const bool rescue = std::find(std::begin(kNoPolice), std::end(kNoPolice), m.key) != std::end(kNoPolice);
            add(all, m, Kind::police, rescue ? "" : "Police ", m.police);
            add(all, m, Kind::military, "Military ", m.military);
            if (!m.name.id.empty()) add(all, m, Kind::taxi, "Taxi ", signsOf(m.name.id));
        }
        for (const TaxiModel& t : kTaxis)  // also when it has no preset, or no name in our list
            if (std::none_of(all.begin(), all.end(), [&](const Version& v) { return v.kind == Kind::taxi && v.model == t.model; }))
                add(all, {t.model, split(modelName(t.model)), {}, {}}, Kind::taxi, "Taxi ", signsOf(t.id));
        sortNamed(all, [](const Version& a, const Version& b) { return a.kind < b.kind ? -1 : b.kind < a.kind; });
        for (std::size_t n = 0; n + 1 < all.size(); ++n)  // two models of one name
            if (all[n].name == all[n + 1].name && all[n].kind == all[n + 1].kind)
                for (Version* v : {&all[n], &all[n + 1]}) v->name += text(" (%s)", split(modelName(v->model)).id.c_str());

        std::vector<Standout> rows;
        for (const uint32_t hash : goods::standouts()) {
            const goods::Good* const good = goods::find(hash);
            const carparts::Preset* const preset = good ? carparts::preset(good->linked) : nullptr;
            if (preset && preset->model) rows.push_back({preset->id, preset->model, goods::name(hash)});
        }
        const std::size_t withName = rows.size();
        sortNamed(rows, [](const Standout&, const Standout&) { return 0; });
        std::sort(others_.begin(), others_.end(), [](const Other& a, const Other& b) {
            return a.version.name != b.version.name ? a.version.name < b.version.name : a.version.model != b.version.model ? a.version.model < b.version.model : a.version.preset < b.version.preset;
        });
        int number = 0;
        for (std::size_t n = 0; n < others_.size() && rows.size() < kLongest; ++n) {
            number = n && others_[n].version.name == others_[n - 1].version.name ? number + 1 : 1;
            rows.push_back(others_[n].version);
            rows.back().name += text(", version %d (%d parts)", number, static_cast<int>(others_[n].parts));
        }
        host::logLine(text("VINCO: vehicle versions: %d with a siren, military or taxi, %d standouts with a name, %d other versions%s", static_cast<int>(all.size()),
                           static_cast<int>(withName), static_cast<int>(others_.size()), rows.size() < withName + others_.size() ? " (the list is cut)" : ""));
        versions = std::move(all), standouts = std::move(rows), done_ = true, ++changes;
        models_.clear(), others_.clear(), named_.clear(), sirens_.clear();
    }
    static constexpr std::size_t kLongest = 2000;  // rows of one choice
    static void add(std::vector<Version>& all, const Model& m, Kind kind, const char* word, const std::vector<uint32_t>& choices) {
        if (!choices.empty()) all.push_back({m.key, kind, word + m.name.shown, choices});
    }
    template <class T, class First>
    static void sortNamed(std::vector<T>& list, First first) {
        std::vector<std::pair<std::string, T>> keyed;
        for (T& entry : list) keyed.push_back({goods::sortKey(entry.name), std::move(entry)});
        std::stable_sort(keyed.begin(), keyed.end(), [&](const auto& a, const auto& b) {
            const int group = first(a.second, b.second);
            return group ? group < 0 : a.first != b.first ? a.first < b.first : a.second.model < b.second.model;
        });
        for (std::size_t n = 0; n < list.size(); ++n) list[n] = std::move(keyed[n].second);
    }
};
Lists g_lists;

// ---- One vehicle being made -------------------------------------------------------------------------------------------
enum class Task { none, version, taxi, standout, look, keep };
enum class Phase { making, dressing, waiting, adding, checking, stopping, seating, clearing, ending };
struct Job {
    Task task = Task::none;
    Phase phase = Phase::making;
    uint32_t ticket = 0, choice = 0;  // choice: a preset, or the sign of a taxi
    uint64_t model = 0, due = 0, since = 0;
    std::string name;
    Vehicle made, car;    // car: the one you sat in at the start
    bool hidden = false;  // `made` goes when the job ends
    Parts before, wanted;
    std::size_t next = 0;
    int on = 0;
    float heading = 0.f;
    Vector3 place{};                 // where the police car stood when you changed over
    float high = 0.f, placed = 0.f;  // over the ground: the middle of the police car, and of the new one when it was placed
    int lowered = 0;
};
Job g_job;
std::vector<uint32_t> g_orphans;  // hidden cars that were still being made when their job ended
// Cars on their way out of the world. The game takes a deleted car a moment after the order: who asks right behind it finds it still there.
struct Leaving {
    Vehicle car;
    uint64_t since = 0, next = 0;  // the first tick after the order, and when it is given again
    bool late = false;             // the game keeps it: said once, and asked for more seldom
};
std::vector<Leaving> g_leaving;
constexpr uint64_t kOrderAgain = 250, kGoneWithin = 1000;  // ms
constexpr uint64_t kOrderFor = 5000, kOrderLate = 5000;    // ms: after so long the order comes only this often
std::unordered_map<uint64_t, std::size_t> g_round;  // which preset of a version is next
Vehicle g_signCar;
uint32_t g_sign = 0;

// Unseen and without collision from now on, and out of the world as soon as the game gets to it. Never the car you sit in.
void orderAway(const Vehicle& v) {
    if (host::myVehicle() == v || driverOf(v) == host::me()) return;
    hide(v);  // also makes it ours: only a script's own car may be deleted
    Out<Entity> out(v);
    vh::invoke<void>(0x42E65B68B32C7387ull, out.cell());  // DELETE_ENTITY takes the address of a reference and clears it
}
void sendAway(const Vehicle& v) {
    if (!exists(v)) return;
    orderAway(v);
    g_leaving.push_back({v});
}
void callBack(const Vehicle& v) {  // it did not go: it stands there again as before
    g_leaving.erase(std::remove_if(g_leaving.begin(), g_leaving.end(), [&](const Leaving& it) { return it.car == v; }), g_leaving.end());
    show(v, true), solid(v, true), freeze(v, false);
}
void tickLeaving(uint64_t now) {
    for (std::size_t n = g_leaving.size(); n-- > 0;) {
        Leaving& it = g_leaving[n];
        if (!it.since) it.since = now, it.next = now + kOrderAgain;
        if (!exists(it.car)) {
            host::logLine(text("VINCO: a car that was to go is gone, %d ms after the order", static_cast<int>(now - it.since)));
            g_leaving.erase(g_leaving.begin() + static_cast<std::ptrdiff_t>(n));
        } else if (now >= it.next) {
            // A car the game does not take stays unseen and is asked for again, but not four times a second for the rest of the session.
            const bool late = now - it.since >= kOrderFor;
            if (late && !it.late) it.late = true, host::logLine(text("VINCO: a car that was to go is still there after %d s: it stays unseen, the order comes every %d s now", static_cast<int>(kOrderFor / 1000), static_cast<int>(kOrderLate / 1000)));
            it.next = now + (late ? kOrderLate : kOrderAgain), orderAway(it.car);
        }
    }
}

const char* topic() { return g_job.task == Task::keep ? "Police car to keep" : "Police look"; }
// The only way out of a job: a hidden car goes, whatever has happened.
void end(const std::string& words) {
    const Job job = std::move(g_job);
    g_job = {};
    if (job.phase == Phase::making && job.ticket) g_orphans.push_back(job.ticket);
    if (job.hidden) sendAway(job.made);
    say(words);
}
void to(Phase phase, uint64_t due) { g_job.phase = phase, g_job.due = due; }

Vector3 above(const Vehicle& v) {
    constexpr float kAbove = 40.f;
    Vector3 at = coordsOf(v);
    at.z += kAbove;
    return at;
}
// The parts of `from` that `has` lacks. A tracker makes a police car of it, a boost may end the game.
Parts wantedFrom(const Parts& from, const Parts& has, uint64_t model) {
    Parts out = carcare::lacking(from, has);
    out.erase(std::remove_if(out.begin(), out.end(), [&](uint32_t part) { return isTracker(part) || carcare::neverOn(model, part, carcare::placeOf(part)); }), out.end());
    return out;
}
int countOn(const Parts& parts, const Parts& wanted) {
    return static_cast<int>(std::count_if(wanted.begin(), wanted.end(), [&](uint32_t part) { return carcare::holds(parts, part); }));
}
bool policeCar(const Parts& parts) {
    return std::any_of(parts.begin(), parts.end(), [](uint32_t part) { return isTracker(part); }) || kindOf(parts) == Kind::police;
}

void startSpawn(Task task, const std::string& name, uint64_t model, uint32_t choice, uint64_t now) {
    if (busy()) return say(task == Task::standout ? "Standout: the last vehicle is still being built" : "Service versions: the last one is still being built");
    constexpr float kQuarterTurn = 1.57079633f, kAhead = 7.f;
    const Ped you = host::me();
    const Vector3 at = besideOf(you, host::vec(0.f, kAhead, 0.f));
    const float heading = headingOf(you) + kQuarterTurn;
    const uint32_t ticket = you.valid() && model ? spawnVehicleStart(model, at, heading) : 0;
    host::logLine(text("VINCO: %s: model 0x%016llX, version 0x%08X%s", name.c_str(), static_cast<unsigned long long>(model), choice, ticket ? "" : ": refused"));
    if (!ticket) return say((task == Task::standout ? "Standout: " : "Service versions: ") + name + " could not be spawned (log)");
    g_job = {}, g_job.task = task, g_job.ticket = ticket, g_job.choice = choice, g_job.model = model, g_job.name = name, g_job.since = now, g_job.heading = heading;
}
void startHidden(Task task, const Vehicle& car, uint32_t preset, uint64_t now) {
    g_job = {}, g_job.task = task, g_job.car = car, g_job.model = modelOf(car), g_job.choice = preset, g_job.since = now, g_job.heading = headingOf(car);
    g_job.name = topic();
    g_job.ticket = g_job.model ? spawnVehicleStart(g_job.model, above(car), g_job.heading) : 0;
}

// A version for you to drive.
void tickSpawned(uint64_t now) {
    Job& j = g_job;
    Parts parts;
    const bool readable = carcare::partsOf(j.made, parts) && !parts.empty();
    switch (j.phase) {
    case Phase::dressing:  // a new car has no parts in its first pictures
        if (!readable) {
            if (now - j.since > 3000) end(j.name + ": the vehicle's parts could not be read");
            return;
        }
        j.before = parts;
        if (j.task == Task::taxi) carcare::put(j.made, j.choice);  // the normal car and one sign: a taxi's own list would take the body off
        else applyPreset(j.made, j.choice);
        return to(Phase::waiting, now + (j.task == Task::standout ? 1500 : 1000));
    case Phase::waiting: {
        if (!readable) return end(j.name + ": the vehicle's parts could not be read");
        j.on = j.task == Task::taxi ? carcare::holds(parts, j.choice) : static_cast<int>(carcare::lacking(parts, j.before).size());
        const BodyCheck body = bodyCheck(j.before, parts);
        for (const uint32_t part : body.lost) carcare::put(j.made, part);
        host::logLine(text("VINCO: %s: %d parts before, %d now, %d of them new, %d of the body put back", j.name.c_str(), static_cast<int>(j.before.size()),
                           static_cast<int>(parts.size()), static_cast<int>(carcare::lacking(parts, j.before).size()), static_cast<int>(body.lost.size())));
        return to(Phase::checking, now + 100);
    }
    case Phase::checking: {
        const BodyCheck body = readable ? bodyCheck(j.before, parts) : BodyCheck{};
        if (body.places >= kNoBody && host::myVehicle() != j.made) {
            host::logLine(text("VINCO: %s: %d places of the body stay empty", j.name.c_str(), body.places));
            j.hidden = true;  // it goes with the job
            return end(j.name + ": this version has no body in the game - it was taken away again");
        }
        clean(j.made);
        return to(Phase::ending, now + 100);
    }
    default: {
        const int left = trackers(j.made);
        const bool built = j.task == Task::taxi ? j.on == 1 : j.on > 3;
        if (left > 0) host::logLine(text("VINCO: %s: %d tracker part(s) stayed on", j.name.c_str(), left));
        if (left < 0) return end(j.name + ": the vehicle's parts could not be read");
        if (!built) return end(j.name + ": the game left the normal version (log)");
        return end(left > 0 ? text("%s is here, %d tracker part(s) stayed on (log)", j.name.c_str(), left) : j.name + " is here (no tracker)");
    }
    }
}

// The police version's parts on your own car: read off a hidden copy.
void tickLook(uint64_t now) {
    Job& j = g_job;
    Parts parts;
    switch (j.phase) {
    case Phase::dressing:
        if (!carcare::partsOf(j.made, parts) || parts.empty()) {
            if (now - j.since > 3000) end("Police look: the police parts could not be read (log)");
            return;
        }
        j.before = parts;
        applyPreset(j.made, j.choice);
        return to(Phase::waiting, now + 1200);
    case Phase::waiting: {
        Parts yours;
        const bool readable = carcare::partsOf(j.made, parts);
        // A police version may add no more than a light bar: then the parts say what it is. Else the game left the copy normal.
        const bool police = readable && (carcare::lacking(parts, j.before).size() > 3 || kindOf(parts) == Kind::police);
        if (!police || !carcare::partsOf(j.car, yours)) return end("Police look: the police parts could not be read (log)");
        j.wanted = wantedFrom(parts, yours, j.model), j.before = yours;
        if (j.wanted.empty()) return end("Police look: this car has all patrol parts already - nothing changed");
        sendAway(j.made), j.hidden = false, j.made = {};  // not needed any more: that it goes now is no accident
        return to(Phase::adding, now);
    }
    case Phase::adding:
        for (int n = 0; n < 20 && j.next < j.wanted.size(); ++n) carcare::put(j.car, j.wanted[j.next++]);
        if (j.next >= j.wanted.size()) to(Phase::checking, now + 300);
        return;
    default: {
        if (!carcare::partsOf(j.car, parts)) return end("Police look: the police parts could not be read (log)");
        const BodyCheck body = bodyCheck(j.before, parts);
        for (const uint32_t part : body.lost) carcare::put(j.car, part);
        const int on = countOn(parts, j.wanted), all = static_cast<int>(j.wanted.size());
        host::logLine(text("VINCO: Police look: %d of %d parts on, %d of the body put back", on, all, static_cast<int>(body.lost.size())));
        return end(text("Police look: %d of %d patrol parts on - the car stays a normal car (kit unchanged): register it, fuel and tune it as usual", on, all));
    }
    }
}

// A normal car takes the place of the police car you sit in. Until you sit in the new one, nothing has changed.
void tickKeep(uint64_t now) {
    Job& j = g_job;
    const Ped you = host::me();
    Parts parts;
    switch (j.phase) {
    case Phase::dressing: return to(Phase::waiting, now + 1200);
    case Phase::waiting: {
        Parts police;
        if (!carcare::partsOf(j.made, parts) || parts.empty() || !carcare::partsOf(j.car, police)) return end("Police car to keep: the car's parts could not be read (log)");
        j.wanted = wantedFrom(police, parts, j.model), j.before = parts;
        return to(Phase::adding, now);
    }
    case Phase::adding:
        for (int n = 0; n < 20 && j.next < j.wanted.size(); ++n) carcare::put(j.made, j.wanted[j.next++]);
        if (j.next >= j.wanted.size()) to(Phase::checking, now + 300);
        return;
    case Phase::checking: {
        if (!carcare::partsOf(j.made, parts)) return end("Police car to keep: the car's parts could not be read (log)");
        const BodyCheck body = bodyCheck(j.before, parts);
        j.on = countOn(parts, j.wanted);
        host::logLine(text("VINCO: Police car to keep: %d of %d parts on, %d places of the body empty", j.on, static_cast<int>(j.wanted.size()), body.places));
        if (body.places && now - j.since < 6000) {
            for (const uint32_t part : body.lost) carcare::put(j.made, part);
            return to(Phase::checking, now + 200);
        }
        if (body.places >= kNoBody || (!j.on && !j.wanted.empty())) return end("Police car to keep: the police parts did not go on the normal car (log) - nothing changed");
        if (speedOf(j.car) > 1.f) say("Police car to keep: stop the car, then you change over");
        j.since = now;
        return to(Phase::stopping, now);
    }
    case Phase::stopping: {
        if (speedOf(j.car) > 1.f) {
            if (now - j.since > 20000) end("Police car to keep: the car did not stop - nothing changed");
            return;
        }
        j.place = coordsOf(j.car), j.high = heightOf(j.car);
        putAt(j.made, j.place);  // still unseen and without collision: both cars stand in one place for a moment
        j.heading = headingOf(j.car), turn(j.made, j.heading);
        seat(you, j.made);
        j.since = now;
        return to(Phase::seating, now);
    }
    case Phase::seating: {
        if (driverOf(j.made) != you) {
            if (now - j.since < 1000) return;
            if (exists(j.car) && driverOf(j.car) != you) seat(you, j.car);
            return end("Police car to keep: you could not change over - nothing changed");
        }
        j.hidden = false;  // yours from here on
        if (exists(j.car)) j.place = coordsOf(j.car);  // it may have gone in the last moment: its coordinates with it
        show(j.made, true), sendAway(j.car);
        j.since = now;
        return to(Phase::clearing, now);
    }
    case Phase::clearing: {  // two solid cars in one place throw each other through the air: the new one waits until the other has gone
        if (exists(j.car)) {
            if (now - j.since < kGoneWithin) return;
            callBack(j.car);
            host::logLine("VINCO: Police car to keep: the police car could not be taken away, the new one stands beside it");
            j.place = besideOf(j.car, host::vec(4.f, 0.f, 0.5f));
        }
        putAt(j.made, j.place), turn(j.made, j.heading);
        solid(j.made, true), freeze(j.made, false), wake(j.made), onGround(j.made);
        clean(j.made), keepOpen(j.made, now);
        j.placed = heightOf(j.made), j.since = now;
        return to(Phase::ending, now + 300);
    }
    default: {
        // It should stand as high as the police car stood. One that hangs is let down by hand to just over the ground, not while it falls or drives.
        const float high = heightOf(j.made);
        constexpr float kHangs = 0.15f, kDrop = 0.05f, kNoCar = 5.f;
        if (j.high > 0.f && j.high < kNoCar && high > j.high + kHangs && now - j.since < 3000) {
            if (speedOf(j.made) < 0.5f) {
                Vector3 at = coordsOf(j.made);
                at.z -= high - j.high - kDrop;
                putAt(j.made, at), wake(j.made), ++j.lowered;
            }
            return to(Phase::ending, now + 500);
        }
        host::logLine(text("VINCO: Police car to keep: its middle over the ground: the police car %.2f m, the new one %.2f m when it was placed, %.2f m now, let down by hand %d time(s)",
                           static_cast<double>(j.high), static_cast<double>(j.placed), static_cast<double>(high), j.lowered));
        if (host::myVehicle() == j.made) host::moreRegisterVehicle();
        const int left = trackers(j.made);
        if (left > 0)
            return end(text("Police car to keep: done (%d police parts on a normal car, %d tracker part(s) stayed - see the log). Drive it into a Pay 'n' Spray or mod shop, then into your garage", j.on, left));
        if (left < 0) return end("Police car to keep: the car's parts could not be read (log)");
        return end(text("Police car to keep: done (%d police parts on a normal car, no tracker). Drive it into a Pay 'n' Spray or mod shop, then into your garage", j.on));
    }
    }
}

void tickJob(uint64_t now) {
    for (std::size_t n = g_orphans.size(); n-- > 0;) {
        Entity late;
        const int state = asyncState(g_orphans[n], &late);
        if (state == 1) continue;
        if (state == 2) sendAway(late);
        g_orphans.erase(g_orphans.begin() + static_cast<std::ptrdiff_t>(n));
    }
    tickLeaving(now);
    Job& j = g_job;
    if (j.task == Task::none) return;
    const bool unseen = j.task == Task::look || j.task == Task::keep;
    const char* const kGone = ": a car went away meanwhile - nothing changed";
    if (unseen && j.phase < Phase::seating && (host::away() != host::Away::no || !exists(j.car))) return end(topic() + std::string(kGone));
    if (j.phase == Phase::making) {
        const int state = asyncState(j.ticket, &j.made);
        if (state == 1) return;
        j.ticket = 0;
        if (state != 2 || !j.made.valid())
            return end(j.task == Task::look ? "Police look: the hidden copy could not be spawned (log)"
                       : j.task == Task::keep ? "Police car to keep: the normal car could not be spawned (log)"
                                              : (j.task == Task::standout ? "Standout: " : "Service versions: ") + j.name + " could not be spawned (log)");
        if (unseen) j.hidden = true, hide(j.made);
        else host::rememberSpawn(j.made, "vehicle", j.model), turn(j.made, j.heading), onGround(j.made);
        j.since = now;
        return to(Phase::dressing, now);
    }
    if (j.made.valid() && !exists(j.made)) return end(unseen && j.phase < Phase::seating ? topic() + std::string(kGone) : j.name + ": the vehicle went away meanwhile");
    if (j.task == Task::keep && j.phase < Phase::seating && driverOf(j.car) != host::me()) return end("Police car to keep: you left the car - nothing changed");
    if (now < j.due) return;
    j.task == Task::look ? tickLook(now) : j.task == Task::keep ? tickKeep(now) : tickSpawned(now);
}

// ---- The siren --------------------------------------------------------------------------------------------------------
struct Siren {
    Parts came, went;      // what the game fitted along with it, and what had to make room
    bool partly = false;  // the last press left it without all four parts
};
struct {
    bool open = false, on = false;
    Vehicle car;
    Parts before;
    uint64_t due = 0;
} g_sirenAsk;
constexpr uint64_t kSirenLook = 300;  // ms until the parts are read back
ByThing<Siren> g_sirens(8);  // by the car's number, with its model (small.h)
// After a load the number of a car that is gone may belong to another one: what came and went on the old one is not this one's.
Siren& sirenOf(const Vehicle& v) {
    bool forgot = false;
    Siren& s = g_sirens.take(v, modelOf(v), &forgot);
    if (forgot) host::logLine("VINCO: Police siren: this car is another model than the one remembered under its number - forgotten");
    return s;
}
// After the siren went on. It may take several presses until all of it is on, so this adds to what is known of the car, less what has
// changed since: parts that came and are gone, parts that went and are back.
void noteAlong(const Parts& now) {
    Siren& s = sirenOf(g_sirenAsk.car);
    const Parts& before = g_sirenAsk.before;
    const auto all = [](Parts list, const Parts& more) {
        list.insert(list.end(), more.begin(), more.end());
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
        return list;
    };
    const Parts stillOn = carcare::lacking(s.came, carcare::lacking(s.came, before)), stillOff = carcare::lacking(s.went, before);
    const Parts came = carcare::lacking(now, before), went = carcare::lacking(before, now);
    // what came earlier and went now was never the car's own, and the other way round
    s.came = all(carcare::lacking(stillOn, went), carcare::lacking(came, stillOff));
    s.went = all(carcare::lacking(stillOff, came), carcare::lacking(went, stillOn));
    for (Parts* list : {&s.came, &s.went}) list->erase(std::remove_if(list->begin(), list->end(), isSiren), list->end());
}
void takeOff(const Vehicle& v, const Parts& parts, uint64_t now) {
    g_sirenAsk.open = true, g_sirenAsk.on = false, g_sirenAsk.car = v, g_sirenAsk.due = now + kSirenLook;
    Siren& s = sirenOf(v);
    for (const uint32_t part : kSiren) carcare::take(v, part);
    for (const uint32_t part : s.came)
        if (carcare::holds(parts, part)) carcare::take(v, part);
    for (const uint32_t part : s.went) carcare::put(v, part);
    s = {};
}
void tickSiren(uint64_t now) {
    if (!g_sirenAsk.open || now < g_sirenAsk.due) return;
    g_sirenAsk.open = false;
    Parts parts;
    if (!exists(g_sirenAsk.car)) return;
    if (!carcare::partsOf(g_sirenAsk.car, parts)) return say("Police siren: the vehicle's parts could not be read");
    const int on = sirenParts(parts);
    if (g_sirenAsk.on) {
        noteAlong(parts);
        Siren& s = sirenOf(g_sirenAsk.car);
        host::logLine(text("VINCO: Police siren: %d of 4 parts are on, %d more came along", on, static_cast<int>(s.came.size())));
        // Some kits never take one of the four. The press before said so, and this one added nothing: it was meant to take the siren off.
        if (s.partly && on && on < 4 && on <= sirenParts(g_sirenAsk.before)) return takeOff(g_sirenAsk.car, parts, now);
        s.partly = on < 4;
        return say(on == 4 ? "Police siren on: press the horn to switch it on and off" : text("Police siren: %d of 4 parts are on (log)", on));
    }
    host::logLine(text("VINCO: Police siren: %d of 4 parts are still on", on));
    say(on ? text("Police siren: %d of 4 parts are still on (log)", on) : "Police siren removed");
}

// ---- Locks and the workshop -------------------------------------------------------------------------------------------
// The game may lock a vehicle again shortly after it has appeared. So a new one stays on this list for its first seconds and is opened in turns.
constexpr uint64_t kOpenEvery = 600, kOpenFor = 4500;  // ms
constexpr std::size_t kMostFresh = 40;
struct Fresh {
    uint64_t turn = 0, end = 0;  // when it is opened next, and after when no more
};
// By the vehicle's number, with its model (small.h). When all places are taken the one that was noted first goes: its time ends first.
ByThing<Fresh> g_fresh(kMostFresh);

struct {
    Vehicle car;
    uint64_t due = 0;
} g_prepared;

void tickPrepared(uint64_t now) {
    if (!g_prepared.due || now < g_prepared.due) return;
    const Vehicle v = g_prepared.car;
    g_prepared = {};
    if (!exists(v)) return;
    const int left = trackers(v);
    if (left < 0) return say("Workshop: the vehicle's parts could not be read");
    if (left) host::logLine(text("VINCO: Workshop: %d tracker part(s) stayed on", left));
    say(left ? text("Workshop: %d tracker part(s) stayed on - the workshop may refuse it (log)", left)
             : "Workshop: no tracker, not stolen, registered - drive into a Pay 'n' Spray or mod shop now");
}

}  // namespace

// ---- What a version is ------------------------------------------------------------------------------------------------
bool isTracker(uint32_t part, PlaceFn place) {
    return std::find(std::begin(kTrackers), std::end(kTrackers), part) != std::end(kTrackers) || place(part) == kTrackerPlace;
}
Kind kindOf(const std::vector<uint32_t>& parts, PlaceFn place) {
    int siren = 0;
    bool military = false;
    for (const uint32_t part : parts) {
        const uint32_t at = place(part);
        if (at && std::find(std::begin(kSirenPlaces), std::end(kSirenPlaces), at) != std::end(kSirenPlaces)) return Kind::police;
        siren += isSiren(part), military = military || part == kMilitaryTracker;
    }
    return siren >= 2 ? Kind::police : military && !siren ? Kind::military : Kind::other;
}
BodyCheck bodyCheck(const Parts& before, const Parts& now, PlaceFn place) {
    BodyCheck out;
    out.lost = carcare::thrownOff(before, now, place, carcare::Look::version);
    std::unordered_set<uint32_t> places;
    for (const uint32_t part : out.lost) places.insert(place(part));
    out.places = static_cast<int>(places.size());
    return out;
}

// ---- The lists --------------------------------------------------------------------------------------------------------
const std::vector<Version>& versions() { return g_lists.versions; }
const std::vector<Standout>& standouts() { return g_lists.standouts; }
unsigned changes() { return g_lists.changes; }
void tick(uint64_t now, ModelName modelName) {
    g_lists.tick(modelName);
    tickJob(now);
    tickSiren(now);
    tickPrepared(now);
}

// ---- One in front of you ----------------------------------------------------------------------------------------------
void spawn(const Version& version, uint64_t now) {
    if (version.choices.empty()) return;
    std::size_t number = 0;
    if (!busy()) {
        std::size_t& next = g_round[version.model * 4 + static_cast<uint64_t>(version.kind)];
        number = next++ % version.choices.size();
    }
    const std::string name = version.choices.size() < 2 ? version.name : version.name + text(" (%d of %d)", static_cast<int>(number) + 1, static_cast<int>(version.choices.size()));
    startSpawn(version.kind == Kind::taxi ? Task::taxi : Task::version, name, version.model, version.choices[number], now);
}
void spawn(const Standout& standout, uint64_t now) { startSpawn(Task::standout, standout.name, standout.model, standout.preset, now); }
void taxiSign(const Vehicle& v, uint32_t sign) {
    g_signCar = v, g_sign = sign;
    carcare::put(v, sign);
}
bool signOn() {
    Parts parts;
    return g_sign && exists(g_signCar) && carcare::partsOf(g_signCar, parts) && carcare::holds(parts, g_sign);
}

// ---- The look of a patrol car on a normal one ---------------------------------------------------------------------------
bool busy() { return g_job.task != Task::none; }
std::vector<Vehicle> helpers() {
    std::vector<Vehicle> all;
    for (const Leaving& it : g_leaving) all.push_back(it.car);
    if (g_job.hidden && g_job.made.valid()) all.push_back(g_job.made);
    return all;
}
void policeLook(uint64_t now) {
    if (busy()) return say("Police look: still busy with the last one");
    const Vehicle v = host::myVehicle();
    if (!v.valid()) return say("Police look: get into the car first");
    if (!changes()) return say(carcare::noListYet());
    if (trackers(v) > 0) return say("Police look: this is a police car already - 'Police car to keep' makes a normal car of it");
    const uint64_t model = modelOf(v);
    const Version* found = nullptr;
    for (const Version& version : versions())
        if (version.model == model && version.kind == Kind::police && !found) found = &version;
    if (!found) return say("Police look: this model has no police version in the game (try a '19 Buffalo, Tempesta, Stanier, Lowline...)");
    startHidden(Task::look, v, found->choices.front(), now);
    if (!g_job.ticket) end("Police look: the hidden copy could not be spawned (log)");
}
void policeCarToKeep(uint64_t now) {
    if (busy()) return say("Police car to keep: still busy with the last one");
    const Vehicle v = host::myVehicle();
    if (!v.valid() || driverOf(v) != host::me()) return say("Police car to keep: get into the police car first");
    Parts parts;
    if (!carcare::partsOf(v, parts)) return say("Police car to keep: the car's parts could not be read (log)");
    if (!policeCar(parts)) return say("Police car to keep: this is no police car - use 'Prepare for the workshop' for a normal car");
    startHidden(Task::keep, v, 0, now);
    if (!g_job.ticket) return end("Police car to keep: the normal car could not be spawned (log)");
    say("Police car to keep: building a normal car with this car's look...");
}

// ---- Siren, trackers, locks -------------------------------------------------------------------------------------------
void toggleSiren(uint64_t now) {
    const Vehicle v = host::myVehicle();
    if (!v.valid() || carcare::kindOf(v) == carcare::Kind::other) return say("Police siren: get in a car or on a motorbike first");
    Parts parts;
    if (!carcare::partsOf(v, parts)) return say("Police siren: the vehicle's parts could not be read");
    if (g_sirenAsk.open && g_sirenAsk.car == v && g_sirenAsk.on) noteAlong(parts), sirenOf(v).partly = true;  // pressed again before it was read back
    if (sirenParts(parts) == 4) return takeOff(v, parts, now);
    g_sirenAsk = {true, true, v, parts, now + kSirenLook};
    for (const uint32_t part : kSiren)
        if (!carcare::holds(parts, part)) carcare::put(v, part);
}
int trackers(const Vehicle& v) {
    Parts parts;
    if (!carcare::partsOf(v, parts)) return -1;
    return static_cast<int>(std::count_if(parts.begin(), parts.end(), [](uint32_t part) { return isTracker(part); }));
}
void clean(const Vehicle& v) {
    if (!exists(v)) return;
    vh::invoke<void>(0x200DA36593CD037Eull, v, FALSE);  // SET_VEHICLE_IS_STOLEN
    vh::invoke<void>(0x12C6863A44A5C057ull, v, TRUE);   // SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER
    Parts parts;
    if (!carcare::partsOf(v, parts)) parts.assign(std::begin(kTrackers), std::end(kTrackers));
    for (const uint32_t part : parts)
        if (isTracker(part)) vh::invoke<void>(0xBAF45734DD937C4Eull, v, static_cast<int>(part));
}
void prepareForWorkshop(uint64_t now) {
    const Vehicle v = host::myVehicle();
    if (!v.valid()) return say("Get into a vehicle first");
    clean(v);
    host::moreRegisterVehicle();
    g_prepared.car = v, g_prepared.due = now + 300;
}
void unlock(const Vehicle& v) {
    if (!exists(v)) return;
    vh::invoke<void>(0xF8A2AA2669087595ull, v, 1);      // SET_VEHICLE_DOORS_LOCKED: open
    vh::invoke<void>(0xE0EF4FFB6A7C23C7ull, v, FALSE);  // the two locks of the starter
    vh::invoke<void>(0xEF7185CF3B34C7C6ull, v, FALSE);
}
void keepOpen(const Vehicle& v, uint64_t now) {
    if (!exists(v)) return;
    unlock(v);
    g_fresh.take(v, modelOf(v)) = {now + kOpenEvery, now + kOpenFor};
}
void tickOpen(uint64_t now) {
    if (g_fresh.empty()) return;
    for (auto& one : g_fresh.all()) {
        Fresh& f = one.kept;
        if (now < f.turn) continue;
        const bool there = exists(one.thing) && stillThatModel(one.model, modelOf(one.thing));  // another model under its number is another car
        if (there) unlock(one.thing);
        f.turn = now + kOpenEvery;  // after a long halt it is opened once, not for every turn it missed
        if (!there || f.turn > f.end) f.end = 0;
    }
    g_fresh.forgetIf([](const auto& one) { return !one.kept.end; });
}
namespace {
// After a load the cars of before are gone and their numbers may name others: nothing of what was kept under them is this world's. A car
// that was to go went with its world; whoever has its number now is not asked to leave.
void forgetCars() {
    const std::size_t leaving = g_leaving.size(), sirens = g_sirens.size(), fresh = g_fresh.size();
    g_leaving.clear(), g_sirens.clear(), g_fresh.clear(), g_sirenAsk = {};
    if (leaving || sirens) host::logLine(text("VINCO: a load: %d car(s) that were to go, %d siren note(s) and %d car(s) to keep open are forgotten", static_cast<int>(leaving), static_cast<int>(sirens), static_cast<int>(fresh)));
}
const bool g_forgetsAtLoad = forgetAtLoad(&forgetCars);
}  // namespace

void startAnew() {
    g_lists = {}, g_job = {}, g_orphans.clear(), g_leaving.clear(), g_round.clear(), g_signCar = {}, g_sign = 0;
    g_sirenAsk = {}, g_sirens.clear(), g_fresh.clear(), g_prepared = {};
}

}  // namespace vinco::fleet
