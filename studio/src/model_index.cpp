#include "model_index.h"

#include <algorithm>
#include <cstdio>
#include <string_view>

namespace studio {

int modelCount(const Index& index) { return index.vehicleCount + index.itemCount; }

// Asked for by the menu at every tick, so it takes no memory and cannot fail.
int findModel(const Index& index, const wchar_t* id) {
    if (!id) return -1;
    char small[64];  // the id in small letters; anything longer is none
    size_t n = 0;
    for (; *id; ++id) {
        const wchar_t c = *id >= L'A' && *id <= L'Z' ? static_cast<wchar_t>(*id + 32) : *id;
        if (n == sizeof small - 1 || !((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_' || c == L'/')) return -1;
        small[n++] = static_cast<char>(c);
    }
    const std::string_view text(small, n);
    const size_t slash = text.find('/');
    if (slash == std::string_view::npos || slash + 1 == n || text.find('/', slash + 1) != std::string_view::npos) return -1;
    const std::string_view kind = text.substr(0, slash), name = text.substr(slash + 1);
    if (kind == "cars") {
        const VehicleRow* end = index.vehicles + index.vehicleCount;
        const VehicleRow* v = std::lower_bound(index.vehicles, end, name, [](const VehicleRow& row, std::string_view wanted) { return row.name < wanted; });
        return v != end && name == v->name ? static_cast<int>(v - index.vehicles) : -1;
    }
    if (kind != "items" || name.size() != 8) return -1;
    uint32_t key = 0;
    for (const char c : name) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (digit < 0) return -1;
        key = key << 4 | static_cast<uint32_t>(digit);
    }
    const ItemRow* end = index.items + index.itemCount;
    const ItemRow* i = std::lower_bound(index.items, end, key, [](const ItemRow& row, uint32_t wanted) { return row.key < wanted; });
    return i != end && i->key == key ? index.vehicleCount + static_cast<int>(i - index.items) : -1;
}

std::string idOf(const Index& index, int model) {
    if (model < 0 || model >= modelCount(index)) return {};
    if (model < index.vehicleCount) return std::string("cars/") + index.vehicles[model].name;
    char text[16];
    std::snprintf(text, sizeof text, "items/%08X", index.items[model - index.vehicleCount].key);
    return text;
}

}  // namespace studio
