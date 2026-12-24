// Goods into the bag and out of it, under the names the pages still call.
int g_itemCat = 0, g_itemAmount = 0, g_itemShow = 0;
bool g_itemsDirty = false;
const CatItem* findItem(uint32_t hash) {
    for (const CatItem& c : kItems)
        if (c.hash == hash) return &c;
    return nullptr;
}
void giveItem(uint32_t item, const std::string& name, int exactly = 0) {
    static constexpr int kAmounts[] = {1, 5, 10, 25, 100};
    const int count = exactly > 0 ? exactly : kAmounts[std::clamp(g_itemAmount, 0, 4)];
    tellAnswer(vinco::ledger::giveSoon({{item, count, name}}, name));
    g_itemsDirty = true;  // the page may show only what you don't have
}
