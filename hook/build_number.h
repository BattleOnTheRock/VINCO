#pragma once
// The number of this build, read from the head of the file it stands in. The linker (/Brepro) makes it from the content: the same source gives the
// same number, and no time of building is kept.
#include <windows.h>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace vhbuild {
inline unsigned long number() {
    const auto* const base = reinterpret_cast<const unsigned char*>(&__ImageBase);
    return reinterpret_cast<const IMAGE_NT_HEADERS*>(base + __ImageBase.e_lfanew)->FileHeader.TimeDateStamp;
}
}  // namespace vhbuild
