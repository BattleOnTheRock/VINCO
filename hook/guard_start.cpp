// The guard at the start. Old names on purpose: this file has to know what our versions before 1.0 were called.
//
// The layer loads every DLL of the mods folder. Our old hook lies there under its old name when somebody copied 1.0 over an old version, and
// two hooks of ours, or ours and somebody else's, cannot share a game.
#include "guard_start.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <new>

#include "inner.h"
#include "layers_known.h"
#include "log.h"

namespace vinco {

// ---- the names in a DLL file ------------------------------------------------------------------------------------------------
namespace {
constexpr size_t kMostNames = 4096, kLongestName = 4096;
constexpr size_t kMostSteps = 65536;  // looked at in all lists together: a damaged file could lead in circles

bool sameText(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }

class Reader {
public:
    Reader(const uint8_t* file, size_t size) : file_(file), size_(size) {}

    bool read(DllNames& out) {
        IMAGE_DOS_HEADER dos;
        IMAGE_NT_HEADERS64 nt;
        if (!at(0, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew <= 0 || !at(static_cast<size_t>(dos.e_lfanew), nt)) return false;
        if (nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt.FileHeader.SizeOfOptionalHeader < sizeof nt.OptionalHeader || nt.OptionalHeader.NumberOfRvaAndSizes != IMAGE_NUMBEROF_DIRECTORY_ENTRIES)
            return false;
        sections_ = static_cast<size_t>(dos.e_lfanew) + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt.FileHeader.SizeOfOptionalHeader;
        sectionCount_ = nt.FileHeader.NumberOfSections;
        headers_ = nt.OptionalHeader.SizeOfHeaders;
        if (!sectionCount_ || sectionCount_ > 96) return false;
        const IMAGE_DATA_DIRECTORY* const lists = nt.OptionalHeader.DataDirectory;
        return exports(lists[IMAGE_DIRECTORY_ENTRY_EXPORT], out) && imports(lists[IMAGE_DIRECTORY_ENTRY_IMPORT], out);
    }

private:
    template <class T>
    bool at(size_t offset, T& to) const {
        if (offset > size_ || size_ - offset < sizeof(T)) return false;
        std::memcpy(&to, file_ + offset, sizeof(T));
        return true;
    }
    // Where an address of the loaded image lies in the file.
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
    template <class T>
    bool atAddress(uint64_t address, T& to) const {
        size_t offset;
        return place(address, offset) && at(offset, to);
    }
    bool textAt(uint64_t address, std::string& to) const {
        size_t offset;
        if (!place(address, offset)) return false;
        const char* const text = reinterpret_cast<const char*>(file_ + offset);
        const size_t most = std::min(size_ - offset, kLongestName), length = strnlen(text, most);
        return length < most && (to.assign(text, length), true);
    }
    bool step() { return ++steps_ <= kMostSteps; }
    bool room() { return ++names_ <= kMostNames; }

    bool exports(const IMAGE_DATA_DIRECTORY& list, DllNames& out) {
        if (!list.VirtualAddress) return true;
        IMAGE_EXPORT_DIRECTORY head;
        if (!atAddress(list.VirtualAddress, head) || head.NumberOfNames > kMostNames) return false;
        for (uint32_t i = 0; i < head.NumberOfNames; ++i) {
            uint32_t name;
            std::string text;
            if (!room() || !atAddress(static_cast<uint64_t>(head.AddressOfNames) + 4ull * i, name) || !textAt(name, text)) return false;
            out.exports.push_back(std::move(text));
        }
        return true;
    }
    bool imports(const IMAGE_DATA_DIRECTORY& list, DllNames& out) {
        if (!list.VirtualAddress) return true;
        for (uint64_t entry = list.VirtualAddress;; entry += sizeof(IMAGE_IMPORT_DESCRIPTOR)) {
            IMAGE_IMPORT_DESCRIPTOR d;
            if (!step() || !atAddress(entry, d)) return false;
            if (!d.Name && !d.FirstThunk) return true;
            std::string dll;
            if (!room() || !textAt(d.Name, dll)) return false;
            out.imports.push_back({dll, {}});
            for (uint64_t cell = d.OriginalFirstThunk ? d.OriginalFirstThunk : d.FirstThunk;; cell += 8) {
                uint64_t name;
                if (!step() || !atAddress(cell, name)) return false;
                if (!name) break;
                if (IMAGE_SNAP_BY_ORDINAL64(name)) continue;
                std::string text;
                if (name > UINT32_MAX || !room() || !textAt(name + 2, text)) return false;  // two bytes of a hint stand in front
                out.imports.push_back({dll, std::move(text)});
            }
        }
    }

    const uint8_t* const file_;
    const size_t size_;
    size_t sections_ = 0, sectionCount_ = 0, headers_ = 0, steps_ = 0, names_ = 0;
};

// A file on a drive that goes away faults while it is read.
bool readGuarded(Reader& reader, DllNames& out) {
    __try {
        return reader.read(out);
    } __except (GetExceptionCode() == static_cast<DWORD>(EXCEPTION_IN_PAGE_ERROR) ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}
}  // namespace

bool DllNames::gives(const char* name) const { return std::find(exports.begin(), exports.end(), name) != exports.end(); }
bool DllNames::takesFrom(const char* dll, const char* name) const {
    return std::any_of(imports.begin(), imports.end(), [&](const Import& i) { return sameText(i.dll, dll) && (!name || i.name == name); });
}

DllNames namesIn(const uint8_t* file, size_t size) {
    try {
        DllNames names;
        Reader reader(file, size);
        names.readable = readGuarded(reader, names);
        if (names.readable) return names;
    } catch (const std::bad_alloc&) {
    }
    return {};
}

DllNames namesOf(const std::wstring& path) {
    DllNames names;
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return names;
    LARGE_INTEGER size;
    if (GetFileType(file) == FILE_TYPE_DISK && GetFileSizeEx(file, &size) && size.QuadPart > 0) {
        if (const HANDLE map = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr)) {
            if (const void* const bytes = MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0)) {
                names = namesIn(static_cast<const uint8_t*>(bytes), static_cast<size_t>(size.QuadPart));
                UnmapViewOfFile(bytes);
            }
            CloseHandle(map);
        }
    }
    CloseHandle(file);
    return names;
}

// ---- our own old files ----------------------------------------------------------------------------------------------------------
namespace {
constexpr char kOldHook[] = "ViceHook.dll";
constexpr wchar_t kOldHookFile[] = L"ViceHook.dll", kOldMenuFile[] = L"ViceMenu.asi", kOldStudioFile[] = L"VincoStudio.dll";
constexpr char kOldMark[] = "scriptSetUnloadCallback";  // every hook of ours before 1.0 gave this to the menu, and nobody else's does

bool isOldHook(const DllNames& n) { return n.gives(kOldMark); }
bool isOldMenu(const DllNames& n) { return n.takesFrom(kOldHook, kOldMark); }
bool isOldStudio(const DllNames& n) { return n.gives("vsAvailable"); }  // the one of 1.0 lies in VINCO, not beside the hook
constexpr struct {
    const wchar_t* file;
    bool (*isOurs)(const DllNames&);
} kOldFiles[] = {{kOldHookFile, isOldHook}, {kOldMenuFile, isOldMenu}, {kOldStudioFile, isOldStudio}};

bool endsWith(const std::wstring& text, const wchar_t* end) {
    const size_t length = wcslen(end);
    return text.size() >= length && _wcsicmp(text.c_str() + text.size() - length, end) == 0;
}
std::vector<std::wstring> filesLike(const std::wstring& folder, const std::wstring& pattern) {  // names only
    std::vector<std::wstring> names;
    WIN32_FIND_DATAW found;
    const HANDLE search = FindFirstFileW((folder + L"\\" + pattern).c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return names;
    do
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) names.push_back(found.cFileName);
    while (FindNextFileW(search, &found));
    FindClose(search);
    return names;
}

// 0, or the Windows error. A program that looks at the file just now (the layer, a virus scanner) gets a moment to finish.
DWORD rename(const std::wstring& from, const std::wstring& to) {
    for (int tries = 0;; ++tries) {
        if (MoveFileExW(from.c_str(), to.c_str(), 0)) return 0;  // without a flag it never takes the place of another file
        const DWORD error = GetLastError();
        if ((error != ERROR_SHARING_VIOLATION && error != ERROR_ACCESS_DENIED) || tries == 5) return error;
        Sleep(20);
    }
}
bool isTaken(DWORD error) { return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS; }

std::string switchOff(const std::wstring& folder, const std::wstring& name) {
    const std::wstring from = folder + L"\\" + name;
    std::wstring to = name + L".disabled";
    DWORD error = rename(from, folder + L"\\" + to);
    if (isTaken(error)) {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t stamp[40];
        swprintf_s(stamp, L".%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        for (int n = 1; isTaken(error) && n < 10; ++n) {
            to = name + stamp + (n > 1 ? L"-" + std::to_wstring(n) : L"") + L".disabled";
            error = rename(from, folder + L"\\" + to);
        }
    }
    if (error) return "old version: " + utf8Of(name) + " could not be switched off (Windows error " + std::to_string(error) + ")";
    return "old version: " + utf8Of(name) + " is switched off, it is " + utf8Of(to) + " now";
}
}  // namespace

std::vector<std::string> switchOffOldFiles(const std::wstring& folder) {
    std::vector<std::string> lines;
    bool hookGone = false;
    for (const auto& old : kOldFiles) {
        if (!old.isOurs(namesOf(folder + L"\\" + old.file))) continue;
        lines.push_back(switchOff(folder, old.file));
        hookGone |= old.file == kOldHookFile;
    }
    if (hookGone)
        for (const std::wstring& name : filesLike(folder, L"*.asi"))
            if (endsWith(name, L".asi") && _wcsicmp(name.c_str(), kOldMenuFile) != 0 && namesOf(folder + L"\\" + name).takesFrom(kOldHook))
                lines.push_back("old version: " + utf8Of(name) + " was made for that hook and cannot run without it");
    return lines;
}

bool hasOldFiles(const std::wstring& folder) {
    for (const auto& old : kOldFiles)
        for (const std::wstring& name : filesLike(folder, std::wstring(old.file) + L"*")) {
            const bool named = _wcsicmp(name.c_str(), old.file) == 0 || endsWith(name, L".disabled");
            if (named && old.isOurs(namesOf(folder + L"\\" + name))) return true;
        }
    return false;
}

// ---- hooks in memory --------------------------------------------------------------------------------------------------------------
namespace {
std::wstring pathOf(HMODULE module) {
    std::wstring path(512, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
        if (length < path.size() || path.size() > 32768) return path.resize(length), path;
        path.resize(path.size() * 2);
    }
}

std::wstring wide(const char* utf8) {
    const int need = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    std::wstring out(static_cast<size_t>(std::max(need, 1)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out.data(), need);
    out.pop_back();
    return out;
}
// Some layers take the first visible window of this process for the game's (layers_known.h), and a message is one, too. So it waits until a
// window of a game's size has stood for a while, and much longer where such a layer may be at work.
BOOL CALLBACK lookForGame(HWND window, LPARAM found) {
    DWORD process = 0;
    RECT r;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    if (!GetClientRect(window, &r) || r.right < 640 || r.bottom < 360) return TRUE;
    *reinterpret_cast<bool*>(found) = true;
    return FALSE;
}
void waitForTheGamesWindow() {
#ifdef HOOK_PARTS  // tests/startguardtest.cpp: its stand-in of a game has no window, and the messages are what it looks at
    return;
#else
    const int need = vhlayers::windowWaits(vhlayers::found().known) ? 60 : 8;  // seconds
    for (int stood = 0; stood < need; Sleep(1000)) {
        bool there = false;
        EnumWindows(lookForGame, reinterpret_cast<LPARAM>(&there));
        stood = there ? stood + 1 : 0;
    }
#endif
}
DWORD WINAPI showWindow(void* text) {
    const std::unique_ptr<std::wstring> own(static_cast<std::wstring*>(text));
    waitForTheGamesWindow();
    MessageBoxW(nullptr, own->c_str(), L"VINC\u00D8", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND | MB_TOPMOST);
    return 0;
}
}  // namespace

OtherHook otherHook(std::wstring* path) {
    HMODULE module = GetModuleHandleW(kOldHookFile);
    OtherHook which = OtherHook::kForeign;
    if (module && GetProcAddress(module, "vincoForeign")) module = nullptr;  // our own, for plugins made for that hook (hook/foreign/engine.h)
    if (module) {
        if (GetProcAddress(module, kOldMark)) which = OtherHook::kOldOurs;
    } else {
        // Our old menu cannot be in memory without a hook of that name. Should it happen, two menus would be there.
        module = GetModuleHandleW(kOldMenuFile), which = OtherHook::kOldOurs;
        if (!module) return OtherHook::kNone;
    }
    if (path) *path = pathOf(module);
    return which;
}

const char* otherHookText(OtherHook which, bool stillThere) {
    if (which == OtherHook::kOldOurs && stillThere)
        return inLanguage(
            "VINCØ 1.0 is installed, but the old version was loaded first and could not be switched off. Please close the game and take ViceHook.dll and "
            "ViceMenu.asi out of the mods folder. Then start it again.",
            "VINCØ 1.0 ist installiert, aber die alte Version war schneller und ließ sich nicht abschalten. Bitte beende das Spiel und nimm ViceHook.dll und "
            "ViceMenu.asi aus dem Mod-Ordner. Starte es dann neu.",
            "VINCØ 1.0 está instalado, pero la versión antigua se cargó antes y no se pudo desactivar. Cierra el juego y quita ViceHook.dll y ViceMenu.asi "
            "de la carpeta de mods. Después, vuelve a iniciarlo.");
    if (which == OtherHook::kOldOurs)
        return inLanguage(
            "VINCØ 1.0 is installed, but this time the old version was loaded first. It is switched off now. Please restart the game once.",
            "VINCØ 1.0 ist installiert, aber dieses Mal war die alte Version schneller. Sie ist jetzt abgeschaltet. Bitte starte das Spiel einmal neu.",
            "VINCØ 1.0 está instalado, pero esta vez se cargó antes la versión antigua. Ya está desactivada. Reinicia el juego una vez.");
    return inLanguage(
        "Another hook (ViceHook.dll) is already in this game. Only one can run, so VINCØ stays off. Take one of the two out of the mods folder.",
        "In diesem Spiel läuft schon ein anderer Hook (ViceHook.dll). Es kann nur einen geben, darum bleibt VINCØ aus. Nimm einen der beiden aus dem "
        "Mod-Ordner.",
        "Ya hay otro hook en este juego (ViceHook.dll). Solo puede haber uno, por eso VINCØ se queda desactivado. Quita uno de los dos de la carpeta de mods.");
}

static void tellPlayer(const char* what) {
    if (GetFileAttributesW((homeFolder() + L"\\VINCO_ReleaseTest.txt").c_str()) != INVALID_FILE_ATTRIBUTES) {
        say("no window about it: an automatic test runs");
        return;
    }
    auto text = std::make_unique<std::wstring>(wide(what));
    if (const HANDLE thread = CreateThread(nullptr, 0, showWindow, text.get(), 0, nullptr)) {
        static_cast<void>(text.release());
        CloseHandle(thread);
    }
}
void tellOtherHook(OtherHook which, const std::wstring& path) {
    // Only a file that is surely gone counts as switched off.
    const bool gone = GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND);
    say("another hook is in this game: %s (%s). VINCO stays off in this run", utf8Of(path).c_str(),
        which != OtherHook::kOldOurs ? "not ours" : gone ? "our own old version" : "our own old version, not switched off");
    tellPlayer(otherHookText(which, !gone));
}

std::string tickTakenText(const std::string& layer, const std::string& frees) {
    std::string text = inLanguage("VINCØ is off this time: another program already uses the game function it needs.",
                                  "VINCØ bleibt dieses Mal aus: Ein anderes Programm benutzt schon die Spielfunktion, die es braucht.",
                                  "VINCØ se queda desactivado esta vez: otro programa ya usa la función del juego que necesita.");
    if (layer.empty() || frees.empty())
        return text + inLanguage(" The log in VINCO\\logs says more.", " Mehr steht im Protokoll in VINCO\\logs.", " El registro en VINCO\\logs dice más.");
    return text + inLanguage(" You play on ", " Du spielst mit ", " Juegas con ") + layer +
           inLanguage(". Set the environment variable ", ". Setze die Umgebungsvariable ", ". Define la variable de entorno ") + frees +
           inLanguage(" and start the game again.", " und starte das Spiel neu.", " y vuelve a iniciar el juego.");
}
void tellTickTaken(const std::string& layer, const std::string& frees) {
    say("another program already uses the game's function PLAYER_PED_ID. VINCO stays off in this run%s%s", frees.empty() ? "" : "; to free it: ", frees.c_str());
    tellPlayer(tickTakenText(layer, frees).c_str());
}

void lookForLateHook() {
    std::wstring path;
    if (otherHook(&path) == OtherHook::kNone) return;
    say("another hook came into the game after ours: %s. Two of them can disturb each other", utf8Of(path).c_str());
    overlay::notify(inLanguage("Another hook (ViceHook.dll) runs beside VINCØ. The two can disturb each other: take one out of the mods folder.",
                               "Neben VINCØ läuft ein anderer Hook (ViceHook.dll). Die beiden können sich stören: Nimm einen aus dem Mod-Ordner.",
                               "Junto a VINCØ funciona otro hook (ViceHook.dll). Los dos pueden estorbarse: quita uno de la carpeta de mods."));
}

// ---- the player's language ----------------------------------------------------------------------------------------------------------
namespace {
bool languageIn(const std::wstring& file, Language& language) {
    std::ifstream in(file);
    std::string line;
    for (int n = 0; n < 1000 && std::getline(in, line); ++n) {
        if (n == 0 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);  // some editors put this in front of UTF-8
        line.erase(std::remove_if(line.begin(), line.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r'; }), line.end());
        if (sameText(line, "lang=en")) return language = Language::kEnglish, true;
        if (sameText(line, "lang=de")) return language = Language::kGerman, true;
        if (sameText(line, "lang=es")) return language = Language::kSpanish, true;
    }
    return false;
}
}  // namespace

bool startScreenWished() {
    std::ifstream in(homeFolder() + L"\\VINCO_Launch.ini");
    std::string line;
    for (int n = 0; n < 1000 && std::getline(in, line); ++n) {
        line.erase(std::remove_if(line.begin(), line.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r'; }), line.end());
        if (sameText(line, "show=2")) return true;
    }
    return false;
}

Language playersLanguage() {
    const std::wstring& home = homeFolder();
    Language language;
    if (languageIn(home + L"\\VINCO_Launch.ini", language)) return language;
    if (languageIn(home.substr(0, home.find_last_of(L'\\') + 1) + L"ViceMenu_Launch.ini", language)) return language;
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_GERMAN: return Language::kGerman;
        case LANG_SPANISH: return Language::kSpanish;
        default: return Language::kEnglish;
    }
}
const char* inLanguage(const char* english, const char* german, const char* spanish) {
    switch (playersLanguage()) {
        case Language::kGerman: return german;
        case Language::kSpanish: return spanish;
        default: return english;
    }
}

}  // namespace vinco
