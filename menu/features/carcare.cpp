#include "carcare.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include "../../sdk/vinco/invoke.h"
#include "../fault_guard.h"
#include "../game/image.h"
#include "../host.h"

namespace vinco::carcare {
namespace {

using goods::joaat;

// ---- The game's functions used here, each once ------------------------------------------------------------------------
bool exists(const Entity& e) { return e.valid() && vh::invoke<bool>(0xD1F0E9882BD42914ull, e); }     // DOES_ENTITY_EXIST
uint64_t modelOf(const Entity& e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }         // GET_ENTITY_MODEL
float speedOf(const Entity& e) { return vh::invoke<float>(0x5ACC207E04945AEFull, e); }               // GET_ENTITY_SPEED
float uprightOf(const Entity& e) { return vh::invoke<float>(0xAE9F3C41A9C67419ull, e); }             // GET_ENTITY_UPRIGHT_VALUE
bool inAir(const Entity& e) { return vh::invoke<bool>(0xB68DFF497791C813ull, e); }                   // IS_ENTITY_IN_AIR
bool inWater(const Entity& e) { return vh::invoke<bool>(0x53BB98DC221A3EDAull, e); }                 // IS_ENTITY_IN_WATER
Ped driverOf(const Vehicle& v) { return vh::invoke<Entity>(0x8F49AC9944BF22DDull, v, -1); }          // GET_PED_IN_VEHICLE_SEAT
int gameClock() { return vh::invoke<int>(0x582C0998B0981713ull); }                                   // GET_GAME_TIMER
bool burst(const Vehicle& v, int tyre) { return vh::invoke<bool>(0x0522993D57192214ull, v, tyre, FALSE); }  // IS_VEHICLE_TYRE_BURST
void pushDown(const Vehicle& v, float change) {                                                      // APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS, in its own axes
    vh::invoke<void>(0xACCB24C8CE258313ull, v, 1, Vector3{0.f, 0.f, -change, 0.f}, FALSE, TRUE, TRUE, FALSE);
}

template <class... A>
std::string text(const char* format, A... args) {
    char out[320];
    snprintf(out, sizeof out, format, args...);
    return out;
}
Parts inOrder(Parts parts) {
    std::sort(parts.begin(), parts.end());
    parts.erase(std::unique(parts.begin(), parts.end()), parts.end());
    return parts;
}

// ---- Places that carry wheels and body. Places of one kind stand for each other: rims in front and behind, two truck beds -----------
struct Carrier {
    uint32_t place;
    uint8_t kind;
    bool size;  // a size of wheels or rims: a car is whole without one
};
constexpr uint8_t kFirstOfBody = 10, kFrontBumper = 12;
constexpr uint32_t kBullBar = joaat("bullbars");
// The rims a car stands on sit in "rims", their tyres in "tyres". What the game keeps in "wheels" ("Wheel 38") is another thing.
constexpr uint32_t kRims = joaat("rims"), kWheels = joaat("wheels"), kTyres = joaat("tyres");
constexpr Carrier kCarriers[] = {
    {kWheels, 1, false},                {0x9377C44B, 1, false},                       {kRims, 1, false},
    {joaat("wheel_size"), 2, true},     {joaat("wheel_size_front"), 2, true},     {joaat("wheel_size_rear"), 2, true},
    {joaat("wheel_rim_size"), 3, true}, {joaat("wheel_rim_size_front"), 3, true}, {joaat("wheel_rim_size_rear"), 3, true},
    {joaat("tyre_presets"), 4, false},  {joaat("tyre_presets_rear"), 4, false},       {kTyres, 4, false},
    {joaat("bonnet"), 10, false},       {joaat("boot"), 11, false},               {joaat("bumper_f"), kFrontBumper, false}, {joaat("bumper_r"), 13, false},
    {joaat("wings"), 14, false},        {joaat("roof"), 15, false},               {joaat("doors"), 16, false},
    {0x63E56DDF, 17, false},            {0xA657751C, 18, false},                  {joaat("windows"), 19, false},  // the car's body, its frame
    {joaat("truckbed"), 20, false},     {0x5A6D7716, 20, false}};
const Carrier* carrierOf(uint32_t place) {
    for (const Carrier& c : kCarriers)
        if (c.place == place) return &c;
    return nullptr;
}
// What a named set of tyres may be taken apart into.
constexpr uint32_t kOfTyres[] = {kTyres, joaat("tyres_wall"), joaat("tyres_tread"), joaat("tyres_sidewall_sticker"), joaat("tyres_performance")};

// ---- Names of the stance parts ----------------------------------------------------------------------------------------
struct RowFacts {
    const char* title;
    const char *lower, *higher;  // the text of a step
    int least, most;
    uint32_t place, front;
};
constexpr RowFacts kRowFacts[kRows] = {
    {"Ride height", "lower", "higher", -30, 30, joaat("suspension_front"), joaat("suspension_front")},
    {"Camber", "less", "more", -10, 10, joaat("wheel_camber"), joaat("wheel_camber_front")},
    {"Wheel width", "narrower", "wider", -6, 10, joaat("wheel_width"), joaat("wheel_width_front")},
    {"Track width", "narrower", "wider", -8, 30, joaat("wheel_spacing"), joaat("wheel_spacing_front")},
    {"Wheel size", "smaller", "larger", -8, 15, joaat("wheel_size"), joaat("wheel_size_front")},
    {"Rim size", "smaller", "larger", -15, 20, joaat("wheel_rim_size"), joaat("wheel_rim_size_front")}};
const RowFacts& facts(Row row) { return kRowFacts[std::clamp(static_cast<int>(row), 0, kRows - 1)]; }

uint32_t named(const std::string& word) { return joaat(("cmn_statmod_" + word).c_str()); }
std::string stepWord(Row row, Where end, Kind kind, int step) {  // step 0: the part some rows have for "standard"
    const int number = std::abs(step);
    const bool front = end == Where::front;
    switch (row) {
    case Row::height:
        return number && end != Where::all ? text("suspension_%s_%s_%02d", front ? "front" : "rear", step < 0 ? "lower" : "raise", number) : std::string();
    case Row::camber:
    case Row::wheelWidth:
    case Row::trackWidth: {
        if (end == Where::rear || (kind == Kind::motorbike && row == Row::wheelWidth && number > 6)) return {};
        const char* const word = row == Row::camber ? "wheel_camber" : row == Row::trackWidth ? "wheel_spacing" : kind == Kind::motorbike ? "mc_wheel_width" : "wheel_width";
        const bool joined = row == Row::wheelWidth && kind != Kind::motorbike && front && step >= 4;  // the game's own spelling
        return text("%s%s_%s%s%02d", word, front ? "_front" : "", step < 0 ? "decrease" : "increase", joined ? "" : "_", number);
    }
    case Row::rimSize: return end == Where::all ? text("rim_size_%s_%02d", step < 0 ? "decrease" : "increase", number) : std::string();
    case Row::wheelSize: break;
    }
    return {};
}
// The sizes have no name we know. Their order is the value in the part's record: metres of the wheel's radius, more or less than the car's own.
bool inchesOf(uint32_t part, int* inches) {
    constexpr float kInch = 0.0125f;
    const uint64_t record = carparts::record(part);
    uint64_t info = 0;
    float value = 0;
    if (!record || !goods::memory().copy(record + 0x10, &info, sizeof info) || !goods::plausible(info) || !goods::memory().copy(info + 0x18, &value, sizeof value)) return false;
    const float steps = value / kInch;
    if (!std::isfinite(steps) || std::fabs(steps) > 60.f || std::fabs(steps - std::round(steps)) > 0.2f) return false;
    *inches = static_cast<int>(std::round(steps));
    return true;
}

// ---- Kinds of tyres ---------------------------------------------------------------------------------------------------
struct TyreWord {
    const char *title, *word;
    Kind kind;
    bool ends;  // also for the front and the rear alone
};
constexpr TyreWord kTyreWords[] = {
    {"Extreme off-road", "extreme_offroad", Kind::car, true}, {"Off-road", "offroad", Kind::car, true},
    {"All-terrain", "allterrain", Kind::car, true},           {"Road", "road", Kind::car, true},
    {"Sport road", "road_performance", Kind::car, true},      {"Semi-slick", "semislick", Kind::car, true},
    {"Slick", "slick", Kind::car, true},                      {"Drift", "drift", Kind::car, false},
    {"Motorbike, road", "road", Kind::motorbike, false},      {"Motorbike, sport", "sport", Kind::motorbike, false},
    {"Motorbike, off-road", "offroad", Kind::motorbike, false}, {"Motorbike, all-terrain", "allterrain", Kind::motorbike, false},
    {"Bicycle, road", "road", Kind::bicycle, false},          {"Bicycle, off-road", "offroad", Kind::bicycle, false}};
uint32_t tyrePart(const TyreWord& t, const char* end) {
    return named(std::string("tyres_") + (t.kind == Kind::motorbike ? "bike_" : t.kind == Kind::bicycle ? "bicycle_" : "") + end + "_" + t.word);
}

// ---- One change of a vehicle under way --------------------------------------------------------------------------------
struct Want {
    uint32_t place, part;  // part 0: the place is to be empty. A part without a known place stands under its own number
};
struct Own {  // what the places of a vehicle held before the first change
    std::vector<Want> held;
};
enum class Ask { step, set, kind, back };
struct Press {  // what you asked for
    Ask what;
    Row row = Row::height;
    Where where = Where::all;
    int direction = 0;
    Tyres tyres{};
};
struct Fit {
    bool on = false, back = false;  // back: everything as before
    bool mending = false;           // it did not work: are the parts of `before` on again?
    bool again = false;             // they were put on for the second time
    Vehicle car;
    Parts before;
    Parts owed;  // of `before`: went with a fit that did not work, not seen on the car again yet
    std::vector<Want> wants;
    std::vector<Press> presses;  // quick ones share one fit
    std::string title, said;
    uint64_t since = 0;
    uint64_t looked = 0;  // when the parts were last read for it
};
constexpr uint64_t kLook = 100, kPatience = 700;  // ms: between two looks at the parts, and until a part counts as refused
constexpr std::size_t kCars = 8;
Fit g_fit;
ByThing<Own> g_own(kCars);  // by the vehicle's number, with its model (small.h)
// Quick presses whose common fit did not work are done again one after the other, so that all stays which the car takes.
struct {
    Vehicle car;
    std::vector<Press> list;
    bool running = false;  // the call comes from here, not from you
} g_single;

uint32_t inPlace(const Parts& parts, uint32_t place) {
    for (const uint32_t part : parts)
        if (placeOf(part) == place) return part;
    return 0;
}
const Want* find(const std::vector<Want>& list, uint32_t place) {
    for (const Want& w : list)
        if (w.place == place) return &w;
    return nullptr;
}
void set(std::vector<Want>& list, Want want) {
    for (Want& w : list)
        if (w.place == want.place) return void(w = want);
    list.push_back(want);
}
// After a load the number of a vehicle that is gone may belong to another one. What the old one held says nothing about that: it is
// forgotten as soon as the number names another model.
void saysForgotten(bool forgot) {
    if (forgot) host::logLine("VINCO: stance and tyres: this vehicle is another model than the one remembered under its number - what it held before is forgotten");
}
Own* ownOf(const Vehicle& v) {
    if (!g_own.has(v)) return nullptr;  // most vehicles: no question to the game
    bool forgot = false;
    Own* const own = g_own.find(v, modelOf(v), &forgot);
    return saysForgotten(forgot), own;
}
Own& ownFor(const Vehicle& v) {
    bool forgot = false;
    Own& own = g_own.take(v, modelOf(v), &forgot);
    return saysForgotten(forgot), own;
}
uint32_t original(const Vehicle& v, const Parts& parts, uint32_t place) {  // what the place held before we came
    if (const Own* const own = ownOf(v))
        if (const Want* const held = find(own->held, place)) return held->part;
    return inPlace(g_fit.on && g_fit.car == v ? g_fit.before : parts, place);
}
void say(const std::string& words) { host::notify(words); }
void sayLost() { ::vhfault::guard(::vhfault::Guard::carParts), say("Stance and tyres: some parts did not come back. Repair the car or take another one"); }

void apply(const Vehicle& v, const Parts& parts, const Want& want) {
    if (want.part) {
        if (!holds(parts, want.part)) put(v, want.part);
        return;
    }
    for (const uint32_t part : parts)
        if (placeOf(part) == want.place) take(v, part);
}
// The car's parts as in `before`: what came goes, what went comes back.
void restore(const Vehicle& v, const Parts& before, const Parts& now) {
    for (const uint32_t part : lacking(now, before)) take(v, part);
    for (const uint32_t part : lacking(before, now)) put(v, part);
}
void remember(const Fit& f) {
    Own& own = ownFor(f.car);
    for (const Want& w : f.wants)
        if (!find(own.held, w.place)) own.held.push_back({w.place, inPlace(f.before, w.place)});
}
uint32_t keyOf(uint32_t part) {  // the place it stands under in a Want
    const uint32_t place = placeOf(part);
    return place ? place : part;
}
// Parts of the car that went and did not come back: "as before" has to know them, whatever place they are from.
void keep(const Vehicle& v, const Parts& missing) {
    if (missing.empty()) return;
    const uint64_t model = modelOf(v);
    Own& own = ownFor(v);
    for (const uint32_t part : missing)
        if (const uint32_t place = keyOf(part); !find(own.held, place) && !neverOn(model, part, place)) own.held.push_back({place, part});
}
Parts fallen(const Fit& f, const Parts& now) {  // with the fit, but not meant
    std::vector<uint32_t> meant;
    for (const Want& w : f.wants) meant.push_back(w.place);
    return thrownOff(f.before, now, placeOf, Look::fit, meant, 0);
}
// A set of tyres need not stay on the car as a part of its own: the game may put on what it stands for. These parts, or none.
Parts setInPieces(const Fit& f, const Parts& now) {
    Parts out;
    if (f.back || f.presses.size() != 1 || f.presses.front().what != Ask::set) return out;
    for (const uint32_t part : lacking(now, f.before))
        if (std::find(std::begin(kOfTyres), std::end(kOfTyres), placeOf(part)) != std::end(kOfTyres)) out.push_back(part);
    return out;
}
// A standing car sleeps: its springs take a new height only when something moves it. A nudge, and none while it drives or flies.
void wakeSprings(const Fit& f) {
    const bool height = std::any_of(f.wants.begin(), f.wants.end(), [](const Want& w) { return w.place == joaat("suspension_front") || w.place == joaat("suspension_rear"); });
    if (!height || !(speedOf(f.car) < 0.5f) || inAir(f.car) || inWater(f.car)) return;
    vh::invoke<void>(0x09931CBB0403BB8Cull, f.car, TRUE);  // SET_ENTITY_DYNAMIC
    vh::invoke<void>(0x0F1DF8CF8EFCEE52ull, f.car);        // ACTIVATE_PHYSICS
    pushDown(f.car, 0.2f);
}
bool offered(const Fit& f) {  // the vehicle's own list has it: then it is not the kit that lacks it. False also while that list is not read
    const Parts own = carparts::fitting(goodsOf(f.car).number);
    return std::any_of(f.wants.begin(), f.wants.end(), [&](const Want& w) { return w.part && holds(own, w.part); });
}
Parts missing(const Fit& f, const Parts& now) { return lacking(f.mending ? f.before : f.owed, now); }
void leave(const Fit& f) {  // you changed over before it was read back
    remember(f);
    Parts now;
    if (!partsOf(f.car, now)) return keep(f.car, f.owed);
    keep(f.car, missing(f, now));
    if (!f.mending) keep(f.car, fallen(f, now));
}
bool alike(const Press& a, const Press& b) {
    return a.what == b.what && a.row == b.row && a.where == b.where && a.direction == b.direction && a.tyres.part == b.tyres.part;
}
// Of the kinds of tyres, and of the sets for one place, only the last choice counts, of the steps each one.
void addPress(std::vector<Press>& list, const Press& press) {
    if (press.what == Ask::set || press.what == Ask::kind)
        list.erase(std::remove_if(list.begin(), list.end(), [&](const Press& p) {
            return p.what == press.what && (press.what == Ask::kind || placeOf(p.tyres.part) == placeOf(press.tyres.part));
        }), list.end());
    list.push_back(press);
}
void dropLike(const Press& press) {  // the next ones that ask for the same
    while (!g_single.list.empty() && alike(g_single.list.front(), press)) g_single.list.erase(g_single.list.begin());
}
bool waits(const Vehicle& v, const Press& press) {  // behind those that are done one by one
    if (g_single.running || g_single.list.empty()) return false;
    if (g_single.car != v) return g_single.list.clear(), false;
    addPress(g_single.list, press);
    return true;
}
void begin(const Vehicle& v, const Parts& parts, const std::vector<Want>& wants, const std::string& title, const std::string& said, uint64_t now, const Press& press) {
    const uint64_t model = modelOf(v);
    for (const Want& w : wants)
        if (w.part && neverOn(model, w.part, w.place)) return say("Not on this vehicle: a boost here crashes the game when it is called");
    if (!g_fit.on || g_fit.car != v) {
        if (g_fit.on) leave(g_fit);
        g_fit = {}, g_fit.car = v, g_fit.before = parts;
    }
    g_fit.owed = missing(g_fit, parts);
    if (g_fit.mending) g_fit.mending = g_fit.again = false, g_fit.wants.clear(), g_fit.presses.clear();  // `before` stays: old parts may still be missing
    g_fit.on = true, g_fit.back = press.what == Ask::back, g_fit.title = title, g_fit.said = said, g_fit.since = now;
    if (g_fit.back) g_fit.presses.clear();
    addPress(g_fit.presses, press);
    for (const Want& w : wants) {
        set(g_fit.wants, w);
        host::logLine(text("VINCO: %s: place 0x%08X holds 0x%08X, wanted 0x%08X", title.c_str(), w.place, inPlace(parts, w.place), w.part));
        apply(v, parts, w);
    }
}
bool fulfilled(const Parts& parts, const Want& w) { return w.part ? holds(parts, w.part) : inPlace(parts, w.place) == 0; }
// The end of an undo. What came back is forgotten; what is still missing stays known, so that the row can be pressed again.
void endBack(const Parts& parts, const Parts& missing) {
    const Fit f = std::move(g_fit);
    g_fit = {};
    std::vector<Want> open;
    for (const Want& w : f.wants)
        if (!fulfilled(parts, w)) open.push_back(w);
    for (const uint32_t part : missing)
        if (const uint32_t place = keyOf(part); !find(f.wants, place)) set(open, {place, part});
    if (open.empty() && missing.empty()) {
        g_own.forget(f.car);
        return say(f.said);
    }
    host::logLine(text("VINCO: %s: %d slot(s) not as before, %d part(s) of the car missing", f.title.c_str(), static_cast<int>(open.size()), static_cast<int>(missing.size())));
    ownFor(f.car).held = std::move(open);
    sayLost();
}

// The vehicle you sit in and its parts; false: said why not.
bool ready(const char* topic, Vehicle& v, Parts& parts) {
    v = host::myVehicle();
    if (!v.valid()) return say(std::string(topic) + ": get into a vehicle first"), false;
    if (carparts::state() != carparts::State::ready) return say(noListYet()), false;
    if (!partsOf(v, parts)) return say(std::string(topic) + ": the vehicle's parts could not be read"), false;
    return true;
}
bool takesThem(const char* topic, const Vehicle& v, const Parts& parts) {  // stance and tyres are for the road
    if (kindOf(v, &parts) != Kind::other) return true;
    return say(std::string(topic) + ": only for cars, motorbikes and bicycles"), false;
}

Kind (*g_kinds)(uint64_t) = nullptr;
struct {
    uint64_t model = 0;
    Kind kind = Kind::car;
    bool known = false;
} g_kind;
int g_pressed = 0;
bool g_pressing = false, g_forceOff = false, g_goodsOff = false;
ByThing<uint64_t> g_asked(kCars);  // when each vehicle was last asked whether it needs a repair; 0: never
TyresTried g_tried;

}  // namespace

std::string noListYet(bool goodsToo) {
    std::string why;
    if (carparts::state(nullptr, &why) == carparts::State::off || (goodsToo && goods::state(nullptr, &why) == goods::State::off)) return why;
    return "The game's list of vehicle parts is not read yet: try again in a moment";
}

// ---- The parts of a vehicle -------------------------------------------------------------------------------------------
Parts lacking(const Parts& all, const Parts& has) {
    Parts out;
    std::set_difference(all.begin(), all.end(), has.begin(), has.end(), std::back_inserter(out));
    return out;
}
bool holds(const Parts& parts, uint32_t part) { return std::binary_search(parts.begin(), parts.end(), part); }

bool partsOf(const Vehicle& v, Parts& out) {
    constexpr int kMost = 1024;
    out.assign(kMost, 0);
    const int count = v.valid() ? getVehicleParts(v, out.data(), kMost) : -1;
    out.resize(static_cast<std::size_t>(std::clamp(count, 0, kMost)));
    out = inOrder(std::move(out));
    return count >= 0;
}
uint32_t placeOf(uint32_t part) {
    if (!part) return 0;
    if (const carparts::Part* const known = carparts::find(part)) return known->place;
    const int place = vh::invoke<int>(0xAC7E989CA0303B7Aull, static_cast<int>(part));  // gives the part back when it knows none
    return place == -1 || place == static_cast<int>(part) ? 0 : static_cast<uint32_t>(place);
}
void put(const Vehicle& v, uint32_t part) {
    if (part && !addVehiclePart(v, part)) vh::invoke<void>(0xF8D9720AB9633C40ull, v, static_cast<int>(part));
}
void take(const Vehicle& v, uint32_t part) {
    if (part && !removeVehiclePart(v, part)) vh::invoke<void>(0xBAF45734DD937C4Eull, v, static_cast<int>(part));
}
bool neverOn(uint64_t model, uint32_t part, uint32_t place) {
    constexpr uint64_t kFireEngine = 0x9F174535F0776A5Bull, kWheelchair = 0x7F6580222551992Eull;
    return (model == kFireEngine || model == kWheelchair) && (part == 0x1B6F6504 || part == 0x587B20F4 || place == joaat("boost"));
}

Parts thrownOff(const Parts& before, const Parts& now, PlaceFn place, Look look, const std::vector<uint32_t>& meant, int nameless) {
    std::vector<uint32_t> filled;
    uint32_t came = 0;  // kinds of places that got something, one bit each
    int balance = 0;    // of parts without a known place: came minus went
    for (const uint32_t part : now) {
        const uint32_t at = place(part);
        const bool fresh = !holds(before, part);
        if (!at) {
            balance += fresh;
            continue;
        }
        filled.push_back(at);
        if (!fresh) continue;
        if (const Carrier* const c = carrierOf(at)) came |= 1u << c->kind;
        if (at == kBullBar) came |= 1u << kFrontBumper;  // it stands in for the bumper
    }
    Parts gone, unknown;
    for (const uint32_t part : before) {
        if (holds(now, part)) continue;
        const uint32_t at = place(part);
        if (!at) {
            --balance, unknown.push_back(part);
            continue;
        }
        const Carrier* const c = carrierOf(at);
        if (!c || (c->size && look == Look::version) || came >> c->kind & 1) continue;
        if (std::find(filled.begin(), filled.end(), at) == filled.end() && std::find(meant.begin(), meant.end(), at) == meant.end()) gone.push_back(part);
    }
    if (balance < 0 && -balance > nameless) gone.insert(gone.end(), unknown.begin(), unknown.end());
    return inOrder(std::move(gone));
}
Parts thrownOffBy(uint32_t part, const Parts& before, const Parts& now, PlaceFn place, bool ofWheels) {
    const uint32_t own = place(part);
    const Carrier* const c = carrierOf(own);
    std::vector<uint32_t> meant;
    if (holds(now, part)) meant.push_back(own);  // when it is not on the car, its own place may not have been emptied for it either
    Parts gone = thrownOff(before, now, place, Look::fit, meant, ofWheels || (c && c->kind < kFirstOfBody) ? 0 : 2);
    if (own != kWheels || !holds(now, part)) return gone;
    // No stand-in for the car's own rims. And whatever the places are called: what comes alone and drives out several parts of other places is no rim.
    const Parts went = lacking(before, now);
    const auto filled = [&](uint32_t at) { return std::any_of(now.begin(), now.end(), [&](uint32_t p) { return place(p) == at; }); };
    const bool alone = !holds(before, part) && lacking(now, before).size() == 1, others = std::none_of(went.begin(), went.end(), [&](uint32_t p) { return place(p) == own; });
    for (const uint32_t old : went)
        if ((alone && others && went.size() > 1) || (place(old) == kRims && !filled(kRims))) gone.push_back(old);
    return inOrder(std::move(gone));
}

// ---- Stance -----------------------------------------------------------------------------------------------------------
const char* titleOf(Row row) { return facts(row).title; }
uint32_t firstPlace(Row row) { return facts(row).place; }
uint32_t stepPart(Row row, Where end, Kind kind, int step) {
    if (step < facts(row).least || step > facts(row).most) return 0;
    const std::string word = stepWord(row, end, kind, step);
    return word.empty() ? 0 : named(word);
}
Steps stepsOf(Row row, Where end, Kind kind) {
    Steps out;
    const auto live = [&](uint32_t part) {
        const carparts::Part* const known = part ? carparts::find(part) : nullptr;
        if (known && !out.place) out.place = known->place;
        return known != nullptr;
    };
    if (row == Row::wheelSize) {
        if (end == Where::rear) return out;
        out.place = end == Where::front ? facts(row).front : facts(row).place;
        for (const carparts::Part& part : carparts::inPlace(out.place)) {
            int inches = 0;
            if (!inchesOf(part.id, &inches) || inches < facts(row).least || inches > facts(row).most) continue;
            if (!inches) out.standard = out.standard ? out.standard : part.id;
            else if (std::none_of(out.list.begin(), out.list.end(), [&](const Step& s) { return s.step == inches; })) out.list.push_back({inches, part.id});
        }
    } else {
        for (const int way : {-1, 1})
            for (int n = 1;; ++n) {
                const uint32_t part = stepPart(row, end, kind, way * n);
                if (!live(part)) break;
                out.list.push_back({way * n, part});
            }
        if (const uint32_t part = stepPart(row, end, kind, 0); live(part)) out.standard = part;
    }
    if (out.list.empty()) return {};
    out.list.push_back({0, 0});
    std::sort(out.list.begin(), out.list.end(), [](const Step& a, const Step& b) { return a.step < b.step; });
    return out;
}
const Step* onCar(const Steps& steps, const Parts& parts) {
    for (const Step& s : steps.list)
        if (s.part ? holds(parts, s.part) : steps.standard && holds(parts, steps.standard)) return &s;
    return nullptr;
}
const Step* next(const Steps& steps, int from, int direction) {
    const Step* best = nullptr;
    for (const Step& s : steps.list)
        if (direction < 0 ? s.step < from && (!best || s.step > best->step) : s.step > from && (!best || s.step < best->step)) best = &s;
    return best;
}
std::string stepText(Row row, int step) {
    const RowFacts& f = facts(row);
    return step ? text("%s: %d %s", f.title, std::abs(step), step < 0 ? f.lower : f.higher) : std::string(f.title) + ": standard";
}

void stance(Row row, Where where, int direction, uint64_t now) {
    Vehicle v;
    Parts parts;
    if (!direction || !ready("Stance", v, parts) || !takesThem("Stance", v, parts)) return;
    if (where == Where::rear && row != Row::height) return say("Stance: only the ride height can be set for the rear alone");
    const Press press{Ask::step, row, where, direction < 0 ? -1 : 1};
    if (waits(v, press)) return;
    const Kind kind = kindOf(v, &parts);
    std::vector<Where> ends{where};
    if (row == Row::height && where == Where::all) ends = {Where::front, Where::rear};
    std::vector<Want> wants;
    int shown = 0;
    for (std::size_t n = 0; n < ends.size(); ++n) {
        const Steps steps = stepsOf(row, ends[n], kind);
        if (steps.list.empty())
            return say(where == Where::front ? "Stance: the game has no steps of this kind for the front alone: choose all wheels" : "Stance: the game has no steps of this kind for this vehicle");
        int from = 0;
        const Want* const wanted = g_fit.on && !g_fit.mending && g_fit.car == v ? find(g_fit.wants, steps.place) : nullptr;
        if (wanted) {  // pressed again before the last one was read back
            for (const Step& s : steps.list)
                if (s.part && s.part == wanted->part) from = s.step;
        } else if (const Step* const has = onCar(steps, parts)) from = has->step;
        const Step* const to = next(steps, from, direction);
        if (!to) return say(std::string(titleOf(row)) + ": no further step");  // both ends together, so the car keeps its lie
        uint32_t part = to->part;
        if (!part) {  // back to what the car came with, if that is none of the steps
            const uint32_t was = original(v, parts, steps.place);
            const bool step = std::any_of(steps.list.begin(), steps.list.end(), [&](const Step& s) { return s.part && s.part == was; });
            part = !was ? 0 : step ? steps.standard : was;
        }
        if (!n) shown = to->step;
        wants.push_back({steps.place, part});
    }
    begin(v, parts, wants, titleOf(row), stepText(row, shown), now, press);
}
void stanceBack(uint64_t now) {
    Vehicle v;
    Parts parts;
    if (!ready("Stance", v, parts)) return;
    if (!g_single.running) g_single.list.clear();
    if (g_fit.on && g_fit.car == v) keep(v, missing(g_fit, parts));
    std::vector<Want> wants;
    if (const Own* const own = ownOf(v)) wants = own->held;
    if (g_fit.on && g_fit.car == v)
        for (const Want& w : g_fit.wants)
            if (!find(wants, w.place)) wants.push_back({w.place, inPlace(g_fit.before, w.place)});
    if (wants.empty()) return say("Stance: nothing changed on this vehicle");
    ownFor(v).held = wants;  // known until it is there again
    const std::string said = text("Stance and tyres: %d slot(s) as before", static_cast<int>(wants.size()));
    begin(v, parts, wants, "Stance and tyres", said, now, {Ask::back});
}

// ---- Tyres ------------------------------------------------------------------------------------------------------------
std::vector<Tyres> tyreSets() {
    struct Sorted {
        std::string key;
        Tyres set;
    };
    std::vector<Sorted> all;
    for (const uint32_t hash : goods::tyres())
        if (const goods::Good* const good = goods::find(hash); good && good->linked) {
            std::string name = goods::name(hash);
            std::string key = goods::sortKey(name);
            all.push_back({std::move(key), {std::move(name), good->linked}});
        }
    std::sort(all.begin(), all.end(), [](const Sorted& a, const Sorted& b) { return a.key != b.key ? a.key < b.key : a.set.part < b.set.part; });
    std::vector<Tyres> out;
    for (Sorted& s : all) out.push_back(std::move(s.set));
    return out;
}
std::vector<Tyres> tyreKinds(Kind kind) {
    std::vector<Tyres> out{{"As the game made it", 0}};
    const auto add = [&](std::string title, uint32_t part) {
        if (carparts::find(part)) out.push_back({std::move(title), part});
    };
    for (const TyreWord& t : kTyreWords) {
        if (t.kind != kind) continue;
        add(t.title, tyrePart(t, "all"));
        if (t.ends) add(std::string(t.title) + ", front", tyrePart(t, "front")), add(std::string(t.title) + ", rear", tyrePart(t, "rear"));
    }
    return out;
}
int kindOn(const std::vector<Tyres>& kinds, const Parts& parts) {
    int has = 0;
    for (std::size_t n = 0; n < kinds.size(); ++n)
        if (kinds[n].part && holds(parts, kinds[n].part)) has = static_cast<int>(n);
    return has;
}
void fitTyres(const Tyres& set, uint64_t now) {
    Vehicle v;
    Parts parts;
    if (!ready("Tyres", v, parts) || !takesThem("Tyres", v, parts)) return;
    const uint32_t place = placeOf(set.part);
    if (!place) return say("Tyres: the game knows no slot for " + set.name);
    const Press press{Ask::set, Row::height, Where::all, 0, set};
    if (waits(v, press)) return;
    begin(v, parts, {{place, set.part}}, set.name, "Fitted on this vehicle: " + set.name, now, press);
}
void fitKind(const Tyres& kind, uint64_t now) {
    Vehicle v;
    Parts parts;
    if (!ready("Tyres", v, parts) || !takesThem("Tyres", v, parts)) return;
    const uint32_t place = placeOf(kind.part);
    if (kind.part && !place) return say("Tyres: the game knows no slot for " + kind.name);
    const Press press{Ask::kind, Row::height, Where::all, 0, kind};
    if (waits(v, press)) return;
    std::vector<Want> wants;
    if (place) wants.push_back({place, kind.part});
    // A set for all wheels and one for the front may sit in places of their own: the others get back what the game gave them. A kind that was
    // there before we came is the game's only if a version of this model has it; else it was fitted in an earlier session and goes, too.
    const std::vector<Tyres> kinds = tyreKinds(kindOf(v, &parts));
    const std::vector<const carparts::Preset*> versions = carparts::presetsOf(modelOf(v));
    for (const Tyres& other : kinds)
        if (const uint32_t at = placeOf(other.part); at && !find(wants, at)) {
            uint32_t was = original(v, parts, at);
            const bool fitted = was && std::any_of(kinds.begin(), kinds.end(), [&](const Tyres& t) { return t.part == was; });
            if (fitted && std::none_of(versions.begin(), versions.end(), [&](const carparts::Preset* p) { return std::find(p->parts.begin(), p->parts.end(), was) != p->parts.end(); })) was = 0;
            const bool underWay = g_fit.on && g_fit.car == v && find(g_fit.wants, at);
            if (underWay || inPlace(parts, at) != was) wants.push_back({at, was});
        }
    if (wants.empty()) return say("Stance: nothing changed on this vehicle");
    begin(v, parts, wants, kind.name, kind.part ? "Fitted on this vehicle: " + kind.name : "Tyres: as the game made it", now, press);
}

namespace {
void tried(const Fit& f, bool refused) {
    if (f.presses.size() == 1 && (f.presses.front().what == Ask::set || f.presses.front().what == Ask::kind)) g_tried = {modelOf(f.car), f.presses.front().tyres.part, refused};
}
void nextPress(uint64_t now) {
    if (g_single.list.empty()) return;
    if (host::myVehicle() != g_single.car) return g_single.list.clear();
    const Press press = g_single.list.front();
    g_single.list.erase(g_single.list.begin());
    g_single.running = true;
    switch (press.what) {
    case Ask::step: stance(press.row, press.where, press.direction, now); break;
    case Ask::set: fitTyres(press.tyres, now); break;
    case Ask::kind: fitKind(press.tyres, now); break;
    case Ask::back: stanceBack(now); break;
    }
    g_single.running = false;
    if (!g_fit.on) dropLike(press);  // the row ends here: said once, not for every press
}
}  // namespace

TyresTried tyresTried() { return std::exchange(g_tried, {}); }
bool busy() { return g_fit.on || !g_single.list.empty(); }
void tick(uint64_t now) {
    if (!g_fit.on) return nextPress(now);
    if (now - g_fit.since < kLook) return;
    Fit& f = g_fit;
    const bool last = now - f.since >= kPatience;
    // The parts of a vehicle are a list of up to a thousand numbers. Until the fit shows they are read every kLook ms, not in every picture.
    if (!last && f.looked > f.since && now - f.looked < kLook) return;
    f.looked = now;
    if (!exists(f.car)) return g_single.list.clear(), void(f = {});
    Parts parts;
    if (!partsOf(f.car, parts)) {
        if (!last) return;
        remember(f), keep(f.car, f.owed);  // some of it may be on
        g_single.list.clear();
        say(f.title + ": the vehicle's parts could not be read");
        return void(f = {});
    }
    if (f.mending) {
        if (!last) return;
        const Parts still = lacking(f.before, parts);
        if (!still.empty() && !f.again) {
            for (const uint32_t part : still) put(f.car, part);
            host::logLine(text("VINCO: %s: %d of the old parts put on once more", f.title.c_str(), static_cast<int>(still.size())));
            f.again = true, f.since = now;
            return;
        }
        if (f.back) return endBack(parts, still);
        keep(f.car, still);
        f = {};
        if (!still.empty()) sayLost();
        return;
    }
    const Parts fell = fallen(f, parts), pieces = last && fell.empty() ? setInPieces(f, parts) : Parts{};
    const bool on = std::all_of(f.wants.begin(), f.wants.end(), [&](const Want& w) { return fulfilled(parts, w); }) || !pieces.empty();
    if (on && fell.empty()) {
        wakeSprings(f);
        if (f.back) return endBack(parts, {});
        for (const uint32_t part : pieces) set(f.wants, {placeOf(part), part});
        remember(f), keep(f.car, missing(f, parts));
        const std::string said = f.said;
        tried(f, false);
        f = {};
        return say(said);
    }
    if (!last) return;
    if (f.back) {  // nothing is undone again, but what fell off along with it goes on again
        if (fell.empty()) return endBack(parts, {});
        host::logLine(text("VINCO: %s: %d part(s) of the car fell off, first 0x%08X - put back", f.title.c_str(), static_cast<int>(fell.size()), fell.front()));
        for (const uint32_t part : fell) put(f.car, part);
        parts.insert(parts.end(), fell.begin(), fell.end());
        f.before = inOrder(std::move(parts)), f.owed = fell, f.mending = true, f.since = now;
        return;
    }
    const bool has = offered(f);
    host::logLine(text("VINCO: %s: %s, %d part(s) of the car fell off, first 0x%08X, %d part(s) new on it, %s - put back", f.title.c_str(), on ? "fitted" : "refused", static_cast<int>(fell.size()),
                       fell.empty() ? 0u : fell.front(), static_cast<int>(lacking(parts, f.before).size()), has ? "in the car's own list" : "not known to be in the car's own list"));
    restore(f.car, f.before, parts);
    f.owed = lacking(f.before, parts);
    if (f.presses.size() > 1) {
        host::logLine(text("VINCO: %s: the last %d presses again, one by one", f.title.c_str(), static_cast<int>(f.presses.size())));
        g_single.car = f.car, g_single.list = f.presses;
    } else {
        say(f.title + (on ? ": does not fit this car" : has ? ": the game did not put it on this car." : ": this vehicle's kit has no such part"));
        tried(f, true);
        dropLike(f.presses.front());  // it would only be refused again
    }
    f.mending = true, f.since = now;
}

// ---- Grip -------------------------------------------------------------------------------------------------------------
float pressure(float level, float speed, int milliseconds) {
    if (milliseconds < 1 || milliseconds > 250 || !std::isfinite(speed) || !(level >= 0.5f) || level == 1.f) return 0.f;  // never less than half of its weight stays on the wheels
    const float k = std::min(1.f, speed / 20.f);
    if (k < 0.05f) return 0.f;
    return (level - 1.f) * 9.81f * k * k * static_cast<float>(std::min(milliseconds, 100)) / 1000.f;
}
void pressDown(int level) {
    const Vehicle v = level > 0 && level < static_cast<int>(std::size(kGrip)) ? host::myVehicle() : Vehicle{};
    if (!v.valid() || host::flying() || driverOf(v) != host::me()) return void(g_pressing = false);
    const int now = gameClock(), step = g_pressing ? static_cast<int>(static_cast<uint32_t>(now) - static_cast<uint32_t>(g_pressed)) : 0;
    g_pressed = now, g_pressing = true;
    const float change = pressure(kGrip[level], speedOf(v), step);
    if (change == 0.f || kindOf(v) == Kind::other || inAir(v) || inWater(v) || !(uprightOf(v) >= 0.35f)) return;
    pushDown(v, change);
}
void useKinds(Kind (*kinds)(uint64_t)) { g_kinds = kinds, g_kind = {}; }
Kind kindOf(const Vehicle& v, const Parts* parts) {
    if (parts)  // the tyres it has say it for certain
        for (const TyreWord& t : kTyreWords)
            if (t.kind != Kind::car && holds(*parts, tyrePart(t, "all"))) return t.kind;
    const uint64_t model = modelOf(v);
    if (!g_kind.known || g_kind.model != model) g_kind.model = model, g_kind.kind = g_kinds ? g_kinds(model) : Kind::car, g_kind.known = true;
    return g_kind.kind;
}

// ---- Repair -----------------------------------------------------------------------------------------------------------
bool worthRepair(const Health& h) {
    if (h.burst) return true;
    float worst = 1.f;
    for (float share : {h.engine, h.body, h.tank}) {
        if (!std::isfinite(share)) continue;  // not a value: no reason to shake the people in the car
        if (share > 1.5f) share /= 1000.f;
        worst = std::min(worst, share);
    }
    return worst < 0.975f || (worst < 0.999f && h.speed > 1.f);
}
bool needsRepair(const Vehicle& v, uint64_t now) {
    if (!v.valid()) return false;
    uint64_t& asked = g_asked.take(v, 0);  // a pause between two looks only: which model the number names does not matter for it
    if (asked && now - asked < 250) return false;
    asked = std::max<uint64_t>(now, 1);
    Health h;
    for (int tyre = 0; tyre < 8 && !h.burst; ++tyre) h.burst = burst(v, tyre);
    h.engine = vh::invoke<float>(0xBC4DDF7E6F240053ull, v);  // GET_VEHICLE_ENGINE_HEALTH
    h.body = vh::invoke<float>(0x81CC3E91BDEEC47Aull, v);    // GET_VEHICLE_BODY_HEALTH
    h.tank = vh::invoke<float>(0x92AF6741E1A564CAull, v);    // GET_VEHICLE_PETROL_TANK_HEALTH
    h.speed = speedOf(v);
    return worthRepair(h);
}

// ---- What the vehicle has in the game's memory --------------------------------------------------------------------------
namespace {
constexpr uint32_t kVehicleOf = 0x0D35050, kModsOf = 0x4E68150;  // from the entity to its object, from the object's number to its component
constexpr uint32_t kNumberIn = 0x9C, kGoodsIn = 0x2E0;           // in the object; in the component
// The component that carries the vehicle's parts. Not done: the text says why, for Outcome::fault `fault` has the code.
Answer componentOf(const Vehicle& v, uint64_t& component, unsigned long& fault) {
    using VehicleOf = uint64_t (*)(const void* id);
    using ModsOf = uint64_t (*)(uint32_t number);
    const uint64_t vehicleOf = image::at(kVehicleOf), modsOf = image::at(kModsOf);
    if (!vehicleOf || !modsOf) return {Outcome::notHere, 0, "not in this version of the game"};
    alignas(16) Entity id = v;
    uint64_t object = 0, look = 0;
    uint32_t number = 0;
    component = 0;
    if (!image::guarded([&] { object = reinterpret_cast<VehicleOf>(vehicleOf)(&id); }, &fault)) return {Outcome::fault, 0, "a fault on the way to the vehicle"};
    if (!image::plausible(object) || !image::read(object + kNumberIn, number)) return {Outcome::unreadable, 0, "the vehicle was not found in the game's memory"};
    if (!number) return {Outcome::unreadable, 0, "the vehicle takes no parts"};  // no entry; the lookup would answer with another vehicle's
    if (!image::guarded([&] { component = reinterpret_cast<ModsOf>(modsOf)(number); }, &fault)) return {Outcome::fault, 0, "a fault on the way to its parts"};
    if (!image::plausible(component) || !image::read(component, look)) return {Outcome::unreadable, 0, "the vehicle takes no parts"};
    return {Outcome::done, 0, ""};
}
}  // namespace
Goods goodsOf(const Vehicle& v) {
    if (g_goodsOff) return {0, "switched off for this session after a fault"};
    if (!v.valid() || !exists(v)) return {0, "no vehicle"};
    uint64_t component = 0;
    unsigned long fault = 0;
    const Answer found = componentOf(v, component, fault);
    if (found.outcome == Outcome::fault) {
        g_goodsOff = true;
        host::logLine(text("VINCO: the goods of a vehicle: fault 0x%08lX, ", fault) + found.text + " - off for this session");
    }
    if (!found.ok()) return {0, found.text};
    Goods goods;
    if (!image::read(component + kGoodsIn, goods.number)) return {0, "the number cannot be read in the component"};
    if (!goods.number) goods.why = "the vehicle has none (0 in its component)";
    return goods;
}

// ---- By force ---------------------------------------------------------------------------------------------------------
Answer fitByForce(const Vehicle& v, uint32_t part) {
    if (g_forceOff) return {Outcome::fault, 0, "force fit switched off for this session after a fault"};
    if (!exists(v) || !part) return {Outcome::refused, 0, "force fit: no vehicle"};
    if (neverOn(modelOf(v), part, placeOf(part))) return {Outcome::refused, 0, "Not on this vehicle: a boost here crashes the game when it is called"};
    const uint64_t addAnyway = image::at(0x3D1E560);
    if (!image::at(kVehicleOf) || !image::at(kModsOf) || !addAnyway) return {Outcome::notHere, 0, "force fit: not in this version of the game - nothing called"};
    const uint64_t record = carparts::record(part);
    if (!record) return {Outcome::refused, 0, "force fit: the game's list does not have this part"};

    using AddAnyway = void (*)(uint64_t mods, uint64_t record, uint32_t zero, uint8_t one);
    uint64_t mods = 0;
    unsigned long fault = 0;
    const auto off = [&] {
        g_forceOff = true;
        host::logLine(text("VINCO: force fit: fault 0x%08lX with part 0x%08X - off for this session", fault, part));
        return Answer{Outcome::fault, 0, "force fit switched off for this session after a fault"};
    };
    const Answer found = componentOf(v, mods, fault);
    if (found.outcome == Outcome::fault) return off();
    if (!found.ok()) return {found.outcome, 0, "force fit: " + found.text};
    if (!image::guarded([&] { reinterpret_cast<AddAnyway>(addAnyway)(mods, record, 0u, uint8_t{1}); }, &fault)) return off();
    return {Outcome::done, 0, "force fit: add-part called"};
}
std::string forceText(const Answer& answer, bool on) { return answer.text + (on ? " - now fitted" : " - still not on the vehicle"); }
std::string FitWatch::text(int on) const {
    if (byForce_) return forceText(answer_, on > 0);
    return on > 0 ? "fitted" : on < 0 ? "no slot known for this item; look at the vehicle" : "the game did not put it on this vehicle";
}

namespace {
// After a load the vehicles of before are gone and their numbers may name others. What a vehicle held before our changes went with it; a fit
// that was under way has nothing left to read back.
void forgetVehicles() {
    const std::size_t held = g_own.size();
    g_fit = {}, g_single = {}, g_own.clear(), g_asked.clear();
    if (held) host::logLine(text("VINCO: stance and tyres: a load - what %d vehicle(s) held before is forgotten", static_cast<int>(held)));
}
const bool g_forgetsAtLoad = forgetAtLoad(&forgetVehicles);
}  // namespace
void startAnew() { g_fit = {}, g_own.clear(), g_single = {}, g_asked.clear(), g_kind = {}, g_pressing = false, g_forceOff = false, g_goodsOff = false; }

}  // namespace vinco::carcare
