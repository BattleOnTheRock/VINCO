// VINCO: keys and pad buttons for the plugins. addKeys(), dropKeys() and dropKeysOf() stand in inner.h.
#pragma once

namespace vinco {

// Tick thread, once per tick before the scripts: tells the plugins' handlers what was pressed or let go since the last tick. Without a window
// of the game in front everything counts as let go. Insert asks for a reload, unless a plugin keeps it for itself at the moment.
void pollKeys();

}  // namespace vinco
