// See foreign_files.h. The reader of program files trusts nothing in them: every place is checked before it is read, every list has an end.
// old names on purpose, whole file: it names the loaders those mods were made for
#include "../foreign_files.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstring>

#include "../foreign_served.h"

#pragma comment(lib, "bcrypt.lib")

namespace vhforeign {
namespace {

// ---- texts ------------------------------------------------------------------------------------------------------------------
std::string utf8(const std::wstring& w) {
    const int need = w.empty() ? 0 : WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(need, 0)), '\0');
    if (need > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), need, nullptr, nullptr);
    return out;
}
std::string small(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}
bool endsWith(const std::string& s, const char* end) {
    const size_t n = std::strlen(end);
    return s.size() >= n && !s.compare(s.size() - n, n, end);
}
bool startsWith(const std::string& s, const char* begin) { return !s.compare(0, std::strlen(begin), begin); }
template <size_t N> bool oneOf(const std::string& s, const char* const (&list)[N]) {
    return std::any_of(std::begin(list), std::end(list), [&](const char* one) { return s == one; });
}
std::string endingOf(const std::string& lowName) {
    const size_t dot = lowName.find_last_of('.');
    return dot == std::string::npos || !dot ? "" : lowName.substr(dot);
}
std::string withoutEnding(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos || !dot ? name : name.substr(0, dot);
}

// ---- the program file ---------------------------------------------------------------------------------------------------------
struct Program {
    enum End { good, notOne, damaged, other } end = notOne;
    uint16_t machine = 0;
    bool dotNet = false, dll = false;
    struct Import { std::string dll, name; };  // dll in small letters; name "#7" for a number, "" once for the DLL itself
    std::vector<Import> imports;
    std::vector<std::string> exports;
    bool gives(const char* name) const { return std::find(exports.begin(), exports.end(), name) != exports.end(); }
    bool needs(const char* lowDll) const { return std::any_of(imports.begin(), imports.end(), [&](const Import& i) { return i.dll == lowDll; }); }
    bool calls(const char* name) const { return std::any_of(imports.begin(), imports.end(), [&](const Import& i) { return i.name == name; }); }
};

class Reader {
public:
    Reader(const uint8_t* file, size_t size) : file_(file), size_(size) {}
    void read(Program& out) {
        IMAGE_DOS_HEADER dos;
        if (!at(0, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE) return;
        out.end = Program::damaged;
        if (dos.e_lfanew <= 0) return;
        const size_t head = static_cast<size_t>(dos.e_lfanew);
        DWORD mark;
        IMAGE_FILE_HEADER file;
        WORD magic;
        if (!at(head, mark) || mark != IMAGE_NT_SIGNATURE || !at(head + 4, file) || !at(head + 4 + sizeof file, magic)) return;
        out.machine = file.Machine, out.dll = (file.Characteristics & IMAGE_FILE_DLL) != 0;
        if (file.Machine != IMAGE_FILE_MACHINE_AMD64 || magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
            out.end = Program::other;
            IMAGE_OPTIONAL_HEADER32 small32;
            if (magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC && at(head + 4 + sizeof file, small32))
                out.dotNet = small32.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR && small32.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress;
            return;
        }
        IMAGE_OPTIONAL_HEADER64 o;
        if (file.SizeOfOptionalHeader < sizeof o || !at(head + 4 + sizeof file, o) || o.NumberOfRvaAndSizes != IMAGE_NUMBEROF_DIRECTORY_ENTRIES) return;
        sections_ = head + 4 + sizeof file + file.SizeOfOptionalHeader, sectionCount_ = file.NumberOfSections, headers_ = o.SizeOfHeaders, base_ = o.ImageBase;
        if (!sectionCount_ || sectionCount_ > 96) return;
        out.dotNet = o.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress != 0;
        // The end of the last section has to be there: of a download that was cut off the tables in front can be whole.
        for (size_t i = 0; i < sectionCount_; ++i) {
            IMAGE_SECTION_HEADER s;
            if (!at(sections_ + i * sizeof s, s) || (s.SizeOfRawData && static_cast<uint64_t>(s.PointerToRawData) + s.SizeOfRawData > size_)) return;
        }
        if (exports(o.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress, out) && imports(o.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress, out) &&
            lateImports(o.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress, out))
            out.end = Program::good;
    }

private:
    static constexpr size_t kNames = 8192, kLongest = 4096, kSteps = 100000;
    template <class T> bool at(size_t offset, T& to) const {
        if (offset > size_ || size_ - offset < sizeof(T)) return false;
        std::memcpy(&to, file_ + offset, sizeof(T));
        return true;
    }
    bool place(uint64_t address, size_t& offset) const {
        if (address < headers_) return offset = static_cast<size_t>(address), offset < size_;
        for (size_t i = 0; i < sectionCount_; ++i) {
            IMAGE_SECTION_HEADER s;
            if (!at(sections_ + i * sizeof s, s)) return false;
            if (address < s.VirtualAddress || address - s.VirtualAddress >= s.SizeOfRawData) continue;
            const uint64_t there = s.PointerToRawData + (address - s.VirtualAddress);
            return offset = static_cast<size_t>(there), there < size_;
        }
        return false;
    }
    template <class T> bool atAddress(uint64_t address, T& to) const {
        size_t offset;
        return place(address, offset) && at(offset, to);
    }
    bool textAt(uint64_t address, std::string& to) const {
        size_t offset;
        if (!place(address, offset)) return false;
        const char* const text = reinterpret_cast<const char*>(file_ + offset);
        const size_t most = std::min(size_ - offset, kLongest), length = strnlen(text, most);
        return length < most && (to.assign(text, length), true);
    }
    bool step() { return ++steps_ <= kSteps; }
    bool room() { return ++names_ <= kNames; }

    bool exports(uint64_t list, Program& out) {
        if (!list) return true;
        IMAGE_EXPORT_DIRECTORY head;
        if (!atAddress(list, head)) return false;
        for (uint32_t i = 0; i < head.NumberOfNames; ++i) {
            uint32_t name;
            std::string text;
            if (!room() || !atAddress(static_cast<uint64_t>(head.AddressOfNames) + 4ull * i, name) || !textAt(name, text)) return false;
            out.exports.push_back(std::move(text));
        }
        return true;
    }
    bool names(const std::string& dll, uint64_t cell, Program& out) {
        out.imports.push_back({dll, {}});
        for (;; cell += 8) {
            uint64_t name;
            if (!step() || !atAddress(cell, name)) return false;
            if (!name) return true;
            std::string text;
            if (IMAGE_SNAP_BY_ORDINAL64(name)) text = "#" + std::to_string(IMAGE_ORDINAL64(name));
            else if (name > UINT32_MAX || !textAt(name + 2, text)) return false;  // two bytes of a hint stand in front
            if (!room()) return false;
            out.imports.push_back({dll, std::move(text)});
        }
    }
    bool imports(uint64_t list, Program& out) {
        if (!list) return true;
        for (;; list += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
            IMAGE_IMPORT_DESCRIPTOR d;
            if (!step() || !atAddress(list, d)) return false;
            if (!d.Name && !d.FirstThunk) return true;
            std::string dll;
            if (!textAt(d.Name, dll) || !names(small(dll), d.OriginalFirstThunk ? d.OriginalFirstThunk : d.FirstThunk, out)) return false;
        }
    }
    bool lateImports(uint64_t list, Program& out) {  // those that are looked up at the first call
        if (!list) return true;
        for (;; list += sizeof(IMAGE_DELAYLOAD_DESCRIPTOR)) {
            IMAGE_DELAYLOAD_DESCRIPTOR d;
            if (!step() || !atAddress(list, d)) return false;
            if (!d.DllNameRVA) return true;
            if (!d.Attributes.RvaBased) return true;  // an old kind with addresses of memory: nothing to learn from it
            std::string dll;
            if (!textAt(d.DllNameRVA, dll) || !names(small(dll), d.ImportNameTableRVA, out)) return false;
        }
    }

    const uint8_t* const file_;
    const size_t size_;
    uint64_t base_ = 0;
    size_t sections_ = 0, sectionCount_ = 0, headers_ = 0, steps_ = 0, names_ = 0;
};

Program programIn(const uint8_t* bytes, size_t size) {
    Program p;
    Reader(bytes, size).read(p);
    return p;
}
bool holds(const uint8_t* bytes, size_t size, const char* word) {
    const size_t n = std::strlen(word), most = std::min<size_t>(size, 8u << 20);
    return most >= n && std::search(bytes, bytes + most, word, word + n) != bytes + most;
}

// Names in an import table that say: code of this file may still be needed after its end, by a thread, a window or Windows itself.
// VirtualProtect is no sign: the runtime of the compiler asks for it in nearly every DLL.
bool mayLiveOn(const Program& p) {
    static const char* const names[] = {
        "CreateThread", "CreateRemoteThread", "CreateRemoteThreadEx", "_beginthread", "_beginthreadex", "_Thrd_start", "_Thrd_create", "_Thrd_detach", "QueueUserWorkItem",
        "CreateThreadpoolWork", "CreateThreadpoolTimer", "CreateThreadpoolWait", "TrySubmitThreadpoolCallback", "CreateTimerQueueTimer", "RegisterWaitForSingleObject",
        "SetWindowsHookExA", "SetWindowsHookExW", "SetWindowLongPtrA", "SetWindowLongPtrW", "SetWindowLongA", "SetWindowLongW", "SetWindowSubclass", "RegisterClassA", "RegisterClassW",
        "RegisterClassExA", "RegisterClassExW", "AddVectoredExceptionHandler", "SetTimer", "SetWinEventHook", "RtlAddVectoredExceptionHandler",
        "WriteProcessMemory", "NtProtectVirtualMemory", "NtCreateThreadEx", "RtlCreateUserThread"};
    return std::any_of(std::begin(names), std::end(names), [&](const char* one) { return p.calls(one); });
}

bool isGta5Dll(const std::string& dll) {
    return dll == "scripthookv.dll" || startsWith(dll, "scripthookvdotnet") || startsWith(dll, "ragepluginhook") || dll == "openiv.asi" || dll == "gta5.exe" || dll == "gta5_enhanced.exe";
}

Found judge(const Program& p, const uint8_t* bytes, size_t size, const std::string& name) {
    Found f;
    f.name = withoutEnding(name), f.size = size;
    const std::string low = small(name);
    const auto is = [&](Maker maker, std::string note) { return f.maker = maker, f.note = std::move(note), f; };
    if (p.end == Program::notOne) return is(Maker::broken, "no program file: it does not begin like one");
    if (p.end == Program::damaged) return is(Maker::broken, "a program file that is damaged or cut off");
    if (p.dotNet && holds(bytes, size, "ScriptHookVDotNet")) return is(Maker::gta5, "a .NET script for ScriptHookVDotNet");
    if (p.dotNet) return is(Maker::otherSystem, "a .NET file");
    if (p.end == Program::other) return is(Maker::otherSystem, p.machine == IMAGE_FILE_MACHINE_I386 ? "32 bit" : "for another processor");
    if (low == "vincohook.dll") return is(Maker::otherLoader, "our own hook");

    // A loader first: some of them give the entry points of others as well.
    if (low == "vicehook.dll" || (p.gives("scriptRegister") && p.gives("nativeInit"))) return is(Maker::otherLoader, "another hook");
    if (low == "scripthookv.dll" || low == "openiv.asi" || startsWith(low, "scripthookvdotnet")) return is(Maker::gta5, "a loader for GTA V");
    for (const Program::Import& i : p.imports)
        if (isGta5Dll(i.dll)) return is(Maker::gta5, "imports " + i.dll);
    if (p.gives("vincoStart")) return is(Maker::vinco, "exports vincoStart");

    const auto native = [&](Maker maker, const char* note) {
        f.canUnload = !mayLiveOn(p);
        return is(maker, note);
    };
    if (p.gives("kerosene_addon_init")) return is(Maker::addon, "exports kerosene_addon_init");
    if (p.needs("vicehook.dll")) {
        for (const Program::Import& i : p.imports)
            if (i.dll == "vicehook.dll" && !i.name.empty() && !serves(i.name.c_str()) && std::find(f.missing.begin(), f.missing.end(), i.name) == f.missing.end()) f.missing.push_back(i.name);
        return native(Maker::vicehook, "imports ViceHook.dll");
    }
    if (p.gives("vise_plugin_init")) return native(Maker::vise, "exports vise_plugin_init");
    if (p.gives("shvi_plugin_load")) return native(Maker::scripthook, "exports shvi_plugin_load");
    for (const Program::Import& i : p.imports)
        if (startsWith(i.dll, "scripthook")) return f.missing.push_back(i.dll), is(Maker::unknown, "imports " + i.dll);
    static const char* const proxies[] = {"dinput8.dll", "dxgi.dll", "d3d12.dll", "d3d11.dll", "version.dll", "winmm.dll", "xinput1_4.dll", "xinput1_3.dll", "wininet.dll", "vicerpf_mods.dll"};
    if (oneOf(low, proxies)) return is(Maker::otherLoader, "a loader by its name");
    return is(Maker::unknown, "no mark of a loader we know");
}

// The mapped file is only looked at in here: one on a drive that goes away faults while it is read.
struct Look { const uint8_t* bytes; size_t size; const std::string* name; Found* out; };
void lookPlain(const Look& l) { *l.out = judge(programIn(l.bytes, l.size), l.bytes, l.size, *l.name); }
bool lookGuarded(const Look& l) {
    __try {
        lookPlain(l);
        return true;
    } __except (GetExceptionCode() == static_cast<DWORD>(EXCEPTION_IN_PAGE_ERROR) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

struct Handle {
    HANDLE h;
    explicit Handle(HANDLE handle) : h(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
    ~Handle() { if (h) CloseHandle(h); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

Found unreadable(const std::string& name, const char* why) {
    Found f;
    f.name = withoutEnding(name), f.maker = Maker::broken, f.note = why;
    return f;
}

// ---- scripts -------------------------------------------------------------------------------------------------------------------
bool identifier(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
// "vise." as a word of its own, not in a comment line.
bool speaks(const std::string& text, const char* word) {
    const size_t n = std::strlen(word);
    for (size_t from = 0, at; (at = text.find(word, from)) != std::string::npos;) {
        from = at + n;
        if (at && (identifier(text[at - 1]) || text[at - 1] == '.')) continue;
        const size_t line = text.find_last_of('\n', at) + 1, first = text.find_first_not_of(" \t", line);  // npos + 1 is 0: the first line
        if (first == std::string::npos || text.compare(first, 2, "--")) return true;
        from = text.find('\n', at);  // the whole line at once: a long one is looked at from its begin each time
        if (from == std::string::npos) break;
    }
    return false;
}

}  // namespace

Found lookAtProgram(const uint8_t* bytes, size_t size, const std::string& name) { return judge(programIn(bytes, size), bytes, size, name); }

Found lookAtScript(const std::string& text, const std::string& name) {
    Found f;
    f.name = withoutEnding(name), f.size = text.size();
    const auto is = [&](Maker maker, const char* note) { return f.maker = maker, f.note = note, f; };
    if (startsWith(text, "\x1bLua") || text.find('\0') != std::string::npos) return is(Maker::broken, "a script that is translated already, not its source");
    const bool luau = endsWith(small(name), ".luau");
    if (luau || speaks(text, "vise.") || speaks(text, "vise:")) return is(Maker::viseScript, luau ? "a Luau script" : "a Lua script that uses vise");
    if (speaks(text, "GTAVInterface") || speaks(text, "GTA.") || speaks(text, "import(\"GTA")) return is(Maker::gta5, "a script for GTA V");
    return is(Maker::luaScript, speaks(text, "vh.") ? "a single Lua file that uses vh" : "a single Lua file");
}

Found lookAtFile(const std::wstring& path, const std::string& name, const Limits& limits) {
    const Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    LARGE_INTEGER size = {};
    if (!file.h || !GetFileSizeEx(file.h, &size)) return unreadable(name, "it cannot be read now");
    const std::string ending = endingOf(small(name));
    Found out;
    if (ending == ".lua" || ending == ".luau") {
        if (static_cast<uint64_t>(size.QuadPart) > limits.script) return unreadable(name, "a script of more than one megabyte");
        std::string text(static_cast<size_t>(size.QuadPart), '\0');
        DWORD got = 0;
        if (!text.empty() && (!ReadFile(file.h, text.data(), static_cast<DWORD>(text.size()), &got, nullptr) || got != text.size())) return unreadable(name, "it cannot be read now");
        out = lookAtScript(text, name);
    } else {
        if (!size.QuadPart) return unreadable(name, "an empty file");
        if (static_cast<uint64_t>(size.QuadPart) > limits.largestProgram) return unreadable(name, "too large for a plugin");
        const Handle mapped(CreateFileMappingW(file.h, nullptr, PAGE_READONLY, 0, 0, nullptr));
        const void* const view = mapped.h ? MapViewOfFile(mapped.h, FILE_MAP_READ, 0, 0, 0) : nullptr;
        if (!view) return unreadable(name, "it cannot be read now");
        const bool whole = lookGuarded({static_cast<const uint8_t*>(view), static_cast<size_t>(size.QuadPart), &name, &out});
        UnmapViewOfFile(view);
        if (!whole) return unreadable(name, "its drive went away while it was read");
    }
    out.file = path, out.size = static_cast<uint64_t>(size.QuadPart);
    return out;
}

// ---- the folders -----------------------------------------------------------------------------------------------------------------
namespace {

struct Walk {
    const std::wstring root;  // the mods folder, without a backslash at its end
    const Limits& limits;
    Survey& out;

    struct Entry { std::wstring name; bool folder; };
    std::vector<Entry> in(const std::wstring& folder) {
        std::vector<Entry> all;
        WIN32_FIND_DATAW e;
        const HANDLE search = FindFirstFileExW((folder + L"\\*").c_str(), FindExInfoBasic, &e, FindExSearchNameMatch, nullptr, 0);
        if (search == INVALID_HANDLE_VALUE) return all;
        do {
            if (!wcscmp(e.cFileName, L".") || !wcscmp(e.cFileName, L"..")) continue;
            if (++out.looked > limits.entries) { out.cutOff = true; break; }
            // A folder that is only a link somewhere else may lead in a circle, or out of the mods folder.
            const bool folderHere = (e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (folderHere && (e.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
            all.push_back({e.cFileName, folderHere});
        } while (FindNextFileW(search, &e));
        FindClose(search);
        std::sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) { return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
        return all;
    }
    std::string idOf(const std::wstring& path) const {
        const bool inside = path.size() > root.size() && !path.compare(0, root.size(), root);
        std::string id = small(utf8(inside ? path.substr(root.size() + 1) : L"../" + path.substr(path.find_last_of(L'\\') + 1)));
        std::replace(id.begin(), id.end(), '\\', '/');
        return id;
    }
    void add(Found f, const std::wstring& path) {
        if (out.found.size() >= static_cast<size_t>(limits.rows)) return void(out.cutOff = true);
        f.file = path, f.id = idOf(path);
        out.found.push_back(std::move(f));
    }

    // One file of a folder where mods lie. scripts: single scripts count here.
    void file(const std::wstring& path, const std::wstring& wide, bool scripts) {
        std::string name = utf8(wide), low = small(name);
        bool off = false;
        for (const char* end : {".off", ".disabled"})
            if (endsWith(low, end)) name.resize(name.size() - std::strlen(end)), low = small(name), off = true;
        const std::string ending = endingOf(low);
        static const char* const programs[] = {".asi", ".dll"};
        static const char* const gta5Files[] = {".oiv", ".cs", ".vb", ".ymt", ".gfx", ".gxt2"};
        static const char* const packs[] = {".zip", ".rar", ".7z"};
        static const char* const pieces[] = {".rpf", ".ytd", ".yft", ".ydr", ".ydd", ".ybn", ".ymap", ".ytyp", ".ycd", ".awc", ".rel"};
        Found f;
        if (oneOf(ending, programs) || ((ending == ".lua" || ending == ".luau") && scripts)) {
            f = lookAtFile(path, name, limits);
            if (f.maker == Maker::otherLoader && f.note == "our own hook") return;
            if (f.maker == Maker::unknown && ending == ".dll" && f.missing.empty()) f.note = "a DLL that some plugin may need";
        } else if (oneOf(ending, packs)) {
            f.name = name, f.maker = Maker::packed, f.note = "an archive";
        } else if (oneOf(ending, gta5Files)) {
            f.name = name, f.maker = Maker::gta5, f.note = "a file for GTA V by its ending";
        } else if (oneOf(ending, pieces)) {
            f.name = name, f.maker = isOldPiece(path) ? Maker::gta5 : Maker::gameFiles, f.note = f.maker == Maker::gta5 ? "a game file in the format of GTA V" : "a game file";
        } else {
            return;
        }
        f.offByName = off;
        add(std::move(f), path);
    }
    // GTA V marks its archives RPF7 and its resources RSC7; the number stands in the lowest byte.
    static bool isOldPiece(const std::wstring& path) {
        const Handle file(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
        char head[4] = {};
        DWORD got = 0;
        if (!file.h || !ReadFile(file.h, head, 4, &got, nullptr) || got != 4) return false;
        return !std::memcmp(head, "7FPR", 4) || !std::memcmp(head, "RPF7", 4) || !std::memcmp(head, "RSC7", 4) || !std::memcmp(head, "7CSR", 4);
    }
    int count(const std::wstring& folder, int depth) {
        int files = 0;
        for (const Entry& e : in(folder)) files += !e.folder ? 1 : depth > 0 ? count(folder + L"\\" + e.name, depth - 1) : 0;
        return files;
    }
    void gameFolders(const std::wstring& folder) {  // each folder in it is one mod, and so is each file
        for (const Entry& e : in(folder)) {
            const std::wstring path = folder + L"\\" + e.name;
            Found f;
            f.name = utf8(e.name), f.maker = Maker::gameFiles, f.note = "game files of a mod";
            if (e.folder && !(f.files = count(path, 6))) continue;
            add(std::move(f), path);
        }
    }
    void plugins(const std::wstring& folder, int depth) {
        for (const Entry& e : in(folder)) {
            const std::wstring path = folder + L"\\" + e.name;
            if (!e.folder) file(path, e.name, false);
            else if (depth > 0) plugins(path, depth - 1);
        }
    }
};

bool isFolder(const std::wstring& path) {
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT);
}

}  // namespace

Survey lookThrough(const std::wstring& modsFolder, const Limits& limits) {
    Survey out;
    std::wstring root = modsFolder;
    while (!root.empty() && (root.back() == L'\\' || root.back() == L'/')) root.pop_back();
    const DWORD there = GetFileAttributesW(root.c_str());  // the mods folder itself may be a link: the player has made it
    if (there == INVALID_FILE_ATTRIBUTES || !(there & FILE_ATTRIBUTE_DIRECTORY)) return out;
    Walk walk{root, limits, out};
    for (const Walk::Entry& e : walk.in(root)) {
        const std::wstring path = root + L"\\" + e.name;
        const std::string low = small(utf8(e.name));
        if (!e.folder) {
            walk.file(path, e.name, true);
        } else if (low == "scripts") {
            for (const Walk::Entry& s : walk.in(path))
                if (!s.folder) walk.file(path + L"\\" + s.name, s.name, true);  // a folder with a main.lua is a mod of ours or like ours: the host has it
        } else if (low == "plugins" || low == "addons" || low == "asi") {
            walk.plugins(path, 1);
        } else if (low == "kerosene" || low == "riptide" || low == "vise") {
            for (const wchar_t* sub : {L"\\addons", L"\\plugins"})
                if (isFolder(path + sub)) walk.plugins(path + sub, 1);
        } else if (low == "rpf" || low == "loose" || low == "stream") {
            walk.gameFolders(path);
        } else if (low != "vinco" && GetFileAttributesW((path + L"\\vicerpf-mod.json").c_str()) != INVALID_FILE_ATTRIBUTES) {
            Found f;
            f.name = utf8(e.name), f.maker = Maker::gameFiles, f.note = "game files of a mod", f.files = walk.count(path, 6);
            walk.add(std::move(f), path);
        }
    }
    // Plugins of a script hook often lie beside the game's program and not in a folder of their own.
    const size_t cut = root.find_last_of(L'\\');
    if (cut != std::wstring::npos && cut > 2) {
        const std::wstring above = root.substr(0, cut);
        WIN32_FIND_DATAW e;
        const HANDLE search = FindFirstFileExW((above + L"\\*.asi").c_str(), FindExInfoBasic, &e, FindExSearchNameMatch, nullptr, 0);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if (++out.looked > limits.entries) { out.cutOff = true; break; }
                if (!(e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) walk.file(above + L"\\" + e.cFileName, e.cFileName, false);
            } while (FindNextFileW(search, &e));
            FindClose(search);
        }
    }
    std::stable_sort(out.found.begin(), out.found.end(), [](const Found& a, const Found& b) { return a.id < b.id; });
    return out;
}

std::string sumOfFile(const std::wstring& path, void** keep) {
    if (keep) *keep = nullptr;
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return "";
    std::string out;
    BCRYPT_ALG_HANDLE how = nullptr;
    BCRYPT_HASH_HANDLE sum = nullptr;
    if (BCryptOpenAlgorithmProvider(&how, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(how, &sum, nullptr, 0, nullptr, 0, 0) >= 0) {
        std::vector<uint8_t> part(256 * 1024);
        DWORD got = 0;
        bool good = true;
        while ((good = ReadFile(file, part.data(), static_cast<DWORD>(part.size()), &got, nullptr) != 0) && got)
            if (BCryptHashData(sum, part.data(), got, 0) < 0) { good = false; break; }
        uint8_t end[32];
        if (good && BCryptFinishHash(sum, end, sizeof end, 0) >= 0)
            for (const uint8_t b : end) out += "0123456789abcdef"[b >> 4], out += "0123456789abcdef"[b & 15];
    }
    if (sum) BCryptDestroyHash(sum);
    if (how) BCryptCloseAlgorithmProvider(how, 0);
    if (keep && !out.empty()) *keep = file;
    else CloseHandle(file);
    return out;
}

const char* wordFor(Maker maker) {
    switch (maker) {
    case Maker::vinco: return "Plugin for VINCØ in the wrong folder";
    case Maker::vicehook: return "Plugin for ViceHook";
    case Maker::vise: return "Plugin for VISE";
    case Maker::scripthook: return "Plugin for ScriptHook VI";
    case Maker::addon: return "Addon of another menu";
    case Maker::viseScript: return "Script for VISE";
    case Maker::luaScript: return "Single Lua script";
    case Maker::gameFiles: return "Game files";
    case Maker::gta5: return "Made for GTA V";
    case Maker::otherLoader: return "Another loader or menu";
    case Maker::otherSystem: return "Program of another kind";
    case Maker::packed: return "Packed archive";
    case Maker::broken: return "Damaged file";
    default: return "Not recognised";
    }
}

}  // namespace vhforeign
