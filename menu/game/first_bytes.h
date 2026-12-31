// Where in the game's program the routines lie that the menu calls, reads or changes, and the bytes that show it is them. Before anything is
// done with such a place its bytes are compared (image.h: at, atNow; game_bridge_core.h: proven; map_camera.h: rightBuild). A row whose
// bytes do not fit switches off only what needs it. Bytes and places only: no memory of the game is touched in this file.
//
// The rule for the bytes, the same for every row:
//  - They are the first 16 bytes of the place, always 16. A place in the middle of a routine follows the same rule.
//  - A byte that depends on where Windows loads the program is not compared and stands here as "??". The program file lists such places, its
//    table of relocations. A distance that counts from the instruction itself is the same wherever the program lies: it is compared.
//  - The rows stand in the order of their addresses.
// Nobody writes the bytes by hand: tools/first_bytes.py takes them out of the user's own program file, and with --check it compares them.
// A new place gets a row with its name, its address and code(""), then the tool runs.
#pragma once
#include <cstddef>
#include <cstdint>

namespace vinco::image {

struct Code {  // up to 32 bytes of the game's code
    uint8_t byte[32] = {};
    uint8_t size = 0;
    uint32_t open = 0;  // a bit for each byte that is not compared
};
// code("48 83 EC ??"): anything but pairs of hex digits, pairs of question marks and blanks does not compile where it is a constant.
constexpr Code code(const char* hex) {
    Code c;
    const auto digit = [](char d) { return d >= '0' && d <= '9' ? d - '0' : d >= 'A' && d <= 'F' ? d - 'A' + 10 : throw "not a hex digit"; };
    while (*hex) {
        if (*hex == ' ') { ++hex; continue; }
        if (hex[0] == '?' && hex[1] == '?') {
            c.open |= 1u << c.size, c.byte[c.size++] = 0;
        } else {
            const int high = digit(hex[0]), low = digit(hex[1]);
            c.byte[c.size++] = static_cast<uint8_t>(high * 16 + low);
        }
        hex += 2;
    }
    return c;
}
// Are these the bytes? `now` holds as many as `want`. Where nothing is compared nothing is shown, so the answer is no.
constexpr bool fits(const Code& want, const uint8_t* now) {
    bool compared = false;
    for (std::size_t i = 0; i < want.size; ++i) {
        if (want.open >> i & 1u) continue;
        if (now[i] != want.byte[i]) return false;
        compared = true;
    }
    return compared;
}

// `id` is the address in build 1.0.2.1 and stays for ever; a new build gets a new column. The names are ours.
constexpr std::size_t kColumns = 1;     // as many as vhcompat::kBuilds
constexpr std::size_t kFirstBytes = 16;  // the rule above
struct Row {
    const char* name;
    uint32_t id;
    struct Spot { uint32_t rva; Code first; } build[kColumns];
};
inline constexpr Row kRows[] = {
    {"nothing", 0x0004380, {{0x0004380, code("C3 CC CC CC CC CC CC CC CC CC CC CC CC CC CC CC")}}},
    {"lockTake", 0x0004B40, {{0x0004B40, code("41 57 41 56 56 57 55 53 48 83 EC 28 8B 69 1C 48")}}},
    {"modelByKey", 0x00BF810, {{0x00BF810, code("56 57 55 53 48 85 C9 74 4B 44 8B 15 B4 64 61 07")}}},
    {"usable", 0x0129270, {{0x0129270, code("48 89 D0 48 85 D2 74 0A 89 CA 48 89 C1 E9 0E 00")}}},
    {"pictureMakeBody", 0x034BEB0, {{0x034BEB0, code("41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 68")}}},
    {"motionThere", 0x042E6B0, {{0x042E6B0, code("89 C8 25 00 00 3E 00 3D 00 00 04 00 75 1E 81 E1")}}},
    {"pictureGiveBack", 0x0699250, {{0x0699250, code("56 48 83 EC 20 48 8B 01 48 85 C0 75 06 48 83 C4")}}},
    {"fetchPiece", 0x07A0E80, {{0x07A0E80, code("56 57 48 83 EC 78 4C 89 C8 4C 8B 8C 24 B8 00 00")}}},
    {"visitorCopy", 0x08D04C0, {{0x08D04C0, code("48 85 C9 74 08 C5 F8 10 02 C5 F8 11 01 C3 CC CC")}}},
    {"findRoom", 0x08F8C70, {{0x08F8C70, code("41 57 41 56 41 54 56 57 55 53 48 81 EC 10 01 00")}}},
    {"balance", 0x0B1EF00, {{0x0B1EF00, code("56 57 53 48 81 EC A0 00 00 00 48 89 CE 89 54 24")}}},
    {"inventoryById", 0x0B44D50, {{0x0B44D50, code("56 57 53 48 83 EC 20 48 8D B1 00 78 00 00 48 89")}}},
    {"accountAndSavingsNow", 0x0B7C910, {{0x0B7C910, code("48 83 EC 28 48 8B 05 1D A5 FD 09 48 85 C0 74 17")}}},
    {"stashNow", 0x0B7C990, {{0x0B7C990, code("48 83 EC 28 48 8B 05 9D A4 FD 09 48 85 C0 74 17")}}},
    {"cashNow", 0x0B7C9E0, {{0x0B7C9E0, code("48 83 EC 28 48 8B 05 4D A4 FD 09 48 85 C0 74 17")}}},
    {"totalNow", 0x0B7CA30, {{0x0B7CA30, code("48 83 EC 28 48 8B 05 FD A3 FD 09 48 85 C0 74 17")}}},
    {"dropEntry", 0x0BFE920, {{0x0BFE920, code("41 57 41 56 56 57 53 48 83 EC 20 48 8D 05 AE B8")}}},
    {"messageText", 0x0C1B970, {{0x0C1B970, code("56 57 48 83 EC 28 48 89 CE 48 89 D1 BA FF FF FF")}}},
    {"vehicleOf", 0x0D35050, {{0x0D35050, code("56 48 83 EC 20 E8 76 22 70 FF 48 85 C0 74 1E 48")}}},
    {"commit", 0x0DAABA0, {{0x0DAABA0, code("56 57 53 48 83 EC 20 48 89 D6 49 8B 10 48 8D 1D")}}},
    {"partsOf", 0x0FE83B0, {{0x0FE83B0, code("89 C8 25 00 00 3E 00 3D 00 00 06 00 75 34 81 E1")}}},
    {"payOut", 0x11FC840, {{0x11FC840, code("41 56 56 57 55 53 48 83 EC 50 4D 85 C9 0F 84 AC")}}},
    {"payOutInside", 0x11FC853, {{0x11FC853, code("8B AC 24 A0 00 00 00 44 89 C6 48 89 CF 81 FD 89")}}},
    {"payIn", 0x11FC930, {{0x11FC930, code("4D 85 C9 0F 8F A7 7E CC 01 8B 05 41 04 94 09 89")}}},
    {"messageManager", 0x1390610, {{0x1390610, code("48 8B 05 99 43 A9 08 C3 CC CC CC CC CC CC CC CC")}}},
    {"copy4", 0x13B41F0, {{0x13B41F0, code("48 85 C9 74 04 8B 02 89 01 C3 CC CC CC CC CC CC")}}},
    {"addEntry", 0x15A4F20, {{0x15A4F20, code("41 56 56 57 53 48 81 EC 18 02 00 00 48 8D 5C 24")}}},
    {"pieceHere", 0x19E4DD0, {{0x19E4DD0, code("56 57 48 83 EC 28 48 89 CE 48 8D 7C 24 20 48 89")}}},
    {"dress", 0x19E4E60, {{0x19E4E60, code("56 57 53 48 81 EC 90 00 00 00 48 8B B4 24 D8 00")}}},
    {"pieceKey", 0x1A67930, {{0x1A67930, code("56 57 55 53 48 83 EC 28 44 89 C0 44 89 C5 89 11")}}},
    {"bindBuild", 0x1AD8A60, {{0x1AD8A60, code("41 B0 02 E9 A8 03 00 00 CC CC CC CC CC CC CC CC")}}},
    {"submitInside", 0x1B111B0, {{0x1B111B0, code("41 56 56 57 53 48 81 EC 18 02 00 00 4C 8D 74 24")}}},
    {"imageMark", 0x1BAE8BD, {{0x1BAE8BD, code("B1 01 83 CE 08 E8 49 EA 40 03 48 89 C7 44 0F B7")}}},
    {"postMessage", 0x1CA1CD0, {{0x1CA1CD0, code("56 57 55 53 48 83 EC 38 4C 89 C6 45 8B 40 34 89")}}},
    {"textExists", 0x1CD5270, {{0x1CD5270, code("56 57 53 48 83 EC 30 48 8D 3D 3A F2 E6 08 89 CE")}}},
    {"addRemoval", 0x1D82990, {{0x1D82990, code("41 56 56 57 53 48 83 EC 68 48 8D 44 24 2F 48 89")}}},
    {"settingsChanged", 0x2242910, {{0x2242910, code("C6 81 89 24 00 00 01 84 D2 74 07 C6 81 8A 24 00")}}},
    {"mapCheck", 0x22DA8C0, {{0x22DA8C0, code("56 48 83 EC 30 48 89 CE 48 85 C9 74 15 C5 F8 28")}}},
    {"makeTip", 0x237EA50, {{0x237EA50, code("56 48 83 EC 20 BA 04 00 00 00 48 89 CE E8 DE C7")}}},
    {"makeHint", 0x23C0400, {{0x23C0400, code("41 57 41 56 56 57 53 48 83 EC 60 4D 8B 48 20 48")}}},
    {"lookRecord", 0x2778940, {{0x2778940, code("56 57 53 48 83 EC 30 48 8D 74 24 28 48 89 CA 48")}}},
    {"whenFailed", 0x2799220, {{0x2799220, code("8B 09 E9 99 92 FD FF CC CC CC CC CC CC CC CC CC")}}},
    {"startBuild", 0x27993D0, {{0x27993D0, code("41 56 56 57 53 48 81 EC 98 00 00 00 89 CE 48 8D")}}},
    {"applyScale", 0x2968910, {{0x2968910, code("56 57 53 48 81 EC F0 00 00 00 C5 F8 29 B4 24 E0")}}},
    {"setScale", 0x2968BA0, {{0x2968BA0, code("56 57 48 83 EC 48 C5 F8 29 7C 24 30 C5 F8 29 74")}}},
    {"clearScale", 0x2968D40, {{0x2968D40, code("56 48 83 EC 30 C5 F8 29 74 24 20 8B 41 10 A8 01")}}},
    {"goodsInSlot", 0x2EB6CA0, {{0x2EB6CA0, code("56 57 66 85 D2 74 6D 0F B7 D2 C1 E2 03 41 81 F9")}}},
    {"walk", 0x2EB7360, {{0x2EB7360, code("41 56 56 57 53 48 81 EC F8 00 00 00 8B 05 3E FD")}}},
    {"makeEntry", 0x2EBA520, {{0x2EBA520, code("41 57 41 56 56 57 55 53 48 81 EC 48 01 00 00 44")}}},
    {"open", 0x2EC2410, {{0x2EC2410, code("48 83 EC 28 89 D0 48 8D 54 24 27 44 88 02 41 89")}}},
    {"submitWeapon", 0x2EE4C60, {{0x2EE4C60, code("41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC D8")}}},
    {"copy20", 0x2FA9450, {{0x2FA9450, code("48 85 C9 74 0E 8B 02 89 01 C5 F8 10 42 04 C5 F8")}}},
    {"bucketRules", 0x3338D40, {{0x3338D40, code("56 48 8B 05 58 E8 87 07 48 85 C0 74 5D 0F B7 90")}}},
    {"textOf", 0x375D280, {{0x375D280, code("56 57 53 48 83 EC 40 45 31 C9 31 F6 E8 3F AE FF")}}},
    {"whenBuilt", 0x384FD20, {{0x384FD20, code("56 57 48 83 EC 78 44 8B 01 49 81 F8 FF FF 01 00")}}},
    {"snowWarmth", 0x3A07962, {{0x3A07962, code("80 BE 10 08 00 00 00 75 40 48 63 05 A2 93 80 06")}}},
    {"addAnyway", 0x3D1E560, {{0x3D1E560, code("41 57 41 56 41 55 41 54 56 57 55 53 48 81 EC 58")}}},
    {"weatherFlag", 0x3E950FF, {{0x3E950FF, code("44 89 C3 89 D6 E8 17 BD 4D FE 89 E9 E8 00 01 E4")}}},
    {"weatherBefore", 0x3E95131, {{0x3E95131, code("0F 94 C2 40 80 F7 01 20 CA 40 08 D7 75 26 89 C1")}}},
    {"weatherBehind", 0x3E95144, {{0x3E95144, code("E8 67 BD 4D FE 40 84 ED 74 0E 31 C0 89 05 D6 10")}}},
    {"fillRequest", 0x3EA46A0, {{0x3EA46A0, code("56 57 53 48 83 EC 50 8B 01 48 8D 5C 24 40 48 89")}}},
    {"reasonKnown", 0x3EA4B70, {{0x3EA4B70, code("48 83 EC 28 89 CA B1 01 E8 A3 13 01 FF 34 01 48")}}},
    {"idleCamera", 0x420DE10, {{0x420DE10, code("41 56 56 57 53 48 83 EC 28 8A 81 90 0A 00 00 88")}}},
    {"maxSpeed", 0x4AABD90, {{0x4AABD90, code("56 57 48 83 EC 48 48 8B 01 48 8B 49 08 48 89 44")}}},
    {"heapFree", 0x4D9C130, {{0x4D9C130, code("E9 1B 00 00 00 CC CC CC CC CC CC CC CC CC CC CC")}}},
    {"lockGive", 0x4D9DAB0, {{0x4D9DAB0, code("48 8B 01 FF 49 10 75 2A 49 B8 00 00 00 00 FF FF")}}},
    {"partsHolder", 0x4D9FA40, {{0x4D9FA40, code("48 83 EC 28 E8 17 00 00 00 48 85 C0 74 09 48 8B")}}},
    {"materialOf", 0x4DE6130, {{0x4DE6130, code("56 57 55 53 48 83 EC 28 0F B6 41 30 48 89 CE 31")}}},
    {"modsOf", 0x4E68150, {{0x4E68150, code("89 C8 25 00 00 3E 00 3D 00 00 04 00 75 3A 81 E1")}}},
    {"heightBody", 0x4E726B0, {{0x4E726B0, code("89 C8 25 00 00 3E 00 3D 00 00 06 00 75 3A 81 E1")}}},
    {"setControl", 0x4F95310, {{0x4F95310, code("41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 58")}}},
    {"messageMemory", 0x4F97130, {{0x4F97130, code("BA 10 00 00 00 E9 36 50 E0 FF CC CC CC CC CC CC")}}},
    {"pictureDescribe", 0x501F4A0, {{0x501F4A0, code("56 53 44 0F B7 5C 24 50 8A 44 24 40 44 8A 54 24")}}},
    {"motionOf", 0x5056860, {{0x5056860, code("89 C8 25 00 00 3E 00 3D 00 00 04 00 75 3A 81 E1")}}},
    {"settingsOf", 0x5073A10, {{0x5073A10, code("48 8D 81 48 08 00 00 C3 CC CC CC CC CC CC CC CC")}}},
    {"inventoryOf", 0x50AB0D0, {{0x50AB0D0, code("48 83 EC 28 E8 17 00 00 00 48 85 C0 74 09 48 8B")}}},
    {"pictureMake", 0x5204E60, {{0x5204E60, code("E9 4B 70 14 FB CC CC CC CC CC CC CC CC CC CC CC")}}},
    {"scaleNow", 0x522CF70, {{0x522CF70, code("C5 FA 10 41 3C C5 F0 57 C9 C5 F8 2E C1 0F 87 1D")}}},
    {"bodyOf", 0x526E340, {{0x526E340, code("56 48 83 EC 20 E8 86 8F 1C FB 48 85 C0 74 1E 48")}}},
    {"lensStore", 0x53AFAC5, {{0x53AFAC5, code("C5 FA 11 41 50 C4 E2 79 18 1D 05 74 C1 00 C5 F0")}}},
    {"lensOfPicture", 0x53D3CD0, {{0x53D3CD0, code("C5 FA 10 05 B8 92 C5 04 C3 CC CC CC CC CC CC CC")}}},
    {"thisThread", 0x55DB994, {{0x55DB994, code("45 33 C0 33 C9 41 8D 50 02 E9 52 1B 00 00 CC CC")}}},
    {"snowKind", 0x5780FF0, {{0x5780FF0, code("83 B9 20 02 00 00 00 C7 81 20 02 00 00 00 00 00")}}},
    {"submit", 0x583D700, {{0x583D700, code("E9 AB 3A 2D FC CC CC CC CC CC CC CC CC CC CC CC")}}},
    {"messageFront", 0x58B8960, {{0x58B8960, code("41 56 56 57 55 53 48 83 EC 50 C5 F8 29 74 24 40")}}},
    {"messagePart", 0x58E5090, {{0x58E5090, code("48 89 C8 48 8D 15 B6 44 8E 00 48 89 10 C7 40 08")}}},
    {"newRequest", 0x5A76220, {{0x5A76220, code("41 57 41 56 41 54 56 57 53 48 81 EC 58 01 00 00")}}},
    {"makeToast", 0x5A7A130, {{0x5A7A130, code("56 48 83 EC 20 BA 0B 00 00 00 48 89 CE E8 FE 10")}}},
    {"lookKey", 0x5B56080, {{0x5B56080, code("56 57 55 53 48 83 EC 28 48 89 CE C7 41 08 00 00")}}},
    {"queuePut", 0x5EA7CF0, {{0x5EA7CF0, code("8B 41 08 44 8B 41 04 44 8B 09 44 29 C0 44 39 C8")}}},
};
inline constexpr std::size_t kRowCount = sizeof(kRows) / sizeof(kRows[0]);

constexpr const Row* rowOf(uint32_t id) {
    for (const Row& row : kRows)
        if (row.id == id) return &row;
    return nullptr;
}

constexpr bool byTheRule() {
    for (std::size_t i = 0; i < kRowCount; ++i) {
        if (i && kRows[i].id <= kRows[i - 1].id) return false;
        for (const Row::Spot& spot : kRows[i].build)
            if (spot.first.size != kFirstBytes) return false;
    }
    return true;
}
static_assert(byTheRule(), "a row without its 16 bytes (run tools/first_bytes.py), or out of the order of the addresses");

}  // namespace vinco::image
