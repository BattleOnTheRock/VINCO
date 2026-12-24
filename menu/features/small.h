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
