// The functions of the game that the wallet, the bank and the bag use, and how the game's code at each place has to look before one
// of them is called. Pure: the memory is read through a function that the caller gives, so the test can check the table against the
// game's own file.
//
// One rule for all of them:
//  - Looked at are the whole instructions that begin in the first 64 bytes, fewer where the function ends before.
//  - Four-byte distances (calls, far jumps, values elsewhere in the image) count as zero: only they move when the game's code moves.
//  - The sum over the stretch is FNV-1a, 64 bits.
//  - Where the menu itself uses the place that a distance leads to, it has to lead there.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace vhwallet {

struct Distance {
    std::uint8_t at = 0;         // where its four bytes begin; 0: none
    std::uint32_t leadsTo = 0;   // 0: not looked at
};
struct CodeStretch {
    const char* name;
    std::uint32_t rva;
    std::uint8_t length;
    std::uint64_t sum;
    Distance moving[3];
};
constexpr std::size_t kLongestStretch = 64 + 15;  // an instruction has 15 bytes at most

// The places are those of wallet_inventory.h; menu.cpp does not compile when one of them has no row here.
// Build 1794606036. The numbers come out of the game's file; tests/worldhelperstest.cpp compares them with it.
constexpr CodeStretch kWalletCode[] = {
    {"build mark", 0x01BAE8BD, 65, 0x0FE1D8F914685C30ull, {{6}, {53}, {61}}},
    {"inventory of a person", 0x050AB0D0, 27, 0x97A3FFC7E8281B44ull, {{5}}},
    {"balance", 0x00B1EF00, 66, 0x07EFB24CC5E4D592ull, {{37}, {48}}},
    {"pay in", 0x011FC930, 18, 0x7EAD709E2D50106Cull, {{5}, {11, 0x0AB3CD80}}},           // the value that means "no transaction"
    {"pay out", 0x011FC840, 67, 0x466717455A7C7758ull, {{15}, {57}}},                      // the reasons it takes are in the stretch
    {"weapon request", 0x02EE4C60, 66, 0x04A79B9AE2FA4108ull, {{47}, {55}}},
    {"cash now", 0x00B7C9E0, 43, 0xD231E22DE3FDE965ull, {{7, 0x0AB56E38}, {23, 0x050AB0D0}, {35}}},  // the player, his inventory
    {"bank now", 0x00B7C910, 43, 0xD231E22DE3FDE965ull, {{7, 0x0AB56E38}, {23, 0x050AB0D0}, {35}}},
    {"stash now", 0x00B7C990, 43, 0xD231E22DE3FDE965ull, {{7, 0x0AB56E38}, {23, 0x050AB0D0}, {35}}},
    {"total now", 0x00B7CA30, 43, 0xD231E22DE3FDE965ull, {{7, 0x0AB56E38}, {23, 0x050AB0D0}, {35}}},
};

constexpr const CodeStretch* walletCode(std::uint64_t rva) {
    for (const CodeStretch& s : kWalletCode)
        if (s.rva == rva) return &s;
    return nullptr;
}

// `code`: the stretch as it is in memory. It is changed: the distances become zero.
inline bool stretchFits(const CodeStretch& want, std::uint8_t* code) {
    for (const Distance& d : want.moving) {
        if (!d.at) continue;
        std::int32_t away = 0;
        std::memcpy(&away, code + d.at, 4);
        if (d.leadsTo && static_cast<std::int64_t>(want.rva) + d.at + 4 + away != static_cast<std::int64_t>(d.leadsTo)) return false;
        std::memset(code + d.at, 0, 4);
    }
    std::uint64_t sum = 0xCBF29CE484222325ull;
    for (std::size_t i = 0; i < want.length; ++i) sum = (sum ^ code[i]) * 0x100000001B3ull;
    return sum == want.sum;
}
// read(rva, out, bytes) copies from the game's image and says whether it could. A place that is not in the table is never right.
template <class Read>
bool walletCodeRight(std::uint64_t rva, Read read) {
    const CodeStretch* const want = walletCode(rva);
    std::uint8_t code[kLongestStretch] = {};
    return want && read(rva, code, static_cast<std::size_t>(want->length)) && stretchFits(*want, code);
}

}  // namespace vhwallet
