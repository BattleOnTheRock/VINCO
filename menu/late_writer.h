// The thread that writes the menu's files, so that the game's scripts do not stand still until the disk has them (file_core.h, writeSoon).
// From start() to stop() it is what filecore::g_behind points to; before, between and after them every write is done by whoever asks for it.
//
// - The newest text of a file counts: one that has not begun yet is replaced by the next one.
// - What cannot be written (another program has the file open, the disk is full) is tried again, less and less often, and for the menu the
//   text counts all the same. The player hears of it after some seconds, once for each file.
// - A file that somebody else has written since the text was handed over belongs to him: it stays, and the text goes.
#pragma once
#include <string>

namespace vhwriter {

struct Voice {  // both are called on the thread
    void (*log)(const std::string& line) = nullptr;
    void (*tell)(const std::string& text) = nullptr;  // on the screen
};
bool start(const Voice& voice);     // false: Windows gives no thread, and all goes on without one
// Everything is tried once more, however long the disk needs, and what another program holds just now again and again for half a second.
bool stop(unsigned most = 30'000);  // false: not over after so many ms, the thread goes on

}  // namespace vhwriter
