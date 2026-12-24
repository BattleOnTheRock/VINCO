// The shelf's tabs, and under which one each kind of place stands. menu/slot_tabs.h sorts a place of no known kind by its name.
enum Tab { T_MUZZLE, T_BARREL, T_SIGHTS, T_OPTIC, T_LIGHT, T_RAIL, T_HANDGUARD, T_UNDER, T_MAG, T_GRIP, T_STOCK, T_MORE, T_FINISH, T_VERSION, kTabs };
constexpr const char* kTabName[kTabs] = {"Muzzle", "Barrel", "Sights", "Optic", "Light & laser", "Rail plate", "Handguard", "Underbarrel", "Magazine", "Grip", "Stock", "More", "Finish", "Versions"};
struct Kind { Tab tab; const char* name; };
constexpr Kind kKind[] = {  // one for each vinco::goods::Kind, with its title
    {T_MAG, "Magazine"},           {T_BARREL, "Barrel"},          {T_MUZZLE, "Muzzle"},           {T_OPTIC, "Optic"},           {T_SIGHTS, "Iron sights"},
    {T_LIGHT, "Light / laser"},    {T_UNDER, "Foregrip"},         {T_STOCK, "Stock"},             {T_GRIP, "Pistol grip"},      {T_MORE, "Trigger"},
    {T_MORE, "More"},              {T_FINISH, "Frame coating"},   {T_FINISH, "Frame colour"},     {T_FINISH, "Parts coating"},  {T_FINISH, "Parts colour"},
    {T_FINISH, "Metal coating"},   {T_FINISH, "Metal colour"},    {T_FINISH, "Details coating"},  {T_FINISH, "Details colour"}, {T_FINISH, "Polymer coating"},
    {T_FINISH, "Polymer colour"},  {T_FINISH, "Polymer 2 coating"}, {T_FINISH, "Polymer 2 colour"}, {T_FINISH, "Wood stain"},     {T_FINISH, "Pattern"},
    {T_FINISH, "Pattern A"},       {T_FINISH, "Pattern B"},       {T_FINISH, "Weapon finish"},
};
static_assert(std::size(kKind) == static_cast<size_t>(vinco::goods::kKindCount), "one line for each kind of the list");
static_assert([] {
    for (size_t i = 0; i < std::size(kKind); ++i)
        if (std::string_view(kKind[i].name) != vinco::goods::kKinds[i].title || (kKind[i].tab == T_FINISH) != vinco::goods::isFinish(static_cast<vinco::goods::Kind>(i))) return false;
    return true;
}(), "the same names in the same order, finishes under their tab");
