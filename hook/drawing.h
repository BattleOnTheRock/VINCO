// From the drawing calls of the plugins' table (sdk/vinco/hook.h) into a list. The overlay and the stand-in tables of the tests all go
// this way, so a page is put together alike in the game and in its pictures.
// Each answers whether something was added. Nonsense adds nothing, a null pointer included.
#pragma once
#include <algorithm>
#include <cstring>

#include "../sdk/vinco/hook.h"
#include "draw_list.h"

namespace vinco {

constexpr uint32_t kFirstTextLook = 36;  // bytes of the record in VINCO_VERSION 1: no plugin can know a shorter one
static_assert(sizeof(VincoTextLook) >= kFirstTextLook);

// The look in this hook's own form: what a plugin's older header does not have yet is 0, what a newer one has more is not read.
inline bool readLook(const VincoTextLook* from, VincoTextLook& look) {
    look = {};
    if (!from || from->size < kFirstTextLook) return false;
    std::memcpy(&look, from, std::min<size_t>(from->size, sizeof look));
    return true;
}

inline bool addFill(List& list, const VincoArea* area, uint32_t rgba) {
    return area && list.rect(area->x, area->y, area->w, area->h, rgba);
}

// A text that stands around its place has its language already, so only the others go through the filter (may be null).
inline bool addText(List& list, const char* utf8, float x, float y, const VincoTextLook* given, VincoTextFn filter) {
    VincoTextLook look;
    if (!utf8 || !readLook(given, look) || !(look.rgba & 0xFF)) return false;
    if (look.side == VINCO_TEXT_AROUND)
        return list.name(utf8, x, y, look.height, look.rgba, look.edge, look.degrees, look.weight, static_cast<int>(look.flags));
    const char* const other = filter ? filter(utf8) : nullptr;
    return list.text(other ? other : utf8, x, y, look.height, look.rgba, look.side, look.family, look.weight);
}

// Whether the number belongs to a picture is for the caller to ask before (Pictures::drawn).
inline bool addImage(List& list, int texture, const VincoArea* area, const VincoPixels* part, float opacity) {
    if (!area) return false;
    if (!part) return list.picture(texture, area->x, area->y, area->w, area->h, opacity);
    return list.part(texture, area->x, area->y, area->w, area->h, part->x, part->y, part->w, part->h, opacity);
}

}  // namespace vinco
