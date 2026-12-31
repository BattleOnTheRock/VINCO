// The game's two archives: finding their folder, opening them read-only, unpacking one resource.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "model_index.h"
#include "space.h"

namespace studio {

// The folders to look in, best first: what the process was started with (`arguments`, the program's own name first), then `more`
// (environment, own folders). Whole paths on a drive letter; empty and other ones are left out.
std::vector<std::wstring> placesToLook(const std::vector<std::wstring>& arguments, const std::vector<std::wstring>& more);
// The same for this process. `module` is the module whose folder counts.
std::vector<std::wstring> placesOfThisProcess(void* module);
// The first of these folders, or of the four above each, that holds both archives. Empty: none.
std::wstring findGameFolder(const std::vector<std::wstring>& places);

class Archives {
public:
    Archives() = default;
    ~Archives() { close(); }
    Archives(const Archives&) = delete;
    Archives& operator=(const Archives&) = delete;

    bool open(const std::wstring& folder);  // both files there and both begin like archives of the game
    void close();
    bool isOpen() const { return file_[0] != nullptr; }
    // Any thread. False: not all of the bytes could be read.
    bool read(int archive, uint64_t at, void* to, uint32_t bytes) const;

private:
    void* file_[2] = {};
};

// Eight models of the index, spread over both archives: does one begin where each should? That is the only proof that index and game belong together.
bool filesFit(const Archives& archives, const Index& index);

// An unpacked resource: the structures, behind them vertices and triangles.
struct Bytes {
    std::unique_ptr<uint8_t[]> data;
    size_t system = 0, graphics = 0;
    const uint8_t* structures() const { return data.get(); }
    const uint8_t* buffers() const { return data.get() + system; }
};

// The game's 64-bit key of a model's name, given in small letters; tools/make_studio_parts.py has the same.
uint64_t keyOf(const std::string& name);

// False: `why` says what is wrong, or stays empty when `stop` said so. A row without a name is held against `key` instead.
bool readResource(const Archives& archives, const FileRow& row, Bytes& out, const Stop& stop, std::string& why, uint64_t key = 0);

}  // namespace studio
