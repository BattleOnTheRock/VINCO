// The profiles of the mod library: the ready ones, the player's own (one file each in VINCO_ModProfiles beside the menu), and the sets
// that were saved before there were profiles. What one puts in place: menu/lua/mod_set.inc. Pulled in by mod_library.inc. Script thread only.
struct Shelf {
    enum Kind { READY, MINE, OLD_READY, OLD_MINE } kind = READY;
    vhmods::Profile profile;
    size_t index = 0;  // OLD_MINE: its place in g_lib.sets
};
std::vector<Shelf> g_shelf;
struct ProfileOnDisk { std::filesystem::file_time_type time; uintmax_t size = 0; bool good = false; vhmods::Profile profile; std::string why; };
std::map<std::string, ProfileOnDisk> g_profileFiles;  // file name -> as it was read
ULONGLONG g_shelfAt = 0;
std::filesystem::path profileFolder() { return menuFile(L"VINCO_ModProfiles"); }

void readProfileFiles() {
    std::map<std::string, ProfileOnDisk> now;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(profileFolder(), ec), end; !ec && it != end && now.size() < vhmods::kMaxProfiles; it.increment(ec)) {
        std::error_code bad;
        if (!it->is_regular_file(bad) || vhmods::lower(it->path().extension().u8string()) != ".json") continue;
        const std::string name = it->path().filename().u8string();
        ProfileOnDisk one;
        one.time = it->last_write_time(bad), one.size = it->file_size(bad);
        if (const auto had = g_profileFiles.find(name); had != g_profileFiles.end() && had->second.time == one.time && had->second.size == one.size) {
            now[name] = had->second;
            continue;
        }
        std::string text;
        if (filecore::readWhole(it->path(), text, vhmods::kProfileMost) == filecore::Read::done) one.good = vhmods::parseProfile(text, &one.profile, &one.why);
        else one.why = "it cannot be read, or it is over 1 MB";
        one.profile.file = name;
        now[name] = std::move(one);
    }
    g_profileFiles = std::move(now);
}
std::vector<std::string> lifeParts() {  // the names of Better Life's parts, whether it runs or not
    std::vector<std::string> names;
    if (const auto it = g_ix.bundles.find("better-life"); it != g_ix.bundles.end())
        for (const vhmods::Part& p : it->second.parts) names.push_back(p.name);
    return names;
}
const std::vector<Shelf>& shelf() {
    const ULONGLONG now = GetTickCount64();
    if (g_shelfAt && now - g_shelfAt < 2000) return g_shelf;
    g_shelfAt = now;
    readProfileFiles();
    loadLibrary();
    g_shelf.clear();
    std::vector<std::pair<std::string, bool>> there;
    for (const vhmods::Entry& e : g_ix.entries) if (!e.part) there.push_back({e.folder, e.builtIn});
    for (vhmods::Profile& p : vhmods::readyProfiles(there, lifeParts())) g_shelf.push_back({Shelf::READY, std::move(p)});
    for (const auto& [name, one] : g_profileFiles) if (one.good) g_shelf.push_back({Shelf::MINE, one.profile});
    const auto asProfile = [](const std::string& name, const std::string& about, const std::map<std::string, bool>& mods) {
        vhmods::Profile p;
        p.name = name, p.about = about;
        for (const auto& [folder, on] : mods) p.mods[folder].on = on;
        return p;
    };
    for (const vhmods::ModSet& s : vhmods::readyMadeSets(g_ix.entries)) {
        g_shelf.push_back({Shelf::OLD_READY, asProfile(s.name, s.about, s.mods)});
        const auto life = g_shelf.back().profile.mods.find("better-life");
        if (s.name != vhlaunchui::kProfiles[vhlaunchui::kCreators].name || life == g_shelf.back().profile.mods.end()) continue;
        for (const std::string& part : lifeParts()) if (!vhmods::listed(vhlaunchui::kNotCreators, '|', part)) life->second.parts[part] = true;
    }
    for (size_t i = 0; i < g_lib.sets.size(); ++i)
        g_shelf.push_back({Shelf::OLD_MINE, asProfile(g_lib.sets[i].name, "Your own set: the mods that were switched on when you saved it.", g_lib.sets[i].mods), i});
    return g_shelf;
}
void shelfAnew() { g_shelfAt = 0; }

// What the chosen one would change. The settings of all mods are looked at for it: once a choice, and again after three seconds.
struct ShelfChanges { std::string of; ULONGLONG at = 0; std::vector<vhmods::ProfileChange> list; int missing = 0; } g_shelfChanges;
const ShelfChanges& changesNow(const Shelf& s) {
    const std::string of = std::to_string(s.kind) + s.profile.name + s.profile.file + "|" + std::to_string(g_lua.generation());
    const ULONGLONG now = GetTickCount64();
    if (g_shelfChanges.of == of && now - g_shelfChanges.at < 3000) return g_shelfChanges;
    g_shelfChanges.of = of, g_shelfChanges.at = now;
    g_shelfChanges.list = vhmods::changesOf(s.profile, profileOfNow(true), &g_shelfChanges.missing);
    return g_shelfChanges;
}
std::string nameOfMod(const std::string& folder) {
    const size_t i = modNumber(folder);
    return i == SIZE_MAX ? folder : g_lua.mods()[i]->name;
}
std::string changesInWords(const ShelfChanges& c) {
    std::vector<vhmods::Change> switched;
    int parts = 0, settings = 0;
    bool order = false;
    for (const vhmods::ProfileChange& one : c.list) {
        if (one.what == vhmods::ProfileChange::ORDER) order = true;
        else if (one.what == vhmods::ProfileChange::PARTS) parts += one.count;
        else if (one.what == vhmods::ProfileChange::SETTINGS) settings += one.count;
        else switched.push_back({one.folder, nameOfMod(one.folder), one.what == vhmods::ProfileChange::SWITCH_ON});
    }
    std::string out = switched.empty() ? std::string("No mod is switched.") : vhmods::changeSummary(switched);
    if (parts) out += " Parts of bundles that change: " + std::to_string(parts) + ".";
    if (settings) out += " Settings that change: " + std::to_string(settings) + ".";
    if (order) out += " The order of loading changes: the mods are loaded again.";
    return out;
}

bool writeProfileFile(const vhmods::Profile& p, const std::string& file) {
    std::error_code ec;
    std::filesystem::create_directories(profileFolder(), ec);
    const bool good = filecore::writeWhole(profileFolder() / std::filesystem::u8path(file), vhmods::writeProfile(p));
    if (!good) notify("The profile could not be written to VINCO_ModProfiles");
    shelfAnew();
    return good;
}
void selectProfile(const std::string& file) {
    const auto& all = shelf();
    for (size_t i = 0; i < all.size(); ++i) if (all[i].kind == Shelf::MINE && all[i].profile.file == file) g_setSel = static_cast<int>(i);
}
int g_profileOrder = -1;  // a new profile keeps the order of loading: 1 yes, 0 no; -1 nobody has said, then only an order the player has set
bool newProfileKeepsOrder() { return g_profileOrder < 0 ? !orderNow().empty() : g_profileOrder == 1; }
void saveProfileOfNow() {
    if (g_profileFiles.size() >= vhmods::kMaxProfiles) return notify("24 profiles are kept: delete one first");
    vhmods::Profile p = profileOfNow(false);
    p.hasOrder = newProfileKeepsOrder();
    std::vector<std::string> taken;
    int number = 1;
    for (const auto& [file, one] : g_profileFiles) taken.push_back(file);
    for (bool used = true; used;) {
        p.name = "My profile " + std::to_string(number);
        used = std::any_of(g_profileFiles.begin(), g_profileFiles.end(), [&p](const auto& f) { return f.second.profile.name == p.name; });
        number += used;
    }
    p.about = "Yours: mods, parts and settings as they were when you saved it.";
    const std::string file = vhmods::profileFile(p.name, taken);
    if (!writeProfileFile(p, file)) return;
    selectProfile(file);
    notify("Saved as \"" + p.name + "\"");
}
std::string g_pendingFile;  // the file that is replaced, renamed or deleted
void replacePendingProfile() {
    const auto it = g_profileFiles.find(std::exchange(g_pendingFile, {}));
    if (it == g_profileFiles.end()) return notify("Choose one of your own profiles on MODS > Library > Profiles first");
    vhmods::Profile p = profileOfNow(false);
    p.name = it->second.profile.name, p.about = it->second.profile.about, p.hasOrder = it->second.profile.hasOrder;
    if (writeProfileFile(p, it->first)) notify("\"" + p.name + "\" holds your mods as they are now");
}
void switchProfileOrder(const std::string& file) {  // the order of loading into one of the player's own profiles, or out of it
    const auto it = g_profileFiles.find(file);
    if (it == g_profileFiles.end() || !it->second.good) return;
    vhmods::Profile p = it->second.profile;
    p.hasOrder = !p.hasOrder, p.order = p.hasOrder ? orderNow() : vhmods::Order();
    if (!writeProfileFile(p, file)) return;
    g_shelfChanges.at = 0;
    notify("\"" + p.name + (p.hasOrder ? "\" keeps the order of loading as it is now" : "\" says nothing about the order of loading any more"));
}
void renamePendingProfile() {
    const std::string file = std::exchange(g_pendingFile, {});
    if (!g_profileFiles.count(file)) return notify("Choose one of your own profiles on MODS > Library > Profiles first");
    startTextEdit(MODS_LIBRARY_P, "Rename a mod profile", [file](std::string typed) {
        const auto it = g_profileFiles.find(file);
        if (it == g_profileFiles.end() || typed.empty()) return;
        vhmods::Profile p = it->second.profile;
        p.name = vhmods::profileName(typed);  // the file keeps its name: whoever has a copy of it still knows it
        if (writeProfileFile(p, file)) selectProfile(file), notify("The profile is called \"" + p.name + "\" now");
    });
}
void deletePendingProfile() {
    const auto it = g_profileFiles.find(std::exchange(g_pendingFile, {}));
    if (it == g_profileFiles.end()) return notify("Choose one of your own profiles on MODS > Library > Profiles first");
    const std::string name = it->second.good ? it->second.profile.name : it->first;
    const std::filesystem::path path = profileFolder() / std::filesystem::u8path(it->first);
    filecore::settle(path);
    std::error_code ec;
    if (!std::filesystem::remove(path, ec) || ec) return notify("The profile could not be deleted: another program holds its file");
    filecore::forget(path);
    g_setSel = 0;
    shelfAnew();
    notify("Profile \"" + name + "\" deleted");
}
