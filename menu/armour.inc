// Body armour (round 31, 2026-12-16). Included by menu.cpp inside its namespace, after the wardrobe code.
//
// Armour is vital 1 of the ped, and it has a maximum only while a vest is worn: without one there is nothing to fill,
// which is why the old row reported "filled" and changed nothing. Facts from ACDevkit/Kerosene src/player.cpp (MIT,
// SixEyedVixen's PR #68): checked there in game as Jason, the armour profile alone gave nothing, the vest 150 / 150.
//
// Steps, each one only when the one before gave no maximum:
//   1. the player's armour profile (PED 0x3A50383585BB93AA with "standard_player_armour");
//   2. the vest on the live body only, nothing saved: the game's own key builder, asset check and asset request (the
//      steps of its StreamAndEquipItem 0x02F800E0, read in the 1.0.2.1 executable), then the script command
//      0x33E80177B03DA5B6, which puts a loaded piece on (method: Kerosene src/metaped.cpp, MIT, nvianin's issue #1);
//   3. the vest through the wardrobe of Jason or Lucia: added when not owned, then marked as worn by its GUID.
// The six vitals are logged at every step. Nothing blocks: tickArmour() runs on the script fiber every tick.
namespace vharmour {
constexpr int kVital = 1;
constexpr uint32_t kVestMale = 0x63EEBFA8u, kVestFemale = 0xAA9DECEFu;  // both in ViceHook_Clothing.tsv
constexpr uint64_t kRvaResolve = 0x0526E340, kRvaKey = 0x01A67930, kRvaResident = 0x019E4DD0, kRvaRequest = 0x007A0E80;
constexpr uint32_t kModelInfoOff = 0x20, kBodyTypeOff = 0x264, kBodyTypeOther = 0xF6A70676u;
constexpr uint64_t kWearPiece = 0x33E80177B03DA5B6ull, kEquipByGuid = 0x7AD89F2F8CBCEE1Dull,
                   kGuidFromItem = 0xE7A37576779202C1ull, kGetItem = 0x3B546F7668FF1710ull, kGetChild = 0xD4C7C4BB3265B7A0ull;
constexpr uint32_t kCharacterItem = 0x4F31C2D3u, kWardrobeItem = 0x350BCC77u, kWardrobeSlot = 0x3DABBFA7u;
constexpr uint32_t kBodyMale = 0x28B9713Fu, kBodyFemale = 0xF31883A7u;  // the body item every wardrobe holds
constexpr uint8_t kResolveSig[] = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8};
constexpr uint8_t kKeySig[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC0, 0x44,
                               0x89, 0xC5, 0x89, 0x11, 0x44, 0x89, 0x49, 0x04, 0x66, 0xC7, 0x41, 0x09};
constexpr uint8_t kResidentSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x8D,
                                    0x7C, 0x24, 0x20, 0x48, 0x89, 0xF9, 0x48, 0x89, 0xF2, 0xE8};
constexpr uint8_t kRequestSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x78, 0x4C, 0x89, 0xC8, 0x4C, 0x8B, 0x8C, 0x24, 0xB8,
                                   0x00, 0x00, 0x00, 0x48, 0x89, 0xCF, 0x48, 0x8B, 0x8C, 0x24, 0xB0, 0x00, 0x00, 0x00};
struct alignas(16) Key { uint8_t b[16]; };
struct alignas(16) Delegate { uint64_t ctx, invoke, copy, destroy; };
static_assert(sizeof(Delegate) == 32, "the game copies a delegate as 32 bytes");
using KeyFn = uint8_t* (*)(uint8_t* key, uint32_t item, uint32_t body, uint32_t pack);
using ResidentFn = uint8_t (*)(const uint8_t* key);
using RequestFn = void* (*)(uint8_t* out, const uint8_t* key, uint32_t zero, const float* pos, const Delegate* a, const Delegate* b);

// No C++ objects in these frames. -1 = fault.
int sehKey(uint64_t base, uint32_t item, uint32_t body, Key* key) {
    __try {
        memset(key->b, 0, sizeof(key->b));
        reinterpret_cast<KeyFn>(base + kRvaKey)(key->b, item, body, 0);
        uint32_t got = 0;
        memcpy(&got, key->b, sizeof(got));
        if (got != item) return 0;  // no such piece for this body: the game zeroes the key
        key->b[10] = 0x0F;          // every level of detail, as 0x02F800E0 sets it
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
int sehResident(uint64_t base, const Key* key) {
    __try {
        return reinterpret_cast<ResidentFn>(base + kRvaResident)(key->b) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}
int sehRequest(uint64_t base, const Key* key) {
    __try {
        Key out;
        Delegate none[2];
        alignas(16) float pos[4] = {0.f, 0.f, 0.f, 0.f};  // the game reads it with an aligned load
        memset(&out, 0, sizeof(out));
        memset(none, 0, sizeof(none));  // empty: nothing is left waiting inside the game
        reinterpret_cast<RequestFn>(base + kRvaRequest)(out.b, key->b, 0, pos, &none[0], &none[1]);
        return memcmp(out.b, key->b, 12) == 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

#pragma warning(push)
#pragma warning(disable : 4324)  // padding after the aligned key is wanted
enum Stage { kIdle, kProfile, kLoading, kOnBody, kOwning, kEquipped };
struct {
    int stage = kIdle;
    Ped ped;
    ULONGLONG until = 0, next = 0, nextRequest = 0;
    uint32_t item = 0;
    Key key{};
    bool quiet = false;
} g_run;
#pragma warning(pop)
bool g_liveOff = false;       // the live path faulted or does not fit this build
ULONGLONG g_autoNext = 0;     // infinite armour: next attempt to put a vest on
bool g_autoTold = false;      // infinite armour: the failure was shown once
int g_autoTries = 0;          // infinite armour: attempts in a row that gave none; three, then it waits for you

float maximum(const Ped& p) { return PED::VI_GET_PED_VITAL_MAX(p, kVital); }
void profile(const Ped& p) {
    if (nativeExists(0x3A50383585BB93AAull)) PED::_0x3A50383585BB93AA(p, static_cast<int>(joaat("standard_player_armour")));
}
void fill(const Ped& p) {
    labsFillArmour(p);
    const float most = maximum(p);
    if (most > 0.f && PED::VI_GET_PED_VITAL(p, kVital) < most) PED::VI_SET_PED_VITAL(p, most, kVital);
}
std::string valueText(const Ped& p) {
    char b[48];
    snprintf(b, sizeof(b), "%.0f / %.0f", PED::VI_GET_PED_VITAL(p, kVital), maximum(p));
    return b;
}
void logVitals(const char* when, const Ped& p) {
    char b[240];
    int n = snprintf(b, sizeof(b), "ViceMenu: armour: %s, vitals", when);
    for (int i = 0; i < 6 && n > 0 && n < static_cast<int>(sizeof(b)); ++i)
        n += snprintf(b + n, sizeof(b) - n, " %d:%.0f/%.0f", i, PED::VI_GET_PED_VITAL(p, i), PED::VI_GET_PED_VITAL_MAX(p, i));
    logLine(b);
}
void say(const std::string& text) {
    if (g_run.quiet) logLine(("ViceMenu: " + text).c_str());
    else notify(text);
}

// The vest's key for this body: the model's own body type decides, the sex native only which vest is tried first.
bool buildKey(const Ped& p) {
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    if (g_liveOff || getGameVersion() != vhwallet::kGameBuild || !base || !nativeExists(kWearPiece)) return false;
    if (!gameCodeMatches(base + kRvaResolve, kResolveSig, sizeof(kResolveSig)) ||
        !gameCodeMatches(base + kRvaKey, kKeySig, sizeof(kKeySig)) ||
        !gameCodeMatches(base + kRvaResident, kResidentSig, sizeof(kResidentSig)) ||
        !gameCodeMatches(base + kRvaRequest, kRequestSig, sizeof(kRequestSig))) {
        g_liveOff = true;
        logLine("ViceMenu: armour: the game's clothing loader differs from 1.0.2.1 - only the wardrobe way is used");
        return false;
    }
    alignas(16) uint64_t guid[2] = {p.a, p.b};
    uint64_t ped = 0, model = 0;
    uint32_t type = 0;
    if (sehWsResolve(base + kRvaResolve, guid, &ped) || !ped || !readGame(ped + kModelInfoOff, model) ||
        !vhwallet::plausiblePointer(model) || !readGame(model + kBodyTypeOff, type))
        return false;
    const uint32_t body = type != 0 && type != kBodyTypeOther ? 1u : 0u;
    const uint32_t vests[2] = {PED::IS_PED_MALE(p) ? kVestMale : kVestFemale, PED::IS_PED_MALE(p) ? kVestFemale : kVestMale};
    for (uint32_t item : vests) {
        const int built = sehKey(base, item, body, &g_run.key);
        if (built < 0) { g_liveOff = true; logLine("ViceMenu: armour: the key builder faulted - live way off"); return false; }
        if (built == 1) { g_run.item = item; return true; }
    }
    logLine("ViceMenu: armour: the game has no vest for this body");
    return false;
}

// The wardrobe record of INVENTORY_GET_INVENTORY_ITEM: GUID +0x00, item +0x10, parent GUID +0x14, worn +0x28, children +0x38.
struct alignas(16) Record {
    uint8_t b[128];
    uint32_t u32(int at) const { uint32_t v; memcpy(&v, b + at, 4); return v; }
    uint32_t item() const { return u32(0x10); }
    uint32_t children() const { return u32(0x38); }
    bool hasParent() const { return (u32(0x14) | u32(0x18) | u32(0x1C) | u32(0x20)) != 0; }
};
bool child(int inv, const Record& parent, uint32_t index, Record* out) {
    alignas(16) uint8_t guid[32] = {};
    memcpy(guid, parent.b, 16);
    memset(out->b, 0, sizeof(out->b));
    return vh::invoke<BOOL>(kGetChild, inv, guid, static_cast<int>(index), out->b) != FALSE;
}
// Marks `item` in the wardrobe of the character with this body as worn. 1 asked, 0 not in the wardrobe, -1 not readable.
int equip(const Ped& p, uint32_t item, bool male) {
    for (uint64_t h : {kGuidFromItem, kGetItem, kGetChild, kEquipByGuid})
        if (!nativeExists(h)) return -1;
    const int inv = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(p);
    if (inv == -1) return -1;
    alignas(16) uint8_t none[32] = {}, guid[32] = {};
    if (!vh::invoke<BOOL>(kGuidFromItem, inv, none, kWardrobeItem, kWardrobeSlot, guid)) return -1;
    Record root{};
    for (int up = 0; up < 8; ++up) {  // any wardrobe, then up to the root that holds both characters
        memset(root.b, 0, sizeof(root.b));
        if (!vh::invoke<BOOL>(kGetItem, inv, guid, root.b, FALSE)) return -1;
        if (!root.hasParent()) break;
        memcpy(guid, root.b + 0x14, 16);
    }
    for (uint32_t i = 0; i < root.children() && i < 64; ++i) {
        Record character{};
        if (!child(inv, root, i, &character) || character.item() != kCharacterItem) continue;
        for (uint32_t j = 0; j < character.children() && j < 256; ++j) {
            Record wardrobe{};
            if (!child(inv, character, j, &wardrobe) || wardrobe.item() != kWardrobeItem) continue;
            Record vest{};
            bool mine = false, has = false;
            for (uint32_t n = 0; n < wardrobe.children() && n < 8192; ++n) {
                Record piece{};
                if (!child(inv, wardrobe, n, &piece)) continue;
                if (piece.item() == (male ? kBodyMale : kBodyFemale)) mine = true;
                if (piece.item() == item) { vest = piece; has = true; }
            }
            if (!mine) continue;
            if (!has) return 0;
            alignas(16) uint8_t id[32] = {};
            memcpy(id, vest.b, 16);
            const int answer = vh::invoke<int>(kEquipByGuid, inv, id, TRUE, 0u);
            char b[160];
            snprintf(b, sizeof(b), "ViceMenu: armour: wardrobe vest 0x%08X (worn before: %d) -> equip answered %d", item,
                     vest.b[0x28] ? 1 : 0, answer);
            logLine(b);
            return 1;
        }
    }
    return -1;
}

void finish(const std::string& text) {
    g_run.stage = kIdle;
    if (g_run.quiet && !g_autoTold) { g_autoTold = true; notify(text); return; }
    say(text);
}
void enter(int stage, ULONGLONG wait) {
    g_run.stage = stage;
    g_run.until = GetTickCount64() + wait;
}
void toWardrobe(const Ped& p) {
    const int who = bodyWho();
    if (who < 0) {
        logVitals("no armour from the vest on the body", p);
        return finish("Armour: the game gives this body none (a vest was tried). As Jason or Lucia the wardrobe is tried too");
    }
    g_run.item = who ? kVestFemale : kVestMale;
    if (wardrobeCount(g_run.item) <= 0) {
        ClothingItem vest{};
        vest.hash = g_run.item;
        vest.who = "-";
        vest.base = "armour vest";
        std::string why;
        if (wardrobeAddQuiet(vest, &why) < 0) return finish("Armour: the vest could not be added - " + why);
    }
    enter(kOwning, 3000);
}
}  // namespace vharmour

void armourStart(bool quiet) {
    using namespace vharmour;
    const Ped p = me();
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) {
        if (!quiet) notify("Armour: no player character right now");
        return;
    }
    if (g_run.stage != kIdle) {
        if (!quiet) notify("Armour: the vest is on its way - a moment");
        return;
    }
    g_run.quiet = quiet;
    if (maximum(p) > 0.f) {
        profile(p);
        fill(p);
        return say("Armour filled: " + valueText(p));
    }
    logVitals("no vest on", p);
    profile(p);
    g_run.ped = p;
    g_run.next = 0;
    enter(kProfile, 750);
    if (!quiet) notify("Armour: no vest on - putting one on...");
}

void tickArmour() {
    using namespace vharmour;
    const ULONGLONG now = GetTickCount64();
    if (g_run.stage == kIdle || now < g_run.next) return;
    g_run.next = now + 100;
    const Ped p = me();
    if (p != g_run.ped || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) { g_run.stage = kIdle; return; }
    if (maximum(p) > 0.f) {
        static const char* const how[] = {"", "from the profile", "while loading", "from the vest on the body",
                                          "while adding the vest", "from the wardrobe vest"};
        profile(p);
        fill(p);
        logVitals(how[g_run.stage], p);
        g_autoTold = false;
        g_autoTries = 0;
        g_run.stage = kIdle;
        return say("Armour on: " + valueText(p));
    }
    const uint64_t base = reinterpret_cast<uintptr_t>(getGameBase());
    switch (g_run.stage) {
        case kProfile:
            if (now < g_run.until) return;
            logVitals("after the profile", p);
            if (!buildKey(p)) return toWardrobe(p);
            g_run.nextRequest = 0;
            return enter(kLoading, 6000);
        case kLoading: {
            const int loaded = sehResident(base, &g_run.key);
            if (loaded == 1) {
                uint64_t low = 0;
                uint32_t high = 0;
                memcpy(&low, g_run.key.b, 8);
                memcpy(&high, g_run.key.b + 8, 4);
                const BOOL worn = vh::invoke<BOOL>(kWearPiece, p, low, high, TRUE);
                char b[140];
                snprintf(b, sizeof(b), "ViceMenu: armour: vest 0x%08X on the body -> %s", g_run.item, worn ? "taken" : "refused");
                logLine(b);
                if (!worn) return toWardrobe(p);
                return enter(kOnBody, 4000);
            }
            if (loaded < 0) { g_liveOff = true; logLine("ViceMenu: armour: the asset check faulted - live way off"); return toWardrobe(p); }
            if (now >= g_run.until) { logLine("ViceMenu: armour: the vest did not load within 6 s"); return toWardrobe(p); }
            if (now < g_run.nextRequest) return;
            g_run.nextRequest = now + 1000;
            const int asked = sehRequest(base, &g_run.key);
            if (asked < 0) g_liveOff = true;
            if (asked != 1) {
                logLine(asked < 0 ? "ViceMenu: armour: the asset request faulted - live way off" : "ViceMenu: armour: asset request refused");
                return toWardrobe(p);
            }
            return;
        }
        case kOnBody:
            if (now < g_run.until) return;
            logVitals("4 s after the vest on the body", p);
            return toWardrobe(p);
        case kOwning: {
            if (wardrobeCount(g_run.item) <= 0) {
                if (now >= g_run.until) finish("Armour: the game did not add the vest to your wardrobe - see the ViceHook log");
                return;
            }
            const int asked = equip(p, g_run.item, g_run.item == kVestMale);
            if (asked != 1) return finish("Armour: the vest is not reachable in your wardrobe - put it on at a wardrobe, then fill again");
            return enter(kEquipped, 8000);
        }
        case kEquipped:
            if (now < g_run.until) return;
            logVitals("8 s after the wardrobe vest", p);
            return finish("Armour: still none after the vest. It is in your wardrobe: put it on there, then fill again");
        default: g_run.stage = kIdle;
    }
}

// Infinite body armour, every 0.5 s: a worn vest is kept full; without one a vest is put on, tried three times, a minute apart.
void armourAuto(bool) {
    vharmour::g_autoNext = 0;
    vharmour::g_autoTold = false;
    vharmour::g_autoTries = 0;
}
void armourKeep(Ped p) {
    using namespace vharmour;
    if (maximum(p) > 0.f) { g_autoTries = 0; return fill(p); }
    const ULONGLONG now = GetTickCount64();
    if (g_run.stage != kIdle || now < g_autoNext || g_autoTries >= 3) return;
    g_autoNext = now + 60000;
    ++g_autoTries;
    armourStart(true);
}
