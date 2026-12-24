// menu/row_names.h: old labels of rows find the rows of today. No game. Arguments: the folder of the source and, when there is one,
// the official list of old labels (old label, new label, number rule; cells divided by tabs): then the table must say exactly the same.
#include "../menu/row_names.h"
#include "../menu/forward/R6.weapons.h"

#include "support/check.h"

#include <algorithm>
#include <map>
#include <set>

namespace fs = std::filesystem;
using rownames::changedValue;
using rownames::kRenamed;

namespace {

// The specification counts 59 pairs (menu 19.2). kFirstPages: the rows of the first pages, which got their words for 1.0.0. kWeaponPage: seven
// weapons and six rows "Give all ..." that came with the headings of the weapon page. kSince: pairs made after that count. kOpen: pairs known to
// be missing. Whoever adds a pair adds it to the official list too (umbau-1.0/spec/menu/renamed_rows.tsv): official() compares every line.
constexpr std::size_t kFirstPages = 40, kWeaponPage = 13, kWanted = 59 + kFirstPages + kWeaponPage, kOpen = 0, kSince = 1;

void count() {
    check("as many pairs as the specification counts, without the open ones", std::size(kRenamed) + kOpen == kWanted + kSince,
          std::to_string(std::size(kRenamed)) + " pairs and " + std::to_string(kOpen) + " open ones are not " + std::to_string(kWanted) + " and " + std::to_string(kSince) + " new ones");
    if (kOpen) return (void)std::printf("OPEN  %zu of the %zu pairs are missing: settings under these old labels are lost\n", kOpen, kWanted);
    std::size_t rules = 0;
    for (const auto& r : kRenamed) rules += r.values == "0>1 1>2 *>0";
    check("the number rule is in use", rules > 0);
}

void table() {
    std::set<std::string_view> old, now;
    for (const auto& r : kRenamed) old.insert(r.before), now.insert(r.now);
    check("no old label twice", old.size() == std::size(kRenamed));
    for (const auto& r : kRenamed) {
        const std::string before(r.before);
        int value = 3;
        check(before, newRowLabel(before) == r.now && newRowLabel(before, &value) == r.now && value == changedValue(r.values, 3) && r.before != r.now);
        check("  is no label of today", !now.count(r.before));  // so one look is enough
        check("  and one look is enough", newRowLabel(std::string(r.now)) == r.now);
        for (const std::string_view label : {r.before, r.now})  // cells of our files are cut at tabs and trimmed
            check("  can stand in a file", !label.empty() && textcore::trimView(label) == label && label.find_first_of("\t\r\n") == std::string_view::npos);
    }
}

// What is different between an official list and a table, one text for each pair; empty: they say the same.
template <class Table>
std::vector<std::string> differences(std::string_view list, const Table& table) {
    using Now = std::pair<std::string, std::string>;
    std::map<std::string, Now> wanted;
    std::vector<std::string> out;
    for (std::string_view line : textcore::cells(list, '\n')) {
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty() || line[0] == '#') continue;
        const auto c = textcore::cells(line, '\t');
        if (c.size() < 2) out.push_back("not a pair: " + std::string(line));
        else if (!wanted.emplace(c[0], Now(c[1], c.size() > 2 ? c[2] : std::string_view())).second) out.push_back("twice in the list: " + std::string(c[0]));
    }
    for (const auto& r : table) {
        const auto it = wanted.find(std::string(r.before));
        if (it == wanted.end()) {
            out.push_back("not in the list: " + std::string(r.before));
            continue;
        }
        if (it->second != Now(r.now, r.values)) out.push_back("another row or rule: " + std::string(r.before) + " is " + it->second.first + " " + it->second.second);
        wanted.erase(it);
    }
    for (const auto& [before, now] : wanted) out.push_back("missing in the table: " + before);
    return out;
}

void official(const char* file) {
    const rownames::Renamed made[] = {{"A", "B"}, {"C  [Lab]", "D", "0>1 1>2 *>0"}};
    check("the comparison: the same", differences("A\tB\r\n# a note\nC  [Lab]\tD\t0>1 1>2 *>0\n", made).empty());
    check("the comparison: a pair missing", differences("A\tB\nC  [Lab]\tD\t0>1 1>2 *>0\nE\tF\n", made) == std::vector<std::string>{"missing in the table: E"});
    check("the comparison: a pair too many", differences("A\tB\n", made) == std::vector<std::string>{"not in the list: C  [Lab]"});
    check("the comparison: rule and row", differences("A\tX\nC  [Lab]\tD\n", made).size() == 2);
    if (!file) return (void)std::puts("OPEN  the official list of old labels is not there: the 24 oldest pairs are not compared with it");
    std::string text;
    check("the official list can be read", filecore::readWhole(fs::u8path(file), text) == filecore::Read::done, file);
    const auto wrong = differences(text, kRenamed);
    for (const std::string& w : wrong) check("as in the official list", false, w);
    check("the table says what the official list says", wrong.empty(), std::to_string(wrong.size()) + " differences");
}

void values() {
    const char* rule = "0>1 1>2 *>0";
    check("0 becomes 1", changedValue(rule, 0) == 1);
    check("1 becomes 2", changedValue(rule, 1) == 2);
    check("anything else becomes 0", changedValue(rule, 2) == 0 && changedValue(rule, 9) == 0 && changedValue(rule, -1) == 0);
    check("no rule: the number stays", changedValue("", 4) == 4);
    check("no part fits: the number stays", changedValue("0>1", 4) == 4);
    check("parts that say nothing are left out", changedValue("x>1 0> > 0 0>5", 0) == 5);
}

void others() {
    int value = 7;
    check("an unknown label comes back", newRowLabel("No such row", &value) == "No such row" && value == 7);
    check("an empty one too", newRowLabel("").empty());
    check("whole labels only", newRowLabel("Panel colors ") == "Panel colors " && newRowLabel("panel colors") == "panel colors" && newRowLabel("Shape: Legs [Lab]") == "Shape: Legs [Lab]");
    int glass = 0;
    check("the glass of the mirror: another row, and its numbers moved up by one", newRowLabel("Real mirror: glass", &glass) == "Real mirror: model" && glass == 1);
    glass = 2;
    check("... and the last one is the first now", newRowLabel("Real mirror: glass", &glass) == "Real mirror: model" && glass == 0);
    check("the world that stands still left the Labs", newRowLabel("Freeze world AI  [Lab]") == "Freeze world AI" && newRowLabel("Freeze world AI radius  [Lab]") == "Freeze world AI radius");
    check("two that became one", newRowLabel("Infinite body armor  [Lab]") == "Infinite body armour" && newRowLabel("Infinite body armour  [Lab]") == "Infinite body armour");
    using rownames::acrossLabs;
    check("out of the Labs and into them", acrossLabs("Silent footsteps  [Lab]") == "Silent footsteps" && acrossLabs("Silent footsteps") == "Silent footsteps  [Lab]");
    check("... under the name of today", acrossLabs("One-shot kills  [Lab]") == "One shot is enough");
    check("... the mark alone is no row", acrossLabs("  [Lab]") == "  [Lab]  [Lab]");
}

// Is there a row with this label in the source? A maker of rows takes it first, the layout behind its page, the weapon list in front of a hash.
// Elsewhere the same words may stand: a short name on a button, a line of the history.
struct Source {
    std::string all;
    bool has(std::string_view before, std::string_view label, std::string_view after = "\"") const {
        return all.find((std::string(before) + "\"").append(label).append(after)) != std::string::npos;
    }
    static bool giveAll(std::string_view label) {  // made of a heading of the weapon page
        constexpr std::string_view kStart = "Give all ";
        if (label.substr(0, kStart.size()) != kStart) return false;
        const auto& titles = vinco::arms::kShelfTitles;
        return std::find(std::begin(titles), std::end(titles), label.substr(kStart.size())) != std::end(titles);
    }
    // One loop makes the rows of the times of day from their list.
    bool dayTime(std::string_view label) const {
        const std::size_t from = all.find("kDayTimes[] = {"), at = all.find((std::string("{\"").append(label)).append("\", "), from);
        return from != std::string::npos && at < all.find("}};", from);
    }
    bool row(std::string_view label) const { return giveAll(label) || has("(", label) || has("_P, ", label) || has("{", label, "\", 0x") || dayTime(label); }
    bool labRow(std::string_view label) const { return has("lab(onOff(", label) || has("lab(oneOf(", label) || has("lab(buttonFor(", label); }
};

// The renaming is really made: the new label is a row, the old one is none any more. "  [Lab]" is not in the text, lab(...) puts it there.
void source(const fs::path& root) {
    Source menu;
    for (const auto& e : fs::directory_iterator(root / "menu")) {
        const auto end = e.path().extension();
        if (e.path().filename() == "row_names.h" || (end != ".h" && end != ".inc" && end != ".cpp")) continue;
        std::string text;
        if (filecore::readWhole(e.path(), text) == filecore::Read::done) menu.all += text;
    }
    check("the source is there", menu.all.size() > 100000, root.u8string());
    check("words that are no row are told apart", menu.has("", "Infinite fuel") && !menu.row("Infinite fuel"));
    constexpr std::string_view kLab = "  [Lab]";
    const auto split = [&](std::string_view label) {
        const bool lab = label.size() > kLab.size() && label.substr(label.size() - kLab.size()) == kLab;
        return std::pair(lab ? label.substr(0, label.size() - kLab.size()) : label, lab);
    };
    // acrossLabs() may take a switch and its [Lab] twin for one row only as long as there are no two of the same name.
    std::set<std::string> labs, open;
    constexpr std::string_view kSwitch = "onOff(\"", kLocked = "lab(";
    for (std::size_t at = 0; (at = menu.all.find(kSwitch, at)) != std::string::npos;) {
        const bool locked = at >= kLocked.size() && menu.all.compare(at - kLocked.size(), kLocked.size(), kLocked) == 0;
        at += kSwitch.size();
        (locked ? labs : open).insert(menu.all.substr(at, menu.all.find('"', at) - at));
    }
    check("switches of both kinds are found", labs.size() > 10 && open.count("Silent footsteps") && open.count("Infinite reserve ammo"));
    for (const std::string& label : labs) check("no switch is there with and without [Lab]: " + label, !open.count(label));
    for (const auto& r : kRenamed) {
        const auto [before, wasLab] = split(r.before);
        const auto [now, isLab] = split(r.now);
        check("a row of today: " + std::string(r.now), menu.row(now) && menu.labRow(now) == isLab);
        if (before != now) check("  no row any more: " + std::string(r.before), !menu.row(before));
        else check("  it went out of the Labs", wasLab && !isLab);
    }
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2 && argc != 3) {
        std::puts("rownamestest <folder of the source> [<official list of old labels>]");
        return 2;
    }
    count();
    table();
    official(argc == 3 ? argv[2] : nullptr);
    values();
    others();
    source(fs::u8path(argv[1]));
    return vtest::finish("rownamestest");
}
