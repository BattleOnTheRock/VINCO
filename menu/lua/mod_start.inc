// The start of the mods in the game: what the player has allowed mods from outside (VINCO_ModPermissions.ini, menu/mod_grants.h), and the
// safe start. Two starts in a row in which the game ended before the mods had run for a minute, or Backspace held while they load: mods
// from outside stay off in this session, VINCO's own run. "Without mods this time" on the launch screen (last_run.h): all of them stay off. Pulled in by platform_pages.inc; tests/luarowstest.cpp runs it. Script thread only.
constexpr ULONGLONG kModStartGood = 60000;
constexpr int kSafeStartKey = VK_BACK;
KeptFile g_modSaidFile;
bool g_modSaidDue = false;
struct ModStart {
    enum Why { NOT, HELD, CRASHED, CHOSEN } safe = NOT;
    int failed = 0;            // starts before this one that did not get through the first minute
    ULONGLONG until = 0;       // when this one counts as good; 0: nothing is waited for
    void good() {
        if (std::exchange(until, 0)) filecore::writeWhole(menuFile(L"VINCO_ModStart.ini"), vhmods::writeFailedStarts(0));
    }
    ~ModStart() { good(); }    // the game is left in the ordinary way
} g_modStart;

void readModSaid() {
    std::string text;
    if (g_modSaidFile.read(menuFile(L"VINCO_ModPermissions.ini"), [&text](std::string_view line) { (text += line) += '\n'; })) return g_lua.askForOutside(vhmods::parseSaid(text));
    g_lua.askForOutside({});  // nobody knows the answers: the mods wait, and the file is not written over
    logLine("VINCO: lua: another program holds VINCO_ModPermissions.ini: mods from outside wait for an answer in this session, and the file stays as it is");
}
// Before the first loading.
void beforeModsStart() {
#if !VINCO_RELEASE_TEST
    vhmods::testsMayLack(true);  // this version comes without the tests of its mods
#endif
    readModSaid();
    std::string text;
    if (filecore::readWhole(menuFile(L"VINCO_ModStart.ini"), text) == filecore::Read::done) g_modStart.failed = vhmods::parseFailedStarts(text);
    if (vhlastrun::g_withoutMods) g_modStart.safe = ModStart::CHOSEN;
    else if (keyHeld(kSafeStartKey)) g_modStart.safe = ModStart::HELD;
    else if (g_modStart.failed >= vhmods::kFailedStartsMost) g_modStart.safe = ModStart::CRASHED;
    g_lua.safeStart(g_modStart.safe != ModStart::NOT, g_modStart.safe == ModStart::CHOSEN);
}
// Behind every loading.
void afterModsStart(bool first) {
    if (!first) return;
    bool outside = false, held = false;
    for (const auto& m : g_lua.mods()) outside = outside || (m->outside && m->on), held = held || m->waits == lh::Mod::FOR_SAFETY;
    logLine(("VINCO: lua: " + std::to_string(vhmods::ownList().count) + " mods came with this build, known by their files (" + std::string(vhmods::testsLack() ? vhmods::ownPlayMark() : vhmods::ownListMark()).substr(0, 31) +
             (vhmods::ownListOfTheSource() ? ")" : "), a build for tests with mods of its own")).c_str());
    for (const auto& m : g_lua.mods())  // one of ours by its name and not by its files: the log says which file, the mod's page says it to the player
        if (std::string why; m->outside && vhmods::changedOwnMod(m->dir, m->folder, m->author, &why))
            logLine(("VINCO: lua: Lua mod " + m->folder + " is not the version that came with VINCO (" + why + "): it is asked about like a mod from others").c_str());
    if (outside || g_modStart.failed) {  // without a mod from outside there is nothing to watch
        const int failed = outside ? g_modStart.failed + 1 : 0;
        if (outside) g_modStart.until = GetTickCount64() + kModStartGood;
        filecore::writeWhole(menuFile(L"VINCO_ModStart.ini"), vhmods::writeFailedStarts(failed));  // on the disk before the first frame of a mod
    }
    if (!held) return;
    if (g_modStart.safe == ModStart::CHOSEN) {
        logLine("VINCO: lua: safe start: without any mod, chosen on the launch screen");
        return notify("This start is without mods, as you chose. MODS > Library starts them");
    }
    logLine(g_modStart.safe == ModStart::HELD ? "VINCO: lua: safe start: the key was held" : "VINCO: lua: safe start: two starts did not get through the first minute");
    notify(g_modStart.safe == ModStart::HELD ? "Safe start: mods from others stay off this time. MODS > Library starts them"
                                             : "The game ended twice right after mods from others had started. They stay off this time: MODS > Library starts them");
}
void tickModStart() {
    if (g_modStart.until && GetTickCount64() >= g_modStart.until) g_modStart.good();
    g_modSaidDue = g_lua.takeSaidNews() || g_modSaidDue;
    if (g_modSaidDue && g_modSaidFile.known()) g_modSaidDue = !g_modSaidFile.write(menuFile(L"VINCO_ModPermissions.ini"), vhmods::writeSaid(g_lua.said()));
}
void endSafeStart() {  // the player wants them now
    g_modStart.safe = ModStart::NOT;
    g_lua.safeStart(false);
    if (g_modStart.until == 0) g_modStart.until = GetTickCount64() + kModStartGood, filecore::writeWhole(menuFile(L"VINCO_ModStart.ini"), vhmods::writeFailedStarts(1));
    g_luaReload = true;
}
