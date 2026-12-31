// The mods made for other loaders, as the order of loading and the mod library see them: one list, and the order in which those that are on start.
// Pure: no game, no files. menu/foreign_host.cpp fills it. What our Lua host runs itself (scripts for VISE and ViceHook in mods\scripts) is a mod
// like any other there, and not in this list.
// old names on purpose, whole file: it names the loaders those mods were made for
#pragma once
#include <algorithm>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace vhforeign {

struct Row {
    std::string id;     // "plugins/speed.asi": its place below the mods folder, in small letters. It stays the same as long as the file lies there
    std::string name;
    std::string kind;   // "Plugin for ViceHook"
    std::string path;   // from the mods folder on
    bool on = false;    // the player has switched it on
    std::string state;  // "On", "Off", "Cannot run" ...
    std::string why;    // why it does not run; "" when there is nothing to say
    std::string todo;   // what the player can do about it
    bool can = false;   // it can be switched on: only native plugins can
};

namespace detail {
struct Shared {
    std::mutex lock;
    std::vector<Row> rows;
    std::vector<std::string> order;
};
inline Shared& shared() {
    static Shared s;
    return s;
}
}  // namespace detail

inline std::vector<Row> list() {
    detail::Shared& s = detail::shared();
    const std::lock_guard<std::mutex> hold(s.lock);
    return s.rows;
}
// The ids in the order the player wants. It counts when the game starts next: a plugin that runs keeps its place until then. Ids nobody knows are
// passed over, plugins that are not named come after the others, by their ids.
inline void setOrder(std::vector<std::string> ids) {
    detail::Shared& s = detail::shared();
    const std::lock_guard<std::mutex> hold(s.lock);
    s.order = std::move(ids);
}
inline std::vector<std::string> order() {
    detail::Shared& s = detail::shared();
    const std::lock_guard<std::mutex> hold(s.lock);
    return s.order;
}
inline void publish(std::vector<Row> rows) {
    detail::Shared& s = detail::shared();
    const std::lock_guard<std::mutex> hold(s.lock);
    s.rows = std::move(rows);
}
inline std::vector<std::string> inOrder(std::vector<std::string> ids, const std::vector<std::string>& wanted) {
    const auto place = [&](const std::string& id) { return std::find(wanted.begin(), wanted.end(), id) - wanted.begin(); };
    std::sort(ids.begin(), ids.end(), [&](const std::string& a, const std::string& b) { return place(a) != place(b) ? place(a) < place(b) : a < b; });
    return ids;
}

}  // namespace vhforeign
