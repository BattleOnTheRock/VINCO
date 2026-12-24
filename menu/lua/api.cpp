// The table of functions a mod sees as vh and vinco, their permissions, and what stands in for one that may not be used (SPEC 1.11, 5.3).
#include "inside.h"

#include <cstring>

namespace lh {
namespace {

// VINCO 0.8.5: a function the manifest did not ask for. It is there, so that vh.has finds it, and says what to add.
int notAllowed(lua_State* L) {
    const ApiEntry* entry = static_cast<const ApiEntry*>(lua_touserdata(L, lua_upvalueindex(1)));
    return refuse(L, "vh.%s needs \"permissions = %s\" in this mod's manifest.ini", entry->name, entry->group);
}

// The function of an entry goes under its name into the table at `into`; a dot makes a table inside.
void bind(lua_State* L, const Mod& mod, const ApiEntry& entry, int into) {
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
    const bool allowed = !entry.group || !mod.permsDeclared || std::find(mod.perms.begin(), mod.perms.end(), entry.group) != mod.perms.end();
    lua_pushstring(L, name);
    lua_pushlightuserdata(L, const_cast<ApiEntry*>(&entry));  // so an error can name the function whatever way it was called
    lua_pushcclosure(L, allowed ? entry.run : notAllowed, 1);
    lua_rawset(L, into);
    if (dot) lua_pop(L, 1);
}

}  // namespace

const std::vector<ApiChapter>& apiChapters() {
    static const std::vector<ApiChapter> all = {basicsApi(), nativesApi(), pagesApi(), storeApi(), panelsApi(), worldApi(), goodsApi(), mapApi(), drawApi()};
    return all;
}

// The five texts are shown by the mod library and translated by the language files: keep them word for word.
const std::vector<Permission>& permissions() {
    static const std::vector<Permission> list = [] {
        std::vector<Permission> all = {
            {"natives", "calls any game function (vh.native)", {}},
            {"spawn", "spawns vehicles, people, objects and weapons, changes vehicle parts", {}},
            {"cash", "moves money (wallet and bank account) and things in the player's bag", {}},
            {"files", "reads and writes files in its own folder (vh.store always works)", {}},
            {"menu", "switches and runs rows of the menu and sets the look of the widgets (vh.row, vh.widget_look; never risky or confirmed rows)", {}},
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

int laterOn(lua_State* L) { return refuse(L, "not there yet"); }

void bindApi(lua_State* L, ModState& m) {
    const Mod& mod = m.mod;
    lua_settop(L, 0);
    lua_newtable(L);  // 1: vh
    lua_newtable(L);  // 2: what a page can do
    for (const ApiChapter& chapter : apiChapters())
        for (size_t i = 0; i < chapter.count; ++i) {
            const ApiEntry& entry = chapter.first[i];
            if (!entry.run) continue;  // page:key and page:settings are bound by bindPages
            const bool ofPage = !strncmp(entry.name, "page:", 5);
            if (!ofPage) {
                bind(L, mod, entry, 1);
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
}

}  // namespace lh
