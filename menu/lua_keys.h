// Key names for Lua mods' vh.hotkey (from ViceHook 0.9.0's menu/settings.h, MIT): F1..F24, NUMPAD0..NUMPAD9, A..Z,
// 0..9, the names below, or 0xNN. VINCO keeps only what menu/luahost.cpp needs.
#pragma once
#include <windows.h>

#include <cctype>
#include <cstdlib>
#include <string>

namespace vm {

inline bool parseInt(const std::string& s, long long* out) {
    if (s.empty()) return false;
    char* end = nullptr;
    bool hex = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
    long long v = static_cast<long long>(hex ? strtoull(s.c_str() + 2, &end, 16) : strtoll(s.c_str(), &end, 10));
    if (!end || *end || (hex && s.size() == 2)) return false;
    *out = v;
    return true;
}

struct KeyName { const char* name; int vk; };
inline const KeyName kKeyNames[] = {
    {"RETURN", VK_RETURN}, {"ENTER", VK_RETURN}, {"ESCAPE", VK_ESCAPE}, {"SPACE", VK_SPACE}, {"TAB", VK_TAB},
    {"BACK", VK_BACK}, {"INSERT", VK_INSERT}, {"DELETE", VK_DELETE}, {"HOME", VK_HOME}, {"END", VK_END},
    {"PRIOR", VK_PRIOR}, {"PAGEUP", VK_PRIOR}, {"NEXT", VK_NEXT}, {"PAGEDOWN", VK_NEXT}, {"UP", VK_UP},
    {"DOWN", VK_DOWN}, {"LEFT", VK_LEFT}, {"RIGHT", VK_RIGHT}, {"MULTIPLY", VK_MULTIPLY}, {"ADD", VK_ADD},
    {"SUBTRACT", VK_SUBTRACT}, {"DIVIDE", VK_DIVIDE}, {"DECIMAL", VK_DECIMAL},
};

inline int vkFromName(const std::string& raw) {
    std::string s;
    for (char c : raw) s += static_cast<char>(toupper(static_cast<unsigned char>(c)));
    if (s.size() == 1 && (isalnum(static_cast<unsigned char>(s[0])))) return s[0];
    long long n = 0;
    if (s.size() > 1 && s[0] == 'F' && parseInt(s.substr(1), &n) && n >= 1 && n <= 24) return VK_F1 + static_cast<int>(n) - 1;
    if (s.size() == 7 && s.compare(0, 6, "NUMPAD") == 0 && isdigit(static_cast<unsigned char>(s[6]))) return VK_NUMPAD0 + (s[6] - '0');
    for (auto& k : kKeyNames)
        if (s == k.name) return k.vk;
    if (s.size() > 2 && s[0] == '0' && s[1] == 'X' && parseInt(raw, &n) && n > 0 && n < 255) return static_cast<int>(n);
    return 0;
}

}  // namespace vm
