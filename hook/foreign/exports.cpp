// The functions a plugin for ViceHook imports, each made of one of ours. Exactly the names of menu/foreign_served.h; what they mean is in the public
// header of ViceHook, docs/COMPATIBILITY.md says where ours differ. A call from code we did not start, or from a plugin that sleeps, does nothing.
// old names on purpose, whole file: it names the loaders those mods were made for
#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "../../menu/font_widths.h"
#include "../../menu/foreign_served.h"
#include "core.h"

using namespace vinco::foreign;
#define EXPORTED extern "C" __declspec(dllexport)
#define CALLER who(_ReturnAddress())

namespace {
Plugin* awake(Plugin* p) { return p && !p->mute ? p : nullptr; }
Plugin* moduleOr(HMODULE module, const void* returnTo) {  // the module it names, when we started that one; else whose code it is
    Plugin* const p = awake(ownerOf(module));
    return p ? p : who(returnTo);
}
bool goodName(const char* name) {
    const size_t length = name ? strnlen(name, 129) : 0;
    return length && length <= 128 && std::all_of(name, name + length, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || strchr("_:.-", c); });
}
int give(const std::string& text, char* out, int size) {  // cut at a whole character; the whole length
    if (out && size > 0) {
        size_t n = std::min(text.size(), static_cast<size_t>(size) - 1);
        while (n && n < text.size() && (text[n] & 0xC0) == 0x80) --n;
        memcpy(out, text.data(), n), out[n] = 0;
    }
    return static_cast<int>(text.size());
}
bool finite(std::initializer_list<float> all) { return std::all_of(all.begin(), all.end(), [](float v) { return std::isfinite(v) && std::fabs(v) <= 1e6f; }); }
uint32_t blocks(uint32_t what) { return (what & 1 ? VINCO_BLOCK_KEYBOARD : 0u) | (what & 2 ? VINCO_BLOCK_PAD_NAV : 0u) | (what & 12 ? VINCO_BLOCK_MOUSE : 0u); }
void line(const std::string& text, float x, float y, float size, uint32_t rgba, int align, int font) {
    struct Face { int family, weight; };
    static constexpr Face kFaces[] = {{VINCO_FONT_USUAL, 600}, {VINCO_FONT_NARROWER, 900}, {VINCO_FONT_NARROWER, 700}, {VINCO_FONT_NARROWER, 600}, {VINCO_FONT_NARROW, 300}, {VINCO_FONT_USUAL, 400}};
    const Face face = kFaces[font >= 0 && font < 6 ? font : 0];
    VincoTextLook look = VINCO_TEXT_LOOK(size, rgba);
    look.side = align == 1 ? VINCO_TEXT_CENTRED : align == 2 ? VINCO_TEXT_ENDS : VINCO_TEXT_STARTS;
    look.family = face.family, look.weight = face.weight;
    g_hook->text(text.c_str(), x, y, &look);
}
void lineOf(Plugin* p, const char* utf8, float x, float y, float size, uint32_t rgba, int align, int font) {
    if (!p || !utf8 || !*utf8 || !(rgba & 0xFF) || !finite({x, y, size})) return;
    draw(*p, [=, text = std::string(utf8, strnlen(utf8, 8192))] { line(text, x, y, size, rgba, align, font); });
}
BOOL spawn(Plugin* p, uint32_t (*ask)(uint64_t, Place, float), uint64_t model, Place at, float heading, Ref* out) {
    if (out) *out = {};
    if (!p || !finite({at.x, at.y, at.z, heading})) return FALSE;
    if (!inScript()) return once(*p, "something to be made outside of a script: refused"), FALSE;
    return spawned(ask(model, at, heading), out);
}
}  // namespace

// ---- scripts -----------------------------------------------------------------------------------------------------------------------
EXPORTED void scriptRegister(HMODULE module, MainFn main) {
    Plugin* const p = moduleOr(module, _ReturnAddress());
    if (p && main && !addScript(*p, reinterpret_cast<void*>(main), nullptr, false)) once(*p, "too many scripts: this one does not run");
}
EXPORTED void scriptRegisterAdditionalThread(HMODULE module, MainFn main) {
    Plugin* const p = moduleOr(module, _ReturnAddress());
    if (p && main && !addScript(*p, reinterpret_cast<void*>(main), nullptr, false)) once(*p, "too many scripts: this one does not run");
}
EXPORTED void scriptUnregister(HMODULE module) {
    if (Plugin* const p = ownerOf(module)) endScript(*p, 0);
}
EXPORTED void scriptWait(DWORD ms) { waitHere(ms); }
EXPORTED void unloadHandlerRegister(HMODULE module, void (*handler)()) {
    Plugin* const p = moduleOr(module, _ReturnAddress());
    if (!p || !handler) return;
    const Lock lock;
    if (p->goodbyes.size() < 32) p->goodbyes.push_back(handler);
}

// ---- natives -----------------------------------------------------------------------------------------------------------------------
EXPORTED void nativeInit(uint64_t id) {
    if (Plugin* const p = CALLER; p && here()) p->nativeId = id, p->cells.clear();
}
EXPORTED void nativePush64(uint64_t cell) {
    if (Plugin* const p = CALLER; p && here() && p->cells.size() < 33) p->cells.push_back(cell);
}
EXPORTED uint64_t* nativeCall() {
    static uint64_t nothing[16];
    Plugin* const p = CALLER;
    if (!p || !here()) {
        if (p) once(*p, "a native outside of a script: not called");
        memset(nothing, 0, sizeof nothing);
        return nothing;
    }
    uint64_t* const out = p->results[p->result++ % 8];
    callNative(*p, p->nativeId, p->cells.data(), static_cast<int>(p->cells.size()), out);
    p->cells.clear();
    return out;
}
EXPORTED BOOL nativeExists(uint64_t id) { return nativeServed(id); }

// ---- keys and mouse ------------------------------------------------------------------------------------------------------------------
EXPORTED void keyboardHandlerRegister(KeyFn handler) {
    if (Plugin* const p = handler ? CALLER : nullptr) dropEntries(*p, Kind::key, reinterpret_cast<void*>(handler)), addEntry(*p, Kind::key, reinterpret_cast<void*>(handler), nullptr);
}
EXPORTED void keyboardHandlerUnregister(KeyFn handler) {
    if (Plugin* const p = handler ? ownerOf(reinterpret_cast<void*>(handler)) : nullptr) dropEntries(*p, Kind::key, reinterpret_cast<void*>(handler));
}
EXPORTED void blockGameInput(uint32_t what) {
    if (!CALLER) return;
    if (here()) g_hook->blockInput(blocks(what));
    else if (blocks(what)) g_hook->blockInputFor(blocks(what), 50);
}
EXPORTED void blockGameKey(int vk) {
    if (Plugin* const p = CALLER; p && vk > 0 && vk < 256) draw(*p, [vk] { g_hook->blockKey(vk); });
}
EXPORTED int keyToText(DWORD vk, char* out, int size) {
    if (out && size > 0) *out = 0;
    if (!vk || vk > 255 || vk >= 0xC3) return 0;
    BYTE keys[256] = {};
    for (const int k : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_LSHIFT, VK_RSHIFT, VK_LCONTROL, VK_RCONTROL, VK_LMENU, VK_RMENU})
        if (GetAsyncKeyState(k) & 0x8000) keys[k] = 0x80;
    wchar_t text[8] = {};
    const int n = ToUnicodeEx(vk, MapVirtualKeyW(vk, MAPVK_VK_TO_VSC), keys, text, 7, 4, GetKeyboardLayout(0));  // 4: leaves the state of the keyboard alone
    if (n <= 0 || text[0] < 0x20 || text[0] == 0x7F) return 0;
    char utf8[32];
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, n, utf8, sizeof utf8, nullptr, nullptr);
    return give(std::string(utf8, static_cast<size_t>(std::max(0, bytes))), out, size);
}
EXPORTED BOOL getMouseState(MouseState* out) {  // the wheel stays 0: the menu reads it
    if (!out || out->size < sizeof *out) return FALSE;
    *out = {out->size, 0, 0, FALSE, 0, 0};
    const HWND window = gameWindow();
    POINT at;
    RECT r;
    if (!window || GetForegroundWindow() != window || !GetCursorPos(&at) || !ScreenToClient(window, &at) || !GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) return FALSE;
    out->x = static_cast<float>(at.x) / static_cast<float>(r.right), out->y = static_cast<float>(at.y) / static_cast<float>(r.bottom);
    out->inside = out->x >= 0 && out->x < 1 && out->y >= 0 && out->y < 1;
    const int keys[] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON};
    for (int i = 0; i < 3; ++i) out->buttons |= g_hook->keyDown(keys[i]) ? 1u << i : 0u;
    return TRUE;
}

// ---- drawing -------------------------------------------------------------------------------------------------------------------------
EXPORTED void drawRect(float x, float y, float w, float h, uint32_t rgba) {
    if (Plugin* const p = CALLER; p && rgba & 0xFF && finite({x, y, w, h})) draw(*p, [=] { const VincoArea area{x, y, w, h}; g_hook->fill(&area, rgba); });
}
EXPORTED void drawText(const char* utf8, float x, float y, float size, uint32_t rgba, int align) { lineOf(CALLER, utf8, x, y, size, rgba, align, 0); }
EXPORTED void drawTextFont(const char* utf8, float x, float y, float size, uint32_t rgba, int align, int font) { lineOf(CALLER, utf8, x, y, size, rgba, align, font); }
EXPORTED float getTextWidth(const char* utf8, float size) {
    float w, h;
    windowSize(w, h);
    return utf8 && std::isfinite(size) && size > 0 ? vhfont::width(std::string(utf8, strnlen(utf8, 8192)), size * h) / w : 0.f;
}
EXPORTED void drawPoly(const float* xy, int n, uint32_t rgba) {
    Plugin* const p = CALLER;
    if (!p || !xy || n < 3 || n > VINCO_MOST_BLEND_CORNERS || !(rgba & 0xFF)) return;
    draw(*p, [n, rgba, all = std::vector<float>(xy, xy + n * 2)] {
        if (n <= VINCO_MOST_CORNERS) g_hook->polygon(all.data(), n, rgba);
        else g_hook->polygonBlend(all.data(), n, rgba, rgba, 0, 0, 1, 1);
    });
}
EXPORTED void drawLine(float x1, float y1, float x2, float y2, float width, uint32_t rgba) {
    Plugin* const p = CALLER;
    if (!p || !(rgba & 0xFF) || !finite({x1, y1, x2, y2, width})) return;
    float w, h;
    windowSize(w, h);
    const float dx = (x2 - x1) * w, dy = (y2 - y1) * h, length = std::sqrt(dx * dx + dy * dy);
    if (!(length > 0.f)) return;
    const float half = std::max(width * h, 1.f) / 2.f, nx = -dy / length * half / w, ny = dx / length * half / h;
    draw(*p, [=] {
        const float xy[] = {x1 + nx, y1 + ny, x2 + nx, y2 + ny, x2 - nx, y2 - ny, x1 - nx, y1 - ny};
        g_hook->polygon(xy, 4, rgba);
    });
}
EXPORTED int createTexture(const char* path) {
    Plugin* const p = CALLER;
    if (!p || !path || !strncmp(path, "game-", 5)) return -1;  // pictures out of the game's own files: we do not have them
    return picture(*p, path);
}
EXPORTED void drawImage(int texture, float x, float y, float w, float h, float opacity) {
    if (Plugin* const p = CALLER; p && texture >= 0 && finite({x, y, w, h, opacity})) draw(*p, [=] { const VincoArea area{x, y, w, h}; g_hook->image(texture, &area, nullptr, opacity); });
}
EXPORTED int createTextureFromPixels(const uint32_t* bgra, int width, int height) {
    Plugin* const p = CALLER;
    if (!p || !bgra || width < 1 || height < 1) return -1;
    if (width > 2048 || height > 2048) return once(*p, "a picture of more than 2048 pixels a side: not taken"), -1;
    const int id = g_hook->textureBitmap();
    if (id < 0) return -1;
    p->pictures.push_back(id);
    return g_hook->textureUpdate(id, bgra, width, height) ? id : -1;
}
EXPORTED BOOL setTexturePixels(int texture, const uint32_t* bgra, int width, int height) {
    Plugin* const p = CALLER;
    return p && std::find(p->pictures.begin(), p->pictures.end(), texture) != p->pictures.end() && bgra && width > 0 && height > 0 && g_hook->textureUpdate(texture, bgra, width, height);
}
EXPORTED void releaseTexture(int texture) {
    if (Plugin* const p = CALLER; p && std::find(p->pictures.begin(), p->pictures.end(), texture) != p->pictures.end()) g_hook->textureFree(texture);
}
EXPORTED void preloadTextures(const int*, int) {}  // ours load when they are drawn first
EXPORTED void showNotification(const char* utf8) {
    if (CALLER && utf8 && *utf8) g_hook->notify(std::string(utf8, strnlen(utf8, 1000)).c_str());
}

// ---- things in the game --------------------------------------------------------------------------------------------------------------
EXPORTED BOOL spawnObject(uint64_t model, Place at, Ref* out) {
    return spawn(CALLER, [](uint64_t m, Place where, float) { return g_hook->startObject(m, &where.x); }, model, at, 0, out);
}
EXPORTED BOOL spawnVehicle(uint64_t model, Place at, float heading, Ref* out) {
    return spawn(CALLER, [](uint64_t m, Place where, float h) { return g_hook->startVehicle(m, &where.x, h); }, model, at, heading, out);
}
EXPORTED BOOL spawnPed(uint64_t model, Place at, float heading, Ref* out) {
    Plugin* const p = CALLER;
    Ref made;
    const BOOL done = spawn(p, [](uint64_t m, Place where, float h) { return g_hook->startPed(m, &where.x, h); }, model, at, heading, &made);
    if (out) *out = made;
    if (done) {  // the game makes it hidden
        const uint64_t cells[] = {made.a, made.b, 1};
        uint64_t result[16];
        callNative(*p, nativeNamed("ENTITY::SET_ENTITY_VISIBLE"), cells, 3, result);
    }
    return done;
}
EXPORTED BOOL giveWeapon(Ref ped, uint32_t weapon) {
    Plugin* const p = CALLER;
    if (!p || !inScript()) return FALSE;
    const VincoRef who{ped.a, ped.b};
    return spawned(g_hook->startGive(&who, weapon), nullptr);
}
EXPORTED int getVehicleParts(Ref vehicle, uint32_t* out, int most) {
    const VincoRef v{vehicle.a, vehicle.b};
    return CALLER && here() ? g_hook->vehicleParts(&v, out, out ? std::max(0, most) : 0) : -1;
}
EXPORTED BOOL addVehiclePart(Ref vehicle, uint32_t part) {
    const VincoRef v{vehicle.a, vehicle.b};
    return CALLER && here() && g_hook->addVehiclePart(&v, part);
}
EXPORTED BOOL removeVehiclePart(Ref vehicle, uint32_t part) {
    const VincoRef v{vehicle.a, vehicle.b};
    return CALLER && here() && g_hook->dropVehiclePart(&v, part);
}

// ---- events, rows ---------------------------------------------------------------------------------------------------------------------
EXPORTED int eventSubscribe(HMODULE module, const char* name, EventFn handler, void* user) {
    Plugin* const p = moduleOr(module, _ReturnAddress());
    if (!p || !handler || !name || (strcmp(name, "*") && !goodName(name))) return 0;
    return addEntry(*p, Kind::event, reinterpret_cast<void*>(handler), user, name);
}
EXPORTED BOOL eventUnsubscribe(int id) {
    Plugin* const p = CALLER;
    return p && dropEntry(p, id);
}
EXPORTED BOOL eventEmit(const char* name, const char* json) {
    Plugin* const p = CALLER;
    constexpr size_t kMost = 32 * 1024;
    return p && goodName(name) && (!json || strnlen(json, kMost + 1) <= kMost) && emit(*p, name, json ? json : "null");
}
EXPORTED int menuPageAdd(HMODULE module, const char* title) {
    Plugin* const p = moduleOr(module, _ReturnAddress());
    return p ? addPage(*p, title) : 0;
}
EXPORTED int menuItemAdd(int page, const RowMade* item) {
    Plugin* const p = CALLER;
    return p ? addRow(*p, page, item) : -1;
}
EXPORTED BOOL menuItemSet(int page, int item, int value) {
    Plugin* const p = CALLER;
    return p && setRow(*p, page, item, value);
}
EXPORTED BOOL menuPageOpen(int page) {
    Plugin* const p = CALLER;
    return p && openPage(*p, page);
}
EXPORTED uint32_t menuRegistryVersion() { return rowsVersion(); }

// ---- about the game and us ---------------------------------------------------------------------------------------------------------------
EXPORTED uint32_t getGameVersion() { return g_hook->gameBuild; }
EXPORTED int getGameBuildName(char* out, int size) { return give(buildName(), out, size); }
EXPORTED bool gameStoryKnown() { return false; }  // the functions this is about are not here
EXPORTED void* getGameBase() { return g_hook->gameBase; }
EXPORTED void* getGameImage(size_t* size) {
    if (size) *size = static_cast<size_t>(g_hook->gameSize);
    return g_hook->gameBase;
}
EXPORTED BOOL memRead(const void* address, void* out, size_t size) {
    SIZE_T got = 0;
    return CALLER && address && out && size && size <= 64u << 20 && ReadProcessMemory(GetCurrentProcess(), address, out, size, &got) && got == size;
}
EXPORTED BOOL gameInView() {
    const HWND window = gameWindow();
    return window && GetForegroundWindow() == window;
}
EXPORTED uint32_t getHookVersion() { return 0x000C00; }  // what we serve is of 0.12.0
EXPORTED int getHookFeature(const char* name) { return name && vhforeign::serves(name) ? strcmp(name, "gameStoryKnown") != 0 : -1; }
EXPORTED int getHookBuild(char* out, int size) { return give("0.12.0 served by VINCO", out, size); }
EXPORTED int getLogPath(char* out, int size) {
    std::string path(g_hook->logPath("VINCOHook", nullptr, 0), '\0');
    if (!path.empty()) g_hook->logPath("VINCOHook", path.data(), static_cast<uint32_t>(path.size())), path.resize(strlen(path.c_str()));
    return give(path, out, size);
}
EXPORTED void logLine(const char* utf8) {
    if (Plugin* const p = utf8 ? CALLER : nullptr) say(p, "%.1200s", utf8);
}

// Every name the recogniser counts as served has its function: one that is missing here is an error of the compiler.
#define VINCO_ONE(name) static_assert(&name != nullptr);
VINCO_SERVED_VICEHOOK(VINCO_ONE)
#undef VINCO_ONE
