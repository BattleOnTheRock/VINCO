// What the page "Give items" shows: the goods of one group out of the running game's list, all of them or only those you don't have, a
// part at a time so that a long group costs no frame. Rows are made in menu/forward/K4.pages.inc. Script thread only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include "../game/bag.h"
#include "../game/goods.h"

namespace vinco::goodspage {

constexpr std::size_t kAtOnce = 300;  // rows of one tick

using Held = std::unordered_set<uint32_t>;
Held heldIn(const Bag& bag, int who);  // the goods in this inventory, without what the other character has
std::optional<Held> held();            // yours, out of one look; nothing: cannot be read now

class List {
public:
    // group: as goods::Group. without: goods to leave out. The list of the game as it is now is kept until the end.
    void start(int group, Held without = {});
    std::vector<uint32_t> next(std::size_t most = kAtOnce);  // the next ones, in the order of the game's names; those without a name last
    bool done() const { return at_ >= goods_.size(); }
    bool nothing() const { return !given_ && done(); }       // not one good was left to show
    std::size_t inGroup() const { return goods_.size(); }

private:
    std::shared_ptr<const goods::Catalogue> list_;  // holds what goods_ looks at
    goods::View<uint32_t> goods_;
    Held without_;
    std::size_t at_ = 0, given_ = 0;
};

std::string nameOf(uint32_t goods);   // the game's name, else "no name in the game (0x1234ABCD)"
std::string aboutOf(uint32_t goods);  // whose series it belongs to and what the game says about it, "" where it says nothing
bool wordsWait(uint32_t goods);       // something the two above should say is still being looked up: only so many texts are, in one tick

// The rows that were made before all their words were there. The page asks in each tick and makes those anew that have them now.
class Late {
public:
    struct Row {
        std::size_t at = 0;
        uint32_t goods = 0;
    };
    void clear() { rows_.clear(), next_ = 0; }
    void made(std::size_t at, uint32_t goods) {  // right after the row's texts were asked for
        if (wordsWait(goods)) rows_.push_back({at, goods});
    }
    std::vector<Row> come(std::size_t most = kAtOnce);  // they are no longer noted here: call made() for each again. Looks at `most` rows
    std::size_t count() const { return rows_.size(); }

private:
    std::vector<Row> rows_;
    std::size_t next_ = 0;
};

// Where the chosen row of a page is after the page was made anew. A row is known by its key: the number of the goods it is about, for any
// other row that of its label. A row that is gone hands the choice to the next one of the old page that is still there, else to the last
// one before it.
class Stays {
public:
    // keys: of the new rows. at: the chosen row of the old page. passing: the new page only says that its rows cannot be shown now;
    // what was chosen is chosen again when they are back, unless you chose something else meanwhile.
    std::size_t follow(std::vector<uint32_t> keys, std::size_t at, bool passing = false);

private:
    std::vector<uint32_t> keys_;  // of the rows as they are now
    std::optional<uint32_t> away_;
    std::size_t left_ = 0;        // the row chosen in place of away_
};

}  // namespace vinco::goodspage
