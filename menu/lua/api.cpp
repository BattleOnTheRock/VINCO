// The table of functions a mod sees as vh and vinco, their permissions, and what stands in for one that may not be used (SPEC 1.11, 5.3).
#include "inside.h"
#include "../luanatives.h"

#include <cstring>

namespace lh {
namespace {

// One that its group lets through or not, looked at in every call: the player may change his mind while the mod runs. It is always there,
// so that vh.has finds it. What the manifest never asked for is a mistake of the author (0.8.5); what the player said no to is none: such an
// error ends the call, and the mod only when it cannot do without (gate.cpp).
int refuseGroup(lua_State* L, Mod& mod, const char* name, const char* group) {
    for (const Permission& p : permissions())  // whoever asked for the larger one hears of that
        if (p.within && !strcmp(p.name, group) && vhmods::holds(mod.wants, p.within)) group = p.within;
    if (mod.permsDeclared && !(permissionBits(mod.perms) & permissionBit(group)))
        return refuse(L, "vh.%s needs \"permissions = %s\" in this mod's manifest.ini", name, group);
    if (!vhmods::holds(mod.wants, group)) mod.wants.push_back(group), mod.open.push_back(group), mod.fresh = true;  // its files did not show it
    stateOf(L).refusal = std::string("vh.") + name + ": the player has not allowed this mod \"" + group + "\"";
    return refuse(L, "the player has not allowed this mod \"%s\"", group);  // "vh.name: " comes in front of it
}
// Of the game's own functions a mod may have a part only: look, police, world.
const char* smallGroup(lua_State* L) {
    if (lua_type(L, 1) != LUA_TSTRING) return nullptr;
    // A place in memory handed to the game is written to, whatever the name of the function says: that needs the whole permission.
    if (const NativeRow* const row = nativeNamed(lua_tostring(L, 1)); row && strchr(row->kinds + 1, 'a')) return nullptr;
    switch (vhmods::nativeSort(lua_tostring(L, 1))) {
        case vhmods::NativeSort::look: return "look";
        case vhmods::NativeSort::police: return "police";
        case vhmods::NativeSort::world: return "world";
        default: return nullptr;
    }
}
int gated(lua_State* L) {  // upvalues: the entry, the bit of its group
    const ApiEntry& entry = *static_cast<const ApiEntry*>(lua_touserdata(L, lua_upvalueindex(1)));
    const uint32_t bit = static_cast<uint32_t>(lua_tointeger(L, lua_upvalueindex(2)));
    Mod& mod = modIn(L);
    const bool native = !strcmp(entry.name, "native");
    if (mod.allowed & bit) {
        mod.used |= bit;
    } else {
        const char* const small = native ? smallGroup(L) : givesBack(entry.name) ? "natives" : nullptr;
        const uint32_t part = small ? permissionBit(small) : 0;
        if (!(mod.allowed & part)) return refuseGroup(L, mod, entry.name, small && vhmods::holds(mod.wants, small) ? small : entry.group);
        mod.used |= part;
    }
    if (native && mod.outside && mod.usedNatives.size() < 200 && lua_type(L, 1) == LUA_TSTRING) mod.usedNatives.insert(lua_tostring(L, 1));
    return entry.run(L);
}

// The function of an entry goes under its name into the table at `into`; a dot makes a table inside.
void bind(lua_State* L, const ApiEntry& entry, int into) {
    const char* name = entry.name;
    const char* dot = strchr(name, '.');
    if (dot) {
        lua_pushlstring(L, name, static_cast<size_t>(dot - name));
        if (lua_rawget(L, into) != LUA_TTABLE) {
            lua_pop(L, 1), lua_newtable(L);
            lua_pushlstring(L, name, static_cast<size_t>(dot - name)), lua_pushvalue(L, -2), lua_rawset(L, into);
        }
        into = lua_gettop(L), name = dot + 1;
    }
    lua_pushstring(L, name);
    lua_pushlightuserdata(L, const_cast<ApiEntry*>(&entry));  // so an error can name the function whatever way it was called
    if (entry.group) lua_pushinteger(L, permissionBit(entry.group));
    lua_pushcclosure(L, entry.group ? gated : entry.run, entry.group ? 2 : 1);
    lua_rawset(L, into);
    if (dot) lua_pop(L, 1);
}

}  // namespace

const char* groupMissing(const Mod& mod, const char* name) {
    if (mod.permsDeclared && strcmp(name, "native"))
        for (const ApiChapter& chapter : apiChapters())
            for (size_t i = 0; i < chapter.count; ++i) {
                const ApiEntry& entry = chapter.first[i];
                if (entry.group && !strcmp(entry.name, name))
                    return permissionBits(mod.perms) & (permissionBit(entry.group) | (givesBack(name) ? permissionBit("natives") : 0)) ? nullptr : entry.group;
            }
    return nullptr;
}

const std::vector<ApiChapter>& apiChapters() {
    static const std::vector<ApiChapter> all = {basicsApi(), nativesApi(), pagesApi(), settingsApi(), storeApi(), panelsApi(), screensApi(), worldApi(), goodsApi(), carriedApi(), mapApi(), drawApi()};
    return all;
}

// The texts are shown by the mod library and translated by the language files: keep them word for word. The place in this list is the bit of
// a group: new ones go to the end. look, police and world are parts of natives, bag is a part of cash: whoever has the larger one has them.
const std::vector<Permission>& permissions() {
    static const std::vector<Permission> list = [] {
        std::vector<Permission> all = {
            {"natives", "calls any game function (vh.native)", {}, nullptr},
            {"spawn", "spawns vehicles, people, objects and weapons, changes vehicle parts", {}, nullptr},
            {"cash", "moves money (wallet and bank account) and things in the player's bag", {}, nullptr},
            {"files", "reads and writes files in its own folder (vh.store always works)", {}, nullptr},
            {"menu", "switches and runs rows of the menu and sets the look of the widgets (vh.row, vh.widget_look; never risky or confirmed rows)", {}, nullptr},
            {"look", "looks at the game and changes nothing: where you are, what you drive, who is near", {}, "natives"},
            {"police", "changes your wanted level and what the police do", {}, "natives"},
            {"world", "changes the time of day and the weather", {}, "natives"},
            {"bag", "puts things into the player's bag or takes them out, no money", {}, "cash"},
        };
        for (Permission& p : all) {
            for (const ApiChapter& chapter : apiChapters())
                for (size_t i = 0; i < chapter.count; ++i)
                    if (chapter.first[i].group && !strcmp(chapter.first[i].group, p.name)) p.functions.push_back(chapter.first[i].name);
            p.functions.push_back(nullptr);
        }
        return all;
    }();
    return list;
}

uint32_t permissionBit(const char* name) {
    const std::vector<Permission>& all = permissions();
    for (size_t i = 0; i < all.size(); ++i)
        if (!strcmp(all[i].name, name)) return 1u << i;
    return 0;
}
uint32_t permissionBits(const vhmods::Groups& groups) {
    uint32_t bits = 0;
    for (const Permission& p : permissions())
        if (vhmods::holds(groups, p.name) || (p.within && vhmods::holds(groups, p.within))) bits |= permissionBit(p.name);
    return bits;
}

void bindOne(lua_State* L, const ApiEntry& entry, int into) { bind(L, entry, into); }
int laterOn(lua_State* L) { return refuse(L, "not there yet"); }

void bindApi(lua_State* L, ModState& m) {
    const Mod& mod = m.mod;
    lua_settop(L, 0);
    lua_newtable(L);  // 1: vh
    lua_newtable(L);  // 2: what a page can do
    for (const ApiChapter& chapter : apiChapters())
        for (size_t i = 0; i < chapter.count; ++i) {
            const ApiEntry& entry = chapter.first[i];
            if (!entry.run) continue;  // page:key, page:settings, settings and bundle are bound below
            const bool ofPage = !strncmp(entry.name, "page:", 5);
            if (!ofPage) {
                bind(L, entry, 1);
                continue;
            }
            lua_pushstring(L, entry.name + 5);
            lua_pushlightuserdata(L, const_cast<ApiEntry*>(&entry));
            lua_pushcclosure(L, entry.run, 1);
            lua_rawset(L, 2);
        }
    lua_createtable(L, 0, 4);  // vh.mod: what is written into it changes nothing for the host
    const std::string* const texts[] = {&mod.folder, &mod.name, &mod.version, &mod.author};
    static const char* const names[] = {"folder", "name", "version", "author"};
    for (int i = 0; i < 4; ++i) lua_pushlstring(L, texts[i]->data(), texts[i]->size()), lua_setfield(L, -2, names[i]);
    lua_setfield(L, 1, "mod");
    for (const char* name : {"vh", "vinco"}) lua_pushvalue(L, 1), lua_setglobal(L, name);  // two names for one table
    lua_getfield(L, 1, "log"), lua_setglobal(L, "print");
    bindPages(L);
    bindSettings(L);
}

}  // namespace lh
