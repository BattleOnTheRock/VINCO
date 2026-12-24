// VINCO: the first start of 1.0 beside an older version: what belongs to the player is copied into the new folder. Old names on purpose.
// Files only, nothing of the hook and nothing of Windows, so that a test can run it on two folders.
#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace vinco {

struct TakeOver {
    int copied = 0, there = 0, failed = 0;  // files; there: in the new folder already, so they stay as they are
    std::vector<std::string> lines;         // for the log, UTF-8: one for each file, and the result. Empty: it was done in an earlier start
};

// oldFolder: where the new hook lies (mods). newFolder: VINCO in it. oldFiles: one of our old program files lies in oldFolder (hasOldFiles()).
// Nothing is moved, changed or written over; nothing is taken without a sign that the files are ours. The marker VINCO_Takeover.txt is written
// when nothing failed, and from then on nothing happens any more. Never throws.
TakeOver takeOver(const std::filesystem::path& oldFolder, const std::filesystem::path& newFolder, bool oldFiles);
bool tookOver(const std::filesystem::path& newFolder);  // the marker is there

}  // namespace vinco
