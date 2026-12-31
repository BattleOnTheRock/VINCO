// What a profile of the mod library keeps of a mod, and puts back: its settings (vh.settings, by id) and the rows of its pages (by page and
// label, for mods that keep them in their own way). A row is put back as the player would do it: its function is called, and only when the
// value is another one. Keys stay with the player's hands, and what a row only starts is no setting. menu/mod_profiles.h has the file.
#include "inside.h"

#include <cmath>
#include <cstdlib>

namespace lh {
namespace {

bool keepsValue(const Item& it) {
    return !it.apart && it.part.empty() && !it.noProfile && (it.kind == Item::TOGGLE || it.kind == Item::CHOICE || it.kind == Item::SLIDER);
}
std::string valueOf(const Item& it) {
    if (it.kind == Item::TOGGLE) return it.on && *it.on ? "on" : "off";
    if (it.kind == Item::CHOICE) return it.value && static_cast<size_t>(*it.value) < it.options.size() ? it.options[static_cast<size_t>(*it.value)] : std::string();
    char number[40];
    snprintf(number, sizeof number, "%.10g", it.number());
    return number;
}
// Puts the value on the row, as a click does. False: the row has no such value, or has it already.
bool putValue(Item& it, const std::string& value) {
    if (valueOf(it) == value) return false;
    if (it.kind == Item::TOGGLE) return it.on && (value == "on" || value == "off") && (*it.on = value == "on", true);
    if (!it.value) return false;
    if (it.kind == Item::CHOICE) {
        const auto option = std::find(it.options.begin(), it.options.end(), value);
        return option != it.options.end() && (*it.value = static_cast<int>(option - it.options.begin()), true);
    }
    char* end = nullptr;
    const double number = std::strtod(value.c_str(), &end), place = std::round((number - it.low) / it.step);
    if (value.empty() || *end || !(place >= 0) || place >= static_cast<double>(it.options.size()) || static_cast<int>(place) == *it.value) return false;
    return *it.value = static_cast<int>(place), true;
}
std::string numbered(const std::string& name, int number) { return number > 1 ? name + " (" + std::to_string(number) + ")" : name; }
// The rows of a mod that keep a value, with their names. Two rows of the same label on a page: the second one is called "label (2)". Two pages
// of the same heading with such a row: the second page is called "heading (2)" for it, and all other rows keep the names of older profiles.
template <typename Each> void eachRow(Mod& mod, Each&& each) {
    std::map<std::pair<std::string, std::string>, int> pages;
    for (size_t p = 0; p < mod.pages.size(); ++p) {
        std::map<std::string, int> seen;
        for (size_t i = 0; p < mod.pages.size() && i < mod.pages[p].rows.size(); ++i) {
            Item& it = mod.pages[p].rows[i];
            if (!keepsValue(it)) continue;
            const std::string label = numbered(it.label, ++seen[it.label]), &heading = mod.pages[p].heading;
            if (each(p, i, numbered(heading, ++pages[{heading, label}]), label, it)) return;
        }
    }
}

}  // namespace

std::vector<RowValue> Host::rowValues(size_t number) {
    std::vector<RowValue> out;
    if (number >= in_->mods.size() || !runs(*in_->mods[number])) return out;
    eachRow(*in_->mods[number], [&out](size_t, size_t, const std::string& page, const std::string& label, const Item& it) { return out.push_back({page, label, valueOf(it)}), false; });
    return out;
}

int Host::setRows(size_t number, const std::vector<RowValue>& given) {
    // A profile from before 2026-12-25 names both pages of one heading alike, in the order of the pages. When there is no second one any more,
    // what is left over is not missing.
    std::vector<RowValue> values = given;
    std::vector<bool> done(values.size(), false), again(values.size(), false);
    std::map<std::pair<std::string, std::string>, int> named;
    for (size_t v = 0; v < values.size(); ++v)
        if (const int nth = ++named[{values[v].page, values[v].label}]; nth > 1) values[v].page = numbered(values[v].page, nth), again[v] = true;
    hosted(*this, [&] {
        // A row may build pages, switch a part on or hide others: after each one everything is looked up again. What is not there yet
        // may come with a later row, so the list is gone through until nothing new happens.
        for (bool more = true; more;) {
            more = false;
            for (size_t v = 0; v < values.size(); ++v) {
                if (done[v] || number >= in_->mods.size() || !runs(*in_->mods[number])) continue;
                size_t atPage = 0, atRow = 0;
                bool there = false, changed = false;
                eachRow(*in_->mods[number], [&](size_t p, size_t i, const std::string& page, const std::string& label, Item& it) {
                    if (page != values[v].page || label != values[v].label) return false;
                    there = true, changed = putValue(it, values[v].value);
                    return atPage = p, atRow = i, true;
                });
                if (!there) continue;
                done[v] = more = true;
                if (changed) select(in_->generation, number, atPage, atRow);
            }
        }
        in_->wishes.rebuild = true;
    });
    int missing = 0;
    for (size_t v = 0; v < values.size(); ++v) missing += !done[v] && !again[v];
    return missing;
}

std::string Host::settings(size_t number) {
    if (number >= in_->mods.size()) return {};
    const Mod& mod = *in_->mods[number];
    if (mod.state && mod.state->settings.read) return mod.state->settings.text;
    std::string text;
    return readWhole(mod.dir + L"\\settings.json", &text) == Reading::done ? text : std::string();
}

bool Host::setSettings(size_t number, const std::string& json) {
    bool good = false;
    hosted(*this, [&] {
        if (number >= in_->mods.size()) return;
        Mod& mod = *in_->mods[number];
        if (!runs(mod)) return void(good = writeWhole(mod.dir + L"\\settings.json", json));
        const Kept apply = mod.state->settings.apply;
        std::string text = json;
        good = apply && enter(*mod.state, apply, 0, [](lua_State* L, void* with) { giveValue(L, *static_cast<const std::string*>(with)); }, nullptr, &text);
    });
    return good;
}

}  // namespace lh
