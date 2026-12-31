// VINCO's own mods, known by what is in them: see menu/mod_grants.h. The list is own_mods_list.h, written by the build
// (cmake/own_mods_list.cmake); tools/own_mods.py reads the same rule a second time. Change the three together.
// Beside it counts one list that came with newer mods and is signed by us (menu/mod_signed.h): VINCO\VINCO-MODS.txt beside the folder scripts.
#include "inside.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <mutex>

#include "../mod_grants.h"
#include "../mod_signed.h"
#include "../mods_key.h"
#include "own_mods_list.h"
#include "vinco_version.h"

#pragma comment(lib, "bcrypt.lib")

namespace vhmods {
namespace {

const OwnList kBuilt{built::kMods, std::size(built::kMods), built::kFiles};
const OwnList* g_list = &kBuilt;
bool g_testsMayLack = false;
std::mutex g_lock;

std::string sha256(std::string_view bytes) {
    std::string out;
    BCRYPT_ALG_HANDLE how = nullptr;
    BCRYPT_HASH_HANDLE sum = nullptr;
    uint8_t end[32];
    if (BCryptOpenAlgorithmProvider(&how, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(how, &sum, nullptr, 0, nullptr, 0, 0) >= 0 &&
        BCryptHashData(sum, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())), static_cast<ULONG>(bytes.size()), 0) >= 0 && BCryptFinishHash(sum, end, sizeof end, 0) >= 0)
        for (const uint8_t b : end) out += "0123456789abcdef"[b >> 4], out += "0123456789abcdef"[b & 15];
    if (sum) BCryptDestroyHash(sum);
    if (how) BCryptCloseAlgorithmProvider(how, 0);
    return out;
}

std::string small(std::string text) {
    for (char& c : text) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return text;
}
bool endsWith(const std::string& text, std::string_view end) { return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0; }
std::string nameOf(const std::string& path) { return path.substr(path.find_last_of('/') + 1); }

// What a player or the mod writes while playing: as the package leaves it out (CMakeLists.txt) and the list does (own_mods_list.cmake).
bool playersFile(const std::string& smallName) {
    for (const char* stem : {"store.", "settings."})
        if (smallName.rfind(stem, 0) == 0) {
            const std::string rest = smallName.substr(strlen(stem));
            if (rest.rfind("json", 0) == 0 || rest.rfind("before-", 0) == 0) return true;
        }
    return smallName.find(".before-") != std::string::npos || endsWith(smallName, ".part");
}
// A test of a mod of ours, by its name in small letters: not in the normal package. The same rule: CMakeLists.txt (install),
// cmake/own_mods_list.cmake and tools/own_mods.py.
bool testPath(const std::string& folder, const std::string& smallPath) {
    const std::string name = nameOf(smallPath);
    return name == "test.lua" || endsWith(name, "_test.lua") || folder == "probe";
}
// What the host or a mod of ours could run: no file of that kind may lie in the folder beside the ones of the list.
bool codeFile(const std::string& smallName) { return endsWith(smallName, ".lua") || endsWith(smallName, ".luau") || smallName == "manifest.ini"; }

struct Seen {  // the path with '/', as it is written on the disk
    std::string path;
    uint64_t time, size;
    bool operator==(const Seen& o) const { return time == o.time && size == o.size && path == o.path; }
};
constexpr size_t kFilesMost = 5000;
constexpr int kDeepMost = 8;
bool lookThrough(const std::wstring& dir, const std::wstring& below, int deep, std::vector<Seen>* out) {
    WIN32_FIND_DATAW f;
    const HANDLE walk = FindFirstFileExW((dir + L"\\" + below + L"*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (walk == INVALID_HANDLE_VALUE) return deep > 0;  // the mod's folder itself has to be there
    bool good = true;
    do {
        const std::wstring name = f.cFileName;
        if (name == L"." || name == L"..") continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            // A link is not followed: what the list names behind it is then missing, and the mod is not as built.
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) good = deep < kDeepMost && lookThrough(dir, below + name + L"\\", deep + 1, out);
            continue;
        }
        std::string path = lh::toUtf8(below + name);
        for (char& c : path) if (c == '\\') c = '/';
        out->push_back({std::move(path), static_cast<uint64_t>(f.ftLastWriteTime.dwHighDateTime) << 32 | f.ftLastWriteTime.dwLowDateTime, static_cast<uint64_t>(f.nFileSizeHigh) << 32 | f.nFileSizeLow});
        good = out->size() <= kFilesMost;
    } while (good && FindNextFileW(walk, &f));
    FindClose(walk);
    return good;
}
// A look that found every file with the time and size of the look before needs no second reading - but only when each file has lain there
// for a while: two writings in the same tick of the clock give the same time, and a file of the same length would pass for the old one.
constexpr uint64_t kSettled = 3ull * 10'000'000;  // 3 s, in the 100 ns of a file's time
uint64_t timeNow() {
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    return static_cast<uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime;
}
bool settled(const std::vector<Seen>& files, uint64_t now) {
    return std::all_of(files.begin(), files.end(), [now](const Seen& f) { return f.time + kSettled < now; });  // one from the future never is
}

// A file of the mod with every line end as LF; false: it is not there, is held by somebody for longer than a moment, or is over 4 MB.
bool readPlain(const std::wstring& dir, const std::string& path, std::string* text, bool* held) {
    std::wstring file = dir + L"\\" + lh::toWide(path);
    for (wchar_t& c : file) if (c == L'/') c = L'\\';
    lh::Reading got = lh::Reading::held;
    for (int tries = 0; tries < 8 && got == lh::Reading::held; ++tries) {
        if (tries) Sleep(15);
        got = lh::readWhole(file, text);
    }
    if (got == lh::Reading::held) *held = true;
    if (got != lh::Reading::done) return false;
    size_t to = 0;
    for (size_t at = 0; at < text->size(); ++at)
        if (!((*text)[at] == '\r' && at + 1 < text->size() && (*text)[at + 1] == '\n')) (*text)[to++] = (*text)[at];
    text->resize(to);
    return true;
}
struct Known { std::vector<Seen> files; const OwnList* list = nullptr; unsigned turn = 0; bool asBuilt = false; std::string why; };  // in this run of the game only, never on the disk
std::map<std::wstring, Known>& known() {
    static std::map<std::wstring, Known> all;
    return all;
}

// ---- the list that came with newer mods, signed by us
// Looked for where an archive of mods puts it: <mods>\VINCO\VINCO-MODS.txt for a mod in <mods>\scripts\<folder>. It is read again only when
// one of its two files has another time or size. Without a key in the program nothing is looked for at all.
struct Signed {
    std::wstring base;        // <mods>\VINCO\, the place of the last look
    uint64_t stamp[4] = {};   // time and size of the list and of its signature then
    signedlist::List said;    // the texts the pointers below show to
    std::vector<OwnList::File> files;
    std::vector<OwnList::Mod> mods;
    OwnList list;             // count 0: there is none that counts
    std::string state = "none";
    unsigned turn = 0;        // one more with every reading
};
Signed g_signed;
uint8_t g_testKey[64] = {};  // of a test, in the place of the program's (modsKeyForTests)

const uint8_t* keyNow() { return signedlist::noKey(g_testKey) ? kModsKey : g_testKey; }
void stampOf(const std::wstring& file, uint64_t* time, uint64_t* size) {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    *time = *size = 0;
    if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return;
    *time = static_cast<uint64_t>(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime;
    *size = (static_cast<uint64_t>(d.nFileSizeHigh) << 32 | d.nFileSizeLow) + 1;  // 0 stays "not there"
}
// The signed list for a mod in this folder, or null. Called with g_lock held.
const OwnList* signedFor(const std::wstring& modDir) {
    if (signedlist::noKey(keyNow())) return nullptr;
    const size_t mod = modDir.find_last_of(L'\\');
    const size_t scripts = mod == std::wstring::npos || mod == 0 ? std::wstring::npos : modDir.find_last_of(L'\\', mod - 1);
    if (scripts == std::wstring::npos) return nullptr;
    const std::wstring base = modDir.substr(0, scripts) + L"\\VINCO\\";
    const std::wstring listFile = base + lh::toWide(signedlist::kListName), signFile = base + lh::toWide(signedlist::kSignName);
    uint64_t stamp[4];
    stampOf(listFile, &stamp[0], &stamp[1]), stampOf(signFile, &stamp[2], &stamp[3]);
    Signed& s = g_signed;
    if (s.turn && s.base == base && std::equal(stamp, stamp + 4, s.stamp)) return s.list.count ? &s.list : nullptr;
    s.base = base, std::copy(stamp, stamp + 4, s.stamp), ++s.turn;
    s.said = {}, s.files.clear(), s.mods.clear(), s.list = {}, s.state = "none";
    if (!stamp[1]) return nullptr;
    std::string text, signature, why;
    if (stamp[1] > signedlist::kListMost + 1 || lh::readWhole(listFile, &text) != lh::Reading::done) return s.state = "not taken: the list cannot be read", nullptr;
    if (!stamp[3] || stamp[3] > 4096 || lh::readWhole(signFile, &signature) != lh::Reading::done) return s.state = "not taken: it has no signature", nullptr;
    if (!signedlist::accept(keyNow(), text, signature, VINCO_RELEASE_TEXT, &s.said, &why)) return s.state = "not taken: " + why, nullptr;
    for (const signedlist::List::File& f : s.said.files) s.files.push_back({f.path.c_str(), f.sum.c_str()});
    for (const signedlist::List::Mod& m : s.said.mods) s.mods.push_back({m.folder.c_str(), m.sum.c_str(), static_cast<unsigned>(m.first), static_cast<unsigned>(m.count)});
    s.list = {s.mods.data(), s.mods.size(), s.files.data()};
    s.state = "mods " + s.said.version;
    return &s.list;
}
const OwnList::Mod* modOf(const OwnList* list, const std::string& folder) {
    for (size_t i = 0; list && i < list->count; ++i)
        if (folder == list->mods[i].folder) return &list->mods[i];
    return nullptr;
}

}  // namespace

const OwnList& ownList() { return *g_list; }
const char* ownListMark() { return built::kMark; }
const char* ownPlayMark() { return built::kPlayMark; }
bool ownListOfTheSource() { return built::kOfTheSource; }
void ownListForTests(const OwnList* list) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_list = list ? list : &kBuilt, known().clear();
}
void modsKeyForTests(const unsigned char* key) {
    const std::lock_guard<std::mutex> lock(g_lock);
    if (key) memcpy(g_testKey, key, sizeof g_testKey);
    else memset(g_testKey, 0, sizeof g_testKey);
    g_signed = {}, known().clear();
}
std::string signedListState() {
    const std::lock_guard<std::mutex> lock(g_lock);
    return signedlist::noKey(keyNow()) ? "this version takes none" : g_signed.state;
}
std::string signedModsVersion() {
    const std::lock_guard<std::mutex> lock(g_lock);
    return g_signed.list.count ? g_signed.said.version : std::string();
}

bool testFile(const std::string& folder, const std::string& path) { return testPath(folder, small(path)); }
void testsMayLack(bool yes) {
    const std::lock_guard<std::mutex> lock(g_lock);
    g_testsMayLack = yes, known().clear();
}
bool testsLack() { return g_testsMayLack; }
bool cameWithUs(const std::string& folder) {
    const std::lock_guard<std::mutex> lock(g_lock);
    return modOf(g_list, folder) || modOf(&g_signed.list, folder);  // the signed one as it was at the last look at a mod
}
TestFile readOwnTest(const std::wstring& dir, const std::string& folder, const std::string& path, std::string* text) {
    text->clear();
    std::string sum, other;  // of the build's list and of the signed one; "" when it names no such file
    {
        const std::lock_guard<std::mutex> lock(g_lock);
        const OwnList* const lists[2] = {g_list, signedFor(dir)};
        for (int l = 0; l < 2; ++l)
            if (const OwnList::Mod* const mod = modOf(lists[l], folder))
                for (unsigned k = 0; k < mod->count; ++k)
                    if (const OwnList::File& file = lists[l]->files[mod->first + k]; small(file.path) == small(path)) (l ? other : sum) = file.sum;
    }
    std::wstring file = dir + L"\\" + lh::toWide(path);
    for (wchar_t& c : file) if (c == L'/') c = L'\\';
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) return TestFile::missing;
    bool held = false;
    if ((sum.empty() && other.empty()) || !readPlain(dir, path, text, &held)) return text->clear(), TestFile::other;
    if (const std::string is = sha256(*text); is != sum && is != other) return text->clear(), TestFile::other;
    return TestFile::same;
}

std::vector<OwnFile> filesOfMod(const std::wstring& dir, std::string* why) {
    std::string none, text;
    std::string& reason = why ? *why : none;
    std::vector<Seen> seen;
    std::vector<OwnFile> out;
    if (!lookThrough(dir, L"", 0, &seen)) return reason = "the folder cannot be read, or holds too much", out;
    std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return a.path < b.path; });
    bool held = false;
    for (const Seen& f : seen) {
        if (playersFile(small(nameOf(f.path)))) continue;
        if (!readPlain(dir, f.path, &text, &held)) return reason = f.path + " cannot be read", std::vector<OwnFile>();
        out.push_back({f.path, sha256(text)});
    }
    return out;
}
std::string sumOfMod(const std::vector<OwnFile>& files) {
    std::string listing;
    for (const OwnFile& f : files) listing += f.path + "\n" + f.sum + "\n";
    return sha256(listing);
}

namespace {
// One list against what lies in the folder: "" when the mod is as that list says.
std::string against(const OwnList& list, const OwnList::Mod& mod, const std::wstring& dir, const std::string& folder, const std::vector<Seen>& seen, bool testsLackHere, bool* held) {
    std::string reason;
    // No other file that could be run lies beside the ones of the list ...
    std::vector<std::string> listed;
    for (unsigned i = 0; i < mod.count; ++i) listed.push_back(small(list.files[mod.first + i].path));
    std::sort(listed.begin(), listed.end());
    for (const Seen& f : seen) {
        const std::string path = small(f.path);
        if (testsLackHere && testPath(folder, path)) continue;  // left from another version, or the pack: nothing reads it but readOwnTest
        if (!std::binary_search(listed.begin(), listed.end(), path) && codeFile(nameOf(path))) { reason = f.path + " does not belong to it"; break; }
    }
    // ... and each of the list is there as it came.
    std::string text;
    for (unsigned i = 0; i < mod.count && reason.empty(); ++i) {
        const OwnList::File& file = list.files[mod.first + i];
        if (testsLackHere && testPath(folder, small(file.path))) continue;
        bool heldNow = false;
        if (!readPlain(dir, file.path, &text, &heldNow)) reason = std::string(file.path) + (heldNow ? " is in use by another program" : " is missing");
        else if (sha256(text) != file.sum) reason = std::string(file.path) + " was changed";
        *held = *held || heldNow;
    }
    return reason;
}
}  // namespace

bool ownModAsBuilt(const std::wstring& dir, const std::string& folder, const std::string& author, std::string* why) {
    std::string none;
    std::string& reason = why ? *why : none;
    reason.clear();
    if (author.rfind("VINC", 0) != 0) return reason = "it names another author", false;
    const std::lock_guard<std::mutex> lock(g_lock);
    // The list of this build, and the signed one that newer mods brought: the mod is ours when it is as one of the two says.
    const OwnList* const lists[2] = {g_list, signedFor(dir)};
    const OwnList::Mod* const mods[2] = {modOf(lists[0], folder), modOf(lists[1], folder)};
    if (!mods[0] && !mods[1]) return reason = "no mod of this name came with this version", false;
    std::vector<Seen> seen;
    const uint64_t now = timeNow();  // before the look: what is written from here on has a later time
    if (!lookThrough(dir, L"", 0, &seen)) return reason = "its folder cannot be read, or holds too much", false;
    std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return a.path < b.path; });
    Known& last = known()[dir];
    if (last.list == lists[0] && last.turn == g_signed.turn && last.files == seen) return reason = last.why, last.asBuilt;
    // Of Game probe every file is a test. If those were let through unread here, any mod in a folder of that name would be ours: it is
    // compared whole, in the normal version, too.
    const bool testsLackHere = g_testsMayLack && folder != "probe";
    bool held = false, good = false;
    for (int l = 0; l < 2 && !good; ++l) {
        if (!mods[l]) continue;
        const std::string whyNot = against(*lists[l], *mods[l], dir, folder, seen, testsLackHere, &held);
        good = whyNot.empty();
        reason = good ? std::string() : whyNot;  // of the signed list when both say no: it is the newer one
    }
    // Kept only when it is sure for the next look: no file held (not known yet), none written a moment ago (see kSettled).
    if (!held && settled(seen, now)) last = {std::move(seen), lists[0], g_signed.turn, good, reason};
    else last = {};
    return good;
}

bool changedOwnMod(const std::wstring& dir, const std::string& folder, const std::string& author, std::string* why) {
    if (author.rfind("VINC", 0) != 0) return false;
    std::string reason;
    if (ownModAsBuilt(dir, folder, author, &reason)) return false;  // first: that look reads the signed list, which may name a mod this build does not know
    if (!ownMod(folder, author) && !cameWithUs(folder)) return false;
    if (why) *why = reason;
    return true;
}

}  // namespace vhmods
