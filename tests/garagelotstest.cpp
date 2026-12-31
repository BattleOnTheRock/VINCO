// The longer place lists of the garages (menu/garage_lots.h): what the game is left with when the menu goes. The "game" here is a
// table of this test; menu.cpp hands in the guarded reads and writes of the real one.
//
// The fault this is for (code review 2026-12-25): the menu went (reloaded, or ended by a script fault) and left its longer lists in.
// The next menu found lists that were long enough, kept no record of them, and so had nothing to put back before a save was loaded.
// That is the state of the three crashes of 2026-12-17/18.
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#include "../menu/garage_lots.h"

using namespace vhgarage;

#define CHECK(c)                                                             \
    do {                                                                     \
        if (!(c)) {                                                          \
            std::printf("garagelotstest FAIL line %d: %s\n", __LINE__, #c); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

namespace {

int g_writes = 0;
bool g_readOnly = false;                         // the game's table cannot be written (another layer, a page that went away)
std::vector<std::unique_ptr<Lot[]>> g_rooms;     // never given back, as in the game
bool readIt(uint64_t address, void* out, std::size_t bytes) { return memcpy(out, reinterpret_cast<const void*>(static_cast<uintptr_t>(address)), bytes), true; }
bool writeIt(uint64_t address, const void* data, std::size_t bytes) {
    if (g_readOnly) return false;
    return memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(address)), data, bytes), ++g_writes, true;
}
void* roomFor(std::size_t bytes) { return g_rooms.emplace_back(new Lot[bytes / sizeof(Lot)]).get(); }
const LotsMemory kGame{readIt, writeIt, roomFor};

// What the game keeps for a property: {pointer to the list, counts}.
struct Header {
    uint64_t list;
    uint32_t counts;
};
Lot spot(int k, float x) {
    Lot l{};
    l.name = spotSlot(k), l.type = kParkingLot, l.x = l.w = x, l.y = 10.f;
    return l;
}
uint64_t at(const void* p) { return reinterpret_cast<uintptr_t>(p); }

// One menu from its start to its end: it reads the garages, uses the longer lists, and goes.
struct Menu {
    std::vector<LotsPatch> patches;
    int had = 0, has = 0;
    bool start(Header* h, int spots) {
        const bool read = prepareLots(kGame, at(h), spots, patches, &had, &has);
        for (LotsPatch& p : patches) useLots(kGame, p, true);  // the player is far from the garage
        return read;
    }
    bool beforeALoad() { return holdLotsBack(kGame, patches); }  // pause menu, loading screen, fade
    void afterALoad() {
        for (LotsPatch& p : patches) useLots(kGame, p, true);
    }
    void leave() { restoreLots(kGame, patches); }  // shutdownMenuPlugin: a reload, the end of the game, a script fault
};

}  // namespace

int main() {
    // The game's own list: a garage with three places, of which the garage item now has ten.
    Lot own[3] = {spot(0, 100.f), spot(1, 103.f), spot(2, 97.f)};
    Header header{at(own), 3u | 3u << 16};
    const Header game = header;

    // ---- the menu as it should be: the longer list while it runs, the game's own before a load and when it goes ---------------------
    {
        Menu menu;
        CHECK(menu.start(&header, 10) && menu.patches.size() == 1 && menu.had == 3 && menu.has == 10);
        CHECK(header.list != game.list && (header.counts & 0xFFFF) == 10 && header.counts >> 16 == 10);
        std::vector<Lot> lots;
        uint64_t list = 0;
        uint32_t counts = 0;
        CHECK(readLots(kGame, at(&header), list, counts, lots) && lots.size() == 10 && parkingLots(lots) == 10);
        CHECK(memcmp(lots.data(), own, sizeof own) == 0);  // the game's own places first, unchanged

        CHECK(menu.beforeALoad() && header.list == game.list && header.counts == game.counts);
        CHECK(!menu.beforeALoad() && menu.patches.size() == 1);  // held back already; the record stays for afterwards
        menu.afterALoad();
        CHECK(header.list != game.list && (header.counts & 0xFFFF) == 10);

        menu.leave();
        CHECK(header.list == game.list && header.counts == game.counts && menu.patches.empty());
        const int writes = g_writes;
        menu.leave();  // twice (vincoStop after a fault that has ended the script already) does nothing more
        CHECK(g_writes == writes && header.list == game.list);
    }

    // ---- reloaded: the next menu starts from the game's own list and can hold it back for a load --------------------------------------
    {
        Menu first, second;
        CHECK(first.start(&header, 10) && header.list != game.list);
        first.leave();  // the reload
        CHECK(second.start(&header, 10) && second.patches.size() == 1 && second.patches[0].oldList == game.list);
        CHECK(second.beforeALoad() && header.list == game.list && header.counts == game.counts);
        second.leave();
    }

    // ---- ended by a script fault: the same way out, with whatever state the lists were in ----------------------------------------------
    {
        Menu menu;
        CHECK(menu.start(&header, 10));
        CHECK(menu.beforeALoad());  // the fault came in the pause menu: held back already
        menu.leave();
        CHECK(header.list == game.list && header.counts == game.counts);
        CHECK(menu.start(&header, 10) && header.list != game.list);  // or while the longer list was in use
        menu.leave();
        CHECK(header.list == game.list && header.counts == game.counts);
    }

    // ---- what went wrong without that way out: this is why leave() is not to be dropped -------------------------------------------------
    {
        Menu first, second;
        CHECK(first.start(&header, 10));
        const uint64_t ours = header.list;
        first.patches.clear();  // the menu's code and its records are gone, its list is still in the game
        CHECK(second.start(&header, 10) && second.patches.empty());  // long enough as it is: nothing to record ...
        CHECK(!second.beforeALoad() && header.list == ours);         // ... and so nothing that a load gets its own list back from
        header = game;  // (the test puts it back)
    }

    // ---- the game built its table anew meanwhile: neither list is ours to change -------------------------------------------------------
    {
        Menu menu;
        CHECK(menu.start(&header, 10));
        Lot other[2] = {spot(0, 500.f), spot(1, 503.f)};
        header = {at(other), 2u | 2u << 16};
        menu.leave();
        CHECK(header.list == at(other) && header.counts == (2u | 2u << 16) && menu.patches.empty());
        header = game;
    }

    // ---- a garage that needs nothing, a list that is not there, a table that takes no write --------------------------------------------
    {
        Menu menu;
        CHECK(menu.start(&header, 3) && menu.patches.empty() && menu.had == 3 && menu.has == 3 && header.list == game.list);
        CHECK(menu.start(&header, 0) && menu.patches.empty());
        Header none{0, 0}, wild{0x1234, 3u | 3u << 16}, huge{at(own), 65u | 65u << 16};
        CHECK(!menu.start(&none, 10) && !menu.start(&wild, 10) && !menu.start(&huge, 10) && menu.patches.empty());

        g_readOnly = true;
        CHECK(menu.start(&header, 10) && menu.patches.size() == 1 && !menu.patches[0].active);
        CHECK(header.list == game.list && header.counts == game.counts);
        menu.leave();
        g_readOnly = false;
        CHECK(header.list == game.list && header.counts == game.counts);
    }

    std::printf("garagelotstest PASS\n");
    return 0;
}
