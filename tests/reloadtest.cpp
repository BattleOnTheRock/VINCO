// Offline check of plugin loading and hot reload, no game: loads testplugin.asi
// from a copy, checks the path it sees for itself, overwrites the original
// while it is loaded, reloads.
//   reloadtest.exe <testplugin.asi>
#include "../src/core.cpp"

namespace {
int g_failed;
void expect(bool ok, const char* what) {
    printf("%s %s\n", ok ? "pass" : "FAIL", what);
    if (!ok) g_failed++;
}
void dummyKeys(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL) {}
}  // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { fprintf(stderr, "usage: reloadtest <testplugin.asi>\n"); return 2; }
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    g_dir = std::wstring(tmp) + L"vh-reloadtest-mods";
    g_shadowRoot = std::wstring(tmp) + L"vh-reloadtest-copies";
    std::wstring original = g_dir + L"\\testplugin.asi";
    CreateDirectoryW(g_dir.c_str(), nullptr);
    expect(CopyFileW(argv[1], original.c_str(), FALSE) != 0, "plugin placed in the mods folder");
    expect(MH_Initialize() == MH_OK, "MinHook");
    hookModuleNames();
    expect(!g_shadowRoot.empty(), "GetModuleFileName hooked");
    sweepShadows();

    expect(loadPlugins() == 1, "one plugin loaded");
    HMODULE first = g_plugins.empty() ? nullptr : g_plugins[0].module;
    if (!first) return 1;
    wchar_t raw[MAX_PATH];
    g_modNameW(first, raw, MAX_PATH);
    expect(_wcsnicmp(raw, g_shadowRoot.c_str(), g_shadowRoot.size()) == 0, "loaded from a copy");

    auto pathW = reinterpret_cast<DWORD (*)(wchar_t*, DWORD)>(GetProcAddress(first, "pluginPathW"));
    auto pathA = reinterpret_cast<DWORD (*)(char*, DWORD)>(GetProcAddress(first, "pluginPathA"));
    wchar_t w[MAX_PATH];
    DWORD n = pathW(w, MAX_PATH);
    expect(n == original.size() && original == w, "the plugin sees its mods folder path (W)");
    char a[MAX_PATH], want[MAX_PATH];
    WideCharToMultiByte(CP_ACP, 0, original.c_str(), -1, want, MAX_PATH, nullptr, nullptr);
    n = pathA(a, MAX_PATH);
    expect(n == strlen(want) && strcmp(a, want) == 0, "the plugin sees its mods folder path (A)");
    SetLastError(0);
    n = pathW(w, 5);
    expect(n == 5 && wcslen(w) == 4 && GetLastError() == ERROR_INSUFFICIENT_BUFFER, "a short buffer truncates as Windows does");
    wchar_t exe[MAX_PATH];
    expect(GetModuleFileNameW(nullptr, exe, MAX_PATH) > 0 && wcsstr(exe, L"reloadtest"), "other modules are untouched");

    expect(CopyFileW(argv[1], original.c_str(), FALSE) != 0, "the original can be overwritten while loaded");
    const auto setUnloadMarker = reinterpret_cast<void (*)(const wchar_t*)>(
        GetProcAddress(first, "pluginSetUnloadMarker"));
    const std::wstring unloadMarker = g_dir + L"\\shutdown.marker";
    expect(setUnloadMarker != nullptr, "plugin exposes unload marker setter");
    if (setUnloadMarker) setUnloadMarker(unloadMarker.c_str());
    keyboardHandlerRegister(reinterpret_cast<KeyboardHandler>(GetProcAddress(first, "pluginPathW")));  // never called
    keyboardHandlerRegister(dummyKeys);
    reloadPlugins();
    expect(GetFileAttributesW(unloadMarker.c_str()) != INVALID_FILE_ATTRIBUTES,
           "plugin shutdown callback ran before FreeLibrary");
    DeleteFileW(unloadMarker.c_str());
    expect(g_plugins.size() == 1, "one plugin after the reload");
    HMODULE second = g_plugins.empty() ? nullptr : g_plugins[0].module;
    wchar_t raw2[MAX_PATH] = {};
    if (second) g_modNameW(second, raw2, MAX_PATH);
    expect(wcscmp(raw, raw2) != 0, "the reload loaded a fresh copy");
    expect(GetModuleHandleW(raw) == nullptr, "the old copy is unloaded");
    expect(g_keyboard.size() == 1 && g_keyboard[0] == dummyKeys, "the old plugin's keyboard handler is dropped");

    reloadPlugins();  // the earlier copy folder is free now
    for (auto& p : g_plugins) FreeLibrary(p.module);
    g_plugins.clear();
    sweepShadows();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_shadowRoot + L"\\*-*").c_str(), &fd);
    expect(h == INVALID_HANDLE_VALUE, "copies swept once unloaded");
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    // 0.8.2: a frozen script clock does not survive a reload; the hook register; the crash report
    g_timerFrozen = true;
    reloadPlugins();
    expect(!g_timerFrozen.load(), "a reload runs a frozen script clock again");
    for (auto& p : g_plugins) FreeLibrary(p.module);
    g_plugins.clear();
    noteHook("test hook", reinterpret_cast<void*>(&dummyKeys), true);
    noteHook("test off", nullptr, false);
    char hooks[2048] = {};
    const uint32_t need = getHookReport(hooks, sizeof(hooks));
    expect(need > 0 && strstr(hooks, "test hook\ton\treloadtest.exe+0x") && strstr(hooks, "test off\toff\t-"), "hook register lists name, state and place");
    setBreadcrumb("VEHICLE > Repair");
    const std::wstring crashFile = g_dir + L"\\crash-test.log";
    wcsncpy_s(g_crashPath, crashFile.c_str(), _TRUNCATE);
    EXCEPTION_RECORD rec{};
    rec.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    rec.ExceptionAddress = reinterpret_cast<void*>(&dummyKeys);
    rec.NumberParameters = 2;
    rec.ExceptionInformation[0] = 1;
    rec.ExceptionInformation[1] = 0x10;
    CONTEXT ctx{};
    RtlCaptureContext(&ctx);
    EXCEPTION_POINTERS ep{&rec, &ctx};
    g_inNative = 0x562E51A9867EED7Dull;  // SET_VEHICLE_FIXED
    indexTable();
    writeCrash(&ep);
    g_inNative = 0;
    FILE* cf = _wfopen(crashFile.c_str(), L"rb");
    std::string crash(8192, '\0');
    crash.resize(cf ? fread(crash.data(), 1, crash.size(), cf) : 0);
    if (cf) fclose(cf);
    expect(crash.find("Exception: 0xC0000005 (access violation) at reloadtest.exe+0x") != std::string::npos &&
               crash.find("Access: writing address 0x10") != std::string::npos &&
               crash.find("Native running: 0x562E51A9867EED7D SET_VEHICLE_FIXED") != std::string::npos &&
               crash.find("Last action (breadcrumb): VEHICLE > Repair") != std::string::npos &&
               crash.find("Stack (code addresses") != std::string::npos,
           "crash report: error, place, native, last action, stack");
    DeleteFileW(crashFile.c_str());
    DeleteFileW(original.c_str());
    RemoveDirectoryW(g_dir.c_str());
    RemoveDirectoryW(g_shadowRoot.c_str());
    printf(g_failed ? "FAIL (%d)\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
