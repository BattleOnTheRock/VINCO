// Discovery pipeline logic without the game: validation/classification, scan
// verdicts and the candidate collector (status ladder, scoring, player models,
// accept/reject, persistence). Release-safe CHECK instead of assert.
#include "../menu/candidate_store.h"
#include "../menu/discovery_core.h"

#include <iostream>
#include <string>

namespace {
int g_failures = 0;
int g_checks = 0;
#define CHECK(cond)                                                                        \
    do {                                                                                   \
        ++g_checks;                                                                        \
        if (!(cond)) {                                                                     \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond << '\n';     \
            ++g_failures;                                                                  \
        }                                                                                  \
    } while (0)

using namespace vhdiscovery;
using vhcandidates::Category;
using vhcandidates::CandidateStore;
using vhcandidates::Status;

EntityFacts ped(std::uint64_t model, float distance = 10.f) {
    EntityFacts f;
    f.nonNull = f.exists = f.isPed = true;
    f.modelKey = model;
    f.distanceKnown = true;
    f.distance = distance;
    f.humanKnown = true;
    f.isHuman = true;
    return f;
}

void validation() {
    const ValidationPolicy policy;
    EntityFacts none;
    CHECK(validateAndClassify(none, ExpectedKind::Ped, policy).reason == RejectReason::NullRef);

    EntityFacts missing;
    missing.nonNull = true;
    CHECK(validateAndClassify(missing, ExpectedKind::Ped, policy).reason == RejectReason::Missing);

    // Wrong entity type for the native that returned it.
    EntityFacts vehicle;
    vehicle.nonNull = vehicle.exists = vehicle.isVehicle = true;
    vehicle.modelKey = 0x1234567890ABCDEFull;
    CHECK(validateAndClassify(vehicle, ExpectedKind::Ped, policy).reason == RejectReason::WrongType);
    CHECK(validateAndClassify(ped(0x11), ExpectedKind::Vehicle, policy).reason == RejectReason::WrongType);
    CHECK(validateAndClassify(vehicle, ExpectedKind::Vehicle, policy).category == EntityCategory::Vehicle);

    // The player is valid but never an NPC.
    EntityFacts player = ped(0xAAAA);
    player.isLocalPlayer = true;
    auto c = validateAndClassify(player, ExpectedKind::Ped, policy);
    CHECK(c.category == EntityCategory::Player && c.reason == RejectReason::None);
    EntityFacts second = ped(0xBBBB);
    second.isSecondaryPlayer = true;
    CHECK(validateAndClassify(second, ExpectedKind::Ped, policy).category == EntityCategory::Player);
    EntityFacts flagged = ped(0xCCCC);
    flagged.playerFlag = true;
    CHECK(validateAndClassify(flagged, ExpectedKind::Ped, policy).category == EntityCategory::Player);

    CHECK(validateAndClassify(ped(0x11), ExpectedKind::Ped, policy).category == EntityCategory::Npc);
    EntityFacts animal = ped(0x22);
    animal.isHuman = false;
    CHECK(validateAndClassify(animal, ExpectedKind::Ped, policy).category == EntityCategory::Animal);
    ValidationPolicy noAnimals;
    noAnimals.separateAnimals = false;
    CHECK(validateAndClassify(animal, ExpectedKind::Ped, noAnimals).category == EntityCategory::Npc);

    CHECK(validateAndClassify(ped(0x11, 900.f), ExpectedKind::Ped, policy).reason == RejectReason::TooFar);
    CHECK(validateAndClassify(ped(0), ExpectedKind::Ped, policy).reason == RejectReason::NoModelKey);

    EntityFacts prop;
    prop.nonNull = prop.exists = prop.isObject = true;
    prop.modelKey = 0x77;
    CHECK(validateAndClassify(prop, ExpectedKind::Any, policy).category == EntityCategory::Prop);
    EntityFacts unknown;
    unknown.nonNull = unknown.exists = true;
    unknown.modelKey = 0x78;
    CHECK(validateAndClassify(unknown, ExpectedKind::Any, policy).reason == RejectReason::Unclassified);
}

void verdicts() {
    NativeScanDiagnostics d;
    CHECK(verdictFor(d, true) == ScanVerdict::NotRun);
    d.attempted = true;
    CHECK(verdictFor(d, true) == ScanVerdict::NativeMissing);
    d.bound = true;
    d.fault = 0xC0000005;
    CHECK(verdictFor(d, true) == ScanVerdict::NativeFaulted);
    d.fault = 0;
    CHECK(verdictFor(d, true) == ScanVerdict::NoWrite);  // zero hits are reported, never hidden
    d.changedCells = 1;
    d.header0Changed = true;
    d.header0 = 0;
    CHECK(verdictFor(d, true) == ScanVerdict::ReportedZero);  // a written zero count is an answer, not a layout error
    d.header0 = 0x0000000284110010ull;
    d.indirectAddress = d.header0;
    CHECK(verdictFor(d, true) == ScanVerdict::IndirectUnreadable);
    d.indirectBytes = 0x228;
    CHECK(verdictFor(d, true) == ScanVerdict::IndirectNothingDecodable);
    d.decoded = 3;  // a variant was confirmed: normal checks from here
    CHECK(verdictFor(d, true) == ScanVerdict::NoValidEntities);
    d.decoded = 0;
    d.indirectAddress = 0;
    d.indirectBytes = 0;
    d.changedCells = 4;
    CHECK(verdictFor(d, true) == ScanVerdict::WroteNothingDecodable);
    d.decoded = 2;
    CHECK(verdictFor(d, true) == ScanVerdict::NoValidEntities);
    d.validType = 1;
    d.players = 1;
    CHECK(verdictFor(d, true) == ScanVerdict::OnlyPlayers);  // the player alone is not "NPCs found"
    d.npcs = 1;
    CHECK(verdictFor(d, true) == ScanVerdict::Ok);
}

void candidateLadder() {
    CandidateStore store;
    vhcandidates::Thresholds t;
    t.observedPasses = 2;
    t.repeatedPasses = 3;
    t.validatedPasses = 5;
    t.validatedDistinctEntities = 2;
    store.SetThresholds(t);
    const std::uint64_t key = 0x0123456789ABCDEFull;

    auto r = store.Record(Category::Npc, key, 0x1, 0x1, 1, "nearby-peds", "Unresolved model 0x0123456789ABCDEF", "t1");
    CHECK(r.created && r.newPass);
    vhcandidates::Candidate c;
    CHECK(store.Get(Category::Npc, key, c) && c.status == Status::New && c.passes == 1 && c.sightings == 1);

    // Same pass, same entity again: one more sighting, no extra pass, no extra individual.
    r = store.Record(Category::Npc, key, 0x1, 0x1, 1, "nearby-peds", "", "t1");
    CHECK(!r.created && !r.newPass);
    store.Get(Category::Npc, key, c);
    CHECK(c.passes == 1 && c.sightings == 2 && c.distinctEntities == 1);

    store.Record(Category::Npc, key, 0x1, 0x1, 2, "nearby-peds", "", "t2");
    store.Get(Category::Npc, key, c);
    CHECK(c.status == Status::Observed);
    store.Record(Category::Npc, key, 0x1, 0x1, 3, "nearby-peds", "", "t3");
    store.Get(Category::Npc, key, c);
    CHECK(c.status == Status::Repeated);
    store.Record(Category::Npc, key, 0x1, 0x1, 4, "nearby-peds", "", "t4");
    store.Record(Category::Npc, key, 0x1, 0x1, 5, "nearby-peds", "", "t5");
    store.Get(Category::Npc, key, c);
    CHECK(c.passes == 5 && c.status == Status::Repeated);  // one individual only: not yet validated
    store.Record(Category::Npc, key, 0x2, 0x9, 6, "nearby-peds", "", "t6");
    store.Get(Category::Npc, key, c);
    CHECK(c.distinctEntities == 2 && c.status == Status::Validated);
    CHECK(c.confidence(store.GetThresholds()) >= 80);
    CHECK(c.firstSeenUtc == "t1" && c.lastSeenUtc == "t6");

    // A later dictionary name replaces the fallback, never the other way round.
    store.Record(Category::Npc, key, 0x2, 0x9, 7, "nearby-peds", "Street Vendor", "t7");
    store.Record(Category::Npc, key, 0x2, 0x9, 8, "nearby-peds", "Unresolved model 0x0123456789ABCDEF", "t8");
    store.Get(Category::Npc, key, c);
    CHECK(c.name == "Street Vendor");

    // Raising the threshold demotes until the model is seen more often.
    t.validatedPasses = 12;
    store.SetThresholds(t);
    store.Get(Category::Npc, key, c);
    CHECK(c.status == Status::Repeated);

    CHECK(!store.Record(Category::Npc, 0, 1, 1, 9, "x", "", "t").created);  // no key, no candidate
}

void playerModelsAndConflicts() {
    CandidateStore store;
    const std::uint64_t playerKey = 0x00000000DEADBEEFull;
    store.Record(Category::Npc, playerKey, 0x5, 0x5, 1, "nearby-peds", "", "t");
    store.MarkPlayerModel(playerKey);
    vhcandidates::Candidate c;
    store.Get(Category::Npc, playerKey, c);
    CHECK(c.status == Status::Rejected && c.note == "player model");
    CHECK(!store.Accept(Category::Npc, playerKey));  // can never be imported as an NPC
    store.Reopen(Category::Npc, playerKey);
    store.Get(Category::Npc, playerKey, c);
    CHECK(c.status == Status::Rejected);  // reopening keeps the player block
    store.Record(Category::Animal, playerKey, 0x6, 0x6, 2, "nearby-peds", "", "t");
    store.Get(Category::Animal, playerKey, c);
    CHECK(c.status == Status::Rejected);

    // One model key classified as two categories: both carry a conflict and cannot validate.
    vhcandidates::Thresholds t;
    t.observedPasses = 1;
    t.repeatedPasses = 1;
    t.validatedPasses = 1;
    store.SetThresholds(t);
    const std::uint64_t key = 0x1111222233334444ull;
    store.Record(Category::Npc, key, 0x1, 0x1, 1, "nearby-peds", "", "t");
    store.Get(Category::Npc, key, c);
    CHECK(c.status == Status::Validated);
    store.Record(Category::Vehicle, key, 0x2, 0x2, 1, "nearby-vehicles", "", "t");
    store.Get(Category::Npc, key, c);
    CHECK(c.conflicts == 1 && c.status != Status::Validated);
    store.Get(Category::Vehicle, key, c);
    CHECK(c.conflicts == 1 && c.status != Status::Validated);
}

void acceptRejectAndSnapshot() {
    CandidateStore store;
    vhcandidates::Thresholds t;
    t.observedPasses = 1;
    t.repeatedPasses = 2;
    t.validatedPasses = 2;
    store.SetThresholds(t);
    for (std::uint64_t pass = 1; pass <= 2; ++pass) {
        store.Record(Category::Vehicle, 0xA1, pass, pass, pass, "nearby-vehicles", "", "t");
        store.Record(Category::Animal, 0xB1, pass, pass, pass, "nearby-peds", "", "t");
    }
    store.Record(Category::Prop, 0xC1, 1, 1, 1, "aimed", "", "t");
    auto counts = store.StatusCounts();
    CHECK(counts[static_cast<int>(Status::Validated)] == 2 && counts[static_cast<int>(Status::Observed)] == 1);
    CHECK(store.Snapshot(static_cast<int>(Category::Animal)).size() == 1);
    // Vehicle finder (Hangar): counts and bulk import see only the vehicle candidates.
    const auto vehicles = store.StatusCounts(static_cast<int>(Category::Vehicle));
    CHECK(vehicles[static_cast<int>(Status::Validated)] == 1 && vehicles[static_cast<int>(Status::Observed)] == 0);
    CHECK(store.Snapshot(static_cast<int>(Category::Vehicle)).size() == 1 &&
          store.Snapshot(static_cast<int>(Category::Vehicle)).front().modelKey == 0xA1);
    auto all = store.Snapshot();
    CHECK(all.size() == 3 && all.front().status == Status::Validated);  // validated first

    CHECK(store.Accept(Category::Vehicle, 0xA1, "imported"));
    CHECK(store.Reject(Category::Prop, 0xC1, "rejected by user"));
    // Manual decisions survive further sightings.
    store.Record(Category::Vehicle, 0xA1, 9, 9, 3, "nearby-vehicles", "", "t");
    store.Record(Category::Prop, 0xC1, 9, 9, 3, "aimed", "", "t");
    vhcandidates::Candidate c;
    store.Get(Category::Vehicle, 0xA1, c);
    CHECK(c.status == Status::Accepted && c.note == "imported");
    store.Get(Category::Prop, 0xC1, c);
    CHECK(c.status == Status::Rejected && c.confidence(t) == 0);
    CHECK(store.Reopen(Category::Prop, 0xC1));
    store.Get(Category::Prop, 0xC1, c);
    CHECK(c.status == Status::Validated);  // 2 passes recorded meanwhile
    CHECK(!store.Accept(Category::Npc, 0xFFFF));  // unknown candidate
}

void persistence() {
    CandidateStore store;
    store.Record(Category::Npc, 0x0123456789ABCDEFull, 1, 2, 1, "nearby-peds", "Name\twith tab", "t1");
    store.Record(Category::Vehicle, 0x00000000000000AAull, 3, 4, 1, "current-vehicle", "", "t1");
    store.Reject(Category::Vehicle, 0xAA, "rejected by user");
    const std::string text = store.Serialize();
    CHECK(text.find("0x0123456789ABCDEF") != std::string::npos);
    CHECK(text.find("0x00000000000000AA") != std::string::npos);  // full 16 digits, never a 32-bit form

    CandidateStore loaded;
    CHECK(loaded.Deserialize(text) == 2);
    vhcandidates::Candidate c;
    CHECK(loaded.Get(Category::Npc, 0x0123456789ABCDEFull, c) && c.name == "Name\twith tab" && c.sightings == 1);
    CHECK(loaded.Get(Category::Vehicle, 0xAA, c) && c.status == Status::Rejected && c.note == "rejected by user");

    // A 32-bit (8 digit) key row is refused rather than widened.
    const std::string legacy = "header\nnpc\t0x1234ABCD\tNew\tx\t1\t1\t1\t0\ts\tt\tt\t\n";
    CandidateStore strict;
    CHECK(strict.Deserialize(legacy) == 0 && strict.Size() == 0);

    // Loading merges with sightings already made this session (worker loads asynchronously).
    CandidateStore merged;
    merged.Record(Category::Npc, 0x0123456789ABCDEFull, 7, 7, 1, "nearby-peds", "", "t9");
    merged.Deserialize(text);
    CHECK(merged.Get(Category::Npc, 0x0123456789ABCDEFull, c) && c.sightings == 1 && c.passes == 1);
}

void capacityBound() {
    CandidateStore store;
    for (std::uint64_t k = 1; k <= CandidateStore::kMaxCandidates + 5; ++k)
        store.Record(Category::Prop, k, k, 0, 1, "aimed", "", "t");
    CHECK(store.Size() == CandidateStore::kMaxCandidates && store.DroppedForCapacity() == 5);
    // The player is told once that no more models get a place, and not before the first one was left out.
    CHECK(store.FullNews() && !store.FullNews());
    store.Record(Category::Prop, CandidateStore::kMaxCandidates + 9, 1, 0, 1, "aimed", "", "t");
    CHECK(store.DroppedForCapacity() == 6 && !store.FullNews());
    CandidateStore room;
    room.Record(Category::Prop, 1, 1, 0, 1, "aimed", "", "t");
    CHECK(!room.FullNews());
}
}  // namespace

int main() {
    validation();
    verdicts();
    candidateLadder();
    playerModelsAndConflicts();
    acceptRejectAndSnapshot();
    persistence();
    capacityBound();
    if (g_failures) {
        std::cerr << "discoverytest FAILED: " << g_failures << " of " << g_checks << " checks\n";
        return 1;
    }
    std::cout << "discoverytest PASS (" << g_checks << " checks): validation/classification, player separation, "
                 "animals, distance guard, verdicts, candidate ladder, scoring, conflicts, player-model block, "
                 "accept/reject/reopen, persistence, 64-bit keys, capacity bound\n";
    return 0;
}
