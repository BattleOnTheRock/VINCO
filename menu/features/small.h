// Small helpers every feature needs, each written once: answers of an action, money, angles, distances, cutting a text, the largest spot in a mask.
// Pure but for the last part (ending the game, the map's fog), which small.cpp does with Windows and the game.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "../../sdk/vinco/values.h"

namespace vinco {

// ---- What an action answers -------------------------------------------------------------------------------------------
// Code decides by `outcome`, people read `text`. Never compare the text: it may be translated.
enum class Outcome {
    done,        // happened, read back where that is possible
    waiting,     // taken and queued: the tick carries it out
    nothing,     // nothing to do: it is that way already, or 0 was asked for
    refused,     // a rule of ours, a limit or the player's situation forbids it
    busy,        // another one is under way: ask again later
    notHere,     // not in this build of the game, or its code was changed by somebody
    unreadable,  // the game's memory did not give a usable value
    failed,      // tried, and it did not happen
    fault        // the game's code faulted: do not go on
};
struct Answer {
    Outcome outcome = Outcome::nothing;
    int64_t amount = 0;  // what really changed: dollars, pieces, people
    std::string text;    // one sentence for the player
    bool ok() const { return outcome == Outcome::done || outcome == Outcome::waiting; }
};

// ---- Money ------------------------------------------------------------------------------------------------------------
std::string moneyText(int64_t dollars);    // "$1,234,567"; -1 is "cannot be read": "$ ?"; less than that "-$2"
std::string moneyChange(int64_t dollars);  // "+$210", "-$1", "$0"
std::string moneyRounded(double dollars);  // to the nearest dollar; -1 is one dollar less than nothing here. Not a number: "$ ?"

// ---- Angles -----------------------------------------------------------------------------------------------------------
constexpr float kDegree = 0.01745329252f;  // one degree in radians
Vector3 forwardOf(Vector3 rotation);       // where something with this rotation looks. Radians, as the game gives them
float shortTurn(float degrees);            // the same angle in (-180, 180]; not a number: 0

// ---- Distances --------------------------------------------------------------------------------------------------------
// How long a way is on the map, without the height: dx and dy are the differences of two places.
inline float onTheMap(float dx, float dy) { return std::sqrt(dx * dx + dy * dy); }

// ---- Texts ------------------------------------------------------------------------------------------------------------
// At most `letters` letters (UTF-8, never cut inside one); a shortened text ends with an ellipsis, which counts as one.
std::string shorten(const std::string& text, std::size_t letters);

// ---- The largest spot in a mask ---------------------------------------------------------------------------------------
// n x n cells, 0 = empty. A spot is what hangs together over sides and corners. It counts when it has `least` cells or more, does not
// touch the edge, is less than three times as long as wide and fills more than a third of its box. Of two equal ones the upper one wins.
struct MaskSpot {
    bool ok = false;
    float dx = 0, dy = 0;  // its middle, seen from the middle of the mask
    int size = 0;          // cells
};
inline MaskSpot largestSpot(const std::vector<uint8_t>& mask, int n, int least) {
    MaskSpot best;
    if (n < 3 || mask.size() < static_cast<std::size_t>(n) * static_cast<std::size_t>(n)) return best;
    std::vector<uint8_t> open(mask.begin(), mask.begin() + static_cast<std::ptrdiff_t>(n) * n);
    std::vector<int> todo;
    for (int start = 0; start < n * n; ++start) {
        if (!open[static_cast<std::size_t>(start)]) continue;
        int size = 0, left = n, right = -1, top = n, bottom = -1;
        int64_t sumX = 0, sumY = 0;
        open[static_cast<std::size_t>(start)] = 0;
        todo.assign(1, start);
        while (!todo.empty()) {
            const int at = todo.back(), x = at % n, y = at / n;
            todo.pop_back();
            ++size, sumX += x, sumY += y;
            left = std::min(left, x), right = std::max(right, x), top = std::min(top, y), bottom = std::max(bottom, y);
            for (int ny = std::max(0, y - 1); ny <= std::min(n - 1, y + 1); ++ny)
                for (int nx = std::max(0, x - 1); nx <= std::min(n - 1, x + 1); ++nx) {
                    uint8_t& cell = open[static_cast<std::size_t>(ny * n + nx)];
                    if (cell) cell = 0, todo.push_back(ny * n + nx);
                }
        }
        const int w = right - left + 1, h = bottom - top + 1;
        if (size < least || size <= best.size) continue;
        if (left == 0 || top == 0 || right == n - 1 || bottom == n - 1) continue;
        if (std::max(w, h) >= 3 * std::min(w, h) || size * 3 <= w * h) continue;
        const float middle = static_cast<float>(n - 1) / 2.f;
        best = {true, static_cast<float>(sumX) / static_cast<float>(size) - middle, static_cast<float>(sumY) / static_cast<float>(size) - middle, size};
    }
    return best;
}

// ---- What is kept under the number of a thing -------------------------------------------------------------------------
// The game gives the number of a thing that is gone to a new one, at the latest after a load. So whatever is kept "for this vehicle" is kept
// with its model, and is forgotten as soon as the number names another one. A model of 0 means that the game did not say: that proves
// nothing and forgets nothing. No game in here: the caller reads the model.
constexpr bool stillThatModel(uint64_t kept, uint64_t now) { return !kept || !now || kept == now; }
// At most `most` things; the one that was taken (take) longest ago makes room for a new one.
template <class T>
class ByThing {
public:
    struct One {
        Entity thing;
        uint64_t model = 0;
        T kept{};
        uint64_t turn = 0;  // of the last take
    };
    explicit ByThing(std::size_t most) : most_(most ? most : 1) {}
    // What is kept for it, null: nothing. `forgot` is set to true when something was kept under this number for another model: that is
    // gone now. It is left alone otherwise.
    T* find(const Entity& thing, uint64_t model, bool* forgot = nullptr) {
        One* const one = known(thing, model, forgot);
        return one ? &one->kept : nullptr;
    }
    // The same, begun empty when nothing is kept for it.
    T& take(const Entity& thing, uint64_t model, bool* forgot = nullptr) {
        One* one = known(thing, model, forgot);
        if (!one) {
            if (all_.size() >= most_) all_.erase(std::min_element(all_.begin(), all_.end(), [](const One& l, const One& r) { return l.turn < r.turn; }));
            all_.push_back({thing, model, T{}, 0});
            one = &all_.back();
        }
        one->turn = ++turns_;
        return one->kept;
    }
    bool has(const Entity& thing) const {  // under this number, whatever the model: for whoever wants to save the question for it
        return std::any_of(all_.begin(), all_.end(), [&](const One& o) { return o.thing == thing; });
    }
    bool forget(const Entity& thing) { return forgetIf([&](const One& o) { return o.thing == thing; }) != 0; }
    template <class Gone>
    std::size_t forgetIf(Gone&& gone) {  // gone(const One&); how many went
        const std::size_t before = all_.size();
        all_.erase(std::remove_if(all_.begin(), all_.end(), [&](const One& o) { return gone(o); }), all_.end());
        return before - all_.size();
    }
    void clear() { all_.clear(); }
    bool empty() const { return all_.empty(); }
    std::size_t size() const { return all_.size(); }
    std::vector<One>& all() { return all_; }  // to look at each or change what is kept; adding and removing only through the functions above
    const std::vector<One>& all() const { return all_; }

private:
    One* known(const Entity& thing, uint64_t model, bool* forgot) {
        for (std::size_t n = 0; n < all_.size(); ++n) {
            if (!(all_[n].thing == thing)) continue;
            if (stillThatModel(all_[n].model, model)) {
                if (!all_[n].model) all_[n].model = model;  // known from now on
                return &all_[n];
            }
            all_.erase(all_.begin() + static_cast<std::ptrdiff_t>(n));
            if (forgot) *forgot = true;
            return nullptr;
        }
        return nullptr;
    }
    std::vector<One> all_;
    std::size_t most_;
    uint64_t turns_ = 0;
};

// ---- A load -----------------------------------------------------------------------------------------------------------
// After a load every number of a thing may name another one. A feature that keeps something under such numbers says so once, and
// loadCame() lets each of them forget it. The same model under the same number is what ByThing cannot tell apart.
using ForgetThings = void (*)();
inline std::vector<ForgetThings>& forgetters() {
    static std::vector<ForgetThings> all;
    return all;
}
inline bool forgetAtLoad(ForgetThings forget) {  // true, so that a file can say it with one constant; saying it twice counts once
    std::vector<ForgetThings>& all = forgetters();
    if (forget && std::find(all.begin(), all.end(), forget) == all.end()) all.push_back(forget);
    return true;
}
inline void loadCame() {  // script thread
    for (const ForgetThings forget : forgetters()) forget();
}
// When the game's loading screen has gone: over() is true once then. Asked in every tick with what the game says.
struct LoadWatch {
    bool screen = false;
    bool over(bool screenNow) {
        const bool ended = screen && !screenNow;
        screen = screenNow;
        return ended;
    }
};

// ---- Ending the game --------------------------------------------------------------------------------------------------
constexpr const wchar_t* kOverlayClass = L"VINCOHookOverlay";  // the overlay's window class (layer-names 5)
struct TopWindow {                                             // what the choice needs to know of a window of this process
    void* handle = nullptr;
    int64_t area = 0;
    bool visible = false, owned = false;  // owned: it belongs to another window, as the overlay does
    std::wstring kind;                    // window class
};
void* gameWindowOf(const std::vector<TopWindow>& all);  // the largest visible one that is neither console nor overlay; null: none
// Asks the game's window to close and ends the process after `patience` ms if it still runs; at once when there is no window.
// A save that has begun by then is let finish first, for half a minute at most.
// `before` is called in here as soon as it is sure that the game ends: the end itself may come from another thread, which may not read the rows.
Answer quitGame(uint32_t patience = 10000, void (*before)() = nullptr);
void tickQuit();  // each tick, script thread: watches whether the closing game saves

// ---- The map's fog ----------------------------------------------------------------------------------------------------
enum class FogCall { none, hide, giveBack };
struct FogSwitch {  // hidden: said again every 2 s; off: said once
    bool hidden = false;
    uint64_t next = 0;
    FogCall tick(bool on, uint64_t now);
};
void tickMapFog(bool hide, uint64_t now);  // script thread

}  // namespace vinco
