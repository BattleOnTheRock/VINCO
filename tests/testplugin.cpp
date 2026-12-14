// A stand-in plugin for reloadtest: reports the path Windows gives it for itself
// and writes a marker when ViceHook invokes the registered unload callback.
#include <windows.h>
#include <cwchar>

static HMODULE g_self;
static wchar_t g_unloadMarker[MAX_PATH];

using SetUnloadCallback = void (*)(HMODULE, void (*)());

static void shutdownCallback() {
    if (!g_unloadMarker[0]) return;
    HANDLE file = CreateFileW(g_unloadMarker, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    static const char message[] = "shutdown callback called";
    DWORD written = 0;
    WriteFile(file, message, static_cast<DWORD>(sizeof(message) - 1), &written, nullptr);
    CloseHandle(file);
}

extern "C" __declspec(dllexport) DWORD pluginPathW(wchar_t* buf, DWORD n) {
    return GetModuleFileNameW(g_self, buf, n);
}
extern "C" __declspec(dllexport) DWORD pluginPathA(char* buf, DWORD n) {
    return GetModuleFileNameA(g_self, buf, n);
}
extern "C" __declspec(dllexport) void pluginSetUnloadMarker(const wchar_t* path) {
    if (!path) { g_unloadMarker[0] = L'\0'; return; }
    lstrcpynW(g_unloadMarker, path, MAX_PATH);
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        HMODULE host = GetModuleHandleW(L"ViceHook.dll");
        if (!host) host = GetModuleHandleW(nullptr); // reloadtest builds the loader into its EXE
        auto setter = host ? reinterpret_cast<SetUnloadCallback>(
            GetProcAddress(host, "scriptSetUnloadCallback")) : nullptr;
        if (setter) setter(module, shutdownCallback);
    }
    return TRUE;
}
