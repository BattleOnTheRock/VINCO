// VINCO: the clock of the game's scripts, and with it the second way to the tick. clock::freeze() and clock::resetAfterPlugin() stand in inner.h.
#pragma once

namespace vinco::clock {

bool prepare();  // start thread, after startNatives(): the detour of GET_GAME_TIMER, prepared and wished for the next commit. False: the log says why

}  // namespace vinco::clock
