// Plugins as others write them, for foreignenginetest: ours, by the public interfaces only. One DLL for each ROLE_... the build defines.
// old names on purpose, whole file: it names the loaders those mods were made for
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "../hook/foreign/layouts.h"
using namespace vinco::foreign;

#define FROM_HOOK extern "C" __declspec(dllimport)
FROM_HOOK void scriptRegister(HMODULE, MainFn);
FROM_HOOK void scriptRegisterAdditionalThread(HMODULE, MainFn);
FROM_HOOK void scriptUnregister(HMODULE);
FROM_HOOK void scriptWait(DWORD);
FROM_HOOK void unloadHandlerRegister(HMODULE, void (*)());
FROM_HOOK void nativeInit(uint64_t);
FROM_HOOK void nativePush64(uint64_t);
FROM_HOOK uint64_t* nativeCall();
FROM_HOOK void keyboardHandlerRegister(KeyFn);
FROM_HOOK void keyboardHandlerUnregister(KeyFn);
FROM_HOOK void drawRect(float, float, float, float, uint32_t);
FROM_HOOK void drawText(const char*, float, float, float, uint32_t, int);
FROM_HOOK void logLine(const char*);
FROM_HOOK BOOL spawnVehicle(uint64_t, Place, float, Ref*);
FROM_HOOK int eventSubscribe(HMODULE, const char*, EventFn, void*);
FROM_HOOK BOOL eventEmit(const char*, const char*);
FROM_HOOK int menuPageAdd(HMODULE, const char*);
FROM_HOOK int menuItemAdd(int, const RowMade*);
FROM_HOOK int getHookFeature(const char*);

namespace {
HMODULE g_module;
volatile int* g_nowhere = nullptr;
[[maybe_unused]] void crash() { *g_nowhere = 1; }
template <class... A> void note(const char* format, A... a) {
    char text[300];
    std::snprintf(text, sizeof text, format, a...);
    logLine(text);
}
}  // namespace

#if defined(ROLE_GOOD) || defined(ROLE_THREAD)
namespace {
int g_page = 0, g_rounds = 0;
void onKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL up) { note("key %lu %s", key, up ? "up" : "down"); }
void onEvent(const char* name, const char* json, void* user) { note("event %s %s %d", name, json, *static_cast<int*>(user)); }
void onRow(int, int item, int value, void*) { note("row %d is %d", item, value); }
void second() {
    note("second script");
    for (;;) scriptWait(60000);  // a long wait must not hold up its end
}
void mainScript() {
    note("begins");
    static int seven = 7;
    eventSubscribe(g_module, "game:ping", onEvent, &seven);
    g_page = menuPageAdd(g_module, "Good page");
    const RowMade rows[] = {{sizeof(RowMade), 1, "Lamp", nullptr, 0, 0, 0, 0, 0, onRow, nullptr},
                            {sizeof(RowMade), 3, "Speed", nullptr, 50, 10, 90, 10, 0, onRow, nullptr},
                            {sizeof(RowMade), 2, "Colour", "red\ngreen", 1, 0, 0, 0, 0, onRow, nullptr}};
    for (const RowMade& row : rows) menuItemAdd(g_page, &row);
    nativeInit(0x6471F11FF69D8A77ull);
    const uint64_t* r = nativeCall();
    note("ped %llX", static_cast<unsigned long long>(r[0]));
    Ref car;
    const BOOL made = spawnVehicle(0x1122, {1, 2, 3, 0}, 90.f, &car);
    note("car %d %llX", made, static_cast<unsigned long long>(car.a));
    note("features %d %d", getHookFeature("drawRect"), getHookFeature("hookInstall"));
    eventEmit("good:hello", "{\"a\":1}");
    eventEmit("bad name", "1");
    for (;;) {
        ++g_rounds;
        drawRect(0.1f, 0.1f, 0.2f, 0.2f, 0xFF0000FF);
        drawText("drawn", 0.5f, 0.5f, 0.03f, 0xFFFFFFFF, 1);
        scriptWait(0);
    }
}
}  // namespace
extern "C" __declspec(dllexport) void ViceHookOnLoad() {
    note("on load");
    nativeInit(0x6471F11FF69D8A77ull);  // refused: no script
    nativeCall();
}
#ifdef ROLE_THREAD
extern "C" __declspec(dllexport) void threadOfItsOwn() { CloseHandle(CreateThread(nullptr, 0, [](void*) -> DWORD { return 0; }, nullptr, 0, nullptr)); }
#endif
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        scriptRegister(module, mainScript);
        scriptRegisterAdditionalThread(module, second);
        keyboardHandlerRegister(onKey);
        unloadHandlerRegister(module, [] { note("goodbye after %d rounds", g_rounds > 0); scriptWait(1000); });
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
        keyboardHandlerUnregister(onKey);
    }
    return TRUE;
}

#elif defined(ROLE_CRASH_ATTACH)
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) scriptRegister(module, [] { note("must never run"); }), crash();
    return TRUE;
}
#elif defined(ROLE_CRASH_START)
extern "C" __declspec(dllexport) void ViceHookOnLoad() { crash(); }
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) scriptRegister(module, [] { note("must never run"); });
    return TRUE;
}
#elif defined(ROLE_REFUSES)
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) scriptRegister(module, [] {});
    return FALSE;
}
#elif defined(ROLE_FAULTS)
namespace {
int deep(volatile int n) { volatile char big[4096]; big[0] = static_cast<char>(n); return n < 0 ? 0 : deep(n + 1) + big[0]; }
}
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) {
        scriptRegister(module, [] { crash(); });
        scriptRegister(module, [] { deep(0); });
        scriptRegister(module, [] { scriptWait(300); throw 1; });
    }
    return TRUE;
}
#elif defined(ROLE_ONLINE)
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) scriptRegister(module, [] {
        nativeInit(ONLINE_NATIVE), nativePush64(1);
        note("online gave %llu", static_cast<unsigned long long>(nativeCall()[0]));
        for (;;) scriptWait(0);
    });
    return TRUE;
}
#elif defined(ROLE_CLINGS)
BOOL APIENTRY DllMain(HMODULE module, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) scriptRegister(module, [] {
        for (;;) __try { scriptWait(0); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    });
    return TRUE;
}
#elif defined(ROLE_VISE)
namespace {
const vise::Host* g_host;
vise::Text text(const char* t) { return {t, strlen(t)}; }
void say(const char* t) { g_host->log(g_host->ctx, 2, text(t)); }
}
extern "C" __declspec(dllexport) vise::Answer vise_plugin_init(const vise::Host* host, vise::Info* info) {
    if (host->size < sizeof *host || host->major != 1 || host->minor < 8) return vise::kOtherVersion;
    g_host = host;
    info->name = text("Stand-in"), info->version = text("1"), info->author = text("VINCO");
    int32_t natives = 0, hooks = 1;
    host->can(host->ctx, text("natives"), &natives), host->can(host->ctx, text("hooks"), &hooks);
    vise::Handle h{};
    char line[200];
    std::snprintf(line, sizeof line, "natives %d hooks %d pause %d", natives, hooks, host->addPause(host->ctx, nullptr, &h));
    say(line);
    host->addTick(host->ctx, [](void*, double) {
        static bool told;
        if (told) return;
        told = true;
        uint64_t id = 0;
        g_host->nativeId(g_host->ctx, text("PLAYER::PLAYER_PED_ID"), &id);
        vise::Call call{sizeof call};
        const int how = g_host->callNative(g_host->ctx, id, &call);
        char l[100];
        std::snprintf(l, sizeof l, "native %d %llX", how, static_cast<unsigned long long>(call.result[0]));
        say(l);
        const char json[] = "{\"b\":2}";
        g_host->emit(g_host->ctx, text("vise:hello"), {json, sizeof json - 1}, 0);
    }, nullptr, &h);
    host->addScript(host->ctx, [](void*) { g_host->wait(g_host->ctx, 30); say("fiber went on"); for (;;) g_host->wait(g_host->ctx, 0); }, nullptr, &h);
    host->addHud(host->ctx, [](void*, const vise::Pen* pen) { pen->rect(pen->ctx, 0, 0, pen->width / 2, pen->height / 2, 1, 0, 0, 1, 0); pen->text(pen->ctx, 1, 1, text("vise text"), 1, 1, 1, 1, 1, 0); }, nullptr, &h);
    host->listen(host->ctx, text("*"), [](void*, vise::Text name, vise::Text json) { say(("heard " + std::string(name.data, name.size) + " " + std::string(json.data, json.size)).c_str()); }, nullptr, &h);
    host->addKey(host->ctx, [](void*, uint32_t key, int32_t down, uint32_t with) { char l[60]; std::snprintf(l, sizeof l, "vise key %u %d %u", key, down, with); say(l); }, nullptr, &h);
    return vise::kOk;
}
extern "C" __declspec(dllexport) void vise_plugin_shutdown(const vise::Host*) { say("shut down"); }
#elif defined(ROLE_SHVI)
namespace {
const shvi::Host* g_host;
char g_anchor;
}
extern "C" __declspec(dllexport) int shvi_plugin_load(const shvi::Host* host) {
    if (host->size < sizeof *host || host->major != 1) return shvi::kOtherVersion;
    g_host = host;
    host->addScript(&g_anchor, [](void*) {
        g_host->nativeInit(0x5649000000000000ull | SHVI_HASH);
        char l[100];
        std::snprintf(l, sizeof l, "by name %llX hook %d", static_cast<unsigned long long>(g_host->nativeCall()[0]), g_host->gameHook(nullptr, nullptr, nullptr, nullptr));
        g_host->log(l);
        for (;;) g_host->wait(0);
    }, nullptr);
    host->addTick(&g_anchor, [](void*) { static int n; if (++n == 3) g_host->log("third tick"); }, nullptr);
    host->addKey([](uint32_t key, int down, void*) { char l[60]; std::snprintf(l, sizeof l, "shvi key %u %d", key, down); g_host->log(l); }, nullptr);
    return shvi::kOk;
}
extern "C" __declspec(dllexport) void shvi_plugin_unload() { g_host->log("unloaded"); }
#endif
