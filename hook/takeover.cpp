// Settings, lists and backups of the versions before 1.0, copied into the new folder. Old names on purpose: this is the place that knows them.
#include "takeover.h"

#include <algorithm>
#include <cwctype>
#include <ctime>
#include <fstream>

namespace vinco {
namespace fs = std::filesystem;
namespace {
constexpr wchar_t kMarker[] = L"VINCO_Takeover.txt";
constexpr int kDeepest = 8;  // folders inside of each other

std::wstring lower(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return s;
}
bool startsWith(const std::wstring& s, const wchar_t* start) { return s.rfind(start, 0) == 0; }
bool endsWith(const std::wstring& s, const wchar_t* end) {
    const std::wstring_view tail(end);
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

// Windows gives up at 260 letters without this in front.
fs::path longPath(const fs::path& path) {
    std::error_code e;
    const fs::path whole = fs::absolute(path, e).lexically_normal();
    const std::wstring text = whole.wstring();
    if (e || startsWith(text, L"\\\\?\\")) return e ? path : whole;
    return startsWith(text, L"\\\\") ? L"\\\\?\\UNC" + text.substr(1) : L"\\\\?\\" + text;
}

// A name as text for the log. Windows allows half of a pair of UTF-16 in names; that is no text, and u8string() would throw.
std::string shown(const fs::path& path) {
    std::wstring s = path.wstring();
    const auto half = [&](size_t i, wchar_t first) { return i < s.size() && (s[i] & 0xFC00) == first; };
    for (size_t i = 0; i < s.size(); ++i) {
        if (half(i, 0xD800) && half(i + 1, 0xDC00)) ++i;
        else if (half(i, 0xD800) || half(i, 0xDC00)) s[i] = 0xFFFD;
    }
    return fs::path(s).u8string();
}

// The new name of a file that belongs to the player; empty: it is none.
std::wstring newName(const std::wstring& name) {
    static constexpr const wchar_t* kMenu[] = {L"cars.txt", L"people.txt", L"nolaunch.txt", L"silent.txt", L"myvehicles.tsv", L"settings.ini.old"};
    static constexpr const wchar_t* kHook[] = {L"catalog.tsv",     L"candidates.tsv",  L"usernames.tsv",
                                               L"modeltraits.tsv", L"nameguesses.txt", L"discoveries.jsonl"};
    const std::wstring small = lower(name);
    const auto isIn = [&](const auto& list) { return std::any_of(std::begin(list), std::end(list), [&](const wchar_t* n) { return small.substr(9) == n; }); };
    if (startsWith(small, L"vicemenu_") && (endsWith(small, L".ini") || isIn(kMenu))) return L"VINCO_" + name.substr(9);
    if (startsWith(small, L"vicehook_") && isIn(kHook)) return L"VINCO_" + name.substr(9);
    if (small == L"vinco_launch.png" || small == L"vinco_launch.jpg") return name;
    return {};
}
bool ownMapNames(const std::wstring& name) {  // not the one that comes with a release
    const std::wstring small = lower(name);
    return endsWith(small, L".tsv") && small != L"10-leonida.tsv";
}

class Copier {
public:
    Copier(fs::path from, fs::path to, TakeOver& result) : from_(std::move(from)), to_(std::move(to)), result_(result) {}

    void file(const fs::path& name, const fs::path& newOne) {
        const fs::path from = from_ / name, to = to_ / newOne;
        std::error_code e;
        if (fs::exists(to, e) || e) return e ? fail(name, reason(e)) : tell(result_.there, name, "stays behind, " + shown(newOne) + " is there already");
        fs::path part = to;
        part += L".part";
        fs::create_directories(to.parent_path(), e);
        fs::permissions(part, fs::perms::owner_write, fs::perm_options::add, e);  // left by a start that was cut short
        fs::remove(part, e);
        fs::copy_file(from, part, e);
        if (e) return clear(part), fail(name, reason(e));
        fs::permissions(part, fs::perms::owner_write, fs::perm_options::add, e);  // the menu has to write it again
        std::error_code other;
        if (fs::file_size(part, e) != fs::file_size(from, other) || e || other) return clear(part), fail(name, "the copy is not whole");
        fs::rename(part, to, e);
        if (e) return clear(part), fail(name, reason(e));
        tell(result_.copied, name, "is now " + shown(newOne));
    }
    template <class NewName>
    void each(const fs::path& folder, NewName newNameOf) {  // the files right in a folder; an empty name leaves one out
        std::error_code e;
        for (fs::directory_iterator it(from_ / folder, e), end; !e && it != end; it.increment(e)) {
            std::error_code own;
            if (!it->is_regular_file(own)) continue;
            const std::wstring name = it->path().filename().wstring();
            if (const fs::path newOne = newNameOf(name); !newOne.empty()) file(folder / name, newOne);
        }
        if (e) fail(folder.empty() ? fs::path(L".") : folder, reason(e));
    }
    // A folder with everything in it. It may be a link itself: some keep it on another drive. Links inside of it are left out, they can lead in circles.
    void all(const fs::path& folder, const fs::path& newOne, int depth = 0) {
        std::error_code e;
        if (!fs::is_directory(from_ / folder, e)) return;
        each(folder, [&](const std::wstring& name) { return newOne / name; });
        for (fs::directory_iterator it(from_ / folder, e), end; !e && it != end; it.increment(e)) {
            std::error_code own;
            if (!fs::is_directory(it->path(), own)) continue;
            const fs::path name = it->path().filename();
            if (!fs::is_directory(it->symlink_status(own))) result_.lines.push_back("left out: " + shown(folder / name) + ": a link to another place");
            else if (depth < kDeepest) all(folder / name, newOne / name, depth + 1);
            else fail(folder / name, "too many folders inside of each other");
        }
    }

private:
    void tell(int& count, const fs::path& name, const std::string& what) { ++count, result_.lines.push_back("taken over: " + shown(name) + " " + what); }
    void fail(const fs::path& name, const std::string& why) { ++result_.failed, result_.lines.push_back("not taken over: " + shown(name) + ": " + why); }
    static std::string reason(const std::error_code& e) { return "Windows error " + std::to_string(e.value()); }  // its text is not in UTF-8
    static void clear(const fs::path& part) {
        std::error_code e;
        fs::remove(part, e);
    }

    const fs::path from_, to_;
    TakeOver& result_;
};

std::string now() {
    const std::time_t t = std::time(nullptr);
    std::tm local = {};
    char text[32] = "";
    if (localtime_s(&local, &t) == 0) std::strftime(text, sizeof text, "%Y-%m-%d %H:%M:%S", &local);
    return text;
}

void takeAll(const fs::path& oldFolder, const fs::path& newFolder, bool oldFiles, TakeOver& r) {
    const fs::path from = longPath(oldFolder), to = longPath(newFolder);
    const auto isThere = [&](const wchar_t* name) {
        std::error_code e;
        return fs::exists(from / name, e);
    };
    std::string result = "nothing to take over: no older VINCO was here";
    if (oldFiles || isThere(L"VINCO-VERSION.txt") || isThere(L"VINCO_Logo.png") || isThere(L"VINCO-backups")) {
        Copier copier(from, to, r);
        copier.each({}, newName);
        copier.all(L"ViceMenu_Backups", L"VINCO_Backups");
        copier.all(L"ViceMenu props", L"props");
        if (std::error_code e; fs::is_directory(from / L"mapnames", e))
            copier.each(L"mapnames", [](const std::wstring& name) { return ownMapNames(name) ? fs::path(L"mapnames") / name : fs::path(); });
        result = "taken over from the older version: " + std::to_string(r.copied) + " copied, " + std::to_string(r.there) + " there already, " +
                 std::to_string(r.failed) + " failed" + (r.failed ? " (tried again at the next start)" : "");
    }
    r.lines.push_back(result);
    if (r.failed) return;
    std::ofstream marker(to / kMarker, std::ios::binary | std::ios::trunc);
    marker << "VINCO took over the files of an older version once. While this file is here it does not look again.\r\n"
           << now() << "\r\nfrom " << shown(oldFolder) << "\r\n";
    for (const std::string& line : r.lines) marker << line << "\r\n";
    if (!marker.flush()) r.lines.push_back("the note about it could not be written, so the next start looks again");
}
}  // namespace

bool tookOver(const fs::path& newFolder) {
    std::error_code e;
    return fs::exists(longPath(newFolder) / kMarker, e);
}

TakeOver takeOver(const fs::path& oldFolder, const fs::path& newFolder, bool oldFiles) {
    TakeOver result;
    try {
        if (!tookOver(newFolder)) takeAll(oldFolder, newFolder, oldFiles, result);
    } catch (const std::exception&) {  // no memory
        ++result.failed;
        result.lines.push_back("not taken over: it broke off and is tried again at the next start");
    }
    return result;
}

}  // namespace vinco
