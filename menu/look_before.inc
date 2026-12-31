// The look from before the menu's clothes, in a file while they are on you (look_before.h says why). Included by forward/K5.uniforms.inc.
// One look a second, and the file is written only when what stands in it changes. Nothing is put on by itself: the offer is a sentence on
// the screen, and BACK TO OWN LOOK in the wardrobe or "Back to your own look" on the page Look takes it.
#include "look_before.h"
namespace {
namespace vhlook {
namespace dresser = vinco::dresser;
namespace salon = vinco::salon;
struct State {
    bool looked = false, onDisk = false, offered = false;
    lookbefore::Kept file;  // from the last session, until it is decided
    std::string written;
    ULONGLONG next = 0, tidySince = 0;
} g;
std::filesystem::path file() { return menuFile(L"VINCO_LookBefore.ini"); }
void away() {
    filecore::forget(file());
    std::error_code ec;
    std::filesystem::remove(file(), ec);
    g.onDisk = static_cast<bool>(ec), g.written.clear(), g.file = {}, g.offered = false;
}
uint64_t yourModel() { return static_cast<uint64_t>(ENTITY::GET_ENTITY_MODEL(me())); }
bool somethingOn() { return dresser::uniformOn() || !dresser::ours().empty() || salon::changed(); }
void keep() {  // something of the menu is on: your own look, and what is on instead of it
    const uint64_t model = yourModel();
    const auto* const own = dresser::ownClothes(model);
    const auto all = dresser::worn(me());
    if (!all || (!own && !salon::changed())) return;  // a whole look before anything could be noted: there is nothing to keep
    lookbefore::Kept kept;
    kept.model = model;
    const lookbefore::Pieces now = dresser::clothesOf(*all);
    kept.own.clothes = lookbefore::toKeep(own ? *own : now);
    for (vhgear::Piece& p : kept.own.clothes) p.from = dresser::modelWith(p.item);
    for (const auto& p : lookbefore::toKeep(now))
        if (std::none_of(kept.own.clothes.begin(), kept.own.clothes.end(), [&](const auto& o) { return o.item == p.item; })) kept.ours.clothes.push_back(p);
    if (salon::changed()) {
        kept.own.looks = lookbefore::toKeep(salon::own());
        if (const auto hair = salon::now()) kept.ours.looks = lookbefore::toKeep(salon::without(*hair, salon::own()));
    }
    std::string text = lookbefore::textOf(kept);
    if (text == g.written) return;
    if (filecore::writeSoon(file(), text)) g.written = std::move(text), g.onDisk = true, g.offered = false, g.file = {};
}
void compare() {  // the file of the last session, once the game shows you dressed
    if (g.file.model != yourModel()) return;  // of the other one: it waits for them
    const auto all = dresser::worn(me());
    if (!all || all->empty()) return;
    if (!lookbefore::worthOffering(g.file, *all)) return logLine("VINCO: the look from before: the game shows your own look, the file goes"), away();
    g.offered = true;
    logLine("VINCO: the look from before: something of the menu is still on you, your own look is offered");
    notify("Wardrobe: something you tried on last time is still on you. BACK TO OWN LOOK gives you the look from before, as long as you try on nothing else");
}
void tick() {
    const ULONGLONG t = GetTickCount64();
    if (t < g.next) return;
    g.next = t + 1000;
    if (!g.looked) {
        std::string text;
        const auto how = filecore::readWhole(file(), text, 64 * 1024);
        if (how == filecore::Read::held) return;
        g.looked = true;
        if (how == filecore::Read::done && !lookbefore::read(text, g.file)) away();
        g.onDisk = g.file.model != 0;
    }
    const auto what = lookbefore::todo({!me().valid() || host::away() != host::Away::no, !host::playing(), dresser::busy() || salon::busy(), somethingOn(), g.file.model != 0, g.onDisk});
    if (what != lookbefore::Do::tidy) g.tidySince = 0;
    if (what == lookbefore::Do::keep) return keep();
    if (what == lookbefore::Do::compare) return void(g.offered || (compare(), true));
    if (what != lookbefore::Do::tidy) return;
    if (!g.tidySince) g.tidySince = t;
    if (t - g.tidySince > 4000) away();  // your own look is back, and stayed
}
bool offered() { return g.offered && g.file.model == yourModel(); }
bool take() {  // false: there is no offer
    if (!offered()) return false;
    const lookbefore::Kept kept = g.file;
    for (const auto& p : kept.own.clothes) dresser::noteModelWith(p.item, p.from);
    dresser::rememberOwn(kept.model, lookbefore::fromKept(kept.own.clothes));
    const auto a = dresser::ownLook();
    tellAnswer(a);
    if (!a.ok()) return true;  // the offer stays
    if (!kept.own.looks.empty()) salon::giveBack(kept.model, lookbefore::fromKept(kept.own.looks));
    g.offered = false, g.file = {};  // the file goes when nothing of the menu is on any more
    return true;
}
}  // namespace vhlook
}  // namespace
