// VINCO: the plugins' scripts. addScript(), wait(), inScript() and endScriptsOf() stand in inner.h.
#pragma once
#include "inner.h"

namespace vinco {

// Tick thread: one turn for every script whose time has come, in the order they were added. A script that was added by one of them has its
// first turn in the next tick. A script that ended is taken away; the log says why, and a notice names the key that brings it back.
void runScripts();

}  // namespace vinco
