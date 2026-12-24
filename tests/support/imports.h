// Makes ONE loaded module call `target` where it imported `function` from `dll` (header only).
// Only that module's import table changes, never the function itself, so the rest of the process is not touched.
// The name of the DLL is compared without case, the function exactly; imports by number are left alone.
// `before` gets what stood there: a second call with it puts everything back. False: the module does not import it.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>

namespace vtest {

inline bool redirectImport(HMODULE module, const char* dll, const char* function, void* target, void** before) {
    if (!module || !dll || !function) return false;
    uint8_t* const base = reinterpret_cast<uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || !dir.Size) return false;
    bool found = false;
    for (const auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(base + d->Name), dll) != 0) continue;
        if (!d->OriginalFirstThunk) continue;  // no names left to compare
        const auto* name = reinterpret_cast<const IMAGE_THUNK_DATA64*>(base + d->OriginalFirstThunk);
        auto* slot = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + d->FirstThunk);
        for (; name->u1.AddressOfData; ++name, ++slot) {
            if (IMAGE_SNAP_BY_ORDINAL64(name->u1.Ordinal)) continue;
            const auto* by = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + name->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(by->Name), function) != 0) continue;
            DWORD old = 0;
            if (!VirtualProtect(slot, sizeof *slot, PAGE_READWRITE, &old)) return found;
            if (before && !found) *before = reinterpret_cast<void*>(slot->u1.Function);
            slot->u1.Function = reinterpret_cast<ULONGLONG>(target);
            DWORD now = 0;
            VirtualProtect(slot, sizeof *slot, old, &now);
            found = true;
        }
    }
    return found;
}

}  // namespace vtest
