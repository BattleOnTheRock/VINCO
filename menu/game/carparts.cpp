#include "carparts.h"
#include <algorithm>
#include <memory>
#include <unordered_map>
#include "../host.h"

namespace vinco::carparts {
namespace {
using goods::at;
using goods::copyList;
using goods::joaat;
using goods::memory;
using goods::plausible;

// ---- Places -----------------------------------------------------------------------------------------------------------
constexpr GroupText kGroupTexts[] = {
    {"performance", "Performance", true, Tile::performance},
    {"wheels", "Wheels", true, Tile::wheels},
    {"stance", "Stance", true, Tile::wheels},
    {"paint", "Paint", true, Tile::paint},
    {"designs", "Designs", false, Tile::paint},
    {"body", "Car body", false, Tile::body},
    {"lights", "Lights", false, Tile::lights},
    {"tints", "Tints", true, Tile::lights},
    {"interior", "Interior", false, Tile::interior},
    {"sirens", "Sirens", false, Tile::extras},
    {"plate", "Plate", true, Tile::extras},
    {"hidden", "Hidden", false, Tile::none},
    {"more", "More", false, Tile::extras}};
static_assert(std::size(kGroupTexts) == kGroupCount);
constexpr PlaceText kPlaces[] = {
    {joaat("engine"), "Engine", Group::performance},
    {joaat("handling"), "Handling", Group::performance},
    {0x235E97C9, "Air filter", Group::performance},
    {joaat("intakes"), "Air intakes", Group::performance},
    {joaat("induction"), "Turbo and compressor", Group::performance},
    {0x845694EE, "Intake manifold", Group::performance},
    {0x895FE9CB, "Cylinder head", Group::performance},
    {0x3BE36A74, "Camshafts", Group::performance},
    {0xEFF9F698, "Valves", Group::performance},
    {0x2B3E2378, "Pistons", Group::performance},
    {0x53964537, "Fuel system", Group::performance},
    {0x6D5207FA, "Ignition", Group::performance},
    {0x21637767, "Cooling", Group::performance},
    {0x3850B474, "Sports exhaust", Group::performance},
    {joaat("boost"), "Nitrous", Group::performance},
    {joaat("transmission"), "Gearbox", Group::performance},
    {joaat("drive"), "Drivetrain", Group::performance},
    {joaat("brakes"), "Brakes", Group::performance},
    {joaat("suspension"), "Suspension", Group::performance},
    {joaat("weight"), "Weight reduction", Group::performance},
    {joaat("race_prep"), "Race preparation", Group::performance},
    {0x46E7A30F, "Complete builds", Group::performance},
    {joaat("rims"), "Rims", Group::wheels},
    {joaat("rims_rear"), "Rims, rear", Group::wheels},
    {joaat("wheels"), "Complete wheels", Group::wheels},
    {joaat("wheel_size"), "Wheel size", Group::wheels},
    {joaat("wheel_size_front"), "Wheel size, front", Group::wheels},
    {joaat("wheel_size_rear"), "Wheel size, rear", Group::wheels},
    {joaat("wheel_rim_size"), "Rim size", Group::wheels},
    {joaat("wheel_rim_size_front"), "Rim size, front", Group::wheels},
    {joaat("wheel_rim_size_rear"), "Rim size, rear", Group::wheels},
    {joaat("livery_wheel_rims"), "Rim design", Group::wheels},
    {0xE3BFB1AC, "Rim colours", Group::wheels},
    {0x69916BD7, "Rim finish", Group::wheels},
    {joaat("rims_stickers_centercap"), "Centre caps", Group::wheels},
    {0x9A861297, "Centre cap stickers", Group::wheels},
    {joaat("rims_stickers_spokes"), "Spoke stickers", Group::wheels},
    {joaat("tyre_presets"), "Tyres", Group::wheels},
    {joaat("tyre_presets_rear"), "Tyres, rear", Group::wheels},
    {joaat("tyres"), "Tyre models", Group::wheels},
    {joaat("tyres_rear"), "Tyre models, rear", Group::wheels},
    {joaat("tyres_performance"), "Tyre kind", Group::wheels},
    {joaat("tyres_tread"), "Tyre tread", Group::wheels},
    {joaat("tyres_tread_rear"), "Tyre tread, rear", Group::wheels},
    {joaat("tyres_tread_sticker"), "Tyre tread stickers", Group::wheels},
    {0x17937B6A, "Tyre sidewall", Group::wheels},
    {joaat("tyres_sidewall_sticker"), "Tyre lettering", Group::wheels},
    {joaat("tyre_remove"), "No tyres", Group::wheels},
    {joaat("brake_presets"), "Brake sets", Group::wheels},
    {joaat("brakediscs"), "Brake discs", Group::wheels},
    {joaat("brakediscs_rear"), "Brake discs, rear", Group::wheels},
    {joaat("calipers"), "Brake calipers", Group::wheels},
    {joaat("calipers_front"), "Brake calipers, front", Group::wheels},
    {joaat("calipers_rear"), "Brake calipers, rear", Group::wheels},
    {joaat("calipers_sticker"), "Caliper stickers", Group::wheels},
    {joaat("caliper_front_angle"), "Caliper position, front", Group::wheels},
    {joaat("caliper_rear_angle"), "Caliper position, rear", Group::wheels},
    {joaat("suspension_front"), "Ride height, front", Group::stance},
    {joaat("suspension_rear"), "Ride height, rear", Group::stance},
    {joaat("wheel_camber"), "Camber", Group::stance},
    {joaat("wheel_camber_front"), "Camber, front", Group::stance},
    {joaat("wheel_camber_rear"), "Camber, rear", Group::stance},
    {joaat("wheel_width"), "Wheel width", Group::stance},
    {joaat("wheel_width_front"), "Wheel width, front", Group::stance},
    {joaat("wheel_width_rear"), "Wheel width, rear", Group::stance},
    {joaat("wheel_spacing"), "Track width", Group::stance},
    {joaat("wheel_spacing_front"), "Track width, front", Group::stance},
    {joaat("wheel_spacing_rear"), "Track width, rear", Group::stance},
    {joaat("wheel_rim_offset"), "Rim offset", Group::stance},
    {joaat("wheel_rim_offset_front"), "Rim offset, front", Group::stance},
    {joaat("wheel_rim_offset_rear"), "Rim offset, rear", Group::stance},
    {joaat("wheel_suspension_spacing"), "Axle width", Group::stance},
    {joaat("wheel_suspension_spacing_front"), "Axle width, front", Group::stance},
    {joaat("wheel_suspension_spacing_rear"), "Axle width, rear", Group::stance},
    {joaat("paint1_colour"), "Paint 1", Group::paint},
    {joaat("paint2_colour"), "Paint 2", Group::paint},
    {joaat("paint3_colour"), "Paint 3", Group::paint},
    {joaat("paint4_colour"), "Paint 4", Group::paint},
    {joaat("paint5_colour"), "Paint 5", Group::paint},
    {joaat("paint1_premix"), "Ready mix 1", Group::paint},
    {joaat("paint2_premix"), "Ready mix 2", Group::paint},
    {joaat("paint3_premix"), "Ready mix 3", Group::paint},
    {joaat("paint4_premix"), "Ready mix 4", Group::paint},
    {joaat("paint5_premix"), "Ready mix 5", Group::paint},
    {0x1B060A0C, "Paint kind", Group::paint},
    {joaat("paint1_type"), "Paint kind 1", Group::paint},
    {joaat("paint2_type"), "Paint kind 2", Group::paint},
    {joaat("paint3_type"), "Paint kind 3", Group::paint},
    {joaat("paint4_type"), "Paint kind 4", Group::paint},
    {joaat("livery"), "Design", Group::designs},
    {joaat("livery_layer_2"), "Design, second layer", Group::designs},
    {joaat("livery_roof"), "Roof design", Group::designs},
    {joaat("livery_bumper_f"), "Bumper design, front", Group::designs},
    {joaat("livery_bumper_r"), "Bumper design, rear", Group::designs},
    {0xD2D6ADDC, "Trim", Group::designs},
    {0x129C95B7, "Motorbike colours", Group::designs},
    {0xF7BA2819, "Motorbike engine colours", Group::designs},
    {0xA111027A, "Motorbike exhaust colours", Group::designs},
    {0x19B52CA7, "Motorbike trim colours", Group::designs},
    {0xEE4632B2, "Boat paint scheme", Group::designs},
    {joaat("sticker"), "Sticker", Group::designs},
    {joaat("stickers"), "Stickers", Group::designs},
    {0xD1588A4A, "Sticker set", Group::designs},
    {joaat("stickers_windscreen_front"), "Windscreen stickers", Group::designs},
    {joaat("stickers_windscreen_sunstrip"), "Sun strip", Group::designs},
    {joaat("stickers_windscreen_rear"), "Rear window stickers", Group::designs},
    {joaat("stickers_windows_side"), "Side window stickers", Group::designs},
    {joaat("stickers_headlight"), "Headlight stickers", Group::designs},
    {joaat("stickers_truckback"), "Stickers on the back of a truck", Group::designs},
    {joaat("stickers_outboard"), "Outboard motor stickers", Group::designs},
    {joaat("stickers_warning"), "Warning stickers", Group::designs},
    {joaat("spoiler_stickers"), "Spoiler stickers", Group::designs},
    {joaat("badges_sticker"), "Badge stickers", Group::designs},
    {joaat("aerocovers_sticker"), "Wheel cover stickers", Group::designs},
    {0x12E67559, "Rear window picture, small", Group::designs},
    {0x9D8534A4, "Rear window picture, medium", Group::designs},
    {0x90F3C780, "Rear window picture, large", Group::designs},
    {0x24976C6B, "Rear window picture, whole window", Group::designs},
    {0x9128A436, "Rear window picture, pickup", Group::designs},
    {0x0E13A5CB, "Dealer's window sticker", Group::designs},
    {0x87367F06, "Dealer's banner", Group::designs},
    {0x6C5A65DF, "Price sticker", Group::designs},
    {0x5D86BFB4, "Learner plate", Group::designs},
    {joaat("vehicle_tags_partner"), "Partner tags", Group::designs},
    {joaat("stickers_bus_routes"), "Bus route", Group::designs},
    {joaat("stickers_train_routes"), "Train route", Group::designs},
    {joaat("sign_taxi_number"), "Taxi number", Group::designs},
    {joaat("sign_train_number"), "Train number", Group::designs},
    {joaat("sign_flight_number"), "Flight number", Group::designs},
    {joaat("sign_boat_number"), "Boat number", Group::designs},
    {joaat("sign_boat_number_remove"), "Boat number, off", Group::designs},
    {joaat("sign_boat_name"), "Boat name", Group::designs},
    {0x0DE015EA, "Unit number", Group::designs},
    {0x578DE5E6, "Sign colour", Group::designs},
    {joaat("bumper_f"), "Bumper, front", Group::body},
    {joaat("bumper_r"), "Bumper, rear", Group::body},
    {joaat("bonnet"), "Hood", Group::body},
    {joaat("wings"), "Fenders", Group::body},
    {joaat("wing_l"), "Fender, left", Group::body},
    {joaat("wing_r"), "Fender, right", Group::body},
    {joaat("skirts"), "Side skirts", Group::body},
    {joaat("doors"), "Doors", Group::body},
    {joaat("doors_front"), "Doors, front", Group::body},
    {joaat("doors_rear"), "Doors, rear", Group::body},
    {joaat("roof"), "Roof", Group::body},
    {joaat("boot"), "Trunk", Group::body},
    {joaat("spoiler"), "Spoiler", Group::body},
    {joaat("aero"), "Aero parts", Group::body},
    {joaat("grill"), "Grille", Group::body},
    {joaat("windows"), "Windows", Group::body},
    {0x63E56DDF, "Car body", Group::body},
    {0xA657751C, "Frame", Group::body},
    {joaat("chassis"), "Chassis parts", Group::body},
    {joaat("mod_styling"), "Styling", Group::body},
    {joaat("exhaust"), "Exhaust", Group::body},
    {0x2A1B3FE0, "Exhaust flames", Group::body},
    {0x8A9ADBB6, "Exhaust manifold", Group::body},
    {joaat("bullbars"), "Bull bars", Group::body},
    {joaat("snorkel"), "Snorkel", Group::body},
    {joaat("aerials"), "Antennas", Group::body},
    {joaat("truckbed"), "Truck bed", Group::body},
    {0xD450D996, "Cargo", Group::body},
    {joaat("cargo"), "Things as cargo", Group::body},
    {joaat("towing"), "Towing gear", Group::body},
    {joaat("curbfeelers"), "Curb feelers", Group::body},
    {joaat("badges"), "Badges", Group::body},
    {joaat("plaques"), "Plaques", Group::body},
    {joaat("propset_exterior"), "Things outside", Group::body},
    {joaat("dirt"), "Dirt", Group::body},
    {joaat("restoration_bumper_f"), "Restore front bumper", Group::body},
    {joaat("restoration_bumper_r"), "Restore rear bumper", Group::body},
    {joaat("restoration_bonnet"), "Restore hood", Group::body},
    {joaat("restoration_wings"), "Restore fenders", Group::body},
    {joaat("restoration_skirts"), "Restore side skirts", Group::body},
    {joaat("restoration_doors"), "Restore doors", Group::body},
    {joaat("restoration_boot"), "Restore trunk", Group::body},
    {joaat("restoration_grill"), "Restore grille", Group::body},
    {joaat("restoration_trim"), "Restore trim", Group::body},
    {joaat("restoration_chassis"), "Restore engine bay", Group::body},
    {joaat("lights_front"), "Headlights", Group::lights},
    {joaat("lights_roof"), "Roof lights", Group::lights},
    {joaat("lights_truckbed"), "Truck bed lights", Group::lights},
    {joaat("searchlight"), "Searchlight", Group::lights},
    {joaat("lights_rims"), "Rim lights", Group::tints},
    {joaat("lights_rims_rear"), "Rim lights, rear", Group::tints},
    {joaat("light_tint_front"), "Headlight tint", Group::tints},
    {joaat("light_tint_rear"), "Tail light tint", Group::tints},
    {joaat("window_tint_f_windscreen"), "Windscreen tint", Group::tints},
    {joaat("window_tint_r_windscreen"), "Rear window tint", Group::tints},
    {joaat("window_tint_f_windows"), "Side window tint, front", Group::tints},
    {joaat("window_tint_r_windows"), "Side window tint, rear", Group::tints},
    {joaat("window_tints_layouts"), "Window tint pattern", Group::tints},
    {0xA008B82C, "Window tint 1", Group::tints},
    {0x8ECA95B0, "Window tint 2", Group::tints},
    {0xA6C3459D, "Window tint 3", Group::tints},
    {joaat("interior"), "Interior", Group::interior},
    {0x7E462AEC, "Interior colours", Group::interior},
    {0x3957BE3F, "Interior pattern", Group::interior},
    {joaat("seats"), "Seats", Group::interior},
    {joaat("seat_lf"), "Seat, front left", Group::interior},
    {joaat("seat_rf"), "Seat, front right", Group::interior},
    {joaat("steering"), "Steering wheel", Group::interior},
    {joaat("steering_stickers"), "Steering wheel stickers", Group::interior},
    {0x4C41A65E, "Steering angle", Group::interior},
    {joaat("speakers"), "Speakers", Group::interior},
    {joaat("radio"), "Radio", Group::interior},
    {joaat("propset_interior"), "Things inside", Group::interior},
    {joaat("propset_interior_door"), "Things in the doors", Group::interior},
    {joaat("propset_interior_seat"), "Things on the seats", Group::interior},
    {0x3C382D35, "Engine bay colours", Group::interior},
    {0xFB653F49, "Engine bay pattern", Group::interior},
    {joaat("sirens_roof"), "Light bar", Group::sirens},
    {joaat("sirens_ext"), "Sirens", Group::sirens},
    {joaat("sirens_interior"), "Sirens inside", Group::sirens},
    {joaat("siren_sfx"), "Siren sound", Group::sirens},
    {joaat("plate_text"), "Plate text", Group::plate},
    {0x5F2AC772, "Plate style", Group::plate},
    {joaat("plate_front"), "Plate, front", Group::plate},
    {joaat("plate_front_rear"), "Plate, front and rear", Group::plate},
    {joaat("tracker"), "Tracker", Group::hidden},
};
// The groups of these places are open to every vehicle, but the lists of a car (2026-12-24) leave some of their parts out: only what the
// vehicle's own list has is offered.
constexpr uint32_t kOwnOnly[] = {
    joaat("rims"), joaat("rims_rear"), joaat("rims_stickers_spokes"), joaat("tyres"), joaat("tyres_rear"), joaat("tyres_tread_rear"), joaat("tyres_tread_sticker"),
    joaat("brakediscs_rear"), joaat("calipers_front"), joaat("calipers_rear"), joaat("paint1_type"), joaat("paint2_type"), joaat("paint3_type"), joaat("paint4_type"),
    joaat("lights_rims_rear"), joaat("plate_front"), joaat("plate_front_rear")};
const std::unordered_map<uint32_t, const PlaceText*>& placeIndex() {
    static const auto all = [] {
        std::unordered_map<uint32_t, const PlaceText*> m;
        for (const PlaceText& p : kPlaces) m.emplace(p.place, &p);
        return m;
    }();
    return all;
}

// ---- Where things stand in the game's memory (build 1.0.2.1) ----------------------------------------------------------
// A table is a pointer to an object with a count and a list of offsets; a record is the one base address plus its offset, 0 is empty.
constexpr uint32_t kBase = 0xAB83EC0, kPartTable = 0xAB83EB8, kPresetTable = 0xA922F18, kKitTable = 0xA922F20;
constexpr uint32_t kMostRecords = 65535, kMostInPreset = 512;
constexpr int kMayLose = 100;  // records that cannot be read: in the last round they are left out, before that they cost the round
constexpr int kTries = 3;      // to read the own list of a vehicle, then it rests until the next load
constexpr uint64_t kTryAgain = 1000;  // ms
constexpr std::size_t kRecordBytes = 0x68, kInfoBytes = 0x30;

struct ById {
    bool operator()(const Part& a, const Part& b) const { return a.id < b.id; }
};
struct ByPlace {
    bool operator()(const Part& a, const Part& b) const { return a.place < b.place; }
    bool operator()(const Part& a, uint32_t b) const { return a.place < b; }
    bool operator()(uint32_t a, const Part& b) const { return a < b.place; }
};
struct ByModel {
    bool operator()(const Preset& a, const Preset& b) const { return a.model < b.model; }
    bool operator()(const Preset& a, uint64_t b) const { return a.model < b; }
    bool operator()(uint64_t a, const Preset& b) const { return a < b.model; }
};
struct Kit {
    uint32_t id, offset;
};
struct Lists {
    std::vector<Part> byId, byPlace;
    std::vector<Preset> presets;
    std::vector<std::pair<uint32_t, uint32_t>> presetAt;  // number -> index, by number
    std::vector<Kit> kits;                                // by number
    const Part* find(uint32_t id) const {
        const auto i = std::lower_bound(byId.begin(), byId.end(), id, [](const Part& p, uint32_t n) { return p.id < n; });
        return i != byId.end() && i->id == id ? &*i : nullptr;
    }
};
std::shared_ptr<const Lists> g_now, g_before;
unsigned g_version = 0;
std::unordered_map<uint32_t, std::string> g_names;
struct Fitting {
    uint32_t kit = 0;
    unsigned version = 0;
    int faults = 0;       // tries in which something of it could not be read
    uint64_t tried = 0;   // ms
    std::vector<uint32_t> parts;
    Offer offer;
};
constexpr std::ptrdiff_t kKept = 8;
std::vector<Fitting> g_fitting;  // the last few vehicles, those that are not read yet, and until the next load all that had a fault: their tries count
std::vector<uint32_t> g_strangers;  // numbers that are no vehicle goods: each is said once
uint64_t g_ms = 0;               // of the last tick

uint64_t baseNow(bool* fault = nullptr) {  // 0: not there, or a fault
    uint64_t base = 0;
    const uint64_t place = memory().place(kBase);
    const bool read = !place || memory().copy(place, &base, sizeof base);
    if (fault) *fault = !read;
    return read && plausible(base) ? base : 0;
}

class Reader final : public goods::LiveList {
public:
    Reader() : LiveList("the game's list of vehicle parts") {}

private:
    enum Do { kOffsets, kParts, kSecond, kSortId, kSortPlace, kTwice, kTwiceInPlace, kPresetOffsets, kPresets, kSortPresets, kKitOffsets, kKits };
    struct Table {
        uint64_t list = 0;
        uint32_t count = 0;
        bool there = false, read = true;
    };
    static Table table(uint32_t rva) {
        Table t;
        uint64_t object = 0;
        uint8_t head[0x20];
        const uint64_t place = memory().place(rva);
        t.read = !place || (memory().copy(place, &object, sizeof object) && (!plausible(object) || memory().copy(object, head, sizeof head)));
        if (!t.read || !plausible(object)) return t;
        t.count = at<uint32_t>(head, 0x14), t.list = at<uint64_t>(head, 0x18);
        t.there = t.count && plausible(t.list);
        return t;
    }
    // The parts are worth having without the versions and the vehicles: these may be missing, in the last round also because of a fault.
    bool mustRead(uint32_t rva) const { return rva == kPartTable || !lastRound(); }
    Go mark(uint64_t& sum) override {
        bool fault = false;
        sum = baseNow(&fault);
        if (fault) return fail("the address of the records cannot be read");
        if (!sum) return Go::later;
        for (const uint32_t rva : {kPartTable, kPresetTable, kKitTable}) {
            const Table t = table(rva);
            if (!t.read && mustRead(rva)) return fail("the head of a table cannot be read");
            if (!t.there && rva == kPartTable) return Go::later;
            sum = (sum ^ t.list) * 0x100000001B3ull, sum = (sum ^ t.count) * 0x100000001B3ull;
        }
        if (!sum) sum = 1;
        return Go::on;
    }
    void begin() override { lists_ = std::make_shared<Lists>(), do_ = kOffsets, at_ = 0, lost_ = 0, offsets_ = {}, base_ = 0, twice_.clear(), kept_ = 0; }
    void forget() override { begin(), lists_ = nullptr; }
    void keep(uint64_t, uint64_t) override {}
    void next(Do what, int percent) { do_ = what, at_ = 0, percent_ = percent; }
    std::size_t rows() const { return offsets_.size() / 4; }

    Go open(uint32_t rva, const char* what, Do then, int percent) {
        const Table t = table(rva);
        if (t.read && !t.there && rva == kPartTable) return Go::later;
        const bool read = t.read && (!t.there || copyList(t.list, t.count, 4, offsets_, kMostRecords));
        if (!read) {
            const std::string why = std::string("the table of ") + what + " cannot be read (" + std::to_string(t.count) + " entries)";
            if (mustRead(rva)) return fail(why);
            host::logLine("VINCO: " + why + ": the list of vehicle parts comes without them");
            partial_ = true;
        }
        if (!t.there || !read) offsets_.clear();
        next(then, percent);
        return Go::rest;
    }
    // Calls take(offset, record, info) for some of the records. false: more than a few cannot be read.
    template <class F>
    bool walk(int from, int to, F&& take) {
        for (const std::size_t end = std::min(at_ + 40, rows()); at_ < end; ++at_) {
            const uint32_t offset = at<uint32_t>(offsets_.data(), at_ * 4);
            uint8_t record[kRecordBytes], info[kInfoBytes];
            if (!offset) continue;
            const bool read = memory().copy(base_ + offset, record, sizeof record);
            if (read && at<uint8_t>(record, 0x19) != 1) continue;  // not in use
            const uint64_t infoAt = read ? at<uint64_t>(record, 0x10) : 0;
            if (!plausible(infoAt) || !memory().copy(infoAt, info, sizeof info) || !take(offset, record, info))
                if (++lost_ > kMayLose) return false;
        }
        percent_ = from + static_cast<int>(at_ * static_cast<std::size_t>(to - from) / std::max<std::size_t>(rows(), 1));
        return true;
    }
    Go tooMany() { return fail("more than " + std::to_string(kMayLose) + " records cannot be read"); }
    bool someLost() const { return lost_ && !lastRound(); }
    Go lost() { return fail(std::to_string(lost_) + " records cannot be read"); }

    Go step() override {
        Lists& l = *lists_;
        switch (do_) {
        case kOffsets: {
            bool fault = false;
            base_ = baseNow(&fault);
            if (!base_) return fault ? fail("the address of the records cannot be read") : Go::later;
            const Go go = open(kPartTable, "parts", kParts, 1);
            l.byId.reserve(rows());
            return go;
        }
        case kParts:
            if (!walk(1, 70, [&](uint32_t offset, const uint8_t* record, const uint8_t* info) {
                    const uint32_t id = at<uint32_t>(record, 0x20), place = at<uint32_t>(info, 0x0C);
                    if (id) l.byId.push_back({id, place, offset, groupOf(place)});
                    return true;
                }))
                return tooMany();
            if (at_ < rows()) return Go::on;
            return someLost() ? lost() : (next(kSecond, 70), Go::rest);  // a large copy comes next
        case kSecond:
            l.byPlace = l.byId, sort_.start(l.byId);
            return next(kSortId, 71), Go::rest;
        case kSortId:
            if (sort_.step()) placeSort_.start(l.byPlace), next(kSortPlace, 74);
            return Go::on;
        case kSortPlace:
            if (placeSort_.step()) next(kTwice, 77);
            return Go::on;
        case kTwice:  // a number that is there twice counts once: the first one in the game's order
            for (const std::size_t end = std::min(at_ + 4096, l.byId.size()); at_ < end; ++at_) {
                if (kept_ && l.byId[kept_ - 1].id == l.byId[at_].id) ++twice_[l.byId[at_].offset];
                else l.byId[kept_++] = l.byId[at_];
            }
            if (at_ == l.byId.size()) l.byId.resize(kept_), kept_ = 0, next(twice_.empty() ? kPresetOffsets : kTwiceInPlace, 78);
            return Go::on;
        case kTwiceInPlace:
            for (const std::size_t end = std::min(at_ + 2048, l.byPlace.size()); at_ < end; ++at_) {
                const auto dropped = twice_.find(l.byPlace[at_].offset);
                if (dropped != twice_.end() && dropped->second > 0) --dropped->second;
                else l.byPlace[kept_++] = l.byPlace[at_];
            }
            if (at_ == l.byPlace.size()) l.byPlace.resize(kept_), next(kPresetOffsets, 78);
            return Go::on;
        case kPresetOffsets: return open(kPresetTable, "versions", kPresets, 79);
        case kPresets:
            if (!walk(79, 95, [&](uint32_t, const uint8_t* record, const uint8_t* info) {
                    Preset p{at<uint32_t>(record, 0x20), at<uint64_t>(record, 0x28), {}};
                    if (!copyList(at<uint64_t>(info, 0x28), at<uint32_t>(info, 0x24), 4, some_, kMostInPreset)) return false;
                    p.parts.reserve(some_.size() / 4);
                    for (std::size_t n = 0; n < some_.size(); n += 4) p.parts.push_back(at<uint32_t>(some_.data(), n));
                    if (p.id) l.presets.push_back(std::move(p));
                    return true;
                }))
                return tooMany();
            if (at_ < rows()) return Go::on;
            return someLost() ? lost() : (next(kSortPresets, 95), Go::on);
        case kSortPresets:
            std::stable_sort(l.presets.begin(), l.presets.end(), ByModel{});
            for (std::size_t n = 0; n < l.presets.size(); ++n) l.presetAt.emplace_back(l.presets[n].id, static_cast<uint32_t>(n));
            std::sort(l.presetAt.begin(), l.presetAt.end());
            return next(kKitOffsets, 96), Go::rest;
        case kKitOffsets: return open(kKitTable, "vehicle goods", kKits, 97);
        case kKits:
            if (!walk(97, 100, [&](uint32_t offset, const uint8_t* record, const uint8_t*) {
                    if (const uint32_t id = at<uint32_t>(record, 0x20)) l.kits.push_back({id, offset});
                    return true;
                }))
                return tooMany();
            if (at_ < rows()) return Go::on;
            if (someLost()) return lost();
            std::sort(l.kits.begin(), l.kits.end(), [](const Kit& a, const Kit& b) { return a.id < b.id; });
            return baseNow() == base_ ? Go::done : fail("the records have moved while they were read");
        }
        return Go::on;
    }
    void publish() override {
        partial_ |= lost_ > 0;
        g_before = std::move(g_now);  // whoever still looks at something of it in this tick may do so
        g_now = std::move(lists_), lists_ = nullptr, offsets_ = {}, some_ = {};
        g_fitting.clear(), ++g_version;
    }
    std::string result() const override {
        int unknown = 0;
        uint32_t last = 0;
        for (const Part& p : g_now->byPlace) unknown += p.place != last && !aboutPlace(p.place), last = p.place;
        return std::to_string(g_now->byId.size()) + " parts (" + std::to_string(lost_) + " records left out), " + std::to_string(unknown) + " places without a title of ours, " +
               std::to_string(g_now->presets.size()) + " versions, " + std::to_string(g_now->kits.size()) + " vehicles";
    }

    std::shared_ptr<Lists> lists_;
    Do do_ = kOffsets;
    std::size_t at_ = 0;
    int lost_ = 0;
    uint64_t base_ = 0;
    std::vector<uint8_t> offsets_, some_;
    std::unordered_map<uint32_t, int> twice_;  // offsets of records that go, and how often
    std::size_t kept_ = 0;
    goods::SlowSort<Part, ById> sort_;
    goods::SlowSort<Part, ByPlace> placeSort_;
};
Reader g_reader;

// A number that no vehicle goods have: what else it is, so that the log alone tells where to look.
void sayStranger(uint32_t number) {
    if (g_strangers.size() >= 32 || std::find(g_strangers.begin(), g_strangers.end(), number) != g_strangers.end()) return;
    g_strangers.push_back(number);
    std::string is;
    const auto add = [&](const std::string& what) { is += (is.empty() ? "" : ", ") + what; };
    if (const goods::Good* const g = goods::find(number)) add("one of the goods, class " + goods::hashText(g->cls));
    if (const Part* const p = g_now->find(number)) add("a part for the place " + goods::hashText(p->place));
    if (preset(number)) add("a version of a vehicle");
    const uint64_t base = baseNow();
    for (std::size_t i = 0; base && i < g_now->kits.size(); ++i) {
        uint64_t info = 0;
        uint32_t model = 0;
        if (!memory().copy(base + g_now->kits[i].offset + 0x10, &info, sizeof info) || !plausible(info) || !memory().copy(info + 0x18, &model, sizeof model) || model != number) continue;
        add("the model of the vehicle goods " + goods::hashText(g_now->kits[i].id));
        break;
    }
    host::logLine("VINCO: parts of the vehicle " + goods::hashText(number) + ": the game's list of vehicle goods (" + std::to_string(g_now->kits.size()) + ") does not have this number; it is " +
                  (is.empty() ? "nothing we know" : is));
}
// What a vehicle's goods offer: the parts of their own, whose numbers are in their info block, and those of groups, which they name
// themselves or through collections. The record holds no parts, only pointers to the groups and collections. One vehicle has up to about
// 19,000 parts in some 400 groups, so it is read a group at a time and over a few ticks. The menu's list of parts must not change meanwhile.
class KitReader {
public:
    bool start(uint64_t at_, uint32_t number) {  // false: the record cannot be read
        *this = {};
        uint8_t record[kRecordBytes], info[0x38];
        if (!memory().copy(at_, record, sizeof record) || at<uint32_t>(record, 0x20) != number) return false;
        found_.assign(g_now->byId.size(), 0);
        const uint64_t inside = at<uint64_t>(record, 0x10);
        if (!plausible(inside) || !memory().copy(inside, info, sizeof info)) whole_ = false;
        else numbers(at<uint64_t>(info, 0x30), at<uint32_t>(info, 0x2C), kOwn, "parts of its own");
        pointers(at<uint64_t>(record, 0x60), at<uint32_t>(record, 0x5C), groups_, "groups");
        pointers(at<uint64_t>(record, 0x50), at<uint32_t>(record, 0x4C), sets_, "collections");
        return true;
    }
    bool step() {  // one collection or one group; true: that was all
        if (set_ < sets_.size()) {
            uint8_t head[0x38];
            if (memory().copy(sets_[set_++], head, sizeof head)) ++offer_.collections, pointers(at<uint64_t>(head, 0x30), at<uint32_t>(head, 0x2C), groups_, "groups in a collection");
            else whole_ = false;
            return false;
        }
        if (!sorted_) {  // two collections may name the same group
            std::sort(groups_.begin(), groups_.end()), groups_.erase(std::unique(groups_.begin(), groups_.end()), groups_.end());
            sorted_ = true;
        }
        if (group_ >= groups_.size()) return true;
        uint8_t head[0x18], info[0x30];
        const uint64_t at_ = groups_[group_++];
        if (memory().copy(at_, head, sizeof head) && plausible(at<uint64_t>(head, 0x10)) && memory().copy(at<uint64_t>(head, 0x10), info, sizeof info))
            ++offer_.groups, numbers(at<uint64_t>(info, 0x28), at<uint32_t>(info, 0x24), kShared, "parts in a group");
        else whole_ = false;
        return false;
    }
    // By number, each part once. false: worth another try; something could not be read, or there are lists, but no part we know in them.
    bool end(std::vector<uint32_t>& parts, Offer& offer) {
        parts.clear(), parts.reserve(offer_.parts);
        for (std::size_t i = 0; i < found_.size(); ++i)
            if (found_[i]) parts.push_back(g_now->byId[i].id);
        offer = offer_, offer.known = offer.read = true, offer.whole = whole_ && odd_.empty(), offer.places = places_.size();
        return whole_ && (!parts.empty() || (odd_.empty() && !named_));
    }
    const std::string& odd() const { return odd_; }  // more than there can be: left out

private:
    static constexpr uint32_t kMostGroups = 512, kMostOwn = 4096;
    static constexpr uint8_t kOwn = 1, kShared = 2;
    bool list(uint64_t pointer, uint32_t count, std::size_t each, uint32_t most, const char* what) {
        some_.clear();
        if (count > most) {
            if (odd_.empty()) odd_ = std::to_string(count) + " " + what + ", more than there can be";
            return false;
        }
        if (copyList(pointer, count, each, some_, most)) return true;
        return whole_ = false;
    }
    void numbers(uint64_t pointer, uint32_t count, uint8_t how, const char* what) {
        if (!list(pointer, count, 4, kMostOwn, what)) return;
        const std::vector<Part>& all = g_now->byId;
        for (std::size_t n = 0; n < some_.size(); n += 4) {
            const Part* const part = g_now->find(at<uint32_t>(some_.data(), n));
            named_ = true;
            if (!part) continue;  // not in use
            uint8_t& is = found_[static_cast<std::size_t>(part - all.data())];
            if (!is) {
                ++offer_.parts;
                const auto place = std::lower_bound(places_.begin(), places_.end(), part->place);
                if (place == places_.end() || *place != part->place) places_.insert(place, part->place);
            }
            if (!(is & how)) ++(how == kOwn ? offer_.own : offer_.shared), is |= how;
        }
    }
    void pointers(uint64_t pointer, uint32_t count, std::vector<uint64_t>& out, const char* what) {
        if (!list(pointer, count, 8, kMostGroups, what)) return;
        for (std::size_t n = 0; n < some_.size(); n += 8)
            if (const uint64_t one = at<uint64_t>(some_.data(), n); plausible(one)) out.push_back(one);
            else if (one) whole_ = false;  // 0 is an empty place
    }
    std::vector<uint8_t> some_, found_;  // found_: beside g_now->byId, where the part is offered
    std::vector<uint64_t> groups_, sets_;
    std::vector<uint32_t> places_;
    std::size_t set_ = 0, group_ = 0;
    Offer offer_;
    std::string odd_;
    bool whole_ = true, sorted_ = false, named_ = false;
};
struct KitJob {  // the vehicle whose list is being read
    KitReader reader;
    uint32_t kit = 0;  // 0: none
    unsigned version = 0;
    int ticks = 0;
    uint64_t micros = 0, longest = 0;
} g_job;

const Kit* kitOf(uint32_t number) {
    const auto kit = std::lower_bound(g_now->kits.begin(), g_now->kits.end(), number, [](const Kit& k, uint32_t id) { return k.id < id; });
    return kit != g_now->kits.end() && kit->id == number ? &*kit : nullptr;
}
bool resting(const Fitting& f) { return f.faults >= kTries; }  // it has what there is, until the next load
bool isDone(const Fitting& f) { return f.offer.read && (!f.faults || resting(f)); }
void kitsTick(uint64_t ms) {
    const auto due = [ms](const Fitting& f) { return f.version == g_version && !isDone(f) && (!f.faults || ms - f.tried >= kTryAgain); };
    if (g_job.version != g_version) g_job.kit = 0;  // the list of parts is another one
    const auto f = std::find_if(g_fitting.begin(), g_fitting.end(), [&](const Fitting& one) { return g_job.kit ? one.kit == g_job.kit && one.version == g_version : due(one); });
    if (f == g_fitting.end()) {
        g_job.kit = 0;
        return;
    }
    const auto clock = memory().micros;
    const uint64_t left = goods::sliceLeft(ms), start = clock();
    if (!left) return;
    bool over = false, begun = true;
    if (!g_job.kit) {
        g_job = {}, g_job.version = g_version, f->tried = ms;
        const Kit* const kit = kitOf(f->kit);  // it was there when it was asked for
        const uint64_t base = baseNow();
        begun = kit && base && g_job.reader.start(base + kit->offset, f->kit);
        if (begun) g_job.kit = f->kit;
    }
    while (begun && !over && clock() - start < left) over = g_job.reader.step();
    ++g_job.ticks;
    if (begun && !over) {
        const uint64_t took = clock() - start;
        goods::sliceUsed(took), g_job.micros += took, g_job.longest = std::max(g_job.longest, took);
        return;
    }
    const std::string head = "VINCO: parts of the vehicle " + goods::hashText(f->kit) + ": ";
    g_job.kit = 0;
    if (!begun) {
        ++f->faults, f->offer.known = f->offer.read = true;
        host::logLine(head + "its record cannot be read, try " + std::to_string(f->faults) + " of " + std::to_string(kTries));
        return;
    }
    f->faults = g_job.reader.end(f->parts, f->offer) ? 0 : f->faults + 1;
    const uint64_t took = clock() - start;
    goods::sliceUsed(took), g_job.micros += took, g_job.longest = std::max(g_job.longest, took);
    const Offer& o = f->offer;
    char line[280];
    snprintf(line, sizeof line, "%zu in %zu places; %zu of its own, %zu shared ones in %zu groups (%zu collections); %d ticks, %.1f ms together, %.1f ms at most in one", o.parts, o.places, o.own, o.shared,
             o.groups, o.collections, g_job.ticks, static_cast<double>(g_job.micros) / 1000.0, static_cast<double>(g_job.longest) / 1000.0);
    host::logLine(head + line + (g_job.reader.odd().empty() ? "" : "; left out: " + g_job.reader.odd()) +
                  (f->faults ? "; some of it cannot be read or is not known, try " + std::to_string(f->faults) + " of " + std::to_string(kTries) : ""));
    g_job.reader = {};
}

}  // namespace

const GroupText& textOf(Group group) { return kGroupTexts[std::min<std::size_t>(static_cast<std::size_t>(group), kGroupCount - 1)]; }
View<PlaceText> knownPlaces() { return {kPlaces, std::size(kPlaces)}; }
const PlaceText* aboutPlace(uint32_t place) {
    const auto i = placeIndex().find(place);
    return i == placeIndex().end() ? nullptr : i->second;
}
Group groupOf(uint32_t place) {
    const PlaceText* const p = aboutPlace(place);
    return p ? p->group : Group::more;
}
Tile tileOf(uint32_t place) { return textOf(groupOf(place)).tile; }
bool fitsAll(uint32_t place) { return textOf(groupOf(place)).all && std::find(std::begin(kOwnOnly), std::end(kOwnOnly), place) == std::end(kOwnOnly); }
std::string placeName(uint32_t place) {
    if (const PlaceText* const p = aboutPlace(place)) return p->title;
    const std::string words = goods::wordsOfText(place);
    return words.empty() ? goods::hashText(place) : words;
}

// A part without words has the name of its place and a number. The menu finds pinned rows by that name, so the parts of "wheels" keep the one
// they had when their list was called "Rims", and those of "rims" have another.
std::string standInWord(uint32_t place) {
    if (place == joaat("wheels")) return "Rims";
    if (place == joaat("rims")) return "Rim";
    return placeName(place);
}

State state(int* percent, std::string* why) { return g_reader.state(percent, why); }
void tick(uint64_t ms) {
    g_ms = ms;
    const bool playing = host::away() == host::Away::no;  // also while one of our studios films
    if (!playing) g_job.kit = 0, g_fitting.erase(std::remove_if(g_fitting.begin(), g_fitting.end(), [](const Fitting& f) { return f.faults > 0; }), g_fitting.end());
    if (goods::state() == State::reading) return;  // one after the other
    g_reader.tick(ms, playing);
    if (playing && g_now) kitsTick(ms);
}
unsigned version() { return g_version; }
View<Part> all() { return g_now ? View<Part>(g_now->byId) : View<Part>(); }
const Part* find(uint32_t id) { return g_now ? g_now->find(id) : nullptr; }
View<Part> inPlace(uint32_t place) {
    if (!g_now) return {};
    const auto r = std::equal_range(g_now->byPlace.begin(), g_now->byPlace.end(), place, ByPlace{});
    return {g_now->byPlace.data() + (r.first - g_now->byPlace.begin()), static_cast<std::size_t>(r.second - r.first)};
}
std::vector<uint32_t> places() {
    std::vector<uint32_t> list;
    if (!g_now) return list;
    for (const PlaceText& p : kPlaces)
        if (!inPlace(p.place).empty()) list.push_back(p.place);
    uint32_t last = 0;
    for (const Part& p : g_now->byPlace) {
        if (p.place != last && !aboutPlace(p.place)) list.push_back(p.place);
        last = p.place;
    }
    return list;
}
const Fitting* askFor(uint32_t kitGoods) {
    if (!g_now || !kitGoods) return nullptr;
    const auto known = std::find_if(g_fitting.begin(), g_fitting.end(), [&](const Fitting& f) { return f.kit == kitGoods && f.version == g_version; });
    if (known != g_fitting.end()) return &*known;
    if (!kitOf(kitGoods)) return sayStranger(kitGoods), nullptr;
    // The oldest without a fault goes. One with faults stays, however many there are, or its three tries would begin again.
    const auto sound = [](const Fitting& f) { return !f.faults; };
    if (std::count_if(g_fitting.begin(), g_fitting.end(), sound) >= kKept) g_fitting.erase(std::find_if(g_fitting.begin(), g_fitting.end(), sound));
    g_fitting.push_back({kitGoods, g_version, 0, 0, {}, {}});
    return &g_fitting.back();
}
std::vector<uint32_t> fitting(uint32_t kitGoods) {
    const Fitting* const f = askFor(kitGoods);
    return f && isDone(*f) ? f->parts : std::vector<uint32_t>();
}
Offer offerOf(uint32_t kitGoods) {
    if (const Fitting* const f = askFor(kitGoods)) {
        Offer o = f->offer;
        o.known = true, o.read = isDone(*f);
        return o;
    }
    Offer none;
    none.read = g_now != nullptr;  // there is no such number, and there will be none
    return none;
}
View<Preset> presets() { return g_now ? View<Preset>(g_now->presets) : View<Preset>(); }
std::vector<const Preset*> presetsOf(uint64_t model) {
    std::vector<const Preset*> list;
    if (!g_now) return list;
    const auto r = std::equal_range(g_now->presets.begin(), g_now->presets.end(), model, ByModel{});
    for (auto i = r.first; i != r.second; ++i) list.push_back(&*i);
    return list;
}
const Preset* preset(uint32_t id) {
    if (!g_now) return nullptr;
    const auto i = std::lower_bound(g_now->presetAt.begin(), g_now->presetAt.end(), std::make_pair(id, 0u));
    return i != g_now->presetAt.end() && i->first == id ? &g_now->presets[i->second] : nullptr;
}
uint64_t record(uint32_t id) {
    const Part* const p = find(id);
    const uint64_t base = p ? baseNow() : 0;
    uint8_t head[0x24];
    if (!base || !memory().copy(base + p->offset, head, sizeof head) || at<uint32_t>(head, 0x20) != id || at<uint8_t>(head, 0x19) != 1) return 0;
    return base + p->offset;
}

std::string name(uint32_t id) {
    if (const goods::Good* const g = goods::standsFor(id))
        if (std::string words = goods::wordsFor(g->hash); !words.empty()) return words;
    if (std::string words = goods::wordsOfText(id); !words.empty()) return words;
    if (const auto given = g_names.find(id); given != g_names.end()) return given->second;
    const Part* const p = find(id);
    if (!p) return goods::hashText(id);
    const View<Part> there = inPlace(p->place);
    std::size_t n = 0;
    while (n < there.size() && there[n].id != id) ++n;
    return standInWord(p->place) + " " + std::to_string(n + 1);
}
void useNames(std::vector<std::pair<uint32_t, std::string>> names) {
    g_names.clear();
    for (auto& [id, words] : names)
        if (id && !words.empty()) g_names.emplace(id, std::move(words));
}

void startAnew() {
    g_reader.startAnew();
    g_now = g_before = nullptr;
    g_names.clear(), g_fitting.clear(), g_strangers.clear(), g_job = {}, ++g_version;
}

}  // namespace vinco::carparts
