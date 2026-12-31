// The rows "Uniforms" of the page Look. The work is in menu/features/dresser: other pages ask that directly.
}  // namespace vhuni
}  // namespace
#include "../features/dresser.h"
#include "../features/salon.h"
#include "../features/street.h"
#include "../look_before.inc"
namespace {
namespace vhuni {
namespace clothes = vinco::dresser;

// ---- For the tests of the menu ------------------------------------------------------------------------------------------
struct Job {
    struct { operator int() const { return clothes::busy() ? 1 : 0; } } kind;  // something goes on or comes off
} g_job;
struct Kept {
    operator uint64_t() const {  // the model of the uniform you wear, 0: none
        const auto on = clothes::uniformOn();
        return on ? on->key : 0;
    }
} g_keptDonor;

bool begun(const vinco::Answer& a) {
    tellAnswer(a);
    return a.ok();
}
bool wearSet(const std::vector<clothes::Piece>& pieces, const std::string& name) { return begun(clothes::wearSet(pieces, name)); }
void ownLook() {
    if (!vhlook::take()) begun(clothes::ownLook());  // the look from before the last start of the game, when it is offered
}
void takeOffAll() { begun(clothes::takeOffOurs()); }

// ---- The rows ---------------------------------------------------------------------------------------------------------
int g_donor = 0, g_look = 0, g_group = 0, g_piece = 0, g_way = 0;  // places in the rows; g_way: 0 only the clothes, 1 the whole look
bool g_keep = false;
struct Chosen { uint64_t model = 0; int look = 0; std::string name; } g_chosen;  // the uniform the rows below it are about
unsigned g_version = 0;
int g_lastDonor = -1;
Ped g_rowsFor{};
ULONGLONG g_askLooks = 0;  // when the number of looks is asked for again: 0 while it is known
bool g_filled = false, g_unlock = false;  // the pieces are in their row; and they shall go into the wardrobe once they are read
std::vector<clothes::Ours> g_list;        // the pieces of the row "Uniform piece": of the chosen uniform, for your body

std::vector<std::string> donorNames() {
    std::vector<std::string> names;
    for (const auto& u : clothes::uniforms()) names.push_back(u.name);
    if (names.empty()) names.push_back("(not read yet)");
    return names;
}
std::vector<std::string> lookNames() {
    std::vector<std::string> names;
    const int n = g_chosen.model ? std::max(1, clothes::looks(g_chosen.model)) : 1;
    for (int i = 1; i <= n; ++i) names.push_back("Look " + std::to_string(i));
    return names;
}
void setRow(const char* label, int& place, std::vector<std::string> options) {
    MenuRow* const row = pageRow(WANTED_P, label);
    if (!row || options.empty()) return;
    place = std::clamp(place, 0, static_cast<int>(options.size()) - 1);
    row->oneOf.texts = std::move(options);
}
bool noneChosen() {
    if (g_chosen.model) return false;
    notify(clothes::ready() ? "Uniforms: the list of uniforms is not read yet - a moment" : "Uniforms: needs game build 1.0.2.1 (log)");
    return true;
}
const std::vector<clothes::Piece>* chosenPieces() { return g_chosen.model ? clothes::piecesOf(g_chosen.model, g_look) : nullptr; }
bool readChosen() {
    const vinco::Answer a = clothes::readPieces(g_chosen.model, g_look, g_chosen.name);
    return tellAnswer(a), a.ok();
}
void emptyPieces(const char* why) {
    g_filled = false, g_list.clear(), g_piece = 0;
    setRow("Uniform piece", g_piece, {why});
}
void fillPieces(const std::vector<clothes::Piece>& pieces) {
    static constexpr uint32_t kPlace[] = {0, clothes::kUpper, clothes::kLegs, clothes::kFeet, clothes::kHead, clothes::kGear};
    emptyPieces("(none for this body)");
    const uint32_t place = kPlace[std::clamp(g_group, 0, 5)];
    std::vector<std::string> names;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const clothes::Piece& p = pieces[i];
        if (place && !(p.cover & place)) continue;
        const std::string cat = clothes::title(p.category), name = clothes::nameOf(pieces, i);
        g_list.push_back({p.goods, p.variant, {g_chosen.model, 0}, name});
        names.push_back(name.rfind(cat, 0) == 0 ? name : cat + ": " + name);
    }
    g_filled = true;
    setRow("Uniform piece", g_piece, std::move(names));
}
void askLooks() {
    setRow("Look number", g_look, lookNames());
    g_askLooks = clothes::looks(g_chosen.model) ? 0 : GetTickCount64() + 2000;
}
void followRows() {  // another uniform or look in the rows: the pieces below are those of that one
    if (g_donor == g_lastDonor && g_look == g_chosen.look) return;
    const auto& all = clothes::uniforms();
    if (g_donor != g_lastDonor && g_donor >= 0 && g_donor < static_cast<int>(all.size())) {
        const auto& u = all[static_cast<std::size_t>(g_donor)];
        g_chosen = {u.key, 0, u.name}, g_lastDonor = g_donor;
        askLooks();
    }
    g_chosen.look = g_look;
    if (const auto* const pieces = chosenPieces()) fillPieces(*pieces);
    else emptyPieces("(open the group row first)");
}
void refreshPieces() {  // another part of the body, or the first look at the pieces of this uniform
    followRows();
    if (const auto* const pieces = chosenPieces()) return fillPieces(*pieces);
    if (!noneChosen()) readChosen();  // tickRows fills the row
}
void tickRows() {
    if (g_askLooks && GetTickCount64() >= g_askLooks) askLooks();
    if (const Ped p = me(); p != g_rowsFor && p.valid()) {  // the pieces are those for the body you had before
        g_rowsFor = p;
        emptyPieces("(open the group row first)");
        if (const auto* const pieces = chosenPieces()) fillPieces(*pieces);
    }
    if (g_version != clothes::version()) {
        g_version = clothes::version();
        const auto& all = clothes::uniforms();
        for (std::size_t i = 0; i < all.size(); ++i)  // the list grew: the chosen one stays chosen
            if (all[i].key == g_chosen.model) g_donor = g_lastDonor = static_cast<int>(i);
        setRow("Uniform look", g_donor, donorNames());
        if (const auto* const pieces = g_filled ? nullptr : chosenPieces()) fillPieces(*pieces);
    }
    followRows();
}
void wearChosenLook() {
    followRows();
    if (noneChosen()) return;
    begun(g_way ? clothes::wearLook(g_chosen.model, g_look, g_chosen.name) : clothes::wearClothes(g_chosen.model, g_look, g_chosen.name));
}
void wearChosenPiece() {
    followRows();
    if (noneChosen()) return;
    if (!g_filled) return void(readChosen());
    if (g_piece < 0 || g_piece >= static_cast<int>(g_list.size())) return notify("Uniforms: no pieces of this group for your body");
    begun(clothes::wearPiece(g_list[static_cast<std::size_t>(g_piece)]));
}
void toWardrobe() {  // those pieces that can be owned go through the wardrobe's own queue
    if (!g_wardrobeQueue.empty()) return notify("Wardrobe: still adding the last list - a moment");
    if (g_wardrobeCheck.pending) return notify("Wardrobe: the last item is still being checked - try again in a moment");
    followRows();
    if (noneChosen()) return;
    const auto* const pieces = chosenPieces();
    if (!pieces) return void(g_unlock = readChosen());
    if (!g_clothesLoaded) loadClothing();
    if (g_clothes.empty()) return notify("Wardrobe: " + clothesWhy());
    const std::vector<uint32_t> goods = clothes::forWardrobe(*pieces);
    std::vector<int> list;
    for (std::size_t i = 0; i < g_clothes.size(); ++i)
        if (std::find(goods.begin(), goods.end(), g_clothes[i].hash) != goods.end()) list.push_back(static_cast<int>(i));
    if (list.empty()) return notify("Wardrobe: none of the uniform pieces is in the game's list of clothes");
    notify("Wardrobe: adding up to " + std::to_string(list.size()) + " uniform pieces (yours only, not owned) - save afterwards to keep them");
    logLine(("VINCO: uniforms: " + std::to_string(list.size()) + " catalogue pieces queued for the wardrobe").c_str());
    g_wardrobeQueue = std::move(list), g_wardrobeQueueAt = 0;
    g_wardrobeAdded = g_wardrobeSkipped = g_wardrobeFailed = 0, g_wardrobeWaits = 0;
}
void tick() {
    clothes::tick(g_keep);
    vinco::salon::tick(g_keep);  // hair and tattoos: after the clothes, it waits for them
    vinco::street::tick();       // the clothes of passers-by: one look after the other, only while its page asks
    vhlook::tick();
    tickRows();
    if (g_unlock && !clothes::busy()) {
        g_unlock = false;
        if (chosenPieces()) toWardrobe();
    }
}
