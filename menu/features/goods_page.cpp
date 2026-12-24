#include "goods_page.h"
#include <algorithm>
#include <utility>
#include "../game/ledger.h"
#include "../host.h"

namespace vinco::goodspage {

Held heldIn(const Bag& bag, int who) {
    Held found;
    const Bag::Thing* const you = bag.yours(who);
    for (const Bag::Thing& t : bag.all()) {
        if (!t.goods || t.count <= 0) continue;
        const Bag::Thing* up = &t;
        for (int n = 0; n < 16 && up && up->goods != Bag::kCharacter; ++n) up = bag.ownerOf(*up);
        const bool someone = up && up->goods == Bag::kCharacter;
        if (!someone || !you || up->at == you->at) found.insert(t.goods);  // what belongs to nobody is for both
    }
    return found;
}
std::optional<Held> held() {
    const ledger::Access access = ledger::open("Give items");
    if (!access.ok) return {};
    const Bag bag = Bag::read(access.inv);
    if (!bag.ok()) return {};
    return heldIn(bag, host::bodyWho());
}

void List::start(int group, Held without) {
    list_ = goods::list();
    goods_ = list_ ? list_->inGroup(group) : goods::View<uint32_t>();
    without_ = std::move(without);
    at_ = given_ = 0;
}
std::vector<uint32_t> List::next(std::size_t most) {
    std::vector<uint32_t> out;
    out.reserve(std::min(most, goods_.size() - at_));
    for (; !done() && out.size() < most; ++at_)
        if (!without_.count(goods_[at_])) out.push_back(goods_[at_]);
    given_ += out.size();
    return out;
}

std::string nameOf(uint32_t goods) {
    const std::string words = goods::wordsFor(goods);
    return words.empty() ? "no name in the game (" + goods::hashText(goods) + ")" : words;
}
std::string aboutOf(uint32_t goods) {
    std::string text = goods::said(goods, goods::label::group);
    if (!text.empty() && text.back() != '.') text += '.';
    const std::string about = goods::about(goods);
    return about.empty() ? text : text.empty() ? about : text + ' ' + about;
}
bool wordsWait(uint32_t goods) {
    using namespace goods::label;
    const std::shared_ptr<const goods::Catalogue> list = goods::list();
    if (!list) return false;
    for (const uint32_t kind : {name, shortName, variant, title, group, description})
        if (const uint32_t text = list->label(goods, kind); text && goods::memory().waiting(text)) return true;
    return false;
}
std::vector<Late::Row> Late::come(std::size_t most) {
    std::vector<Row> out;
    for (std::size_t n = std::min(most, rows_.size()); n > 0; --n) {
        if (next_ >= rows_.size()) next_ = 0;
        if (wordsWait(rows_[next_].goods)) {
            ++next_;
            continue;
        }
        out.push_back(rows_[next_]);
        rows_[next_] = rows_.back(), rows_.pop_back();
    }
    return out;
}

std::size_t Stays::follow(std::vector<uint32_t> keys, std::size_t at, bool passing) {
    const std::vector<uint32_t> was = std::exchange(keys_, std::move(keys));
    const std::size_t none = keys_.size();
    const auto find = [&](uint32_t key) { return static_cast<std::size_t>(std::find(keys_.begin(), keys_.end(), key) - keys_.begin()); };
    if (away_ && at != left_) away_.reset();
    if (!away_ && passing && at < was.size()) away_ = was[at];
    std::size_t to = away_ ? find(*away_) : none;
    if (!passing) away_.reset();
    for (std::size_t n = at; to == none && n < was.size(); ++n) to = find(was[n]);
    for (std::size_t n = std::min(at, was.size()); to == none && n > 0; --n) to = find(was[n - 1]);
    if (to == none) to = none ? std::min(at, none - 1) : 0;
    return left_ = to;
}

}  // namespace vinco::goodspage
