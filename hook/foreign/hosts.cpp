// The tables that plugins for VISE and for ScriptHook VI get in their start. What we do not have answers with the code their interface has for that,
// so a plugin that asks first can go on without it.
#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core.h"

namespace vinco::foreign {
namespace {
constexpr size_t kMostJson = 32 * 1024;

// ---- VISE --------------------------------------------------------------------------------------------------------------------------------
using namespace vise;
Plugin* of(void* ctx) {
    Plugin* const p = static_cast<Plugin*>(ctx);
    return p && !p->mute ? p : nullptr;
}
std::string str(Text t, size_t most) { return t.data ? std::string(t.data, std::min(t.size, most)) : std::string(); }
vise::Answer add(void* ctx, Kind kind, void* fn, void* user, Handle* out, const std::string& name = {}) {
    Plugin* const p = of(ctx);
    if (!p || !fn || !out) return vise::kBadArgument;
    const int id = addEntry(*p, kind, fn, user, name);
    *out = {static_cast<uint32_t>(id), 1};
    return id ? vise::kOk : vise::kNoMemory;
}
vise::Answer drop(void* ctx, Handle h) {
    return h.generation == 1 && dropEntry(static_cast<Plugin*>(ctx), static_cast<int>(h.id)) ? vise::kOk : vise::kNotFound;
}
template <class... A> vise::Answer notHere(void*, A...) { return vise::kNotSupported; }

void vLog(void* ctx, int, Text text) {
    if (Plugin* const p = of(ctx)) say(p, "%s", str(text, 1200).c_str());
}
vise::Answer vTick(void* c, vise::TickFn fn, void* user, Handle* out) { return add(c, Kind::viseTick, reinterpret_cast<void*>(fn), user, out); }
vise::Answer vHud(void* c, vise::HudFn fn, void* user, Handle* out) { return add(c, Kind::viseHud, reinterpret_cast<void*>(fn), user, out); }
vise::Answer vKey(void* c, vise::PressFn fn, void* user, Handle* out) { return add(c, Kind::viseKey, reinterpret_cast<void*>(fn), user, out); }
vise::Answer vListen(void* c, Text name, vise::HeardFn fn, void* user, Handle* out) {
    const std::string word = str(name, 129);
    if (word.empty() || word.size() > 128 || word.find('\0') != std::string::npos) return vise::kBadArgument;
    return add(c, Kind::viseEvent, reinterpret_cast<void*>(fn), user, out, word);
}
vise::Answer vEmit(void* c, Text name, Text json, uint32_t) {  // always told in the next tick
    Plugin* const p = of(c);
    const std::string word = str(name, 129), text = str(json, kMostJson + 1);
    if (!p || word.empty() || word.size() > 128 || word == "*" || text.size() > kMostJson || word.find('\0') != std::string::npos || text.find('\0') != std::string::npos) return vise::kBadArgument;
    return emit(*p, word, text) ? vise::kOk : vise::kNoMemory;
}
vise::Answer vCan(void*, Text name, int32_t* yes) {
    if (!yes) return vise::kBadArgument;
    const std::string word = str(name, 64);
    *yes = 0;
    for (const char* have : {"script_tick", "natives", "target_image", "events", "fibers", "keyboard", "overlay_draw"}) if (word == have) *yes = 1;
    return vise::kOk;
}
vise::Answer vNative(void* c, uint64_t id, Call* call) {
    Plugin* const p = of(c);
    if (!p || !id || !call || call->size != sizeof *call || call->count > 32 || call->flags) return vise::kBadArgument;
    call->returned = 0;
    memset(call->result, 0, sizeof call->result);
    if (!here()) return vise::kUnavailable;
    uint64_t out[16];
    const int how = callNative(*p, id, call->cell, static_cast<int>(call->count), out);
    if (how == -1) return vise::kNotSupported;
    if (how == VINCO_CALL_UNKNOWN) return vise::kNotFound;
    if (how != VINCO_CALL_DONE) return how == VINCO_CALL_BAD_COUNT ? vise::kBadArgument : how == VINCO_CALL_NOT_HERE ? vise::kUnavailable : vise::kInternal;
    memcpy(call->result, out, sizeof call->result), call->returned = 4;
    return vise::kOk;
}
vise::Answer vNativeId(void*, Text name, uint64_t* id) {
    if (!id || !name.data || !name.size) return vise::kBadArgument;
    *id = nativeNamed(str(name, 200));
    if (*id && !nativeServed(*id)) *id = 0;
    return *id ? vise::kOk : vise::kNotFound;
}
vise::Answer vMenuOpen(void*, int32_t* open) { return open ? (*open = 0, vise::kOk) : vise::kBadArgument; }  // it means VISE's own menu
vise::Answer vImage(void*, Image* out) {
    static const std::string name = buildName();
    if (!out || out->size != sizeof *out) return vise::kBadArgument;
    if (name.empty()) return vise::kUnavailable;
    out->stamp = g_hook->gameBuild, out->base = reinterpret_cast<uint64_t>(g_hook->gameBase), out->bytes = g_hook->gameSize;
    out->build = {name.data(), name.size()};
    return vise::kOk;
}
vise::Answer vScript(void* c, vise::ScriptFn fn, void* user, Handle* out) {
    Plugin* const p = of(c);
    int id = 0;
    if (!p || !fn || !out) return vise::kBadArgument;
    if (!addScript(*p, reinterpret_cast<void*>(fn), user, true, &id)) return vise::kNoMemory;
    *out = {static_cast<uint32_t>(id), 1};
    return vise::kOk;
}
vise::Answer vDropScript(void* c, Handle h) {
    Plugin* const p = static_cast<Plugin*>(c);
    return p && h.id && h.generation == 1 && endScript(*p, static_cast<int>(h.id)) ? vise::kOk : vise::kNotFound;
}
vise::Answer vWait(void*, double ms) {
    if (!(ms >= 0) || ms > 60000) return vise::kBadArgument;
    if (!inScript()) return vise::kUnavailable;
    waitHere(static_cast<uint32_t>(ms));
    return vise::kOk;
}

// ---- ScriptHook VI: without a context, so the caller is known by its address -----------------------------------------------------------------
#define CALLER who(_ReturnAddress())
Plugin* whose(void* module, const void* returnTo) {
    Plugin* const p = ownerOf(module);
    return p && !p->mute ? p : who(returnTo);
}
template <class... A> int lacks(A...) { return shvi::kUnsupported; }
template <class R, class... A> R* noPointer(A...) { return nullptr; }

void sLog(const char* text) {
    if (Plugin* const p = text ? CALLER : nullptr) say(p, "%.1200s", text);
}
const char* sGame() { return "GTA VI"; }
uint32_t sBuild() { return g_hook->gameBuild; }
int sBlocked() { return 0; }
int sScript(void* module, shvi::Fn fn, void* user) {
    Plugin* const p = whose(module, _ReturnAddress());
    if (!p || !fn) return shvi::kBadArgument;
    return addScript(*p, reinterpret_cast<void*>(fn), user, true) ? shvi::kOk : shvi::kFailed;
}
void sDropModule(void* module) {
    Plugin* const p = ownerOf(module);
    if (!p) return;
    endScript(*p, 0);
    dropEntries(*p, Kind::shviTick, nullptr), dropEntries(*p, Kind::shviKey, nullptr);
}
void sWait(uint32_t ms) { waitHere(ms); }
void sInit(uint64_t id) {
    if (Plugin* const p = CALLER; p && here()) p->nativeId = nativeOfHash(id), p->cells.clear();
}
void sPush(uint64_t cell) {
    if (Plugin* const p = CALLER; p && here() && p->cells.size() < 33) p->cells.push_back(cell);
}
uint64_t* sCall() {
    static uint64_t nothing[16];
    Plugin* const p = CALLER;
    memset(nothing, 0, sizeof nothing);
    if (!p || !here()) return nothing;
    uint64_t* const out = p->results[p->result++ % 8];
    callNative(*p, p->nativeId, p->cells.data(), static_cast<int>(p->cells.size()), out);
    p->cells.clear();
    return out;
}
int sKey(shvi::PressFn fn, void* user) {
    Plugin* const p = CALLER;
    if (!p || !fn) return shvi::kBadArgument;
    return addEntry(*p, Kind::shviKey, reinterpret_cast<void*>(fn), user) ? shvi::kOk : shvi::kFailed;
}
int sTick(void* module, shvi::Fn fn, void* user) {
    Plugin* const p = whose(module, _ReturnAddress());
    if (!p || !fn) return shvi::kBadArgument;
    return addEntry(*p, Kind::shviTick, reinterpret_cast<void*>(fn), user) ? shvi::kOk : shvi::kFailed;
}
int sNativeExists(uint64_t id) { return nativeServed(nativeOfHash(id)); }
int sBlock(uint32_t what) {
    if (!CALLER) return shvi::kBadArgument;
    const uint32_t ours = (what & 1 ? VINCO_BLOCK_KEYBOARD : 0u) | (what & 2 ? VINCO_BLOCK_PAD_NAV : 0u);
    if (here()) g_hook->blockInput(ours);
    else if (ours) g_hook->blockInputFor(ours, 50);
    return shvi::kOk;
}
int sNotify(const char* text, int32_t) {
    if (!CALLER || !text || !*text) return shvi::kBadArgument;
    g_hook->notify(std::string(text, strnlen(text, 1000)).c_str());
    return shvi::kOk;
}
int sLoadPicture(void* module, const char* path, uint32_t* id) {
    Plugin* const p = whose(module, _ReturnAddress());
    if (!p || !path || !id) return shvi::kBadArgument;
    const int made = picture(*p, path);
    *id = made < 0 ? 0 : static_cast<uint32_t>(made) + 1;  // 0 is none
    return made < 0 ? shvi::kFailed : shvi::kOk;
}
int sDrawPicture(uint32_t id, float x, float y, float w, float h, uint32_t rgba) {
    Plugin* const p = CALLER;
    if (!p || !id) return shvi::kBadArgument;
    draw(*p, [=] { const VincoArea area{x, y, w, h}; g_hook->image(static_cast<int>(id) - 1, &area, nullptr, static_cast<float>(rgba & 0xFF) / 255.f); });
    return shvi::kOk;
}
int sPed(uint64_t model, float x, float y, float z, float heading, uint32_t, Ref* out) {
    if (out) *out = {};
    if (!CALLER || !out) return shvi::kBadArgument;
    if (!inScript()) return shvi::kNotReady;
    const float at[] = {x, y, z, 0};
    return spawned(g_hook->startPed(model, at, heading), out) ? shvi::kOk : shvi::kFailed;
}
void* sImage(size_t* size) {
    if (size) *size = static_cast<size_t>(g_hook->gameSize);
    return g_hook->gameBase;
}
}  // namespace

vise::Host viseHost(Plugin& p) {
    vise::Host h{};
    h.size = sizeof h, h.major = 1, h.minor = 8, h.ctx = &p;
    h.log = vLog, h.addTick = vTick, h.dropTick = drop, h.can = vCan;
    h.addPage = [](void*, Text, PageFn, void*, Handle*) { return vise::kNotSupported; }, h.dropPage = notHere<Handle>;
    h.callNative = vNative, h.callInterface = notHere<uint32_t, uint32_t, Call*>, h.nativeId = vNativeId;
    h.menuOpen = vMenuOpen, h.image = vImage;
    h.listen = vListen, h.unlisten = drop, h.emit = vEmit;
    h.addScript = vScript, h.dropScript = vDropScript, h.wait = vWait;
    h.addHud = vHud, h.dropHud = drop, h.addKey = vKey, h.dropKey = drop;
    h.addPause = notHere<const void*, Handle*>, h.dropPause = notHere<Handle>, h.pausePage = notHere<Handle, int32_t>, h.pauseBack = notHere<Handle>;
    h.addHook = notHere<const void*, Handle*>, h.dropHook = notHere<Handle>;
    h.readLog = [](void*, uint64_t, void (*)(void*, uint64_t, int, Text), void*, uint64_t*) { return vise::kNotSupported; };
    return h;
}
const shvi::Host& shviHost() {
    static const shvi::Host host = [] {
        shvi::Host h{};
        h.size = sizeof h, h.major = 1, h.minor = 14;
        h.log = sLog, h.gameName = sGame, h.gameBuild = sBuild, h.isBlocked = sBlocked;
        h.addScript = sScript, h.dropModule = sDropModule, h.wait = sWait;
        h.nativeInit = sInit, h.nativePush = sPush, h.nativeCall = sCall, h.nativeExists = sNativeExists;
        h.globalPtr = noPointer<uint64_t, int32_t>, h.entityPtr = noPointer<void, const Ref*>, h.staticPtr = noPointer<void, uint32_t, uint32_t, uint32_t>;
        h.addKey = sKey, h.addTick = sTick;
        h.worldGetAll = lacks<uint32_t, Ref*, int>, h.addPresent = lacks<void*, void*>, h.dropPresent = lacks<void*, void*>;
        h.callProgram = lacks<uint32_t, uint32_t, const uint64_t*, uint32_t, uint64_t*, uint32_t>, h.pin = lacks<uint64_t, uint64_t*>, h.unpin = lacks<uint64_t>;
        h.subtitle = lacks<const char*, int32_t>, h.subtitleEnd = lacks<>, h.help = lacks<const char*, int32_t, uint64_t*>, h.helpEnd = lacks<uint64_t>;
        h.contextEnter = lacks<uint32_t>, h.contextLeave = lacks<>, h.nativeTask = lacks<uint64_t, uint64_t, const uint64_t*, uint32_t, uint64_t*>;
        h.taskDone = lacks<uint64_t, int32_t*>, h.ownerTick = lacks<>;
        h.blockInput = sBlock, h.notify = sNotify, h.loadPicture = sLoadPicture, h.drawPicture = sDrawPicture, h.createPed = sPed;
        h.gameImage = sImage, h.gameFind = noPointer<void, const char*, uint32_t*>;
        h.gameCall = lacks<void*, uint32_t, const uint64_t*, uint32_t, uint64_t*>, h.gameHook = lacks<void*, void*, void*, void**>, h.gameUnhook = lacks<void*>;
        return h;
    }();
    return host;
}

}  // namespace vinco::foreign
