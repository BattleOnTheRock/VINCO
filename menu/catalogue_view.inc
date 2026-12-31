// ---------------------------------------------------------------------------------------------------- catalogues
// Menu redesign (2026-12-19), phase 4: the Hangar, Props and People & animals catalogues in the content area.
// Families with their counts on the left (PgUp/PgDn), the classes of the chosen family as chips above the cards
// (NUM 7/9), 4 x 4 cards, a sort (pictures first, A-Z, most seen) and the details on the right: the player actions
// first, the research facts (model key, name source, traits) in a FOR RESEARCH fold. Models without a name have their
// own entry under RESEARCH. Included in menu.cpp where drawLibraryPage used to be.
}  // namespace
#include "word_search.h"  // the search: every typed word, in any order, in the name, the class, the facts or the key
namespace {

constexpr int kCatNoName = 99;  // the "Without a name" entry
int catSlot(int page) {
    return page == VEHICLE_HANGAR_P ? 0 : page == NPC_LIBRARY_P ? 1 : page == ANIMAL_LIBRARY_P ? 2 : 3;
}
const char* const kCatNouns[] = {"vehicles", "people", "animals", "props"};
struct CatState {
    int family = 0;  // 0 all named models, 1.. a family, kCatNoName the models without a name
    bool chipOn = false;
    std::string chip;  // class chip of the family (vehicle class group, prop sub-category)
};
CatState g_cat[4];
int g_catSort = 0;       // 0 pictures first, 1 A-Z, 2 most seen
bool g_catFold = false;  // details: FOR RESEARCH open
struct CatCounts {
    std::vector<int> family;
    int all = 0, noName = 0;
    std::vector<std::pair<std::string, int>> chips;  // key, count (chips of the chosen family)
};
CatCounts g_catCounts[4];

const char* const kVehicleFamilies[] = {"All",    "Cars", "Bikes", "Work & service", "Emergency & military",
                                        "Air",    "Water", "Unsorted"};
// Family of each Hangar class group (kVehicleClassGroups order).
constexpr int kVehicleFamilyOfGroup[] = {0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 6, 5, 5, 4, 3, 3, 7};
static_assert(static_cast<int>(std::size(kVehicleFamilyOfGroup)) == kVehicleClassGroupCount, "one family per class group");
struct CatToken {
    const char* token;
    const char* label;
};
// The dictionary's class column (tools/model_names.py): ped and animal groups.
const CatToken kPedFamilies[] = {{"", "All"},       {"civilian", "Civilians"}, {"worker", "Workers"},
                                 {"story", "Story characters"}, {"police", "Police"}, {"gang", "Gangs"},
                                 {"security", "Security"}, {"", "Unsorted"}};
const CatToken kAnimalFamilies[] = {{"", "All"}, {"bird", "Birds"}, {"wild", "Wild"}, {"water", "Water"},
                                    {"pet", "Pets"}, {"farm", "Farm"}, {"", "Other animals"}};

int catFamilyCount(int slot) {
    switch (slot) {
        case 0: return static_cast<int>(std::size(kVehicleFamilies));
        case 1: return static_cast<int>(std::size(kPedFamilies));
        case 2: return static_cast<int>(std::size(kAnimalFamilies));
        default: return kPropCategoryCount;
    }
}
std::string catFamilyLabel(int slot, int family) {
    if (family == kCatNoName) return "Without a name";
    family = std::clamp(family, 0, catFamilyCount(slot) - 1);
    switch (slot) {
        case 0: return kVehicleFamilies[family];
        case 1: return kPedFamilies[family].label;
        case 2: return kAnimalFamilies[family].label;
        default: return family == 0 ? "All" : family == kPropCategoryCount - 1 ? "Unsorted" : kPropCategories[family].label;
    }
}
int catTokenFamily(const CatToken* table, int count, const std::string& cls) {
    for (int f = 1; f < count - 1; ++f)
        if (cls == table[f].token) return f;
    return count - 1;
}
int catFamilyOf(int page, const vhcatalog::ModelRecord& record) {
    switch (catSlot(page)) {
        case 0: return kVehicleFamilyOfGroup[vehicleClassGroup(record.model_class)];
        case 1: return catTokenFamily(kPedFamilies, static_cast<int>(std::size(kPedFamilies)), record.model_class);
        case 2: return catTokenFamily(kAnimalFamilies, static_cast<int>(std::size(kAnimalFamilies)), record.model_class);
        default: return propCategory(record.model_class);
    }
}
// Chip of a model inside its family: the Hangar class group, the prop sub-category ("roadside-bins" -> "bins").
std::string catChipKey(int page, const vhcatalog::ModelRecord& record) {
    if (page == VEHICLE_HANGAR_P) return std::to_string(vehicleClassGroup(record.model_class));
    if (page == PROP_LIBRARY_P) {
        const size_t dash = record.model_class.find('-');
        return dash == std::string::npos ? std::string() : record.model_class.substr(dash + 1);
    }
    return {};
}
std::string catChipLabel(int page, const std::string& key) {
    if (page == VEHICLE_HANGAR_P) {
        const int g = std::clamp(std::atoi(key.c_str()), 0, kVehicleClassGroupCount - 1);
        return kVehicleClassGroups[g].label;
    }
    if (key.empty()) return "General";
    std::string s = key;
    for (char& c : s) c = c == '-' ? ' ' : c;
    s[0] = static_cast<char>(toupper(static_cast<unsigned char>(s[0])));
    return s;
}
bool catUnresolved(const vhcatalog::ModelRecord& record) {
    return record.user_name.empty() &&
           (record.name_source == "fallback-hash" || record.model_name.rfind("Unresolved model ", 0) == 0);
}
bool catHasPicture(const vhcatalog::ModelRecord& record) {
    vhthumbs::TileRef ref;
    return g_thumbIndex.Find(record.entity_type, record.model_id_kind, record.model_hash, ref);
}

// Readable names (decision 7): "Emerus (emerus)" -> "Emerus"; ped models "a_m_y_beach_01" -> "Beach" (man, young).
std::string catInnerName(const std::string& name) {
    const size_t open = name.rfind(" (");
    return open != std::string::npos && !name.empty() && name.back() == ')' ? name.substr(open + 2, name.size() - open - 3)
                                                                             : std::string();
}
// Ped model names "a_m_y_beach_01": type, sex (m/f/x), age (y/m/o/x), then the name.
bool catPedPattern(const std::string& model, size_t& a) {
    a = model.find('_');
    return a != std::string::npos && a >= 1 && a <= 2 && model.size() > a + 5 && model[a + 2] == '_' &&
           model[a + 4] == '_' && std::strchr("mfx", model[a + 1]) && std::strchr("ymox", model[a + 3]);
}
std::string catPedWho(const std::string& model) {
    size_t a = 0;
    if (!catPedPattern(model, a)) return {};
    const char g = model[a + 1], age = model[a + 3];
    const char* who = g == 'm' ? "Man" : g == 'f' ? "Woman" : nullptr;
    const char* old = age == 'y' ? "young" : age == 'm' ? "middle-aged" : age == 'o' ? "older" : nullptr;
    if (!who) return old ? std::string(old) : std::string();
    return old ? std::string(who) + ", " + old : std::string(who);
}
std::string catPedName(const std::string& model) {
    std::string rest;
    size_t a = 0;
    if (catPedPattern(model, a)) rest = model.substr(a + 5);
    else if (model.rfind("cs_", 0) == 0 || model.rfind("ig_", 0) == 0) rest = model.substr(3);
    else return model;
    std::string out, token;
    auto flush = [&] {
        static const char* const kSkip[] = {"mixed", "high", "mid", "low", "aa"};
        bool skip = token.empty() || std::all_of(token.begin(), token.end(), [](char c) { return c >= '0' && c <= '9'; });
        for (const char* k : kSkip) skip = skip || token == k;
        if (!skip) out += (out.empty() ? "" : " ") + token;
        token.clear();
    };
    for (char c : rest) {
        if (c == '_') flush();
        else token += c;
    }
    flush();
    if (out.empty()) return model;
    out[0] = static_cast<char>(toupper(static_cast<unsigned char>(out[0])));
    return out;
}
std::string catTitle(int page, const vhcatalog::ModelRecord& record) {
    if (!record.user_name.empty()) return record.user_name;
    const std::string name = displayName(record);
    if (page == NPC_LIBRARY_P) return catPedName(record.model_name);
    const std::string inner = catInnerName(name);
    return inner.empty() ? name : name.substr(0, name.size() - inner.size() - 3);
}
std::string catSeats(const vhcatalog::ModelRecord& record) {
    const size_t at = record.traits.find(" seats");
    if (at == std::string::npos) return {};
    size_t start = at;
    while (start > 0 && isdigit(static_cast<unsigned char>(record.traits[start - 1]))) --start;
    return start < at ? record.traits.substr(start, at - start) : std::string();
}
std::string catSubline(int page, const vhcatalog::ModelRecord& record) {
    if (catUnresolved(record)) return "No name yet";
    const int slot = catSlot(page), family = catFamilyOf(page, record);
    switch (slot) {
        case 0: {
            const std::string seats = catSeats(record);
            return catChipLabel(page, catChipKey(page, record)) + (seats.empty() ? "" : "  \xC2\xB7  " + seats + " seats");
        }
        case 1: {
            const std::string who = catPedWho(record.model_name);
            return (who.empty() ? "" : who + "  \xC2\xB7  ") + catFamilyLabel(slot, family);
        }
        case 2: return catFamilyLabel(slot, family);
        default: {
            const std::string sub = catChipKey(page, record);
            return catFamilyLabel(slot, family) + (sub.empty() ? "" : "  \xE2\x80\xBA  " + catChipLabel(page, sub));
        }
    }
}

// Filter, counts and sort of one catalogue (also the libraries' old rebuildLibraryFilter).
void catRebuild(int page) {
    auto& records = libraryRecords(page);
    auto& indices = filteredLibraryIndices(page);
    const int slot = catSlot(page);
    CatState& st = g_cat[slot];
    CatCounts& cc = g_catCounts[slot];
    cc = CatCounts{};
    cc.family.assign(static_cast<size_t>(catFamilyCount(slot)), 0);
    if (st.family != kCatNoName) st.family = std::clamp(st.family, 0, catFamilyCount(slot) - 1);
    const bool inFamily = st.family > 0 && st.family != kCatNoName;
    std::map<std::string, int> chipCount;
    indices.clear();
    indices.reserve(records.size());
    const std::vector<std::string> typed = wordsearch::wordsOf(g_librarySearchText);
    for (size_t i = 0; i < records.size(); ++i) {
        const auto& record = records[i];
        const bool unresolved = catUnresolved(record);
        int family = 0;
        if (unresolved) {
            ++cc.noName;
        } else {
            family = catFamilyOf(page, record);
            ++cc.family[static_cast<size_t>(family)];
            ++cc.all;
        }
        if ((st.family == kCatNoName) != unresolved) continue;
        if (inFamily) {
            if (family != st.family) continue;
            const std::string key = catChipKey(page, record);
            if (slot == 0 || slot == 3) ++chipCount[key];
            if (st.chipOn && key != st.chip) continue;
        }
        if (!wordsearch::finds(typed, {record.model_name, record.user_name, record.model_class, record.traits, record.model_hash})) continue;
        indices.push_back(static_cast<int>(i));
    }
    for (const auto& [key, count] : chipCount) cc.chips.push_back({key, count});
    if (slot == 0)  // Hangar: class order of the table
        std::sort(cc.chips.begin(), cc.chips.end(),
                  [](const auto& a, const auto& b) { return std::atoi(a.first.c_str()) < std::atoi(b.first.c_str()); });
    else  // props: the biggest sub-categories first
        std::stable_sort(cc.chips.begin(), cc.chips.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (cc.chips.size() < 2) cc.chips.clear();  // one class only: no chips
    // Sort: pictures first (then A-Z), A-Z, most seen.
    struct Key {
        int picture;
        uint64_t seen;
        std::string name;
    };
    std::vector<Key> keys(records.size());
    for (int i : indices) {
        const auto& record = records[static_cast<size_t>(i)];
        std::string name = catTitle(page, record);
        for (auto& c : name) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        keys[static_cast<size_t>(i)] = {g_catSort == 0 && !catHasPicture(record) ? 1 : 0, record.observations, std::move(name)};
    }
    std::stable_sort(indices.begin(), indices.end(), [&keys](int a, int b) {
        const Key& x = keys[static_cast<size_t>(a)];
        const Key& y = keys[static_cast<size_t>(b)];
        if (g_catSort == 2 && x.seen != y.seen) return x.seen > y.seen;
        if (x.picture != y.picture) return x.picture < y.picture;
        return x.name < y.name;
    });
    const int maxIndex = indices.empty() ? 0 : static_cast<int>(indices.size() - 1);
    g_book.chosen[page] = std::clamp(g_book.chosen[page], 0, maxIndex);
}

// Left list: "All ...", the families with models, then RESEARCH. People & animals list both pages.
struct CatEntry {
    int page = -1, family = 0, count = 0;
    std::string label;
    const char* caption = nullptr;  // a section line above this entry
};
std::vector<CatEntry> catEntries(int page) {
    std::vector<CatEntry> out;
    const bool people = page == NPC_LIBRARY_P || page == ANIMAL_LIBRARY_P;
    auto add = [&](int p, const char* caption) {
        const int slot = catSlot(p);
        const CatCounts& cc = g_catCounts[slot];
        out.push_back({p, 0, cc.all, std::string("All ") + kCatNouns[slot], caption});
        for (int f = 1; f < catFamilyCount(slot); ++f)
            if (static_cast<size_t>(f) < cc.family.size() && cc.family[static_cast<size_t>(f)] > 0)
                out.push_back({p, f, cc.family[static_cast<size_t>(f)], catFamilyLabel(slot, f), nullptr});
    };
    if (people) {
        add(NPC_LIBRARY_P, "People");
        add(ANIMAL_LIBRARY_P, "Animals");
        out.push_back({NPC_LIBRARY_P, kCatNoName, g_catCounts[1].noName, "People without a name", "Research"});
        if (g_catCounts[2].noName)
            out.push_back({ANIMAL_LIBRARY_P, kCatNoName, g_catCounts[2].noName, "Animals without a name", nullptr});
    } else {
        add(page, nullptr);
        out.push_back({page, kCatNoName, g_catCounts[catSlot(page)].noName, "Without a name", "Research"});
    }
    return out;
}
void catApply(int page, int family) {
    CatState& st = g_cat[catSlot(page)];
    st.family = family;
    st.chipOn = false;
    g_book.chosen[page] = 0;
    g_searchActive = false;
    if (page != currentPage()) openWorkspace(page);  // People <-> Animals
    rebuildLibraryFilter(page);
}
void catStepFamily(int page, int direction) {
    const auto entries = catEntries(page);
    if (entries.empty()) return;
    int at = 0;
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].page == page && entries[i].family == g_cat[catSlot(page)].family) at = static_cast<int>(i);
    const CatEntry& e = entries[static_cast<size_t>(vhhub::wrap(at + direction, static_cast<int>(entries.size())))];
    catApply(e.page, e.family);
}
void catPickChip(int page, int index) {  // 0 all, 1.. a chip
    CatState& st = g_cat[catSlot(page)];
    const auto& chips = g_catCounts[catSlot(page)].chips;
    st.chipOn = index > 0 && static_cast<size_t>(index) <= chips.size();
    if (st.chipOn) st.chip = chips[static_cast<size_t>(index - 1)].first;
    g_book.chosen[page] = 0;
    rebuildLibraryFilter(page);
}
void cycleMenuPage(int direction);  // menu.cpp
void catStepChip(int page, int direction) {
    const int slot = catSlot(page);
    const auto& chips = g_catCounts[slot].chips;
    if (chips.empty()) return cycleMenuPage(direction);  // no classes here: NUM 7/9 change the tab, as on every page
    int at = 0;
    if (g_cat[slot].chipOn)
        for (size_t i = 0; i < chips.size(); ++i)
            if (chips[i].first == g_cat[slot].chip) at = static_cast<int>(i) + 1;
    const int next = at + direction;
    if (next < 0 || next > static_cast<int>(chips.size())) {  // past the first or the last class: on to the next tab
        catPickChip(page, 0);                                 // (until 2026-12-22 they went round and never led out)
        return cycleMenuPage(direction);
    }
    catPickChip(page, next);
}
const char* catName(int page) {
    return page == VEHICLE_HANGAR_P ? "Hangar" : page == PROP_LIBRARY_P ? "Props" : "People & animals";
}
std::string catSummary(int page) {
    const int slot = catSlot(page);
    const CatState& st = g_cat[slot];
    std::string s = st.family == 0 ? std::string("All ") + kCatNouns[slot] : catFamilyLabel(slot, st.family);
    if (st.chipOn) s += "  \xE2\x80\xBA  " + catChipLabel(page, st.chip);
    return s + "  \xC2\xB7  " + countText(filteredLibraryIndices(page).size()) + " shown";
}

// Strip above the cards: class chips (left), count and sort (right).
void catDrawStrip(int page) {
    const vhhub::Rect s = vhui::cardStrip();
    const int slot = catSlot(page);
    const CatState& st = g_cat[slot];
    const float y = s.y + 10, h = 32;
    static const char* const kSorts[] = {"PICTURES FIRST", "A\xE2\x80\x93Z", "MOST SEEN"};
    float rx = s.x + s.w - 16;
    for (int i = 2; i >= 0; --i) {
        const float w = vhui::textW(kSorts[i], 11, true) + 24;
        rx -= w;
        const vhhub::Rect r{rx, y, w, h};
        const uint32_t lit = vhtheme::modern() ? vhdeck::kGlow : vhui::kBlue;
        vhhub::softR(r, g_catSort == i ? vhhub::alpha(lit, 0x30) : vhui::kCard, vhui::kRadControl);
        vhhub::softFrame(r, g_catSort == i ? lit : vhui::kLine, vhui::kRadControl);
        vhhub::TC(kSorts[i], r.x + r.w / 2, r.y, r.h, 11, g_catSort == i ? vhui::kText : vhui::kMuted, 1);
        hitRect(r, HIT_CAT_SORT, i);
        rx -= 6;
    }
    const size_t shown = filteredLibraryIndices(page).size();
    const std::string count = g_librarySearchText.empty() ? countText(shown) + " " + kCatNouns[slot]
                                                          : countText(shown) + " found";
    vhhub::TC(count, rx - 10, y, h, 12.5f, vhui::kMuted, 2);
    rx -= vhui::textW(count, 12.5f) + 26;
    const auto& chips = g_catCounts[slot].chips;
    float x = s.x + 16;
    if (chips.empty()) {
        const std::string hint = st.family == kCatNoName ? "Models the logger saw that have no name yet"
                                 : st.family == 0      ? "Choose a category on the left (PGUP/PGDN)"
                                                       : catFamilyLabel(slot, st.family);
        vhhub::TC(vhui::cutTo(hint, 13, rx - x), x, y, h, 13,
                  st.family > 0 && st.family != kCatNoName ? vhui::kSoft : vhui::kDimText);
        return;
    }
    int total = 0;
    for (const auto& c : chips) total += c.second;
    for (size_t i = 0; i <= chips.size(); ++i) {
        const std::string label = i == 0 ? std::string("All") : catChipLabel(page, chips[i - 1].first);
        const std::string n = countText(i == 0 ? total : chips[i - 1].second);
        const float w = vhui::textW(label, 11.5f, true) + vhui::textW(n, 11) + 34;
        if (x + w > rx - 8) {
            vhhub::TC("+" + std::to_string(chips.size() + 1 - i) + "  NUM 7/9", x + 4, y, h, 11, vhui::kDimText);
            break;
        }
        const bool on = i == 0 ? !st.chipOn : st.chipOn && st.chip == chips[i - 1].first;
        const vhhub::Rect r{x, y, w, h};
        const bool modern = vhtheme::modern();
        const float round = modern ? vhdeck::kRadField : 16.f;
        const uint32_t lit = modern ? vhui::kText : vhui::kInk;
        vhhub::softR(r, !on ? vhui::kCard : modern ? vhhub::alpha(vhdeck::kGlow, 0x2C) : vhui::kMint, round);
        if (!on || modern) vhhub::softFrame(r, on ? vhdeck::kGlow : vhui::kLine, round);
        vhhub::TC(vhui::upper(label), r.x + 14, r.y, r.h, 11.5f, on ? lit : vhui::kSoft);
        vhhub::TC(n, r.x + r.w - 12, r.y, r.h, 11, on ? lit : vhui::kDimText, 2);
        hitRect(r, HIT_CAT_CHIP, static_cast<int>(i));
        x += w + 8;
    }
}

// Details on the right: picture, name, facts, the player action, then FOR RESEARCH (fold).
void catDrawInspector(int page, const vhcatalog::ModelRecord* record, int pos, int n) {
    const vhhub::Rect c = vhui::catalogInspector();
    if (!vhtheme::modern()) vhhub::R(c, vhui::kSidebar);
    vhhub::hairline(c.x, c.y, 1, c.h, vhui::kLine);
    const float x = c.x + 16, w = c.w - 32;
    vhui::kicker(vhui::upper(catName(page)) + (record ? "  \xC2\xB7  " + countText(pos + 1) + " OF " + countText(n) : ""), x,
                 c.y + 14);
    const vhhub::Rect img{x, c.y + 36, w, w * 9.f / 16.f};
    if (!record) {
        vhhub::softR(img, 0x0C121BFF, vhui::kRadCard);
        vhhub::T("Nothing selected", x, img.y + img.h + 18, 21, vhui::kText);
        vhhub::T("Choose a category on the left or clear the search.", x, img.y + img.h + 50, 12.5f, vhui::kMuted);
        return;
    }
    drawThumbnail(*record, img);
    float y = img.y + img.h + 14;
    for (const auto& line : vhui::wrapTo(catTitle(page, *record), 21, w, 2)) {
        vhhub::T(line, x, y, 21, vhui::kText);
        y += 28;
    }
    vhhub::T(vhui::cutTo(catSubline(page, *record), 13, w), x, y, 13, vhui::kMuted);
    y += 30;
    auto kv = [&](const std::string& k, const std::string& v) {
        vhhub::T(vhui::upper(k), x, y + 1, 11, vhui::kDimText);
        vhhub::T(vhui::cutTo(v, 13, w - 116), x + 116, y, 13, vhui::kSoft);
        y += 22;
    };
    const int slot = catSlot(page);
    if (slot == 0) {
        kv("Class", catChipLabel(page, catChipKey(page, *record)));
        const std::string seats = catSeats(*record);
        kv("Seats", seats.empty() ? "-" : seats);
    } else if (slot == 3) {
        kv("Category", catFamilyLabel(slot, catFamilyOf(page, *record)));
        const std::string sub = catChipKey(page, *record);
        kv("Sub-category", sub.empty() ? "-" : catChipLabel(page, sub));
    } else {
        kv("Group", catUnresolved(*record) ? "-" : catFamilyLabel(slot, catFamilyOf(page, *record)));
        if (slot == 1) {
            const std::string who = catPedWho(record->model_name);
            kv("Who", who.empty() ? "-" : who);
        }
    }
    kv("Seen in game", record->observations ? countText(record->observations) + " times" : "-");
    y += 8;
    // The player action: spawning stays experimental and locked until the user switches it on.
    const bool player = isPlayerModel(page, *record);
    const vhhub::Rect act{x, y, w, 46};
    if (player) {
        vhui::button(act, "PLAYER MODEL", vhui::kLocked, 14);
    } else if (page == VEHICLE_HANGAR_P && g_allowLibrarySpawn) {  // vehicles: in front of you, or with you at the wheel
        const float half = (w - 8) / 2;
        const vhhub::Rect a{x, y, half, 46}, b{x + half + 8, y, half, 46};
        vhui::button(a, "SPAWN", vhui::kPrimary, 14);
        hitRect(a, HIT_LIBRARY_ACTION, 0);
        vhui::button(b, "SPAWN + GET IN", vhui::kOutline, 14);
        hitRect(b, HIT_LIBRARY_ACTION, 3);
    } else {
        vhui::button(act, g_allowLibrarySpawn ? "SPAWN (EXPERIMENTAL)" : "SPAWN LOCKED",
                     g_allowLibrarySpawn ? vhui::kPrimary : vhui::kLocked, 14);
        hitRect(act, HIT_LIBRARY_ACTION, 0);
    }
    y += 54;
    const std::string note = player ? "Player model - it is never imported or spawned as an NPC."
                             : !g_allowLibrarySpawn
                                 ? "EXPERIMENTAL \xC2\xB7 LOCKED - turn on SETTINGS > Labs > Enable experimental library spawning."
                                 : page == VEHICLE_HANGAR_P
                                 ? "Experimental spawn. + GET IN puts you at the wheel (boats, aircraft, big trucks). Remembered for Delete my spawned entities."
                                 : "Experimental spawn; spawned entities are remembered (WORLD > Build > Delete my spawned entities).";
    for (const auto& line : vhui::wrapTo(note, 12, w, 2)) {
        vhhub::T(line, x, y, 12, player || !g_allowLibrarySpawn ? vhui::kAmber : vhui::kMuted);
        y += 18;
    }
    y += 10;
    // FOR RESEARCH: the facts the discovery work needs.
    const vhhub::Rect fold{x, y, w, 34};
    vhhub::softR(fold, vhui::kCard, vhui::kRadControl);
    vhhub::TC(std::string("FOR RESEARCH  ") + (g_catFold ? "\xE2\x96\xBE" : "\xE2\x96\xB8"), fold.x + 14, fold.y, fold.h, 11.5f,
              vhui::kSoft);
    vhhub::TC("click", fold.x + fold.w - 14, fold.y, fold.h, 11, vhui::kDimText, 2);
    hitRect(fold, HIT_CAT_FOLD, 0);
    y += 44;
    if (!g_catFold) return;
    const std::string inner = catInnerName(record->model_name);
    kv("Model name", inner.empty() ? record->model_name : inner);
    kv("Model key", record->model_hash);
    kv("Name from", record->user_name.empty() ? record->name_source : "user (" + record->model_name + ")");
    kv("Class token", record->model_class.empty() ? std::string("-") : record->model_class);
    for (const auto& line : vhui::wrapTo(record->traits.empty() ? "Traits: none yet (read while the logger scans this model)."
                                                               : "Traits (auto): " + record->traits,
                                         12, w, 3)) {
        vhhub::T(line, x, y, 12, vhui::kMuted);
        y += 18;
    }
    y += 8;
    const float bw = (w - 8) / 2;
    const vhhub::Rect name{x, y, bw, 40}, key{x + bw + 8, y, bw, 40};
    vhui::button(name, "NAME / CLASS  (NUM .)", vhui::kOutline, 11.5f);
    hitRect(name, HIT_LIBRARY_ACTION, 2);
    vhui::button(key, "SHOW MODEL KEY", vhui::kQuiet, 11.5f);
    hitRect(key, HIT_LIBRARY_ACTION, 1);
}

// Library workspace (Hangar, Props, People & animals): families | strip + 4 x 4 cards | details.
void drawLibraryPage(int activePage) {
    refreshStatusCache();
    auto& records = libraryRecords(activePage);
    const auto& visible = filteredLibraryIndices(activePage);
    const int n = static_cast<int>(visible.size());
    int& selectedPos = g_book.chosen[activePage];
    selectedPos = std::clamp(selectedPos, 0, std::max(0, n - 1));

    std::vector<vhui::Category> cats;
    for (const CatEntry& e : catEntries(activePage)) {
        if (e.caption) cats.push_back({e.caption, "", 0, 0, false});
        cats.push_back({e.label, countText(e.count), HIT_CAT_FAMILY, e.page * 1000 + e.family,
                        e.page == activePage && e.family == g_cat[catSlot(activePage)].family});
    }
    if (activePage == VEHICLE_HANGAR_P) {  // the Vehicle finder (Discovery Centre, validated vehicles)
        cats.push_back({"Vehicle finder", countText(g_statusCache.vehicleCandidatesValidated), HIT_VEHICLE_FINDER, 0, false});
        cats.push_back({"Accept validated", g_statusCache.vehicleCandidatesValidated ? "ALL" : "", HIT_VEHICLE_FINDER, 1, false});
    }
    vhui::drawCategories(cats, addHit);
    const vhhub::Rect column = vhui::categoryColumn();
    const vhhub::Rect refresh{column.x + 10, column.y + column.h - 52, column.w - 20, 40};
    vhui::button(refresh, "REFRESH SNAPSHOT", vhui::kOutline, 12);
    hitRect(refresh, HIT_LIBRARY_REFRESH, 0);
    catDrawStrip(activePage);

    const int rows = (n + vhui::kCardCols - 1) / vhui::kCardCols;
    const int firstRow = std::clamp(selectedPos / vhui::kCardCols - 1, 0, std::max(0, rows - vhui::kCardRows));
    for (int slot = 0; slot < vhui::kCardSlots && n > 0; ++slot) {
        const int pos = firstRow * vhui::kCardCols + slot;
        const vhhub::Rect r = vhui::cardRect(slot);
        if (pos >= n) {
            vhui::drawEmptyCard(r);
            continue;
        }
        const auto& record = records[static_cast<size_t>(visible[static_cast<size_t>(pos)])];
        vhui::CardView card;
        card.title = catTitle(activePage, record);
        card.sub = catSubline(activePage, record);
        card.selected = pos == selectedPos;
        if (isPlayerModel(activePage, record)) {
            card.badge = "PLAYER MODEL";
            card.badgeColour = vhui::kAmber;
        } else if (catUnresolved(record)) {
            card.badge = "NO NAME";
            card.badgeColour = vhui::kAmber;
        }
        vhui::drawCard(r, card);
        drawThumbnail(record, vhui::cardImageRect(r));
        vhui::drawCardBadge(r, card);
        hitRect(r, HIT_LIBRARY_CARD, pos);
    }
    if (rows > vhui::kCardRows) {  // where the shown rows are in the list
        const vhhub::Rect g = vhui::cardGrid();
        const float track = g.h - 24, knob = std::max(28.f, track * vhui::kCardRows / rows);
        const float top = g.y + 12 + (track - knob) * firstRow / std::max(1, rows - vhui::kCardRows);
        vhhub::softR({g.x + g.w - 7, g.y + 12, 3, track}, vhui::kTrack, 2);
        vhhub::softR({g.x + g.w - 7, top, 3, knob}, vhtheme::modern() ? vhdeck::kGlow : vhui::kBlue, 2);
    }
    if (n == 0) {
        const vhhub::Rect g = vhui::cardGrid();
        vhhub::T("NO MATCHING MODELS", g.x + 24, g.y + 28, 18, vhui::kAmber);
        if (activePage == VEHICLE_HANGAR_P && records.empty()) {
            vhhub::T("The Hangar holds the vehicles you accepted from the Discovery Center.", g.x + 24, g.y + 60, 14,
                     vhui::kMuted);
            vhhub::T(countText(g_statusCache.vehicleCandidatesValidated) + " validated and " +
                         countText(g_statusCache.vehicleCandidatesPending) + " pending vehicles wait in the Vehicle finder (left).",
                     g.x + 24, g.y + 84, 14, vhui::kMuted);
        } else if (activePage == PROP_LIBRARY_P && records.empty()) {
            vhhub::T("The Prop Library is empty. Add the props the model-name dictionary knows, or aim at props "
                     "with the Discovery Logger ON.", g.x + 24, g.y + 60, 14, vhui::kMuted);
            const vhhub::Rect add{g.x + 24, g.y + 92, 360, 44};
            vhui::button(add, "ADD KNOWN PROPS FROM DICTIONARY", vhui::kPrimary, 12);
            hitRect(add, HIT_PROP_IMPORT, 0);
        } else if (records.empty()) {
            vhhub::T("Turn the Discovery Logger ON and explore; props are found by aiming at them.", g.x + 24, g.y + 60, 14,
                     vhui::kMuted);
        } else {
            vhhub::T("Nothing matches. Clear the search or choose \"All " + std::string(kCatNouns[catSlot(activePage)]) + "\".",
                     g.x + 24, g.y + 60, 14, vhui::kMuted);
        }
    }
    catDrawInspector(activePage, n ? &records[static_cast<size_t>(visible[static_cast<size_t>(selectedPos)])] : nullptr,
                     selectedPos, n);
}
