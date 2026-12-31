#pragma once
// The films that lie in the player's folder, for the panel: a list with length and size, and eight small pictures of each. The work is done on a thread of
// its own and only while nothing is filmed. It deletes no film; the small pictures of films that are gone go with them.
#include "base.h"
#include "desk.h"
#include "movie.h"

#include <atomic>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

namespace rec {
constexpr int kStrip = 8, kSmallW = 384, kSmallH = 216;
constexpr size_t kShelf = 48, kMoments = 40;
struct Seen { int w = 0, h = 0; double length = 0; };
Seen strip(const path& film, const path& folder, const std::string& id);  // cut.cpp: writes <id>-1.png to <id>-8.png
void savePng(const path& to, int w, int h, const std::vector<BYTE>& bgr);  // cut.cpp

inline std::atomic<bool> g_leave{false};  // the program is to end: a long work stops where it is

struct Clip { std::string id; path file; Seen seen; };

class Shelf {
public:
    Shelf(path films, path mod) : films_(std::move(films)), mod_(std::move(mod)), work_([this] { run(); }) {}
    ~Shelf() {
        { std::lock_guard<std::mutex> lock(m_); end_ = true; }
        wake_.notify_all(), work_.join();
    }
    void folder(const path& films) { std::lock_guard<std::mutex> lock(m_); if (films != films_) films_ = films, look_ = true, wake_.notify_all(); }
    void look() { std::lock_guard<std::mutex> lock(m_); look_ = true, wake_.notify_all(); }
    void busy(bool is) { busy_ = is; }
    // The clip ID, just filmed, has these moments. They lie in moments.txt of the mod's folder, so they are there after a new start, too.
    void moments(const std::string& id, const std::vector<double>& at) {
        if (id.empty() || at.empty()) return;
        std::lock_guard<std::mutex> lock(m_);
        moments_.emplace_back(id, at);
        if (moments_.size() > kRemembers) moments_.erase(moments_.begin());
        std::string text = "VINCO moments 1\n";
        for (const auto& [name, all] : moments_) text += name + numbers(all) + "\n";
        put(mod_ / "moments.txt", text);
    }
    std::optional<Clip> find(const std::string& id) const {
        std::lock_guard<std::mutex> lock(m_);
        for (const Clip& c : clips_) if (c.id == id) return c;
        return {};
    }
    // take-20261228-221656.mp4 -> t20261228-221656; empty: not a film of this program
    static std::string idOf(const std::wstring& name) {
        const std::string n = utf8(name);
        const bool take = n.compare(0, 5, "take-") == 0;
        if ((!take && n.compare(0, 5, "film-") != 0) || n.size() < 10 || n.size() > 40 || n.substr(n.size() - 4) != ".mp4") return {};
        const std::string body = n.substr(5, n.size() - 9);
        if (body.find_first_not_of("0123456789-") != std::string::npos) return {};
        return (take ? "t" : "f") + body;
    }

private:
    static constexpr size_t kRemembers = 400;
    static std::string numbers(const std::vector<double>& all) {
        std::string s;
        char b[32];
        for (const double v : all) std::snprintf(b, sizeof b, " %.2f", v), s += b;
        return s;
    }
    void remember() {  // what an earlier start wrote; a line that is none is passed over
        std::istringstream in(textOf(mod_ / "moments.txt", 256 << 10));
        std::string line;
        if (!std::getline(in, line) || line != "VINCO moments 1") return;
        while (moments_.size() < kRemembers && std::getline(in, line)) {
            std::istringstream words(line);
            std::string id;
            std::vector<double> all;
            words >> id;
            if (id.size() < 2 || idOf(wide((id[0] == 't' ? "take-" : "film-") + id.substr(1) + ".mp4")) != id) continue;
            for (double v = 0; all.size() < kMoments && words >> v;) if (v >= 0 && v < 360000) all.push_back(v);
            if (!all.empty()) moments_.emplace_back(id, all);
        }
    }
    // Films whose program died while it filmed: called .part still. Nobody has them open, or they are left alone.
    static void rescue(const path& films) {
        std::vector<path> left;
        std::error_code e;
        for (std::filesystem::directory_iterator it(films, e), stop; !e && it != stop; it.increment(e))
            if (it->path().extension() == ".part" && !idOf(it->path().stem().wstring()).empty()) left.push_back(it->path());
        for (const path& p : left) {
            const whole::Found f = whole::make(p);
            const std::string name = utf8(p.stem().wstring());
            if (f.is == whole::Is::held) continue;
            const bool none = f.is == whole::Is::empty || f.is == whole::Is::broken;
            if (none && std::filesystem::file_size(p, e) < 1 << 20) std::filesystem::remove(p, e), say("%s broke off at its beginning: nothing was in it", name.c_str());
            else if (none) say("%s.part broke off and cannot be mended (HEVC cannot). It is left where it is", name.c_str());
            else say(f.is == whole::Is::made ? "%s broke off and is saved: %.0f s" : "%s only had no name yet", utf8(named(p).filename().wstring()).c_str(), f.seconds);
        }
    }
    void run() {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        { std::lock_guard<std::mutex> lock(m_); remember(); }
        for (;;) {
            path films;
            {
                std::unique_lock<std::mutex> lock(m_);
                wake_.wait_for(lock, std::chrono::milliseconds(300), [this] { return end_; });
                if (end_) break;
                if (busy_ || !std::exchange(look_, false)) continue;
                films = films_;
            }
            try { read(films); } catch (const std::exception& e) { say("the list of films: %s", e.what()); }
        }
        if (SUCCEEDED(com)) CoUninitialize();
    }
    void read(const path& films) {
        std::error_code e;
        if (films != rescued_) rescued_ = films, rescue(films);
        std::vector<std::pair<std::string, path>> there;  // the stamp in the name sorts them
        for (std::filesystem::directory_iterator it(films, e), stop; !e && it != stop; it.increment(e))
            if (const std::string id = idOf(it->path().filename().wstring()); !id.empty()) there.emplace_back(id, it->path());
        std::sort(there.begin(), there.end(), [](const auto& a, const auto& b) { return a.first.substr(1) > b.first.substr(1); });
        if (there.size() > kShelf) there.resize(kShelf);
        const path pics = mod_ / "pictures";
        std::filesystem::create_directories(pics, e);
        for (std::filesystem::directory_iterator it(pics, e), stop; !e && it != stop; it.increment(e)) {
            const std::string name = utf8(it->path().stem().wstring());
            const std::string id = name.substr(0, name.rfind('-'));
            std::error_code no;
            if (it->path().extension() == ".png" && std::none_of(there.begin(), there.end(), [&](const auto& t) { return t.first == id; })) std::filesystem::remove(it->path(), no);
        }
        std::vector<Clip> made;
        for (const auto& [id, file] : there) {
            { std::lock_guard<std::mutex> lock(m_); if (end_) return; if (busy_ || look_) { look_ = true; break; } }
            Clip c{id, file, {}};
            const auto known = find(id);
            if (known) c.seen = known->seen;
            else try { c.seen = strip(file, pics, id); } catch (const std::exception&) { continue; }  // being written, or broken
            made.push_back(c);
            if (!known) { std::lock_guard<std::mutex> lock(m_); keep(made); }
        }
        std::lock_guard<std::mutex> lock(m_);
        if (!look_) clips_ = made;
        tell();
    }
    void keep(const std::vector<Clip>& made) {  // what is known by now, the older ones of before behind it
        for (const Clip& c : made) if (std::none_of(clips_.begin(), clips_.end(), [&](const Clip& o) { return o.id == c.id; })) clips_.push_back(c);
        std::sort(clips_.begin(), clips_.end(), [](const Clip& a, const Clip& b) { return a.id.substr(1) > b.id.substr(1); });
        tell();
    }
    void tell() const {
        std::string text = "VINCO clips 1\n";
        char b[120];
        for (const Clip& c : clips_) {
            std::snprintf(b, sizeof b, "clip %s %d %d %.2f\n", c.id.c_str(), c.seen.w, c.seen.h, c.seen.length), text += b;
            for (const auto& [id, all] : moments_) if (id == c.id) { text += "moments " + id + numbers(all) + "\n"; break; }
        }
        put(mod_ / "clips.txt", text);
    }
    mutable std::mutex m_;
    std::condition_variable wake_;
    path films_, mod_, rescued_;
    std::vector<std::pair<std::string, std::vector<double>>> moments_;
    std::vector<Clip> clips_;
    bool look_ = true, end_ = false;
    std::atomic<bool> busy_{false};
    std::thread work_;
};
}  // namespace rec
