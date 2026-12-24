// The live list of goods as the Lua mods get it (vh.goods). The menu (lua/game_side.inc) and the programs that run mods without the game
// (modtest, luagoodstest) answer with the same functions. Script thread only.
#pragma once
#include "../luahost.h"
#include "goods.h"

namespace vinco::goods {

// The goods of the group with this key, in our order, each with its name in the player's language; the heading a card or an animal stands
// under is its kind. Goods without a name are left out. False: why is "reading" while the list is on its way
// or its words are, in another language than before; else a sentence.
inline bool forMods(const std::string& key, std::vector<lh::Game::Good>* out, std::string* why) {
    out->clear(), why->clear();
    int group = 0;
    while (group < kGroupCount && key != kGroups[group].key) ++group;
    if (group == kGroupCount) return *why = "no such group", false;
    const std::shared_ptr<const Catalogue> now = list();
    if (!now) {
        if (state(nullptr, why) != State::off) *why = "reading";
        else if (why->empty()) *why = "the game's list cannot be read";
        return false;
    }
    if (!wordsAreThere()) return *why = "reading", false;  // half a list would look like a whole one; News tells when it is there
    for (const uint32_t hash : now->inGroup(group)) {
        std::string name = wordsFor(hash);
        if (!name.empty()) out->push_back({hash, std::move(name), said(hash, label::group)});
    }
    return true;
}

// Whether a list has come since the last look that a mod should ask for: the first one, one with more names, one in another language. It
// is there in one piece only when the list itself is another one: version() goes up before the new words are together.
class News {
public:
    bool come() {
        std::shared_ptr<const Catalogue> now = list();
        if (!now || now == seen_) return false;
        return seen_ = std::move(now), true;
    }

private:
    std::shared_ptr<const Catalogue> seen_;
};

}  // namespace vinco::goods
