// pagerender.exe <folder with ViceMenu.asi and its data files> <out folder>
// Loads the stand-in ViceHook.dll (tests/pagerender_hook.cpp), which loads the menu and renders every page.
#include <windows.h>

#include <cstdio>
#include <string>

extern "C" __declspec(dllimport) int vhRenderPages(const wchar_t* asiPath, const wchar_t* outDir);

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fwprintf(stderr, L"usage: pagerender <folder with ViceMenu.asi> <out folder>\n");
        return 1;
    }
    const std::wstring asi = std::wstring(argv[1]) + L"\\ViceMenu.asi";
    const int result = vhRenderPages(asi.c_str(), argv[2]);
    fwprintf(result == 0 ? stdout : stderr, L"pagerender: %ls (exit %d, see render.log)\n",
             result == 0 ? L"done" : L"failed", result);
    fflush(nullptr);
    ExitProcess(static_cast<UINT>(result));  // the menu's threads end with the process
}
