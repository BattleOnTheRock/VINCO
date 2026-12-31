// VINCO: pictures and lights of the game that the game draws for a plugin in every one of its frames. A script of a plugin has its turn once in a tick,
// and a tick hangs on one script thread of the game that leaves out about one frame in seven: what is drawn from there is missing in that
// frame. So the hook keeps the list and draws it at the first call of any script of the game in each frame.
#pragma once
#include <atomic>
#include <cstdint>

#include "inner.h"

namespace vinco::onhold {

extern std::atomic<bool> any;         // something is held: the one look that every call of the game's scripts pays for
bool wants(int32_t frame);            // it was not drawn in this frame yet
void draw(int32_t frame);             // on a script thread of the game. Another thread that is at it already: nothing
using Also = bool (*)(int32_t frame);
void also(Also step);                 // called once in each frame, behind all of these and under the lock of this part, until it answers false
// hold(), light() and limitShots(), the functions of the table, stand in inner.h.
struct Trigger {  // the input side's, set by it at the start; without it no shot is ever stopped
    bool (*held)() = nullptr;
    bool (*canHold)() = nullptr;  // the one that was held last can be held on: a pad's, never the mouse button
    void (*hold)(bool on) = nullptr;
};
inline Trigger trigger;

}  // namespace vinco::onhold
