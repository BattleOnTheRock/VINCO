// The life of the mods, one tick of them, and what the menu asks of them (SPEC 2).
#include "inside.h"
#include "foreign_scripts.h"

#include "../mod_meters.h"

#include <cmath>
#include <utility>
#include <windows.h>

namespace lh {

Mod::Mod() = default;
Mod::~Mod() = default;

namespace {

constexpr size_t kNone = SIZE_MAX;
constexpr uint64_t kPatience = 100;   // ms that all held files of one load may take together, those of the mods it ends included
constexpr uint64_t kTellHeld = 5000;  // ms until the player hears of one

// For the log only: a mod's last lines, which the script manager shows, are its own and its errors.
void say(Host::Inside& in, const Mod& mod, const std::string& text) { in.game.log("Lua mod " + mod.folder + text); }
size_t numberOf(const Host::Inside& in, const std::string& folder) {
    for (size_t i = 0; i < in.mods.size(); ++i)
        if (in.mods[i]->folder == folder) return i;
    return kNone;
}

// ---- the end ------------------------------------------------------------------------------------------------------------------
// The only place that closes a Lua state. Its ModState has to live meanwhile: closing runs the clean-up functions of the mod's own
// tables (__gc), and they may still write to the log.
void closeLua(Mod& mod) {
    if (!mod.state) return;
    ModState& m = *mod.state;
    mod.on = false;
    freshSteps(m);
    m.lua.reset();
    mod.state.reset();
}
void end(Mod& mod, const char* why) {  // the ordinary end (SPEC 2.8); why: what its vh.on_stop is told
    if (!mod.state) return;
    if (mod.on) endMod(*mod.state, false, why);
    else if (storeWaits(mod.state->store)) storeWrite(*mod.state, true);
    closeLua(mod);
}
// The last stores from this one on that a held file kept from the disk: a virus scanner lets go in a moment. What is still held then
// goes on waiting in the list. Only waiting and tries in vain cost patience, not the writing of what is free again.
void waitForLeft(Host::Inside& in, size_t first, uint64_t* patience) {
    while (first < in.left.size() && *patience) {
        uint64_t from = steadyMs();
        Sleep(10);
        const uint64_t slept = std::max<uint64_t>(1, steadyMs() - from);
        uint64_t inVain = 0;  // apart from the sleep: that one may take long on a busy computer, and a try comes after it all the same
        for (size_t i = first; i < in.left.size() && inVain < *patience;) {
            from = steadyMs();
            if (writeLeft(in.left[i])) in.left.erase(in.left.begin() + static_cast<std::ptrdiff_t>(i));
            else ++i, inVain += steadyMs() - from;
        }
        *patience -= std::min(*patience, slept + inVain);
    }
}
auto leftOf(Host::Inside& in, const Mod& mod) {
    return std::find_if(in.left.begin(), in.left.end(), [&mod](const Host::Inside::Left& l) { return l.dir == mod.dir; });
}

bool waitsForFile(const Host::Inside& in, const Mod& mod) {
    return std::any_of(in.waiting.begin(), in.waiting.end(), [&mod](const Host::Inside::Waiting& w) { return w.folder == mod.folder; });
}

// ---- the start ----------------------------------------------------------------------------------------------------------------
std::unique_ptr<Mod> listed(const std::string& folder, const std::wstring& dir) {
    auto mod = std::make_unique<Mod>();
    mod->folder = mod->name = folder;
    mod->dir = dir;
    return mod;
}

struct Files { std::string code, store; bool storeTooBig = false; };
enum class Next { start, no, wait };  // no: it stays off, with a reason in Mod::error or by the player's choice

Reading readPatiently(const std::wstring& path, std::string* text, uint64_t* patience) {
    for (;;) {
        const Reading got = readWhole(path, text);
        if (got != Reading::held || !*patience) return got;
        const uint64_t from = steadyMs();
        Sleep(10);
        *patience -= std::min(*patience, std::max<uint64_t>(1, steadyMs() - from));
    }
}

void takePermissions(Mod& mod, const std::string& words, std::vector<std::string>* notes) {
    mod.permsDeclared = true;
    for (const std::string& word : vhmods::splitList(words)) {
        const auto& all = permissions();
        const bool known = std::any_of(all.begin(), all.end(), [&word](const Permission& p) { return word == p.name; });
        if (known) mod.perms.push_back(word);
        else if (word != "none") notes->push_back(": its manifest.ini asks for the permission \"" + word + "\", which there is not");
    }
}
// The version a mod is made for: "" when this VINCO is new enough. Old names on purpose: mods made for 0.x ask with the old key.
std::string tooOld(Game& game, Mod& mod, const std::map<std::string, std::string>& manifest) {
    const bool ours = manifest.count("min_vinco") != 0;
    const auto wants = manifest.find(ours ? "min_vinco" : "min_vicehook");
    if (wants == manifest.end()) return {};
    mod.minVersion = (ours ? "VINCO " : "ViceHook ") + wants->second;
    uint32_t version = 0;
    if (!vhmods::parseVersion(wants->second, &version)) return wants->first + " in its manifest.ini is not a version like 1.0.0: \"" + wants->second + "\"";
    const uint32_t here = ours ? game.vincoVersion() : game.apiLevel();
    if (version <= here || (!ours && foreign::byItsNames(mod, version))) return {};
    if (ours) return "needs VINCO " + wants->second + " or newer (this is " + vhmods::versionText(here) + ")";
    return "was made for ViceHook " + wants->second + ", VINCO offers its functions up to " + vhmods::versionText(here);
}

// ---- what the mods want of each other (menu/mod_order.h) ----
// MOD stands in for the one with this number: it may be a fresh one that is not in the list yet.
vhmods::Hindrance inTheWay(const Host::Inside& in, size_t number, const Mod& mod) {
    std::vector<vhmods::Links> links;
    std::vector<vhmods::Standing> all;
    links.reserve(in.mods.size());
    const auto at = [&](size_t i) -> const Mod& { return i == number ? mod : *in.mods[i]; };
    for (size_t i = 0; i < in.mods.size(); ++i) links.push_back(at(i).links);
    std::vector<bool> circle;
    vhmods::loadOrder(links, &circle);
    for (size_t i = 0; i < in.mods.size(); ++i) all.push_back({&links[i], at(i).folder, at(i).name, at(i).version, !at(i).switchedOff, at(i).on, circle[i]});
    return vhmods::hindranceOf(number, all);
}
// What its manifest says about itself, for the others as well.
void introduce(Host::Inside& in, Mod& mod, const std::string& text) {
    const auto manifest = vhmods::parseManifest(text);
    const auto value = [&manifest](const char* key) {
        const auto it = manifest.find(key);
        return it == manifest.end() ? std::string() : it->second;
    };
    if (const std::string title = value("name"); !title.empty()) mod.name = title;
    mod.version = value("version"), mod.author = value("author");
    mod.links = vhmods::linksOf(manifest, mod.folder);
    mod.offByDefault = value("default") == "off";
    const auto choice = in.choices.find(mod.folder);
    mod.switchedOff = choice == in.choices.end() ? mod.offByDefault : !choice->second;
}

// ---- what a mod may do (menu/mod_grants.h) ----
// The groups in our order that the files of a mod without a permissions line name, and the sum of all its files.
vhmods::Groups groupsNamed(const std::vector<std::string>& texts) {
    vhmods::Groups out;
    for (const Permission& p : permissions())
        if (!p.within && std::any_of(p.functions.begin(), p.functions.end(), [&texts](const char* name) {
                return name && !givesBack(name) && std::any_of(texts.begin(), texts.end(), [name](const std::string& text) { return vhmods::usesName(text, name); });
            }))
            out.push_back(p.name);
    // a function of a small group asks for the large one: the file does not say which natives it calls
    for (const Permission& p : permissions())
        if (p.within && !vhmods::holds(out, p.within) && std::any_of(p.functions.begin(), p.functions.end(), [&texts](const char* name) {
                return name && std::any_of(texts.begin(), texts.end(), [name](const std::string& text) { return vhmods::usesName(text, name); });
            }))
            out.push_back(p.name);
    return out;
}
void mayDo(Host::Inside& in, Mod& mod, const std::string& reasons) {
    mod.allowed = mod.permsDeclared ? permissionBits(mod.perms) : ~0u;
    mod.wants = mod.perms;
    mod.outside = in.asks && !vhmods::ownModAsBuilt(mod.dir, mod.folder, mod.author);
    if (!mod.outside) return;
    mod.reasons = vhmods::parseReasons(reasons);
    std::vector<std::string> texts;
    const bool alone = foreign::single(mod.dir);
    for (const std::wstring& path : codeFiles(mod.dir)) {  // of a single file too: what it brings in out of scripts\lib counts
        std::string text;
        if (readWhole(alone && path == L"main.lua" ? foreign::mainFile(mod.dir) : mod.dir + L"\\" + path, &text) != Reading::done) continue;
        mod.content = vhmods::contentSum(text, vhmods::contentSum(toUtf8(path), mod.content ? mod.content : vhmods::contentSum("")));
        if (path != L"manifest.ini") texts.push_back(foreign::wantsInOurWords(text)), texts.push_back(std::move(text));
    }
    if (!mod.permsDeclared) mod.wants = groupsNamed(texts);
    const vhmods::Said* const before = vhmods::saidOf(in.said, mod.folder, mod.content);
    const vhmods::Verdict verdict = vhmods::verdictFor(mod.permsDeclared, mod.wants, before);
    mod.allowed = permissionBits(verdict.allowed), mod.open = verdict.open, mod.fresh = verdict.fresh;
    if (verdict.waits) mod.waits = Mod::FOR_ANSWER;
    vhmods::Said now = before ? *before : vhmods::Said{mod.content, mod.wants, {}, false};
    now.content = mod.content;
    if (verdict.waits || (!before && mod.wants.empty())) return;  // nothing was said and nothing was given
    const auto old = in.said.find(mod.folder);
    if (old != in.said.end() && old->second.content == now.content) return;
    in.said[mod.folder] = std::move(now), in.saidNews = true;
}

// Steps 1 to 5 of a start (SPEC 2.4): the files are read, and whether it runs is decided. A mod never starts with less than what is
// there: without its manifest it would have every permission, without its store the next save would write over the old one.
Next look(Host::Inside& in, size_t number, Mod& mod, Files* files, uint64_t* patience) {
    const auto off = [&](const std::string& why) {
        mod.error = why;
        remember(mod, "stays off: " + why), say(in, mod, " stays off: " + why);
        return Next::no;
    };
    const char* name = "";
    const auto read = [&](const char* file, std::string* text) { return name = file, readPatiently(mod.dir + L"\\" + toWide(file), text, patience); };
    const auto held = [&] { return mod.error = std::string(name) + " is in use by another program", Next::wait; };

    mod.stamp = fileStamp(mod.dir);  // first of all: what changes from here on counts for the live reload
    std::vector<std::string> notes;  // for the log, once it is sure that no file is held: such a mod is looked at every second
    std::string text;
    const auto choice = in.choices.find(mod.folder);
    if (choice != in.choices.end()) mod.switchedOff = !choice->second;  // that is known without the manifest
    Reading got = read("manifest.ini", &text);
    if (got == Reading::held) return held();
    if (got == Reading::tooBig) return off("manifest.ini is over 4 MB");
    const auto manifest = vhmods::parseManifest(text);
    const auto value = [&manifest](const char* key) {
        const auto it = manifest.find(key);
        return it == manifest.end() ? std::string() : it->second;
    };
    introduce(in, mod, text);
    if (manifest.count("permissions")) takePermissions(mod, value("permissions"), &notes);
    mayDo(in, mod, value("permission_reasons"));
    const std::string old = tooOld(in.game, mod, manifest);
    if (mod.switchedOff) return mod.waits = Mod::FOR_NOTHING, Next::no;
    if (!old.empty() || !mod.links.fault.empty()) return mod.waits = Mod::FOR_NOTHING, off(old.empty() ? mod.links.fault : old);
    const auto waits = [&](Mod::Waits what, const std::string& why) {
        mod.waits = what, mod.error = why;
        remember(mod, why), say(in, mod, " " + why);
        return Next::no;
    };
    if (in.safe && (in.safeAll || !vhmods::ownModAsBuilt(mod.dir, mod.folder, mod.author))) return waits(Mod::FOR_SAFETY, "stays off in this safe start: MODS > Library starts it again");
    if (in.held.count(mod.folder)) return waits(Mod::FOR_SEARCH, "is switched off by the search for the mod that makes the game crash");
    if (const vhmods::Hindrance way = inTheWay(in, number, mod)) return waits(Mod::FOR_MOD, way.text);
    if (mod.waits == Mod::FOR_ANSWER) return waits(Mod::FOR_ANSWER, "waits for your answer: what may it do? Its page in MODS > Library asks");

    name = "main.lua", got = readPatiently(foreign::mainFile(mod.dir), &files->code, patience);
    if (got == Reading::held) return held();
    if (got != Reading::done) return off(got == Reading::tooBig ? "main.lua is over 4 MB" : "main.lua is not there");
    if (files->code.compare(0, 3, "\xEF\xBB\xBF") == 0) files->code.erase(0, 3);
    if (std::string why; !foreign::ready(mod, &files->code, &why)) return off(why);
    // What its last run could not write yet is newer than the file, and the file need not be free for it.
    got = leftOf(in, mod) != in.left.end() ? Reading::done : read("store.json", &files->store);
    if (got == Reading::held) return held();
    files->storeTooBig = got == Reading::tooBig;
    if (!mod.permsDeclared && !mod.outside) notes.push_back(": no permissions line in manifest.ini - it may use every vh function");
    for (const std::string& note : notes) say(in, mod, note);
    return Next::start;
}

// Steps 6 to 8. The mod stands in the list of the host already. True: it runs.
bool start(Host& h, Mod& mod, Files& files) {
    Host::Inside& in = h.inside();
    mod.state = std::make_unique<ModState>(mod, h);
    ModState& m = *mod.state;
    m.lua = openLua(m);
    if (!m.lua) {
        mod.state.reset();
        mod.error = "not enough memory";
        return remember(mod, "stays off: " + mod.error), say(in, mod, " stays off: " + mod.error), false;
    }
    m.store.text = std::move(files.store), m.store.tooBig = files.storeTooBig;
    if (const auto left = leftOf(in, mod); left != in.left.end()) {  // from here on the mod looks after it again
        static_cast<ToWrite&>(m.store) = *left;
        m.store.text = std::move(left->json);
        in.left.erase(left);
    }
    mod.on = true;
    struct Chunk { ModState& m; const std::string& code; Kept main; } chunk{m, files.code, {}};
    std::string why;
    const bool good = guarded(m, [](lua_State* L, void* with) {
        Chunk& c = *static_cast<Chunk*>(with);
        bindApi(L, c.m);
        foreign::bindLayer(L, c.m, c.code);
        if (luaL_loadbufferx(L, c.code.data(), c.code.size(), ("@" + c.m.mod.folder + "/main.lua").c_str(), "t") != LUA_OK) lua_error(L);
        c.main = Kept::take(L);
    }, &chunk, &why);
    if (!good) return turnOff(m, why), false;
    m.starting = true;
    const bool ran = enter(m, chunk.main);
    m.starting = false;
    if (!ran) return false;
    in.linksDue = true;
    h.event("mod_loaded", "{\"mod\":" + vhmods::jsonString(mod.folder) + "}");
    return true;
}

// Reads and starts the mod with this number, which is new in the list.
bool load(Host& h, size_t number, uint64_t* patience) {
    Host::Inside& in = h.inside();
    Mod& mod = *in.mods[number];
    Files files;
    const Next next = look(in, number, mod, &files, patience);
    if (next == Next::start) return start(h, mod, files);
    if (next == Next::wait) {
        if (in.waiting.empty()) in.nextTry = steadyMs() + 1000;
        in.waiting.push_back({mod.folder, steadyMs(), false});
        say(in, mod, " waits: " + mod.error);
    }
    return false;
}

// A mod came or went: who needed it ends and waits, and who waited for it starts. Each round may bring the next one, in the order of the
// list; it ends, for a mod is only looked at again when another one came or went.
void settleLinks(Host& h) {
    Host::Inside& in = h.inside();
    for (size_t round = 0; in.linksDue && round <= in.mods.size(); ++round) {
        in.linksDue = false;
        for (size_t i = 0; i < in.mods.size(); ++i) {
            Mod& mod = *in.mods[i];
            const bool waits = mod.waits == Mod::FOR_MOD;
            if (mod.switchedOff || waitsForFile(in, mod) || (!mod.on && !waits)) continue;
            const vhmods::Hindrance way = inTheWay(in, i, mod);
            if (way && !mod.on) {
                if (mod.error != way.text) mod.error = way.text, in.wishes.rebuild = true;
                continue;
            }
            if (!way && mod.on) continue;
            ++in.generation, in.wishes.rebuild = true;
            if (way) {
                end(mod, "needs");
                mod.waits = Mod::FOR_MOD, mod.error = way.text;
                remember(mod, way.text), say(in, mod, " " + way.text);
                in.game.notify("Lua mod " + mod.name + " " + way.text);
                continue;
            }
            in.mods[i] = listed(mod.folder, mod.dir);
            uint64_t patience = kPatience;
            if (load(h, i, &patience)) say(in, *in.mods[i], " runs: what it waited for is there"), in.game.notify("Lua mod " + in.mods[i]->name + " runs now");
        }
    }
}

// Mods whose files another program held: once a second, without waiting (SPEC 2.4).
void tryHeld(Host& h) {
    Host::Inside& in = h.inside();
    if (in.waiting.empty() || steadyMs() < in.nextTry) return;
    in.nextTry = steadyMs() + 1000;
    std::vector<Host::Inside::Waiting> list;
    list.swap(in.waiting);
    for (Host::Inside::Waiting& one : list) {
        const size_t number = numberOf(in, one.folder);
        if (number == kNone) continue;
        auto fresh = listed(one.folder, in.mods[number]->dir);
        Files files;
        uint64_t none = 0;
        const Next next = look(in, number, *fresh, &files, &none);
        if (next == Next::wait) {
            if (!one.told && !fresh->switchedOff && steadyMs() - one.since >= kTellHeld) one.told = true, in.game.notify("Lua mod " + fresh->name + " waits: " + fresh->error);
            in.waiting.push_back(one);
            continue;
        }
        in.mods[number] = std::move(fresh);
        ++in.generation, in.wishes.rebuild = true;
        Mod& mod = *in.mods[number];
        if (next != Next::start || !start(h, mod, files)) continue;
        say(in, mod, " runs: its files are free");
        if (one.told) mod.toldRuns = true, in.game.notify("Lua mod " + mod.name + " runs now");
    }
}

// ---- switches and loads -------------------------------------------------------------------------------------------------------
int running(const Host::Inside& in) {
    return static_cast<int>(std::count_if(in.mods.begin(), in.mods.end(), [](const std::unique_ptr<Mod>& mod) { return mod->on; }));
}

std::vector<std::wstring> foldersIn(const std::wstring& dir) {  // the mods there are, in the normal order
    std::vector<std::wstring> folders;
    WIN32_FIND_DATAW f;
    const HANDLE walk = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (walk != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring folder = f.cFileName;
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || folder[0] == L'.') continue;
            const DWORD kind = GetFileAttributesW((dir + L"\\" + folder + L"\\main.lua").c_str());
            if (kind != INVALID_FILE_ATTRIBUTES && !(kind & FILE_ATTRIBUTE_DIRECTORY)) folders.push_back(folder);
        } while (FindNextFileW(walk, &f));
        FindClose(walk);
    }
    std::sort(folders.begin(), folders.end());  // by the codes of the letters
    return folders;
}

int loadNow(Host& h, const std::wstring& dir) {
    Host::Inside& in = h.inside();
    uint64_t patience = kPatience;
    const size_t left = in.left.size();
    for (auto& mod : in.mods) end(*mod, "reload");
    waitForLeft(in, left, &patience);
    in.mods.clear(), in.waiting.clear(), in.events.clear(), in.answers.clear(), in.screenEnds.clear();
    in.question.folder.clear(), in.question.fn = {};
    in.wishes = {}, in.wishes.rebuild = true;
    ++in.generation;

    for (const std::wstring& folder : foldersIn(dir)) in.mods.push_back(listed(toUtf8(folder), dir + L"\\" + folder));
    for (const std::wstring& of : foreign::singleFiles(dir)) in.mods.push_back(listed(toUtf8(of.substr(of.find_last_of(L'\\') + 1)), of));  // scripts of one file, for other loaders
    std::vector<vhmods::Links> links;
    std::vector<std::string> keys;
    for (const auto& mod : in.mods) {  // all manifests first: what a mod needs is loaded before it
        std::string text;
        if (readPatiently(mod->dir + L"\\manifest.ini", &text, &patience) != Reading::done) text.clear();
        introduce(in, *mod, text);
        links.push_back(mod->links), keys.push_back(mod->folder);
    }
    std::vector<std::unique_ptr<Mod>> inOrder;
    for (const size_t i : vhmods::loadOrder(links, keys, in.order)) inOrder.push_back(std::move(in.mods[i]));
    in.mods.swap(inOrder);
    size_t told = 0;
    for (size_t i = 0; i < in.mods.size(); ++i) {
        Mod& mod = *in.mods[i];
        if (load(h, i, &patience)) say(in, mod, mod.version.empty() ? " runs" : " " + mod.version + " runs");
        else if (mod.switchedOff) say(in, mod, " is switched off (Lua mods page)");
        else if (mod.waits != Mod::FOR_NOTHING && mod.waits != Mod::FOR_SAFETY && mod.waits != Mod::FOR_SEARCH && ++told <= 3) in.game.notify("Lua mod " + mod.name + " " + mod.error);
    }
    const int on = running(in);
    in.game.log("Lua mods: " + std::to_string(on) + " of " + std::to_string(in.mods.size()) + " running" + (in.order.empty() ? "" : ", in the order of the player"));
    return on;
}

// Another text for the store of a mod: it ends without writing its own once more, and starts again with the new one.
void changeStore(Host& h, size_t number, const std::string& text, const char* why) {
    Host::Inside& in = h.inside();
    Mod& old = *in.mods[number];
    const std::string folder = old.folder;
    const bool ran = old.on;
    if (old.state) old.state->store.closed = true, old.state->store.due = 0, old.state->store.refused = false;
    end(old, why);
    if (const auto left = leftOf(in, old); left != in.left.end()) in.left.erase(left);
    if (!writeWhole(old.dir + L"\\store.json", text)) {  // held by somebody: it waits like the last store of a mod that ended
        in.left.emplace_back();
        in.left.back().dir = old.dir, in.left.back().json = text;
        in.left.back().failed(in.game.ticks());
    }
    if (!ran) return;
    in.waiting.erase(std::remove_if(in.waiting.begin(), in.waiting.end(), [&folder](const Host::Inside::Waiting& w) { return w.folder == folder; }), in.waiting.end());
    in.mods[number] = listed(folder, old.dir);
    ++in.generation, in.wishes.rebuild = true;
    uint64_t patience = kPatience;
    load(h, number, &patience);
    say(in, *in.mods[number], " goes on with the store of the save that was loaded");
}

bool switchNow(Host& h, size_t number, bool on) {
    Host::Inside& in = h.inside();
    Mod& old = *in.mods[number];
    const std::string folder = old.folder;
    uint64_t patience = kPatience;
    const size_t left = in.left.size();
    end(old, on ? "reload" : "off");
    waitForLeft(in, left, &patience);
    in.waiting.erase(std::remove_if(in.waiting.begin(), in.waiting.end(), [&folder](const Host::Inside::Waiting& w) { return w.folder == folder; }), in.waiting.end());
    in.mods[number] = listed(folder, old.dir);
    ++in.generation, in.wishes.rebuild = true;  // rows that were built for the old one do nothing any more
    const bool runs = load(h, number, &patience);
    Mod& mod = *in.mods[number];
    say(in, mod, !on ? " switched off" : runs ? " switched on" : " switched on, but it does not run: " + mod.error);
    in.linksDue = true;
    settleLinks(h);
    return number < in.mods.size() && in.mods[number]->on;
}

// ---- one tick -----------------------------------------------------------------------------------------------------------------
template <typename Numbered> auto numbered(std::vector<Numbered>& list, lua_Integer id) {  // the list is sorted by its numbers
    const auto it = std::lower_bound(list.begin(), list.end(), id, [](const Numbered& one, lua_Integer number) { return one.id < number; });
    return it != list.end() && it->id == id ? it : list.end();
}

struct Event { const std::string& name; const std::string& json; };
void pushEvent(lua_State* L, void* with) {  // every listener gets a value of its own
    const Event& e = *static_cast<const Event*>(with);
    lua_pushlstring(L, e.name.data(), e.name.size());
    if (!jsonRead(L, e.json, nullptr)) lua_pushlstring(L, e.json.data(), e.json.size());
}
void tellEvents(Host::Inside& in) {
    std::deque<std::pair<std::string, std::string>> events;
    events.swap(in.events);  // what is sent from here on is told in the next tick
    std::vector<lua_Integer> ids;
    for (const auto& one : events) {
        if (!in.watched.empty() && one.first == in.watched) in.watchHit = true;
        for (auto& mod : in.mods)
            if (mod->state) mod->state->heardTo = mod->state->nextId;
        Event event{one.first, one.second};
        for (auto& mod : in.mods) {
            if (!runs(*mod)) continue;
            ModState& m = *mod->state;
            ids.clear();
            for (const Listener& l : m.listeners)
                if (l.id < m.heardTo && (l.name == one.first || l.name == "*")) ids.push_back(l.id);
            for (const lua_Integer id : ids) {
                if (!runs(*mod)) break;
                const auto it = numbered(m.listeners, id);  // one before it may have taken it off
                if (it == m.listeners.end()) continue;
                const Kept fn = it->fn;
                enter(m, fn, 0, pushEvent, nullptr, &event);
            }
        }
    }
    if (!in.dropped) return;
    const uint64_t now = steadyMs();
    if (in.droppedTold && now - in.droppedTold < 1000) return;
    in.game.log("Lua mods: " + std::to_string(in.dropped) + " events were not told, more than " + std::to_string(kEventsMost) + " waited");
    in.dropped = 0, in.droppedTold = now;
}

void pushAnswer(lua_State* L, void* with) {
    const auto& a = *static_cast<const Host::Inside::Answer*>(with);
    for (const std::string* text : {&a.option, &a.why}) {
        if (text->empty()) lua_pushnil(L);
        else lua_pushlstring(L, text->data(), text->size());
    }
}
void tellAnswers(Host::Inside& in) {
    std::vector<Host::Inside::Answer> answers;
    answers.swap(in.answers);
    for (Host::Inside::Answer& a : answers)
        for (auto& mod : in.mods) {
            if (!mod->state) continue;
            ModState& m = *mod->state;
            const auto it = std::find_if(m.panels.begin(), m.panels.end(), [&a](const OpenPanel& p) { return p.token == a.token; });
            if (it == m.panels.end()) continue;
            const Kept fn = it->fn;
            const bool stays = it->prompt;  // until vh.note_close
            if (!stays) m.panels.erase(it);
            if (fn && runs(*mod)) {
                const PlayerActs acts(in.game);
                enter(m, fn, 0, stays ? nullptr : pushAnswer, nullptr, &a);
            }
            break;
        }
}

void runTimers(ModState& m) {
    const uint64_t now = m.host.inside().game.ticks();
    std::vector<lua_Integer> due;
    for (const Timer& t : m.timers)
        if (t.due <= now) due.push_back(t.id);
    for (const lua_Integer id : due) {
        if (!runs(m.mod)) return;
        const auto it = numbered(m.timers, id);  // one before it may have ended it
        if (it == m.timers.end()) continue;
        Kept fn;
        if (it->every) fn = it->fn, it->due = std::max(it->due + it->every, now + 1);  // nothing is caught up after a long tick
        else std::swap(fn, it->fn), ++m.timersOver;  // over already when its function runs
        startTimed(m, fn);
    }
    if (!runs(m.mod)) return;
    if (m.timersOver) m.timers.erase(std::remove_if(m.timers.begin(), m.timers.end(), [](const Timer& t) { return !t.fn; }), m.timers.end()), m.timersOver = 0;
    std::vector<Timed> done;  // from here on: the first vh.wait(0) of a function goes on in the same tick
    for (Timed& w : m.waits)
        if (w.due <= now) done.push_back(std::move(w));
    m.waits.erase(std::remove_if(m.waits.begin(), m.waits.end(), [](const Timed& w) { return !w.hold; }), m.waits.end());
    for (Timed& w : done) {
        if (!runs(m.mod)) return;
        goOn(m, std::move(w));
    }
}
void runFrame(ModState& m) {
    // The list only grows, or is emptied when the mod ends; the function itself stands on the stack of Lua by then: no copy of it here.
    for (size_t i = 0, count = m.onFrame.size(); i < count && runs(m.mod) && i < m.onFrame.size(); ++i) enter(m, m.onFrame[i]);
}
void addUp(Host::Inside& in, bool whole) {  // whole: false while the clock stands
    if (whole) ++in.ticks;
    for (auto& mod : in.mods) {
        if (!mod->state) continue;
        Costs& c = mod->state->costs;
        if (whole) c.longestNs = std::max(c.longestNs, c.tickNs), c.nativesOfTicks += c.natives - c.nativesSeen;
        c.tickNs = 0, c.nativesSeen = c.natives;
    }
}

// ---- rows ---------------------------------------------------------------------------------------------------------------------
Item* rowAt(Host::Inside& in, uint32_t gen, size_t mod, size_t page, size_t row) {  // null: a row of another load, or of a mod that is off
    if (gen != in.generation || mod >= in.mods.size() || !runs(*in.mods[mod])) return nullptr;
    auto& pages = in.mods[mod]->pages;
    return page < pages.size() && row < pages[page].rows.size() ? &pages[page].rows[row] : nullptr;
}
void pushRowValue(lua_State* L, void* with) {
    const Item& it = *static_cast<const Item*>(with);
    if (it.kind == Item::TOGGLE) return lua_pushboolean(L, it.on && *it.on);
    if (it.kind == Item::CHOICE) return lua_pushinteger(L, (it.value ? *it.value : 0) + 1);
    if (it.kind == Item::SLIDER) giveNumber(L, it.number());
}
void takeText(lua_State* L, void* with) {  // tostring of the answer: it may be code of the mod as well
    size_t length = 0;
    const char* text = luaL_tolstring(L, 1, &length);
    static_cast<std::string*>(with)->assign(text, length);
}

}  // namespace

// Its markers, places, lights, meters, panels, job lines, phone apps and screens. And nobody stays held by a mod that is gone, whether it
// was switched off, failed or forgot: what it adopted is the game's again, what it made and left goes once nobody sees it (never the
// car you sit in). After another save was loaded the game knows none of them any more, and says so.
void dropThings(ModState& m) {
    Game& game = m.host.inside().game;
    const std::string& folder = m.mod.folder;
    for (const Entity& e : m.mod.adopted) game.giveBack(e, true);
    for (const Entity& e : m.mod.spawned) game.release(e);
    for (const uint32_t ticket : m.asked) game.forgetObject(ticket);
    m.asked.clear();
    m.mod.adopted.clear(), m.mod.spawned.clear(), m.mod.released.clear();
    vhmeter::remove(folder);
    for (const int id : m.markers) game.markerGone(id);
    for (const std::string& key : m.places) game.mapPlaces(key, {});
    for (const OpenPanel& p : m.panels) game.panelClose(p.id);
    for (const TaskOfMod& t : m.tasks) game.taskEnd(t.key);
    for (const PhoneAppOfMod& p : m.phone) game.phoneRemove(p.key);
    for (const ScreenOfMod& s : m.screens) game.screenRemove(s.key);
    m.screens.clear();
    if (const int shown = m.host.tap.of(m.mod) ? std::exchange(m.host.tap.shown, 0) : 0) game.panelClose(shown);
    for (auto& of : m.lights) of.until = 0;
    if (!m.lights.empty()) lightsOver(m.host.inside());
    if (!m.camera.empty()) game.cameraBack(std::exchange(m.camera, {}));
    m.markers.clear(), m.places.clear(), m.panels.clear(), m.tasks.clear(), m.phone.clear();
}
void closePanel(ModState& m, int id) {
    const auto it = std::find_if(m.panels.begin(), m.panels.end(), [id](const OpenPanel& p) { return p.id == id; });
    if (it == m.panels.end()) return;
    Tap& tap = m.host.tap;
    if (tap.of(m.mod)) tap.panels.erase(std::remove_if(tap.panels.begin(), tap.panels.end(), [id](const Tap::Panel& p) { return p.id == id; }), tap.panels.end());
    m.panels.erase(it);
    m.host.inside().game.panelClose(id);
}

// What came up while Lua ran: a load, or switches, each once. A wish that one of them brings up waits for the next call of the host,
// so that two mods that switch each other on cannot hold the game.
void carryOut(Host& h) {
    Host::Inside& in = h.inside();
    if (in.loadFrom.empty() && in.switches.empty()) return;
    std::wstring dir;
    std::vector<std::pair<std::string, bool>> switches;
    dir.swap(in.loadFrom), switches.swap(in.switches);
    struct Deeper {
        int& depth;
        explicit Deeper(int& d) : depth(d) { ++depth; }
        ~Deeper() { --depth; }
    };
    try {
        const Deeper deeper(in.depth);
        if (!dir.empty()) return void(loadNow(h, dir));  // the choices stand already: it brings the switches as well
        for (const auto& one : switches)
            if (const size_t number = numberOf(in, one.first); number != kNone) switchNow(h, number, one.second);
    } catch (const Unprotected& e) {
        caught(e);
    }
}

// ---- the mods -----------------------------------------------------------------------------------------------------------------
Host::Host(Game& game) : in_(std::make_unique<Inside>(game)) {}

Host::~Host() {  // a DLL unload is off the script thread: no function of a mod, no game calls
    // The game is ending (not a plugin reload): Windows has stopped the other threads already, so no more file work.
    using Ending = BOOLEAN(NTAPI*)();
    const HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    const auto ending = nt ? reinterpret_cast<Ending>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlDllShutdownInProgress"))) : nullptr;
    const bool over = ending && ending();
    in_->goodbye = true;
    for (auto& mod : in_->mods) {
        if (!mod->state) continue;
        if (over) {
            (void)mod->state.release();  // Windows takes the memory back
            continue;
        }
        if (storeWaits(mod->state->store)) storeWrite(*mod->state, true);
        settingsWrite(*mod->state, true);
        closeLua(*mod);
    }
    uint64_t patience = kPatience;
    if (!over) waitForLeft(*in_, 0, &patience);
}

int Host::loadAll(const std::wstring& dir) {
    if (in_->depth) {  // a mod asked for it, by a row of the menu
        in_->loadFrom = dir;
        for (auto& mod : in_->mods)
            if (mod->state) mod->state->leaving = true;
        return running(*in_);
    }
    int on = 0;
    hosted(*this, [&] { on = loadNow(*this, dir); });
    return on;
}
std::map<std::string, std::string> Host::stores(const std::wstring& dir) {
    std::map<std::string, std::string> all;
    hosted(*this, [&] {
        std::vector<std::pair<std::string, std::wstring>> there;
        if (in_->mods.empty()) for (const std::wstring& folder : foldersIn(dir)) there.emplace_back(toUtf8(folder), dir + L"\\" + folder);
        for (const auto& mod : in_->mods) there.emplace_back(mod->folder, mod->dir);
        for (size_t i = 0; i < there.size(); ++i) {
            std::string text;
            Mod* const mod = in_->mods.empty() ? nullptr : in_->mods[i].get();
            const auto left = std::find_if(in_->left.begin(), in_->left.end(), [&](const Inside::Left& l) { return l.dir == there[i].second; });
            if (mod && mod->state) {
                if (!storeText(*mod->state, &text)) continue;
            } else if (left != in_->left.end()) {
                text = left->json;
            } else if (const Reading got = readWhole(there[i].second + L"\\store.json", &text); got != Reading::done && got != Reading::notThere) {
                continue;
            }
            all[there[i].first] = std::move(text);
        }
    });
    return all;
}
bool Host::putStores(const std::wstring& dir, const std::map<std::string, std::string>& texts, const char* why) {
    if (in_->depth) return false;  // while Lua runs no mod may end
    hosted(*this, [&] {
        for (const auto& [folder, text] : texts) {
            if (const size_t number = numberOf(*in_, folder); number != kNone) changeStore(*this, number, text, why);
            else if (in_->mods.empty() && filecore::oneStep(folder)) writeWhole(dir + L"\\" + toWide(folder) + L"\\store.json", text);  // before the first load
        }
    });
    return true;
}
vhbook::Book& Host::book() { return in_->book; }
void Host::booked(uint32_t ticket, int64_t came) {
    if (in_->booking.open && in_->booking.ticket == ticket) return void((in_->booking.told = true, in_->booking.came = came));
    if (const uint32_t id = in_->book.settle(ticket, came)) tellBooked(*in_, in_->book, id);
}
void Host::setChoices(std::map<std::string, bool> onByFolder) { in_->choices = std::move(onByFolder); }
const std::map<std::string, bool>& Host::choices() const { return in_->choices; }
void Host::setOrder(vhmods::Order order) { in_->order = std::move(order); }
const vhmods::Order& Host::order() const { return in_->order; }

void Host::askForOutside(vhmods::SaidByFolder said) { in_->asks = true, in_->said = std::move(said); }
const vhmods::SaidByFolder& Host::said() const { return in_->said; }
bool Host::takeSaidNews() { return std::exchange(in_->saidNews, false); }
void Host::safeStart(bool on, bool all) { in_->safe = on, in_->safeAll = on && all; }
bool Host::safe() const { return in_->safe; }
void Host::holdBack(std::set<std::string> keys) { in_->held = std::move(keys); }
const std::set<std::string>& Host::heldBack() const { return in_->held; }
void Host::decide(size_t number, const vhmods::Groups& denied) {
    Inside& in = *in_;
    if (number >= in.mods.size() || !in.mods[number]->outside) return;
    Mod& mod = *in.mods[number];
    vhmods::Said& said = in.said[mod.folder];
    for (const std::string& group : mod.wants)
        if (!vhmods::holds(said.asked, group)) said.asked.push_back(group);
    said.content = mod.content, said.seen = true;
    vhmods::Groups allowed;
    said.denied.clear();
    for (const std::string& group : said.asked) {
        if (vhmods::holds(denied, group)) said.denied.push_back(group);
        else if (vhmods::holds(mod.wants, group)) allowed.push_back(group);
    }
    in.saidNews = true;
    mod.allowed = permissionBits(allowed), mod.open.clear(), mod.fresh = false;
    if (mod.state) mod.state->refusals.clear(), mod.state->refused = 0;  // a new answer: what is still missing is told again
    in.wishes.rebuild = true;
    if (!mod.on && !mod.switchedOff) setOn(number, true);  // it waited for this, or ended because of it
}

bool Host::setOn(size_t number, bool on) {
    Inside& in = *in_;
    if (number >= in.mods.size()) return false;
    Mod& mod = *in.mods[number];
    in.choices[mod.folder] = on;  // the menu writes its file right after
    if (in.depth) {
        if (mod.state) mod.state->leaving = true;
        mod.switchedOff = !on;  // the choice is made: a row that shows it must not say the old one until the tick is over
        const auto same = std::find_if(in.switches.begin(), in.switches.end(), [&mod](const std::pair<std::string, bool>& s) { return s.first == mod.folder; });
        if (same != in.switches.end()) same->second = on;
        else in.switches.emplace_back(mod.folder, on);
        return on;
    }
    bool runs = false;
    hosted(*this, [&] { runs = switchNow(*this, number, on); });
    return runs;
}
bool Host::switchWaits(size_t number) const {
    if (number >= in_->mods.size()) return false;
    const Mod& mod = *in_->mods[number];
    if (!in_->loadFrom.empty() || std::any_of(in_->switches.begin(), in_->switches.end(), [&mod](const std::pair<std::string, bool>& s) { return s.first == mod.folder; })) return true;
    return !mod.switchedOff && waitsForFile(*in_, mod);
}

std::vector<size_t> Host::changed() {
    std::vector<size_t> out;
    for (size_t i = 0; i < in_->mods.size(); ++i) {
        Mod& m = *in_->mods[i];
        if (m.switchedOff) continue;
        if (waitsForFile(*in_, m)) continue;  // frame() looks after it
        const uint64_t now = fileStamp(m.dir);
        if (now != 0 && m.stamp != 0 && now != m.stamp) out.push_back(i);
        if (now != 0) m.stamp = now;
    }
    return out;
}
std::vector<std::unique_ptr<Mod>>& Host::mods() { return in_->mods; }
uint32_t Host::generation() const { return in_->generation; }

// ---- one tick -----------------------------------------------------------------------------------------------------------------
void Host::event(const std::string& what, const std::string& valueJson) {
    if (in_->events.size() < kEventsMost) in_->events.emplace_back(what, valueJson);
    else ++in_->dropped;
}

void Host::frame(bool eventsOnly) {
    hosted(*this, [&] {
        Inside& in = *in_;
        tap.now = in.game.ticks();
        tryHeld(*this);
        settleLinks(*this);
        tellEvents(in);
        flushStores(eventsOnly);
        if (!eventsOnly) {
            tellAnswers(in);
            for (const auto& end : std::exchange(in.screenEnds, {})) screenClosed(end.first, end.second);
            if (std::exchange(tap.screen.fresh, false) && !tap.screen.key.empty()) {  // shown to nobody: its page is asked for all the same
                vhscreen::Page page;
                screenFill(tap.screen.key, std::string(tap.screen.path), page);
            }
            if (tap.on && tap.clicked == 2) {  // T.talk of a test
                const Entity who = tap.click;
                tap.clicked = talkTo(who) ? 1 : 0;
            }
            for (auto& mod : in.mods)
                if (runs(*mod)) runTimers(*mod->state);
            for (auto& mod : in.mods)
                if (runs(*mod)) runFrame(*mod->state);
            lightsOver(in);
            ++tap.frames;
        }
        addUp(in, !eventsOnly);
    });
}

void Host::flushStores(bool all) {
    hosted(*this, [&] {
        const uint64_t now = in_->game.ticks();
        auto& left = in_->left;
        for (size_t i = 0; i < left.size();) {
            Inside::Left& one = left[i];
            if (one.isTime(now, all)) {
                if (writeLeft(one)) {
                    left.erase(left.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
                one.failed(now);
                if (one.fails == 10) in_->game.log("Lua mods: " + toUtf8(one.dir) + "\\store.json: the file could not be written, it is tried again");
            }
            ++i;
        }
        for (auto& mod : in_->mods) {
            if (mod->state && mod->state->store.isTime(now, all)) storeWrite(*mod->state);
            if (mod->state && mod->state->settings.isTime(now, all)) settingsWrite(*mod->state);
        }
    });
}

std::string Host::costs() {
    std::vector<std::pair<const Mod*, const Costs*>> list;
    for (auto& mod : in_->mods)
        if (mod->state && mod->state->costs.ns) list.emplace_back(mod.get(), &mod->state->costs);
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second->ns > b.second->ns; });
    std::string out;
    const double ticks = std::max(1u, in_->ticks);
    for (size_t i = 0; i < list.size() && i < 8; ++i) {
        char b[96];
        const Costs& c = *list[i].second;
        snprintf(b, sizeof(b), " %.3f/%.1f ms, %.0f natives", static_cast<double>(c.ns) / ticks / 1e6, static_cast<double>(c.longestNs) / 1e6, static_cast<double>(c.nativesOfTicks) / ticks);
        out += (i ? "; " : "") + list[i].first->folder + b;
    }
    for (auto& mod : in_->mods)
        if (mod->state) mod->state->costs.ns = mod->state->costs.longestNs = mod->state->costs.nativesOfTicks = 0;
    in_->ticks = 0;
    return out;
}

Host::Wishes Host::takeWishes() {
    Wishes wishes;
    std::swap(wishes, in_->wishes);
    return wishes;
}

// ---- the player did something ------------------------------------------------------------------------------------------------
bool Host::hotkey(int vk) {
    bool had = false;
    hosted(*this, [&] {
        for (auto& mod : in_->mods) {
            if (!runs(*mod)) continue;
            const auto it = std::find_if(mod->keys.begin(), mod->keys.end(), [vk](const Hotkey& k) { return k.first == vk; });
            if (it == mod->keys.end()) continue;
            const Kept run = it->run;
            had = true;
            enter(*mod->state, run);
        }
    });
    return had;
}
bool Host::bound(int vk) const {
    for (const auto& mod : in_->mods)
        if (runs(*mod) && std::any_of(mod->keys.begin(), mod->keys.end(), [vk](const Hotkey& k) { return k.first == vk; })) return true;
    return false;
}

void Host::select(uint32_t gen, size_t mod, size_t page, size_t row) {
    hosted(*this, [&] {
        const Item* it = rowAt(*in_, gen, mod, page, row);
        if (!it || !it->fn || (it->kind != Item::ACTION && it->kind != Item::TOGGLE && it->kind != Item::CHOICE && it->kind != Item::SLIDER)) return;
        Item used = *it;  // the function may build its page again
        enter(*in_->mods[mod]->state, used.fn, 0, pushRowValue, nullptr, &used);
    });
}

void Host::refresh(uint32_t gen, size_t mod, size_t page) {
    hosted(*this, [&] {
        for (size_t row = 0;; ++row) {
            const Item* it = rowAt(*in_, gen, mod, page, row);  // each time anew: the one before may have changed the page
            if (!it) return;
            if (it->kind != Item::STATUS || !it->fn) continue;
            const Kept fn = it->fn;
            const std::shared_ptr<std::string> text = it->text;
            std::string said;
            if (enter(*in_->mods[mod]->state, fn, 1, nullptr, takeText, &said) && text) *text = cutText(said, kStatusMost);
        }
    });
}

std::string Host::bindKey(uint32_t gen, size_t mod, size_t page, size_t row, int vk) {
    std::string why;
    hosted(*this, [&] {
        Item* it = rowAt(*in_, gen, mod, page, row);
        if (!it) return void(why = "the page changed");
        if (it->kind != Item::KEY) return void(why = "not a key row");
        if (vk == it->vk) return;
        if (vk)
            for (const auto& other : in_->mods)
                if (runs(*other) && std::any_of(other->keys.begin(), other->keys.end(), [vk](const Hotkey& k) { return k.first == vk; }))
                    return void(why = "the mod " + other->name + " uses it");
        auto& keys = in_->mods[mod]->keys;
        const Kept press = it->press, bound = it->fn;
        keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const Hotkey& k) { return k.first == it->vk && k.run == press; }), keys.end());
        if (vk) keys.push_back({vk, press});
        it->vk = vk;
        in_->wishes.rebuild = true;
        if (bound && !enter(*in_->mods[mod]->state, bound, 0, [](lua_State* L, void* with) { lua_pushinteger(L, *static_cast<const int*>(with)); }, nullptr, &vk))
            why = "the mod was turned off";
    });
    return why;
}

void Host::answer(const std::string& typed) {
    hosted(*this, [&] {
        const std::string folder = in_->question.folder;
        const Kept fn = in_->question.fn;
        cancelAsk();  // over before its function runs: that one may ask again
        const size_t number = numberOf(*in_, folder);
        if (!fn || number == kNone || !runs(*in_->mods[number])) return;
        std::string text = typed;
        enter(*in_->mods[number]->state, fn, 0, [](lua_State* L, void* with) {
            const std::string& t = *static_cast<const std::string*>(with);
            lua_pushlstring(L, t.data(), t.size());
        }, nullptr, &text);
    });
}
void Host::cancelAsk() { in_->question.folder.clear(), in_->question.fn = {}; }

bool Host::talkTo(Entity who) {
    struct Talk { Entity who; bool taken; } talk{who, false};
    hosted(*this, [&] {
        for (auto& mod : in_->mods) {
            if (!runs(*mod) || !mod->state->onTalk) continue;
            const Kept fn = mod->state->onTalk;
            const PlayerActs acts(in_->game);
            enter(*mod->state, fn, 1, [](lua_State* L, void* with) { giveEntity(L, static_cast<const Talk*>(with)->who); },
                  [](lua_State* L, void* with) { static_cast<Talk*>(with)->taken = lua_toboolean(L, 1) != 0; }, &talk);
            if (talk.taken) return;  // else the next one, or the menu's own
        }
    });
    return talk.taken;
}

uint32_t Host::panelToken() {
    if (!++in_->token) ++in_->token;
    return in_->token;
}
void Host::panelDone(uint32_t token, const std::string& option, const std::string& why) { in_->answers.push_back({token, option, why}); }

void Host::watch(const std::string& event) { in_->watched = event, in_->watchHit = false; }
bool Host::watchHit() const { return in_->watchHit; }

}  // namespace lh
