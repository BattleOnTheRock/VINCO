// An inventory with a small mod behind it, for the window alone: tools/inventory_preview.cpp draws it, tests/inventorytest.cpp plays with it. It keeps
// the things the way parts/inventory of Better Life does, without the game: moving joins, swaps or splits, and nothing is ever lost.
#pragma once
#include "../menu/bag_core.h"
#include "../menu/bag_food.h"

#include <map>

namespace vhbag::sample {

struct Kind { const char *id, *name, *tab, *type, *icon, *fits, *main, *about; int size, stack; const char* extra; };
inline const std::vector<Kind>& kinds() {
    static const std::vector<Kind> all = {
        {"pistol", "Klose K17", "guns", "Pistol", "pistol", "side", "Take in hand", "Light, quiet to carry, easy to hide.", SMALL, 1, "17"},
        {"smg", "Vom Feuer VF5", "guns", "Submachine gun", "smg", "side", "Take in hand", "Short enough for a backpack.", MEDIUM, 1, "30"},
        {"rifle", "Duke 556", "guns", "Assault rifle", "rifle", "long", "Take in hand", "Everybody sees it on your shoulder.", LONG, 1, "30"},
        {"shotgun", "Gorse 425", "guns", "Shotgun", "shotgun", "long", "Take in hand", "For close rooms.", LONG, 1, "5"},
        {"bat", "Baseball bat", "guns", "Melee weapon", "bat", "melee", "Take in hand", "Good for a game, too.", MEDIUM, 1, ""},
        {"knife", "Folding knife", "guns", "Melee weapon", "knife", "melee", "Take in hand", "Small, and an officer will ask.", SMALL, 1, ""},
        {"flare", "Flares", "tools", "Tool", "flare", "", "", "Burns for a minute, also in the rain.", SMALL, 5, ""},
        {"a9", "9 mm rounds", "guns", "Ammunition", "ammo", "", "", "For pistols and submachine guns.", SMALL, 120, ""},
        {"a556", "5.56 mm rounds", "guns", "Ammunition", "ammo", "", "", "For rifles.", SMALL, 120, ""},
        {"water", "Water", "food", "Drink", "water", "", "Drink", "Half a litre. Good against thirst.", SMALL, 6, ""},
        {"burger", "Cheeseburger", "food", "Food", "burger", "", "Eat", "Fills you up for half a day.", SMALL, 3, ""},
        {"bar", "Snack bar", "food", "Food", "bar", "", "Eat", "Better than nothing.", SMALL, 10, ""},
        {"gauze", "Bandage", "food", "Medicine", "bandage", "", "Use", "Stops the bleeding of one wound.", SMALL, 10, ""},
        {"pills", "Painkillers", "food", "Medicine", "pills", "", "Use", "Two at a time, not more.", SMALL, 10, ""},
        {"medkit", "First aid kit", "food", "Medicine", "medkit", "", "Use", "Bandages, a splint and scissors.", MEDIUM, 2, ""},
        {"torch", "Torch", "tools", "Tool", "torch", "", "Use", "The battery is good for one more night.", SMALL, 1, ""},
        {"kit", "Repair kit", "tools", "Tool", "wrench", "", "Use", "Gets a car back on the road.", MEDIUM, 2, ""},
        {"pick", "Lock picks", "tools", "Tool", "pick", "", "", "Officers do not like to see these.", SMALL, 5, ""},
        {"jacket", "Rain jacket", "clothes", "Clothes", "shirt", "", "Put on", "Keeps you dry and a little warm.", MEDIUM, 1, ""},
        {"suit", "Grey suit", "clothes", "Outfit", "shirt", "", "Put on", "Everything from the shoes to the tie.", MEDIUM, 1, "two"},
        {"watch", "Gold watch", "loot", "Valuable", "watch", "", "", "An engraving: For Raymond, 1998.", SMALL, 5, "hot"},
        {"phone", "Found phone", "loot", "Valuable", "phone", "", "", "Somebody keeps calling it.", SMALL, 5, "hot"},
        {"ring", "Diamond ring", "loot", "Valuable", "ring", "", "", "Bought, with a receipt.", SMALL, 5, ""},
        {"parcel", "Sealed parcel", "loot", "From a job", "parcel", "", "", "For Mrs. Alvarez. Do not shake it.", MEDIUM, 1, "story"},
        {"film", "Old film reel", "loot", "Find", "film", "", "", "For the collection.", SMALL, 3, ""},
    };
    return all;
}
inline const Kind& kind(const std::string& id) {
    for (const Kind& k : kinds()) if (id == k.id) return k;
    return kinds().front();
}
struct Own { std::string id, kind; int place, index, n, cond; };

class Mod {
public:
    std::vector<Own> own;
    bool today = false;  // the sections as the part Inventory has them since 2026-12-30, and a full bag
    bool ground = false, bare = false, longest = false;  // longest: every word as long as somebody might write it
    std::string hand = "k1", locked;
    int calls = 0;

    void normal() {
        own.clear();
        add(0, {{"gauze", 4}, {"water", 2}, {"bar", 5}, {"", 0}, {"a9", 84}, {"torch", 1, 62}, {"watch", 1}, {"pills", 6}, {"phone", 1}, {"pick", 3}});
        add(1, {{"smg", 1, 48}, {"medkit", 1}, {"jacket", 1, 90}, {"", 0}, {"a556", 90}, {"burger", 2, 70}, {"parcel", 1}, {"kit", 1}, {"ring", 1}});
        add(2, {{"pistol", 1, 91}, {"rifle", 1, 74}, {"", 0}, {"bat", 1, 30}, {"flare", 3}, {"gauze", 6}});
        add(3, {{"film", 1}, {"", 0}, {"water", 6}});
        for (Own& o : own) if (o.kind == "pistol") hand = o.id;
    }
    void full() {
        normal();
        add(0, {{"", 0}, {"", 0}, {"", 0}, {"water", 6}, {"", 0}, {"", 0}, {"", 0}, {"", 0}, {"", 0}, {"", 0}, {"film", 1}, {"knife", 1, 64}});
        add(1, {{"", 0}, {"", 0}, {"", 0}, {"pills", 10}, {"", 0}, {"", 0}, {"", 0}, {"", 0}, {"", 0}, {"film", 3}, {"water", 4}, {"bar", 10}, {"burger", 3, 95}, {"water", 6}});
    }
    int total(const std::string& k) const { int n = 0; for (const Own& o : own) if (o.kind == k) n += o.n; return n; }

    static void asToday(Page& p) {
        p.tabs = {{"every", "All", "", "", "", false}, {"guns", "Weapons", "", "", "", false, true}, {"food", "Food", "", "", "", false}, {"health", "Health", "", "", "", false}, {"tools", "Tools", "", "", "", false},
                  {"clothes", "Clothes", "", "", "", false}, {"loot", "Loot", "", "", "", false}, {"keys", "Key ring", "carkey", "No car keys yet", "", true}, {"papers", "Papers", "card", "", "", true}, {"all", "Pockets", "", "", "", false}};
        for (Thing& t : p.things) {
            if (t.type == "Medicine") t.tab = "health";
            const bool drink = t.type == "Drink";
            if (t.tab == "food") t.group = drink ? "Drinks" : "Food", t.rank = drink ? 2 : 1;
            if (t.tab == "guns") {
                const bool side = t.icon == "pistol", melee = t.fits == "melee", small = t.icon == "smg", ammo = t.icon == "ammo";
                t.group = ammo ? "Ammunition" : side ? "Handguns" : melee ? "Melee" : small ? "Submachine guns" : "Long guns", t.rank = side ? 1 : small ? 2 : melee ? 4 : ammo ? 6 : 3;
            }
        }
        int at = 12;
        for (const FoodSign& s : kFoodSigns) {
            Thing t;
            t.id = "f" + std::string(s.name), t.icon = std::string(s.name), t.name = "Sample " + t.icon, t.type = "Food and drinks", t.place = 1, t.index = at++, t.n = at % 4 + 1, t.stack = 20, t.main = "Eat";
            const bool smoke = s.name == "cigarettes" || s.name == "cigar" || s.name == "joint" || s.name == "vape", health = s.name == "syringe" || s.name == "stick";
            const int n = static_cast<int>(&s - kFoodSigns);
            if (n >= 46) {  // tools, valuables, finds and papers come after the food
                t.tab = "loot", t.type = t.group = "Things", t.rank = 3, t.main = "", p.things.push_back(std::move(t));
                continue;
            }
            t.tab = smoke || health ? "health" : "food", t.group = smoke ? "To smoke" : health ? "Medicine" : n < 17 ? "Drinks" : "Food", t.rank = smoke || (!health && n < 17) ? 2 : 1;
            p.things.push_back(std::move(t));
        }
    }
    Page page() const {
        Page p;
        p.title = "Inventory", p.sub = "Jason, on foot", p.cash = "$1,260", p.locked = locked;
        p.drop = "Drop {n}?", p.dropSub = "It stays on the ground for a while. After that it is gone.";
        p.tabs = {{"all", "All", "", "", "", false}, {"guns", "Weapons", "", "", "", false}, {"food", "Food", "", "", "", false}, {"keys", "Key ring", "carkey", "No car keys yet", "A car you buy or keep for good has its key here.", true},
                  {"papers", "Papers", "card", "", "", true}, {"clothes", "Clothes", "", "", "", false}, {"tools", "Tools", "", "", "", false}, {"loot", "Loot", "", "", "", false}};
        p.places = {{"pockets", "Pockets", 12, SMALL, false, false, {}, {}}, {"pack", "Backpack", 12, MEDIUM, false, false, {}, {}},
                    {"quick", "Quick places", 6, LONG, false, true, {"side", "long", "long", "melee", "", ""}, {"Sidearm", "Long gun", "Long gun", "Melee", "Anything small", "Anything small"}}};
        if (ground) p.places.push_back({"ground", "On the ground here", 12, LONG, true, false, {}, {}});
        if (bare) return p;
        for (const Own& o : own) {
            if (o.place == 3 && !ground) continue;
            const Kind& k = kind(o.kind);
            const std::string extra = k.extra;
            Thing t;
            t.id = o.id, t.join = k.stack > 1 ? k.id : "", t.name = k.name, t.type = k.type, t.about = k.about, t.tab = k.tab, t.icon = k.icon, t.fits = k.fits, t.main = k.main;
            t.place = o.place, t.index = o.index, t.n = o.n, t.stack = k.stack, t.size = k.size, t.cond = o.cond;
            t.hot = extra == "hot", t.story = extra == "story", t.room = extra == "two" ? 2 : 1, t.hand = o.id == hand;
            if (t.hand) t.main = "Put away";
            if (std::string(k.tab) == "guns" && !extra.empty()) {
                t.amount = extra, t.facts = {{"Calibre", o.kind == "rifle" ? "5.56 mm" : "9 mm"}, {"Fire mode", o.kind == "rifle" ? "Automatic" : "Semi-automatic"}, {"Permit", "valid, 41 days"}};
                t.stats = {{"Magazine", "", static_cast<float>(std::atoi(k.extra)), 40.f}, {"Condition", " %", static_cast<float>(o.cond), 100.f}};
            } else {
                t.facts = {{"Size", sizeWord(k.size)}, {"In one place", std::to_string(k.stack)}, {"Worth about", "$12"}};
                if (o.cond >= 0) t.stats = {{"Condition", " %", static_cast<float>(o.cond), 100.f}};
            }
            if (longest) t.name += " with a very long name that somebody gave it", t.about += " " + t.about + " " + t.about + " " + t.about, t.main = t.main.empty() ? "" : "Use it now and do not wait for anything else", t.acts = {{"show", "Show it to the person who is standing right in front of you", "", false}, {"give", "Hand it over", "Nobody is here", false}};
            p.things.push_back(std::move(t));
        }
        if (today) asToday(p);
        const auto row = [&](const char* tab, const char* id, const char* name, const char* icon, const char* sub, const char* right, int tone, const char* act) {
            Row r;
            r.tab = tab, r.id = id, r.name = name, r.icon = icon, r.sub = sub, r.right = right, r.tone = tone;
            if (*act) r.acts = {{"do", act, "", false}};
            r.facts = {{"From", "Bought", 0}};
            p.rows.push_back(std::move(r));
        };
        row("keys", "1", "Bravado Banshee", "carkey", "parked, Ocean Drive", "120 ft", 0, "Lead me there");
        row("keys", "2", "Vapid Stanier", "carkey", "parked at home", "1.2 mi", 0, "Lead me there");
        row("keys", "3", "Declasse Minivan Custom", "carkey", "towed, $180 to pay", "3.4 mi", vhnote::T_WARN, "Lead me there");
        row("keys", "4", "Home, Ocean Drive 12", "housekey", "home", "1.2 mi", 0, "Lead me there");
        row("papers", "1", "Driving licence", "card", "cars, motorcycles", "valid", 0, "Show it");
        row("papers", "2", "Gun permit", "card", "carry, class B", "41 days", 0, "Show it");
        row("papers", "3", "Receipt, diamond ring", "receipt", "Vice Jewels, day 34", "$2,600", 0, "");
        row("papers", "4", "Parking ticket", "receipt", "to pay within 3 days", "$40", vhnote::T_WARN, "");
        if (longest) for (int i = 5; i < 16; ++i) row("keys", std::to_string(i).c_str(), "A car whose name takes more than one line anywhere", "carkey", "parked somewhere far out in the country behind the lake", "1,234.5 mi", 0, "Lead me there");
        return p;
    }
    // What a mod answers. It decides by itself again: the window may show something that has changed since.
    Answer does(const Did& d) {
        ++calls;
        Own* const o = find(d.id);
        if (d.verb == "sort") {
            std::vector<Own*> mine;
            for (Own& x : own) if (x.place == 0 || x.place == 1) mine.push_back(&x);
            std::stable_sort(mine.begin(), mine.end(), [](const Own* a, const Own* b) { return std::pair(kind(a->kind).size, a->kind) < std::pair(kind(b->kind).size, b->kind); });
            if (mine.size() > 24) return {"There is no free place left", false};
            int at[2] = {0, 0};
            for (Own* const x : mine) { const int p = kind(x->kind).size == SMALL && at[0] < 12 ? 0 : 1; x->place = p, x->index = at[p]++; }
            return {"Sorted", true};
        }
        if (d.verb == "row") return {"The way is on your map", true};
        if (!o) return {"It is not there any more", false};
        const std::string name = kind(o->kind).name;
        if (d.verb == "main") {
            if (*kind(o->kind).fits) { hand = hand == o->id ? "" : o->id; return {"", true}; }
            if (--o->n < 1) erase(d.id);
            return {name, true};
        }
        if (d.verb == "drop") { erase(d.id); return {"Dropped: " + name, true}; }
        if (d.verb != "move") return {"", true};
        const Slot to = slot(d.to);
        if (!to.there() || d.n < 1 || d.n > o->n) return {"It cannot go there", false};
        Own* there = nullptr;
        for (Own& x : own) if (x.place == to.place && x.index == to.index) there = &x;
        if (there && there->kind == o->kind && kind(o->kind).stack > 1) {
            const int n = std::min(d.n, kind(o->kind).stack - there->n);
            if (n < 1) return {"There is no free place left", false};
            there->n += n, o->n -= n;
            if (o->n < 1) erase(d.id);
            return {};
        }
        if (there) { if (d.n < o->n) return {"There is no free place left", false}; std::swap(there->place, o->place), std::swap(there->index, o->index); return {}; }
        if (d.n < o->n) { o->n -= d.n; Own x = *o; x.id = "k" + std::to_string(++last_), x.n = d.n, x.place = to.place, x.index = to.index; own.push_back(x); return {}; }
        o->place = to.place, o->index = to.index;
        return {};
    }

private:
    struct Few { std::string kind; int n; int cond = -1; };
    void add(int place, const std::vector<Few>& what) {
        for (size_t i = 0; i < what.size(); ++i) if (what[i].n) own.push_back({"k" + std::to_string(++last_), what[i].kind, place, static_cast<int>(i), what[i].n, what[i].cond});
    }
    Slot slot(const std::string& to) const {
        const size_t c = to.find(':');
        const std::string p = to.substr(0, c);
        const int at = p == "pockets" ? 0 : p == "pack" ? 1 : p == "quick" ? 2 : p == "ground" && ground ? 3 : -1;
        return c == std::string::npos || at < 0 ? Slot{} : Slot{at, std::atoi(to.c_str() + c + 1) - 1};
    }
    Own* find(const std::string& id) { for (Own& o : own) if (o.id == id) return &o; return nullptr; }
    void erase(const std::string& id) { own.erase(std::remove_if(own.begin(), own.end(), [&](const Own& o) { return o.id == id; }), own.end()); }
    int last_ = 0;
};
}  // namespace vhbag::sample
