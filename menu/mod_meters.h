// The values Lua mods show as bars in the menu's "Mod meters" widget (vh.meter, 2026-12-21). Only the script thread
// writes and reads them. A mod's meters go with it when it is switched off, reloaded or fails.
#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace vhmeter {
enum Icon { None = 0, Food = 1, Drink = 2, Sleep = 3 };
struct ModMeter {
    std::string mod;  // the mod's folder, whole: a name that was cut would never be found again
    char id[24];     // vh.meter takes at most 23 bytes for both
    char label[24];
    float value;     // 0 to 1
    int icon;
};
constexpr std::size_t kMost = 6;  // of all mods together: the widget has room for six
inline std::vector<ModMeter>& all() {
    static std::vector<ModMeter> meters;
    return meters;
}
inline bool set(const std::string& mod, const std::string& id, const std::string& label, float value, int icon) {
    ModMeter* m = nullptr;
    for (ModMeter& e : all())
        if (mod == e.mod && id == e.id) m = &e;
    if (!m) {
        if (all().size() >= kMost) return false;
        all().push_back({});
        m = &all().back();
        m->mod = mod;
        snprintf(m->id, sizeof(m->id), "%s", id.c_str());
    }
    snprintf(m->label, sizeof(m->label), "%s", label.c_str());
    m->value = std::clamp(value, 0.f, 1.f);
    m->icon = std::clamp(icon, 0, 3);
    return true;
}
inline void remove(const std::string& mod, const std::string& id = "") {  // no id: all of that mod's
    all().erase(std::remove_if(all().begin(), all().end(),
                               [&](const ModMeter& e) { return mod == e.mod && (id.empty() || id == e.id); }),
                all().end());
}
}  // namespace vhmeter
