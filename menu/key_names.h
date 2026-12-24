// Names of keys in settings, manifests and Lua mods, and the short names on their caps (SPEC 1.6, 5.12).
// The namespace is not vhkeys: the menu has one of that name inside its unnamed namespace, two would be ambiguous.
// No Windows header: the numbers are the documented virtual-key codes. Tested by tests/modindextest.cpp.
#pragma once
#include <string>

namespace vhkeyname {

// Letters, digits, F1 to F24 and "0x.." are worked out below. The cap is null where the name Windows has for the key is good.
struct NamedKey { const char* name; int code; const char* cap; };
inline constexpr NamedKey kNamedKeys[] = {
    {"RETURN", 0x0D, nullptr},      {"ENTER", 0x0D, nullptr},       {"ESCAPE", 0x1B, nullptr},      {"SPACE", 0x20, nullptr},
    {"TAB", 0x09, nullptr},         {"BACK", 0x08, nullptr},        {"INSERT", 0x2D, nullptr},      {"DELETE", 0x2E, "Delete"},
    {"HOME", 0x24, "Home"},         {"END", 0x23, "End"},           {"PRIOR", 0x21, "Page Up"},     {"PAGEUP", 0x21, "Page Up"},
    {"NEXT", 0x22, "Page Down"},    {"PAGEDOWN", 0x22, "Page Down"}, {"UP", 0x26, nullptr},         {"DOWN", 0x28, nullptr},
    {"LEFT", 0x25, nullptr},        {"RIGHT", 0x27, nullptr},       {"MULTIPLY", 0x6A, "Num *"},    {"ADD", 0x6B, "Num +"},
    {"SUBTRACT", 0x6D, "Num -"},    {"DIVIDE", 0x6F, "Num /"},      {"DECIMAL", 0x6E, "Num ."},     {"NUMPAD0", 0x60, "Num 0"},
    {"NUMPAD1", 0x61, "Num 1"},     {"NUMPAD2", 0x62, "Num 2"},     {"NUMPAD3", 0x63, "Num 3"},     {"NUMPAD4", 0x64, "Num 4"},
    {"NUMPAD5", 0x65, "Num 5"},     {"NUMPAD6", 0x66, "Num 6"},     {"NUMPAD7", 0x67, "Num 7"},     {"NUMPAD8", 0x68, "Num 8"},
    {"NUMPAD9", 0x69, "Num 9"},
};

// "F7", "numpad5", "k", "0x5B"; 0: no key has this name.
inline int codeOf(const std::string& name) {
    std::string big = name;
    for (char& c : big)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    if (big.size() == 1) return (big[0] >= 'A' && big[0] <= 'Z') || (big[0] >= '0' && big[0] <= '9') ? big[0] : 0;
    const bool hex = big.compare(0, 2, "0X") == 0;
    if ((hex || big[0] == 'F') && big.size() <= 8 && big.find_first_not_of(hex ? "0123456789ABCDEF" : "0123456789", hex ? 2 : 1) == std::string::npos) {
        const std::string digits = big.substr(hex ? 2 : 1);
        const long number = digits.empty() ? 0 : std::stol(digits, nullptr, hex ? 16 : 10);
        if (hex) return number >= 1 && number <= 254 ? static_cast<int>(number) : 0;
        return number >= 1 && number <= 24 && digits.size() <= 2 ? 0x6F + static_cast<int>(number) : 0;
    }
    for (const NamedKey& key : kNamedKeys)
        if (big == key.name) return key.code;
    return 0;
}

// The short text on the cap of a key: "Num 5", "Page Up"; null: the menu asks Windows (vkName).
inline const char* capOf(int code) {
    for (const NamedKey& key : kNamedKeys)
        if (key.code == code) return key.cap;
    return nullptr;
}

}  // namespace vhkeyname
