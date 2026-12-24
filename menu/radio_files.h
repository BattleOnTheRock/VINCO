// Your own radio station: what lies in the folder (2026-12-24). The files are only looked at, nothing is ever written there.
//
//   radio\song.mp3 ...              the first station, called like the folder
//   radio\Night Drive\song.flac     a station of its own, with everything in the folders below it
//   ...\announcements\*.mp3         spoken pieces that come between the songs (also ansagen, anuncios); in the first folder: for all stations
//   ...\announcements.txt           written ones, a line each, for the little card
//
// Only files that lie in that folder and on this computer: no links to somewhere else, no drive in the network, nothing that a cloud would
// have to fetch first. So listening to the radio never sends or fetches anything.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "file_core.h"
#include "radio_core.h"
#include "text_core.h"

namespace vinco::radio {

constexpr std::size_t kMostSongs = 6000, kMostStations = 60, kMostSpoken = 200, kMostWritten = 50, kLineLetters = 90;
constexpr int kDeepest = 5;

struct Song {
    std::wstring file;  // below the folder
    std::string name;   // of the file, without its ending
};
struct Station {
    std::string name;
    std::vector<Song> songs, spoken;
    std::vector<std::string> written;
};
struct Found {
    std::vector<Station> stations;
    std::size_t songs = 0;
    int leftOut = 0;      // songs in name, but a link, only in a cloud, or too much
    std::string trouble;  // why there is nothing, in English, one of the texts below
};
inline constexpr const char* kNoFolder = "The folder is not there.";
inline constexpr const char* kNotHere = "The folder is not on this computer";
inline constexpr const char* kNoneWorks = "None of the songs could be played (see the log)";
inline constexpr const char* kNoSongs = "No songs in the folder it can play";

struct FindCloser { void operator()(HANDLE h) const { FindClose(h); } };
struct HandleCloser { void operator()(HANDLE h) const { CloseHandle(h); } };
using FileHandle = std::unique_ptr<void, HandleCloser>;

// A drive of this computer, no \\server and no letter that stands for one.
inline bool onThisComputer(const std::filesystem::path& p) {
    const std::wstring root = p.root_name().wstring();
    if (root.size() != 2 || root[1] != L':' || !p.is_absolute()) return false;
    const UINT kind = GetDriveTypeW((root + L"\\").c_str());
    return kind == DRIVE_FIXED || kind == DRIVE_REMOVABLE || kind == DRIVE_RAMDISK || kind == DRIVE_CDROM;
}
inline bool sameWord(std::wstring_view a, std::wstring_view b) { return CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL; }
inline bool isSpokenFolder(std::wstring_view n) { return sameWord(n, L"announcements") || sameWord(n, L"ansagen") || sameWord(n, L"anuncios"); }

struct Entry { std::wstring name; bool folder; bool fetched; };  // fetched: its bytes are on this disk
inline std::vector<Entry> entriesOf(const std::filesystem::path& folder) {
    std::vector<Entry> out;
    WIN32_FIND_DATAW d{};
    const std::unique_ptr<void, FindCloser> find([&] {
        const HANDLE h = FindFirstFileExW((folder / L"*").c_str(), FindExInfoBasic, &d, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        return h == INVALID_HANDLE_VALUE ? nullptr : h;
    }());
    if (!find) return out;
    do {
        const std::wstring name = d.cFileName;
        if (name == L"." || name == L".." || (d.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) continue;
        if ((d.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && (d.dwReserved0 == IO_REPARSE_TAG_SYMLINK || d.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT)) continue;
        out.push_back({name, (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0, !(d.dwFileAttributes & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))});
    } while (FindNextFileW(find.get(), &d));
    return out;
}

class Scan {
public:
    Scan(std::filesystem::path root, const std::atomic<bool>& stop) : root_(std::move(root)), stop_(stop) {}
    Found run(const std::string& ownName) {
        std::error_code ec;
        if (root_.empty() || !std::filesystem::is_directory(root_, ec)) return out_.trouble = kNoFolder, std::move(out_);
        if (!onThisComputer(root_)) return out_.trouble = kNotHere, std::move(out_);
        Station all;  // only its announcements count, for every station
        Station first;
        first.name = ownName;
        for (const Entry& e : entriesOf(root_)) {
            if (stop_) break;
            if (!e.folder) take(e, L"", first);
            else if (isSpokenFolder(e.name)) spoken(e.name, all);
            else if (out_.stations.size() < kMostStations) {
                Station s;
                s.name = cleanName(textcore::fromWide(e.name), 40);
                into(e.name, s, 1);
                if (!s.songs.empty() && !s.name.empty()) out_.stations.push_back(std::move(s));
            }
        }
        all.written = std::exchange(first.written, {});
        std::sort(out_.stations.begin(), out_.stations.end(), [](const Station& a, const Station& b) { return byName(a.name, b.name) < 0; });
        if (!first.songs.empty()) out_.stations.insert(out_.stations.begin(), std::move(first));
        for (Station& s : out_.stations) {
            const auto less = [](const Song& a, const Song& b) { return byName(textcore::fromWide(a.file), textcore::fromWide(b.file)) < 0; };
            std::sort(s.songs.begin(), s.songs.end(), less);
            if (s.spoken.empty()) s.spoken = all.spoken;
            if (s.written.empty()) s.written = all.written;
            std::sort(s.spoken.begin(), s.spoken.end(), less);
        }
        if (out_.stations.empty()) out_.trouble = kNoSongs;
        return std::move(out_);
    }

private:
    void take(const Entry& e, const std::wstring& below, Station& to) {
        if (sameWord(e.name, L"announcements.txt")) return lines(below.empty() ? e.name : below + L"\\" + e.name, to);
        const std::filesystem::path name(e.name);
        if (kindByName(textcore::fromWide(name.extension().native())) == Kind::none) return;
        const std::wstring file = below.empty() ? e.name : below + L"\\" + e.name;
        if (!e.fetched || out_.songs >= kMostSongs || root_.native().size() + 1 + file.size() >= MAX_PATH) return void(++out_.leftOut);
        ++out_.songs;
        to.songs.push_back({file, textcore::fromWide(name.stem().native())});
    }
    void into(const std::wstring& below, Station& to, int deep) {
        for (const Entry& e : entriesOf(root_ / below)) {
            if (stop_) return;
            if (!e.folder) take(e, below, to);
            else if (isSpokenFolder(e.name)) spoken(below + L"\\" + e.name, to);
            else if (deep < kDeepest) into(below + L"\\" + e.name, to, deep + 1);
        }
    }
    void spoken(const std::wstring& below, Station& to) {
        Station s;
        const std::size_t songs = out_.songs;
        for (const Entry& e : entriesOf(root_ / below)) if (!e.folder && s.songs.size() < kMostSpoken) take(e, below, s);
        out_.songs = songs;  // they are no songs
        to.spoken.insert(to.spoken.end(), s.songs.begin(), s.songs.end());
        if (!s.written.empty()) to.written = std::move(s.written);
    }
    void lines(const std::wstring& file, Station& to) const {
        std::string text;
        if (filecore::readWhole(root_ / file, text, 64 * 1024) != filecore::Read::done) return;
        textcore::Lines all = textcore::Lines::of(std::move(text));
        for (std::string_view l; to.written.size() < kMostWritten && all.next(l);)
            if (std::string line = cleanName(l, kLineLetters); !line.empty()) to.written.push_back(std::move(line));
    }
    std::filesystem::path root_;
    const std::atomic<bool>& stop_;
    Found out_;
};

// Before Windows gets a file to read: it lies where it seems to, and its first bytes are the sound its name says. The answer is why not.
inline const char* refused(const std::filesystem::path& root, const std::wstring& file) {
    const auto whole = [](const std::filesystem::path& p, DWORD flags, std::wstring& name, std::string* head) {
        const HANDLE raw = CreateFileW(p.c_str(), head ? GENERIC_READ : 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, flags, nullptr);
        if (raw == INVALID_HANDLE_VALUE) return false;
        const FileHandle h(raw);
        wchar_t b[1024];
        const DWORD n = GetFinalPathNameByHandleW(raw, b, static_cast<DWORD>(std::size(b)), FILE_NAME_NORMALIZED);
        if (!n || n >= std::size(b)) return false;
        name.assign(b, n);
        if (!head) return true;
        char bytes[kHead];
        DWORD got = 0;
        if (!ReadFile(raw, bytes, sizeof bytes, &got, nullptr)) return false;
        head->assign(bytes, got);
        return true;
    };
    std::wstring home, there;
    std::string head;
    if (!whole(root, FILE_FLAG_BACKUP_SEMANTICS, home, nullptr) || !whole(root / file, 0, there, &head)) return "it cannot be opened";
    if (!home.empty() && home.back() != L'\\') home += L'\\';
    if (there.size() <= home.size() || !sameWord(std::wstring_view(there).substr(0, home.size()), home)) return "it lies somewhere else";
    if (!goodPair(kindByName(textcore::fromWide(std::filesystem::path(file).extension().native())), kindByBytes(head))) return "it is not the kind of sound its name says";
    return nullptr;
}

}  // namespace vinco::radio
