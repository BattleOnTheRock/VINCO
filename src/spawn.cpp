// Spawning objects, vehicles and peds (docs/SPAWNING.md). GTA VI creates entities through async natives that return a
// task. Each call needs the token that the *calling* script program uses for the game's own create task type,
// and the task must be held strongly until it finishes, or the script runtime reclaims it.
// Addresses are for build 1.0.2.1 only.
#define VICEHOOK_BUILDING
#include <windows.h>
#include <intrin.h>

#include <cstring>

#include "core.h"
#include "../sdk/inc/main.h"

namespace {

constexpr uint32_t kBuild = 1794606036;
constexpr size_t kPinRva = 0x381A110, kUnpinRva = 0x205D410;  // strong handle helpers: (holder, object) / (holder)
// Task types, as the record hash at +0x10 (the same in every program; the token differs per program).
constexpr uint64_t kObjectTask = 0x5A67CA801EB43EC7ull, kVehicleTask = 0xB160382E3F59FF92ull,
                   kPedTask = 0x50C400F33D4A0D55ull, kGiveTask = 0x8DD851918FCDCCA4ull;
constexpr uint64_t kCreateObject = 0xB5D931480F975EE7ull, kCreateVehicle = 0xE964952958DEF7B3ull,
                   kCreatePed = 0x84FAC91ED5FE7B56ull, kSetEntityVisible = 0x37B27ED0E86B4B03ull,
                   kGiveItem = 0xF6B90B9A3B4F8493ull;  // VI_GIVE_ITEM_TO_PED_ASYNC
constexpr int kMaxFrames = 300;

bool readable(uint64_t p, size_t n) {
    MEMORY_BASIC_INFORMATION mi;
    if (p < 0x10000 || p + n < p) return false;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000)
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    return true;
}

bool rd(uint64_t p, void* out, size_t n) {
    if (!readable(p, n)) return false;
    __try {
        memcpy(out, reinterpret_cast<void*>(p), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

// The game's TLS block for this thread. The layer redirects the game's gs:[0x58] loads to its own TLS slot,
// which is whatever index Windows gave the mapped image: VIctory often gets 16 (+0x80), but 33 was seen too,
// and darner gets its own. So the slot is found: the one whose block has a script context at +0x1478 whose
// vtable and fn[4] lie in the game image and whose fn[4] returns a program with type ranges. Cached; checked
// again whenever the cached slot stops answering.
namespace {
int g_slot = -1;

bool inGame(uint64_t p) {
    uint8_t* base = gameBase();
    if (!base || p < reinterpret_cast<uint64_t>(base)) return false;
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    return p < reinterpret_cast<uint64_t>(base) + nt->OptionalHeader.SizeOfImage;
}

uint8_t* blockAt(int slot) {
    uint64_t b = 0;
    return rd(__readgsqword(0x58) + uint64_t(slot) * 8, &b, 8) ? reinterpret_cast<uint8_t*>(b) : nullptr;
}

// The script program the task builder would use, through slot `slot`; 0 if that slot isn't the game's.
uint64_t programVia(int slot) {
    uint8_t* blk = blockAt(slot);
    uint64_t ctx = 0, vt = 0, f4 = 0;
    if (!blk || !rd(reinterpret_cast<uint64_t>(blk) + 0x1478, &ctx, 8) || !ctx || !rd(ctx, &vt, 8) || !inGame(vt) ||
        !rd(vt + 0x20, &f4, 8) || !inGame(f4))
        return 0;
    uint64_t prog = 0;
    __try {
        prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    uint32_t count = 0;
    uint64_t tab = 0;
    if (!prog || !rd(prog + 0x144, &count, 4) || count == 0 || !rd(prog + 0x148, &tab, 8) || !readable(tab, 24))
        return 0;
    return prog;
}
}  // namespace

uint64_t vhScriptProgram() {
    if (g_slot >= 0)
        if (uint64_t p = programVia(g_slot)) return p;
    for (int k = 0; k < 128; ++k)
        if (uint64_t p = programVia(k)) {
            if (k != g_slot) vhLog("the game's TLS slot is %d", k);
            g_slot = k;
            return p;
        }
    return 0;
}

uint8_t* vhGameBlock() {
    if (g_slot < 0) vhScriptProgram();
    return g_slot >= 0 ? blockAt(g_slot) : nullptr;
}

namespace {
uint64_t currentProgram() { return vhScriptProgram(); }

// This program's token for a task type: its type ranges are 24-byte entries {module, ?, first token, end}, at
// program +0x148 (count at +0x144); a module's 136-byte type records are at [module + 0x30].
uint32_t tokenFor(uint64_t typeHash) {
    static uint64_t cachedProgram, cachedHash;
    static uint32_t cachedToken;
    uint64_t prog = currentProgram(), tab = 0;
    if (prog && prog == cachedProgram && typeHash == cachedHash) return cachedToken;
    uint32_t count = 0;
    if (!prog || !rd(prog + 0x148, &tab, 8) || !rd(prog + 0x144, &count, 4)) return 0;
    static uint8_t buf[136 * 4096];
    for (uint32_t i = 0; i < count && i < 64; i++) {
        struct { uint64_t mod, x; uint32_t base, end; } e;
        uint64_t recs = 0;
        if (!rd(tab + i * 24ull, &e, 24) || !rd(e.mod + 0x30, &recs, 8)) continue;
        for (uint32_t first = e.base; first < e.end; first += 4096) {
            uint32_t n = e.end - first < 4096 ? e.end - first : 4096;
            if (!rd(recs + (first - e.base) * 136ull, buf, n * 136ull)) break;
            for (uint32_t k = 0; k < n; k++)
                if (*reinterpret_cast<uint64_t*>(buf + k * 136 + 0x10) == typeHash) {
                    cachedProgram = prog, cachedHash = typeHash, cachedToken = first + k;
                    return cachedToken;
                }
        }
    }
    return 0;
}

DWORD engineCall(size_t rva, void* a, void* b) {
    __try {
        reinterpret_cast<void (*)(void*, void*)>(gameBase() + rva)(a, b);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

// Where a strong handle points now (the GC moves objects): [block + 0x1470] -> [+0x1610] + slot * [+0x161C],
// each slot `object | 1 << 56`.
uint64_t resolveStrong(uint32_t handle) {
    __try {
        uint8_t* blk = vhGameBlock();
        if (!blk) return 0;
        auto ctx = *reinterpret_cast<uint8_t**>(blk + 0x1470);
        uint64_t slots = *reinterpret_cast<uint64_t*>(ctx + 0x1610);
        uint32_t stride = *reinterpret_cast<uint32_t*>(ctx + 0x161C);
        uint64_t v = 0;
        if (!rd(slots + ((handle >> 4) & 0xFFFFFF) * static_cast<uint64_t>(stride), &v, 8)) return 0;
        return v & 0x00FFFFFFFFFFFFFFull;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// Pins the task a create native returned, waits for it, and takes the entity out of it.
// Task layout: +0x00 type record, status byte +0x12 (3 running, 5 done), +0x20 error (0 when none),
// +0x28 the 16-byte entity reference.
BOOL finish(uint64_t task, Entity* out, const char* what) {
    if (out) *out = Entity{};
    uint64_t holder[4] = {};
    if (!readable(task, 0x40) || engineCall(kPinRva, holder, reinterpret_cast<void*>(task)) ||
        !static_cast<uint32_t>(holder[0])) {
        vhLog("%s: the create native gave no task it could hold", what);
        return FALSE;
    }
    uint64_t q[8] = {};
    for (int frame = 0; frame < kMaxFrames; frame++) {
        uint64_t at = resolveStrong(static_cast<uint32_t>(holder[0]));
        if (at && rd(at, q, sizeof(q)) && ((q[2] >> 16) & 0xFF) == 5) {
            engineCall(kUnpinRva, holder, nullptr);  // released only once done: an early release corrupted the heap
            if (q[4]) {
                vhLog("%s: the game refused it (error object at +0x20)", what);
                return FALSE;
            }
            if (!out) return TRUE;  // giveWeapon: a give task has no entity
            memcpy(out, &q[5], sizeof(Entity));
            return out->valid();
        }
        scriptWait(0);
    }
    // shortcut: a task still running after kMaxFrames stays pinned for good (a small leak), as releasing a running
    // task corrupts the heap; a real fix would hand it to a per-frame sweeper.
    vhLog("%s: not done after %d frames", what, kMaxFrames);
    return FALSE;
}

bool ready(const char* what) {
    if (getGameVersion() != kBuild) {
        vhLog("%s: spawning only knows build 1.0.2.1", what);
        return false;
    }
    return true;
}

}  // namespace

VH_API BOOL spawnObject(uint64_t modelKey, Vector3 pos, Object* out) {
    const char* what = "spawnObject";
    if (!out || !ready(what)) return FALSE;
    uint32_t token = tokenFor(kObjectTask);
    if (!token) return vhLog("%s: no object task type in this script program", what), FALSE;
    // the game's own calls: model, position, false, true, (unread), false, false, 0, cancel token, type token
    uint64_t cells[11] = {modelKey, 0, 0, 0, 1, 0, 0, 0, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    nativeInit(kCreateObject);
    for (uint64_t c : cells) nativePush64(c);
    return finish(nativeCall()[0], out, what);
}

namespace {
uint64_t issuePed(uint64_t modelKey, Vector3 pos, float heading, uint32_t token) {
    // The game's own calls: model, position, heading, true, false, true, (unread), a per-call u64 (0 works),
    // -15793149, true, two cells {0, a managed object} (0, 0 work), type token.
    uint64_t cells[14] = {modelKey, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    memcpy(&cells[3], &heading, 4);
    nativeInit(kCreatePed);
    for (uint64_t c : cells) nativePush64(c);
    return nativeCall()[0];
}
uint64_t issueGive(Ped ped, uint32_t weaponKey, uint32_t token) {
    uint32_t req[12] = {};
    req[4] = weaponKey, req[6] = 2, req[7] = 0xFFFFFFFF, req[9] = 0xE4DF46D5;
    uint64_t cells[10] = {};
    memcpy(&cells[0], &ped, sizeof(Entity));
    memcpy(&cells[2], req, sizeof(req));
    cells[9] = token;
    nativeInit(kGiveItem);
    for (uint64_t c : cells) nativePush64(c);
    return nativeCall()[0];
}
}  // namespace

VH_API BOOL spawnPed(uint64_t modelKey, Vector3 pos, float heading, Ped* out) {
    const char* what = "spawnPed";
    if (!out || !ready(what)) return FALSE;
    uint32_t token = tokenFor(kPedTask);
    if (!token) return vhLog("%s: no ped task type in this script program", what), FALSE;
    if (!finish(issuePed(modelKey, pos, heading, token), out, what)) return FALSE;
    // A ped made with these cells can come out hidden (ViceHook 0.10.1, seen in game 2026-12-13 under larp).
    nativeInit(kSetEntityVisible);
    for (uint64_t c : {out->a, out->b, uint64_t{1}}) nativePush64(c);
    nativeCall();
    return TRUE;
}

VH_API BOOL spawnVehicle(uint64_t modelKey, Vector3 pos, float heading, Vehicle* out) {
    const char* what = "spawnVehicle";
    if (!out || !ready(what)) return FALSE;
    uint32_t token = tokenFor(kVehicleTask);
    if (!token) return vhLog("%s: no vehicle task type in this script program", what), FALSE;
    // The 96-byte block as the game's own calls fill it: model at +0x00, -1 at +0x1C, position at +0x20,
    // heading at +0x30, flags 0x10100 at +0x38, -1.0f at +0x54; then the cancel token (0) and the type token.
    uint64_t cells[14] = {modelKey, 0, 0, 0xFFFFFFFF00000000ull};
    memcpy(&cells[4], &pos, 12);
    memcpy(&cells[6], &heading, 4);
    cells[7] = 0x10100, cells[10] = 0xBF80000000000000ull, cells[13] = token;
    nativeInit(kCreateVehicle);
    for (uint64_t c : cells) nativePush64(c);
    return finish(nativeCall()[0], out, what);
}

// From ViceHook 0.6.0: gives one weapon as the game's own cheats do (the RPG cheat, program 0xC3607FD5 f_17caf):
// VI_GIVE_ITEM_TO_PED_ASYNC with the ped (2 cells), a 48-byte request (6 cells), a cancel token (0) and the give task
// type's token. Request: +0x10 the weapon key (joaat of the WEAPONSPEC_* name), +0x18 mode 2 (the ped's usual
// quantity), +0x1C -1, +0x24 the reason joaat("Default"). Upstream ran it in game under VIctory and larp (0.6.1).
VH_API BOOL giveWeapon(Ped ped, uint32_t weaponKey) {
    const char* what = "giveWeapon";
    if (!weaponKey || !ready(what)) return FALSE;
    uint32_t token = tokenFor(kGiveTask);
    if (!token) return vhLog("%s: no give task type in this script program", what), FALSE;
    if (!finish(issueGive(ped, weaponKey, token), nullptr, what)) return FALSE;
    vhLog("%s: gave 0x%08X", what, weaponKey);
    return TRUE;
}

// ---- The same requests without waiting (VINCO, 2026-12-17). The task is pinned as finish() does and looked at again on
// every later call; scriptWait is never called, so a caller that hands out many weapons keeps its every-frame work.
namespace {
struct AsyncTask {
    uint64_t holder[4] = {};
    uint32_t ticket = 0;
    int state = 0;  // 0 free, 1 running, 2 done, 3 refused or never finished
    bool entity = false;
    ULONGLONG since = 0;
    Entity result;
};
AsyncTask g_async[96];
uint32_t g_asyncTicket = 0;

void asyncSweep() {
    const ULONGLONG now = GetTickCount64();
    for (AsyncTask& t : g_async) {
        if (t.state >= 2 && (!t.entity || now - t.since > 60000)) {  // nobody asks for a finished weapon task
            if (now - t.since > 2000) t = AsyncTask{};
            continue;
        }
        if (t.state != 1) continue;
        uint64_t q[8] = {};
        const uint64_t at = resolveStrong(static_cast<uint32_t>(t.holder[0]));
        if (at && rd(at, q, sizeof(q)) && ((q[2] >> 16) & 0xFF) == 5) {
            engineCall(kUnpinRva, t.holder, nullptr);
            t.state = q[4] ? 3 : 2;
            t.since = now;
            if (t.entity && t.state == 2) {
                memcpy(&t.result, &q[5], sizeof(Entity));
                if (!t.result.valid()) t.state = 3;
            }
        } else if (now - t.since > 20000) {  // stays pinned for good, as in finish(): releasing a running task is worse
            vhLog("async request %u: not done after 20 s", t.ticket);
            t.state = 3;
            t.since = now;
        }
    }
}
uint32_t asyncHold(uint64_t task, bool entity, const char* what) {
    asyncSweep();
    for (AsyncTask& t : g_async) {
        if (t.state) continue;
        t = AsyncTask{};
        if (!readable(task, 0x40) || engineCall(kPinRva, t.holder, reinterpret_cast<void*>(task)) ||
            !static_cast<uint32_t>(t.holder[0])) {
            vhLog("%s: the native gave no task it could hold", what);
            t = AsyncTask{};
            return 0;
        }
        if (!++g_asyncTicket) ++g_asyncTicket;
        t.ticket = g_asyncTicket;
        t.state = 1;
        t.entity = entity;
        t.since = GetTickCount64();
        return t.ticket;
    }
    return 0;
}
bool asyncRoom() {
    asyncSweep();
    for (const AsyncTask& t : g_async)
        if (!t.state) return true;
    return false;
}
}  // namespace

VH_API uint32_t giveWeaponStart(Ped ped, uint32_t weaponKey) {
    const char* what = "giveWeaponStart";
    if (!weaponKey || !ready(what) || !asyncRoom()) return 0;
    const uint32_t token = tokenFor(kGiveTask);
    if (!token) return 0;
    return asyncHold(issueGive(ped, weaponKey, token), false, what);
}

VH_API uint32_t spawnPedStart(uint64_t modelKey, Vector3 pos, float heading) {
    const char* what = "spawnPedStart";
    if (!ready(what) || !asyncRoom()) return 0;
    const uint32_t token = tokenFor(kPedTask);
    if (!token) return 0;
    return asyncHold(issuePed(modelKey, pos, heading, token), true, what);
}

VH_API int asyncState(uint32_t ticket, Entity* out) {
    if (out) *out = Entity{};
    if (!ticket) return 3;
    asyncSweep();
    for (AsyncTask& t : g_async) {
        if (!t.state || t.ticket != ticket) continue;
        const int state = t.state;
        if (state == 2 && out) *out = t.result;
        if (state >= 2) t = AsyncTask{};
        return state;
    }
    return 3;
}
