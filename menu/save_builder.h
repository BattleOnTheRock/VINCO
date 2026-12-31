// SETTINGS > System > Save builder: what can be put into a save you have open, the templates for it, and the order of the steps.
// Here is only what can be decided without a game and without a disk; save_builder.inc does the rest. tests/savebuildertest.cpp includes it alone.
//
// Nothing is written into a save file, by nobody. Each part is one of the changes the menu makes anyway (save_guard.h, kStays); the player
// saves in the game's own menu afterwards, or does not.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace vhbuild {

// In the order they are done. Clothes and the map take longest and come last, so that a stop in the middle costs least.
enum Part { WALLET, ACCOUNT, TRAINING, WEAPONS, GARAGES, COPIES, YOUR_CAR, RELATIONSHIP, STATUS, CLOTHES, WHOLE_MAP, kParts };
enum class Sure { checked, probably, trial };  // checked: seen in the game after saving and loading

struct Info {
    const char* key;    // in a template, never changed again
    const char* title;
    Sure sure;
    std::vector<int> values;  // what the page offers, 0 (off) first and rising; a template may hold anything between the second and the last
};
inline const std::array<Info, kParts>& parts() {
    static const std::array<Info, kParts> all{{
        {"wallet", "Wallet", Sure::checked, {0, 1000, 5000, 10000, 20000}},  // the most the game's own booking gives at once
        {"account", "Bank account", Sure::checked, {0, 10000, 50000, 100000, 250000, 500000, 1000000, 2000000}},
        {"training", "Training", Sure::checked, {0, 2, 3, 4}},      // as the phone counts; 1 is where everybody begins
        {"weapons", "Weapons", Sure::probably, {0, 1, 2, 3, 4, 5}},  // the four sets, every weapon
        {"garages", "Garages with 10 spots", Sure::checked, {0, 1}},
        {"car_copies", "Copies of your parked cars", Sure::checked, {0, 1, 2, 3, 5, 10}},
        {"your_car", "The car you sit in", Sure::probably, {0, 1}},
        {"relationship", "Jason and Lucia", Sure::probably, {0, 1, 2, 3, 4}},
        {"status", "Criminal status", Sure::probably, {0, 1, 2, 3, 4}},
        {"clothes", "Clothes", Sure::trial, {0, 1, 2, 3}},          // 5 of each kind, 20, every piece: so many were never tried
        {"map", "Map", Sure::probably, {0, 1}},
    }};
    return all;
}
inline const Info& info(int part) { return parts()[static_cast<std::size_t>(part)]; }
inline bool within(int part, int value) {
    const std::vector<int>& v = info(part).values;
    return value == 0 || (value >= v[1] && value <= v.back());
}

using Plan = std::array<int, kParts>;  // 0: this part is off
inline int chosen(const Plan& plan) {
    int n = 0;
    for (const int v : plan) n += v != 0;
    return n;
}

struct Template {
    const char* name;
    Plan plan;
};
inline const std::array<Template, 4>& ours() {  //            wallet, account, training, weapons, garages, copies, car, relationship, status, clothes, map
    static const std::array<Template, 4> all{{{"Fresh start with money", {5000, 100000, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
                                              {"Car collector", {5000, 500000, 0, 0, 1, 0, 1, 0, 0, 0, 0}},
                                              {"Fully equipped", {10000, 250000, 4, 5, 1, 0, 0, 0, 0, 1, 0}},
                                              {"Everything there is", {20000, 2000000, 4, 5, 1, 0, 1, 4, 4, 3, 1}}}};
    return all;
}

// ---- A template as a file: names and numbers, nothing else -------------------------------------------------------------------
constexpr std::string_view kFirstLine = "VINCO save template 1";
constexpr std::size_t kTextMost = 4096;  // bytes
constexpr std::size_t kFilesMost = 30;   // so many are listed

inline std::string textOf(const Plan& plan) {
    std::string text(kFirstLine);
    text += "\n# For SETTINGS > System > Save builder. A part that is not named is off.\n";
    for (int i = 0; i < kParts; ++i)
        if (plan[static_cast<std::size_t>(i)]) text += std::string(info(i).key) + "=" + std::to_string(plan[static_cast<std::size_t>(i)]) + "\n";
    return text;
}
struct Read {
    bool ok = false;  // false: that is no template, and nothing of it is used
    Plan plan{};
    int left = 0;     // lines left out: an unknown name, one that came before, no number, a number that is not allowed
};
// The file may come from anybody. A line that is not exactly right is left out and counted; a number is never bent into its limits.
inline Read planOf(std::string_view text) {
    Read r;
    if (text.size() > kTextMost || text.find('\0') != text.npos) return r;
    if (text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);
    std::array<bool, kParts> seen{};
    for (bool first = true; !text.empty(); first = false) {
        const std::size_t end = text.find('\n');
        std::string_view line = text.substr(0, end);
        text.remove_prefix(end == text.npos ? text.size() : end + 1);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (first) {
            if (line != kFirstLine) return r;
            r.ok = true;
            continue;
        }
        if (line.empty() || line.front() == '#') continue;
        const std::size_t is = line.find('=');
        const std::string_view name = line.substr(0, is), digits = is == line.npos ? std::string_view() : line.substr(is + 1);
        int part = 0, value = 0;
        while (part < kParts && name != info(part).key) ++part;
        bool good = part < kParts && !digits.empty() && digits.size() <= 7;  // 2000000 has seven
        for (const char c : digits)
            if (good = good && c >= '0' && c <= '9'; good) value = value * 10 + (c - '0');
        if (!good || seen[static_cast<std::size_t>(part)] || !within(part, value)) {
            ++r.left;
            continue;
        }
        seen[static_cast<std::size_t>(part)] = true;
        r.plan[static_cast<std::size_t>(part)] = value;
    }
    return r;
}

// N places spread evenly over a list of SIZE, the first one always: "5 of each kind" are not five colours of the same shirt.
inline std::vector<std::size_t> spread(std::size_t size, std::size_t n) {
    std::vector<std::size_t> at;
    if (n > size) n = size;
    for (std::size_t i = 0; i < n; ++i) at.push_back(i * size / n);
    return at;
}

// ---- Doing it, step by step --------------------------------------------------------------------------------------------------
enum class What {
    off,      // not asked for
    waiting,  // its turn comes
    going,
    already,  // it was that way
    done,     // read back, where the game lets it be read
    partly,
    refused,  // nothing changed; the words say why
    stopped,  // in the middle: what the words say has changed
    fault     // the game's code failed: nothing more is done, and the save is not to be kept
};
struct Step {
    What what = What::going;
    int64_t reached = 0;  // of a part under way; while it does not move, its patience runs out
    std::string words;    // one sentence for the player
};
struct Line {
    What what = What::off;
    std::string words;
};

struct Game {  // save_builder.inc; a made-up one in the test
    virtual ~Game() = default;
    virtual std::string mustEnd() = 0;             // why everything ends now: a mission, a load, another character. "": go on
    virtual bool rests() = 0;                      // the game stands still or saves: nothing is asked of it, and no time passes
    virtual std::string copySaves() = 0;           // before the first step; "": there is one. Otherwise nothing is done at all
    virtual Step begin(int part, int value) = 0;
    virtual Step goOn(int part, int value) = 0;    // in every tick until it is not going any more
    virtual Step leave(int part, bool late) = 0;   // it is to end now: stopped, or LATE. What was reached; never going
};

class Run {
public:
    static constexpr uint64_t kPatience = 45000;  // ms in which a part has to get further
    static constexpr uint64_t kBetween = 500;     // ms from one part to the next

    bool begin(const Plan& plan, uint64_t now) {
        if (running_ || !chosen(plan)) return false;
        *this = Run();
        running_ = true, plan_ = plan, last_ = now;
        for (std::size_t i = 0; i < lines_.size(); ++i) lines_[i].what = plan[i] ? What::waiting : What::off;
        return true;
    }
    void tick(Game& game, uint64_t now) {
        if (!running_) return;
        const uint64_t passed = now - last_;
        last_ = now;
        if (const std::string why = game.mustEnd(); !why.empty()) return stop(game, why);
        if (game.rests()) return;
        clock_ += passed;
        if (!copied_) {
            if (const std::string why = game.copySaves(); !why.empty()) return stop(game, why);
            copied_ = true;
        }
        if (at_ < 0) {
            if (clock_ < next_) return;
            for (at_ = 0; at_ < kParts && line().what != What::waiting; ++at_) {}
            if (at_ == kParts) return finish({});
            reached_ = 0, moved_ = clock_, line().what = What::going;
            return take(game, game.begin(at_, value()));
        }
        take(game, game.goOn(at_, value()));
    }
    // By the player at any time, or because the game does not allow more. What was not reached stays as "waiting".
    void stop(Game& game, const std::string& why) {
        if (!running_) return;
        if (at_ >= 0) {
            const Step s = game.leave(at_, false);
            line() = {s.what == What::going ? What::stopped : s.what, s.words};
            fault_ = s.what == What::fault;
        }
        finish(why);
    }

    bool running() const { return running_; }
    bool ran() const { return running_ || over_; }
    bool faulted() const { return fault_; }
    const std::string& why() const { return why_; }  // it ended before its end; "": it did not
    const std::array<Line, kParts>& lines() const { return lines_; }
    int count(What what) const {
        int n = 0;
        for (const Line& l : lines_) n += l.what == what;
        return n;
    }

private:
    Line& line() { return lines_[static_cast<std::size_t>(at_)]; }
    int value() const { return plan_[static_cast<std::size_t>(at_)]; }
    void finish(const std::string& why) { running_ = false, over_ = true, why_ = why, at_ = -1; }
    void take(Game& game, Step s) {
        if (s.what == What::going) {
            line().words = s.words;
            if (s.reached != reached_) reached_ = s.reached, moved_ = clock_;
            if (clock_ - moved_ < kPatience) return;
            s = game.leave(at_, true);
            if (s.what == What::going) s.what = What::partly;
        }
        line() = {s.what, s.words};
        if (s.what == What::fault) return fault_ = true, finish(s.words);
        at_ = -1, next_ = clock_ + kBetween;
    }

    bool running_ = false, over_ = false, copied_ = false, fault_ = false;
    int at_ = -1;
    Plan plan_{};
    std::array<Line, kParts> lines_{};
    uint64_t last_ = 0, clock_ = 0, next_ = 0, moved_ = 0;  // clock_: only the time in which the game ran
    int64_t reached_ = 0;
    std::string why_;
};

}  // namespace vhbuild
