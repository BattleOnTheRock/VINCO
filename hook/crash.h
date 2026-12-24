// VINCO: what a fault and a place in the code are called, in the log and in the crash report. Header only; of the hook it needs gameBase()
// and gameSize(). Nothing here takes memory or a lock, because it also runs while the game crashes.
// The report itself (crash.cpp): keepCrashFilter(), setDoing(), doing() and lastCrash() stand in inner.h.
#pragma once
#include <windows.h>
#include <malloc.h>
#include <psapi.h>

#include <cstdint>
#include <cwchar>
#include <iterator>

#include "inner.h"
#include "log.h"

namespace vinco {

// "game+0x4504480", "user32.dll+0x1C2D0" or "0x7FF700001234 (no module)".
inline void placeInFile(const void* start, const void* address, PlainText& out) {  // `start`: where the file is mapped
    wchar_t file[512];
    const bool named = K32GetMappedFileNameW(GetCurrentProcess(), const_cast<void*>(start), file, static_cast<DWORD>(std::size(file))) != 0;
    const wchar_t* const cut = named ? wcsrchr(file, L'\\') : nullptr;
    out.add(!named ? L"?" : cut ? cut + 1 : file).add("+0x").hex(reinterpret_cast<uintptr_t>(address) - reinterpret_cast<uintptr_t>(start));
}
inline void placeOf(const void* address, PlainText& out) {
    const auto at = reinterpret_cast<uintptr_t>(address), base = reinterpret_cast<uintptr_t>(gameBase());
    if (base && at >= base && at - base < gameSize()) {
        out.add("game+0x").hex(at - base);
        return;
    }
    // Asked from the system and not from the loader: its lock may be held by the thread that crashed.
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery(address, &m, sizeof m) && m.State == MEM_COMMIT && m.Type == MEM_IMAGE) return placeInFile(m.AllocationBase, address, out);
    out.add("0x").hex(at).add(" (no module)");
}

inline const char* exceptionName(uint32_t code) {
    static constexpr struct { uint32_t code; const char* name; } kNames[] = {
        {0xC0000005, "access violation"},      {0xC00000FD, "stack overflow"},         {0xC000001D, "illegal instruction"},
        {0xC0000094, "division by zero"},      {0xC0000096, "privileged instruction"}, {0xE06D7363, "C++ exception"},
        {0xC0000409, "damaged stack or forced end"},
    };
    for (const auto& n : kNames)
        if (n.code == code) return n.name;
    return "unknown";
}

struct Fault {
    uint32_t code = 0;
    const void* at = nullptr;        // the instruction
    bool access = false;             // the two below are known
    uint64_t kind = 0, address = 0;  // kind: 0 read, 1 write, 8 run
};
inline Fault faultOf(const EXCEPTION_RECORD& record) {
    Fault f;
    f.code = record.ExceptionCode, f.at = record.ExceptionAddress;
    if (record.ExceptionCode == static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION) && record.NumberParameters >= 2)
        f.access = true, f.kind = record.ExceptionInformation[0], f.address = record.ExceptionInformation[1];
    return f;
}
inline int keepFault(const EXCEPTION_POINTERS* e, Fault* out) {  // for __except(...): notes it and goes into the block
    *out = faultOf(*e->ExceptionRecord);
    return EXCEPTION_EXECUTE_HANDLER;
}
inline void afterFault(const Fault& fault) {  // first thing in that block: a stack that ran out once must be able to say so again
    if (fault.code == static_cast<uint32_t>(EXCEPTION_STACK_OVERFLOW)) _resetstkoflw();
}
inline void tellFault(const Fault& fault, PlainText& out) {  // "0xC0000005 (access violation) at game+0x1234, reading address 0x650"
    out.add("0x").hex(fault.code, 8).add(" (").add(exceptionName(fault.code)).add(") at ");
    placeOf(fault.at, out);
    if (fault.access) out.add(fault.kind == 1 ? ", writing" : fault.kind == 8 ? ", running" : ", reading").add(" address 0x").hex(fault.address);
}

}  // namespace vinco
