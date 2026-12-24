// The drawing calls between hook and plugins as far as they are pure: from the records of sdk/vinco/hook.h into a list (hook/drawing.h), and
// from the C++ calls of a plugin (vinco::draw) through a table into the same list. No window, no painter, no game.
//   drawtest
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "../hook/drawing.h"
#include "support/check.h"
#include "support/hook_table.h"
#include "vinco/calls.h"

using vinco::Item;
using vinco::Kind;
using vinco::List;

namespace {

List g_list;
VincoTextFn g_filter = nullptr;
int g_asked = 0;  // how often the filter was
const char* translate(const char* text) { return ++g_asked, std::strcmp(text, "Fuel") ? nullptr : "Tank"; }

std::string lettersOf(const List& list, const Item& item) {
    std::string out;
    for (uint32_t i = 0; i < item.count; ++i) out += static_cast<char>(list.letters(item)[i]);
    return out;
}
VincoTextLook looks(float height, uint32_t rgba, int side = VINCO_TEXT_STARTS) {
    VincoTextLook look = VINCO_TEXT_LOOK(height, rgba);
    look.side = side;
    return look;
}

// ---- the look, in every size a plugin may bring ----------------------------------------------------------------------------------------
void sizes() {
    VincoTextLook look = looks(0.03f, 0x11223344, VINCO_TEXT_ENDS), read = {};
    look.family = 1, look.weight = 700, look.degrees = 5, look.edge = 6, look.flags = 3;
    check("read: as it is", vinco::readLook(&look, read) && !std::memcmp(&read, &look, sizeof look));
    check("read: null", !vinco::readLook(nullptr, read) && read.height == 0);
    look.size = 0;
    check("read: the size was forgotten", !vinco::readLook(&look, read));
    look.size = vinco::kFirstTextLook - 1;
    check("read: shorter than the first one ever was", !vinco::readLook(&look, read));

    struct Newer { VincoTextLook known; uint32_t more[4]; } newer = {looks(0.03f, 0x11223344), {9, 9, 9, 9}};
    newer.known.size = sizeof newer;
    struct { VincoTextLook look; uint32_t behind = 0x5A5A5A5A; } room;
    check("read: a newer plugin's: what is known here, and not one byte more", vinco::readLook(&newer.known, room.look) && room.look.rgba == 0x11223344 && room.behind == 0x5A5A5A5A);

    // an older one ends in the middle of a page's last bytes: nothing behind its size may be looked at
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    auto* const pages = static_cast<uint8_t*>(VirtualAlloc(nullptr, size_t{system.dwPageSize} * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    DWORD old = 0;
    VirtualProtect(pages + system.dwPageSize, system.dwPageSize, PAGE_NOACCESS, &old);
    look = looks(0.03f, 0xFF), look.size = vinco::kFirstTextLook;
    auto* const last = reinterpret_cast<VincoTextLook*>(pages + system.dwPageSize - vinco::kFirstTextLook);
    std::memcpy(last, &look, vinco::kFirstTextLook);
    check("read: the shortest one at the very end of readable memory", vinco::readLook(last, read) && read.rgba == 0xFF);
    VirtualFree(pages, 0, MEM_RELEASE);
}

// ---- from the records into a list --------------------------------------------------------------------------------------------------------
void records() {
    List l;
    const VincoArea area = {0.1f, 0.2f, 0.3f, 0.4f};
    const VincoPixels part = {5, 6, 7, 8};
    check("fill", vinco::addFill(l, &area, 0x101820E6) && l.items().size() == 1 && l.items()[0].kind == Kind::rect && l.items()[0].colour == 0x101820E6 &&
                      l.items()[0].n[0] == 0.1f && l.items()[0].n[1] == 0.2f && l.items()[0].n[2] == 0.3f && l.items()[0].n[3] == 0.4f);
    check("fill: alpha 1 is painted", vinco::addFill(l, &area, 0x00000001));

    const float inf = std::numeric_limits<float>::infinity(), nan = std::nanf("");
    l.clear();
    const auto no = [&](const char* what, bool any) { check(std::string("nothing: ") + what, !any && l.empty()); };
    VincoTextLook good = looks(0.03f, 0xFFFFFFFF), around = looks(0.03f, 0xFFFFFFFF, VINCO_TEXT_AROUND), clear = looks(0.03f, 0xFFFFFF00), clearName = clear;
    clearName.side = VINCO_TEXT_AROUND, clearName.edge = 0xFF;
    VincoTextLook flat = around, wide = good, spun = around;
    flat.height = 0, wide.height = inf, spun.degrees = nan;
    const VincoArea broken = {0, nan, 1, 1};
    const VincoPixels empty = {0, 0, 0, 8}, before = {-1, 0, 8, 8};
    no("null pointers", vinco::addFill(l, nullptr, 0xFF) || vinco::addText(l, nullptr, 0, 0, &good, nullptr) || vinco::addText(l, "a", 0, 0, nullptr, nullptr) ||
                            vinco::addText(l, nullptr, 0, 0, &around, nullptr) || vinco::addImage(l, 0, nullptr, nullptr, 1) || vinco::addImage(l, 0, nullptr, &part, 1));
    no("alpha 0", vinco::addFill(l, &area, 0xFFFFFF00) || vinco::addText(l, "a", 0, 0, &clear, nullptr) || vinco::addText(l, "a", 0, 0, &clearName, nullptr) || vinco::addImage(l, 0, &area, nullptr, 0));
    no("numbers that are none", vinco::addFill(l, &broken, 0xFF) || vinco::addText(l, "a", inf, 0, &good, nullptr) || vinco::addText(l, "a", 0, 0, &wide, nullptr) ||
                                    vinco::addText(l, "a", 0, 0, &spun, nullptr) || vinco::addImage(l, 0, &broken, nullptr, 1) || vinco::addImage(l, 0, &broken, &part, 1));
    no("no letters", vinco::addText(l, "", 0, 0, &good, nullptr) || vinco::addText(l, "", 0, 0, &around, nullptr));
    no("a turned text without height, far away or too long", vinco::addText(l, "a", 0, 0, &flat, nullptr) || vinco::addText(l, "a", 6, 0, &around, nullptr) ||
                                                                 vinco::addText(l, std::string(401, 'a').c_str(), 0, 0, &around, nullptr));
    no("a part without size or before the picture", vinco::addImage(l, 0, &area, &empty, 1) || vinco::addImage(l, 0, &area, &before, 1) || vinco::addImage(l, -1, &area, nullptr, 1));

    // the filter: every plain line once, never a name, never what is not seen
    g_asked = 0;
    vinco::addText(l, "Fuel", 0, 0, &good, translate), vinco::addText(l, "Other", 0, 0, &good, translate), vinco::addText(l, "Fuel", 0, 0, &around, translate);
    vinco::addText(l, "Fuel", 0, 0, &clear, translate), vinco::addText(l, nullptr, 0, 0, &good, translate);
    check("filter: its answer, the text itself when it has none, and names as they are",
          l.items().size() == 3 && lettersOf(l, l.items()[0]) == "Tank" && lettersOf(l, l.items()[1]) == "Other" && lettersOf(l, l.items()[2]) == "Fuel" && g_asked == 2);

    // sides
    l.clear();
    for (const int side : {0, 1, 2, 3, 4, -1}) {
        const VincoTextLook look = looks(0.03f, 0xFF, side);
        vinco::addText(l, "a", 0.5f, 0.5f, &look, nullptr);
    }
    std::string kinds;
    for (const Item& i : l.items()) kinds += i.kind == Kind::name ? 'N' : static_cast<char>('0' + i.align);
    check("sides: three for lines, one for names, any other starts at its place", kinds == "012N00", kinds);
}

// ---- a plugin's C++ calls give the very list that the list's own functions give ------------------------------------------------------------
VincoHook table() {
    VincoHook h = vtest::makeHook();
    h.fill = [](const VincoArea* area, uint32_t rgba) { vinco::addFill(g_list, area, rgba); };
    h.text = [](const char* utf8, float x, float y, const VincoTextLook* look) { vinco::addText(g_list, utf8, x, y, look, g_filter); };
    h.polygon = [](const float* xy, int count, uint32_t rgba) { g_list.shape(xy, count, rgba); };
    h.polygonBlend = [](const float* xy, int count, uint32_t from, uint32_t to, float x0, float y0, float x1, float y1) { g_list.blend(xy, count, from, to, x0, y0, x1, y1); };
    h.image = [](int texture, const VincoArea* area, const VincoPixels* part, float opacity) { vinco::addImage(g_list, texture, area, part, opacity); };
    return h;
}
void calls() {
    namespace draw = vinco::draw;
    const VincoHook h = table();
    vinco::hook = &h;
    List wanted;
    const float shape[] = {0.1f, 0.1f, 0.2f, 0.1f, 0.15f, 0.3f};
    draw::fill({0.1f, 0.2f, 0.3f, 0.4f}, 0x101820E6), wanted.rect(0.1f, 0.2f, 0.3f, 0.4f, 0x101820E6);
    draw::text("Fuel", 0.1f, 0.2f, 0.03f, 0xFFFFFFFF), wanted.text("Fuel", 0.1f, 0.2f, 0.03f, 0xFFFFFFFF, 0);
    for (int side = 0; side < 3; ++side)
        for (int family = 0; family < 3; ++family)
            for (const int weight : {0, 100, 500, 700, 900}) {
                draw::text("42", 0.5f, 0.6f, draw::Look(0.05f, 0x80FF80C0).at(side).font(family, weight));
                wanted.text("42", 0.5f, 0.6f, 0.05f, 0x80FF80C0, side, family, weight);
            }
    for (const float degrees : {0.f, 35.f, -720.5f})
        for (int flags = 0; flags < 4; ++flags) {
            draw::Look look(0.02f, 0xFFFFFFFF);
            look.around(degrees).bold(700);
            if (flags & 2) look.plate(0x000000C0);
            else look.rim(0x000000C0);
            if (flags & 1) look.italic();
            draw::text("Ocean Drive", 0.4f, 0.3f, look);
            wanted.name("Ocean Drive", 0.4f, 0.3f, 0.02f, 0xFFFFFFFF, 0x000000C0, degrees, 700, flags);
        }
    draw::text("Weight and edge left out", 0.4f, 0.3f, draw::Look(0.02f, 0xFFFFFFFF).around()), wanted.name("Weight and edge left out", 0.4f, 0.3f, 0.02f, 0xFFFFFFFF, 0, 0, 0, 0);
    draw::polygon(shape, 3, 0xFF8000FF), wanted.shape(shape, 3, 0xFF8000FF);
    draw::polygonBlend(shape, 3, 0xFF0000FF, 0x0000FF00, 0.1f, 0.1f, 0.2f, 0.3f), wanted.blend(shape, 3, 0xFF0000FF, 0x0000FF00, 0.1f, 0.1f, 0.2f, 0.3f);
    draw::image(4, {0.1f, 0.2f, 0.3f, 0.f}), wanted.picture(4, 0.1f, 0.2f, 0.3f, 0.f, 1.f);
    draw::image(4, {0.1f, 0.2f, 0.3f, 0.4f}, 0.5f), wanted.picture(4, 0.1f, 0.2f, 0.3f, 0.4f, 0.5f);
    draw::image(4, {0.1f, 0.2f, 0.3f, 0.f}, {5, 6, 7, 8}), wanted.part(4, 0.1f, 0.2f, 0.3f, 0.f, 5, 6, 7, 8, 1.f);
    draw::image(4, {0.1f, 0.2f, 0.3f, 0.4f}, {5, 6, 7, 8}, 0.25f), wanted.part(4, 0.1f, 0.2f, 0.3f, 0.4f, 5, 6, 7, 8, 0.25f);
    check("every call of vinco::draw gives the item it stands for", g_list == wanted && wanted.items().size() == 2 + 45 + 12 + 1 + 2 + 4,
          std::to_string(g_list.items().size()) + " of " + std::to_string(wanted.items().size()));
    vinco::hook = nullptr;
}

// ---- the limits hook.h names are those that count: the last one is drawn, one step more is not ----------------------------------------------
void limits() {
    const VincoHook h = table();
    vinco::hook = &h;
    const auto drawn = [](auto&& call) {
        g_list.clear();
        call();
        return g_list.items().size() == 1;
    };
    const std::vector<float> xy(size_t{VINCO_MOST_BLEND_CORNERS + 1} * 2, 0.5f);
    const auto shape = [&](int corners) { return drawn([&] { h.polygon(xy.data(), corners, 0xFF); }); };
    const auto blend = [&](int corners) { return drawn([&] { h.polygonBlend(xy.data(), corners, 0xFF, 0, 0, 0, 1, 1); }); };
    check("limits: corners of a shape", shape(VINCO_FEWEST_CORNERS) && shape(VINCO_MOST_CORNERS) && !shape(VINCO_FEWEST_CORNERS - 1) && !shape(VINCO_MOST_CORNERS + 1));
    check("limits: corners of a blend", blend(VINCO_FEWEST_CORNERS) && blend(VINCO_MOST_BLEND_CORNERS) && !blend(VINCO_FEWEST_CORNERS - 1) && !blend(VINCO_MOST_BLEND_CORNERS + 1));

    const auto placed = [&](float place) {  // 0: nowhere, 1: everywhere, 2: here and not there
        int count = 0;
        for (int i = 0; i < 6; ++i) {
            float corners[6] = {0.1f, 0.1f, 0.2f, 0.1f, 0.15f, 0.3f};
            corners[i] = place;
            count += drawn([&] { h.polygon(corners, 3, 0xFF); }) + drawn([&] { h.polygonBlend(corners, 3, 0xFF, 0xFF, 0, 0, 1, 1); });
        }
        const VincoTextLook look = looks(0.03f, 0xFF, VINCO_TEXT_AROUND);
        count += drawn([&] { h.text("a", place, 0, &look); }) + drawn([&] { h.text("a", 0, place, &look); });
        return count == 0 ? 0 : count == 14 ? 1 : 2;
    };
    const float least = VINCO_LEAST_PLACE, largest = VINCO_LARGEST_PLACE;
    check("limits: places of corners and turned texts", placed(least) == 1 && placed(largest) == 1 && placed(std::nextafter(least, -9.f)) == 0 && placed(std::nextafter(largest, 9.f)) == 0);
    const auto bytes = [&](size_t count, int side) {
        const VincoTextLook look = looks(0.03f, 0xFF, side);
        return drawn([&] { h.text(std::string(count, 'a').c_str(), 0, 0, &look); });
    };
    check("limits: bytes of a turned text, and of no other", bytes(VINCO_MOST_AROUND_BYTES, VINCO_TEXT_AROUND) && !bytes(VINCO_MOST_AROUND_BYTES + 1, VINCO_TEXT_AROUND) &&
                                                                 bytes(VINCO_MOST_AROUND_BYTES + 1, VINCO_TEXT_STARTS));
    vinco::hook = nullptr;
}

}  // namespace

int main() {
    sizes();
    records();
    calls();
    limits();
    return vtest::finish("drawtest");
}
