#pragma once

// Game-independent parts of the discovery pipeline:
//   1 Entity Discovery     (menu.cpp: native calls, nearby_entity_buffer.h: decoding)
//   2 Entity Validation    -> validateAndClassify() below, from facts menu.cpp reads
//   3 Model Identification -> EntityFacts::modelKey (GET_ENTITY_MODEL, 64-bit key, never widened)
//   4 Candidate Collection -> candidate_store.h
//   5 Candidate Scoring    -> candidate_store.h
//   6 Library Import       -> CatalogLogger::ImportRecord (user action only)
// Everything here is plain data so it can be unit-tested without the game.

#include <cstdint>
#include <string>

namespace vhdiscovery {

enum class EntityCategory : std::uint8_t { Player, Npc, Animal, Vehicle, Prop, Rejected };

inline const char* categoryName(EntityCategory c) {
    switch (c) {
        case EntityCategory::Player: return "player";
        case EntityCategory::Npc: return "npc";
        case EntityCategory::Animal: return "animal";
        case EntityCategory::Vehicle: return "vehicle";
        case EntityCategory::Prop: return "prop";
        default: return "rejected";
    }
}

// Which native produced the reference, i.e. which type it must have.
enum class ExpectedKind : std::uint8_t { Ped, Vehicle, Any };

// Facts read from the game for one reference, in the order they are checked.
// The scanner stops reading as soon as a check fails, so later fields may be unset.
struct EntityFacts {
    bool nonNull = false;
    bool exists = false;
    bool isPed = false, isVehicle = false, isObject = false;
    bool isLocalPlayer = false;      // equals PLAYER_PED_ID()
    bool isSecondaryPlayer = false;  // equals the other protagonist (VI_GET_SECONDARY_PLAYER_PED)
    bool playerFlag = false;         // IS_PED_A_PLAYER (corroborated only)
    bool humanKnown = false;         // IS_PED_HUMAN was asked
    bool isHuman = true;
    std::uint64_t modelKey = 0;      // GET_ENTITY_MODEL, full 64-bit key
    bool distanceKnown = false;
    float distance = 0.f;            // metres from the player
};

enum class RejectReason : std::uint8_t {
    None, NullRef, Missing, WrongType, NoModelKey, TooFar, Unclassified
};

inline const char* rejectReasonName(RejectReason r) {
    switch (r) {
        case RejectReason::None: return "ok";
        case RejectReason::NullRef: return "null reference";
        case RejectReason::Missing: return "entity does not exist";
        case RejectReason::WrongType: return "wrong entity type";
        case RejectReason::NoModelKey: return "no model key";
        case RejectReason::TooFar: return "implausible distance";
        default: return "unclassified";
    }
}

struct Classification {
    EntityCategory category = EntityCategory::Rejected;
    RejectReason reason = RejectReason::Unclassified;
};

struct ValidationPolicy {
    float maxDistance = 250.f;   // nearby natives must return things near the player
    bool separateAnimals = true; // use IS_PED_HUMAN to split animals from NPCs
};

// Stage 2+3: is the reference usable, and what is it? Players are classified as
// Player (never Npc), so they can never become NPC candidates.
inline Classification validateAndClassify(const EntityFacts& f, ExpectedKind expected, const ValidationPolicy& policy) {
    Classification c;
    if (!f.nonNull) { c.reason = RejectReason::NullRef; return c; }
    if (!f.exists) { c.reason = RejectReason::Missing; return c; }
    if (expected == ExpectedKind::Ped && !f.isPed) { c.reason = RejectReason::WrongType; return c; }
    if (expected == ExpectedKind::Vehicle && !f.isVehicle) { c.reason = RejectReason::WrongType; return c; }
    if (f.distanceKnown && f.distance > policy.maxDistance) { c.reason = RejectReason::TooFar; return c; }
    if (f.isPed) {
        if (f.isLocalPlayer || f.isSecondaryPlayer || f.playerFlag) {
            c.category = EntityCategory::Player;
            c.reason = RejectReason::None;  // valid, but never a library candidate
            return c;
        }
        if (!f.modelKey) { c.reason = RejectReason::NoModelKey; return c; }
        c.category = policy.separateAnimals && f.humanKnown && !f.isHuman ? EntityCategory::Animal : EntityCategory::Npc;
        c.reason = RejectReason::None;
        return c;
    }
    if (!f.modelKey) { c.reason = RejectReason::NoModelKey; return c; }
    if (f.isVehicle) { c.category = EntityCategory::Vehicle; c.reason = RejectReason::None; return c; }
    if (f.isObject) { c.category = EntityCategory::Prop; c.reason = RejectReason::None; return c; }
    c.reason = RejectReason::Unclassified;
    return c;
}

// Per-native diagnostics of the most recent scan. Every number is shown in the
// Discovery Logger page; "raw" values are the native's output before parsing.
struct NativeScanDiagnostics {
    bool attempted = false;        // the scan reached this native
    bool bound = false;            // nativeExists() for this build
    std::uint64_t callsTotal = 0;  // session total of executed calls
    std::uint32_t capacity = 0;    // entry slots offered to the native
    std::uint64_t header0 = 0, header1 = 0;  // raw header cells after the call
    bool header0Changed = false, header1Changed = false;
    std::uint64_t ret0 = 0, ret1 = 0;        // raw return cells (the list of natives says: no return value)
    int fault = 0;                 // SEH code of the call, 0 = returned normally
    std::uint32_t changedCells = 0, changedBeyond = 0;
    std::uint32_t decoded = 0;     // entity references decoded from the buffer
    std::uint32_t nullSlots = 0, unwrittenSlots = 0, partialSlots = 0;
    std::uint32_t validHandles = 0;  // DOES_ENTITY_EXIST
    std::uint32_t validType = 0;     // right entity type for this native
    std::uint32_t players = 0, npcs = 0, animals = 0, vehicles = 0;
    std::uint32_t duplicates = 0;    // in-buffer and cross-source duplicates
    std::uint32_t newModelKeys = 0;  // candidates created this scan
    std::uint32_t errors = 0;        // invalid refs, failed checks, clamped counts, faults
    bool countClamped = false, truncated = false;
    std::uint64_t rawCells[12] = {};  // first buffer cells after the call, unparsed
    std::uint32_t rawCellCount = 0;
    // Indirect result: cell 0 held the address of the game's own list (0 = not seen this scan).
    std::uint64_t indirectAddress = 0;
    std::uint32_t indirectBytes = 0;    // bytes copied from that address (0 = not readable)
    std::int32_t indirectVariant = -1;  // decode variant DOES_ENTITY_EXIST confirmed (-1 = none)
    std::uint64_t indirectCells[12] = {};
    std::uint64_t indirectHead = 0;  // cell 0 of the copied list (meaning unverified)
};

enum class ScanVerdict : std::uint8_t {
    NotRun, NativeMissing, NativeFaulted, NoWrite, ReportedZero, WroteNothingDecodable, NoValidEntities, OnlyPlayers,
    IndirectUnreadable, IndirectNothingDecodable, Ok
};

inline ScanVerdict verdictFor(const NativeScanDiagnostics& d, bool wantPeds) {
    if (!d.attempted) return ScanVerdict::NotRun;
    if (!d.bound) return ScanVerdict::NativeMissing;
    if (d.fault) return ScanVerdict::NativeFaulted;
    if (d.changedCells == 0) return ScanVerdict::NoWrite;
    // Only the count cell changed, to 0: the native answered "nothing in range".
    if (d.decoded == 0 && d.header0Changed && d.header0 == 0 && d.changedCells == 1) return ScanVerdict::ReportedZero;
    if (d.decoded == 0 && d.indirectAddress)
        return d.indirectBytes ? ScanVerdict::IndirectNothingDecodable : ScanVerdict::IndirectUnreadable;
    if (d.decoded == 0) return ScanVerdict::WroteNothingDecodable;
    if (d.validType == 0) return ScanVerdict::NoValidEntities;
    if (wantPeds && d.npcs == 0 && d.animals == 0) return ScanVerdict::OnlyPlayers;
    return ScanVerdict::Ok;
}

inline const char* verdictText(ScanVerdict v) {
    switch (v) {
        case ScanVerdict::NotRun: return "not run yet";
        case ScanVerdict::NativeMissing: return "native not bound in this game build";
        case ScanVerdict::NativeFaulted: return "native faulted (exception caught) - buffer ABI wrong?";
        case ScanVerdict::NoWrite: return "native returned NO candidates: buffer untouched";
        case ScanVerdict::ReportedZero: return "native reported 0 candidates (count cell set to 0)";
        case ScanVerdict::WroteNothingDecodable: return "native wrote cells, but no entry decoded - layout mismatch?";
        case ScanVerdict::NoValidEntities: return "entries decoded, none passed validation - layout mismatch?";
        case ScanVerdict::OnlyPlayers: return "only player peds returned - no NPC in range";
        case ScanVerdict::IndirectUnreadable: return "native returned a list address, but that memory is not readable";
        case ScanVerdict::IndirectNothingDecodable:
            return "list read via the address in cell 0, no existing entity in any variant - see raw indirect cells";
        default: return "OK";
    }
}

} // namespace vhdiscovery
