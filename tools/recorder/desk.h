#pragma once
// The small text files between the panel and the program, and a thread of their own for them: while it films nobody waits for a disk or for a virus scanner
// that looks into a file first. What stands in them is believed only as far as it can be read: a size, a number in its range, a word that is known.
#include "base.h"

#include <atomic>
#include <charconv>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>

namespace rec {
// The whole of a small file; empty when it is not there, or larger than MOST.
inline std::string textOf(const path& p, size_t most) {
    const HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER n{};
    std::string text;
    if (GetFileSizeEx(f, &n) && n.QuadPart > 0 && static_cast<uint64_t>(n.QuadPart) <= most) {
        DWORD got = 0;
        text.resize(static_cast<size_t>(n.QuadPart));
        if (!ReadFile(f, text.data(), static_cast<DWORD>(text.size()), &got, nullptr)) got = 0;
        text.resize(got);
    }
    CloseHandle(f);
    return text;
}
// Whole or not at all: whoever reads it never finds half of it.
inline bool put(const path& to, const std::string& text) {
    const path next = path(to).replace_extension(".new");
    const HANDLE f = CreateFileW(next.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD done = 0;
    bool good = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &done, nullptr) && done == text.size();
    CloseHandle(f);
    good = good && MoveFileExW(next.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING);
    if (!good) DeleteFileW(next.c_str());
    return good;
}
inline bool diskFull(const path& folder) {
    std::error_code e;
    const auto room = std::filesystem::space(folder, e);
    return !e && room.available < 2ull << 30;
}
// The number a word is, all of it and in its range; else nothing.
template <class N> std::optional<N> numberIn(const std::string& s, N low, N high) {
    N v{};
    const auto [end, wrong] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (s.empty() || wrong != std::errc{} || end != s.data() + s.size() || !(v >= low && v <= high)) return {};
    return v;
}
// A name out of a file, as the name of a film: letters, digits, - and _, and none that Windows keeps for itself.
inline std::string plainName(const std::string& s) {
    std::string name;
    for (const char c : s) if (name.size() < 60 && ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) name += c;
    for (const char* kept : {"con", "prn", "aux", "nul"}) if (!_stricmp(name.c_str(), kept)) return "take-" + name;
    if (name.size() == 4 && (!_strnicmp(name.c_str(), "com", 3) || !_strnicmp(name.c_str(), "lpt", 3))) return "take-" + name;
    return name;
}

// ---- the word of Film or of the panel: take.txt, "VINCO take 1", "state ready|on|off", "number 3", "whole 1", and if it likes "name 03-coast-road" ----------
struct Word {
    std::string text, state, name;
    int number = 0;
    bool whole = true;
    // Of the line that begins with KEY.
    std::string of(const char* key) const {
        const size_t at = text.find("\n" + std::string(key) + " ");
        if (at == std::string::npos) return {};
        const size_t from = at + std::strlen(key) + 2, end = text.find_first_of("\r\n", from);
        return text.substr(from, end - from);
    }
    template <class N> std::optional<N> in(const char* key, N low, N high) const { return numberIn<N>(of(key), low, high); }
    static std::optional<Word> read(std::string text) {
        if (text.compare(0, 13, "VINCO take 1\n") != 0 || text.back() != '\n') return {};  // another file, or half of one
        Word w;
        w.text = std::move(text);
        w.state = w.of("state"), w.number = w.in<int>("number", 0, 1 << 30).value_or(0), w.whole = w.of("whole") != "0", w.name = plainName(w.of("name"));
        if (w.state != "ready" && w.state != "on" && w.state != "off" && w.state != "join") return {};
        return w;
    }
};

// Where in the picture of the game stands what matters, by the panel: aim.txt, "VINCO aim 1", "on 1", "x 0.431" (0 to 1 from the left), "v 0.10" (its way in
// a second), "cut 4" (another number: the camera has jumped).
struct Aim {
    double x = 0.5, v = 0;
    int cut = 0;
    bool on = false;
    static std::optional<Aim> read(const std::string& text) {
        if (text.compare(0, 12, "VINCO aim 1\n") != 0 || text.back() != '\n') return {};
        Word w;
        w.text = text;
        const auto on = w.in<int>("on", 0, 1), cut = w.in<int>("cut", 0, 1 << 30);
        const auto x = w.in<double>("x", -0.5, 1.5), v = w.in<double>("v", -20., 20.);
        if (!on || !cut || (*on && (!x || !v))) return {};
        return Aim{x.value_or(0.5), v.value_or(0), *cut, *on != 0};
    }
};

class Desk {
public:
    struct Said { size_t from; Word word; };
    // SIGNALS: the files that are looked at, a hundred times a second. What stands there from before counts for nothing.
    Desk(const std::vector<path>& signals, path aim) : aim_(std::move(aim)) {
        for (const path& p : signals) files_.push_back({p, stampOf(p), textOf(p, kMost)});
        aim_.stamp = stampOf(aim_.at);
        thread_ = std::thread([this] { run(); });
    }
    ~Desk() {
        end_ = true;
        if (thread_.joinable()) thread_.join();
    }
    std::deque<Said> said() { std::lock_guard<std::mutex> lock(gate_); return std::exchange(said_, {}); }
    // The newest place, once, and when it came.
    std::optional<std::pair<Aim, int64_t>> aim() { std::lock_guard<std::mutex> lock(gate_); return std::exchange(place_, {}); }
    void follow(bool is) { follows_ = is; }
    void answer(const path& to, std::string text) { std::lock_guard<std::mutex> lock(gate_); answerTo_ = to, answer_ = std::move(text); }
    void watch(const path& folder) { std::lock_guard<std::mutex> lock(gate_); disk_ = folder, full_ = false; }  // empty: no longer
    bool full() const { return full_; }

private:
    static constexpr size_t kMost = 4096;
    struct Stamp { uint64_t when = 0, size = 0; bool operator==(const Stamp&) const = default; };
    struct File {
        path at;
        Stamp stamp;
        std::string text;
        File(path p, Stamp s = {}, std::string t = {}) : at(std::move(p)), stamp(s), text(std::move(t)) {}
    };
    static Stamp stampOf(const path& p) {
        WIN32_FILE_ATTRIBUTE_DATA d{};
        if (p.empty() || !GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return {};
        return {uint64_t{d.ftLastWriteTime.dwHighDateTime} << 32 | d.ftLastWriteTime.dwLowDateTime, uint64_t{d.nFileSizeHigh} << 32 | d.nFileSizeLow};
    }
    void run() {
        int64_t diskAt = 0;
        for (unsigned turn = 0; !end_; ++turn) {
            Sleep(10);
            for (size_t i = 0; i < files_.size(); ++i) {
                File& f = files_[i];
                const Stamp is = stampOf(f.at);
                if (is == f.stamp && turn % 50) continue;  // twice a second it is read all the same: not every disk is exact about its times
                std::string text = textOf(f.at, kMost);
                if (text.empty() || text == f.text) { if (text == f.text) f.stamp = is; continue; }
                f.stamp = is;
                auto word = Word::read(text);
                if (!word) continue;                       // half written: then it changes again, or half a second later it is read again
                f.text = std::move(text);
                std::lock_guard<std::mutex> lock(gate_);
                if (said_.size() < 64) said_.push_back({i, std::move(*word)});
            }
            if (follows_) if (const Stamp is = stampOf(aim_.at); !(is == aim_.stamp)) {
                if (const auto a = Aim::read(textOf(aim_.at, 512))) {
                    aim_.stamp = is;
                    std::lock_guard<std::mutex> lock(gate_);
                    place_ = {*a, now()};
                }
            }
            path to, disk;
            std::string text;
            {
                std::lock_guard<std::mutex> lock(gate_);
                to = std::exchange(answerTo_, {}), text = std::move(answer_), disk = disk_;
            }
            if (!to.empty()) put(to, text);  // the panel's folder may be gone: then nobody reads it
            if (!disk.empty() && now() > diskAt) {
                diskAt = now() + 3 * kSecond;
                const bool is = diskFull(disk);
                std::lock_guard<std::mutex> lock(gate_);
                if (disk == disk_) full_ = is;
            }
        }
    }
    std::vector<File> files_;
    File aim_;
    std::mutex gate_;
    std::deque<Said> said_;
    std::optional<std::pair<Aim, int64_t>> place_;
    path answerTo_, disk_;
    std::string answer_;
    std::atomic<bool> end_{false}, follows_{false}, full_{false};
    std::thread thread_;
};
}  // namespace rec
