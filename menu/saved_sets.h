// The saved sets of clothes and weapons (VINCO_Sets.ini) as the menu has them: read once, written whole. One line of the file: gear_sets.h.
// The file also says on whose look each piece was seen. When a set has gone on and that is known better than the file has it, for the first
// time or because it names a wrong one, it has to be written again: else the search for the right look begins anew in every session.
// A line that cannot be read (damaged by hand, a place this version does not have) stays in the file as it is until a set is saved at its
// place: the file is written whole, and what the menu does not understand is not the menu's to throw away.
// Tested by tests/dressertest.cpp. Script thread only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "features/dresser.h"
#include "gear_sets.h"
#include "kept_file.h"
#include "kept_lines.h"

namespace vhgear {
struct SavedSet {
    uint64_t model = 0;  // 0: an empty place
    std::vector<vinco::dresser::Piece> clothes;
    std::vector<uint32_t> weapons;
    std::vector<vinco::dresser::Piece> looks;  // hair, make-up and tattoos, empty: saved without them
    std::vector<uint64_t> inFile;  // for each of the clothes the look the file names, 0: none
};
class SavedSets {
public:
    explicit SavedSets(int places) : sets_(static_cast<std::size_t>(places)) {}
    SavedSet& operator[](int place) { return sets_[static_cast<std::size_t>(place)]; }
    const SavedSet& operator[](int place) const { return sets_[static_cast<std::size_t>(place)]; }
    bool known() const { return file_.known(); }  // false: another program holds the file, so nobody knows what is in it

    void read(const std::filesystem::path& path) {
        Set one;
        file_.read(path, [&](std::string_view line) {
            if (!readSet(line, static_cast<int>(sets_.size()), one)) return refused_.note(line);
            SavedSet set;
            set.model = one.model, set.weapons = one.weapons;
            for (const Piece& p : one.clothes) {
                set.clothes.push_back(vinco::dresser::pieceOf(p.item, p.pack, p.category));
                set.inFile.push_back(p.from);
                vinco::dresser::noteModelWith(p.item, p.from);
            }
            for (const Piece& p : one.looks) set.looks.push_back(vinco::dresser::pieceOf(p.item, p.pack, p.category));
            sets_[static_cast<std::size_t>(one.number - 1)] = std::move(set);
        });
    }
    bool write(const std::filesystem::path& path) {  // false: it is as it was, and learned() goes on saying so
        std::string text = "# VINCO sets of clothes and weapons: number | character model | item:pack:category ... | weapon keys | item:model it was seen on ... | hair and tattoos ...\n";
        for (std::size_t i = 0; i < sets_.size(); ++i) {
            const SavedSet& s = sets_[i];
            if (!s.model) continue;
            Set line;
            line.number = static_cast<int>(i) + 1, line.model = s.model, line.weapons = s.weapons;
            const std::vector<uint64_t> from = origins(s);
            for (std::size_t k = 0; k < s.clothes.size(); ++k) line.clothes.push_back({s.clothes[k].goods, s.clothes[k].variant, s.clothes[k].category, from[k]});
            for (const vinco::dresser::Piece& p : s.looks) line.looks.push_back({p.goods, p.variant, p.category, 0});
            text += writeSet(line) + "\n";
        }
        refused_.addTo(text, [this](std::string_view line) {  // a set saved at its place stands there now
            int number = 0;
            return numberIn(line.substr(0, line.find('|')), number, 10) && number >= 1 && static_cast<std::size_t>(number) <= sets_.size() &&
                   sets_[static_cast<std::size_t>(number - 1)].model;
        });
        if (!file_.write(path, text)) return false;
        for (SavedSet& s : sets_) s.inFile = origins(s);
        return true;
    }
    bool learned(int place) const {  // whose pieces they are is known better than the file has it
        const SavedSet& s = sets_[static_cast<std::size_t>(place)];
        return s.model && origins(s) != s.inFile;
    }

private:
    static std::vector<uint64_t> origins(const SavedSet& s) {
        std::vector<uint64_t> from;
        for (const vinco::dresser::Piece& p : s.clothes) from.push_back(vinco::dresser::modelWith(p.goods));
        return from;
    }

    std::vector<SavedSet> sets_;
    keptlines::Refused refused_;  // lines of the file that readSet did not take
    KeptFile file_;
};
}  // namespace vhgear
