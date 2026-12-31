// The check of our own files: the list that comes with a release, and the comparing. Only reads: nothing is written, deleted or repaired, and
// nothing goes online. What a file is and what a finding is: files_check_view.h. No game and no drawing: tests/filechecktest.cpp.
//
//   VINCO\VINCO-CHECK.txt   written by tools/make_release.py (file_check_text) as the last but one step of a package:
//     VINCO-CHECK 1                     the first line, and the number of this form
//     version 1.1.0                     of the menu
//     mods 1.1.0.0                      of the mods in it, as VINCO-MODS.txt has it
//     files 2281                        how many lines follow
//     file <SHA-256> <size> <path>      of the bytes as they are; the path from the mods folder on, with '/'
//   VINCO\VINCO-CHECK.sig   our signature over the bytes of the list (menu/mod_signed.h, tools/sign_mods.py, make_release.py --mods-key)
//
// Every line ends with LF. The list names every file of the package, the picture pages too, but for the lists themselves (kLists).
// VINCO-FILES.txt beside it is the installer's: it has no sizes and no pages, builds of one's own have it as well, and it names this list.
// Newer mods (the archive "only the mods") bring VINCO-MODS.txt: when that list is ours and newer, it counts for everything in scripts.
#pragma once
#include "mod_signed.h"
#include "files_check_view.h"

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <set>

namespace vhfilecheck {
namespace sl = vhmods::signedlist;

inline constexpr char kListName[] = "VINCO-CHECK.txt", kSignName[] = "VINCO-CHECK.sig";
inline constexpr const char* kLists[] = {"vinco/vinco-check.txt", "vinco/vinco-check.sig", "vinco/vinco-files.txt", "vinco/vinco-mods.txt", "vinco/vinco-mods.sig"};  // in small letters
inline constexpr size_t kListMost = 4u << 20, kFilesMost = 20000;
inline constexpr size_t kPiece = 256u << 10;         // read at once: a disk that gives 5 MB a second still lets the check stop within 0.05 s
inline constexpr uint64_t kBreathBytes = 2u << 20;   // after so many bytes, or so many files, the thread steps aside for a moment
inline constexpr int kBreathFiles = 32;

struct Listed { std::string path, sum; uint64_t size = 0; };
struct List { std::string version, mods; std::vector<Listed> files; };

// A path of the list: only our own places, nothing that leaves them, nothing Windows would read as another name.
inline bool listedPath(std::string_view path) {
    if (path.empty() || path.size() > 400) return false;
    const std::string low = lower(path);
    if (low != "vincohook.dll" && !starts(low, "vinco/") && modOf(low).empty()) return false;
    if (playersFolder(low)) return false;
    for (const char* l : kLists) if (low == l) return false;
    int parts = 0;
    for (size_t at = 0; at <= path.size(); ++parts) {
        const size_t end = (std::min)(path.find('/', at), path.size());
        const std::string_view part = path.substr(at, end - at);
        if (part.empty() || part.back() == '.' || part.back() == ' ') return false;  // ".." ends with a dot as well
        for (const char c : part) if (static_cast<unsigned char>(c) < 32 || strchr("\\:*?\"<>|", c)) return false;
        at = end + 1;
    }
    return parts <= 12 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path.data(), static_cast<int>(path.size()), nullptr, 0) > 0;
}
inline bool number(std::string_view text, uint64_t* out) {
    if (text.empty() || text.size() > 12) return false;
    *out = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        *out = *out * 10 + static_cast<uint64_t>(c - '0');
    }
    return true;
}
// Read strictly: a line that is not as the form says makes the whole list worthless.
inline bool parse(std::string_view text, List* out, std::string* why) {
    *out = {};
    const auto bad = [&](const char* what) { return *out = {}, *why = what, false; };
    if (text.size() > kListMost) return bad("the list is too long");
    uint64_t count = 0;
    int line = 0;
    std::set<std::string> seen;
    for (size_t at = 0; at < text.size();) {
        const size_t end = text.find('\n', at);
        if (end == std::string_view::npos) return bad("the last line of the list is cut off");
        const std::string_view row = text.substr(at, end - at);
        at = end + 1, ++line;
        if (line == 1) {
            if (row != "VINCO-CHECK 1") return bad("this is no list of files, or one of a later form");
        } else if (line == 2) {
            if (!starts(row, "version ") || sl::versionOf(row.substr(8)) < 0) return bad("the list names no version");
            out->version = row.substr(8);
        } else if (line == 3) {
            if (!starts(row, "mods ") || sl::versionOf(row.substr(5)) < 0) return bad("the list names no version of the mods");
            out->mods = row.substr(5);
        } else if (line == 4) {
            if (!starts(row, "files ") || !number(row.substr(6), &count) || !count || count > kFilesMost) return bad("the list does not say how many files it names");
        } else {
            const size_t gap = row.size() > 70 && starts(row, "file ") && row[69] == ' ' ? row.find(' ', 70) : std::string_view::npos;
            Listed f;
            if (gap == std::string_view::npos || !sl::sumText(row.substr(5, 64)) || !number(row.substr(70, gap - 70), &f.size) || !listedPath(row.substr(gap + 1))) return bad("a line of the list names no file");
            f.sum = row.substr(5, 64), f.path = row.substr(gap + 1);
            if (!seen.insert(lower(f.path)).second) return bad("the list names a file twice");
            out->files.push_back(std::move(f));
        }
    }
    if (line < 4 || out->files.size() != count) return bad("the list is cut off");
    return why->clear(), true;
}

// ---- files. Everything is opened so that others may read, write, rename and delete meanwhile: nobody ever waits for this check.
// Behind \\?\ Windows takes a path of any length, and names it would otherwise change.
inline std::wstring reach(const std::wstring& folder) {
    std::wstring s = folder;
    for (wchar_t& c : s) if (c == L'/') c = L'\\';
    while (s.size() > 3 && s.back() == L'\\') s.pop_back();
    if (s.compare(0, 4, L"\\\\?\\") == 0) return s;
    if (s.size() > 2 && s[1] == L':' && s[2] == L'\\') return L"\\\\?\\" + s;
    return s.compare(0, 2, L"\\\\") == 0 ? L"\\\\?\\UNC" + s.substr(1) : s;
}
inline std::wstring wide(std::string_view utf8) {
    std::wstring out(static_cast<size_t>((std::max)(0, MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0))), L'\0');
    if (!out.empty()) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), static_cast<int>(out.size()));
    return out;
}
inline std::string narrow(std::wstring_view text) {
    std::string out(static_cast<size_t>((std::max)(0, WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr))), '\0');
    if (!out.empty()) WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    return out;
}
inline std::wstring under(const std::wstring& root, std::string_view path) {
    std::wstring out = root + L"\\" + wide(path);
    for (size_t i = root.size(); i < out.size(); ++i) if (out[i] == L'/') out[i] = L'\\';
    return out;
}
enum class Got { done, missing, unreadable, stopped };
struct File {
    HANDLE h = INVALID_HANDLE_VALUE;
    Got state = Got::unreadable;
    uint64_t size = 0;
    explicit File(const std::wstring& path) {
        h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) state = Got::missing;
            return;
        }
        LARGE_INTEGER s{};
        if (GetFileSizeEx(h, &s)) size = static_cast<uint64_t>(s.QuadPart), state = Got::done;
    }
    ~File() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
};
inline Got readSmall(const std::wstring& path, size_t most, std::string* out) {
    out->clear();
    File f(path);
    if (f.state != Got::done) return f.state;
    if (f.size > most) return Got::unreadable;
    out->resize(static_cast<size_t>(f.size) + 1);  // one more: a file that grows meanwhile is noticed
    size_t have = 0;
    for (DWORD got = 1; got && have < out->size(); have += got)
        if (!ReadFile(f.h, out->data() + have, static_cast<DWORD>(out->size() - have), &got, nullptr)) return out->clear(), Got::unreadable;
    if (have == out->size()) return out->clear(), Got::unreadable;
    return out->resize(have), Got::done;
}

// ---- the lists, as they lie beside the menu. Read once at the start: whether there is anything to ask, and later what is compared with.
struct Lists {
    bool there = false;       // a list of a release lies here. Without one nothing is ever asked: a build of one's own has none
    std::string text, sign, mods, modsSign;
    std::string version;      // what the list says of itself; "" when it cannot be read
    std::string mark;         // 16 signs for the content of the two lists
};
inline Lists look(const std::wstring& modsFolder) {
    Lists l;
    const std::wstring at = reach(modsFolder) + L"\\VINCO\\";
    const Got got = readSmall(at + wide(kListName), kListMost, &l.text);
    if (got == Got::missing) return l;
    l.there = true;
    readSmall(at + wide(kSignName), 4096, &l.sign);
    readSmall(at + wide(sl::kListName), sl::kListMost, &l.mods);
    readSmall(at + wide(sl::kSignName), 4096, &l.modsSign);
    List parsed;
    std::string why;
    if (got == Got::done && parse(l.text, &parsed, &why)) l.version = parsed.version;
    l.mark = sl::sha256Hex(l.text + "\n" + l.mods).substr(0, 16);
    return l;
}

// ---- the comparing
struct Progress {  // the thread that reads writes it, the one that draws looks
    std::atomic<bool> stop{false};
    std::atomic<int> at{0}, of{0};
    std::atomic<uint64_t> done{0}, total{0};
    std::string file() const { const std::lock_guard<std::mutex> l(lock_); return file_; }
    void now(const std::string& path) { const std::lock_guard<std::mutex> l(lock_); file_ = path; }
    float part() const {
        const uint64_t all = total;
        return all ? static_cast<float>((std::min)(1.0, static_cast<double>(done.load()) / static_cast<double>(all))) : 0.f;
    }

private:
    mutable std::mutex lock_;
    std::string file_;
};
struct Setup {
    std::wstring folder;                                   // the mods folder: VINCOHook.dll, VINCO and scripts lie in it
    const uint8_t* key = nullptr;                          // the public key of this program, 64 bytes; all zero: none
    uint64_t limit = 180'000;                              // milliseconds
    std::function<void()> breath = [] { Sleep(1); };
    std::function<uint64_t()> clock = [] { return static_cast<uint64_t>(GetTickCount64()); };
};

class Check {
public:
    Check(const Setup& setup, Progress& progress) : set_(setup), go_(progress), root_(reach(setup.folder)), piece_(kPiece) {}
    Result run(const Lists& lists) {
        const uint64_t from = set_.clock();
        until_ = from + set_.limit;
        try {
            whole(lists);
        } catch (const std::exception& e) {
            out_.end = FAULT, out_.why = e.what();
        }
        sort(out_);
        out_.at = go_.at, out_.of = go_.of, out_.ms = set_.clock() - from;
        return std::move(out_);
    }

private:
    enum : uint64_t { kEach = 16384 };  // opening a file takes as long as reading so many bytes: the bar goes evenly through thousands of small ones
    bool over() {
        if (go_.stop) return out_.end = STOPPED, true;
        if (set_.clock() >= until_) return out_.end = TOO_LONG, true;
        return false;
    }
    void rest(uint64_t bytes, int files) {
        restBytes_ += bytes, restFiles_ += files;
        if (restBytes_ < kBreathBytes && restFiles_ < kBreathFiles) return;
        restBytes_ = 0, restFiles_ = 0;
        set_.breath();
    }
    // The SHA-256 of a file, read in pieces. PLAIN: with every line end as LF, as the list of the mods counts.
    Got sum(const std::wstring& path, bool plain, uint64_t wantedSize, std::string* out) {
        out->clear();
        File f(path);
        if (f.state != Got::done) return f.state;
        if (wantedSize != kAnySize && f.size != wantedSize) return Got::done;  // another size: another file, without a look into it
        struct Hash {
            BCRYPT_ALG_HANDLE how = nullptr;
            BCRYPT_HASH_HANDLE sum = nullptr;
            bool good = BCryptOpenAlgorithmProvider(&how, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(how, &sum, nullptr, 0, nullptr, 0, 0) >= 0;
            ~Hash() { if (sum) BCryptDestroyHash(sum); if (how) BCryptCloseAlgorithmProvider(how, 0); }
            void put(const char* p, size_t n) { good = good && BCryptHashData(sum, reinterpret_cast<PUCHAR>(const_cast<char*>(p)), static_cast<ULONG>(n), 0) >= 0; }
        } hash;
        bool cr = false;  // a CR at the end of the piece before: it counts only when no LF follows
        for (DWORD got = 0;;) {
            if (over()) return Got::stopped;
            if (!ReadFile(f.h, piece_.data(), static_cast<DWORD>(piece_.size()), &got, nullptr)) return Got::unreadable;
            if (!got) break;
            out_.bytes += got;
            if (!plain) hash.put(piece_.data(), got);
            else {
                if (cr && piece_[0] != '\n') hash.put("\r", 1);
                cr = piece_[got - 1] == '\r';
                size_t to = 0;
                for (size_t i = 0; i < got; ++i)
                    if (piece_[i] != '\r' || (i + 1 < got && piece_[i + 1] != '\n')) piece_[to++] = piece_[i];
                if (to) hash.put(piece_.data(), to);
            }
            rest(got, 0);
        }
        if (cr) hash.put("\r", 1);
        uint8_t end[32];
        if (!hash.good || BCryptFinishHash(hash.sum, end, sizeof end, 0) < 0) return Got::unreadable;
        return *out = sl::hex(end, sizeof end), Got::done;
    }
    static constexpr uint64_t kAnySize = ~0ull;
    // One file against its sum. False: the check is over.
    bool compare(const std::string& path, const std::string& wanted, bool plain, uint64_t size, bool mayLack) {
        const std::string low = lower(path);
        std::string* const shown = low == "vincohook.dll" ? &out_.hookSum : low == "vinco/vinco.asi" ? &out_.menuSum : nullptr;
        std::string is;
        const Got got = sum(under(root_, path), plain, shown || plain ? kAnySize : size, &is);
        if (got == Got::stopped) return false;
        if (shown) *shown = is;
        if (got == Got::missing) { if (!mayLack) add(out_, MISSING, path); }
        else if (got == Got::unreadable) add(out_, UNREAD, path);
        else if (is != wanted) add(out_, kindOf(low), path);
        return true;
    }
    // A folder of a mod of ours: is it there, and is it still ours? A mod of somebody else in a folder of the same name stays where it is
    // (tools/install-vinco.ps1), and somebody may have thrown a mod out: each is one finding, not one for every file.
    bool standsForItself(const std::string& mod) {
        const auto known = mods_.find(mod);
        if (known != mods_.end()) return known->second;
        const std::wstring dir = under(root_, "scripts/" + mod);
        const DWORD a = GetFileAttributesW(dir.c_str());
        bool whole = false;
        std::string manifest;
        if (a == INVALID_FILE_ATTRIBUTES && (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)) add(out_, MISSING, "scripts/" + mod);
        else if (readSmall(dir + L"\\manifest.ini", 1u << 20, &manifest) == Got::done && othersMod(manifest)) add(out_, MOD, "scripts/" + mod);
        else whole = true;
        return mods_[mod] = whole;
    }
    static bool othersMod(const std::string& manifest) {
        for (size_t at = 0; at < manifest.size();) {
            const size_t end = (std::min)(manifest.find('\n', at), manifest.size());
            std::string_view row(manifest.data() + at, end - at);
            at = end + 1;
            const auto trim = [](std::string_view s) {
                while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
                while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
                return s;
            };
            const size_t eq = row.find('=');
            if (eq != std::string_view::npos && lower(trim(row.substr(0, eq))) == "author") return !starts(trim(row.substr(eq + 1)), "VINC");
        }
        return false;
    }
    void walk(const std::wstring& dir, const std::string& below, int deep) {
        WIN32_FIND_DATAW f;
        const HANDLE h = FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (h == INVALID_HANDLE_VALUE) return;
        struct Shut { HANDLE h; ~Shut() { FindClose(h); } } const shut{h};
        do {
            if (over() || ++walked_ > 50'000) return;
            const std::wstring name = f.cFileName;
            if (name == L"." || name == L"..") continue;
            const std::string path = below + narrow(name), low = lower(path);
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {  // a link is not followed
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && deep < 10 && !playersFolder(low)) walk(dir + L"\\" + name, path + "/", deep + 1);
            } else if (strange(low) && !names_.count(low)) add(out_, EXTRA, path);
            rest(0, walked_ % 16 == 0);
        } while (FindNextFileW(h, &f));
    }
    void whole(const Lists& lists) {
        List list;
        out_.end = NOTHING;
        // The signature first: what is not ours is not read as if it were.
        uint8_t sign[64];
        const bool key = set_.key && !sl::noKey(set_.key);
        if (!key || lists.sign.empty()) out_.proof = UNSIGNED;
        else out_.proof = sl::unhex(lists.sign, sign, 64) && sl::signedBy(set_.key, lists.text, sign) ? SIGNED : NOT_OURS;
        std::string why;
        const bool reads = parse(lists.text, &list, &why);
        if (!reads && out_.proof != NOT_OURS) out_.proof = UNREADABLE;
        if (!reads || out_.proof == NOT_OURS) {
            out_.why = reads ? "the signature of the list is not ours" : why;
            sum(under(root_, "VINCOHook.dll"), false, kAnySize, &out_.hookSum), sum(under(root_, "VINCO/VINCO.asi"), false, kAnySize, &out_.menuSum);  // to be compared by hand all the same
            if (out_.end != STOPPED) out_.end = NOTHING;
            return;
        }
        out_.version = list.version;

        struct Todo { std::string path, sum; uint64_t size; bool plain, mayLack; };
        std::vector<Todo> todo;
        // Newer mods count by their own list, when it is ours. A program without a key takes it as it takes the first one: unsigned.
        sl::List mods;
        const bool said = !lists.mods.empty() && sl::parse(lists.mods, &mods, &why);
        const bool modsOurs = said && (out_.proof == UNSIGNED || (sl::unhex(lists.modsSign, sign, 64) && sl::signedBy(set_.key, lists.mods, sign)));
        const bool newer = said && sl::versionOf(mods.version) > sl::versionOf(list.mods);
        if (newer && !modsOurs) add(out_, DATA, std::string("VINCO/") + sl::kListName);
        const bool byMods = newer && modsOurs;
        if (byMods) out_.mods = mods.version;
        for (const Listed& f : list.files)
            if (!byMods || modOf(f.path).empty()) todo.push_back({f.path, f.sum, f.size, false, false});
        if (modsOurs)
            for (const sl::List::Mod& m : mods.mods)
                for (size_t i = m.first; i < m.first + m.count; ++i) {
                    const std::string path = "scripts/" + m.folder + "/" + mods.files[i].path;
                    const bool test = testOf(lower(path));  // in the pack for testers: it may lack, but one that is there is as it was
                    if (byMods || test) todo.push_back({path, mods.files[i].sum, 0, true, test});
                }
        std::stable_sort(todo.begin(), todo.end(), [](const Todo& a, const Todo& b) { return modOf(lower(a.path)).empty() > modOf(lower(b.path)).empty(); });  // the program first
        uint64_t total = 0;
        for (const Todo& t : todo) names_.insert(lower(t.path)), total += t.size + kEach;
        for (const char* l : kLists) names_.insert(l);
        go_.total = total, go_.of = static_cast<int>(todo.size());

        out_.end = WHOLE;
        for (const Todo& t : todo) {
            if (over()) return;
            go_.now(t.path);
            const std::string mod = modOf(lower(t.path));
            if ((mod.empty() || standsForItself(mod)) && !compare(t.path, t.sum, t.plain, t.size, t.mayLack)) return;
            go_.done += t.size + kEach, ++go_.at;
            rest(0, 1);
        }
        go_.now({});
        walk(root_ + L"\\VINCO", "VINCO/", 0);
        for (const auto& [mod, ours] : mods_) if (ours) walk(under(root_, "scripts/" + mod), "scripts/" + mod + "/", 0);
    }

    Setup set_;
    Progress& go_;
    std::wstring root_;
    std::vector<char> piece_;
    Result out_;
    uint64_t until_ = 0, restBytes_ = 0;
    int restFiles_ = 0, walked_ = 0;
    std::map<std::string, bool> mods_;
    std::set<std::string> names_;
};

// One line for the log, and one for each finding. Names from the mods folder on, never a folder of the PC.
inline std::vector<std::string> logLines(const Result& r) {
    static constexpr const char* kProof[] = {"the list is signed by us", "the list is NOT signed", "the list has a signature that is NOT ours", "the list cannot be read"};
    static constexpr const char* kEnd[] = {"finished", "stopped by the player", "stopped, the time was over", "nothing was compared", "stopped by a fault"};
    static constexpr const char* kKind[] = {"program file changed", "does not belong here", "changed", "mod changed", "missing", "cannot be read"};
    std::vector<std::string> out;
    std::string line = std::string(kEnd[r.end]) + ", " + kProof[r.proof] + "; version " + (r.version.empty() ? "?" : r.version) + (r.mods.empty() ? "" : ", newer mods " + r.mods) + "; " + std::to_string(r.at) + " of " +
                       std::to_string(r.of) + " files, " + std::to_string(r.bytes >> 20) + " MB in " + std::to_string(r.ms) + " ms; findings: " + std::to_string(all(r));
    if (!r.why.empty()) line += " (" + r.why + ")";
    out.push_back(std::move(line));
    if (!r.hookSum.empty()) out.push_back("VINCOHook.dll " + r.hookSum);
    if (!r.menuSum.empty()) out.push_back("VINCO.asi " + r.menuSum);
    for (size_t i = 0; i < r.found.size() && i < 60; ++i) out.push_back(std::string(kKind[r.found[i].kind]) + ": " + r.found[i].path);
    return out;
}
}  // namespace vhfilecheck
